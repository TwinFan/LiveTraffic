/// @file       SettingsUI.h
/// @brief      Defines the Settings window
/// @author     Birger Hoppe
/// @copyright  (c) 2018-2020 Birger Hoppe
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

#ifndef SettingsUI_h
#define SettingsUI_h

//
// Settings UI Main window
//

// Forward declarations for portable-file-dialog stuff, which we don't want to include in pre-compiled header
namespace pfd { class open_file; }
void pfd_open_file_deleter (pfd::open_file* p);

/// Settings dialog
class LTSettingsUI : public LTImgWindow
{
protected:
    /// Search filter
    char sFilter[50] = {0};

    // Channel: OpenSky
    /// smart pointer to the at most one System File Open Dialog
    std::unique_ptr<pfd::open_file, decltype(&pfd_open_file_deleter)> pfdOpenFile;
    std::string sOpenSkyClientId;           ///< OpenSky Network Client ID
    std::string sOpenSkySecret;             ///< OpenSky Network Secret
    bool bOpenSkySecretClearText = false;   ///< Is OpenSky pwd displayed clear text?
    
    // Channel: ADS-B Exchange
    enum {
        ADSBX_KEY_NO_ACTION = 0,    ///< no key test currently happening
        ADSBX_KEY_TESTING,          ///< key test underway
        ADSBX_KEY_FAILED,           ///< key test ended with failure
        ADSBX_KEY_SUCCESS,          ///< key test succeeded
    } eADSBExKeyTest = ADSBX_KEY_NO_ACTION;
    std::string sADSBExKeyEntry;    ///< current ADSBEx key entry
    bool bADSBExKeyClearText = false;   ///< Is ADSBEx key displayed clear text?

    // Channel: PlaneTrack (same key test states as ADS-B Exchange)
    int eTrackKeyTest = ADSBX_KEY_NO_ACTION;    ///< PlaneTrack key test state
    std::string sPlaneTrackKeyEntry;            ///< current PlaneTrack key entry
    bool bPlaneTrackKeyClearText = false;       ///< Is PlaneTrack key displayed clear text?
    
    // Channel: Open Glider Network
    /// buffers for editing of Flarm a/c type mappings
    std::array<std::string,14> aFlarmAcTys;
    
    // Channel: RealTraffic
    std::string sRTLicenseEntry;    ///< current RealTraffic license entry
    bool bRTLicClearText = false;   ///< Is RT License key displayed clear text?
    std::tm tmRTManTOfs = {};       ///< Manually configured time offset
    bool bRTModifyTOfs = false;     ///< Are we currently modifying the manual time offset?
    bool bRTZuluTime = false;       ///< Enter time as ZULU or Local?
    std::string sRTPort;            ///< RealTraffic traffic port
    
    // Channel: Navigraph
    bool bNvgrOpenVerifyUI = false; ///< Have we once opened the verify URI automatically?
    std::chrono::time_point<std::chrono::steady_clock> tNvgrReset;  ///< When to reset Nvgr Auth status?
    
    // Channel: FSCharter
    std::string sFSCUser;           ///< FSC user
    std::string sFSCPwd;            ///< FSC password
    bool bFSCPwdClearText = false;  ///< Is FSC pwd displayed clear text?
    
    // Channel: SayIntentions
    std::string sSIDisplayName;     ///< SayIntentions own display name
    
    // Channel: FsHub
    std::string sFSHubPilotName;    ///< FsHub own pilot name
    
    // Weather
    std::string txtManualMETAR;     ///< manually set METAR for fixed weather

    // CSL
    int cslActiveLn = -1;           ///< CSL path line currently being edited
    std::string cslEntry;           ///< buffer for current path editing
    bool bCslEntryExists = false;   ///< does the temporarily entered path exist?
    bool bSubDirsOpen = false;      ///< shall the subdir popup be reopened
    
    // CSL Add Entry
    std::string cslNew;             ///< buffer for new line entry
    bool bCslNewExists = false;     ///< does the newly entered path exist?
    bool bNewSubDirsOpen = false;   ///< shall the subdir popup be reopened
    
    // CSL Type
    std::string acTypeEntry;        ///< edit buffer for a/c type
    int acTypeOK = 0;               ///< -1 error, 0 untested, 1 OK
    std::string gndVehicleEntry;    ///< edit buffer for ground vehicle
    int gndVehicleOK = 0;           ///< -1 error, 0 untested, 1 OK
    std::string defLiveryEntry;     ///< edit buffer for default livery
    int defLiveryOK = 0;            ///< 0 unsaved, 1 saved

    // Advanced
    std::vector<std::string> vecSndDevs;    ///< List of possible sound devices
    float tsSndDevsLastUpd = 0.0f;  ///< when was that list updated last?

    // Debug options
    std::string txtDebugFilter;     ///< filter for single aircraft
    std::string txtFixAcType;       ///< fixed aircraft type
    std::string txtFixOp;           ///< fixed operator
    std::string txtFixCall;         ///< fixed call sign
    std::string txtFixLivery;       ///< fixed livery
    std::string txtAptDump;         ///< airport id for dumping
public:
    /// Constructor creates and displays the window
    LTSettingsUI();
    /// Destructor completely removes the window
    ~LTSettingsUI() override;

protected:
    /// Some setup before UI building starts, here text size calculations
    ImGuiWindowFlags_ beforeBegin() override;
    /// Main function to render the window's interface
    void buildInterface() override;

public:
    /// @brief Creates/opens/displays/hides/closes the settings window
    /// @param _force 0 - toggle, <0 force close, >0 force open
    /// @return Is displayed now?
    static bool ToggleDisplay (int _force = 0);
    /// Is the settings window currently displayed?
    static bool IsDisplayed ();
};

/// Shows the settings dialog

#endif /* SettingsUI_h */
