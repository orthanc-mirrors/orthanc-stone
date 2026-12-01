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


#include "RtViewerCore.h"

#include "../../../OrthancStone/Sources/Scene2D/GrayscaleStyleConfigurator.h"
#include "../../../OrthancStone/Sources/Scene2D/LookupTableStyleConfigurator.h"
#include "../../../OrthancStone/Sources/Viewport/DefaultViewportInteractor.h"
#include "../../../OrthancStone/Sources/Volumes/DicomVolumeImageMPRSlicer.h"

#include <EmbeddedResources.h>


namespace OrthancStone
{
  class RtViewerCore::PlanesCursor : public boost::noncopyable
  {
  private:
    std::vector<CoordinateSystem3D>  planes_;
    size_t                           current_;

    int GetFastOffset() const
    {
      size_t tmp = planes_.size() / 10;

      if (tmp == 0)
      {
        return 1;
      }
      else
      {
        return static_cast<int>(tmp);
      }
    }

    bool Scroll(int offset)
    {
      if (IsValid())
      {
        size_t previous = current_;

        assert(offset != 0);
        int next = static_cast<int>(current_) + offset;

        if (next < 0)
        {
          current_ = 0;
        }
        else if (next >= static_cast<int>(planes_.size()))
        {
          current_ = planes_.size() - 1;
        }
        else
        {
          current_ = static_cast<size_t>(next);
        }

        return current_ != previous;
      }
      else
      {
        return false;
      }
    }

    void Clear()
    {
      planes_.clear();
      current_ = 0;
    }

  public:
    PlanesCursor() :
      current_(0)
    {
    }

    size_t GetSize() const
    {
      return planes_.size();
    }

    size_t GetCurrentIndex() const
    {
      return current_;
    }

    bool IsValid() const
    {
      return !planes_.empty();
    }

    const CoordinateSystem3D& GetCurrentPlane() const
    {
      if (IsValid())
      {
        assert(current_ < planes_.size());
        return planes_[current_];
      }
      else
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
      }
    }

    bool ScrollUp(bool fast)
    {
      return Scroll(fast ? -GetFastOffset() : -1);
    }

    bool ScrollDown(bool fast)
    {
      return Scroll(fast ? GetFastOffset() : 1);
    }

