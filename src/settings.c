/*
 * settings.c - Longhorn Settings and About Windows.
 *
 * Build 4074 had no Settings: this is the Windows 11 Settings app redone the way 4074 would have shown it - a page of
 * the Longhorn Explorer (LK_SETTINGS) with the categories in the left pane, the name of the page in the band and, on
 * the right, the page itself: Longhorn's own options (check boxes and option buttons, saved under
 * HKCU\Software\NeXTELCAS\LonghornShell and passed on to the running desktop at once) and the "Pick a task..." links of the
 * 4074 Control Panel, which open the matching page of Windows Settings or Control Panel.
 *
 * About Windows (winver, and the About page) is a small Jade glass dialog.
 * Part of LonghornShell.exe; included by main.c after explorer.c.
 */

#define LH_SHELL_VERSION L"0.1.0"

enum { SP_HOME, SP_SYSTEM, SP_DEVICES, SP_NETWORK, SP_APPEARANCE, SP_PROGRAMS, SP_USERS, SP_TIME, SP_GAMING, SP_ACCESS, SP_PRIVACY, SP_UPDATE, SP_LONGHORN, SP_SOUNDS, SP_ABOUT, SP_COUNT };

typedef struct { const wchar_t *key, *name, *icon, *sub; } SetPage;

static const SetPage SET_PAGES[SP_COUNT] = {
    [SP_HOME] = { L"home", L"Home", L"pl-computer", L"Your device and frequently used settings" },
    [SP_SYSTEM] = { L"system", L"System", L"cp-performance", L"Display, sound, notifications and power" },
    [SP_DEVICES] = { L"devices", L"Bluetooth & devices", L"cp-hardware", L"Bluetooth, printers, cameras and input devices" },
    [SP_NETWORK] = { L"network", L"Network & internet", L"cp-network", L"Wi-Fi, Ethernet, VPN and proxy" },
    [SP_APPEARANCE] = { L"appearance", L"Personalization", L"cp-appearance", L"Background, colors, themes and lock screen" },
    [SP_PROGRAMS] = { L"programs", L"Apps", L"cp-addremove", L"Installed apps, default apps and startup" },
    [SP_USERS] = { L"users", L"Accounts", L"cp-users", L"Your info, sign-in options and family" },
    [SP_TIME] = { L"time", L"Time & language", L"cp-datetime", L"Date, time, region, language and typing" },
    [SP_GAMING] = { L"gaming", L"Gaming", L"pl-games", L"Game Bar, captures and Game Mode" },
    [SP_ACCESS] = { L"access", L"Accessibility", L"cp-access", L"Vision, hearing and interaction" },
    [SP_PRIVACY] = { L"privacy", L"Privacy & security", L"set-security", L"Windows Security, Windows permissions and app permissions" },
    [SP_UPDATE] = { L"update", L"Windows Update", L"ug-update", L"Updates, history and advanced options" },
    [SP_LONGHORN] = { L"longhorn", L"Longhorn", L"set-longhorn", L"Jade glass, Start menu, taskbar and Sidebar" },
    [SP_SOUNDS] = { L"sounds", L"Sound", L"cp-sounds", L"Output, input and volume mixer" },
    [SP_ABOUT] = { L"about", L"About", L"set-about", L"Device and Windows specifications" },
};

enum { SD_HEAD, SD_CHECK, SD_RADIO, SD_TASK, SD_WALLS, SD_INFO, SD_BUTTON, SD_NOTE, SD_PAGE };

/* CHECK: reg holds 0/1, val is the default. RADIO: reg holds the value of the chosen option, val is this option's
   value and def the default. TASK: target is a URI or "program|arguments". INFO: target names the fact. BUTTON:
   target names the action. */
typedef struct { int page, type; const wchar_t *label, *reg; int val; const wchar_t *target; int def; } SetDef;

