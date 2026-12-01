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


#include "SdlStoneApplication.h"

#include "../../../OrthancStone/Sources/Scene2DViewport/ViewportController.h"
#include "../../../OrthancStone/Sources/StoneException.h"
#include "../Common/SampleHelpers.h"

#include <EmbeddedResources.h>  // For Orthanc::EmbeddedResources::UBUNTU_FONT

#include <SDL2/SDL_timer.h>


namespace OrthancStone
{
  static SdlViewport& GetSdlViewport(const ViewportController& controller)
  {
    return dynamic_cast<SdlViewport&>(controller.GetViewport());
  }


  ViewportController* SdlStoneApplication::LookupControllerFromWindowId(uint32_t windowId) const
  {
    WindowIdToControllerIndex::const_iterator found = windowIdToControllerIndex_.find(windowId);

    if (found == windowIdToControllerIndex_.end())
    {
      return NULL;
    }
    else
    {
      assert(found->second < controllers_.size());
      assert(controllers_[found->second]);
      return controllers_[found->second].get();
    }
  }


  bool SdlStoneApplication::ProcessEvent(const boost::shared_ptr<Context>& context,
                                         const SDL_Event& event) const
  {
    if (event.type == SDL_WINDOWEVENT &&
        (event.window.event == SDL_WINDOWEVENT_RESIZED ||
         event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
         event.window.event == SDL_WINDOWEVENT_SHOWN ||
         event.window.event == SDL_WINDOWEVENT_EXPOSED))
    {
      ViewportController* controller = LookupControllerFromWindowId(event.window.windowID);
      if (controller == NULL)
      {
        return true;
      }

      std::unique_ptr<IViewport::ILock> viewportLock(controller->GetViewport().Lock());
      viewportLock->RefreshCanvasSize();
    }
    else if (event.type == SDL_TEXTINPUT)
    {
      ViewportController* controller = LookupControllerFromWindowId(event.text.windowID);
      if (controller == NULL)
      {
        return true;
      }

      std::string s(event.text.text);
      if (s.size() == 1 &&
          s[0] >= 32 &&
          s[0] <= 126)
      {
        if (s[0] == 'f')
        {
          GetSdlViewport(*controller).ToggleMaximize();
        }
        else if (s[0] == 'q')
        {
          return false;  // Stop application
        }
        else
        {
          // Lock to prevent oracle callbacks
          std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

          core_->HandleKeyDown(*environmentLock, *controller, s[0]);
        }
      }
    }
    else if (event.type == SDL_MOUSEWHEEL)
    {
      ViewportController* controller = LookupControllerFromWindowId(event.wheel.windowID);
      if (controller == NULL)
      {
        return true;
      }

      const KeyboardModifiers modifiers = GetSdlViewport(*controller).GetKeyboardModifiers();
      const bool fast = (modifiers & KeyboardModifiers_Control);  // Speed up scrolling if CTRL is down

      // Lock to prevent oracle callbacks
      std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

      // Note that MouseWheelDirection is reversed wrt. WebAssembly
      if (event.wheel.y > 0)
      {
        core_->HandleMouseWheel(*environmentLock, *controller, MouseWheelDirection_Up, fast);
      }
      else if (event.wheel.y < 0)
      {
        core_->HandleMouseWheel(*environmentLock, *controller, MouseWheelDirection_Down, fast);
      }
    }
    else if (event.type == SDL_MOUSEBUTTONDOWN ||
             event.type == SDL_MOUSEMOTION ||
             event.type == SDL_MOUSEBUTTONUP)
    {
      ViewportController* controller = LookupControllerFromWindowId(event.button.windowID);
      if (controller == NULL)
      {
        return true;
      }

      PointerEvent p;
      GetSdlViewport(*controller).GetPointerEvent(p, event);

      // Lock to prevent oracle callbacks
      std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

      switch (event.type)
      {
        case SDL_MOUSEBUTTONDOWN:
          controller->HandleMousePress(p);
          break;

        case SDL_MOUSEMOTION:
          controller->HandleMouseMove(p);
          break;

        case SDL_MOUSEBUTTONUP:
          controller->HandleMouseRelease(p);
          break;

        default:
          throw Orthanc::OrthancException(Orthanc::ErrorCode_InternalError);
      }
    }

    return true;  // Continue application
  }


  void SdlStoneApplication::RunInternal(const boost::shared_ptr<Context>& context)
  {
    assert(core_.get() != NULL);
    core_->CreateComponents(context, controllers_);

    if (startup_.get() != NULL)
    {
      startup_->Start(*core_);
    }

    // SDL event loop
    bool stop = false;
    while (!stop)
    {
      std::set<size_t> repaint;
      SDL_Event event;

      while (SDL_PollEvent(&event))
      {
        if (event.type == SDL_QUIT)
        {
          stop = true;
          break;
        }
        else
        {
          bool isRepaint = false;
          for (size_t i = 0; i < controllers_.size(); ++i)
          {
            if (GetSdlViewport(*controllers_[i]).IsRefreshEvent(event))
            {
              repaint.insert(i);
              isRepaint = true;
              break;
            }
          }

          if (!isRepaint)
          {
            stop = !ProcessEvent(context, event);
          }
        }
      }

      if (!repaint.empty())
      {
        // Lock to prevent oracle callbacks
        std::unique_ptr<IEnvironment::ILock> environmentLock(context->GetEnvironment().AcquireLock());

        for (std::set<size_t>::const_iterator it = repaint.begin(); it != repaint.end(); ++it)
        {
          ViewportController& controller = *controllers_[*it];
          GetSdlViewport(controller).Paint(controller.GetScene());
        }
      }

      // Small delay to avoid using 100% of CPU
      SDL_Delay(1);
    }
  }


  SdlStoneApplication::SdlStoneApplication(const Configuration& configuration,
                                           const boost::shared_ptr<IApplicationCore>& core) :
    StoneApplication(configuration),
    core_(core)
  {
    if (!core)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
    }
  }


  void SdlStoneApplication::OpenWindow(const std::string& title,
                                       unsigned int width,
                                       unsigned int height,
                                       bool useOpenGL)
  {
    std::unique_ptr<SdlViewport> viewport;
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

    const uint32_t windowId = viewport->GetWindowId();
    if (windowIdToControllerIndex_.find(windowId) != windowIdToControllerIndex_.end())
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_InternalError);
    }
    else
    {
      windowIdToControllerIndex_[windowId] = controllers_.size();
    }

    boost::shared_ptr<ViewportController> controller(new ViewportController(viewport.release()));
    controllers_.push_back(controller);
  }


  void SdlStoneApplication::SetCoreStartup(ICoreStartup* startup)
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


  bool SdlStoneApplication::Run()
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
