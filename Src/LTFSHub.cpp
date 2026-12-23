/// @file       LTFSHub.cpp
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

// All includes are collected in one header
#include "LiveTraffic.h"

//
//MARK: FSHubConnection
//

// Constructor
FSHubConnection::FSHubConnection () :
LTFlightDataChannel(DR_CHANNEL_FSHUB, FSHUB_NAME)
{
    // purely informational
    urlName  = FSHUB_CHECK_NAME;
    urlLink  = FSHUB_CHECK_URL;
    urlPopup = FSHUB_CHECK_POPUP;
}


// virtual thread main function
void FSHubConnection::Main ()
{
    // This is a communication thread's main function, set thread's name and C locale
    ThreadSettings TS ("LT_FsHub", LC_ALL_MASK);
    
    while ( shallRun() ) {
        // LiveTraffic Top Level Exception Handling
        try {
            // basis for determining when to be called next
            tNextWakeup = std::chrono::steady_clock::now();
            
            // where are we right now?
            const positionTy pos (dataRefs.GetViewPos());
            
            // If the camera position is valid we can request data around it
            if (pos.isNormal()) {
                // fetch data and process it
                if (FetchAllData(pos) && ProcessFetchedData())
                        // reduce error count if processed successfully
                        // as a chance to appear OK in the long run
                        DecErrCnt();
                
                // Next wakeup is "refresh interval" from _now_
                tNextWakeup += std::chrono::seconds(dataRefs.GetFdRefreshIntvl());
            }
            else {
                // Camera position is yet invalid, retry in a second
                tNextWakeup += std::chrono::seconds(1);
            }
            
            // sleep for FD_REFRESH_INTVL or if woken up for termination
            // by condition variable trigger
            {
                std::unique_lock<std::mutex> lk(FDThreadSynchMutex);
                FDThreadSynchCV.wait_until(lk, tNextWakeup,
                                           [this]{return !shallRun();});
            }
            
        } catch (const std::exception& e) {
            LOG_MSG(logERR, ERR_TOP_LEVEL_EXCEPTION, e.what());
            IncErrCnt();
        } catch (...) {
            LOG_MSG(logERR, ERR_TOP_LEVEL_EXCEPTION, "(unknown type)");
            IncErrCnt();
        }
    }
}


// put together the URL to fetch based on current view position
std::string FSHubConnection::GetURL (const positionTy& pos)
{
    // Standard request to fetch planes:
    char url[128] = "";
    snprintf(url, sizeof(url),
             FSHUB_URL_ALL,
             pos.lat(), pos.lon(),
             dataRefs.GetFdStdDistance_nm());
    return std::string(url);
}


