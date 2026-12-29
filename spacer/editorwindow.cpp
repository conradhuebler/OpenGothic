#include "editorwindow.h"

#include <Tempest/Device>
#include <Tempest/Panel>
#include <Tempest/ComboBox>
#include <Tempest/Log>
#include <Tempest/Pixmap>

#include "project/projectmgr.h"
#include "workers/dataworker.h"
#include "ui/rootview.h"

using namespace Tempest;

Tempest::Signal<void(Tempest::Encoder<Tempest::CommandBuffer>&,uint8_t)> EditorWindow::onUpdate3D;

static EditorWindow* instance = nullptr;
static std::string   shotFile;

void EditorWindow::requestShot(std::string_view file) {
  shotFile = file;
  if(instance!=nullptr)
    instance->update();
  }

bool EditorWindow::isShotPending() {
  return !shotFile.empty();
  }

EditorWindow::EditorWindow(Tempest::Device& device)
  : Window(Maximized), device(device), swapchain(device,hwnd()), texAtlass(device), assets(device,texAtlass) {
  instance = this;

  setWindowTitle("Spacer");
  // Test runs: a window rule of the desktop may put windows with this title out of the way
  if(std::getenv("OG_TEST_WINDOW")!=nullptr)
    setWindowTitle("OpenGothic-Test Spacer");
  setLayout(Horizontal);

  auto& root = addWidget(new RootView());
  root.setFocus(true);
  }

EditorWindow::~EditorWindow() {
  device.waitIdle();
  instance = nullptr;
  }

void* EditorWindow::mainWindow() {
  if(instance!=nullptr)
    return instance->hwnd();
  return nullptr;
  }

void EditorWindow::render() {
  if(DataWorker::needUpdate()) {
    update();
    }

  if(!needToUpdate())
    return;

  try {
    //static uint64_t time = Application::tickCount();

    cmdId = (cmdId+1)%MaxFramesInFlight;

    auto& sync = fence   [cmdId];
    auto& cmd  = commands[cmdId];
    sync.wait();
    Resources::resetRecycled(cmdId);

    auto& backbuf = swapchain.acquire();

    {
      auto enc = cmd.startEncoding(device);

      onUpdate3D(enc, cmdId);

      dispatchPaintEvent(uiLayer,texAtlass);
      uiMesh[cmdId].update(device,uiLayer);

      enc.setFramebuffer({{backbuf,Vec4(0),Tempest::Preserve}});
      enc.setViewport(0,0,w(),h());
      uiMesh[cmdId].draw(enc);

      if(!shotFile.empty()) {
        shot = device.attachment(TextureFormat::RGBA8, uint32_t(w()), uint32_t(h()));
        enc.setFramebuffer({{shot,Vec4(0),Tempest::Preserve}});
        enc.setViewport(0,0,w(),h());
        uiMesh[cmdId].draw(enc);
        }
    }

    sync = device.submit(cmd);
    device.present(swapchain);
    if(!shot.isEmpty()) {
      sync.wait();
      try {
        auto pm = device.readPixels(textureCast<const Texture2d&>(shot));
        pm.save(shotFile.c_str());
        }
      catch(...) {
        Log::e("unable to write \"",shotFile,"\"");
        }
      shotFile.clear();
      shot = Attachment();
      }
    }
  catch(const Tempest::SwapchainSuboptimal&) {
    swapchain.reset();
    update();
    }
  }

void EditorWindow::resizeEvent(Tempest::SizeEvent& e) {
  for(auto& i:fence)
    i.wait();
  swapchain.reset();
  }