static const SetDef SET_DEFS[] = {
    { SP_HOME, SD_INFO, L"Device name", NULL, 0, L"name" },
    { SP_HOME, SD_INFO, L"Account", NULL, 0, L"user" },
    { SP_HOME, SD_HEAD, L"Recommended settings" },
    { SP_HOME, SD_PAGE, L"Network & internet", NULL, SP_NETWORK },
    { SP_HOME, SD_TASK, L"Display", NULL, 0, L"ms-settings:display" },
    { SP_HOME, SD_PAGE, L"Sound", NULL, SP_SOUNDS },
    { SP_HOME, SD_TASK, L"Wi-Fi", NULL, 0, L"ms-settings:network-wifi" },
    { SP_HOME, SD_TASK, L"Bluetooth", NULL, 0, L"ms-settings:bluetooth" },
    { SP_HOME, SD_PAGE, L"Personalize your device", NULL, SP_APPEARANCE },
    { SP_HOME, SD_PAGE, L"Windows Update", NULL, SP_UPDATE },
    { SP_HOME, SD_PAGE, L"About this PC", NULL, SP_ABOUT },
    { SP_HOME, SD_PAGE, L"Accounts", NULL, SP_USERS },
    { SP_HOME, SD_HEAD, L"Longhorn" },
    { SP_HOME, SD_PAGE, L"Desktop and glass settings", NULL, SP_LONGHORN },

    /* ---- Longhorn */
    { SP_LONGHORN, SD_HEAD, L"Resource packs" },
    { SP_LONGHORN, SD_INFO, L"Active", NULL, 0, L"resources" },
    { SP_LONGHORN, SD_BUTTON, L"Import ZIP...", NULL, 0, L"import" },
    { SP_LONGHORN, SD_BUTTON, L"Link folder...", NULL, 0, L"folder" },
    { SP_LONGHORN, SD_BUTTON, L"Use Jade", NULL, 0, L"reset" },
    { SP_LONGHORN, SD_NOTE, L"Icons, slides and sounds update immediately. Pick a background separately." },
    { SP_LONGHORN, SD_BUTTON, L"Choose wallpaper...", NULL, 0, L"gallery" },
    { SP_LONGHORN, SD_HEAD, L"Glass of the Longhorn windows" },
    { SP_LONGHORN, SD_RADIO, L"Clear Jade glass (no blur)", L"GlassBlur", 0, NULL, 0 },
    { SP_LONGHORN, SD_RADIO, L"Blurred glass", L"GlassBlur", 1, NULL, 0 },
    { SP_LONGHORN, SD_RADIO, L"Frosted glass (the acrylic of Windows)", L"GlassBlur", 2, NULL, 0 },
    { SP_LONGHORN, SD_CHECK, L"Use clear glass throughout Settings", L"SettingsGlass", 1 },
    { SP_LONGHORN, SD_CHECK, L"Use Jade colors on standard Windows title bars", L"JadeFrames", 1 },
    { SP_LONGHORN, SD_HEAD, L"Clear Jade options" },
    { SP_LONGHORN, SD_CHECK, L"Translucent folder and Control Panel panes", L"GlassPanes", 0 },
    { SP_LONGHORN, SD_CHECK, L"Translucent dark title bar when maximized", L"GlassMaximized", 0 },
    { SP_LONGHORN, SD_HEAD, L"Desktop components" },
    { SP_LONGHORN, SD_CHECK, L"Use the Longhorn taskbar", L"HideWindowsTaskbar", 1 },
    { SP_LONGHORN, SD_CHECK, L"Use Longhorn Settings", L"LonghornSettings", 1 },
    { SP_LONGHORN, SD_CHECK, L"Use Longhorn Control Panel", L"LonghornControlPanel", 1 },
    { SP_LONGHORN, SD_CHECK, L"Use Longhorn property sheets", L"LonghornProperties", 1 },
    { SP_LONGHORN, SD_TASK, L"Folder Options...", NULL, 0, L"lh:props:folders" },
    { SP_LONGHORN, SD_HEAD, L"Notification area" },
    { SP_LONGHORN, SD_CHECK, L"Show pinned icons when the Sidebar is closed", L"TrayOnTaskbar", 0 },
    { SP_LONGHORN, SD_CHECK, L"Show the time when the Sidebar is closed", L"ClockOnTaskbar", 0 },
    { SP_LONGHORN, SD_CHECK, L"Show the Notification Center button", L"NotificationCenter", 0 },
    { SP_LONGHORN, SD_CHECK, L"Show Longhorn Control in the Windows tray", L"ControlTrayIcon", 1 },
    { SP_LONGHORN, SD_HEAD, L"Start menu" },
    { SP_LONGHORN, SD_CHECK, L"Show the search box at the bottom of the Start menu", L"StartSearch", 1 },
    { SP_LONGHORN, SD_NOTE, L"Type in the Start menu to find programs, settings and files." },
    { SP_LONGHORN, SD_RADIO, L"All Programs as a list from A to Z that jumps to any letter", L"AllProgramsList", 1, NULL, 1 },
    { SP_LONGHORN, SD_RADIO, L"All Programs as cascading menus, as in build 4074", L"AllProgramsList", 0, NULL, 1 },
    { SP_LONGHORN, SD_HEAD, L"Taskbar" },
    { SP_LONGHORN, SD_CHECK, L"Show the Search button", L"TaskbarSearch", 1 },
    { SP_LONGHORN, SD_CHECK, L"Show the Desktops button, to work on more than one desktop", L"TaskbarDesktops", 1 },
    { SP_LONGHORN, SD_HEAD, L"Sidebar" },
    { SP_LONGHORN, SD_CHECK, L"Show the Sidebar", L"Sidebar", 1 },
    { SP_LONGHORN, SD_CHECK, L"Keep the Sidebar on top of other windows", L"SidebarOnTop", 1 },
    { SP_LONGHORN, SD_CHECK, L"Show the second hand of the clock", L"ClockSeconds", 1 },
    { SP_LONGHORN, SD_HEAD, L"Desktop and Control Panel" },
    { SP_LONGHORN, SD_CHECK, L"Show the build number on the desktop", L"Watermark", 1 },
    { SP_LONGHORN, SD_CHECK, L"Use Longhorn Explorer for Win+E and Start", L"LonghornExplorer", 1 },
    { SP_LONGHORN, SD_CHECK, L"Show the Longhorn menu when the desktop is right-clicked", L"DesktopMenu", 1 },
    { SP_LONGHORN, SD_CHECK, L"Show Longhorn shutdown, restart and logoff screens", L"PowerScreen", 1 },
    { SP_LONGHORN, SD_RADIO, L"Control Panel in Category View", L"ControlPanelClassic", 0, NULL, 0 },
    { SP_LONGHORN, SD_RADIO, L"Control Panel in Classic View", L"ControlPanelClassic", 1, NULL, 0 },
    { SP_LONGHORN, SD_HEAD, L"Build 4074 as it was" },
    { SP_LONGHORN, SD_NOTE, L"Switch the search and taskbar tools, program list, notification area and clear glass options together." },
    { SP_LONGHORN, SD_BUTTON, L"Like build 4074", NULL, 0, L"classic" },
    { SP_LONGHORN, SD_BUTTON, L"With the new features", NULL, 0, L"modern" },

    { SP_SYSTEM, SD_TASK, L"Display", NULL, 0, L"ms-settings:display" },
    { SP_SYSTEM, SD_PAGE, L"Sound", NULL, SP_SOUNDS },
    { SP_SYSTEM, SD_TASK, L"Notifications", NULL, 0, L"ms-settings:notifications" },
    { SP_SYSTEM, SD_TASK, L"Focus", NULL, 0, L"ms-settings:focus" },
    { SP_SYSTEM, SD_TASK, L"Power & battery", NULL, 0, L"ms-settings:powersleep" },
    { SP_SYSTEM, SD_TASK, L"Storage", NULL, 0, L"ms-settings:storagesense" },
    { SP_SYSTEM, SD_TASK, L"Nearby sharing", NULL, 0, L"ms-settings:crossdevice" },
    { SP_SYSTEM, SD_TASK, L"Multitasking", NULL, 0, L"ms-settings:multitasking" },
    { SP_SYSTEM, SD_TASK, L"Activation", NULL, 0, L"ms-settings:activation" },
    { SP_SYSTEM, SD_TASK, L"Troubleshoot", NULL, 0, L"ms-settings:troubleshoot" },
    { SP_SYSTEM, SD_TASK, L"Recovery", NULL, 0, L"ms-settings:recovery" },
    { SP_SYSTEM, SD_TASK, L"Projecting to this PC", NULL, 0, L"ms-settings:project" },
    { SP_SYSTEM, SD_TASK, L"Remote Desktop", NULL, 0, L"ms-settings:remotedesktop" },
    { SP_SYSTEM, SD_TASK, L"Clipboard", NULL, 0, L"ms-settings:clipboard" },
    { SP_SYSTEM, SD_TASK, L"Optional features", NULL, 0, L"ms-settings:optionalfeatures" },
    { SP_SYSTEM, SD_TASK, L"For developers", NULL, 0, L"ms-settings:developers" },
    { SP_SYSTEM, SD_PAGE, L"About", NULL, SP_ABOUT },
    { SP_SYSTEM, SD_HEAD, L"Related settings" },
    { SP_SYSTEM, SD_TASK, L"Night light", NULL, 0, L"ms-settings:nightlight" },
    { SP_SYSTEM, SD_TASK, L"Task Manager", NULL, 0, L"taskmgr.exe" },
    { SP_SYSTEM, SD_TASK, L"Device Manager", NULL, 0, L"devmgmt.msc" },
    { SP_SYSTEM, SD_TASK, L"System Properties...", NULL, 0, L"lh:props:system" },

    { SP_DEVICES, SD_TASK, L"Bluetooth", NULL, 0, L"ms-settings:bluetooth" },
    { SP_DEVICES, SD_TASK, L"Devices", NULL, 0, L"ms-settings:connecteddevices" },
    { SP_DEVICES, SD_TASK, L"Printers & scanners", NULL, 0, L"ms-settings:printers" },
    { SP_DEVICES, SD_TASK, L"Mobile devices", NULL, 0, L"ms-settings:mobile-devices" },
    { SP_DEVICES, SD_TASK, L"Cameras", NULL, 0, L"ms-settings:camera" },
    { SP_DEVICES, SD_TASK, L"Mouse", NULL, 0, L"ms-settings:mousetouchpad" },
    { SP_DEVICES, SD_TASK, L"Touchpad", NULL, 0, L"ms-settings:devices-touchpad" },
    { SP_DEVICES, SD_TASK, L"Touch", NULL, 0, L"ms-settings:devices-touch" },
    { SP_DEVICES, SD_TASK, L"Pen & Windows Ink", NULL, 0, L"ms-settings:pen" },
    { SP_DEVICES, SD_TASK, L"AutoPlay", NULL, 0, L"ms-settings:autoplay" },
    { SP_DEVICES, SD_TASK, L"USB", NULL, 0, L"ms-settings:usb" },
    { SP_DEVICES, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_DEVICES, SD_TASK, L"Device Manager", NULL, 0, L"devmgmt.msc" },
    { SP_DEVICES, SD_TASK, L"Devices and Printers", NULL, 0, L"control.exe|printers" },
    { SP_DEVICES, SD_TASK, L"Keyboard", NULL, 0, L"control.exe|keyboard" },

    { SP_NETWORK, SD_TASK, L"Network status", NULL, 0, L"ms-settings:network-status" },
    { SP_NETWORK, SD_TASK, L"Wi-Fi", NULL, 0, L"ms-settings:network-wifi" },
    { SP_NETWORK, SD_TASK, L"Ethernet", NULL, 0, L"ms-settings:network-ethernet" },
    { SP_NETWORK, SD_TASK, L"VPN", NULL, 0, L"ms-settings:network-vpn" },
    { SP_NETWORK, SD_TASK, L"Mobile hotspot", NULL, 0, L"ms-settings:network-mobilehotspot" },
    { SP_NETWORK, SD_TASK, L"Airplane mode", NULL, 0, L"ms-settings:network-airplanemode" },
    { SP_NETWORK, SD_TASK, L"Proxy", NULL, 0, L"ms-settings:network-proxy" },
    { SP_NETWORK, SD_TASK, L"Dial-up", NULL, 0, L"ms-settings:network-dialup" },
    { SP_NETWORK, SD_TASK, L"Advanced network settings", NULL, 0, L"ms-settings:network-advancedsettings" },
    { SP_NETWORK, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_NETWORK, SD_TASK, L"Network Connections", NULL, 0, L"ncpa.cpl" },
    { SP_NETWORK, SD_TASK, L"Internet Options", NULL, 0, L"inetcpl.cpl" },

    { SP_APPEARANCE, SD_HEAD, L"Pack wallpapers" },
    { SP_APPEARANCE, SD_BUTTON, L"Import ZIP...", NULL, 0, L"import" },
    { SP_APPEARANCE, SD_WALLS, L"Wallpaper gallery" },
    { SP_APPEARANCE, SD_TASK, L"Background", NULL, 0, L"ms-settings:personalization-background" },
    { SP_APPEARANCE, SD_TASK, L"Colors", NULL, 0, L"ms-settings:colors" },
    { SP_APPEARANCE, SD_TASK, L"Themes", NULL, 0, L"ms-settings:themes" },
    { SP_APPEARANCE, SD_TASK, L"Dynamic Lighting", NULL, 0, L"ms-settings:personalization-lighting" },
    { SP_APPEARANCE, SD_TASK, L"Lock screen", NULL, 0, L"ms-settings:lockscreen" },
    { SP_APPEARANCE, SD_TASK, L"Text input", NULL, 0, L"ms-settings:personalization-textinput" },
    { SP_APPEARANCE, SD_TASK, L"Start", NULL, 0, L"ms-settings:personalization-start" },
    { SP_APPEARANCE, SD_TASK, L"Taskbar", NULL, 0, L"ms-settings:taskbar" },
    { SP_APPEARANCE, SD_TASK, L"Fonts", NULL, 0, L"ms-settings:fonts" },
    { SP_APPEARANCE, SD_TASK, L"Device usage", NULL, 0, L"ms-settings:deviceusage" },
    { SP_APPEARANCE, SD_PAGE, L"Longhorn glass", NULL, SP_LONGHORN },
    { SP_APPEARANCE, SD_HEAD, L"More personalization options" },
    { SP_APPEARANCE, SD_TASK, L"Display Properties...", NULL, 0, L"lh:props:desktop" },
    { SP_APPEARANCE, SD_TASK, L"Choose a screen saver", NULL, 0, L"control.exe|desk.cpl,,@screensaver" },
    { SP_APPEARANCE, SD_TASK, L"Desktop icons", NULL, 0, L"rundll32.exe|shell32.dll,Control_RunDLL desk.cpl,,0" },

    { SP_PROGRAMS, SD_TASK, L"Installed apps", NULL, 0, L"ms-settings:appsfeatures" },
    { SP_PROGRAMS, SD_TASK, L"Default apps", NULL, 0, L"ms-settings:defaultapps" },
    { SP_PROGRAMS, SD_TASK, L"Apps for websites", NULL, 0, L"ms-settings:appsforwebsites" },
    { SP_PROGRAMS, SD_TASK, L"Video playback", NULL, 0, L"ms-settings:videoplayback" },
    { SP_PROGRAMS, SD_TASK, L"Startup", NULL, 0, L"ms-settings:startupapps" },
    { SP_PROGRAMS, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_PROGRAMS, SD_TASK, L"Programs and Features", NULL, 0, L"appwiz.cpl" },
    { SP_PROGRAMS, SD_TASK, L"Turn Windows features on or off", NULL, 0, L"OptionalFeatures.exe" },

    /* ---- User Accounts */
    { SP_USERS, SD_INFO, L"User name", NULL, 0, L"user" },
    { SP_USERS, SD_TASK, L"Your info", NULL, 0, L"ms-settings:yourinfo" },
    { SP_USERS, SD_TASK, L"Sign-in options", NULL, 0, L"ms-settings:signinoptions" },
    { SP_USERS, SD_TASK, L"Email & accounts", NULL, 0, L"ms-settings:emailandaccounts" },
    { SP_USERS, SD_TASK, L"Family", NULL, 0, L"ms-settings:family-group" },
    { SP_USERS, SD_TASK, L"Windows backup", NULL, 0, L"ms-settings:sync" },
    { SP_USERS, SD_TASK, L"Other users", NULL, 0, L"ms-settings:otherusers" },
    { SP_USERS, SD_TASK, L"Access work or school", NULL, 0, L"ms-settings:workplace" },
    { SP_USERS, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_USERS, SD_TASK, L"Backup options", NULL, 0, L"ms-settings:backup" },
    { SP_USERS, SD_TASK, L"User Accounts", NULL, 0, L"control.exe|userpasswords" },

    { SP_TIME, SD_TASK, L"Date & time", NULL, 0, L"ms-settings:dateandtime" },
    { SP_TIME, SD_TASK, L"Language & region", NULL, 0, L"ms-settings:regionlanguage" },
    { SP_TIME, SD_TASK, L"Typing", NULL, 0, L"ms-settings:typing" },
    { SP_TIME, SD_TASK, L"Speech", NULL, 0, L"ms-settings:speech" },
    { SP_TIME, SD_HEAD, L"The calendar of the clock" },
    { SP_TIME, SD_RADIO, L"A picture for every month, as in build 4074", L"CalendarMonthPictures", 1, NULL, 1 },
    { SP_TIME, SD_RADIO, L"The pictures of the slide show", L"CalendarMonthPictures", 0, NULL, 1 },
    { SP_TIME, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_TIME, SD_TASK, L"Regional and Language Options", NULL, 0, L"intl.cpl" },
    { SP_TIME, SD_TASK, L"Date and Time", NULL, 0, L"timedate.cpl" },

    { SP_GAMING, SD_TASK, L"Game Bar", NULL, 0, L"ms-settings:gaming-gamebar" },
    { SP_GAMING, SD_TASK, L"Captures", NULL, 0, L"ms-settings:gaming-gamedvr" },
    { SP_GAMING, SD_TASK, L"Game Mode", NULL, 0, L"ms-settings:gaming-gamemode" },
    { SP_SOUNDS, SD_TASK, L"Sound settings", NULL, 0, L"ms-settings:sound" },
    { SP_SOUNDS, SD_TASK, L"Volume mixer", NULL, 0, L"ms-settings:apps-volume" },
    { SP_SOUNDS, SD_TASK, L"All sound devices", NULL, 0, L"ms-settings:sound-devices" },
    { SP_SOUNDS, SD_TASK, L"Change the sound scheme", NULL, 0, L"control.exe|mmsys.cpl,,2" },
    { SP_SOUNDS, SD_HEAD, L"Pick a Control Panel icon" },
    { SP_SOUNDS, SD_TASK, L"Sounds and Audio Devices", NULL, 0, L"mmsys.cpl" },

    { SP_ACCESS, SD_HEAD, L"Vision" },
    { SP_ACCESS, SD_TASK, L"Text size", NULL, 0, L"ms-settings:easeofaccess-display" },
    { SP_ACCESS, SD_TASK, L"Visual effects", NULL, 0, L"ms-settings:easeofaccess-visualeffects" },
    { SP_ACCESS, SD_TASK, L"Mouse pointer and touch", NULL, 0, L"ms-settings:easeofaccess-mousepointer" },
    { SP_ACCESS, SD_TASK, L"Text cursor", NULL, 0, L"ms-settings:easeofaccess-cursor" },
    { SP_ACCESS, SD_TASK, L"Magnifier", NULL, 0, L"ms-settings:easeofaccess-magnifier" },
    { SP_ACCESS, SD_TASK, L"Color filters", NULL, 0, L"ms-settings:easeofaccess-colorfilter" },
    { SP_ACCESS, SD_TASK, L"Contrast themes", NULL, 0, L"ms-settings:easeofaccess-highcontrast" },
    { SP_ACCESS, SD_TASK, L"Narrator", NULL, 0, L"ms-settings:easeofaccess-narrator" },
    { SP_ACCESS, SD_HEAD, L"Hearing" },
    { SP_ACCESS, SD_TASK, L"Audio", NULL, 0, L"ms-settings:easeofaccess-audio" },
    { SP_ACCESS, SD_TASK, L"Captions", NULL, 0, L"ms-settings:easeofaccess-closedcaptioning" },
    { SP_ACCESS, SD_HEAD, L"Interaction" },
    { SP_ACCESS, SD_TASK, L"Speech", NULL, 0, L"ms-settings:easeofaccess-speechrecognition" },
    { SP_ACCESS, SD_TASK, L"Keyboard", NULL, 0, L"ms-settings:easeofaccess-keyboard" },
    { SP_ACCESS, SD_TASK, L"Mouse", NULL, 0, L"ms-settings:easeofaccess-mouse" },
    { SP_ACCESS, SD_TASK, L"Eye control", NULL, 0, L"ms-settings:easeofaccess-eyecontrol" },
    { SP_PRIVACY, SD_HEAD, L"Security" },
    { SP_PRIVACY, SD_TASK, L"Windows Security", NULL, 0, L"ms-settings:windowsdefender" },
    { SP_PRIVACY, SD_TASK, L"Find my device", NULL, 0, L"ms-settings:findmydevice" },
    { SP_PRIVACY, SD_TASK, L"Device encryption", NULL, 0, L"ms-settings:deviceencryption" },
    { SP_PRIVACY, SD_HEAD, L"Windows permissions" },
    { SP_PRIVACY, SD_TASK, L"General", NULL, 0, L"ms-settings:privacy" },
    { SP_PRIVACY, SD_TASK, L"Speech", NULL, 0, L"ms-settings:privacy-speech" },
    { SP_PRIVACY, SD_TASK, L"Inking & typing personalization", NULL, 0, L"ms-settings:privacy-speechtyping" },
    { SP_PRIVACY, SD_TASK, L"Diagnostics & feedback", NULL, 0, L"ms-settings:privacy-feedback" },
    { SP_PRIVACY, SD_TASK, L"Activity history", NULL, 0, L"ms-settings:privacy-activityhistory" },
    { SP_PRIVACY, SD_TASK, L"Search permissions", NULL, 0, L"ms-settings:search-permissions" },
    { SP_PRIVACY, SD_TASK, L"Searching Windows", NULL, 0, L"ms-settings:search" },
    { SP_PRIVACY, SD_HEAD, L"App permissions" },
    { SP_PRIVACY, SD_TASK, L"Location", NULL, 0, L"ms-settings:privacy-location" },
    { SP_PRIVACY, SD_TASK, L"Camera", NULL, 0, L"ms-settings:privacy-webcam" },
    { SP_PRIVACY, SD_TASK, L"Microphone", NULL, 0, L"ms-settings:privacy-microphone" },
    { SP_PRIVACY, SD_TASK, L"Voice activation", NULL, 0, L"ms-settings:privacy-voiceactivation" },
    { SP_PRIVACY, SD_TASK, L"Notifications", NULL, 0, L"ms-settings:privacy-notifications" },
    { SP_PRIVACY, SD_TASK, L"Account info", NULL, 0, L"ms-settings:privacy-accountinfo" },
    { SP_PRIVACY, SD_TASK, L"Contacts", NULL, 0, L"ms-settings:privacy-contacts" },
    { SP_PRIVACY, SD_TASK, L"Calendar", NULL, 0, L"ms-settings:privacy-calendar" },
    { SP_PRIVACY, SD_TASK, L"Phone calls", NULL, 0, L"ms-settings:privacy-phonecalls" },
    { SP_PRIVACY, SD_TASK, L"Call history", NULL, 0, L"ms-settings:privacy-callhistory" },
    { SP_PRIVACY, SD_TASK, L"Email", NULL, 0, L"ms-settings:privacy-email" },
    { SP_PRIVACY, SD_TASK, L"Tasks", NULL, 0, L"ms-settings:privacy-tasks" },
    { SP_PRIVACY, SD_TASK, L"Messaging", NULL, 0, L"ms-settings:privacy-messaging" },
    { SP_PRIVACY, SD_TASK, L"Radios", NULL, 0, L"ms-settings:privacy-radios" },
    { SP_PRIVACY, SD_TASK, L"Other devices", NULL, 0, L"ms-settings:privacy-customdevices" },
    { SP_PRIVACY, SD_TASK, L"App diagnostics", NULL, 0, L"ms-settings:privacy-appdiagnostics" },
    { SP_PRIVACY, SD_TASK, L"Automatic file downloads", NULL, 0, L"ms-settings:privacy-automaticfiledownloads" },
    { SP_PRIVACY, SD_TASK, L"Documents", NULL, 0, L"ms-settings:privacy-documents" },
    { SP_PRIVACY, SD_TASK, L"Downloads folder", NULL, 0, L"ms-settings:privacy-downloadsfolder" },
    { SP_PRIVACY, SD_TASK, L"Music library", NULL, 0, L"ms-settings:privacy-musiclibrary" },
    { SP_PRIVACY, SD_TASK, L"Pictures", NULL, 0, L"ms-settings:privacy-pictures" },
    { SP_PRIVACY, SD_TASK, L"Videos", NULL, 0, L"ms-settings:privacy-videos" },
    { SP_PRIVACY, SD_TASK, L"File system", NULL, 0, L"ms-settings:privacy-broadfilesystemaccess" },
    { SP_PRIVACY, SD_TASK, L"Screenshot borders", NULL, 0, L"ms-settings:privacy-graphicscapturewithoutborder" },
    { SP_PRIVACY, SD_TASK, L"Screenshots and apps", NULL, 0, L"ms-settings:privacy-graphicscaptureprogrammatic" },
    { SP_UPDATE, SD_TASK, L"Windows Update", NULL, 0, L"ms-settings:windowsupdate" },
    { SP_UPDATE, SD_TASK, L"Check for updates", NULL, 0, L"ms-settings:windowsupdate-action" },
    { SP_UPDATE, SD_TASK, L"Update history", NULL, 0, L"ms-settings:windowsupdate-history" },
    { SP_UPDATE, SD_TASK, L"Advanced options", NULL, 0, L"ms-settings:windowsupdate-options" },
    { SP_UPDATE, SD_TASK, L"Windows Insider Program", NULL, 0, L"ms-settings:windowsinsider" },

    /* ---- About */
    { SP_ABOUT, SD_INFO, L"Windows", NULL, 0, L"os" },
    { SP_ABOUT, SD_INFO, L"Version", NULL, 0, L"build" },
    { SP_ABOUT, SD_INFO, L"Desktop", NULL, 0, L"shell" },
    { SP_ABOUT, SD_INFO, L"Computer name", NULL, 0, L"name" },
    { SP_ABOUT, SD_INFO, L"Processor", NULL, 0, L"cpu" },
    { SP_ABOUT, SD_INFO, L"Memory", NULL, 0, L"ram" },
    { SP_ABOUT, SD_INFO, L"System type", NULL, 0, L"type" },
    { SP_ABOUT, SD_BUTTON, L"About Longhorn Shell", NULL, 0, L"about" },
    { SP_ABOUT, SD_HEAD, L"Pick a task..." },
    { SP_ABOUT, SD_TASK, L"Rename this computer", NULL, 0, L"ms-settings:about" },
    { SP_ABOUT, SD_TASK, L"System Properties...", NULL, 0, L"lh:props:system" },
    { SP_ABOUT, SD_TASK, L"System protection", NULL, 0, L"SystemPropertiesProtection.exe" },
    { SP_ABOUT, SD_TASK, L"System information", NULL, 0, L"msinfo32.exe" },
};
#define SET_NDEFS ((int)(sizeof(SET_DEFS) / sizeof(SET_DEFS[0])))