// update shared flight data structures with received flight data
bool FSHubConnection::ProcessFetchedData ()
{
    // any a/c filter defined for debugging purposes?
    std::string acFilter ( dataRefs.GetDebugAcFilter() );
    
    // Only proceed in case HTTP response was OK
    if (httpResponse != HTTP_OK) {
        IncErrCnt();
        return false;
    }
    
    // data is expected to be in netData string
    if ( !netDataPos ) {
        LOG_MSG(logERR, "No actual data received!");
        IncErrCnt();
        return false;
    }
    
    // now try to interpret it as JSON
    JSONRootPtr pRoot (netData);
    if (!pRoot) { LOG_MSG(logERR,ERR_JSON_PARSE); IncErrCnt(); return false; }
    
    // first get the structre's main object
    JSON_Object* pObj = json_object(pRoot.get());
    if (!pObj) { LOG_MSG(logERR,ERR_JSON_MAIN_OBJECT); IncErrCnt(); return false; }
    
    // --- Planes ---
    // We need to calculate distance to current camera later on
    const positionTy viewPos = dataRefs.GetViewPos();
    // Cut-off time: We ignore tracking data, which is "in the past" compared to simTime
    const double tsCutOff = dataRefs.GetSimTime();
    const double tsNow = double(time(nullptr));
    // Pilot name/id to skip
    const std::string& sPilotName = dataRefs.GetFSHubPilotName();
    long lPilotId = std::atol(sPilotName.c_str());
    const bool bHavePilotName = !sPilotName.empty();

    // fetch the aircraft array
    JSON_Array* pJAcList = json_object_get_array(pObj, FSHUB_AIRCRAFT_ARR);
    if (!pJAcList) {
        // a/c array not found: can just mean it is 'null' as in
        // the empty result set: {"time":1541978120,"states":null}
        JSON_Value* pJSONVal = json_object_get_value(pObj, FSHUB_AIRCRAFT_ARR);
        if (!pJSONVal || json_type(pJSONVal) != JSONNull) {
            // well...it is something else, so it is malformed, bail out
            LOG_MSG(logERR,ERR_JSON_ACLIST,FSHUB_AIRCRAFT_ARR);
            IncErrCnt();
            return false;
        }
    }
    // iterate all aircraft in the received flight data (can be 0)
    else for ( size_t i=0; i < json_array_get_count(pJAcList); i++ )
    {
        // get the aircraft
        JSON_Object* pJAc = json_array_get_object(pJAcList,i);
        if (!pJAc) {
            LOG_MSG(logERR,ERR_JSON_AC,i+1,FSHUB_AIRCRAFT_ARR);
            if (IncErrCnt())
                continue;
            else
                return false;
        }
        
        // the key: pilot ID
        LTFlightData::FDKeyTy fdKey;
        std::string sAcPilotName;
        const long lAcPilotId = jog_l(pJAc, FSHUB_PILOT_ID);
        // "1" is the anonymous pilot, there can be several 1s out there, so we need to map them to a private id
        if (lAcPilotId == FSHUB_ANONYM_PILOTID) {
            const std::string sFlightId = jog_s(pJAc, FSHUB_ID);
            const FDKeyAnonymIdTy& anonKey = mapAnonymousId[sFlightId];     // look up or generate anonymous unique key
            sAcPilotName = anonKey.anonymCall;
            fdKey.SetKey(LTFlightData::KEY_PRIVATE, anonKey.anonymId);
        }
        // regular pilot id to be used directly
        else {
            sAcPilotName = jog_s(pJAc, FSHUB_PILOT_NAME);
            fdKey.SetKey(LTFlightData::KEY_FSHUB, (unsigned long)lAcPilotId);
        }
        
        // not matching a/c filter? -> skip it
        if ((!acFilter.empty() && (fdKey != acFilter)) )
        {
            continue;
        }
        
        // matching pilot name/id? -> skip it
        if ((bHavePilotName && (sAcPilotName == sPilotName)) ||
            (lPilotId > 0   && (lAcPilotId   == lPilotId)))
        {
            continue;
        }
        
        // position time: we use "last_seen"
        double posTime = mktimefrac_string(jog_s(pJAc,FSHUB_POS_TIME));
        if (std::isnan(posTime))
            posTime = tsNow;
        if (posTime <= tsCutOff)
            continue;
        
        try {
            // from here on access to fdMap guarded by a mutex
            // until FD object is inserted and updated
            std::unique_lock<std::mutex> mapFdLock (mapFdMutex);
            
            // get the fd object from the map, key is the transpIcao
            // this fetches an existing or, if not existing, creates a new one
            LTFlightData& fd = mapFd[fdKey];
            
            // also get the data access lock once and for all
            // so following fetch/update calls only make quick recursive calls
            std::lock_guard<std::recursive_mutex> fdLock (fd.dataAccessMutex);
            // now that we have the detail lock we can release the global one
            mapFdLock.unlock();

            // completely new? fill key fields
            if ( fd.empty() )
                fd.SetKey(fdKey);
            
            // fill static data
            LTFlightData::FDStaticData stat;
            stat.call       = jog_s(pJAc, FSHUB_PLAN_CALL);
            if (stat.call.empty())                  // use pilot's name as Call Sign if not specifically set
                stat.call   = sAcPilotName;
            stat.op         = jog_s(pJAc, FSHUB_AIRLINE_NAME);
            stat.opIcao     = jog_s(pJAc, FSHUB_AIRLINE_ABBR);
            stat.acTypeIcao = jog_s(pJAc, FSHUB_AC_ICAO);
            if (!IsAcIcaoValid(stat.acTypeIcao))
                stat.acTypeIcao.clear();
            if (stat.acTypeIcao.empty()) {
                stat.acTypeIcao = jog_s(pJAc, FSHUB_AEROCONOMY_ICAO);
                if (!IsAcIcaoValid(stat.acTypeIcao))
                    stat.acTypeIcao.clear();
            }
            stat.mdl        = jog_s(pJAc, FSHUB_MODEL);
            stat.reg        = jog_s(pJAc, FSHUB_REG);
            stat.flight     = jog_s(pJAc, FSHUB_PLAN_FLIGHTNO);
            // flight plan (departure, destination)
            std::string s   = jog_s(pJAc, FSHUB_PLAN_DEPT);
            if (!s.empty())
                stat.stops.push_back(s);
            s               = jog_s(pJAc, FSHUB_PLAN_DEST);
            if (!s.empty()) {
                if (stat.stops.empty())             // no departure?
                    stat.stops.push_back("?");
                stat.stops.push_back(s);
            }
            // Slug / Link to open the flight on FsHub Radar
            if (lAcPilotId != FSHUB_ANONYM_PILOTID) {
                char buf[100];
                snprintf(buf, sizeof(buf), FSHUB_SLUG_FMT, lAcPilotId);
                stat.slug       = buf;
            }
            
            // dynamic data
            LTFlightData::FDDynamicData dyn;
            
            // non-positional dynamic data
            JSON_Object* pJPos = json_object_get_object(pJAc, FSHUB_POS);
            if (!pJPos) { LOG_MSG(logERR,ERR_JSON_PARSE); IncErrCnt(); return false; }
            dyn.radar.code =  (long)jog_sn(pJPos,   FSHUB_POS_SQUAWK);
            dyn.gnd =               jog_b(pJPos,    FSHUB_POS_GND);
            dyn.heading =           jog_n_nan(pJPos,FSHUB_POS_HEADING);
            dyn.spd =               jog_n(pJPos,    FSHUB_POS_SPEED_KT);
            dyn.ts =                posTime;
            dyn.pChannel =          this;
            
            // position
            positionTy pos (jog_n_nan(pJPos, FSHUB_POS_LAT),
                            jog_n_nan(pJPos, FSHUB_POS_LON),
                            dyn.gnd ? NAN : (jog_n_nan(pJPos, FSHUB_POS_ALT_FT) * M_per_FT),
                            posTime,
                            dyn.heading);
            pos.f.onGrnd = dyn.gnd ? GND_ON : GND_OFF;
            
            // Update static data
            fd.UpdateData(std::move(stat), pos.dist(viewPos));

            // position is rather important, we check for validity
            // (we do allow alt=NAN if on ground as we the rather determine altitude from scenery)
            if ( pos.isNormal(true) )
                fd.AddDynData(dyn, &pos);
            else
                LOG_MSG(logDEBUG,ERR_POS_UNNORMAL,fdKey.c_str(),pos.dbgTxt().c_str());
        } catch(const std::system_error& e) {
            LOG_MSG(logERR, ERR_LOCK_ERROR, "mapFd", e.what());
        }
    }
    
    // success
    return true;
}
