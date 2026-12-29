#include <Tempest/Window>
#include <Tempest/Application>
#include <Tempest/Log>

#include <zenkit/Logger.hh>

#include <Tempest/VulkanApi>

#if defined(_MSC_VER)
#include <Tempest/DirectX12Api>
#endif

#if defined(__APPLE__)
#include <Tempest/MetalApi>
#endif

#if defined(__IOS__)
#include "utils/installdetect.h"
#endif

#include "utils/crashlog.h"
#include "editorwindow.h"
#include "gothic.h"
#include "build.h"
#include "commandline.h"
#include "editorsettings.h"
#include "editoroutput.h"
#include "ui/uistyle.h"
#include "workers/dataworker.h"
#include "project/projectmgr.h"
#include "restart.h"

#include <fstream>
#include <iterator>

#include <dmusic.h>

std::string_view selectDevice(const Tempest::AbstractGraphicsApi& api) {
  auto d = api.devices();

  static Tempest::Device::Props p;
  for(auto& i:d)
    // if(i.type==Tempest::DeviceType::Integrated) {
    if(i.type==Tempest::DeviceType::Discrete) {
      p = i;
      return p.name;
      }
  if(d.size()>0) {
    p = d[0];
    return p.name;
    }
  return "";
  }

std::unique_ptr<Tempest::AbstractGraphicsApi> mkApi(const CommandLine& g) {
  Tempest::ApiFlags flg = g.isValidationMode() ? Tempest::ApiFlags::Validation : Tempest::ApiFlags::NoFlags;
  switch(g.graphicsApi()) {
    case CommandLine::DirectX12:
#if defined(_MSC_VER)
      return std::make_unique<Tempest::DirectX12Api>(flg);
#else
      break;
#endif
    case CommandLine::Vulkan:
#if !defined(__APPLE__)
      return std::make_unique<Tempest::VulkanApi>(flg);
#else
      break;
#endif
    }

#if defined(__APPLE__)
  return std::make_unique<Tempest::MetalApi>(flg);
#else
  return std::make_unique<Tempest::VulkanApi>(flg);
#endif
  }

static std::unique_ptr<Tempest::WFile> logFile;

static int run(int argc,const char** argv) {
  try {
    // started anew for another level (restart.h): the log goes on
    std::string before;
    if(std::getenv("OG_SPACER_RESTARTED")!=nullptr) {
      std::ifstream in("log.txt", std::ios::binary);
      before.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
      }
    logFile.reset(new Tempest::WFile("log.txt"));
    logFile->write(before.data(),before.size());
    Tempest::Log::setOutputCallback([](Tempest::Log::Mode mode, const char* text) {
      if(logFile==nullptr)
        return;
      logFile->write(text,std::strlen(text));
      logFile->write("\n",1);
      if(mode==Tempest::Log::Error)
        logFile->flush();
      });
    }
  catch(...) {
    Tempest::Log::e("unable to setup logfile - fallback to console log");
    }
  CrashLog::setup();

  zenkit::Logger::set(zenkit::LogLevel::INFO, [] (zenkit::LogLevel lvl, const char* cat, const char* message) {
    (void)cat;
    switch (lvl) {
      case zenkit::LogLevel::ERROR:
        Tempest::Log::e("[zenkit] ", message);
        break;
      case zenkit::LogLevel::WARNING:
        Tempest::Log::e("[zenkit] ", message);
        break;
      case zenkit::LogLevel::INFO:
        Tempest::Log::i("[zenkit] ", message);
        break;
      case zenkit::LogLevel::DEBUG:
      case zenkit::LogLevel::TRACE:
        Tempest::Log::d("[zenkit] ", message); // unused
        break;
      }
    });
  Dm_setLogger(DmLogLevel_INFO, [](void* ctx, DmLogLevel lvl, char const* msg) {
    switch (lvl) {
      case DmLogLevel_FATAL:
      case DmLogLevel_ERROR:
      case DmLogLevel_WARN:
        Tempest::Log::e("[dmusic] ", msg);
        break;
      case DmLogLevel_INFO:
        Tempest::Log::i("[dmusic] ", msg);
        break;
      case DmLogLevel_DEBUG:
      case DmLogLevel_TRACE:
        Tempest::Log::d("[dmusic] ", msg);
        break;
      }
    }, nullptr);

  Tempest::Log::i(appBuild);
  Workers::setThreadName("Main thread");

  CommandLine          cmd{argc,argv};
  for(int i=1; i+1<argc; ++i)
    if(std::string_view(argv[i])=="-out")
      EditorOutput::setRoot(argv[i+1]);
  if(EditorOutput::root().empty())
    EditorOutput::setRoot(std::filesystem::current_path()/"overlay");
  auto                 api     = mkApi(cmd);
  const auto           gpuName = selectDevice(*api);
  CrashLog::setGpu(gpuName);

  Tempest::Device      device{*api,gpuName};
  CrashLog::setGpu(device.properties().name);

  Resources            resources{device};
  DataWorker           dataWorker;

#if 0
  Gothic               gothic;
  GameMusic            music;
  gothic.setupGlobalScripts(); //TODO: move to PIE or remove
#endif

  Tempest::Application app;
  app.setStyle(new UiStyle());
  app.setFont(Tempest::Application::defaultFont());

  ProjectMgr     projectMgr;
  EditorSettings settings;
  EditorWindow wx(device);
  return app.exec();
  }

int main(int argc,const char** argv) {
  const int ret = run(argc,argv);
  if(logFile!=nullptr)
    logFile->flush();
  if(Restart::isPending()) {
    logFile.reset();
    Restart::run(argc,argv);
    return 1;
    }
  return ret;
  }