static const wchar_t *set_page_name(int p) { return p >= 0 && p < SP_COUNT ? SET_PAGES[p].name : L"Settings"; }
static const wchar_t *set_page_sub(int p) { return p >= 0 && p < SP_COUNT ? SET_PAGES[p].sub : L""; }
/* Sound and About are children of System, accessible by their old command-line keys. */
static int set_page_count(void) { return SP_LONGHORN + 1; }
static int set_nav_page(int page) { return page == SP_ABOUT || page == SP_SOUNDS ? SP_SYSTEM : page; }

/* link kinds of the Settings pages (ExLink.kind; the Control Panel pages use 1..4) */
enum { SL_CHECK = 10, SL_RADIO, SL_TASK, SL_WALL, SL_BUTTON, SL_PAGE, SL_CATEGORY };

static Img g_set_icon[SP_COUNT];
static BOOL g_set_icon_tried[SP_COUNT];

static Img *set_page_icon(int p)
{
    if (p < 0 || p >= SP_COUNT) return NULL;
    if (!g_set_icon_tried[p]) { img_load(SET_PAGES[p].icon, &g_set_icon[p]); g_set_icon_tried[p] = TRUE; }
    return g_set_icon[p].px ? &g_set_icon[p] : NULL;
}

static int set_page_index(const wchar_t *key)
{
    if (!key || !*key) return SP_HOME;
    for (int i = 0; i < SP_COUNT; i++) if (!_wcsicmp(key, SET_PAGES[i].key)) return i;
    /* the pages of Windows Settings people name most */
    static const struct { const wchar_t *k; int p; } alias[] = {
        { L"explorer", SP_LONGHORN }, { L"accessibility", SP_ACCESS }, { L"personalization", SP_APPEARANCE }, { L"display", SP_SYSTEM }, { L"apps", SP_PROGRAMS }, { L"accounts", SP_USERS },
        { L"bluetooth", SP_DEVICES }, { L"sound", SP_SOUNDS }, { L"windowsupdate", SP_UPDATE }, { L"start", SP_LONGHORN },
        { L"taskbar", SP_LONGHORN }, { L"sidebar", SP_LONGHORN }, { L"dateandtime", SP_TIME }, { L"easeofaccess", SP_ACCESS },
    };
    for (size_t i = 0; i < sizeof(alias) / sizeof(alias[0]); i++) if (!_wcsicmp(key, alias[i].k)) return alias[i].p;
    return SP_LONGHORN;
}

