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


// TODO Refactoring - Remove
#define TEST_SIMPLE_VIEWER  1
#define TEST_VOLUME_VIEWER  0

#if TEST_SIMPLE_VIEWER == 1
#  include "../../Common/SimpleViewerCore.h"
#endif

#if TEST_VOLUME_VIEWER == 1
#  include "../../Common/VolumeViewerCore.h"
#endif

#include "../../../../OrthancStone/Sources/Platforms/WebAssembly/WebAssemblyCairoViewport.h"
#include "../../../../OrthancStone/Sources/Platforms/WebAssembly/WebGLViewport.h"
#include "../../../../OrthancStone/Sources/StoneApplication.h"
#include "../../../../OrthancStone/Sources/StoneException.h"
#include "../../../../OrthancStone/Sources/StoneInitialization.h"

#include <Compatibility.h>  // For std::unique_ptr<>
#include <Toolbox.h>

#include <EmbeddedResources.h>  // For Orthanc::EmbeddedResources::UBUNTU_FONT


#include <emscripten.h>
#include <emscripten/html5.h>


#define DISPATCH_JAVASCRIPT_EVENT(name)                         \
  EM_ASM(                                                       \
    const customEvent = document.createEvent("CustomEvent");    \
    customEvent.initCustomEvent(name, false, false, undefined); \
    window.dispatchEvent(customEvent);                          \
    );

