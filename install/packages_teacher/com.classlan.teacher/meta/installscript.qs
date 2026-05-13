function Component()
{
    this.createOperations = function()
    {
        component.createOperations();

        component.addOperation("CreateShortcut",
                              "@TargetDir@/ClassLANTeacher.exe",
                              "@DesktopDir@/ClassLAN Teacher.lnk",
                              "workingDirectory=@TargetDir@");

        component.addOperation("CreateShortcut",
                              "@TargetDir@/ClassLANTeacher.exe",
                              "@StartMenuDir@/Programs/ClassLAN Teacher.lnk",
                              "workingDirectory=@TargetDir@");
    };

    this.aboutToUninstall = function()
    {
        try {
            installer.execute("reg.exe", ["delete", "HKEY_CURRENT_USER\\Software\\ClassLAN", "/f"]);
        } catch(e) {
            console.log("Failed to clean registry: " + e);
        }
        return true;
    };
}