/* ---------------------------------------------------------------------------------------------------- values */
static DWORD set_value(const SetDef *d)
{
    if (!d->reg) return 0;
    if (!wcscmp(d->reg,L"BootScreen") || !wcscmp(d->reg,L"PowerScreen"))
        return reg_dword(d->reg,reg_dword(L"LogonScreen",1));
    return reg_dword(d->reg, (DWORD)(d->type == SD_RADIO ? d->def : d->val));
}

/* tells the running Longhorn desktop that a setting changed; the windows of this process pick it up too */
static void refresh_glass(void);
static void set_broadcast(void)
{
    HWND tb = FindWindowW(L"LonghornPortableTaskbar", NULL);
    if (tb) PostMessageW(tb, WM_APP_RELOAD, 0, 0);
    refresh_glass();
}

static void set_store(const wchar_t *name, DWORD v)
{
    reg_set_dword(name, v);
    LOG(L"setting %s = %lu", name, v);
}

/* ---------------------------------------------------------------------------------------------------- facts */
static void set_reg_str(HKEY root, const wchar_t *key, const wchar_t *name, wchar_t *out, DWORD n)
{
    out[0] = 0;
    DWORD cb = n * sizeof(wchar_t);
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, NULL, out, &cb) != ERROR_SUCCESS) out[0] = 0;
}

