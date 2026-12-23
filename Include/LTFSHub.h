/// @file       LTFSHub.h
/// @brief      FsHub: Virtual Flights
/// @see        https://fshub.io/
/// @details    Defines FSHubConnection
///             - Provides a proper REST-conform URL\n
///             - Interprets the response and passes the tracking data on to LTFlightData.\n
/// @author     Birger Hoppe
/// @copyright  (c) 2026 Birger Hoppe
/// @copyright  Permission is hereby granted, free of charge, to any person obtaining a
///             copy of this software and associated documentation files (the "Software"),
///             to deal in the Software without restriction, including without limitation
///             the rights to use, copy, modify, merge, publish, distribute, sublicense,
///             and/or sell copies of the Software, and to permit persons to whom the
///             Software is furnished to do so, subject to the following conditions:\n
///             The above copyright notice and this permission notice shall be included in
///             all copies or substantial portions of the Software.\n
///             THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
///             IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
///             FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
///             AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
///             LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
///             OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
///             THE SOFTWARE.

#ifndef LTFSHub_h
#define LTFSHub_h

#include "LTChannel.h"

//MARK: FSHub Constants
#define FSHUB_CHECK_NAME        "FsHub Radar"
#define FSHUB_CHECK_URL         "https://fshub.io/radar"
#define FSHUB_CHECK_POPUP       "Check FsHub's activity"

#define FSHUB_NAME              "FsHub"
#define FSHUB_URL_ALL           "https://movements.api.fshub.io/scope/location/%.3f,%.3f/%d"    // lat, lon, dist_nm
#define FSHUB_SLUG_FMT          "http://fshub.io/radar?select=%ld"

#define FSHUB_AIRCRAFT_ARR      "flights"
#define FSHUB_ID                "id"
#define FSHUB_POS_TIME          "last_seen"
#define FSHUB_POS               "position"
#define FSHUB_POS_LAT               "lat"
#define FSHUB_POS_LON               "lng"
#define FSHUB_POS_ALT_FT            "altitude_ft"
#define FSHUB_POS_HEADING           "heading"
#define FSHUB_POS_SPEED_KT          "speed_tas_kts"
#define FSHUB_POS_GND               "on_ground"
#define FSHUB_POS_SQUAWK            "squawk"
#define FSHUB_AC_ICAO           "aircraft.icao"
#define FSHUB_AEROCONOMY_ICAO   "aeroconomy.icao"
#define FSHUB_MODEL             "aeroconomy.model"
#define FSHUB_REG               "aeroconomy.registration"
#define FSHUB_PILOT_ID          "pilot.id"
#define FSHUB_PILOT_NAME        "pilot.name"
#define FSHUB_AIRLINE_ABBR      "airline.abbr"
#define FSHUB_AIRLINE_NAME      "airline.name"
#define FSHUB_PLAN_CALL         "plan.callsign"
#define FSHUB_PLAN_FLIGHTNO     "plan.flight_no"
#define FSHUB_PLAN_DEPT         "plan.departure"
#define FSHUB_PLAN_DEST         "plan.arrival"

#define FSHUB_AC_ICAO_INVALID1  "****"
#define FSHUB_AC_ICAO_INVALID2  "????"
constexpr long FSHUB_ANONYM_PILOTID = 1;

//
//MARK: FSHubConnection
//
class FSHubConnection : public LTFlightDataChannel
{
protected:
    /// The map for mapping flight id to anonymous id, used for anonymous flights with pilot id 1
    std::map<std::string,FDKeyAnonymIdTy> mapAnonymousId;

public:
    FSHubConnection ();
    std::string GetURL (const positionTy& pos) override;
    bool ProcessFetchedData () override;
    
protected:
    void Main () override;          ///< virtual thread main function
    /// Is the provided a/c IACO one of the invalid ones or not?
    bool IsAcIcaoValid (const std::string& s) const
    { return (s != FSHUB_AC_ICAO_INVALID1) && (s != FSHUB_AC_ICAO_INVALID2); }
};

#endif  // LTFSHub_h
