/**
 * Stone of Orthanc
 * Copyright (C) 2012-2016 Sebastien Jodogne, Medical Physics
 * Department, University Hospital of Liege, Belgium
 * Copyright (C) 2017-2023 Osimis S.A., Belgium
 * Copyright (C) 2021-2026 Sebastien Jodogne, ICTEAM UCLouvain, Belgium
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU Affero General Public License
 * as published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 **/


#include "../../../OrthancStone/Sources/StoneException.h"
#include "../../../OrthancStone/Sources/StoneInitialization.h"
#include "../Common/SampleHelpers.h"
#include "../Common/SimpleViewerCore.h"
#include "SingleViewportSdlApplication.h"

#include <boost/program_options.hpp>


// TODO Refactoring
#include "../../../OrthancStone/Sources/Oracle/ParseDicomFromFileCommand.h"
#include "../../../OrthancStone/Sources/Oracle/SleepOracleCommand.h"


namespace OrthancStone
{
  class Toto : public IOracleClient
  {
  public:
    virtual void HandleSuccessFromOracle(const IOracleCommand& command,
                                         const IMessage& result)
    {
      // TODO Refactoring - Check that at this point, the environment mutex is locked
      LOG(ERROR) << "success!";

      if (command.GetType() == IOracleCommand::Type_Http)
      {
        const HttpCommand::SuccessMessage& m = dynamic_cast<const HttpCommand::SuccessMessage&>(result);
        LOG(WARNING) << m.GetAnswer();
      }

      if (command.GetType() == IOracleCommand::Type_OrthancRestApi)
      {
        const OrthancRestApiCommand::SuccessMessage& m = dynamic_cast<const OrthancRestApiCommand::SuccessMessage&>(result);
        LOG(WARNING) << m.GetAnswer();
      }
    }

    virtual void HandleErrorFromOracle(const IOracleCommand& command,
                                       const Orthanc::OrthancException& error)
    {
      LOG(ERROR) << "error!";
    }
  };

  class Tutu : public SimpleViewerCore
  {
  private:
    boost::shared_ptr<Toto>  toto_;

  protected:
    virtual void CreateComponents(const boost::shared_ptr<StoneApplication::Context>& context,
                                  const std::vector< boost::shared_ptr<ViewportController> >& controllers) ORTHANC_OVERRIDE
    {
      toto_.reset(new Toto);
      SimpleViewerCore::CreateComponents(context, controllers);
    }


    virtual void HandleKeyDown(const IEnvironment::ILock& environmentLock,
                               ViewportController& activeController,
                               char key) ORTHANC_OVERRIDE
    {
      if (key == 'b')
      {
        // TODO Refactoring
        IEnvironment& environment = context_->GetEnvironment();
        IOracle& oracle = context_->GetOracle();

        oracle.Submit(environment, toto_, new SleepOracleCommand(1000));

        {
          std::unique_ptr<HttpCommand> command(new HttpCommand);
          command->SetUrl("http://ip-api.com/json/");
          oracle.Submit(environment, toto_, command.release());
        }

        {
          std::unique_ptr<OrthancRestApiCommand> command(new OrthancRestApiCommand);
          command->SetUri("/system/");
          oracle.Submit(environment, toto_, command.release());
        }

        for (unsigned int i = 0; i < 10; i++)
        {
          DicomSource source;
          source.SetDicomDirSource();
          oracle.Submit(environment, toto_, new ParseDicomFromFileCommand(source, "hand.dcm"));
        }
      }
      else
      {
        SimpleViewerCore::HandleKeyDown(environmentLock, activeController, key);
      }
    }
  };
}
// END TODO Refactoring


static std::string orthancUrl;
static std::string instanceId;
static int frameIndex = 0;

static void ProcessOptions(int argc, char* argv[])
{
  namespace po = boost::program_options;
  po::options_description desc("Usage");

  desc.add_options()
    ("loglevel", po::value<std::string>()->default_value("WARNING"),
     "You can choose WARNING, INFO or TRACE for the logging level: Errors and warnings will always be displayed. (default: WARNING)")

    ("orthanc", po::value<std::string>()->default_value("http://localhost:8042"),
     "Base URL of the Orthanc instance")

    ("instance", po::value<std::string>()->default_value("285dece8-e1956b38-cdc7d084-6ce3371e-536a9ffc"),
     "Orthanc ID of the instance to display")

    ("frame_index", po::value<int>()->default_value(0),
     "The zero-based index of the frame (for multi-frame instances)")
    ;

  std::cout << desc << std::endl;

  std::cout << std::endl << "Keyboard shorcuts:" << std::endl
#if SAMPLE_USE_ANNOTATIONS_LAYER == 1
            << "  a\tCreate angle annotations" << std::endl
            << "  c\tCreate circle annotations" << std::endl
            << "  d\tDelete mode for annotations" << std::endl
            << "  e\tCreate ellipse probe" << std::endl
            << "  l\tCreate length annotations" << std::endl
            << "  m\tModification/edit mode, don't create annotation (default)" << std::endl
            << "  p\tCreate pixel probe" << std::endl
            << "  r\tCreate rectangle probe" << std::endl
#else
            << "  a\tEnable/disable the angle annotation tool" << std::endl
            << "  l\tEnable/disable the line annotation tool" << std::endl
            << "  r\tRedo the last edit to the annotation tools" << std::endl
            << "  u\tUndo the last edit to the annotation tools" << std::endl
#endif
            << "  f\tToggle fullscreen display" << std::endl
            << "  q\tExit" << std::endl
            << "  s\tFit the viewpoint to the image" << std::endl
            << std::endl << "Mouse buttons:" << std::endl
            << "  left  \tChange windowing, or edit annotation" << std::endl
            << "  center\tMove the viewpoint, or edit annotation" << std::endl
            << "  right \tZoom, or edit annotation" << std::endl
            << std::endl;

  po::variables_map vm;
  try
  {
    po::store(po::parse_command_line(argc, argv, desc), vm);
    po::notify(vm);
  }
  catch (std::exception& e)
  {
    std::cerr << "Please check your command line options! (\"" << e.what() << "\")" << std::endl;
  }

  if (vm.count("loglevel") > 0)
  {
    std::string logLevel = vm["loglevel"].as<std::string>();
    OrthancStoneHelpers::SetLogLevel(logLevel);
  }

  if (vm.count("orthanc") > 0)
  {
    // maybe check URL validity here
    orthancUrl = vm["orthanc"].as<std::string>();
  }

  if (vm.count("instance") > 0)
  {
    instanceId = vm["instance"].as<std::string>();
  }

  if (vm.count("frame_index") > 0)
  {
    frameIndex = vm["frame_index"].as<int>();
  }
}