static void set_fact(const wchar_t *what, wchar_t *out, int n)
{
    out[0] = 0;
    static const wchar_t *const NT = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    if (!wcscmp(what,L"resources")) {
        if (!pack.root[0]) str_copy(out,L"Built-in graphics",n);
        else _snwprintf(out,n,L"%s  ·  %d background%s, %d slide%s, %d icon%s, %d sound%s",
            pack.jade?L"Jade":L"Custom",pack.nw,pack.nw==1?L"":L"s",pack.ns,pack.ns==1?L"":L"s",
            pack.ni,pack.ni==1?L"":L"s",pack.na,pack.na==1?L"":L"s");
        return;
    }
    if (g_ex_shots && !wcscmp(what, L"name")) { str_copy(out, L"JADE-PC", n); return; }
    if (g_ex_shots && !wcscmp(what, L"user")) { str_copy(out, L"NeXTELCAS", n); return; }
    if (!wcscmp(what, L"os")) {
        wchar_t prod[128], build[32];
        set_reg_str(HKEY_LOCAL_MACHINE, NT, L"ProductName", prod, 128);
        set_reg_str(HKEY_LOCAL_MACHINE, NT, L"CurrentBuild", build, 32);
        /* Windows 11 still says "Windows 10" in ProductName */
        if (_wtoi(build) >= 22000 && !wcsncmp(prod, L"Windows 10", 10)) { prod[8] = L'1'; prod[9] = L'1'; }
        str_copy(out, prod[0] ? prod : L"Windows", (size_t)n);
    } else if (!wcscmp(what, L"build")) {
        wchar_t disp[32], build[32];
        DWORD ubr = 0, cb = sizeof(ubr);
        set_reg_str(HKEY_LOCAL_MACHINE, NT, L"DisplayVersion", disp, 32);
        set_reg_str(HKEY_LOCAL_MACHINE, NT, L"CurrentBuild", build, 32);
        RegGetValueW(HKEY_LOCAL_MACHINE, NT, L"UBR", RRF_RT_REG_DWORD, NULL, &ubr, &cb);
        _snwprintf(out, (size_t)n, L"%s%s(OS build %s.%lu)", disp, disp[0] ? L" " : L"", build, ubr);
    } else if (!wcscmp(what, L"shell")) {
        _snwprintf(out, (size_t)n, L"Longhorn 4074 (Jade), version %s", LH_SHELL_VERSION);
    } else if (!wcscmp(what, L"name")) {
        DWORD cch = (DWORD)n;
        if (!GetComputerNameExW(ComputerNamePhysicalDnsHostname, out, &cch)) out[0] = 0;
    } else if (!wcscmp(what, L"cpu")) {
        set_reg_str(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", out, (DWORD)n);
        wchar_t *p = out;
        while (*p == L' ') p++;
        if (p != out) memmove(out, p, (wcslen(p) + 1) * sizeof(wchar_t));
    } else if (!wcscmp(what, L"ram")) {
        MEMORYSTATUSEX ms;
        ms.dwLength = sizeof(ms);
        if (GlobalMemoryStatusEx(&ms)) _snwprintf(out, (size_t)n, L"%.1f GB", ms.ullTotalPhys / 1073741824.0);
    } else if (!wcscmp(what, L"type")) {
#if defined(__aarch64__) || defined(_M_ARM64)
        str_copy(out, L"64-bit operating system, ARM-based processor", (size_t)n);
#else
        str_copy(out, L"64-bit operating system, x64-based processor", (size_t)n);
#endif
    } else if (!wcscmp(what, L"user")) {
        DWORD cch = (DWORD)n;
        if (!GetUserNameW(out, &cch)) out[0] = 0;
    }
}

/* ---------------------------------------------------------------------------------------------------- wallpapers */
typedef struct { wchar_t path[MAX_PATH]; Img thumb; BOOL tried; } SetWall;
static SetWall g_walls[40];
static int g_nwalls = -1;
static wchar_t g_wall_now[MAX_PATH];

static void set_walls_load(void)
{
    if (g_nwalls>=0) return;
    g_nwalls=pack.nw;
    for (int i=0;i<g_nwalls;i++) wcscpy(g_walls[i].path,pack.walls[i]);
}

static Img *set_wall_thumb(int i, int w, int h)
{
    SetWall *wl=&g_walls[i];
    if (!wl->tried) {
        wl->tried=TRUE;
        pack_image(wl->path,w,h,&wl->thumb);
    }
    return wl->thumb.px ? &wl->thumb : NULL;
}

static void reset_media_cache(void)
{
    for (int i=0;i<g_nwalls;i++) img_free(&g_walls[i].thumb);
    memset(g_walls,0,sizeof(g_walls));
    g_nwalls=-1;
    for (int i=0;i<SP_COUNT;i++) {
        img_free(&g_set_icon[i]);
        g_set_icon_tried[i]=FALSE;
    }
    img_free(&g_ico_folder);
    img_load(L"m-folder",&g_ico_folder);
}

static void set_resources(HWND owner,const wchar_t *action)
{
    if (g_demo || g_shotdir[0]) return;
    BOOL reset=!wcscmp(action,L"reset"), zip=!wcscmp(action,L"import");
    const wchar_t *title=L"Longhorn Resources";
    PackStage tmp={0};
    ResourcePack *next=calloc(1,sizeof(*next));
    if (!next) return;
    if (!reset) {
        IFileOpenDialog *dlg=NULL;
        IShellItem *item=NULL;
        PWSTR path=NULL;
        if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,
                                    &IID_IFileOpenDialog,(void**)&dlg))) {
            MessageBoxW(owner,L"Windows could not open the folder picker.",title,MB_ICONERROR);
            goto done;
        }
        IFileOpenDialog_SetTitle(dlg,zip?L"Import a resource pack":L"Link a local resource folder");
        COMDLG_FILTERSPEC types[]={{L"Resource packs (*.zip)",L"*.zip"}};
        if (zip) IFileOpenDialog_SetFileTypes(dlg,1,types);
        IFileOpenDialog_SetOptions(dlg,(zip?FOS_FILEMUSTEXIST:FOS_PICKFOLDERS)|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT);
        IFileOpenDialog_SetOkButtonLabel(dlg,zip?L"Import":L"Link folder");
        if (SUCCEEDED(IFileOpenDialog_Show(dlg,owner)) && SUCCEEDED(IFileOpenDialog_GetResult(dlg,&item))) {
            IShellItem_GetDisplayName(item,SIGDN_FILESYSPATH,&path);
            IShellItem_Release(item);
        }
        IFileOpenDialog_Release(dlg);
        if (!path) goto done;
        HCURSOR old=SetCursor(LoadCursorW(NULL,IDC_WAIT));
        BOOL ok=zip?pack_archive(next,path,&tmp):pack_scan(next,path,TRUE);
        wchar_t source[MAX_PATH];
        str_copy(source,path,MAX_PATH);
        SetCursor(old);
        CoTaskMemFree(path);
        if (!ok) {
            MessageBoxW(owner,zip?L"Could not import this ZIP. Use a local, unencrypted ZIP with supported pictures, icons or WAV files (128 MiB maximum). Check the pack layout and file formats.":L"Choose a local folder containing JPG or PNG pictures or a supported resource pack.",title,MB_ICONWARNING);
            goto done;
        }
        wchar_t prompt[800];
        _snwprintf(prompt,ARRAYSIZE(prompt),L"%s\n\nWallpapers: %d     Sidebar pictures: %d\nIcons: %d     Sounds: %d\n\n%s\nYour wallpaper will stay as it is. Use only trusted media.",source,next->nw,next->ns,next->ni,next->na,
            zip?L"Keep a local copy of these resources and apply now?":L"Link this folder and apply now? Keep the folder in place.");
        if (MessageBoxW(owner,prompt,title,MB_YESNO|MB_ICONQUESTION)!=IDYES) goto done;
    } else {
        if (MessageBoxW(owner,L"Switch to the built-in Jade pack? Your wallpaper and files will stay as they are.",title,MB_YESNO|MB_ICONQUESTION)!=IDYES) goto done;
        if (!pack_jade(next)) {
            MessageBoxW(owner,L"Could not load Jade. Check your local application data folder.",title,MB_ICONERROR);
            goto done;
        }
    }
    LONG result=reset ? RegDeleteKeyValueW(HKEY_CURRENT_USER,REG_KEY,PACK_VALUE)
        : RegSetKeyValueW(HKEY_CURRENT_USER,REG_KEY,PACK_VALUE,REG_SZ,next->root,(DWORD)((wcslen(next->root)+1)*sizeof(wchar_t)));
    if (result!=ERROR_SUCCESS && !(reset && result==ERROR_FILE_NOT_FOUND)) {
        MessageBoxW(owner,L"Could not save the resource preference.",title,MB_ICONERROR);
        goto done;
    }
    pack=*next;
    tmp.root[0]=0; /* The selected ZIP is now retained for this user. */
    reset_media_cache();
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (host && host!=g_exhost) PostMessageW(host,WM_APP_RELOAD,1,0);
    HWND taskbar=FindWindowW(L"LonghornPortableTaskbar",NULL);
    if (taskbar) PostMessageW(taskbar,WM_APP_RELOAD,1,0);
done:
    stage_drop(&tmp);
    free(next);
}

static void set_wall_now(void)
{
    g_wall_now[0] = 0;
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, g_wall_now, 0);
}