    void SetGeometry(const VolumeImageGeometry& geometry,
                     VolumeProjection projection)
    {
      const unsigned int depth = geometry.GetProjectionDepth(projection);

      if (depth == 0)
      {
        Clear();
      }
      else
      {
        planes_.resize(depth);
        current_ = depth / 2;

        for (unsigned int z = 0; z < depth; z++)
        {
          planes_[z] = geometry.GetProjectionSlice(projection, z);
        }
      }
    }
  };


  void RtViewerCore::Redraw(ViewportController& controller,
                            PlanesCursor& cursor)
  {
    if (cursor.IsValid())
    {
      ctSource_->Update(controller.GetScene(), cursor.GetCurrentPlane());
      doseSource_->Update(controller.GetScene(), cursor.GetCurrentPlane());
      rtStructSource_->Update(controller.GetScene(), cursor.GetCurrentPlane());

      controller.InvalidateViewport();
    }
  }


  void RtViewerCore::RedrawAllViewports()
  {
    Redraw(*axialController_, *axialPlanes_);
    Redraw(*sagittalController_, *sagittalPlanes_);
    Redraw(*coronalController_, *coronalPlanes_);
  }


  void RtViewerCore::ApplyWheel(ViewportController& controller,
                                PlanesCursor& planes,
                                MouseWheelDirection direction,
                                bool fast)
  {
    bool updated = false;

    switch (direction)
    {
      case MouseWheelDirection_Up:
        updated = planes.ScrollUp(fast);
        break;

      case MouseWheelDirection_Down:
        updated = planes.ScrollDown(fast);
        break;

      default:
        break;
    }

    if (updated)
    {
      Redraw(controller, planes);
    }
  }


  void RtViewerCore::Handle(const OrthancStone::New::IObservable& source,
                            const DicomVolumeImage::GeometryReadyMessage& message)
  {
    if (&source == ctLoader_.get())
    {
      axialPlanes_->SetGeometry(ctVolume_->GetGeometry(), VolumeProjection_Axial);
      sagittalPlanes_->SetGeometry(ctVolume_->GetGeometry(), VolumeProjection_Sagittal);
      coronalPlanes_->SetGeometry(ctVolume_->GetGeometry(), VolumeProjection_Coronal);

      RedrawAllViewports();
    }
  }


  void RtViewerCore::Handle(const OrthancStone::New::IObservable& source,
                            const DicomVolumeImage::ContentUpdatedMessage& message)
  {
    RedrawAllViewports();
  }


  void RtViewerCore::Handle(const OrthancStone::New::IObservable& source,
                            const DicomStructureSetReady& message)
  {
    RedrawAllViewports();
  }


  void RtViewerCore::CreateComponents(const boost::shared_ptr<StoneApplication::Context>& context,
                                      const std::vector< boost::shared_ptr<ViewportController> >& controllers)
  {
    if (controllers.size() != 3 ||
        !controllers[0] ||
        !controllers[1] ||
        !controllers[2])
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
    }

    context_ = context;
    axialController_ = controllers[0];
    sagittalController_ = controllers[1];
    coronalController_ = controllers[2];

    ctVolume_.reset(new DicomVolumeImage);
    doseVolume_.reset(new DicomVolumeImage);

    ctLoader_ = OrthancSeriesVolumeProgressiveLoader::Create(*context, ctVolume_, true /* progressive */);
    doseLoader_ = OrthancMultiframeVolumeLoader::Create(*context_, doseVolume_);
    rtStructLoader_ = DicomStructureSetLoader::Create(*context_);

    axialPlanes_.reset(new PlanesCursor);
    sagittalPlanes_.reset(new PlanesCursor);
    coronalPlanes_.reset(new PlanesCursor);

    {
      boost::shared_ptr<IVolumeSlicer> slicer(new DicomVolumeImageMPRSlicer(ctVolume_));
      ctSource_.reset(new VolumeSceneLayerSource(0, slicer));

      std::unique_ptr<GrayscaleStyleConfigurator> style(new GrayscaleStyleConfigurator);
      style->SetLinearInterpolation(true);
      ctSource_->SetConfigurator(style.release());
    }

    {
      boost::shared_ptr<IVolumeSlicer> slicer(new DicomVolumeImageMPRSlicer(doseVolume_));
      //boost::shared_ptr<IVolumeSlicer> tmp(new DicomVolumeImageReslicer(doseVolume_));
      doseSource_.reset(new VolumeSceneLayerSource(1, slicer));

      std::string lut;
      Orthanc::EmbeddedResources::GetFileResource(lut, Orthanc::EmbeddedResources::COLORMAP_HOT);

      std::unique_ptr<LookupTableStyleConfigurator> style(new LookupTableStyleConfigurator);
      style->SetLookupTable(lut);

      doseSource_->SetConfigurator(style.release());
    }

    {
      rtStructSource_.reset(new VolumeSceneLayerSource(2, rtStructLoader_));
    }

    axialController_->AcquireInteractor(new DefaultViewportInteractor);
    sagittalController_->AcquireInteractor(new DefaultViewportInteractor);
    coronalController_->AcquireInteractor(new DefaultViewportInteractor);

    New::IObservable::Bind<DicomVolumeImage::GeometryReadyMessage>(*ctLoader_, shared_from_this());
    New::IObservable::Bind<DicomVolumeImage::ContentUpdatedMessage>(*ctLoader_, shared_from_this());
    New::IObservable::Bind<DicomVolumeImage::ContentUpdatedMessage>(*doseLoader_, shared_from_this());
    New::IObservable::Bind<DicomStructureSetReady>(*rtStructLoader_, shared_from_this());
  }


  void RtViewerCore::HandleKeyDown(const IEnvironment::ILock& environmentLock,
                                   ViewportController& activeController,
                                   char key)
  {
  }


  void RtViewerCore::HandleMouseWheel(const IEnvironment::ILock& environmentLock,
                                      ViewportController& activeController,
                                      MouseWheelDirection direction,
                                      bool fast)
  {
    if (&activeController == axialController_.get())
    {
      ApplyWheel(*axialController_, *axialPlanes_, direction, fast);
    }
    else if (&activeController == sagittalController_.get())
    {
      ApplyWheel(*sagittalController_, *sagittalPlanes_, direction, fast);
    }
    else if (&activeController == coronalController_.get())
    {
      ApplyWheel(*coronalController_, *coronalPlanes_, direction, fast);
    }
  }


  void RtViewerCore::LoadFromOrthanc(const std::string& ctSeries,
                                     const std::string& doseInstance,
                                     const std::string& rtStructInstance)
  {
    if (ctSeries.empty())
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_ParameterOutOfRange, "No CT series was provided");
    }
    else
    {
      ctLoader_->LoadSeries(ctSeries);
    }

    if (!doseInstance.empty())
    {
      doseLoader_->LoadInstance(doseInstance);
    }

    if (!rtStructInstance.empty())
    {
      rtStructLoader_->LoadInstanceFullVisibility(rtStructInstance);
    }
  }
}
