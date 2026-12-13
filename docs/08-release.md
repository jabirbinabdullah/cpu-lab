<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab: Building, installing and releasing (Phase 8)

This guide is for the lecturer. It goes one step at a time. If a step shows red text, copy all
of it and send it with the step number; that is enough to find the problem.

- Part 1: Set up your Windows PC once (about one hour, mostly waiting for downloads).
- Part 2: Build and try the app from Visual Studio.
- Part 3: Make the installer.
- Part 4: Install CPU Lab on the lab PCs.
- Part 5: Release checklist for version 1.0.
- Part 6: Decisions behind the installer.

## Part 1. Set up your Windows PC once

You need Windows 10 (version 1809 or newer) or Windows 11, 64-bit, with about 30 GB free.

1. **Visual Studio 2022.** Download "Visual Studio Community 2022" from Microsoft's Visual Studio
   site and run it. In the Workloads list tick:
   - **Desktop development with C++**
   - **WinUI application development**, and on the right, under Optional, tick
     **C++ WinUI app development tools**.

   Press Install and wait. Restart the PC if it asks.
2. **Git.** Install "Git for Windows" with the default choices. (Visual Studio may have
   installed it already; step 4 shows whether it did.)
3. **vcpkg** (it builds the three engines). Open the Start menu, type
   `Developer PowerShell for VS 2022` and open it. Then type these lines one at a time:

   ```powershell
   git clone https://github.com/microsoft/vcpkg C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   setx VCPKG_ROOT C:\vcpkg
   ```

   Close the window. `setx` only takes effect in windows you open after it.
4. **Get the CPU Lab code.** Open **Developer PowerShell for VS 2022** again and type:

   ```powershell
   cd $HOME\Documents
   git clone https://github.com/jabirbinabdullah/cpu-lab
   cd cpu-lab
   ```

   The repository is private, so Git asks you to sign in to GitHub the first time. To get a
   branch that is not merged yet, add `git checkout <branch name>`.

5. **Let PowerShell run the CPU Lab scripts.** Windows blocks PowerShell scripts at first. In
   the same window, type this once (it lets you run scripts that are on your own PC):

   ```powershell
   Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
   ```

   Answer `Y` if it asks.

Check: type `git --version`, `cmake --version` and `echo $env:VCPKG_ROOT`. Each should print
something. If `cmake` is not found, run the Visual Studio Installer, press Modify and tick
**C++ CMake tools for Windows** in the Desktop development with C++ workload.

## Part 2. Build and try the app from Visual Studio

Do this when you change the code and want to see the change straight away.

1. In **Developer PowerShell for VS 2022**, in the `cpu-lab` folder, type:

   ```powershell
   .\scripts\build-app-deps.ps1
   ```

   The first run takes 20 to 40 minutes, because vcpkg builds the engines. Later runs are quick.
2. Open `app\CpuLab.sln` in Visual Studio (double-click it).
3. At the top, pick **Release** (or Debug) and **x64**, then press **F5**.

CPU Lab opens. This build runs straight from Visual Studio's output folder and needs nothing
installed. Use the installer from Part 3 for the lab PCs.

## Part 3. Make the installer

1. In **Developer PowerShell for VS 2022**, in the `cpu-lab` folder, type:

   ```powershell
   .\scripts\package-msix.ps1
   ```

2. The first time, the script makes a signing certificate called **CPU Lab Classroom** and keeps
   it in your Windows certificate store (Current User, Personal). Every later version must be
   signed with the same certificate, or lab PCs will refuse the update.
3. When it finishes it prints `Done` in green and the name of a folder, for example
   `out\release\CpuLab-0.8.0-x64`, plus a `.zip` of that folder. The folder holds:

   | File | What it is |
   | --- | --- |
   | `CpuLab-0.8.0-x64.msix` | The installer package (signed). |
   | `CpuLab-classroom.cer` | The public part of your certificate. Lab PCs need it to trust the package. It is safe to share. |
   | `Install-CpuLab.ps1` | Installs the certificate, checks Microsoft's runtime and installs CPU Lab for every user of the PC. |
   | `CpuLab-0.8.0-source.zip` | CPU Lab's source code, so the GPL source goes with every copy. |
   | `LICENSE`, `THIRD-PARTY-NOTICES.md` | The licences. |
   | `README.txt` | The install steps from Part 4, short version. |