#define EXTERN_CATCH_EXCEPTIONS                         \
  catch (Orthanc::OrthancException& e)                  \
  {                                                     \
    LOG(ERROR) << "OrthancException: " << e.What();     \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (OrthancStone::StoneException& e)               \
  {                                                     \
    LOG(ERROR) << "StoneException: " << e.What();       \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (std::exception& e)                             \
  {                                                     \
    LOG(ERROR) << "Runtime error: " << e.what();        \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (...)                                           \
  {                                                     \
    LOG(ERROR) << "Native exception";                   \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }



namespace OrthancStone
{
  class SingleViewportWebAssemblyApplication : public StoneApplication
  {
  private:
    class Controller : public WebAssemblyViewport::IController
    {
    private:
      boost::shared_ptr<StoneApplication::Context>  context_;
      boost::shared_ptr<IApplicationCore>           core_;
      boost::shared_ptr<ViewportController>         controller_;

    public:
      Controller(const boost::shared_ptr<StoneApplication::Context>& context,
                 const boost::shared_ptr<IApplicationCore>& core,
                 const boost::shared_ptr<ViewportController>& controller) :
        context_(context),
        core_(core),
        controller_(controller)
      {
        if (!context ||
            !core ||
            !controller)
        {
          throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
        }
      }

      virtual void Paint(ICompositor& compositor) ORTHANC_OVERRIDE
      {
        compositor.Refresh(controller_->GetScene());
      }

      virtual void FitContent(unsigned int canvasWidth,
                              unsigned int canvasHeight) ORTHANC_OVERRIDE
      {
        controller_->GetScene().FitContent(canvasWidth, canvasHeight);
      }

      virtual void HandleMousePress(const PointerEvent& event,
                                    unsigned int canvasWidth,
                                    unsigned int canvasHeight) ORTHANC_OVERRIDE
      {
        controller_->HandleMousePress(event, canvasWidth, canvasHeight);
      }

      virtual void HandleMouseMove(const PointerEvent& event) ORTHANC_OVERRIDE
      {
        controller_->HandleMouseMove(event);
      }

      virtual void HandleMouseRelease(const PointerEvent& event) ORTHANC_OVERRIDE
      {
        controller_->HandleMouseRelease(event);
      }

      virtual void HandleMouseWheel(MouseWheelDirection direction,
                                    bool fast) ORTHANC_OVERRIDE
      {
        std::unique_ptr<IEnvironment::ILock> environmentLock(context_->GetEnvironment().AcquireLock());
        core_->HandleMouseWheel(*environmentLock, *controller_, direction, fast);
      }

      virtual void HandleKeyDown(char key) ORTHANC_OVERRIDE
      {
        std::unique_ptr<IEnvironment::ILock> environmentLock(context_->GetEnvironment().AcquireLock());
        core_->HandleKeyDown(*environmentLock, *controller_, key);
      }
    };

    boost::shared_ptr<IApplicationCore>     core_;
    boost::shared_ptr<WebAssemblyViewport>  viewport_;

  public:
    SingleViewportWebAssemblyApplication(const Configuration& configuration,
                                         const boost::shared_ptr<IApplicationCore>& core) :
      StoneApplication(configuration),
      core_(core)
    {
      if (!core)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
      }

      Start();
    }

    void Setup(const std::string& canvasId,
               bool useOpenGL)
    {
      if (viewport_)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
      }
      else
      {
        if (useOpenGL)
        {
          viewport_ = OrthancStone::WebGLViewport::Create(canvasId, true /* focusable */, true);
        }
        else
        {
          viewport_ = OrthancStone::WebAssemblyCairoViewport::Create(canvasId, true /* focusable */, true);
        }

        std::string font;
        Orthanc::EmbeddedResources::GetFileResource(font, Orthanc::EmbeddedResources::UBUNTU_FONT);

        {
          std::unique_ptr<IViewport::ILock> viewportLock(viewport_->Lock());
          viewportLock->GetCompositor().SetFont(0, font, 16, Orthanc::Encoding_Latin1);
        }

        boost::shared_ptr<ViewportController> controller(new ViewportController(viewport_));
        viewport_->AcquireController(new Controller(GetContext(), core_, controller));

        std::vector< boost::shared_ptr<ViewportController> > controllers;
        controllers.push_back(controller);
        core_->CreateComponents(GetContext(), controllers);
      }
    }

    const boost::shared_ptr<IApplicationCore>& GetCore() const
    {
      return core_;
    }
  };
}


static boost::shared_ptr<OrthancStone::SingleViewportWebAssemblyApplication> application_;

extern "C"
{
  int main(int argc, char const *argv[]) 
  {
    try
    {
      OrthancStone::StoneInitialize();

      Orthanc::Logging::EnableInfoLevel(true);
      //Orthanc::Logging::EnableTraceLevel(true);
      LOG(WARNING) << "Initializing native Stone";

      LOG(WARNING) << "Compiled with Emscripten " << __EMSCRIPTEN_major__
                   << "." << __EMSCRIPTEN_minor__
                   << "." << __EMSCRIPTEN_tiny__;

      LOG(INFO) << "Endianness: " << Orthanc::EnumerationToString(Orthanc::Toolbox::DetectEndianness());

      OrthancStone::StoneApplication::Configuration configuration;
      configuration.SetLocalOrthancRoot("..");
      configuration.SetDicomCacheSize(128 * 1024 * 1024);  // 128MB

      boost::shared_ptr<OrthancStone::IApplicationCore> core;

#if TEST_SIMPLE_VIEWER == 1
      core.reset(new OrthancStone::SimpleViewerCore);
#endif

#if TEST_VOLUME_VIEWER == 1
      core.reset(new OrthancStone::VolumeViewerCore);
#endif

      application_.reset(new OrthancStone::SingleViewportWebAssemblyApplication(configuration, core));

      DISPATCH_JAVASCRIPT_EVENT("WasmModuleInitialized");
    }
    EXTERN_CATCH_EXCEPTIONS;

    return 0;
  }
  
  EMSCRIPTEN_KEEPALIVE
  void InitializeViewport(const char* canvasId)
  {
    try
    {
      application_->Setup(canvasId, true);
    }
    EXTERN_CATCH_EXCEPTIONS;
  }

  
  EMSCRIPTEN_KEEPALIVE
  void LoadFromOrthanc(const char* instance,
                       int frame)
  {
    try
    {
#if TEST_SIMPLE_VIEWER == 1
      dynamic_cast<OrthancStone::SimpleViewerCore&>(*application_->GetCore()).LoadFrameFromOrthanc(instance, frame);
#endif

#if TEST_VOLUME_VIEWER == 1
      dynamic_cast<OrthancStone::VolumeViewerCore&>(*application_->GetCore()).LoadSeriesFromOrthanc(OrthancStone::VolumeProjection_Coronal, "a7e40137-e4b37f56-14ce875b-9a81702d-eac823bf");
#endif
    }
    EXTERN_CATCH_EXCEPTIONS;
  }

  
  EMSCRIPTEN_KEEPALIVE
  void LoadFromDicomWeb(const char* server,
                        const char* studyInstanceUid,
                        const char* seriesInstanceUid,
                        const char* sopInstanceUid,
                        int frame)
  {
    try
    {
#if TEST_SIMPLE_VIEWER == 1
      dynamic_cast<OrthancStone::SimpleViewerCore&>(*application_->GetCore()).LoadFrameFromDicomWeb(
        server, studyInstanceUid, seriesInstanceUid, sopInstanceUid, frame);
#endif
    }
    EXTERN_CATCH_EXCEPTIONS;
  }
}