/* ---------------------------------------------------------------------------------------------------- controls */
static void set_check_box(Canvas *c, int x, int y, BOOL on, BOOL hot)
{
    int b = S(13);
    fill_rect(c, x, y, b, b, hot ? 0xFF3C7FB1 : 0xFF4F6D82);
    static const Stop in[] = { { 0, 0xFFDCE2E6 }, { 1000, 0xFFFFFFFF } };
    static const Stop inh[] = { { 0, 0xFFCDE6F7 }, { 1000, 0xFFF4FAFE } };
    fill_vgrad(c, x + 1, y + 1, b - 2, b - 2, hot ? inh : in, 2);
    if (on) {
        double s = b / 13.0;
        draw_line(c, x + 3.2 * s, y + 6.6 * s, x + 5.4 * s, y + 9.0 * s, 1.9 * s, 0xFF1A3A6E, TRUE);
        draw_line(c, x + 5.4 * s, y + 9.0 * s, x + 9.9 * s, y + 3.6 * s, 1.9 * s, 0xFF1A3A6E, TRUE);
    }
}

static void set_radio(Canvas *c, int x, int y, BOOL on, BOOL hot)
{
    double r = SF(6.5), cx = x + r, cy = y + r;
    fill_disc(c, cx, cy, r, hot ? 0xFF3C7FB1 : 0xFF4F6D82);
    fill_disc(c, cx, cy, r - 1, hot ? 0xFFE3F1FB : 0xFFF2F4F6);
    fill_disc(c, cx, cy + SF(1), r - SF(2.5), hot ? 0xFFF8FCFF : 0xFFFFFFFF);
    if (on) {
        fill_disc(c, cx, cy, SF(3.6), 0xFF1A3A6E);
        fill_disc(c, cx - SF(0.8), cy - SF(1), SF(1.3), 0x9988AADD);
    }
}

static int set_button(Canvas *c, int x, int y, const wchar_t *label, BOOL hot, BOOL down)
{
    HFONT f = font(12, FW_NORMAL);
    int w = text_width(f, label, (int)wcslen(label)) + S(28), h = S(23);
    if (w < S(75)) w = S(75);
    static const Stop n[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFF3F4F6 }, { 1000, 0xFFDDE1E6 } };
    static const Stop hv[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFEAF5FD }, { 1000, 0xFFC7E3F7 } };
    static const Stop dn[] = { { 0, 0xFFC9DCEB }, { 1000, 0xFFE5EEF6 } };
    fill_rrect(c, x, y, w, h, SF(3), hot ? 0xFF3C7FB1 : 0xFF707C88);
    fill_rrect_vgrad(c, x + 1, y + 1, w - 2, h - 2, SF(2), down ? dn : (hot ? hv : n), down ? 2 : 3);
    text_at(c, f, label, x, y + (down ? 1 : 0), w, h, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF000000);
    return w;
}