4. **Back up the certificate once**, so a new PC can sign later versions. In the same window:

   ```powershell
   $cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object Subject -eq 'CN=CPU Lab Classroom'
   Export-PfxCertificate -Cert $cert -FilePath $HOME\Documents\CpuLab-classroom.pfx -Password (Read-Host -AsSecureString 'Choose a password')
   ```

   Keep the `.pfx` file and its password private, for example on a USB stick. Never put the
   `.pfx` in the repository or share it with students: anyone with it can sign programs that lab
   PCs trust.

The script checks the package before it says Done: the three engines, `CpuLab.exe` and the
licence files must be inside, and Microsoft's runtime must not be (Windows installs it
separately, see Part 6). If a check fails, it lists what is wrong in red.

## Part 4. Install CPU Lab on the lab PCs

You need administrator rights once per PC. Students do not; after this, every account on the PC
has CPU Lab in its Start menu, including accounts made later.

1. **Get Microsoft's runtime installer once.** Open Microsoft's "Latest Windows App SDK
   downloads" page (search for those words, or follow the link in `README.txt`). Under
   Windows App SDK 2.7, download **Installer (x64)**. The file is called
   `windowsappruntimeinstall-x64.exe`. CPU Lab needs runtime version 2.7.2 or newer; if the page
   lists only an older 2.7 version, tell me and I will move CPU Lab to that version.
2. Put that `.exe` into the CPU Lab release folder, next to `Install-CpuLab.ps1`. Then copy the
   whole folder to the lab PC (USB stick or a network share).
3. On the lab PC, open the Start menu, type `PowerShell`, right-click **Windows PowerShell** and
   choose **Run as administrator**.
4. Go to the folder and run the script, for example:

   ```powershell
   cd C:\Users\Public\Downloads\CpuLab-0.8.0-x64
   powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1
   ```

5. It prints each step. At the end, open the Start menu and type `CPU Lab`.

To update, run the new version's script the same way; it replaces the old version. To remove
CPU Lab from the PC, add `-Uninstall`:

```powershell
powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1 -Uninstall
```

Settings (text size, colours) are kept per student account. Windows removes them when CPU Lab
is removed.

If the PCs are managed centrally (Intune, Configuration Manager or Group Policy), give the IT
team the `.msix`, the `.cer` and Microsoft's runtime installer. They are standard Windows
packages.

## Part 5. Release checklist for version 1.0

Nothing in this list goes public until you say yes.

1. Build the installer (Part 3) and install it on one lab PC (Part 4).
2. Do the manual tests in `docs/06-manual-tests.md` on that PC, including section 7 (installer).
   Note every Fail; I fix them and you rebuild.
3. Change the version from 0.8.0 to 1.0.0 in the six files listed in `CLAUDE.md` (I can do this).
4. Build the installer again, so the files are called `CpuLab-1.0.0-x64`.
5. Tag the release in Git as `v1.0.0` and create a GitHub release with the `.zip` from Part 3
   and the release notes in `docs/release-notes-1.0.md`. On a private repository only people
   you invite can see it.
6. Share the `.zip` with the lab technicians. Students get CPU Lab from the lab PCs.

## Part 6. Decisions behind the installer

**Microsoft's runtime is installed separately, not inside CPU Lab.** The app's package says it
needs the Windows App SDK runtime (`Microsoft.WindowsAppRuntime.2`, version 2.7.2 or newer), and
Windows installs that runtime as its own system package from Microsoft's installer. This keeps
Microsoft's files, which come under Microsoft's licence and not the GPL, out of CPU Lab's
package (audit open question 1 in `docs/07-audit.md`). Other apps share the same runtime, and
Windows Update keeps it patched. This is an engineering judgement, not legal advice.

The build from Visual Studio (Part 2) still copies the runtime beside `CpuLab.exe`, so you can
run it without installing anything. That build is for development only; do not hand it out.

**Self-signed classroom certificate.** A certificate from a public certificate authority costs
money every year. For lab PCs that you or IT set up, a self-signed certificate is enough: the
install script makes Windows trust it (Local Machine, Trusted People). If CPU Lab is ever
published in the Microsoft Store, the Store signs it instead.

**Source code goes with every copy.** CPU Lab is GPL-2.0, so anyone who hands out the app must
also offer its source. The release folder includes `CpuLab-<version>-source.zip`, made with
`git archive` from the commit you built. The three engines' versions and the patches CPU Lab
applies (to Keystone) are named in `THIRD-PARTY-NOTICES.md` and kept in `vcpkg-overlay/`, which is
inside the source zip. Making the GitHub repository public is the other way to offer the source;
that is your choice, and nothing changes visibility without your yes.

**x64 only.** The installer is for 64-bit x64 Windows. It also runs on ARM64 Windows PCs through
Windows' x64 emulation. A native ARM64 package waits on vcpkg's Unicorn package.
