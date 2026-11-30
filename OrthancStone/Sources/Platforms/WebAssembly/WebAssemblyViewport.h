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

#include "../../OrthancStone.h"

#if !defined(ORTHANC_ENABLE_WASM)
#  error Macro ORTHANC_ENABLE_WASM must be defined
#endif

#if ORTHANC_ENABLE_WASM != 1
#  error This file can only be used if targeting WebAssembly
#endif

#include "../../Viewport/IViewport.h"
#include "../../Scene2DViewport/ViewportController.h"

#include <Compatibility.h>

#include <emscripten.h>
#include <emscripten/html5.h>

#include <memory>
#include <string>
#include <vector>
#include <boost/enable_shared_from_this.hpp>

namespace OrthancStone
{
  class WebAssemblyViewport : public IViewport,
                              public boost::enable_shared_from_this<WebAssemblyViewport>
  {
  public:
    class IController : public boost::noncopyable
    {
    public:
      virtual ~IController()
      {
      }

      virtual void Paint(ICompositor& compositor) = 0;

      virtual void FitContent(ICompositor& compositor) = 0;

      virtual void HandleMousePress(const PointerEvent& event,
                                    unsigned int canvasWidth,
                                    unsigned int canvasHeight) = 0;

      virtual void HandleMouseMove(const PointerEvent& event) = 0;

      virtual void HandleMouseRelease(const PointerEvent& event) = 0;

      virtual void HandleMouseWheel(MouseWheelDirection direction,
                                    bool fast) = 0;

      virtual void HandleKeyDown(char key) = 0;
    };

  private:
    class WasmLock;
    
    std::string                           canvasId_;
    std::string                           canvasCssSelector_;
    std::unique_ptr<IController>          controller2_;
    boost::shared_ptr<ViewportController> controller_;   // TODO Refactoring - Remove this
    bool                                  focusable_;
    bool                                  enableEmscriptenMouseEvents_;
    bool                                  hasPendingRequestAnimationFrame_;
    long                                  pendingRequestAnimationFrameId_;

    void PaintInternal();

    static EM_BOOL OnRequestAnimationFrame(double time, void *userData);
    
    static EM_BOOL OnResize(int eventType, const EmscriptenUiEvent *uiEvent, void *userData);

    static EM_BOOL OnMouseDown(int eventType, const EmscriptenMouseEvent *mouseEvent, void *userData);
    
    static EM_BOOL OnMouseMove(int eventType, const EmscriptenMouseEvent *mouseEvent, void *userData);
    
    static EM_BOOL OnMouseUp(int eventType, const EmscriptenMouseEvent *mouseEvent, void *userData);

    static EM_BOOL OnTouch(int eventType, const EmscriptenTouchEvent *mouseEvent, void *userData);

    static EM_BOOL OnWheel(int eventType, const EmscriptenWheelEvent *wheelEvent, void *userData);

    static EM_BOOL OnKeyDown(int eventType, const EmscriptenKeyboardEvent *keyEvent, void *userData);

  protected:
    void Invalidate();
    
    virtual ICompositor& GetCompositor() = 0;

    virtual void SwapRenderingBuffer() = 0;

    /**
    The second argument is temporary and should be deleted once the migration 
    to interactors is finished. It should be set to "true" for new applications.
    */
    WebAssemblyViewport(const std::string& canvasId, 
                        bool focusable,
                        bool enableEmscriptenMouseEvents);

    void PostConstructor();

    void RefreshCanvasSize();

  public:
    virtual ILock* Lock() ORTHANC_OVERRIDE;

    ~WebAssemblyViewport();

    const std::string& GetCanvasId() const
    {
      return canvasId_;
    }

    /**
    emscripten functions requires the css selector for the canvas. This is 
    different from the canvas id (the syntax is '#mycanvasid')
    */
    const std::string& GetCanvasCssSelector() const
    {
      return canvasCssSelector_;
    }

    void FitForPrint();

    void AcquireController(IController* controller /* takes ownership */);

    const boost::shared_ptr<ViewportController>& GetController() const
    {
      return controller_;
    }
  };
}