/* ---------------------------------------------------------------------------------------------------- the page */
static void set_paint(ExWin *e, Canvas *c, int ox, int oy, int w)
{
    int page = e->loc.cat;
    HFONT f = font(12, FW_NORMAL), fu = font_u(12, FW_NORMAL), fh = font(13.33, FW_NORMAL), fs = font(11, FW_NORMAL);
    int x0 = ox, y = oy + S(12);
    if (e->search.n) {
        text_at(c, fh, L"Search results", x0, y, w, S(20), DT_SINGLELINE, INK);
        y += S(26);
        for (int i = 0; i < SP_COUNT + SET_NDEFS; ++i) {
            const SetDef *d = i < SP_COUNT ? NULL : &SET_DEFS[i - SP_COUNT];
            if (d && !(d->page==SP_LONGHORN && d->type==SD_BUTTON && (!wcscmp(d->target,L"import") || !wcscmp(d->target,L"folder") || !wcscmp(d->target,L"reset"))) && (d->page == SP_HOME || (d->type != SD_TASK && d->type != SD_CHECK && d->type != SD_RADIO))) continue;
            const wchar_t *label = d ? d->label : SET_PAGES[i].name;
            if (!StrStrIW(label, e->search.s)) continue;
            int cat = d ? d->page : i;
            BOOL hot = e->hot_part == HP_LINK + e->nlinks;
            Img *icon = set_page_icon(cat);
            if (icon) draw_img_at(c, icon, x0, y + S(4), S(24), S(24), 255);
            text_at(c, hot ? fu : f, label, x0 + S(32), y, w - S(32), S(17), DT_SINGLELINE | DT_END_ELLIPSIS, INK);
            text_at(c, fs, d ? SET_PAGES[cat].name : L"Settings", x0 + S(32), y + S(17), w - S(32), S(15), DT_SINGLELINE, 0xFF435567);
            if (d && d->type == SD_BUTTON) cp_add_link(e, x0, y - oy, w, S(33), SL_BUTTON, i - SP_COUNT);
            else if (d && d->type == SD_TASK) cp_add_link(e, x0, y - oy, w, S(33), SL_TASK, i - SP_COUNT);
            else cp_add_link(e, x0, y - oy, w, S(33), SL_CATEGORY, cat);
            y += S(38);
        }
        if (!e->nlinks) text_at(c, f, L"No matching settings.", x0, y, w, S(20), DT_SINGLELINE, INK);
        e->vs.total = y - oy + S(24);
        return;
    }
    /* the page's icon and name, as on a Control Panel category */
    Img *pi = set_page_icon(page);
    if (pi) draw_img_at(c, pi, x0, y + S(1), S(32), S(32), 255);
    text_at(c, fh, SET_PAGES[page].name, x0 + S(38), y, w - S(38), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
    text_at(c, fs, SET_PAGES[page].sub, x0 + S(38), y + S(16), w - S(38), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF6D6D6D);
    y += S(44);
    int bx = -1;   /* x of the next button in a row of buttons */
    for (int i = 0; i < SET_NDEFS; i++) {
        const SetDef *d = &SET_DEFS[i];
        if (d->page != page) continue;
        if (d->type != SD_BUTTON && bx >= 0) { y += S(23) + S(8); bx = -1; }
        BOOL hot = e->hot_part == HP_LINK + e->nlinks;
        switch (d->type) {
        case SD_HEAD:
            y += S(6);
            text_at(c, fh, d->label, x0, y, w, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
            y += S(16);
            /* a rule that fades out to the right */
            for (int k = 0; k < w - S(4) && k < S(420); k++) {
                double t = (double)k / (w - S(4) < S(420) ? w - S(4) : S(420));
                fill_rect(c, x0 + k, y + S(2), 1, 1, with_alpha(0x7A96B4, .55 * (1 - t)));
            }
            y += S(7);
            break;
        case SD_NOTE: {
            SIZE sz = text_measure(fs, d->label, w - S(4), DT_WORDBREAK);
            RECT r = { x0, y, x0 + w - S(4), y + sz.cy };
            text_fx(c, fs, d->label, r, DT_WORDBREAK, 0xFF6D6D6D, NULL);
            y += sz.cy + S(6);
            break;
        }
        case SD_CHECK: case SD_RADIO: {
            DWORD v = set_value(d);
            BOOL on = d->type == SD_CHECK ? v != 0 : (int)v == d->val;
            if (d->type == SD_CHECK) set_check_box(c, x0 + S(2), y + S(2), on, hot);
            else set_radio(c, x0 + S(2), y + S(2), on, hot);
            int tw = text_width(f, d->label, (int)wcslen(d->label));
            if (tw > w - S(26)) tw = w - S(26);
            int ht = max(S(17), text_measure(f, d->label, w - S(24), DT_WORDBREAK).cy);
            text_at(c, f, d->label, x0 + S(22), y, w - S(24), ht, ht > S(17) ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER, 0xFF000000);
            cp_add_link(e, x0, y - oy, S(22) + tw + S(2), ht, d->type == SD_CHECK ? SL_CHECK : SL_RADIO, i);
            y += ht + S(4);
            break;
        }
        case SD_PAGE: case SD_TASK: {
            if (g_taskarrow.px) draw_img_at(c, &g_taskarrow, x0 + S(1), y, S(16), S(16), 255);
            text_at(c, hot ? fu : f, d->label, x0 + S(24), y, w - S(26), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
            cp_add_link(e, x0, y - oy, w, S(19), d->type == SD_PAGE ? SL_PAGE : SL_TASK, i);
            y += S(21);
            break;
        }
        case SD_INFO: {
            wchar_t v[300];
            set_fact(d->target, v, 300);
            int labelw=S(!wcscmp(d->target,L"resources")?52:120);
            text_at(c, f, d->label, x0, y, labelw, S(18), DT_SINGLELINE | DT_VCENTER, 0xFF6D6D6D);
            text_at(c, f, v[0] ? v : L"-", x0 + labelw + S(4), y, w - labelw - S(6), S(18), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
            y += S(20);
            break;
        }
        case SD_BUTTON: {
            if (bx < 0) { bx = x0; y += S(4); }
            BOOL down = hot && e->down_part == HP_LINK + e->nlinks;
            int need = max(S(75), text_width(f, d->label, (int)wcslen(d->label)) + S(28));
            if (bx > x0 && bx + need > x0 + w) { bx = x0; y += S(29); }
            int bw = set_button(c, bx, y, d->label, hot, down);
            cp_add_link(e, bx, y - oy, bw, S(23), SL_BUTTON, i);
            bx += bw + S(8);
            break;
        }
        case SD_WALLS: {
            set_walls_load();
            set_wall_now();
            int tw = S(112), th = S(70), gap = S(10);
            int per = (w + gap) / (tw + gap);
            if (per < 1) per = 1;
            for (int k = 0; k < g_nwalls; k++) {
                int tx = x0 + (k % per) * (tw + gap), ty = y + (k / per) * (th + gap);
                BOOL sel = !_wcsicmp(g_walls[k].path, g_wall_now);
                BOOL whot = e->hot_part == HP_LINK + e->nlinks;
                if (sel || whot) {
                    fill_rrect(c, tx - S(4), ty - S(4), tw + S(8), th + S(8), SF(3), sel ? 0xFF7DA2CE : 0xFFB8D6FB);
                    fill_rrect(c, tx - S(3), ty - S(3), tw + S(6), th + S(6), SF(2), sel ? 0xFFDCEBFC : 0xFFF2F8FF);
                }
                /* only the pictures in view are read (the first paint reads them in turn) */
                if (ty + th >= 0 && ty < c->h) {
                    Img *im = set_wall_thumb(k, tw * 2, th * 2);
                    if (im) {
                        double sw = im->w, sh = im->w * (double)th / tw;
                        if (sh > im->h) { sh = im->h; sw = im->h * (double)tw / th; }
                        draw_img(c, im, tx, ty, tw, th, (int)((im->w - sw) / 2), (int)((im->h - sh) / 2), (int)sw, (int)sh, 255);
                    } else fill_rect(c, tx, ty, tw, th, 0xFFE4E8EC);
                    frame_rect(c, tx, ty, tw, th, 0x40000000);
                }
                cp_add_link(e, tx, ty - oy, tw, th, SL_WALL, k);
            }
            int rows = (g_nwalls + per - 1) / per;
            y += rows * (th + gap) + S(2);
            break;
        }
        }
    }
    if (bx >= 0) y += S(23) + S(8);
    e->vs.total = y - oy + S(14);
}

/* the categories in the left pane: 24 px icons, 30 px rows */
#define SET_NAV_ROW 30

static void set_nav_paint(ExWin *e, Canvas *c)
{
    RECT r = e->rc_tree;
    if (r.right <= r.left) return;
    fill_rect(c, r.left, r.top, r.right - r.left, S(26), 0xFFA0A0A0);
    RECT hr = { r.left + S(8), r.top, r.right - S(8), r.top + S(26) };
    TextFx sh;
    memset(&sh, 0, sizeof(sh));
    sh.shadow = 0x4D000000;
    sh.sdy = S(1) > 0 ? S(1) : 1;
    text_fx(c, font(13, FW_NORMAL), L"Settings", hr, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
    int top = r.top + S(26), w = r.right - r.left, h = r.bottom - top;
    if (h <= 0 || !canvas_make(&e->pane, w, h)) return;
    Canvas *p = &e->pane;
    set_rect(p, 0, 0, w, h, ex_paper(e, TRUE));
    HFONT f = font(12, FW_NORMAL);
    int y = S(4) - e->tvs.pos;
    for (int i = 0; i < set_page_count(); i++, y += S(SET_NAV_ROW)) {
        BOOL sel = set_nav_page(e->loc.cat) == i, hot = e->tree_hot == i;
        int rw = w - (sb_needed(&e->tvs) ? S(17) : 0) - S(8);
        if (sel) {
            static const Stop st[] = { { 0, 0xFFDCF4FC }, { 1000, 0xFFC1E6F7 } };
            fill_rrect(p, S(4), y, rw, S(SET_NAV_ROW) - S(2), SF(3), 0xFF8EC4DF);
            fill_rrect_vgrad(p, S(5), y + 1, rw - 2, S(SET_NAV_ROW) - S(2) - 2, SF(2), st, 2);
        } else if (hot) {
            fill_rrect(p, S(4), y, rw, S(SET_NAV_ROW) - S(2), SF(3), 0xFFC4E2F1);
            fill_rrect(p, S(5), y + 1, rw - 2, S(SET_NAV_ROW) - S(2) - 2, SF(2), 0xFFF0F8FC);
        }
        Img *im = set_page_icon(i);
        if (im) draw_img_at(p, im, S(9), y + (S(SET_NAV_ROW) - S(2) - S(24)) / 2, S(24), S(24), 255);
        text_at(p, f, SET_PAGES[i].name, S(39), y, rw - S(37), S(SET_NAV_ROW) - S(2), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS,
                sel ? 0xFF000000 : INK);
    }
    canvas_blit(c, p, r.left, top);
    sb_paint(&e->tvs, c);
}

static int set_nav_row_at(ExWin *e, int x, int y)
{
    if (x < e->rc_tree.left || x >= e->rc_tree.right - (sb_needed(&e->tvs) ? S(17) : 0) || y < e->rc_treehead.bottom || y >= e->rc_tree.bottom) return -1;
    int y0 = y - e->rc_treehead.bottom - S(4) + e->tvs.pos;
    if (y0 < 0) return -1;
    int row = y0 / S(SET_NAV_ROW);
    return row < set_page_count() ? row : -1;
}

static void about_open(void);

static void set_run_target(const wchar_t *t)
{
    if (!wcsncmp(t, L"lh:", 3)) { cp_run(t); return; }
    const wchar_t *bar = wcschr(t, L'|');
    if (bar) {
        wchar_t prog[MAX_PATH];
        size_t n = (size_t)(bar - t);
        if (n >= MAX_PATH) n = MAX_PATH - 1;
        wcsncpy(prog, t, n);
        prog[n] = 0;
        launch(prog, bar + 1);
    } else if (!wcsncmp(t, L"ms-settings:", 12) || wcschr(t, L':')) {
        launch(t, NULL);
    } else {
        /* a .cpl, .msc or .exe by name */
        size_t n = wcslen(t);
        if (n > 4 && !_wcsicmp(t + n - 4, L".cpl")) launch(L"control.exe", t);
        else launch(t, NULL);
    }
}

static void set_link_do(ExWin *e, int kind, int arg)
{
    if (kind == SL_CATEGORY) {
        ExLoc loc = { LK_SETTINGS, arg, NULL, 0 };
        ex_navigate(e, &loc, TRUE);
        return;
    }
    if (kind == SL_WALL) {
        if (arg < 0 || arg >= g_nwalls) return;
        HWND owner=e->h;
        wchar_t path[MAX_PATH];
        wcscpy(path,g_walls[arg].path);
        if (MessageBoxW(owner,L"Set this picture as your Windows wallpaper? It will remain after you exit Longhorn Shell.",L"Desktop background",MB_YESNO|MB_ICONQUESTION)!=IDYES) return;
        Img check={0};
        if (!pack_local(pack.root) || !pack_image(path,112,70,&check) ||
            !SystemParametersInfoW(SPI_SETDESKWALLPAPER,0,path,SPIF_UPDATEINIFILE|SPIF_SENDCHANGE))
            MessageBoxW(owner,L"Windows could not apply this picture. Check that the file is still available.",L"Desktop background",MB_ICONWARNING);
        img_free(&check);
        InvalidateRect(owner,NULL,FALSE);
        return;
    }
    if (arg < 0 || arg >= SET_NDEFS) return;
    const SetDef *d = &SET_DEFS[arg];
    switch (kind) {
    case SL_CHECK:
        set_store(d->reg, set_value(d) ? 0 : 1);
        set_broadcast();
        break;
    case SL_RADIO:
        set_store(d->reg, (DWORD)d->val);
        set_broadcast();
        break;
    case SL_PAGE: {
        ExLoc loc = { LK_SETTINGS, d->val, NULL, 0 };
        ex_navigate(e, &loc, TRUE);
        break;
    }
    case SL_TASK:
        set_run_target(d->target);
        break;
    case SL_BUTTON:
        if (!wcscmp(d->target,L"import") || !wcscmp(d->target,L"reset") || !wcscmp(d->target,L"folder")) set_resources(e->h,d->target);
        else if (!wcscmp(d->target,L"gallery")) {
            ExLoc loc={LK_SETTINGS,SP_APPEARANCE,NULL,0};
            ex_navigate(e,&loc,TRUE);
        }
        else if (!wcscmp(d->target, L"control")) open_control();
        else if (!wcscmp(d->target, L"about")) about_open();
        else if (!wcscmp(d->target, L"classic") || !wcscmp(d->target, L"modern")) {
            DWORD on = !wcscmp(d->target, L"modern");
            set_store(L"StartSearch", on);
            set_store(L"TaskbarSearch", on);
            set_store(L"TaskbarDesktops", on);
            set_store(L"AllProgramsList", on);
            set_store(L"TrayOnTaskbar", on);
            set_store(L"ClockOnTaskbar", on);
            set_store(L"NotificationCenter", on);
            set_store(L"GlassPanes", on);
            set_store(L"GlassMaximized", on);
            set_broadcast();
        }
        break;
    }
    for (int i = 0; i < EXW_MAX; i++) if (g_exw[i] && g_exw[i]->loc.kind == LK_SETTINGS) ex_invalidate(g_exw[i]);
}

/* Settings ... opens the Longhorn Settings (the page named by "page", or the first) */
static void settings_open(const wchar_t *page)
{
    if ((!page || (_wcsicmp(page, L"longhorn") && _wcsicmp(page, L"appearance"))) && !reg_dword(L"LonghornSettings", 1)) { launch(L"ms-settings:", NULL); return; }
    int target = set_page_index(page);
    for (int i = 0; i < EXW_MAX; ++i) {
        ExWin *e = g_exw[i];
        if (!e || e->loc.kind != LK_SETTINGS) continue;
        if (page && *page && (target != e->loc.cat || e->search.n)) {
            ExLoc loc = { LK_SETTINGS, target, NULL, 0 };
            ex_navigate(e, &loc, TRUE);
        }
        if (IsIconic(e->h)) ShowWindow(e->h, SW_RESTORE);
        force_foreground(e->h);
        return;
    }
    ex_open(NULL, LK_SETTINGS, target);
}

/* ---------------------------------------------------------------------------------------------------- About Windows */
/* the 4074 winver: the Longhorn banner over the version, the copyright and the licence, and an OK button */
static Frame g_about_f;
static Img g_about_banner;
static BOOL g_about_ok_hot, g_about_ok_down;

static RECT about_ok_rect(void)
{
    RECT cl = frame_client(&g_about_f);
    RECT r = { cl.right - S(12) - S(75), cl.bottom - S(12) - S(23), cl.right - S(12), cl.bottom - S(12) };
    return r;
}

static void about_paint(HDC dc)
{
    Frame *f = &g_about_f;
    if (!canvas_make(&g_about_cv, f->w, f->hgt)) return;
    Canvas *c = &g_about_cv;
    canvas_clear(c);
    frame_paint(f, c);
    frame_title(f, c, L"About Longhorn Shell", NULL);
    RECT cl = frame_client(f);
    int w = cl.right - cl.left;
    fill_rect(c, cl.left, cl.top, w, cl.bottom - cl.top, 0xFFFFFFFF);
    /* the banner: the Longhorn flag and name on the band of the Explorer */
    int bh = S(78);
    if (g_band.px) draw_img(c, &g_band, cl.left, cl.top, w, bh, 0, 0, g_band.w, g_band.w * bh / (w ? w : 1) < g_band.h ? g_band.w * bh / (w ? w : 1) : g_band.h, 255);
    else fill_rect(c, cl.left, cl.top, w, bh, 0xFF2D4E8E);
    Img flag;
    memset(&flag, 0, sizeof(flag));
    if (img_load(L"lhflag", &flag)) {
        int fh = S(52), fw = flag.w * fh / (flag.h ? flag.h : 1);
        draw_img_at(c, &flag, cl.left + S(18), cl.top + (bh - fh) / 2, fw, fh, 255);
        img_free(&flag);
    }
    TextFx sh;
    memset(&sh, 0, sizeof(sh));
    sh.shadow = 0x80000000;
    sh.sdy = S(1) > 0 ? S(1) : 1;
    sh.shadow_r = S(2);
    RECT t1 = { cl.left + S(90), cl.top + S(14), cl.right - S(10), cl.top + S(34) };
    text_fx(c, font(13.33, FW_NORMAL), L"NeXTELCAS", t1, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
    RECT t2 = { cl.left + S(90), cl.top + S(33), cl.right - S(10), cl.top + S(64) };
    text_fx(c, font(26, FW_NORMAL), L"Codename Longhorn", t2, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
    fill_rect(c, cl.left, cl.top + bh, w, S(1), 0xFF92F6E1);
    /* the text */
    HFONT ft = font(12, FW_NORMAL);
    wchar_t os[128], build[96], name[128], org[128], line[400];
    set_fact(L"os", os, 128);
    set_fact(L"build", build, 96);
    set_reg_str(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"RegisteredOwner", name, 128);
    set_reg_str(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"RegisteredOrganization", org, 128);
    if (g_ex_shots) { str_copy(name, L"NeXTELCAS", 128); org[0] = 0; }
    if (!name[0]) { DWORD cch = 128; GetUserNameW(name, &cch); }
    int x = cl.left + S(18), y = cl.top + bh + S(16);
    const int lh = S(17);
    text_at(c, ft, L"Longhorn Shell for Windows 11", x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER, 0xFF000000); y += lh;
    text_at(c, ft, L"Inspired by Build 4074.idx02.040425-1535", x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000); y += lh;
    _snwprintf(line, 400, L"Longhorn desktop %s on %s %s", LH_SHELL_VERSION, os, build);
    text_at(c, ft, line, x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000); y += lh;
    text_at(c, ft, L"Independent fan project. Unaffiliated with Microsoft.", x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER, 0xFF000000); y += lh + S(12);
    text_at(c, ft, L"Windows is registered to:", x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000); y += lh;
    text_at(c, ft, name, x + S(18), y, w - S(54), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000); y += lh;
    if (org[0]) { text_at(c, ft, org, x + S(18), y, w - S(54), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000); y += lh; }
    y += S(10);
    fill_rect(c, x, y, w - S(36), S(1), 0xFFD5DCE3);
    y += S(10);
    MEMORYSTATUSEX ms;
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        wchar_t kb[64];
        NUMBERFMTW nf = { 0, 0, 3, L".", L",", 0 };
        wchar_t raw[40];
        _snwprintf(raw, 40, L"%llu", (unsigned long long)(ms.ullTotalPhys / 1024));
        if (!GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0, raw, &nf, kb, 64)) str_copy(kb, raw, 64);
        _snwprintf(line, 400, L"Physical memory available to Windows: %s KB", kb);
        text_at(c, ft, line, x, y, w - S(36), lh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
    }
    RECT ok = about_ok_rect();
    set_button(c, ok.left, ok.top, L"OK", g_about_ok_hot, g_about_ok_down);
    frame_present(f, dc, c);
}

static LRESULT CALLBACK about_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_NCPAINT: return 0;
    case WM_NCCALCSIZE: return frame_nccalcsize(h, wp, lp);
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        RECT ok = about_ok_rect();
        BOOL on = pt_in(&ok, p.x, p.y) || frame_cap_hit(&g_about_f, p.x, p.y);
        return frame_hit(&g_about_f, p.x, p.y, on);
    }
    case WM_NCACTIVATE:
        g_about_f.active = wp != 0;
        InvalidateRect(h, NULL, FALSE);
        return DefWindowProcW(h, msg, wp, -1);
    case WM_SIZE:
        frame_resized(&g_about_f);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        about_paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_about_f, msg, x, y)) return 0;
        RECT ok = about_ok_rect();
        BOOL hot = pt_in(&ok, x, y);
        if (hot != g_about_ok_hot) { g_about_ok_hot = hot; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        frame_mouse(&g_about_f, msg, 0, 0);
        if (g_about_ok_hot) { g_about_ok_hot = FALSE; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_about_f, msg, x, y)) return 0;
        RECT ok = about_ok_rect();
        if (pt_in(&ok, x, y)) { g_about_ok_down = TRUE; SetCapture(h); InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_about_f, msg, x, y)) return 0;
        if (g_about_ok_down) {
            g_about_ok_down = FALSE;
            ReleaseCapture();
            RECT ok = about_ok_rect();
            if (pt_in(&ok, x, y)) DestroyWindow(h);
            else InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (menus_open() && menu_key(wp)) return 0;
        if (wp == VK_RETURN || wp == VK_ESCAPE || wp == VK_SPACE) DestroyWindow(h);
        return 0;
    case WM_NCRBUTTONUP:
        if (wp == HTCAPTION) { frame_sysmenu(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
        break;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        g_about = NULL;
        canvas_free(&g_about_cv);
        if (g_explorer_mode) PostMessageW(g_exhost, WM_APP + 51, 0, 0); /* the process may end when nothing is open */
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void about_open(void)
{
    if (g_about) { ShowWindow(g_about, SW_RESTORE); SetForegroundWindow(g_about); return; }
    static BOOL reg;
    if (!reg) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = about_proc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"LonghornAbout";
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        wc.hIconSm = wc.hIcon;
        RegisterClassExW(&wc);
        reg = TRUE;
    }
    if (!g_band.px) img_load(L"ex-band", &g_band);
    memset(&g_about_f, 0, sizeof(g_about_f));
    g_about_f.top = 27;
    g_about_f.dialog = TRUE;
    g_about_f.no_min = g_about_f.no_max = TRUE;
    int w = S(520), hgt = S(27) + S(330);
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - hgt) / 3;
    g_about = CreateWindowExW(WS_EX_APPWINDOW, L"LonghornAbout", L"About Longhorn Shell", JADE_DIALOG_STYLE,
                              x, y, w, hgt, NULL, NULL, g_inst, NULL);
    if (!g_about) return;
    g_about_f.h = g_about;
    frame_attach(&g_about_f);
    frame_resized(&g_about_f);
    frame_show(g_about, SW_SHOW);
    SetForegroundWindow(g_about);
}

/* how many Settings and About windows are open (the Explorer process ends when no window is left) */
static int settings_windows(void) { return prop_count() + (g_about ? 1 : 0); }
