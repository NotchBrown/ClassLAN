function Component()
{
    this.createOperations = function()
    {
        component.createOperations();

        component.addOperation("CreateShortcut",
                              "@TargetDir@/ClassLANStudent.exe",
                              "@DesktopDir@/ClassLAN Student.lnk",
                              "workingDirectory=@TargetDir@");

        component.addOperation("CreateShortcut",
                              "@TargetDir@/ClassLANStudent.exe",
                              "@StartMenuDir@/Programs/ClassLAN Student.lnk",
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
