[Setup]
AppName=Worship Rig
AppVersion=1.0
DefaultDirName={autopf}\Worship Rig
DefaultGroupName=Worship Rig
OutputDir=installer
OutputBaseFilename=WorshipRigSetup
ArchitecturesInstallIn64BitMode=x64compatible
[Files]
Source: "build\WorshipRig_artefacts\Release\Standalone\Worship Rig.exe"; DestDir: "{app}"
[Icons]
Name: "{group}\Worship Rig"; Filename: "{app}\Worship Rig.exe"
Name: "{autodesktop}\Worship Rig"; Filename: "{app}\Worship Rig.exe"