class Startup : public OrthancStone::SingleViewportSdlApplication::ICoreStartup
{
private:
  std::string   instanceId_;
  unsigned int  frameIndex_;

public:
  Startup(const std::string& instanceId,
          unsigned int frameIndex) :
    instanceId_(instanceId),
    frameIndex_(frameIndex)
  {
  }

  virtual void Start(OrthancStone::IApplicationCore& core) ORTHANC_OVERRIDE
  {
    dynamic_cast<OrthancStone::SimpleViewerCore&>(core).LoadFrameFromOrthanc(instanceId_, frameIndex_);
  }
};


/**
 * IMPORTANT: The full arguments to "main()" are needed for SDL on
 * Windows. Otherwise, one gets the linking error "undefined reference
 * to `SDL_main'". https://wiki.libsdl.org/FAQWindows
 **/
int main(int argc, char* argv[])
{
  int status = 0;

  OrthancStone::StoneInitialize();
  OrthancStone::SdlWindow::GlobalInitialize();

  try
  {
    ProcessOptions(argc, argv);

    //Orthanc::Logging::EnableInfoLevel(true);
    //Orthanc::Logging::EnableTraceLevel(true);

    Orthanc::WebServiceParameters orthancWebService;
    orthancWebService.SetUrl(orthancUrl);

    OrthancStone::StoneApplication::Configuration configuration;
    configuration.SetRemoteOrthancParameters(orthancWebService);
    configuration.SetDicomCacheSize(128 * 1024 * 1024);  // TODO Refactoring - Remove this
    configuration.SetRootDirectory("/tmp");  // TODO Refactoring - Remove this

#if 0
    // TODO Refactoring - Move this to another sample file
    std::unique_ptr<OrthancStone::PolylineSceneLayer> layer(new OrthancStone::PolylineSceneLayer);
    layer->AddRectangle(0, 20, 200, 300, OrthancStone::Color(255,0,0));

    OrthancStone::Scene2D scene;
    scene.SetLayer(1, layer.release());

    OrthancStone::SdlOpenGLViewport v1("Hello", 640, 480);
    OrthancStone::SdlOpenGLViewport v2("World", 640, 480);

    bool stop = false;
    while (!stop)
    {
      v1.Paint(scene);
      v2.Paint(scene);

      SDL_Event event;
      while (SDL_PollEvent(&event))
      {
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_RESIZED ||
             event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
             event.window.event == SDL_WINDOWEVENT_SHOWN ||
             event.window.event == SDL_WINDOWEVENT_EXPOSED))
        {
          if (v1.IsEventFromThisWindow(event))
          {
            std::unique_ptr<OrthancStone::IViewport::ILock> lock(v1.Lock());
            lock->RefreshCanvasSize();
          }

          if (v2.IsEventFromThisWindow(event))
          {
            std::unique_ptr<OrthancStone::IViewport::ILock> lock(v2.Lock());
            lock->RefreshCanvasSize();
          }
        }
        else if (event.type == SDL_QUIT)
        {
          stop = true;
        }
        else if (event.type == SDL_TEXTINPUT)
        {
          std::string s(event.text.text);
          if (s.size() == 1)
          {
            switch (s[0])
            {
              case 'f':
                if (v1.IsEventFromThisWindow(event))
                {
                  v1.ToggleMaximize();
                }
                if (v2.IsEventFromThisWindow(event))
                {
                  v2.ToggleMaximize();
                }
                break;

              case 'q':
                stop = true;
              break;

              default:
                break;
            }
          }
        }
      }

      SDL_Delay(1);
    }

#else
    boost::shared_ptr<OrthancStone::SimpleViewerCore> core(new OrthancStone::Tutu);

    OrthancStone::SingleViewportSdlApplication app(configuration, core);
    app.OpenWindow("Stone of Orthanc", 800, 600, true /* use OpenGL */);

    app.SetCoreStartup(new Startup(instanceId, frameIndex));
    app.Run();
#endif
  }
  catch (Orthanc::OrthancException& e)
  {
    LOG(ERROR) << "OrthancException: " << e.What();
    status = -1;
  }
  catch (OrthancStone::StoneException& e)
  {
    LOG(ERROR) << "StoneException: " << e.What();
    status = -1;
  }
  catch (std::runtime_error& e)
  {
    LOG(ERROR) << "Runtime error: " << e.what();
    status = -1;
  }
  catch (...)
  {
    LOG(ERROR) << "Native exception";
    status = -1;
  }

  OrthancStone::SdlWindow::GlobalFinalize();
  OrthancStone::StoneFinalize();

  return status;
}
