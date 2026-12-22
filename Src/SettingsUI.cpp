/// @file       SettingsUI.cpp
/// @brief      Implements the Settings window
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

#include "LiveTraffic.h"

// Portable System File Dialogs
#include "portable-file-dialogs.h"

//
// MARK: System File Dialogs
//

/// Deleter makes sure we kill the dialog before removing the object to avoid blocking
void pfd_open_file_deleter (pfd::open_file* p)
{
    if (p) {
        p->kill();
        delete p;
    }
}

//
// MARK: LTSettingsUI
//

// Defined in LTImgWindow.cpp:
void cfgSet (dataRefsLT idx, int v);

// Global static pointer to the one settings object
static LTSettingsUI* gpSettings = nullptr;

/// Window's title
constexpr const char* SUI_WND_TITLE = LIVE_TRAFFIC " Settings";
/// Resizing limits (minimum and maximum sizes)
const WndRect SUI_RESIZE_LIMITS = WndRect(300, 300, 99999, 99999);

static float SUI_LABEL_SIZE = NAN;              ///< Width of 1st column, which displays static labels
static float SUI_VALUE_SIZE = NAN;              ///< Ideal Width of 2nd column for text entry

// Constructor creates and displays the window
LTSettingsUI::LTSettingsUI () :
LTImgWindow(WND_MODE_FLOAT_CNT_VR,
            dataRefs.SUItransp ? WND_STYLE_HUD : WND_STYLE_SOLID,
            dataRefs.SUIrect),
// OpenSKy
pfdOpenFile(nullptr, pfd_open_file_deleter),
// If there is no ADSBEx key yet then display any new entry in clear text,
// If a key is already defined, then by default obscure it
sADSBExKeyEntry     (dataRefs.GetADSBExAPIKey()),
bADSBExKeyClearText (sADSBExKeyEntry.empty()),
sPlaneTrackKeyEntry (dataRefs.GetPlaneTrackAPIKey()),
bPlaneTrackKeyClearText (sPlaneTrackKeyEntry.empty()),
// Fill CSL type entry with current values
acTypeEntry     (dataRefs.GetDefaultAcIcaoType()),
gndVehicleEntry (dataRefs.GetDefaultCarIcaoType()),
defLiveryEntry  (dataRefs.GetDefaultLiveryAirline()),
// Fill debug entry texts with current values
txtDebugFilter  (dataRefs.GetDebugAcFilter()),
txtFixAcType    (dataRefs.cslFixAcIcaoType),
txtFixOp        (dataRefs.cslFixOpIcao),
txtFixCall      (dataRefs.cslFixCallSign),
txtFixLivery    (dataRefs.cslFixLivery)
{
    /// GNF_COUNT is not available in SettingsUI.h (due to order of include files), make _now_ sure that aFlarmAcTys has the correct size
    assert (aFlarmAcTys.size() == size_t(FAT_UAV)+1);
    
    // Fill Flarm aircraft types with current values
    for (size_t i = 0; i < aFlarmAcTys.size(); i++)
        aFlarmAcTys[i] = str_concat(dataRefs.aFlarmToIcaoAcTy[i], " ");
    
    // Fetch OpenSky credentials
    dataRefs.GetOpenSkyCredentials(sOpenSkyClientId, sOpenSkySecret);
    
    // Fetch RealTraffic license and port number
    sRTLicenseEntry = dataRefs.GetRTLicense();
    sRTPort = std::to_string(DataRefs::GetCfgInt(DR_CFG_RT_TRAFFIC_PORT));
    
    // Fetch FSC credentials
    dataRefs.GetFSCharterCredentials(sFSCUser, sFSCPwd);
    
    // Fetch SayIntentions configuration
    sSIDisplayName = dataRefs.GetSIDisplayName();
    
    // Fetch FsHub configuration
    sFSHubPilotName = dataRefs.GetFSHubPilotName();
    
    // Set up window basics
    SetWindowTitle(SUI_WND_TITLE);
    SetWindowResizingLimits(SUI_RESIZE_LIMITS.tl.x, SUI_RESIZE_LIMITS.tl.y,
                            SUI_RESIZE_LIMITS.br.x, SUI_RESIZE_LIMITS.br.y);
    SetVisible(true);
    
    // Define Help URL to open for generic Help (?) button
    szHelpURL = HELP_SETTINGS;
}

// Destructor completely removes the window
LTSettingsUI::~LTSettingsUI()
{
    // Save settings
    dataRefs.SaveConfigFile();
    // I am no longer...
    gpSettings = nullptr;
}


// Some setup before UI building starts, here text size calculations
ImGuiWindowFlags_ LTSettingsUI::beforeBegin()
{
    // Give parent class a chance for setup, too, e.g. colors
    ImGuiWindowFlags_ ret = LTImgWindow::beforeBegin();

    // If not yet done calculate some common widths
    if (std::isnan(SUI_LABEL_SIZE)) {
        /// Size of longest text plus some room for tree indenttion, rounded up to the next 10
        SUI_LABEL_SIZE = std::ceil(ImGui::CalcTextSize("_____OpenSky Network Master Data_").x / 10.0f) * 10.0f;
        SUI_VALUE_SIZE =
        ImGui::GetWidthIconBtn() +
        std::ceil(ImGui::CalcTextSize("_01234567890abcdefghijklmnopq").x / 10.0f) * 10.0f;
    }
    
    // Save latest screen size to configuration (if not popped out)
    if (!IsPoppedOut())
        dataRefs.SUIrect = GetCurrentWindowGeometry();
    
    return ret;
}

