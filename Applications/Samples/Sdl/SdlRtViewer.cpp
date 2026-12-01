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
#include "../Common/RtViewerCore.h"
#include "SdlStoneApplication.h"


namespace OrthancStone
{
  class Startup : public SdlStoneApplication::ICoreStartup
  {
  private:
    std::string            orthancUrl_;

  public:
    Startup(int argc, char* argv[]) :
      orthancUrl_("http://orthanc:orthanc@localhost:8043")
    {
    }

    const std::string& GetOrthancUrl() const
    {
      return orthancUrl_;
    }

    virtual void Start(IApplicationCore& core) ORTHANC_OVERRIDE
    {
      // Brain^TomoH - PatientID: 007
      dynamic_cast<RtViewerCore&>(core).LoadFromOrthanc("7a69e770-747a2d03-bb164de0-3eb88547-a8406e5d",
                                                        "f3dd68c4-1e3fd01d-1998d86f-49395353-b752f694",
                                                        "ef56d712-8cb3b61d-5bbcf2c4-828dfc5d-988f7ec2");
    }
  };
}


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
    std::unique_ptr<OrthancStone::Startup> startup(new OrthancStone::Startup(argc, argv));

    Orthanc::WebServiceParameters orthancWebService;
    orthancWebService.SetUrl(startup->GetOrthancUrl());

    OrthancStone::StoneApplication::Configuration configuration;
    configuration.SetRemoteOrthancParameters(orthancWebService);
    configuration.SetDicomCacheSize(128 * 1024 * 1024);  // TODO Refactoring - Remove this

    boost::shared_ptr<OrthancStone::IApplicationCore> core(new OrthancStone::RtViewerCore);

    OrthancStone::SdlStoneApplication app(configuration, core);
    app.OpenWindow("Axial", 800, 600, true /* use OpenGL */);
    app.OpenWindow("Sagittal", 800, 600, true /* use OpenGL */);
    app.OpenWindow("Coronal", 800, 600, true /* use OpenGL */);

    app.SetCoreStartup(startup.release());
    app.Run();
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
