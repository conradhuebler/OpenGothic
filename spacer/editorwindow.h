#pragma once

#include <Tempest/Window>
#include <Tempest/Swapchain>
#include <Tempest/VectorImage>
#include <Tempest/Fence>
#include <Tempest/CommandBuffer>

#include "graphics/shaders.h"

#include "assets.h"

class EditorWindow : public Tempest::Window {
  public:
    explicit EditorWindow(Tempest::Device& device);
    ~EditorWindow() override;

    static void* mainWindow();
    // The whole window, panels included, as an image file after the next frame (test runs)
    static void  requestShot(std::string_view file);
    static bool  isShotPending();

    static Tempest::Signal<void(Tempest::Encoder<Tempest::CommandBuffer>&,uint8_t)> onUpdate3D;

    enum {
      MaxFramesInFlight = 2
      };

    using Tempest::Window::hwnd;

  protected:
    void render() override;
    void resizeEvent(Tempest::SizeEvent& e) override;

  private:
    Tempest::Device&           device;
    Tempest::Swapchain         swapchain;
    Tempest::TextureAtlas      texAtlass;
    Assets                     assets;
    Shaders                    shaders;

    Tempest::VectorImage       uiLayer;
    Tempest::VectorImage::Mesh uiMesh[MaxFramesInFlight];

    Tempest::Attachment        shot;
    Tempest::Fence             fence   [MaxFramesInFlight];
    Tempest::CommandBuffer     commands[MaxFramesInFlight];
    uint8_t                    cmdId = 0;
  };