// Main function to render the window's interface
void LTSettingsUI::buildInterface()
{
    // --- Title Bar (only if created HUD-style) ---
    const bool bSelfDeco = (wndStyle == WND_STYLE_HUD) && !IsPoppedOut();
    if (bSelfDeco)
        buildTitleBar(SUI_WND_TITLE);
    
    // "Open all" and "Close all" buttons
    int nOpCl = 0;          // 3 states: -1 close, 0 do nothing, 1 open
    if (ImGui::ButtonTooltip(ICON_FA_ANGLE_DOUBLE_DOWN, "Open all sections"))
        nOpCl = 1;
    ImGui::SameLine();
    if (ImGui::ButtonTooltip(ICON_FA_ANGLE_DOUBLE_UP, "Close all sections"))
        nOpCl = -1;
    ImGui::SameLine();
    
    // Search a setting
    // If there is a search text then the tree nodes will be suppressed,
    // and only matching config items are shown
    ImGui::InputTextWithHint("##SearchText", ICON_FA_SEARCH " Search Settings", sFilter, IM_ARRAYSIZE(sFilter),
                             ImGuiInputTextFlags_CharsUppercase);
    if (*sFilter) {
        ImGui::SameLine();
        if (ImGui::ButtonTooltip(ICON_FA_TIMES, "Remove filter"))
            sFilter[0]=0;
    }

    // Help and some occasional window buttons, if they aren't already in the self-decorated title bar
    if (!bSelfDeco) {
        ImGui::SameLine();
        buildWndButtons();
    }
    
    // --- Start the table, which will hold our values
    const unsigned COL_TBL_BG = IM_COL32(0x1E,0x2A,0x3A,0xFF);
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight, COL_TBL_BG);
    ImGui::PushStyleColor(ImGuiCol_TableRowBg,    IM_COL32_BLACK_TRANS);
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, IM_COL32_BLACK_TRANS);

    // minimum 2 columns, in wider windows we allow for more columns dynamically
    const int nCol = std::max (2, int(ImGui::GetContentRegionAvail().x / (SUI_LABEL_SIZE+SUI_VALUE_SIZE)) * 2);
    if (ImGui::BeginTable("Settings", nCol,
                          ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_BordersInnerH))
    {
        const float fSmallWidth = ImGui::CalcTextSize("ABCDEF__").x;

        // Set up the columns of the table
        for (int i = 0; i < nCol; i += 2) {
            ImGui::TableSetupColumn("Item",  ImGuiTableColumnFlags_WidthFixed   | ImGuiTableColumnFlags_NoSort, SUI_LABEL_SIZE);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoSort);
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        
        // MARK: --- Basics ---
        if (ImGui::TreeNodeHelp("Basics", nCol,
                                HELP_SET_BASICS, "Open Help on Basics in Browser",
                                sFilter, nOpCl,
                                ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
        {
            ImGui::FilteredCfgCheckbox("Show Live Aircraft",    sFilter, DR_CFG_AIRCRAFT_DISPLAYED,     "Main switch to enable display of live traffic");
            ImGui::FilteredCfgCheckbox("Auto Start",            sFilter, DR_CFG_AUTO_START,             "Show Live Aircraft automatically after start of X-Plane?");

            ImGui::FilteredCfgNumber("Master Volume",           sFilter, DR_CFG_MASTER_VOLUME, 0, 200, 10, "%d %%");
            
            // auto-open and warning if any of these values are set as they limit what's shown
            const bool bSomeRestrict = dataRefs.IsAIonRequest() || dataRefs.IsAINotOnGnd() || dataRefs.WarnAutoHiding() ||
                                       dataRefs.ShallUseExternalCamera() || dataRefs.GetRemoteSupport() < 0;
            if (bSomeRestrict)
                ImGui::SetNextItemOpen(true, ImGuiCond_Appearing);
            if (ImGui::TreeNodeLinkHelp("Cooperation", nCol,
                                        bSomeRestrict ? ICON_FA_EXCLAMATION_TRIANGLE : nullptr, nullptr,
                                        "Some options are active, restricting displayed traffic, TCAS, or functionality!",
                                        HELP_SET_BASICS, "Open Help on Basics in Browser",
                                        sFilter, nOpCl, ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgCheckbox("TCAS on request only",   sFilter, DR_CFG_AI_ON_REQUEST,     "Do not take over control of TCAS automatically, but only via menu 'TCAS controlled'");
                ImGui::FilteredCfgCheckbox("No TCAS/AI for ground a/c", sFilter, DR_CFG_AI_NOT_ON_GND,  "Aircraft on the ground will not be reported to TCAS or AI/multiplayer interfaces");
                ImGui::FilteredCfgCheckbox("Hide a/c while taxiing", sFilter, DR_CFG_HIDE_TAXIING,      "Hide aircraft in phase 'Taxi'");
                ImGui::FilteredCfgCheckbox("Hide a/c while parking", sFilter, DR_CFG_HIDE_PARKING,      "Hide aircraft parking at a gate or ramp position");
                ImGui::FilteredCfgCheckbox("Hide all a/c during Pause/Replay", sFilter, DR_CFG_HIDE_PAUSED_REPLAY,    "Hide all aircraft while Paused or in Replay mode");
                ImGui::FilteredCfgNumber("No aircraft below", sFilter, DR_CFG_HIDE_BELOW_AGL, 0, 10000, 100, "%d ft AGL");
                ImGui::FilteredCfgNumber("Hide ground a/c closer than", sFilter, DR_CFG_HIDE_NEARBY_GND, 0, 500, 10, "%d m");
                ImGui::FilteredCfgNumber("Hide airborne a/c closer than", sFilter, DR_CFG_HIDE_NEARBY_AIR, 0, 5000, 100, "%d m");
                ImGui::FilteredCfgCheckbox("Hide static objects", sFilter, DR_CFG_HIDE_STATIC_TWR,      "Do not display static objects like towers");
                ImGui::FilteredCfgCheckbox("Keep parked aircraft", sFilter, DR_CHANNEL_SYNTHETIC,
                                           "Keep parked aircraft in their parking position even when no live tracking data is available any longer.");
                ImGui::FilteredCfgCheckbox("Use 3rd party camera", sFilter, DR_CFG_EXTERNAL_CAMERA, "Don't activate LiveTraffic's camera view when clicking the camera button\nbut expect a 3rd party camera plugin to spring on instead");
                if (ImGui::FilteredLabel("XPMP2 Remote Client support", sFilter)) {
                    const float cbWidth = ImGui::CalcTextSize("Auto Detect (default)_____").x;
                    ImGui::SetNextItemWidth(cbWidth);
                    int n = 1 - std::clamp<int>(dataRefs.GetRemoteSupport(),-1,1);  // this turns the order around: 0 - on, 1 - Auto, 2 - Off
                    if (ImGui::Combo("##RemoteSupport", &n, "Always On\0Auto Detect (default)\0Off\0", 5))
                        DATA_REFS_LT[DR_CFG_REMOTE_SUPPORT].setData(1-n);
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }

            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        }

        // MARK: --- Input Channels ---
        if (ImGui::TreeNodeLinkHelp("Input Channels", nCol,
                                    (!LTFlightDataAnyTrackingChEnabled() || LTFlightDataAnyChInvalid()) ? ICON_FA_EXCLAMATION_TRIANGLE : nullptr, nullptr,
                                    LTFlightDataAnyChInvalid() ? ERR_CH_INACTIVE1 : ERR_CH_NONE_ACTIVE1,
                                    HELP_SET_INPUT_CH, "Open Help on Channels in Browser",
                                    sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
        {
            // --- Restart inactive channels ---
            if (LTFlightDataAnyChInvalid())
            {
                if (ImGui::FilteredLabel(ICON_FA_EXCLAMATION_TRIANGLE " There are stopped channels:", sFilter)) {
                    if (ImGui::ButtonTooltip(ICON_FA_UNDO " Restart Stopped Channels", "Restarts all channels that got temporarily inactivated"))
                        LTFlightDataRestartInvalidChs();
                    ImGui::TableNextColumn();
                }
            }
            
            // --- adsb.fi ---
            if (ImGui::TreeNodeCbxLinkHelp(ADSBFI_NAME, nCol,
                                           DR_CHANNEL_ADSB_FI_ONLINE, "Connect to adsb.fi for tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " ADSBFI_CHECK_NAME,
                                           ADSBFI_CHECK_URL,
                                           ADSBFI_CHECK_POPUP,
                                           HELP_SET_CH_ADSBFI, "Open Help on adsb.fi in Browser",
                                           sFilter, nOpCl))
            {
                // adsb.fi's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (const LTChannel* pADSBfiCh = LTFlightDataGetCh(DR_CHANNEL_ADSB_FI_ONLINE)) {
                        ImGui::TextWrapped("%s", pADSBfiCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- OpenSky ---
            if (ImGui::TreeNodeCbxLinkHelp(OPSKY_NAME, nCol,
                                           DR_CHANNEL_OPEN_SKY_ONLINE, "Enable OpenSky tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " OPSKY_CHECK_NAME,
                                           OPSKY_CHECK_URL,
                                           OPSKY_CHECK_POPUP,
                                           HELP_SET_CH_OPENSKY, "Open Help on OpenSky in Browser",
                                           sFilter, nOpCl))
            {
                bool bDoSave = false;               // shall the "Save" be executed?
                OpenSkyConnection* pOpenSkyCh = dynamic_cast<OpenSkyConnection*>(LTFlightDataGetCh(DR_CHANNEL_OPEN_SKY_ONLINE));
                
                ImGui::FilteredCfgCheckbox(OPSKY_MDF_NAME, sFilter, DR_CHANNEL_OPEN_SKY_AC_MASTERFILE, "Download aircraft database from OpenSky and use it for master data like type, registration...");
                ImGui::FilteredCfgCheckbox(OPSKY_MD_NAME, sFilter, DR_CHANNEL_OPEN_SKY_AC_MASTERDATA, "Query OpenSky for route information (departure, destination airports) by call sign.");

                // Hint that registered users have more allowed requests
                if (!*sFilter && (sOpenSkyClientId.empty() || sOpenSkySecret.empty())) {
                    ImGui::ButtonURL(ICON_FA_EXTERNAL_LINK_SQUARE_ALT " Registration",
                                     "https://opensky-network.org/login?view=registration",
                                     "Opens OpenSky Network's user registration page");
                    ImGui::TableNextColumn();
                    ImGui::TextWrapped("%s", "Using a registered user allows for more requests to OpenSky per day. After regstration, "
                                       "you need to go to your OpenSky Network Account page and retrieve you personal API Client credentials.");
                    ImGui::TableNextColumn();
                }
                
                // Offer to read Client ID/Secret from the downloaded JSON file
                // if we have file dialogs available
                if (pfd::settings::available() &&
                    ImGui::FilteredLabel("Read Credentials File", sFilter)) {
                    // File dialog is being shown?
                    if (pfdOpenFile) {
                        // User has made choice in the file dialog?
                        if (pfdOpenFile->ready()) {
                            std::vector<std::string> vFiles = pfdOpenFile->result();
                            // Any file selected? -> Process it and if successful enable OpenSky
                            if (!vFiles.empty()) {
                                ImGuiContext* pCtxt = ImGui::GetCurrentContext();                           // SHOW_MSG can affect context
                                if (OpenSkyConnection::ProcessCredentialsJson(vFiles.front(),
                                                                              sOpenSkyClientId,
                                                                              sOpenSkySecret))
                                {
                                    // Let's save the new credentials later on
                                    bDoSave = true;
                                    SHOW_MSG(logMSG, "OpenSky credentials read successfully, will be tried now");
                                }
                                else {
                                    SHOW_MSG(logERR, "Could not read OpenSky credentials from '%s'",
                                             vFiles.front().c_str());
                                }
                                ImGui::SetCurrentContext(pCtxt);
                            }
                            pfdOpenFile.reset();
                        }
                        // Dialog open(ing) and user has not yet made a choice
                        else {
                            ImGui::TextUnformatted("File dialog is open...");
                        }
                    }
                    // show button to open system file dialog
                    else
                    {
                        if (ImGui::ButtonTooltip("Find credentials.json...",
                                                 "Opens a file open dialog for you to find the downloaded file 'credentials.json'"))
                        {
                            pfd::settings::verbose(true);
                            pfdOpenFile.reset(new pfd::open_file("Find OpenSky's credentials.json",
                                                                 GetDefaultDownloadDir(),
                                                                 { "credentials.json", "credentials.json",
                                "All JSON", "*.json",
                                "All Files", "*"},
                                                                 pfd::opt::none));
                        }
                        ImGui::SameLine();
                        ImGui::TextUnformatted(" to read Client Id/Secret from it");
                    }
                    
                    ImGui::TableNextColumn();
                }
                
                // Client ID
                if (ImGui::FilteredLabel("Client ID", sFilter)) {
                    ImGui::Indent(ImGui::GetWidthIconBtn(true));
                    ImGui::InputTextWithHint("##OpenSkyClientID",
                                             "OpenSky Client ID",
                                             &sOpenSkyClientId);
                    ImGui::Unindent(ImGui::GetWidthIconBtn(true));
                    
                    ImGui::TableNextColumn();
                }
                
                // Client Secret
                if (ImGui::FilteredLabel("Client Secret", sFilter)) {
                    // "Eye" button changes password flag
                    ImGui::Selectable(ICON_FA_EYE "##OpenSkySecretVisible", &bOpenSkySecretClearText,
                                      ImGuiSelectableFlags_None, ImVec2(ImGui::GetWidthIconBtn(),0));
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", "Show/Hide client secret");
                    ImGui::SameLine();  // make text entry the size of the remaining space in cell, but not larger
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                    ImGui::InputTextWithHint("##OpenSkyClientSecret",
                                             "Enter or paste OpenSky Client Secret",
                                             &sOpenSkySecret,
                                             // clear text or password mode?
                                             (bOpenSkySecretClearText ? ImGuiInputTextFlags_None     : ImGuiInputTextFlags_Password));
                    ImGui::TableNextColumn();
                }
                
                // Save button
                if (!*sFilter) {
                    ImGui::TableNextColumn();
                    if (ImGui::ButtonTooltip(ICON_FA_SAVE " Save and Try", "Saves the credentials and activates the channel"))
                        bDoSave = true;
                    ImGui::TableNextColumn();
                }
                
                // OpenSky's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (pOpenSkyCh) {
                        ImGui::TextWrapped("%s", pOpenSkyCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                // Do the Save?
                if (bDoSave) {
                    dataRefs.SetOpenSkyClient(sOpenSkyClientId);
                    dataRefs.SetOpenSkySecret(sOpenSkySecret);
                    if (pOpenSkyCh) {
                        pOpenSkyCh->ResetStatus();              // try getting a (new) access token
                        pOpenSkyCh->SetValid(true,false);
                    }
                    dataRefs.SetChannelEnabled(DR_CHANNEL_OPEN_SKY_ONLINE, true);
                    bOpenSkySecretClearText = false;           // and hide the pwd now
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- Open Glider Network ---
            if (ImGui::TreeNodeCbxLinkHelp(OPGLIDER_NAME, nCol,
                                           DR_CHANNEL_OPEN_GLIDER_NET, "Enable OGN tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " "  OPGLIDER_CHECK_NAME,
                                           OPGLIDER_CHECK_URL,
                                           OPGLIDER_CHECK_POPUP,
                                           HELP_SET_CH_OPENGLIDER, "Open Help on Open Glider Network in Browser",
                                           sFilter, nOpCl))
            {
                // OGN's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (const LTChannel* pOGNCh = LTFlightDataGetCh(DR_CHANNEL_OPEN_GLIDER_NET)) {
                        ImGui::TextWrapped("%s", pOGNCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) {
                    ImGui::TextUnformatted("Flarm A/c Types");
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted("Map FLARM's aircraft types to one or more ICAO types for model matching:");
                    ImGui::TableNextColumn();
                }
                
                // One edit field for each Flarm aircraft type
                for (size_t i = 0; i < aFlarmAcTys.size(); i++) {
                    // Flarm Aircraft Type in human readable text
                    if (ImGui::FilteredLabel(OGNGetAcTypeName(FlarmAircraftTy(i)), sFilter)) {
                        ImGui::PushID(int(i));
                        
                        // Warning if text entry too short
                        if (aFlarmAcTys[i].length() < 2) {
                            ImGui::TablePrevCell();
                            ImGui::Indicator(false, "", "Too short a text to serve as ICAO aircraft type");
                            ImGui::TableNextColumn();
                        }
                        
                        // Edit field for entering ICAO aircraft type(s)
                        ImGui::SetNextItemWidth(2 * fSmallWidth);
                        ImGui::InputText("", &aFlarmAcTys[i], ImGuiInputTextFlags_CharsUppercase);
                        if (ImGui::IsItemDeactivatedAfterEdit()) {
                            // definition changed, process it if it contains 2 chars or more
                            if (aFlarmAcTys[i].length() >= 2)
                                // set the array of values in the dataRefs, then read it back into our edit variable, formatted with a standard space separator
                                dataRefs.aFlarmToIcaoAcTy[i] = str_tokenize(aFlarmAcTys[i], " ,;/");
                        }
                        
                        // Undo change if not confirmed with Enter, also refreshes after Enter
                        if (ImGui::IsItemDeactivatedAfterEdit())
                            aFlarmAcTys[i] = str_concat(dataRefs.aFlarmToIcaoAcTy[i], " ");
                        else if (ImGui::IsItemActive()) {
                            ImGui::SameLine();
                            ImGui::TextUnformatted("Press [Enter] to save");
                        }
                        
                        ImGui::TableNextColumn();
                        ImGui::PopID();
                    } // if Flarm type visible
                } // for all Flarm types
                
                // User alternate Request/Reply way of requesting tracking data
                ImGui::FilteredCfgCheckbox("Use alternate connection", sFilter, DR_CFG_OGN_USE_REQUREPL, "Switches to requesting OGN tracking data via HTTP requests instead of receiving push information from an APRS connection.");
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- Airplanes.live ---
            if (ImGui::TreeNodeCbxLinkHelp(AIRPLANES_NAME, nCol,
                                           DR_CHANNEL_AIRPLANES_LIVE, "Connect to Airplanes.live for tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " AIRPLANES_CHECK_NAME,
                                           AIRPLANES_CHECK_URL,
                                           AIRPLANES_CHECK_POPUP,
                                           HELP_SET_CH_AIRPLANES, "Open Help on Airplanes.live in Browser",
                                           sFilter, nOpCl))
            {
                // Airplanes.live's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (const LTChannel* pAirplanesCh = LTFlightDataGetCh(DR_CHANNEL_AIRPLANES_LIVE)) {
                        ImGui::TextWrapped("%s", pAirplanesCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- ADSBHub ---
            const bool bWasADSBHubEnabled = dataRefs.IsChannelEnabled(DR_CHANNEL_ADSB_HUB);
            if (ImGui::TreeNodeCbxLinkHelp(ADSBHUB_NAME, nCol,
                                           DR_CHANNEL_ADSB_HUB, "Connect to ADSBHub for tracking data, requires feeder setup",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " ADSBHUB_CHECK_NAME,
                                           ADSBHUB_CHECK_URL,
                                           ADSBHUB_CHECK_POPUP,
                                           HELP_SET_CH_ADSBHUB, "Open Help on ADSBHub in Browser",
                                           sFilter, nOpCl))
            {
                // If ADSBHub has just been enabled then, as a courtesy,
                // we also make sure that OpenSky Masterdata File is enabled as it doesn't send a/c type info
                if (!bWasADSBHubEnabled && dataRefs.IsChannelEnabled(DR_CHANNEL_ADSB_HUB)) {
                    dataRefs.SetChannelEnabled(DR_CHANNEL_OPEN_SKY_AC_MASTERFILE, true);
                }
                
                // ADSBHub's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (const LTChannel* pADSBHubCh = LTFlightDataGetCh(DR_CHANNEL_ADSB_HUB)) {
                        ImGui::TextWrapped("%s", pADSBHubCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }

            // --- RealTraffic ---
            if (ImGui::TreeNodeCbxLinkHelp(REALTRAFFIC_NAME, nCol,
                                           DR_CHANNEL_REAL_TRAFFIC_ONLINE,
                                           "Enable RealTraffic tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " RT_CHECK_NAME,
                                           RT_CHECK_URL,
                                           RT_CHECK_POPUP,
                                           HELP_SET_CH_REALTRAFFIC, "Open Help on RealTraffic in Browser",
                                           sFilter, nOpCl))
            {
                // Also check if the channel thread is actually running (more robust than just checking enabled state)
                LTChannel* pRTCh = LTFlightDataGetCh(DR_CHANNEL_REAL_TRAFFIC_ONLINE);
                const bool bRTRunning = dataRefs.IsChannelEnabled(DR_CHANNEL_REAL_TRAFFIC_ONLINE) || pRTCh->isRunning();

                // Connection Type: Direct API or RealTraffic Application
                if (ImGui::FilteredLabel("Connection Type", sFilter)) {
                    int n = dataRefs.GetRTConnType();
                    // Disable combo while channel is active or thread is still running - user must disable channel first and wait for it to stop
                    if (bRTRunning) {
                        // Show current mode as text (non-editable) when channel is running
                        ImGui::TextUnformatted(n == RT_CONN_REQU_REPL ? "RealTraffic Direct API" : "RealTraffic Application");
                        ImGui::SameLine();
                        ImGui::TextDisabled("%s", "(Disable channel to change mode)");
                    } else {
                        const float cbWidth = ImGui::CalcTextSize("RealTraffic Direct API (enter license below)_____").x;
                        ImGui::SetNextItemWidth(cbWidth);
                        if (ImGui::Combo("##RTConnType", &n, "RealTraffic Direct API (enter license below)\0RealTraffic Application\0", 3)) {
                            DATA_REFS_LT[DR_CFG_RT_CONNECT_TYPE].setData(n);
                        }
                    }
                    ImGui::TableNextColumn();
                }

                // License - only shown for Direct API mode
                if (dataRefs.GetRTConnType() == RT_CONN_REQU_REPL) {
                    if (ImGui::FilteredLabel("RealTraffic Token/License", sFilter)) {
                        // "Eye" button changes password flag
                        ImGui::Selectable(ICON_FA_EYE "##RTLicenseVisible", &bRTLicClearText,
                                          ImGuiSelectableFlags_None, ImVec2(ImGui::GetWidthIconBtn(),0));
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", "Show/Hide token/license");
                        ImGui::SameLine();  // make text entry the size of the remaining space in cell, but not larger
                        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                        ImGui::InputTextWithHint("##RealTrafficLicense",
                                                 "Enter or paste RealTraffic token or license key to use Direct API",
                                                 &sRTLicenseEntry,
                                                 // clear text or password mode?
                                                 (bRTLicClearText ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_Password) |
                                                 // prohibit changes to the license while channel on or thread running
                                                 (bRTRunning ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None));

                        // Save button or hint how to change
                        if (bRTRunning) {
                            ImGui::TextUnformatted(bRTRunning ? "Stop channel to change license." : "Disable the channel first if you want to change the license.");
                        } else {
                            if (ImGui::ButtonTooltip(ICON_FA_SAVE " Save and Try", "Saves the license and activates the channel")) {
                                dataRefs.SetRTLicense(sRTLicenseEntry);                                     // Save license
                                if (pRTCh)                                                                  // Set channel back to valid
                                    pRTCh->SetValid(true,false);
                                dataRefs.SetChannelEnabled(DR_CHANNEL_REAL_TRAFFIC_ONLINE, true);           // ...and enable it
                                bRTLicClearText = false;                                                    // and hide the license now
                            }
                        }
                        ImGui::TableNextColumn();
                    }
                }
                
                // Historic Data
                if (ImGui::FilteredLabel("Request Historic Data", sFilter)) {
                    float cbWidth = ImGui::CalcTextSize("Use live data, not historic_____").x;
                    ImGui::SetNextItemWidth(cbWidth);
                    int n = dataRefs.GetRTSTC();
                    if (ImGui::Combo("##RTSTC", &n, "Use live data, not historic\0Configure date manually\0Send simulator time\0", 3))
                        DATA_REFS_LT[DR_CFG_RT_SIM_TIME_CTRL].setData(n);
                    
                    // Manually configured date
                    if (SimTimeCtrlTy(n) == STC_SIM_TIME_MANUALLY) {
                        char s[50];
                        const std::time_t tNow = std::time(nullptr);
                        const std::time_t tOfs = tNow - (std::time_t)dataRefs.GetRTManTOfs()*60;
                        int bNewZulu = bRTZuluTime;
                        ImGui::SetNextItemWidth(75);
                        ImGui::Combo("##RTZulu", &bNewZulu, "Local\0Zulu\0");
                        const std::tm tmOfs = bNewZulu ? *std::gmtime(&tOfs) : *std::localtime(&tOfs);
                        if (!bRTModifyTOfs) {                                   // not currently modifying the time offset
                            ImGui::SameLine();
                            std::strftime(s, sizeof(s), "%d-%b-%Y %H:%M", &tmOfs);
                            ImGui::TextUnformatted(s);
                            ImGui::SameLine();
                            if (ImGui::Button("Modify")) {
                                bRTModifyTOfs = true;
                                tmRTManTOfs.tm_mday = 0;                        // make sure the timestamp-to-be-edited is refreshed according to relative time passed
                            }
                        } else {                                                // modifying the manual time offset
                            if (!tmRTManTOfs.tm_mday)                           // first time edit?
                                tmRTManTOfs = tmOfs;
                            std::time_t tCurr =                             // time as per current GUI entries
                            bRTZuluTime ? mktime_utc(tmRTManTOfs) : std::mktime(&tmRTManTOfs);
                            if (bool(bNewZulu) != bRTZuluTime)                  // just switch Local<->Zulu? -> convert the GUI entries
                                tmRTManTOfs = bNewZulu ? *std::gmtime(&tCurr) : *std::localtime(&tCurr);
                            ImGui::SameLine();
                            n = tmRTManTOfs.tm_mday - 1;
                            ImGui::SetNextItemWidth(50);
                            if (ImGui::Combo("##RTDay", &n, "01\0""02\0""03\0""04\0""05\0""06\0""07\0""08\0""09\0""10\0""11\0""12\0""13\0""14\0""15\0""16\0""17\0""18\0""19\0""20\0""21\0""22\0""23\0""24\0""25\0""26\0""27\0""28\0""29\0""30\0""31\0", 10))
                                tmRTManTOfs.tm_mday = n+1;
                            ImGui::SameLine();
                            ImGui::SetNextItemWidth(50);
                            ImGui::Combo("##RTMonth", &tmRTManTOfs.tm_mon, "Jan\0Feb\0Mar\0Apr\0May\0Jun\0Jul\0Aug\0Sep\0Oct\0Nov\0Dec\0", 12);
                            ImGui::SameLine();
                            std::tm tmNow = *std::localtime(&tNow);             // Year: this one and the previous
                            snprintf(s, sizeof(s), "%d_%d_", tmNow.tm_year+1899, tmNow.tm_year+1900);
                            s[4] = 0;
                            s[9] = 0;
                            n = tmRTManTOfs.tm_year == tmNow.tm_year ? 1 : 0;
                            ImGui::SetNextItemWidth(75);
                            if (ImGui::Combo("##RTYear", &n, s, 2))
                                tmRTManTOfs.tm_year = n ? tmNow.tm_year : tmNow.tm_year-1;
                            ImGui::SameLine();
                            ImGui::Spacing();
                            ImGui::SameLine();
                            ImGui::SetNextItemWidth(50);
                            ImGui::Combo("##RTHour", &tmRTManTOfs.tm_hour, "00\0""01\0""02\0""03\0""04\0""05\0""06\0""07\0""08\0""09\0""10\0""11\0""12\0""13\0""14\0""15\0""16\0""17\0""18\0""19\0""20\0""21\0""22\0""23\0", 10);
                            ImGui::SameLine();
                            ImGui::TextUnformatted(":");
                            ImGui::SameLine();
                            n = tmRTManTOfs.tm_min / 5;
                            ImGui::SetNextItemWidth(50);
                            if (ImGui::Combo("##RTMinute", &n, "00\0""05\0""10\0""15\0""20\0""25\0""30\0""35\0""40\0""45\0""50\0""55\0", 12))
                                tmRTManTOfs.tm_min = n * 5;
                            ImGui::SameLine();
                            if (tCurr < tNow - 60) {                            // Current entry is in the past?
                                if (ImGui::Button("Save")) {
                                    const int tManOfs = int((tNow - tCurr + 59L) / 60L);
                                    DATA_REFS_LT[DR_CFG_RT_MAN_TOFFSET].setData(tManOfs);
                                    bRTModifyTOfs = false;
                                }
                            } else {
                                ImGui::TextUnformatted("(Invalid: Must be in the past)");
                            }
                        }
                        bRTZuluTime = bNewZulu;                                 // Save the Zulu/Local setting now
                    }
                    
                    ImGui::TableNextColumn();
                }

                // RealTraffic's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (pRTCh) {
                        ImGui::TextWrapped("%s", pRTCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- Navigraph / Flightradar24 ---
            if (ImGui::TreeNodeCbxLinkHelp(NVGR_NAME, nCol,
                                           DR_CHANNEL_NVGR_FR24, "Connect to Navigraph for Flightradar24 tracking data, requires Navigraph Unlimited",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " NVGR_CHECK_NAME,
                                           NVGR_CHECK_URL,
                                           NVGR_CHECK_POPUP,
                                           HELP_SET_CH_NAVIGRAPH, "Open Help on Navigraph in Browser",
                                           sFilter, nOpCl))
            {
                if (NvgrFR24Connection::IsBuiltIn()) {
                    // Reset the UI status some time after completion, so we can start over?
                    if (tNvgrReset.time_since_epoch().count() > 0 &&
                        std::chrono::steady_clock::now() >=  tNvgrReset)
                    {
                        NvgrFR24Connection::AuthInit();
                        bNvgrOpenVerifyUI = false;
                        tNvgrReset = std::chrono::time_point<std::chrono::steady_clock>();
                    }
                    
                    // The button that runs the Device Authorization
                    if (ImGui::FilteredLabel("Authorization", sFilter)) {
                        // Pre-calculate the button size, so different versions of the button always take up the same space
                        static ImVec2 sizeAuthBtn (ImGui::CalcTextSize(ICON_FA_POWER_OFF " Re-Authorize LiveTraffic again").x * 1.5f,
                                                   0.0f);  // Let button decide height
                        // The Auth Process is driven by NvgrFR24Connection, we're just the UI
                        const NvgrFR24Connection::DevAuthUI ui = NvgrFR24Connection::AuthGetUI();
                        switch (ui) {
                            // Well...show nothing is easy
                            case NvgrFR24Connection::NVGR_AUTH_UI_NOTHING:
                                break;

                            // We need a button to start the process
                            case NvgrFR24Connection::NVGR_AUTH_UI_REAUTH:
                            case NvgrFR24Connection::NVGR_AUTH_UI_REAUTH_NEED_UNLIMITED:
                                ImGui::TextWrapped(ui == NvgrFR24Connection::NVGR_AUTH_UI_REAUTH_NEED_UNLIMITED ?
                                                   "LiveTraffic is authorized, but you need a Navigraph Unlimited subscription to receive traffic data!" :
                                                   "LiveTraffic is successfully authorized.");
                                [[fallthrough]];
                            case NvgrFR24Connection::NVGR_AUTH_UI_AUTH:
                                if (ImGui::ButtonTooltip(ui == NvgrFR24Connection::NVGR_AUTH_UI_AUTH ? ICON_FA_POWER_OFF " Authorize LiveTraffic" : ICON_FA_POWER_OFF " Re-Authorize LiveTraffic again",
                                                         "Asks you to authorize LiveTraffic to use your Navigraph account to query live traffic data",
                                                         IM_COL32(1,1,1,0), IM_COL32(1,1,1,0), sizeAuthBtn))
                                {
                                    NvgrFR24Connection::AuthStartProcess();
                                }
                                break;
                                
                            // Just wait a second...server's busy
                            case NvgrFR24Connection::NVGR_AUTH_UI_WAIT:
                                ImGui::BeginDisabled();
                                ImGui::Button(ICON_FA_SPINNER " ...wait a second...", sizeAuthBtn);
                                ImGui::EndDisabled();
                                break;
                                
                            // We have a verification URI...make the user go there!
                            case NvgrFR24Connection::NVGR_AUTH_UI_VERIFY_URI:
                            {
                                // Button to open the Verification URI
                                if (ImGui::ButtonTooltip(ICON_FA_EXTERNAL_LINK_SQUARE_ALT " Go approve LiveTraffic access",
                                                         "Opens the Navigraph authorization page (again)",
                                                         IM_COL32(1,1,1,0), IM_COL32(1,1,1,0), sizeAuthBtn))
                                    LTOpenURL(NvgrFR24Connection::AuthGetVerifyURI());
                                
                                // Button to cancel the processing
                                bool bGoingToCancel = false;
                                ImGui::SameLine();
                                if (ImGui::ButtonTooltip(ICON_FA_WINDOW_CLOSE " Cancel Authorization",
                                                         "Stop the current authorization process."))
                                {
                                    // This performs a reset (which includes a Cancel) with the next UI cycle,
                                    // which has the advantage of finishing this UI paint cycle before briefly blocking
                                    tNvgrReset = std::chrono::steady_clock::now();
                                    bGoingToCancel = true;
                                }
                                
                                ImGui::TextWrapped(bGoingToCancel ? "Cancelling..." :
                                                   "Click above button to open an approval page at Navigraph's, log in with your account, and approve LiveTraffic to use your account to access live traffic data.");
                                
                                // Once, and certainly once only, we open the URI automatically
                                if (!bNvgrOpenVerifyUI) {
                                    bNvgrOpenVerifyUI = true;
                                    LTOpenURL(NvgrFR24Connection::AuthGetVerifyURI());
                                }
                                break;
                            }
                                
                            // All done!
                            case NvgrFR24Connection::NVGR_AUTH_UI_DONE:
                                switch (NvgrFR24Connection::AuthGetState()) {
                                    // Success! Let's right away also activate the channel, user will want to use it
                                    case NvgrFR24Connection::NVGR_AUTH_SUCCESS:
                                        ImGui::TextWrapped("LiveTraffic is successfully authorized.");
                                        dataRefs.SetChannelEnabled(DR_CHANNEL_NVGR_FR24, true);
                                        break;
                                    default:
                                        ImGui::TextWrapped("Authorization failed, see status below:");
                                }
                                // Set a Reset time for 30s after now
                                if (tNvgrReset.time_since_epoch().count() == 0)
                                    tNvgrReset = std::chrono::steady_clock::now() + std::chrono::seconds(30);
                                break;
                        }
                        ImGui::TableNextColumn();
                    }
                    
                }
                
                // Navigraph's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (const LTChannel* pNvgrCh = LTFlightDataGetCh(DR_CHANNEL_NVGR_FR24)) {
                        ImGui::TextWrapped("%s", pNvgrCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }

            // --- ADS-B Exchange ---
            if (ImGui::TreeNodeCbxLinkHelp(ADSBEX_NAME, nCol,
                                           // we offer the enable checkbox only when an API key is defined
                                           dataRefs.GetADSBExAPIKey().empty() ? dataRefsLT(-1) : DR_CHANNEL_ADSB_EXCHANGE_ONLINE,
                                           dataRefs.GetADSBExAPIKey().empty() ? "ADS-B Exchange requires an API key" : "Enable ADS-B Exchange tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " ADSBEX_CHECK_NAME,
                                           ADSBEX_CHECK_URL,
                                           ADSBEX_CHECK_POPUP,
                                           HELP_SET_CH_ADSBEX, "Open Help on ADS-B Exchange in Browser",
                                           sFilter, nOpCl))
            {
                // Have no ADSBEx key?
                if (dataRefs.GetADSBExAPIKey().empty()) {
                    if (ImGui::FilteredLabel("ADS-B Exchange", sFilter, false)) {
                        ImGui::TextDisabled("%s", "requires an API key:");
                        ImGui::TableNextColumn();
                    }
                }
                
                // ADS-B Exchange's API key
                if (ImGui::FilteredLabel("API Key", sFilter)) {
                    // "Eye" button changes password flag
                    ImGui::Selectable(ICON_FA_EYE "##ADSBExKeyVisible", &bADSBExKeyClearText,
                                      ImGuiSelectableFlags_None, ImVec2(ImGui::GetWidthIconBtn(),0));
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", "Show/Hide key");
                    ImGui::SameLine();  // make text entry the size of the remaining space in cell, but not larger
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                    if (ImGui::InputTextWithHint("##ADSBExKey",
                                                 "Enter or paste API key",
                                                 &sADSBExKeyEntry,
                                                 // clear text or password mode?
                                                 (bADSBExKeyClearText ? ImGuiInputTextFlags_None     : ImGuiInputTextFlags_Password) |
                                                 // prohibit changes to the key while test is underway
                                                 (eADSBExKeyTest == ADSBX_KEY_TESTING ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None)))
                        // when key is changing reset a potential previous result
                        eADSBExKeyTest = ADSBX_KEY_NO_ACTION;
                    // key is changed and different -> offer to test it
                    if (eADSBExKeyTest == ADSBX_KEY_NO_ACTION &&
                        !sADSBExKeyEntry.empty() &&
                        sADSBExKeyEntry != dataRefs.GetADSBExAPIKey())
                    {
                        if (ImGui::ButtonTooltip(ICON_FA_UNDO " Reset to saved", "Resets the key to the previously saved key"))
                        {
                            sADSBExKeyEntry = dataRefs.GetADSBExAPIKey();
                        }
                        ImGui::SameLine();
                        if (ImGui::ButtonTooltip(ICON_FA_CHECK " Test and Save Key", "Sends a request to ADS-B Exchange using your entered key to test its validity.\nKey is saved only after a successful test."))
                        {
                            ADSBExchangeConnection::TestADSBExAPIKey(sADSBExKeyEntry);
                            eADSBExKeyTest = ADSBX_KEY_TESTING;
                        }
                    }
                    // Test of key underway? -> check for result
                    if (eADSBExKeyTest == ADSBX_KEY_TESTING) {
                        bool bSuccess = false;
                        if (ADSBExchangeConnection::TestADSBExAPIKeyResult(bSuccess)) {
                            eADSBExKeyTest = bSuccess ? ADSBX_KEY_SUCCESS : ADSBX_KEY_FAILED;
                            if (bSuccess) {
                                dataRefs.SetADSBExAPIKey(sADSBExKeyEntry);
                                
                            }
                        } else {
                            ImGui::TextUnformatted(ICON_FA_SPINNER " Key is being tested...");
                        }
                    }
                    // Key tested successfully
                    if (eADSBExKeyTest == ADSBX_KEY_SUCCESS)
                        ImGui::TextUnformatted(ICON_FA_CHECK_CIRCLE " Key tested successfully");
                    else if (eADSBExKeyTest == ADSBX_KEY_FAILED)
                        ImGui::TextUnformatted(ICON_FA_EXCLAMATION_TRIANGLE " Key test failed!");
                    
                    ImGui::TableNextColumn();
                }
                
                // ADSBEx's connection status details (only if there is an API key defined)
                if (!dataRefs.GetADSBExAPIKey().empty() &&
                    ImGui::FilteredLabel("Connection Status", sFilter))
                {
                    if (const LTChannel* pADSBExbCh = LTFlightDataGetCh(DR_CHANNEL_ADSB_EXCHANGE_ONLINE)) {
                        ImGui::TextWrapped("%s", pADSBExbCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- PlaneTrack ---
            if (ImGui::TreeNodeCbxLinkHelp(PLANETRACK_NAME, nCol,
                                           // we offer the enable checkbox only when an API key is defined
                                           dataRefs.GetPlaneTrackAPIKey().empty() ? dataRefsLT(-1) : DR_CHANNEL_PLANETRACK_ONLINE,
                                           dataRefs.GetPlaneTrackAPIKey().empty() ? "PlaneTrack requires an API key" : "Enable PlaneTrack tracking data",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " PLANETRACK_CHECK_NAME,
                                           PLANETRACK_CHECK_URL,
                                           PLANETRACK_CHECK_POPUP,
                                           HELP_SET_CH_PLANETRACK, "Open Help on PlaneTrack in Browser",
                                           sFilter, nOpCl))
            {
                // Have no key?
                if (dataRefs.GetPlaneTrackAPIKey().empty()) {
                    if (ImGui::FilteredLabel("PlaneTrack", sFilter, false)) {
                        ImGui::TextDisabled("%s", "requires an API key (planetrack.ai/simulators.html):");
                        ImGui::TableNextColumn();
                    }
                }

                // PlaneTrack's API key
                if (ImGui::FilteredLabel("API Key", sFilter)) {
                    ImGui::Selectable(ICON_FA_EYE "##PlaneTrackKeyVisible", &bPlaneTrackKeyClearText,
                                      ImGuiSelectableFlags_None, ImVec2(ImGui::GetWidthIconBtn(),0));
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", "Show/Hide key");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                    if (ImGui::InputTextWithHint("##PlaneTrackKey",
                                                 "Enter or paste API key",
                                                 &sPlaneTrackKeyEntry,
                                                 (bPlaneTrackKeyClearText ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_Password) |
                                                 (eTrackKeyTest == ADSBX_KEY_TESTING ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None)))
                        eTrackKeyTest = ADSBX_KEY_NO_ACTION;
                    // key is changed and different -> offer to test it
                    if (eTrackKeyTest == ADSBX_KEY_NO_ACTION &&
                        !sPlaneTrackKeyEntry.empty() &&
                        sPlaneTrackKeyEntry != dataRefs.GetPlaneTrackAPIKey())
                    {
                        if (ImGui::ButtonTooltip(ICON_FA_UNDO " Reset to saved", "Resets the key to the previously saved key"))
                            sPlaneTrackKeyEntry = dataRefs.GetPlaneTrackAPIKey();
                        ImGui::SameLine();
                        if (ImGui::ButtonTooltip(ICON_FA_CHECK " Test and Save Key", "Sends a request to PlaneTrack using your entered key to test its validity.\nKey is saved only after a successful test."))
                        {
                            PlaneTrackConnection::TestAPIKey(sPlaneTrackKeyEntry);
                            eTrackKeyTest = ADSBX_KEY_TESTING;
                        }
                    }
                    // Test of key underway? -> check for result
                    if (eTrackKeyTest == ADSBX_KEY_TESTING) {
                        bool bSuccess = false;
                        if (PlaneTrackConnection::TestAPIKeyResult(bSuccess)) {
                            eTrackKeyTest = bSuccess ? ADSBX_KEY_SUCCESS : ADSBX_KEY_FAILED;
                            if (bSuccess)
                                dataRefs.SetPlaneTrackAPIKey(sPlaneTrackKeyEntry);
                        } else {
                            ImGui::TextUnformatted(ICON_FA_SPINNER " Key is being tested...");
                        }
                    }
                    if (eTrackKeyTest == ADSBX_KEY_SUCCESS)
                        ImGui::TextUnformatted(ICON_FA_CHECK_CIRCLE " Key tested successfully");
                    else if (eTrackKeyTest == ADSBX_KEY_FAILED)
                        ImGui::TextUnformatted(ICON_FA_EXCLAMATION_TRIANGLE " Key test failed!");

                    ImGui::TableNextColumn();
                }

                // connection status details (only if there is an API key defined)
                if (!dataRefs.GetPlaneTrackAPIKey().empty() &&
                    ImGui::FilteredLabel("Connection Status", sFilter))
                {
                    if (const LTChannel* pPlaneTrackCh = LTFlightDataGetCh(DR_CHANNEL_PLANETRACK_ONLINE)) {
                        ImGui::TextWrapped("%s", pPlaneTrackCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }
            
            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        }
        
        // MARK: --- Input Channels (Virtual) ---
        if (ImGui::TreeNodeLinkHelp("Input Channels (Virtual Traffic)", nCol,
                                    (!LTFlightDataAnyTrackingChEnabled() || LTFlightDataAnyChInvalid()) ? ICON_FA_EXCLAMATION_TRIANGLE : nullptr, nullptr,
                                    LTFlightDataAnyChInvalid() ? ERR_CH_INACTIVE1 : ERR_CH_NONE_ACTIVE1,
                                    HELP_SET_INPUT_CH, "Open Help on Channels in Browser",
                                    sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_SpanFullWidth))
        {
            // --- FSCharter ---
            if (ImGui::TreeNodeCbxLinkHelp(FSC_NAME, nCol,
                                           DR_CHANNEL_FSCHARTER,
                                           "Enable tracking " FSC_NAME " online flights",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " FSC_CHECK_NAME,
                                           FSC_CHECK_URL,
                                           FSC_CHECK_POPUP,
                                           HELP_SET_CH_FSCHARTER, "Open Help on " FSC_NAME " in Browser",
                                           sFilter, nOpCl))
            {
                LTChannel* pFSCCh = LTFlightDataGetCh(DR_CHANNEL_FSCHARTER);
                const bool bFSCon = dataRefs.IsChannelEnabled(DR_CHANNEL_FSCHARTER);
                
                if (FSCConnection::IsBuiltIn()) {
                    // User
                    if (ImGui::FilteredLabel("Log In", sFilter)) {
                        ImGui::Indent(ImGui::GetWidthIconBtn(true));
                        ImGui::InputTextWithHint("##FSCUser",
                                                 "Email Address",
                                                 &sFSCUser,
                                                 // prohibit changes to the user while channel on
                                                 (bFSCon ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None));
                        ImGui::Unindent(ImGui::GetWidthIconBtn(true));
                        
                        ImGui::TableNextColumn();
                    }
                    
                    // Password
                    if (ImGui::FilteredLabel("Password", sFilter)) {
                        // "Eye" button changes password flag
                        ImGui::Selectable(ICON_FA_EYE "##FSCPwdVisible", &bFSCPwdClearText,
                                          ImGuiSelectableFlags_None, ImVec2(ImGui::GetWidthIconBtn(),0));
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", "Show/Hide password");
                        ImGui::SameLine();  // make text entry the size of the remaining space in cell, but not larger
                        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                        ImGui::InputTextWithHint("##FSCPwd",
                                                 "Enter or paste FSC password",
                                                 &sFSCPwd,
                                                 // clear text or password mode?
                                                 (bFSCPwdClearText ? ImGuiInputTextFlags_None     : ImGuiInputTextFlags_Password) |
                                                 // prohibit changes to the pwd while channel on
                                                 (bFSCon ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None));
                        
                        ImGui::TableNextColumn();
                    }
                    
                    // Save button or hint how to change
                    if (!*sFilter) {
                        ImGui::TableNextColumn();
                        if (bFSCon) {
                            ImGui::TextUnformatted("Disable the channel first if you want to change user/password.");
                        } else {
                            if (ImGui::ButtonTooltip(ICON_FA_SAVE " Save and Try", "Saves the credentials and activates the channel")) {
                                dataRefs.SetFSCharterUser(sFSCUser);
                                dataRefs.SetFSCharterPwd(sFSCPwd);
                                if (pFSCCh) pFSCCh->SetValid(true,false);
                                dataRefs.SetChannelEnabled(DR_CHANNEL_FSCHARTER, true);
                                bFSCPwdClearText = false;           // and hide the pwd now
                            }
                        }
                        ImGui::TableNextColumn();
                    }
                }

                // FSCharter's connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    if (pFSCCh) {
                        ImGui::TextWrapped("%s", pFSCCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }

            // --- SayIntentions ---
            if (ImGui::TreeNodeCbxLinkHelp(SI_NAME, nCol,
                                           DR_CHANNEL_SAYINTENTIONS,
                                           "Enable tracking " SI_NAME " online flights",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " SI_CHECK_NAME,
                                           SI_CHECK_URL,
                                           SI_CHECK_POPUP,
                                           HELP_SET_CH_SI, "Open Help on " SI_NAME " in Browser",
                                           sFilter, nOpCl))
            {
                // User's displayname, so we can skip their own aircraft
                if (ImGui::FilteredLabel("Own Displayname", sFilter)) {
                    ImGui::Indent(ImGui::GetWidthIconBtn(true));
                    ImGui::InputTextWithHint("##SIDisplayName",
                                             "Hide your aircraft by entering your SI's displayname",
                                             &sSIDisplayName);
                    if (ImGui::IsItemDeactivatedAfterEdit())
                        dataRefs.SetSIDisplayName(sSIDisplayName);
                    ImGui::Unindent(ImGui::GetWidthIconBtn(true));

                    ImGui::TableNextColumn();
                }

                // Filter for Skynet_enabled flights only?
                ImGui::FilteredCfgCheckbox("SkyNet flights only", sFilter, DR_CFG_SI_SKYNET, "Processes only SkyNet-enabled flights");

                // Connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    LTChannel* pSICh = LTFlightDataGetCh(DR_CHANNEL_SAYINTENTIONS);
                    if (pSICh) {
                        ImGui::TextWrapped("%s", pSICh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }
            
            // --- AutoATC ---
            if (ImGui::TreeNodeCbxLinkHelp(AATC_NAME, nCol,
                                           DR_CHANNEL_AUTOATC,
                                           "Connect to " AATC_NAME " for generated traffic",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " AATC_CHECK_NAME,
                                           AATC_CHECK_URL,
                                           AATC_CHECK_POPUP,
                                           HELP_SET_CH_AUTOATC, "Open Help on " AATC_NAME " in Browser",
                                           sFilter, nOpCl))
            {
                // Connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    LTChannel* pAATCCh = LTFlightDataGetCh(DR_CHANNEL_AUTOATC);
                    if (pAATCCh) {
                        ImGui::TextWrapped("%s", pAATCCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }

            // --- FSHub ---
            if (ImGui::TreeNodeCbxLinkHelp(FSHUB_NAME, nCol,
                                           DR_CHANNEL_FSHUB,
                                           "Enable tracking " FSHUB_NAME " online flights",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " FSHUB_CHECK_NAME,
                                           FSHUB_CHECK_URL,
                                           FSHUB_CHECK_POPUP,
                                           HELP_SET_CH_FSHUB, "Open Help on " FSHUB_NAME " in Browser",
                                           sFilter, nOpCl))
            {
                // Pilot's name or id, so we can skip their own aircraft
                if (ImGui::FilteredLabel("Own Pilot Name or ID", sFilter)) {
                    ImGui::Indent(ImGui::GetWidthIconBtn(true));
                    ImGui::InputTextWithHint("##FSHubPilotName",
                                             "Hide your aircraft by entering your FsHub's pilot name or id",
                                             &sFSHubPilotName);
                    if (ImGui::IsItemDeactivatedAfterEdit())
                        dataRefs.SetFSHubPilotName(sFSHubPilotName);
                    ImGui::Unindent(ImGui::GetWidthIconBtn(true));
                    
                    ImGui::TableNextColumn();
                }
                
                // Connection status details
                if (ImGui::FilteredLabel("Connection Status", sFilter)) {
                    LTChannel* pFSHubCh = LTFlightDataGetCh(DR_CHANNEL_FSHUB);
                    if (pFSHubCh) {
                        ImGui::TextWrapped("%s", pFSHubCh->GetStatusText().c_str());
                    } else {
                        ImGui::TextUnformatted("Off");
                    }
                    ImGui::TableNextColumn();
                }
                
                if (!*sFilter) ImGui::TreePop();
            }

            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Input Channels ---
        
        // MARK: --- Output Channels ---
        if (ImGui::TreeNodeHelp("Output Channels", nCol,
                                HELP_SET_OUTPUT_CH, "Open Help on Output Channels in Browser",
                                sFilter, nOpCl))
        {
            // --- ForeFlight ---
            if (ImGui::TreeNodeCbxLinkHelp("ForeFlight", nCol,
                                           DR_CHANNEL_FORE_FLIGHT_SENDER,
                                            "Enable sending data to ForeFlight",
                                           ICON_FA_EXTERNAL_LINK_SQUARE_ALT " " FF_CHECK_NAME,
                                           FF_CHECK_URL,
                                           FF_CHECK_POPUP,
                                           HELP_SET_CH_FOREFLIGHT, "Open Help on ForeFlight in Browser",
                                           sFilter, nOpCl))
            {
                ImGui::FilteredCfgCheckbox("Send user's position", sFilter, DR_CFG_FF_SEND_USER_PLANE,  "Include your own plane's position in ForeFlight stream");
                if (ImGui::FilteredLabel("Send traffic", sFilter)) {
                    int n = DATA_REFS_LT[DR_CFG_FF_SEND_TRAFFIC].getDatai();
                    static float cbWidth = ImGui::CalcTextSize("Only non-TCAS target traffic_____").x;
                    ImGui::SetNextItemWidth(cbWidth);
                    if (ImGui::Combo("##FFSendTraffic", &n, "None\0All\0Only non-TCAS target traffic\0", 3))
                        DATA_REFS_LT[DR_CFG_FF_SEND_TRAFFIC].setData(n);
                    ImGui::TableNextColumn();
                }
                ImGui::FilteredCfgNumber("Send traffic every", sFilter, DR_CFG_FF_SEND_TRAFFIC_INTVL, 1, 30, 1, "%d seconds");

                if (!*sFilter) ImGui::TreePop();
            }
            
            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Output Channels ---
        
        // MARK: --- Weather ---
        if (WeatherCanSet() &&                                                  // the entire Weather section only if we actually can influence the weather
            ImGui::TreeNodeHelp("Weather", nCol,
                                HELP_SET_WEATHER, "Open Help on Weather options in Browser",
                                sFilter, nOpCl))
        {
            // Weather main switch
            if (ImGui::FilteredLabel("Set Weather", sFilter)) {
                const float cbWidth = ImGui::CalcTextSize("METAR (near ground) + X-Plane real weather____").x;
                ImGui::SetNextItemWidth(cbWidth);
                int n = dataRefs.GetWeatherControl();
                if (ImGui::Combo("##SetWeather", &n, "Off\0METAR (near ground) + X-Plane real weather\0RealTraffic weather data\0", 3)) {
                    ImGuiContext* pCtxt = ImGui::GetCurrentContext();                           // switching off weather can affect context....(?)
                    DATA_REFS_LT[DR_CFG_WEATHER_CONTROL].setData(n);
                    ImGui::SetCurrentContext(pCtxt);
                }
                ImGui::TableNextColumn();
            }
            
            // Use/prefer METAR up to which height AGL?
            ImGui::FilteredCfgNumber("Use METAR up to", sFilter, DR_CFG_WEATHER_MAX_METAR_AGL, 1000, 10000, 1000, "%d ft AGL");
            // Use  METAR up to which distance from fiel?
            ImGui::FilteredCfgNumber("Max. METAR distance", sFilter, DR_CFG_WEATHER_MAX_METAR_DIST, 5, 100, 5, "%d nm");

            // Allow to define a constant, METAR-based weather
            if (ImGui::FilteredInputText("Set weather to", sFilter, txtManualMETAR, 0.0f,
                                         "Paste METAR to define weather, hit <Enter>",
                                         ImGuiInputTextFlags_CharsUppercase |
                                         ImGuiInputTextFlags_AutoSelectAll |
                                         ImGuiInputTextFlags_EnterReturnsTrue))
                WeatherSetConstant_xp(txtManualMETAR);
            
            
            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Weather ---

        // MARK: --- Aircraft Labels ---
        if (ImGui::TreeNodeHelp("Aircraft Labels", nCol,
                                HELP_SET_ACLABELS, "Open Help on Aircraft Label options in Browser",
                                sFilter, nOpCl))
        {
            // When to show? (View)
            unsigned c = dataRefs.GetLabelShowCfg().GetUInt();
            if (ImGui::FilteredLabel("Show in which views", sFilter)) {
                ImGui::CheckboxFlags("External###LabelsExt", &c, (1 << 0)); ImGui::SameLine();
                ImGui::CheckboxFlags("Internal###LabelsInt", &c, (1 << 1)); ImGui::SameLine();
                ImGui::CheckboxFlags("VR###LabelsVR",        &c, (1 << 2)); ImGui::SameLine();
                ImGui::CheckboxFlags("Map###LabelsMap",      &c, (1 << 3));
                ImGui::TableNextColumn();
            }
            if (c != dataRefs.GetLabelShowCfg().GetUInt()) {
                cfgSet(DR_CFG_LABEL_SHOWN, int(c));
                XPMPEnableMap(true, dataRefs.ShallDrawMapLabels());
            }
            // When to show? (Flight Phase)
            if (ImGui::FilteredLabel("Show in which flight phase", sFilter)) {
                ImGui::CheckboxDr("Parked###LabelsPark",  DR_CFG_LABEL_FOR_PARKED);  ImGui::SameLine();
                ImGui::CheckboxDr("Taxiing###LabelsTaxi", DR_CFG_LABEL_FOR_TAXIING); ImGui::SameLine();
                ImGui::CheckboxDr("Flying###LabelsFly",   DR_CFG_LABEL_FOR_FLYING);  ImGui::SameLine();
                ImGui::TableNextColumn();
            }
            // Label cut off: distance / visibility
            ImGui::FilteredCfgNumber  ("Max Distance",          sFilter, DR_CFG_LABEL_MAX_DIST, 1, 50, 1, "%d nm");
            ImGui::FilteredCfgCheckbox("Cut off at Visibility", sFilter, DR_CFG_LABEL_VISIBILITY_CUT_OFF);

            // Static / dynamic info
            c = dataRefs.GetLabelCfg().GetUInt();
            if (ImGui::TreeNodeHelp("Static Information", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCheckboxFlags("ICAO A/C Type Code",  sFilter, &c, (1 << 0));
                ImGui::FilteredCheckboxFlags("Any A/C ID",          sFilter, &c, (1 << 1));
                ImGui::FilteredCheckboxFlags("Transponder Hex Code",sFilter, &c, (1 << 2));
                ImGui::FilteredCheckboxFlags("Registration",        sFilter, &c, (1 << 3));
                ImGui::FilteredCheckboxFlags("ICAO Operator Code",  sFilter, &c, (1 << 4));
                ImGui::FilteredCheckboxFlags("Call Sign",           sFilter, &c, (1 << 5));
                ImGui::FilteredCheckboxFlags("Flight Number",       sFilter, &c, (1 << 6));
                ImGui::FilteredCheckboxFlags("Route",               sFilter, &c, (1 << 7));
                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("Dynamic Information", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCheckboxFlags("Flight Phase",        sFilter, &c, (1 << 8));
                ImGui::FilteredCheckboxFlags("Heading",             sFilter, &c, (1 << 9));
                ImGui::FilteredCheckboxFlags("Altitude [ft]",       sFilter, &c, (1 << 10));
                ImGui::FilteredCheckboxFlags("Height AGL [ft]",     sFilter, &c, (1 << 11));
                ImGui::FilteredCheckboxFlags("Speed [kn]",          sFilter, &c, (1 << 12));
                ImGui::FilteredCheckboxFlags("VSI [ft/min]",        sFilter, &c, (1 << 13));
                ImGui::FilteredCheckboxFlags("Channel",             sFilter, &c, (1 << 14));
                if (!*sFilter) ImGui::TreePop();
            }
            
            // Did the config change?
            if (c != dataRefs.GetLabelCfg().GetUInt())
                cfgSet(DR_CFG_LABELS, int(c));

            if (ImGui::TreeNodeHelp("Label Color", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                // Fixed or dynamic label color?
                int bLabelDyn = dataRefs.IsLabelColorDynamic();
                ImGui::FilteredRadioButton("Dynamic by Flight Model", sFilter, &bLabelDyn, 1);
                ImGui::FilteredRadioButton("Fixed color", sFilter, &bLabelDyn, 0);
                if (bool(bLabelDyn) != dataRefs.IsLabelColorDynamic())
                    cfgSet(DR_CFG_LABEL_COL_DYN, bLabelDyn);
                
                // If fixed then offer color selection
                if (!bLabelDyn && ImGui::FilteredLabel("Pick any color", sFilter)) {
                    constexpr const char* SUI_LBL_COL = "Label Color Picker";
                    float lblCol[4];
                    dataRefs.GetLabelColor(lblCol);
                    if (ImGui::ColorButton("Click to pick Label Color",
                                           ImVec4(lblCol[0], lblCol[1], lblCol[2], lblCol[3]),
                                           ImGuiColorEditFlags_NoAlpha))
                        ImGui::OpenPopup(SUI_LBL_COL);
                    
                    if (ImGui::BeginPopup(SUI_LBL_COL)) {
                        if (ImGui::ColorPicker3 (SUI_LBL_COL, lblCol,
                                                 ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoLabel |
                                                 ImGuiColorEditFlags_NoSmallPreview | ImGuiColorEditFlags_NoSidePreview))
                        {
                            const int col = (int)(
                            (std::lround(lblCol[0] * 255.0f) << 16) +   // red
                            (std::lround(lblCol[1] * 255.0f) <<  8) +   // green
                            (std::lround(lblCol[2] * 255.0f) <<  0));   // blue
                            cfgSet(DR_CFG_LABEL_COLOR, col);
                        }
                        ImGui::EndPopup();
                    }
                    
                    ImGui::SameLine();
                    ImGui::TextUnformatted("or a default:");
                    ImGui::SameLine();
                    if (ImGui::ColorButton("Yellow",ImVec4(1.0f, 1.0f, 0.0f, 1.0f)))
                        cfgSet(DR_CFG_LABEL_COLOR, COLOR_YELLOW);
                    ImGui::SameLine();
                    if (ImGui::ColorButton("Red",   ImVec4(1.0f, 0.0f, 0.0f, 1.0f)))
                        cfgSet(DR_CFG_LABEL_COLOR, COLOR_RED);
                    ImGui::SameLine();
                    if (ImGui::ColorButton("Green", ImVec4(0.0f, 1.0f, 0.0f, 1.0f)))
                        cfgSet(DR_CFG_LABEL_COLOR, COLOR_GREEN);
                    ImGui::SameLine();
                    if (ImGui::ColorButton("Blue",  ImVec4(0.0f, 0.94f, 0.94f, 1.0f)))
                        cfgSet(DR_CFG_LABEL_COLOR, COLOR_BLUE);
                    ImGui::TableNextColumn();
                }

                if (!*sFilter) ImGui::TreePop();
            }
            
            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Aircraft Labels ---


        // MARK: --- Advanced ---
        if (ImGui::TreeNodeHelp("Advanced", nCol,
                                HELP_SET_ADVANCED, "Open Help on Advanced options in Browser",
                                sFilter, nOpCl))
        {
            if (ImGui::TreeNodeHelp("Logging", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                const float cbWidth = ImGui::CalcTextSize("Warning (default)_____").x;
                if (ImGui::FilteredLabel("Log.txt logging level", sFilter)) {
                    ImGui::SetNextItemWidth(cbWidth);
                    int n = dataRefs.GetLogLevel();
                    if (ImGui::Combo("##LogLevel", &n, "Debug\0Info\0Warning (default)\0Error\0Fatal\0", 5))
                        dataRefs.SetLogLevel(n);
                    ImGui::TableNextColumn();
                }
                if (ImGui::FilteredLabel("Message area", sFilter)) {
                    ImGui::SetNextItemWidth(cbWidth);
                    int n = dataRefs.GetMsgAreaLevel()-1;   // 0=Debug is not used
                    if (ImGui::Combo("##MsgLevel", &n, "Info (default)\0Warning\0Error\0Fatal\0", 4))
                        dataRefs.SetMsgAreaLevel(n+1);
                    ImGui::TableNextColumn();
                }
                ImGui::FilteredCfgNumber("Max Message List Len", sFilter, DR_CFG_LOG_LIST_LEN, 25, 500, 25);

                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("Aircraft Selection", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgNumber("Max number of aircraft", sFilter, DR_CFG_MAX_NUM_AC,        5, MAX_NUM_AIRCRAFT, 5);
                ImGui::FilteredCfgNumber("Search distance",        sFilter, DR_CFG_FD_STD_DISTANCE,   5, 100, 5, "%d nm");
                ImGui::FilteredCfgNumber("Snap to taxiway",        sFilter, DR_CFG_FD_SNAP_TAXI_DIST, 0,  50, 1, "%d m");
                ImGui::FilteredCfgNumber("Live data refresh",      sFilter, DR_CFG_FD_REFRESH_INTVL, 10, 180, 5, "%d s");
                ImGui::FilteredCfgNumber("Above height AGL of",    sFilter, DR_CFG_FD_REDUCE_HEIGHT,    1000, 100000, 1000, "%d ft");
                ImGui::FilteredCfgNumber("increase refresh to",    sFilter, DR_CFG_FD_LONG_REFRESH_INTVL, 10, 180, 5, "%d s");
                ImGui::FilteredCfgNumber("Buffering period",       sFilter, DR_CFG_FD_BUF_PERIOD,    10, 180, 5, "%d s");
                ImGui::FilteredCfgNumber("Network timeout",        sFilter, DR_CFG_MAX_NETW_TIMEOUT,  5, 180, 5, "%d s");

                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("Contrails", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgNumber("Min Altitude",           sFilter, DR_CFG_CONTRAIL_MIN_ALT,    0, 90000, 1000, "%d ft");
                ImGui::FilteredCfgNumber("Max Alt. (0 = off)",     sFilter, DR_CFG_CONTRAIL_MAX_ALT,    0, 90000, 1000, "%d ft");
                ImGui::FilteredCfgNumber("Life Time",              sFilter, DR_CFG_CONTRAIL_LIFE_TIME,  5,   300,    5, "%d s");
                ImGui::FilteredCfgCheckbox("Multiple Contrails",   sFilter, DR_CFG_CONTRAIL_MULTIPLE,
                                           "If enabled, produces one contrail per engine, which can impact FPS.");

                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("Miscellaneous", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgCheckbox("Own FMOD Instance",   sFilter, DR_CFG_SND_FORCE_FMOD_INSTANCE,
                                           "Enforce using separate FMOD instance instead of X-Plane's.\n(Takes effect after restart only.)");
                // Sound Device Selection
                if (ImGui::FilteredLabel("Sound Device", sFilter)) {
                    const std::string& devCurr = dataRefs.GetSoundDevice();
                    if (ImGui::BeginCombo("##SoundDevice", devCurr.c_str())) {
                        // Get list of sound devices every other second "only"
                        if (CheckEverySoOften(tsSndDevsLastUpd, 2.0f))
                            vecSndDevs = dataRefs.GetAllSoundDeviceNames(true);
                        // List thems
                        for (const std::string& dev: vecSndDevs) {
                            bool isSelected = (dev == devCurr);
                            if (ImGui::Selectable(dev.c_str(), &isSelected)) {  // new selecton made?
                                if (!dataRefs.SetSoundDevice(dev))              // try to use...didn't work?
                                    isSelected = false;
                            }
                            if (isSelected)                                     // if (now,still) the selected, make it the focused one
                                ImGui::SetItemDefaultFocus();
                        }                        
                        ImGui::EndCombo();
                    }
                }
                
                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("Export", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgCheckbox("Export Tracking Data", sFilter, DR_DBG_EXPORT_FD,
                                           "Exports all received tracking data to 'LTExportFD.csv'\nfor analysis or use by feeding scripts.");
                ImGui::FilteredCfgCheckbox("Export User Aircraft", sFilter, DR_DBG_EXPORT_USER_AC,
                                           "Exports user's aircraft positions as tracking data to 'LTExportFD.csv'\nfor analysis or use by feeding scripts.");
                ImGui::FilteredCfgCheckbox("Export: Normalize Time", sFilter, DR_DBG_EXPORT_NORMALIZE_TS,
                                           "In each export file, have all timestamps start at zero.\nMakes it easier to combine data from different files later.");
                if (ImGui::FilteredLabel("Export file format", sFilter)) {
                    if (ImGui::RadioButton("AITFC", dataRefs.GetDebugExportFormat() == EXP_FD_AITFC))
                        dataRefs.SetDebugExportFormat(EXP_FD_AITFC);
                    ImGui::SameLine();
                    if (ImGui::RadioButton("RTTFC", dataRefs.GetDebugExportFormat() == EXP_FD_RTTFC))
                        dataRefs.SetDebugExportFormat(EXP_FD_RTTFC);
                }
                if (!*sFilter) ImGui::TreePop();
            }

            if (ImGui::TreeNodeHelp("User Interface", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                if (ImGui::FilteredLabel("Message Window", sFilter)) {
                    if (ImGui::Button("Reposition Message Wnd")) {
                        // Safe/restore our context as we are now dealing with another ImGui window,
                        ImGuiContext* pCtxt = ImGui::GetCurrentContext();
                        CreateMsgWindow(0, logMSG, MSG_REPOSITION_WND);
                        ImGui::SetCurrentContext(pCtxt);
                    }
                    ImGui::TableNextColumn();
                }
                if (ImGui::FilteredLabel("Transparent Settings", sFilter)) {
                    ImGui::CheckboxFlags(// If setting mismatches reality then show re-open hint
                                         bool(dataRefs.SUItransp) != (wndStyle == WND_STYLE_HUD) ?
                                         "Reopen Settings window to take effect##TranspSettings" :
                                         "##TranspSettings",
                                         (unsigned*)&dataRefs.SUItransp, 1);
                    ImGui::TableNextColumn();
                }
                
                if (ImGui::FilteredLabel("Font Scaling", sFilter)) {
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);            // Slider is otherwise calculated too large, so we help here a bit
                    ImGui::SliderInt("##FontScaling", &dataRefs.UIFontScale, 10, 200, "%d%%");
                    ImGui::TableNextColumn();
                }
                if (ImGui::FilteredLabel("Opacity", sFilter)) {
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);            // Slider is otherwise calculated too large, so we help here a bit
                    ImGui::SliderInt("##Opacity", &dataRefs.UIopacity, 0, 100, "%d%%");
                    ImGui::TableNextColumn();
                }
                if (!*sFilter) ImGui::TreePop();
            }

            // "Reset to Defaults" button: Pop up a confirmation dialog before actually resetting
            if (!*sFilter) {
                ImGui::TableNextColumn();
                constexpr const char* SUI_ADVSET_POPUP = "Advanced Settings";
                if (ImGui::Button(ICON_FA_UNDO " Reset to Defaults..."))
                    ImGui::OpenPopup(SUI_ADVSET_POPUP);

                if (ImGui::BeginPopup(SUI_ADVSET_POPUP)) {
                    ImGui::TextUnformatted("Confirm: Resetting Advanced Settings to defaults");
                    if (ImGui::Button(ICON_FA_UNDO " Reset to Defaults")) {
                        dataRefs.ResetAdvCfgToDefaults();
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(ICON_FA_TIMES " Cancel"))
                        ImGui::CloseCurrentPopup();
                    
                    ImGui::EndPopup();
                } // Popup
                
                ImGui::TableNextColumn();
            }

            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Advanced ---
        
        // MARK: --- CSL ---
        if (ImGui::TreeNodeHelp("CSL", nCol,
                                HELP_SET_CSL, "Open Help on CSL Model options in Browser",
                                sFilter, nOpCl))
        {
            // Modelling Options
            if (ImGui::TreeNodeHelp("Modelling Options", nCol, nullptr, nullptr, sFilter, nOpCl,
                ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                ImGui::FilteredCfgCheckbox("Landing lights during taxi", sFilter, DR_CFG_LND_LIGHTS_TAXI,   "Some models do not feature taxi lights,\nthis makes them visible in the dark");

                if (ImGui::FilteredLabel("Default a/c type", sFilter)) {
                    // Indicator if saved OK
                    if (acTypeOK) {
                        ImGui::TablePrevCell();
                        ImGui::Indicator(acTypeOK > 0,
                                         "New default successfully saved",
                                         "Type doesn't exist, not saved");
                        ImGui::TableNextColumn();
                    }
                    ImGui::SetNextItemWidth(fSmallWidth);
                    ImGui::InputText("##DefaultAcType", &acTypeEntry, ImGuiInputTextFlags_CharsUppercase);
                    if (ImGui::IsItemDeactivatedAfterEdit()) {
                        acTypeOK = dataRefs.SetDefaultAcIcaoType(acTypeEntry) ? 1 : -1;
                    }
                    if (ImGui::IsItemEdited()) acTypeOK = 0;
                    ImGui::TableNextColumn();
                }

                if (ImGui::FilteredLabel("Ground vehicle type", sFilter)) {
                    // Indicator if saved OK
                    if (gndVehicleOK) {
                        ImGui::TablePrevCell();
                        ImGui::Indicator(gndVehicleOK > 0,
                                         "New vehicle type successfully saved",
                                         "Wrong text length, not saved");
                        ImGui::TableNextColumn();
                    }
                    ImGui::SetNextItemWidth(fSmallWidth);
                    ImGui::InputText("##CarType", &gndVehicleEntry, ImGuiInputTextFlags_CharsUppercase);
                    if (ImGui::IsItemDeactivatedAfterEdit()) {
                        gndVehicleOK = dataRefs.SetDefaultCarIcaoType(gndVehicleEntry) ? 1 : -1;
                    }
                    if (ImGui::IsItemEdited()) gndVehicleOK = 0;
                    ImGui::TableNextColumn();
                }
                
                if (ImGui::FilteredLabel("Default Livery", sFilter)) {
                    // Indicator if saved OK
                    if (defLiveryOK > 0) {
                        ImGui::TablePrevCell();
                        ImGui::Indicator(true,
                                         "New default livery airline code successfully saved", "");
                        ImGui::TableNextColumn();
                    }
                    ImGui::SetNextItemWidth(fSmallWidth);
                    ImGui::InputText("##DefLivery", &defLiveryEntry, ImGuiInputTextFlags_CharsUppercase);
                    if (ImGui::IsItemDeactivatedAfterEdit()) {
                        dataRefs.SetDefaultLiveryAirline(defLiveryEntry);
                        defLiveryOK = 1;
                    }
                    if (ImGui::IsItemEdited()) defLiveryOK = 0;
                    ImGui::TableNextColumn();
                }
                
                ImGui::FilteredCfgCheckbox("Enhance models, copies files", sFilter, DR_CFG_COPY_OBJ_FILES, "Replaces dataRefs and textures (if needed) to support more animation and show correct livery, requires disk spaces for copied .obj files");

                if (!*sFilter) ImGui::TreePop();
            } // Modelling Options

            // Existing CSL paths (aren't included in filter search)
            if (!*sFilter &&
                ImGui::TreeNodeHelp("CSL Package Paths", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                constexpr const char* SUI_OPEN_FOLDER = "OpenFolder";
                int iDelete = -1;               // delete a path?
                DataRefs::vecCSLPaths& vec = dataRefs.GetCSLPaths();
                for (int i = 0; (size_t)i < vec.size(); ++i)
                {
                    DataRefs::CSLPathCfgTy& pathCfg = vec[size_t(i)];
                    ImGui::PushID(pathCfg.getPath().c_str());
                    
                    // Enable Checkbox / Load Button
                    ImGui::Checkbox("Auto Load", &pathCfg.bEnabled);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", "Load CSL package during startup?");
                    
                    // Indicator if path exists, right-aligned
                    ImGui::SameLine();
                    ImGui::Indicator(cslActiveLn == i ? bCslEntryExists : pathCfg.exists(),
                                     "Path exists and contains files",
                                     "Path does not exist or is empty");
                    
                    // Path entry
                    ImGui::TableNextColumn();
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 5.0f * ImGui::GetWidthIconBtn());
                    if (cslActiveLn == i) {
                        if (ImGui::InputText("##PathEntry", &cslEntry, ImGuiInputTextFlags_EnterReturnsTrue)) {
                            pathCfg = cslEntry;             // store path and stop editing
                            cslActiveLn = -1; cslEntry.clear();
                        }
                        // did the entry line just get changed? then test for valid path
                        if (ImGui::IsItemEdited())
                            bCslEntryExists = LTNumFilesInPath(LTCalcFullPath(cslEntry)) > 0;
                    } else
                        ImGui::InputText("##PathEntry", (std::string*)&pathCfg.getPath());
                    
                    // Now editing _this_ line?
                    if (cslActiveLn != i && ImGui::IsItemActive()) {
                        cslActiveLn = i;
                        cslEntry = pathCfg.getPath();
                        bCslEntryExists = pathCfg.existsSave();
                    }
                    
                    // Open Folder button
                    ImGui::SameLine();
                    if (ImGui::SmallButtonTooltip(ICON_FA_FOLDER_OPEN, "Select a folder") ||
                        // or this is the active line and we shall re-open the popup
                        (cslActiveLn == i && bSubDirsOpen)) {
                        if (cslActiveLn != i) {     // if not yet active:
                            cslActiveLn = i;        // make this the active line
                            cslEntry = pathCfg.getPath();
                            bCslEntryExists = pathCfg.existsSave();
                        }
                        ImGui::OpenPopup(SUI_OPEN_FOLDER);
                        bSubDirsOpen = false;
                    }
                    if (ImGui::SelectPath(SUI_OPEN_FOLDER, cslEntry)) {
                        bSubDirsOpen = true;        // reopen next frame!
                        bCslEntryExists = LTNumFilesInPath(LTCalcFullPath(cslEntry)) > 0;
                    }

                    ImGui::SameLine();
                    if (cslActiveLn == i && cslEntry != pathCfg.getPath()) {
                        // This line being edited and changed: offer Save button
                        if (ImGui::SmallButtonTooltip(ICON_FA_SAVE, "Save the changed path")) {
                            pathCfg = cslEntry;
                            cslActiveLn = -1; cslEntry.clear();
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButtonTooltip(ICON_FA_UNDO, "Undo path change")) {
                            // actually, we stop editing without saving
                            cslActiveLn = -1; cslEntry.clear();
                        }
                    } else {
                        // Not being edited: offer Load button
                        if (ImGui::SmallButtonTooltip(ICON_FA_UPLOAD, "Load CSL packages now from this path (again)")) {
                            // Safe/restore our context...could get broken somewhere in LoadCSLPackage
                            ImGuiContext* pCtxt = ImGui::GetCurrentContext();
                            dataRefs.LoadCSLPackage(pathCfg.getPath());
                            ImGui::SetCurrentContext(pCtxt);
                        }
                        ImGui::SameLine();
                        // Delete button, requires confirmation
                        constexpr const char* SUI_CSL_DEL_POPUP = "Delete CSL Path";
                        if (ImGui::SmallButtonTooltip(ICON_FA_TRASH_ALT, "Remove this path from the configuration"))
                            ImGui::OpenPopup(SUI_CSL_DEL_POPUP);
                        if (ImGui::BeginPopup(SUI_CSL_DEL_POPUP)) {
                            ImGui::Text("Confirm deletion of path\n%s", pathCfg.getPath().c_str());
                            if (ImGui::Button(ICON_FA_TRASH_ALT " Delete"))
                                iDelete = i;        // can't delete here as we loop the array, delete later
                            ImGui::SameLine();
                            if (ImGui::Button(ICON_FA_UNDO " Keep"))
                                ImGui::CloseCurrentPopup();
                            ImGui::EndPopup();
                        }
                    }
                    
                    ImGui::TableNextColumn();
                    ImGui::PopID();
                } // for all CSL paths
                
                // One additional line for the possibility to add a new path
                
                bool bDoAdd = false;
                ImGui::TextUnformatted("Add new path:");
                if (!cslNew.empty()) {
                    // Indicator if path exists, right-aligned
                    ImGui::SameLine();
                    ImGui::Indicator(bCslNewExists,
                                     "Path exists and contains files",
                                     "Path does not exist or is empty");
                }
                
                // Text Input
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 5.0f * ImGui::GetWidthIconBtn());
                if (ImGui::InputText("##NewCSLPath", &cslNew, ImGuiInputTextFlags_EnterReturnsTrue) &&
                    bCslNewExists)        // store new path only if it exists
                    bDoAdd = true;
                // did the entry line just get changed? then test for valid path
                if (ImGui::IsItemEdited())
                    bCslNewExists = LTNumFilesInPath(LTCalcFullPath(cslNew)) > 0;
                ImGui::SameLine();
                
                // Folder selection button
                if (ImGui::SmallButtonTooltip(ICON_FA_FOLDER_OPEN, "Select a folder") ||
                    bNewSubDirsOpen) {
                    ImGui::OpenPopup(SUI_OPEN_FOLDER);
                    bNewSubDirsOpen = false;
                }
                if (ImGui::SelectPath(SUI_OPEN_FOLDER, cslNew)) {
                    bNewSubDirsOpen = true;             // open next frame again
                    bCslNewExists = LTNumFilesInPath(LTCalcFullPath(cslNew)) > 0;
                }
                
                // Save button
                if (bCslNewExists && !cslNew.empty()) {
                    ImGui::SameLine();
                    if (ImGui::SmallButtonTooltip(ICON_FA_SAVE, "Add the new path and load the models"))
                        bDoAdd = true;
                }
                
                // Shall we delete any of the paths?
                if (0 <= iDelete && iDelete < (int)vec.size())
                    vec.erase(std::next(vec.begin(), iDelete));
                
                // Shall we add a new path?
                if (bDoAdd) {
                    // avoid duplicates
                    if (std::find(vec.cbegin(), vec.cend(), cslNew) == vec.cend()) {
                        vec.emplace_back(true, cslNew);
                        // Safe/restore our context...could get broken somewhere in LoadCSLPackage
                        ImGuiContext* pCtxt = ImGui::GetCurrentContext();
                        dataRefs.LoadCSLPackage(vec.back().getPath());
                        ImGui::SetCurrentContext(pCtxt);
                    }
                    cslNew.clear();
                    bCslNewExists = false;
                }
                
                if (!*sFilter) ImGui::TreePop();
            } // List of paths

            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Advanced ---

        // MARK: --- Debug ---
        const bool bLimitations =
        !dataRefs.GetDebugAcFilter().empty() ||
        !dataRefs.cslFixAcIcaoType.empty() ||
        !dataRefs.cslFixOpIcao.empty() ||
        !dataRefs.cslFixCallSign.empty() ||
        !dataRefs.cslFixLivery.empty();

        if (ImGui::TreeNodeLinkHelp("Debug", nCol,
                                    bLimitations ? ICON_FA_EXCLAMATION_TRIANGLE : nullptr, nullptr,
                                    "Forced Model Matching or filter options are active, restricting chosen aircraft or CSL models!",
                                    HELP_SET_DEBUG, "Open Help on Debug options in Browser",
                                    sFilter, nOpCl,
                                    (bLimitations ? ImGuiTreeNodeFlags_DefaultOpen : 0) | ImGuiTreeNodeFlags_SpanFullWidth))
        {
            if (ImGui::TreeNodeHelp("Logging", nCol, nullptr, nullptr, sFilter, nOpCl,
                                    ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                unsigned int bLogDebug = dataRefs.GetLogLevel() == logDEBUG;
                if (ImGui::FilteredCheckboxFlags("Set Log Level = Debug", sFilter, &bLogDebug, 1,
                                                 "Sets the logging level for Log.txt to 'Debug',\nsame as above in 'Advanced/Logging'"))
                    dataRefs.SetLogLevel(bLogDebug ? logDEBUG : logWARN);
                ImGui::FilteredCfgCheckbox("Log Model Matching", sFilter, DR_DBG_MODEL_MATCHING,
                                           "Logs how available tracking data was matched with the chosen CSL model (into Log.txt)");
                ImGui::FilteredCfgCheckbox("Log a/c positions", sFilter, DR_DBG_AC_POS,
                                           "Logs detailed position information of currently selected aircraft (into Log.txt)");
                ImGui::FilteredCfgCheckbox("Log Weather", sFilter, DR_DBG_LOG_WEATHER,
                                           "Logs detailed information about how X-Plane's weather is set (into Log.txt)");
                if (ImGui::FilteredLabel("Log Weather now", sFilter)) {
                    if (ImGui::ButtonTooltip("Log Weather now","Places information on current weather into Log.txt"))
                        WeatherLogCurrent_xp("Current weather:");
                    ImGui::TableNextColumn();
                }
                ImGui::FilteredCfgCheckbox("Log Raw Network Data", sFilter, DR_DBG_LOG_RAW_FD,
                                           "Creates additional log file 'LTRawFD.log'\ncontaining all raw network requests and responses.");

                if (!*sFilter) ImGui::TreePop();
            }
            
            constexpr ImGuiInputTextFlags flags = ImGuiInputTextFlags_CharsUppercase | ImGuiInputTextFlags_CharsNoBlank;
            if (ImGui::TreeNodeHelp("Forced Model Matching", nCol, nullptr, nullptr,
                                    sFilter, nOpCl,
                                    (bLimitations ? ImGuiTreeNodeFlags_DefaultOpen : 0) | ImGuiTreeNodeFlags_SpanFullWidth))
            {
                bool bChanged = ImGui::FilteredInputText("ICAO a/c type",    sFilter, txtFixAcType, fSmallWidth, nullptr, flags);
                bChanged = ImGui::FilteredInputText("ICAO operator/airline", sFilter, txtFixOp,     fSmallWidth, nullptr, flags) || bChanged;
                bChanged = ImGui::FilteredInputText("Call sign",             sFilter, txtFixCall,   fSmallWidth, nullptr, flags) || bChanged;
                bChanged = ImGui::FilteredInputText("Livery / registration", sFilter, txtFixLivery, fSmallWidth, nullptr, flags) || bChanged;
                if (bChanged) {
                    ImGuiContext* pCtxt = ImGui::GetCurrentContext();       // don't know what happens due to processing the values, better keep our context to avoid crashes
                    dataRefs.cslFixAcIcaoType = txtFixAcType;
                    dataRefs.cslFixOpIcao = txtFixOp;
                    dataRefs.cslFixCallSign = txtFixCall;
                    dataRefs.cslFixLivery = txtFixLivery;
                    if (dataRefs.cslFixAcIcaoType.empty()   &&
                        dataRefs.cslFixOpIcao.empty()       &&
                        dataRefs.cslFixCallSign.empty()     &&
                        dataRefs.cslFixLivery.empty())
                        SHOW_MSG(logWARN, MSG_MDL_NOT_FORCED)
                    else
                        SHOW_MSG(logWARN, MSG_MDL_FORCED,
                                 dataRefs.cslFixAcIcaoType.c_str(),
                                 dataRefs.cslFixOpIcao.c_str(),
                                 dataRefs.cslFixCallSign.c_str(),
                                 dataRefs.cslFixLivery.c_str());
                    ImGui::SetCurrentContext(pCtxt);
                }
                
                if (!*sFilter) ImGui::TreePop();
            }
            
            if (ImGui::FilteredInputText("Filter single a/c", sFilter, txtDebugFilter, fSmallWidth, nullptr, flags))
            {
                mapLTFlightDataTy::iterator fdIter = mapFd.end();
                if (!txtDebugFilter.empty())
                    fdIter = mapFdSearchAc(txtDebugFilter);
                // found?
                if (fdIter != mapFd.cend()) {
                    txtDebugFilter = std::string(fdIter->second.key());
                    DataRefs::LTSetDebugAcFilter(NULL,int(fdIter->second.key().num));
                }
                else
                    DataRefs::LTSetDebugAcFilter(NULL,0);
            }

            if (ImGui::FilteredInputText("Dump apt layout", sFilter, txtAptDump, fSmallWidth,
                                         "Dump internal airport layout data\nthat can be displayed using GPS Visualizer", flags))
            {
                if (LTAptDump(txtAptDump)) {
                    SHOW_MSG(logMSG, "Dumped airport layout of %s", txtAptDump.c_str());
                } else {
                    SHOW_MSG(logERR, "FAILED dumping airport layout of %s! Does this airport exist?", txtAptDump.c_str());
                }
            }

            
            if (!*sFilter) { ImGui::TreePop(); ImGui::Spacing(); }
        } // --- Debug ---
        
        // Version information
        if constexpr (LIVETRAFFIC_VERSION_BETA) {
            if (ImGui::FilteredLabel("BETA Version", sFilter)) {
                ImGui::Text("%s, limited to %s",
                            LT_VERSION_FULL, LT_BETA_VER_LIMIT_TXT);
            }
        } else {
            if (ImGui::FilteredLabel("Version", sFilter)) {
                ImGui::Text("%s", LT_VERSION_FULL);
            }
        }
        
        // --- End of the table
        ImGui::EndTable();
    }
    ImGui::PopStyleColor(3);
}

/*
void LTSettingsUI::SaveCSLPath(int idx)
{
    // what to save
    DataRefs::CSLPathCfgTy newPath {
        static_cast<bool>(XPGetWidgetProperty(widgetIds[UI_CSL_BTN_ENABLE_1 + idx*SETUI_CSL_ELEMS_PER_PATH],
                                              xpProperty_ButtonState,NULL)),
        txtCSLPaths[idx].GetDescriptor()
    };
    
    // save
    dataRefs.SaveCSLPath(idx, newPath);
}

*/

//
// MARK: Static Functions
//

// Creates/opens/displays/hides/closes the settings window
bool LTSettingsUI::ToggleDisplay (int _force)
{
    // If we toggle then do what current is not the state
    if (!_force)
        _force = LTSettingsUI::IsDisplayed() ? -1 : 1;
    
    // Open the window?
    if (_force > 0)
    {
        // Create the object and window if needed
        if (!gpSettings)
            gpSettings = new LTSettingsUI();
        // Ensure it is visible and centered
        gpSettings->SetVisible(true);
        gpSettings->BringWindowToFront();
        return true;                    // visible now
    }
    // Close the window
    else
    {
        if (gpSettings)                 // just remove the object
            delete gpSettings;          // (constructor clears gpSettings)
        return false;                   // not visible
    }
}

// Is the settings window currently displayed?
bool LTSettingsUI::IsDisplayed ()
{
    return gpSettings && gpSettings->GetVisible();
}
