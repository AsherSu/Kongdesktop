[Setup]
AppId=KongdesktopInstallerShutdownIsolatedVerification
AppName=Kongdesktop Installer Shutdown Verification
AppVersion=1
DefaultDirName={tmp}\KongdesktopInstallerShutdownVerification
PrivilegesRequired=lowest
Uninstallable=no
CreateUninstallRegKey=no
DisableProgramGroupPage=yes
CloseApplications=no
RestartApplications=no
OutputDir={#OutputDir}
OutputBaseFilename=installer-shutdown-verification
Compression=lzma2

[Files]
Source: "{#ShutdownHelperFile}"; DestDir: "{tmp}"; DestName: "KongdesktopSetupShutdown.exe"; Flags: dontcopy
Source: "{#ReplacementFile}"; DestDir: "{app}"; DestName: "KongdesktopShell.exe"; Flags: ignoreversion

[Code]
#include ShutdownCode
