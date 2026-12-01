/**
 * Stone of Orthanc
 * Copyright (C) 2012-2016 Sebastien Jodogne, Medical Physics
 * Department, University Hospital of Liege, Belgium
 * Copyright (C) 2017-2023 Osimis S.A., Belgium
 * Copyright (C) 2021-2026 Sebastien Jodogne, ICTEAM UCLouvain, Belgium
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public License
 * as published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this program. If not, see
 * <http://www.gnu.org/licenses/>.
 **/

#pragma once

#if !defined(ORTHANC_ENABLE_SDL)
#  error Macro ORTHANC_ENABLE_SDL must be defined
#endif

#if ORTHANC_ENABLE_SDL != 1
#  error SDL must be enabled to use this file
#endif

#if !defined(ORTHANC_ENABLE_OPENGL)
#  error The macro ORTHANC_ENABLE_OPENGL must be defined
#endif

#include "SdlOpenGLContext.h"
#include "../../Scene2D/CairoCompositor.h"
#include "../../Scene2D/PointerEvent.h"
#include "../../Viewport/IViewport.h"

#if ORTHANC_ENABLE_OPENGL == 1
#  include "../../Scene2D/OpenGLCompositor.h"
#endif

#include <SDL_events.h>

#include <boost/thread/recursive_mutex.hpp>

namespace OrthancStone
{
  class SdlViewport : public IViewport
  {
  private:
    boost::recursive_mutex        mutex_;
    uint32_t                      refreshEvent_;
    std::unique_ptr<ICompositor>  compositor_;

    void SendRefreshEvent();

  protected:
    class SdlLock : public ILock
    {
    private:
      SdlViewport&                        that_;
      boost::recursive_mutex::scoped_lock lock_;

    public:
      explicit SdlLock(SdlViewport& that) :
        that_(that),
        lock_(that.mutex_)
      {
      }

      virtual ICompositor& GetCompositor() ORTHANC_OVERRIDE;
      
      virtual void Invalidate() ORTHANC_OVERRIDE
      {
        that_.SendRefreshEvent();
      }
      
      virtual void RefreshCanvasSize() ORTHANC_OVERRIDE
      {
        that_.RefreshCanvasSize();
      }
    };

    void ClearCompositor()
    {
      compositor_.reset();
    }

    void AcquireCompositor(ICompositor* compositor /* takes ownership */);

    virtual void RefreshCanvasSize() = 0;

  protected:
    SdlViewport();

    void UpdateSize(unsigned int width,
                    unsigned int height);

  public:
    bool IsRefreshEvent(const SDL_Event& event) const
    {
      return (event.type == refreshEvent_);
    }

    virtual ILock* Lock() ORTHANC_OVERRIDE
    {
      return new SdlLock(*this);
    }

    virtual bool IsEventFromThisWindow(const SDL_Event& event) = 0;

    virtual void ToggleMaximize() = 0;

    // Must be invoked from the main SDL thread
    virtual void Paint(const Scene2D& scene) = 0;

    static KeyboardModifiers GetKeyboardModifiers(const uint8_t* keyboardState,
                                                  const int scancodeCount);

    void GetPointerEvent(PointerEvent& p,
                         SDL_Event event,
                         const uint8_t* keyboardState,
                         const int scancodeCount);
  };


#if ORTHANC_ENABLE_OPENGL == 1
  class SdlOpenGLViewport : public SdlViewport
  {
  private:
    SdlOpenGLContext  context_;

  protected:
    virtual void RefreshCanvasSize() ORTHANC_OVERRIDE;

  public:
    SdlOpenGLViewport(const std::string& title,
                      unsigned int       width,
                      unsigned int       height,
                      bool               allowDpiScaling = true);

    virtual ~SdlOpenGLViewport();

    virtual bool IsEventFromThisWindow(const SDL_Event& event) ORTHANC_OVERRIDE;

    virtual void Paint(const Scene2D& scene) ORTHANC_OVERRIDE;

    virtual void ToggleMaximize() ORTHANC_OVERRIDE;
  };
#endif


  class SdlCairoViewport : public SdlViewport
  {
  private:
    SdlWindow     window_;
    SDL_Surface*  sdlSurface_;

    void CreateSdlSurfaceFromCompositor(const CairoCompositor& compositor);

  protected:
    virtual void RefreshCanvasSize() ORTHANC_OVERRIDE;
    
  public:
    SdlCairoViewport(const std::string& title,
                     unsigned int width,
                     unsigned int height,
                     bool allowDpiScaling = true);

    virtual ~SdlCairoViewport();

    virtual bool IsEventFromThisWindow(const SDL_Event& event) ORTHANC_OVERRIDE;

    virtual void Paint(const Scene2D& scene) ORTHANC_OVERRIDE;

    virtual void ToggleMaximize() ORTHANC_OVERRIDE;
  };
}
