IF NOT EXIST artifacts mkdir artifacts
IF NOT EXIST artifacts\data mkdir artifacts\data

xcopy /E /Y data artifacts\data
xcopy /Y tools\workbench\workbench.exe artifacts
xcopy /Y tools\workbench\update_list.json artifacts
xcopy /Y build\install\bin\* artifacts

IF EXIST build\Release\deceptus.pdb xcopy /C /Y build\Release\deceptus.pdb artifacts

IF EXIST build\deceptus.pdb xcopy /C /Y build\deceptus.pdb artifacts
