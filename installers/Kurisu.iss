; Kurisu 1.4.1 — Windows installer (Inno Setup 6).
;
; Build on the Windows machine AFTER the plugin has been built,
; with Inno Setup's ISCC.exe:   ISCC.exe installers\Kurisu.iss
; The artefacts live in the LOCAL build folder
; (%USERPROFILE%\KurisuBuild\build-win\Kurisu_artefacts\Release),
; not in the project tree: build-windows-all.bat passes their
; location as /DArtefacts=... when it compiles this script.
; Compiled by hand without the define, the historical in-project
; path below is used as the fallback. (Playbook A52.)
; Produces dist\Kurisu-1.4.1.Windows.Installer.exe which installs:
;   Kurisu.exe         -> C:\Program Files\Kurisu (+ Start-menu shortcut)
;   Kurisu.vst3        -> C:\Program Files\Common Files\VST3
;   Kurisu-User-Manual-EN.pdf, Kurisu-User-Manual-JP.pdf
;                      -> C:\Program Files\Kurisu\Manuals
;
; The Manuals folder is one of the two places the About page's
; "User Manual (PDF)" button looks for a local copy (the other is
; %APPDATA%\Chris Hale\Kurisu\Manuals). The PDFs are a release-stage
; deliverable: drop them in manuals\ next to the project root before
; compiling this script. Both manual entries use
; skipifsourcedoesntexist, so the installer still builds without
; them — the button then falls back to the online copies on the
; GitHub release.
;
; The installer is UNSIGNED: SmartScreen will warn; "More info ->
; Run anyway" bypasses it, as the manuals describe.

#define AppName "Kurisu"
#define AppVersion "1.4.1"
#ifndef Artefacts
#define Artefacts "..\build-win\Kurisu_artefacts\Release"
#endif

[Setup]
AppId={{CC4E0B8D-6C11-4A6E-A7FF-32ACF5DB2DF6}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Chris Hale
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Kurisu-{#AppVersion}.Windows.Installer
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName} {#AppVersion}

[Files]
; Standalone app
Source: "{#Artefacts}\Standalone\Kurisu.exe"; DestDir: "{app}"; Flags: ignoreversion
; VST3 (a folder bundle on Windows too)
Source: "{#Artefacts}\VST3\Kurisu.vst3\*"; DestDir: "{commoncf}\VST3\Kurisu.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Manuals (release-stage PDFs; skipped silently until they exist)
Source: "..\manuals\Kurisu-User-Manual-EN.pdf"; DestDir: "{app}\Manuals"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\manuals\Kurisu-User-Manual-JP.pdf"; DestDir: "{app}\Manuals"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\Kurisu"; Filename: "{app}\Kurisu.exe"
Name: "{group}\Uninstall Kurisu"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Kurisu.exe"; Description: "Launch Kurisu"; Flags: nowait postinstall skipifsilent unchecked
