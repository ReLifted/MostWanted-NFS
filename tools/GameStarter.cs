// A Windows entry point for games that do not need a native bootstrapper.
using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;

internal static class GameStarter
{
    [STAThread]
    static int Main()
    {
        string root = AppDomain.CurrentDomain.BaseDirectory;
        string manifest = Path.Combine(root, "relifted.game.json");
        string data = Path.Combine(root, "data");
        string launcher = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                       "ReLifted", "Launcher", "ReLiftedLauncher.exe");
        try
        {
            if (!File.Exists(manifest)) throw new IOException("Missing relifted.game.json. Repair the game installation.");
            if (!File.Exists(launcher) && File.Exists(Path.Combine(data, "relifted.portable")))
                launcher = Path.Combine(data, "ReLiftedLauncher.exe");
            if (!File.Exists(launcher)) throw new IOException("Install or repair ReLifted Launcher and try again.");
            using (Process child = Process.Start(new ProcessStartInfo(launcher, "--manifest \"" + manifest + "\"") {
                WorkingDirectory = root, UseShellExecute = false
            }))
                return child == null ? 1 : 0;
        }
        catch (Exception ex)
        {
            MessageBox.Show(ex.Message, "ReLifted", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }
}
