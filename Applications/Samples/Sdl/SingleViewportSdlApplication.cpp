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


#include "SingleViewportSdlApplication.h"

#include "../../../OrthancStone/Sources/Scene2DViewport/ViewportController.h"
#include "../../../OrthancStone/Sources/StoneException.h"
#include "../Common/SampleHelpers.h"

#include <EmbeddedResources.h>  // For Orthanc::EmbeddedResources::UBUNTU_FONT

#include <SDL2/SDL_timer.h>


namespace OrthancStone
{
  void SingleViewportSdlApplication::RunInternal(const boost::shared_ptr<Context>& context)
  {
    assert(core_.get() != NULL);

    if (controllers_.size() != 1)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
    }

    core_->CreateComponents(context, controllers_);

    if (startup_.get() != NULL)
    {
      startup_->Start(*core_);
    }

    int scancodeCount = 0;
    const uint8_t* keyboardState = SDL_GetKeyboardState(&scancodeCount);

    // SDL event loop
    bool stop = false;
    while (!stop)
    {
      bool paint = false;
      SDL_Event event;

      while (SDL_PollEvent(&event))
      {
        if (event.type == SDL_QUIT)
        {
          stop = true;
          break;
        }
        else if (dynamic_cast<SdlViewport&>(controllers_[0]->GetViewport()).IsRefreshEvent(event))
        {
          paint = true;
        }
        else if (event.type == SDL_WINDOWEVENT &&
                 (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                  event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                  event.window.event == SDL_WINDOWEVENT_SHOWN ||
                  event.window.event == SDL_WINDOWEVENT_EXPOSED))
        {
          std::unique_ptr<IViewport::ILock> viewportLock(controllers_[0]->GetViewport().Lock());
          viewportLock->RefreshCanvasSize();
        }
        else if (event.type == SDL_TEXTINPUT)
        {
          std::string s(event.text.text);
          if (s.size() == 1 &&
              s[0] >= 32 &&
              s[0] <= 126)
          {
            if (s[0] == 'f')
            {
              dynamic_cast<SdlViewport&>(controllers_[0]->GetViewport()).ToggleMaximize();
            }
            else if (s[0] == 'q')
            {
              stop = true;
            }
            else
            {
              // Lock to prevent oracle callbacks
              std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

              core_->HandleKeyDown(*environmentLock, *controllers_[0], s[0]);
            }
          }
        }
        else if (event.type == SDL_MOUSEWHEEL)
        {
          bool fast = false;
          if (keyboardState[SDL_SCANCODE_LCTRL])  // Speed up scrolling if CTRL is down
          {
            fast = true;
          }

          // Lock to prevent oracle callbacks
          std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

          // Note that MouseWheelDirection is reversed wrt. WebAssembly
          if (event.wheel.y > 0)
          {
            core_->HandleMouseWheel(*environmentLock, *controllers_[0], MouseWheelDirection_Up, fast);
          }
          else if (event.wheel.y < 0)
          {
            core_->HandleMouseWheel(*environmentLock, *controllers_[0], MouseWheelDirection_Down, fast);
          }
        }
        else if (event.type == SDL_MOUSEBUTTONDOWN ||
                 event.type == SDL_MOUSEMOTION ||
                 event.type == SDL_MOUSEBUTTONUP)
        {
          SdlViewport& viewport = dynamic_cast<SdlViewport&>(controllers_[0]->GetViewport());

          KeyboardModifiers modifiers = viewport.GetKeyboardModifiers(keyboardState, scancodeCount);

          PointerEvent p;
          viewport.GetPointerEvent(p, event, modifiers);

          {
            // Lock to prevent oracle callbacks
            std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

            switch (event.type)
            {
            case SDL_MOUSEBUTTONDOWN:
              controllers_[0]->HandleMousePress(p);
              break;

            case SDL_MOUSEMOTION:
              controllers_[0]->HandleMouseMove(p);
              break;

            case SDL_MOUSEBUTTONUP:
              controllers_[0]->HandleMouseRelease(p);
              break;

            default:
              throw Orthanc::OrthancException(Orthanc::ErrorCode_InternalError);
            }
          }
        }
      }

      if (paint)
      {
        // Lock to prevent oracle callbacks
        std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

        dynamic_cast<SdlViewport&>(controllers_[0]->GetViewport()).Paint(controllers_[0]->GetScene());
      }

      // Small delay to avoid using 100% of CPU
      SDL_Delay(1);
    }
  }


  SingleViewportSdlApplication::SingleViewportSdlApplication(const Configuration& configuration,
                                                             const boost::shared_ptr<IApplicationCore>& core) :
    StoneApplication(configuration),
    core_(core)
  {
    if (!core)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
    }
  }


  void SingleViewportSdlApplication::OpenWindow(const std::string& title,
                                                unsigned int width,
                                                unsigned int height,
                                                bool useOpenGL)
  {
    std::unique_ptr<IViewport> viewport;
    if (useOpenGL)
    {
      viewport.reset(new SdlOpenGLViewport(title, width, height));
    }
    else
    {
      viewport.reset(new SdlCairoViewport(title, width, height));
    }

    std::string font;
    Orthanc::EmbeddedResources::GetFileResource(font, Orthanc::EmbeddedResources::UBUNTU_FONT);

    {
      std::unique_ptr<IViewport::ILock> viewportLock(viewport->Lock());
      viewportLock->GetCompositor().SetFont(0, font, 16, Orthanc::Encoding_Latin1);
    }

    boost::shared_ptr<ViewportController> controller(new ViewportController(viewport.release()));
    controllers_.push_back(controller);
  }


  void SingleViewportSdlApplication::SetCoreStartup(ICoreStartup* startup)
  {
    if (startup == NULL)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
    }
    else
    {
      startup_.reset(startup);
    }
  }


  bool SingleViewportSdlApplication::Run()
  {
    try
    {
      Start();
      RunInternal(GetContext());
      Stop();
      return true;
    }
    catch (Orthanc::OrthancException& e)
    {
      LOG(ERROR) << "OrthancException: " << e.What();
      return false;
    }
    catch (StoneException& e)
    {
      LOG(ERROR) << "StoneException: " << e.What();
      return false;
    }
    catch (std::runtime_error& e)
    {
      LOG(ERROR) << "Runtime error: " << e.what();
      return false;
    }
    catch (...)
    {
      LOG(ERROR) << "Native exception";
      return false;
    }
  }
}
