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


#pragma once

#include "../../../OrthancStone/Sources/Loaders/DicomStructureSetLoader.h"
#include "../../../OrthancStone/Sources/Loaders/OrthancMultiframeVolumeLoader.h"
#include "../../../OrthancStone/Sources/Loaders/OrthancSeriesVolumeProgressiveLoader.h"
#include "../../../OrthancStone/Sources/Volumes/VolumeSceneLayerSource.h"
#include "IApplicationCore.h"


namespace OrthancStone
{
  class RtViewerCore :
    public IApplicationCore,
    public boost::enable_shared_from_this<RtViewerCore>,
    public New::TypedObserver<DicomVolumeImage::GeometryReadyMessage>,
    public New::TypedObserver<DicomVolumeImage::ContentUpdatedMessage>,
    public New::TypedObserver<DicomStructureSetReady>
  {
  private:
    class PlanesCursor;  // TODO Refactoring - Move to an external file + share with Stone Web viewer

    boost::shared_ptr<StoneApplication::Context>  context_;
    boost::shared_ptr<ViewportController>         axialController_;
    boost::shared_ptr<ViewportController>         sagittalController_;
    boost::shared_ptr<ViewportController>         coronalController_;

    boost::shared_ptr<DicomVolumeImage>                      ctVolume_;
    boost::shared_ptr<DicomVolumeImage>                      doseVolume_;

    boost::shared_ptr<OrthancSeriesVolumeProgressiveLoader>  ctLoader_;
    boost::shared_ptr<OrthancMultiframeVolumeLoader>         doseLoader_;
    boost::shared_ptr<DicomStructureSetLoader>               rtStructLoader_;

    boost::shared_ptr<PlanesCursor>   axialPlanes_;  // TODO Refactoring - Make this a plain object
    boost::shared_ptr<PlanesCursor>   sagittalPlanes_;  // TODO Refactoring - Make this a plain object
    boost::shared_ptr<PlanesCursor>   coronalPlanes_;  // TODO Refactoring - Make this a plain object

    std::unique_ptr<VolumeSceneLayerSource>  ctSource_;
    std::unique_ptr<VolumeSceneLayerSource>  doseSource_;
    std::unique_ptr<VolumeSceneLayerSource>  rtStructSource_;

    void Redraw(ViewportController& controller,
                PlanesCursor& cursor);

    void RedrawAllViewports();

    void ApplyWheel(ViewportController& controller,
                    PlanesCursor& planes,
                    MouseWheelDirection direction,
                    bool fast);

  protected:
    virtual void Handle(const OrthancStone::New::IObservable& source,
                        const DicomVolumeImage::GeometryReadyMessage& message) ORTHANC_OVERRIDE;

    virtual void Handle(const OrthancStone::New::IObservable& source,
                        const DicomVolumeImage::ContentUpdatedMessage& message) ORTHANC_OVERRIDE;

    virtual void Handle(const OrthancStone::New::IObservable& source,
                        const DicomStructureSetReady& message) ORTHANC_OVERRIDE;

    virtual void CreateComponents(const boost::shared_ptr<StoneApplication::Context>& context,
                                  const std::vector< boost::shared_ptr<ViewportController> >& controllers) ORTHANC_OVERRIDE;

    virtual void HandleKeyDown(const IEnvironment::ILock& environmentLock,
                               ViewportController& activeController,
                               char key) ORTHANC_OVERRIDE;

    virtual void HandleMouseWheel(const IEnvironment::ILock& environmentLock,
                                  ViewportController& activeController,
                                  MouseWheelDirection direction,
                                  bool fast) ORTHANC_OVERRIDE;

  public:
    void LoadFromOrthanc(const std::string& ctSeries,
                         const std::string& doseInstance,
                         const std::string& rtStructInstance);
  };
}
