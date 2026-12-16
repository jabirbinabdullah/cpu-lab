<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab: Building, installing and releasing (Phase 8)

This guide is for the lecturer. It goes one step at a time. If a step shows red text, copy all
of it and send it with the step number; that is enough to find the problem.

- Part 1: Set up your Windows PC once (about one hour, mostly waiting for downloads).
- Part 2: Build and try the app from Visual Studio.
- Part 3: Get the installer. GitHub makes it for you, so you need Parts 1 and 2 only if you
  want to change the code.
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

   The repository is public, so no sign-in is needed. To get a branch that is not merged yet,
   add `git checkout <branch name>`.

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

## Part 3. Get the installer

### The easy way: download it from GitHub (no Visual Studio needed)

Every time code is pushed, GitHub builds CPU Lab, signs the installer, installs it on one of its
own Windows PCs to check that it works, and keeps the installer folder for you to download.

1. Open https://github.com/jabirbinabdullah/cpu-lab/actions and sign in to GitHub (GitHub only
   lets signed-in people download build results).
2. Click the newest run with a green tick. Until version 1.0 is out, pick a run of the
   `phase-8-release` branch; after that, a run of `main`.
3. Scroll to the bottom, to **Artifacts**, and click **CpuLab-installer-x64**. A `.zip` file
   downloads.
4. Right-click the `.zip` and choose **Extract All**. The folder you get is the installer folder
   that Part 4 copies to the lab PCs.

GitHub keeps these downloads for 90 days. For version 1.0, the same folder also goes on the
repository's Releases page, where it stays.

**About the signature.** Windows only installs a package that is signed by a certificate it
trusts. Each GitHub build makes its own **CPU Lab Classroom** certificate, signs the package with
it, and puts the public part (`CpuLab-classroom.cer`) in the folder. The secret part is thrown
away together with GitHub's PC when the build ends, so nobody holds it and there is nothing for
you to keep safe. `Install-CpuLab.ps1` tells each lab PC to trust the certificate that came in its
folder, so a newer version installs the same way.

### The other way: make it on your own PC (after Parts 1 and 2)

1. In **Developer PowerShell for VS 2022**, in the `cpu-lab` folder, type:

   ```powershell
   .\scripts\package-msix.ps1
   ```

2. The first time, the script makes a **CPU Lab Classroom** signing certificate and keeps it in
   your Windows certificate store (Current User, Personal). Later runs use it again.
3. When it finishes it prints `Done` in green and the name of the folder, for example
   `out\release\CpuLab-1.0.0-x64`, plus a `.zip` of that folder.

The script checks the package before it says Done: the three engines, `CpuLab.exe` and the
licence files must be inside, and Microsoft's runtime must not be (Windows installs it
separately, see Part 6). If a check fails, it lists what is wrong in red.

### What is in the installer folder

| File | What it is |
| --- | --- |
| `CpuLab-1.0.0-x64.msix` | The installer package (signed). |
| `CpuLab-classroom.cer` | The public part of the signing certificate. Lab PCs need it to trust the package. It is safe to share. |
| `Install-CpuLab.ps1` | Installs the certificate, Microsoft's packages from `Dependencies`, and CPU Lab for every user of the PC. |
| `Dependencies\` | Microsoft's own packages that CPU Lab needs: the Visual C++ runtime (`Microsoft.VCLibs`) and the Windows App SDK runtime. |
| `CpuLab-1.0.0-source.zip` | CPU Lab's source code, so the GPL source goes with every copy. |
| `LICENSE`, `THIRD-PARTY-NOTICES.md` | The licences. |
| `README.txt` | The install steps from Part 4, short version. |

## Part 4. Install CPU Lab on the lab PCs

You need administrator rights once per PC. Students do not; after this, every account on the PC
has CPU Lab in its Start menu, including accounts made later.

1. Copy the whole installer folder from Part 3 to the lab PC (USB stick or a network share).
   Keep the `Dependencies` folder inside it: it holds Microsoft's packages that CPU Lab needs,
   so the lab PC needs no internet connection.
2. On the lab PC, open the Start menu, type `PowerShell`, right-click **Windows PowerShell** and
   choose **Run as administrator**.
3. Go to the folder and run the script, for example:

   ```powershell
   cd C:\Users\Public\Downloads\CpuLab-1.0.0-x64
   powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1
   ```

4. It prints each step. At the end, open the Start menu and type `CPU Lab`.

To update, run the new version's script the same way; it replaces the old version. To remove
CPU Lab from the PC, add `-Uninstall`:

```powershell
powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1 -Uninstall
```

Settings (text size, colours) are kept per student account. Windows removes them when CPU Lab
is removed.

If the PCs are managed centrally (Intune, Configuration Manager or Group Policy), give the IT
team the `.msix`, the `.cer` and the packages in `Dependencies`. They are standard Windows
packages.

## Part 5. Release checklist for version 1.0

Nothing in this list goes public until you say yes.

1. Get the installer (Part 3) and install it on one lab PC (Part 4).
2. Do the manual tests in `docs/06-manual-tests.md` on that PC, including section 7 (installer).
   Note every Fail; I fix them and you rebuild.
3. Change the version from 0.8.0 to 1.0.0 in the six files listed in `CLAUDE.md` (I can do this).
4. Bring the work into `main`.
5. On the repository's GitHub page, open **Releases**, then **Draft a new release**. Under
   **Choose a tag**, type `v1.0.0` and pick **Create new tag: v1.0.0 on publish**, with `main` as
   the target. Title: `CPU Lab 1.0.0`. Paste the text of `docs/release-notes-1.0.md` without
   its first heading, then press **Publish release**. The repository is public, so anyone can
   download it from then on.
6. The new tag makes GitHub build, sign and test the installer again. When that finishes,
   `scripts/draft-release.ps1` adds `CpuLab-1.0.0-x64.zip` and
   `CpuLab-1.0.0-source.zip` to the release. (If the tag is pushed with Git instead, the script
   makes a draft release with the files and the text, for a person to publish.)
7. Share the `.zip` with the lab technicians. Students get CPU Lab from the lab PCs.

## Part 6. Decisions behind the installer

**Microsoft's runtime is installed separately, not inside CPU Lab.** The app's package says it
needs the Windows App SDK runtime (`Microsoft.WindowsAppRuntime.2`, version 2.7.2 or newer) and
the Visual C++ runtime (`Microsoft.VCLibs.140.00`), and Windows installs each as its own shared
package. The installer folder carries Microsoft's own, unchanged packages for both in
`Dependencies`, so lab PCs need no download; they are not inside CPU Lab's package. This keeps
Microsoft's files, which come under Microsoft's licence and not the GPL, out of CPU Lab's
package (audit open question 1 in `docs/07-audit.md`). Other apps share the same runtime, and
Windows Update keeps it patched. This is an engineering judgement, not legal advice.

The build from Visual Studio (Part 2) still copies the runtime beside `CpuLab.exe`, so you can
run it without installing anything. That build is for development only; do not hand it out.

**Self-signed classroom certificate.** A certificate from a public certificate authority costs
money every year. For lab PCs that you or IT set up, a self-signed certificate is enough: the
install script makes Windows trust it (Local Machine, Trusted People). If CPU Lab is ever
published in the Microsoft Store, the Store signs it instead.

**A new certificate for every GitHub build.** GitHub could keep one certificate as a secret, but
then someone has to make it, guard its password and store it in GitHub. Instead, each build makes
a certificate on GitHub's PC and throws the secret part away when the build ends. Windows matches
an update to the installed app by the publisher name (`CN=CPU Lab Classroom`), not by the
certificate, so updates still install. Each lab PC ends up trusting a few CPU Lab certificates,
whose secret parts no longer exist, so nobody can sign anything else with them.

**Source code goes with every copy.** CPU Lab is GPL-2.0, so anyone who hands out the app must
also offer its source. The release folder includes `CpuLab-<version>-source.zip`, made with
`git archive` from the commit you built. The three engines' versions and the patches CPU Lab
applies (to Keystone) are named in `THIRD-PARTY-NOTICES.md` and kept in `vcpkg-overlay/`, which is
inside the source zip. The GitHub repository is public as well, which is the other way to offer the source.

**x64 only.** The installer is for 64-bit x64 Windows. It also runs on ARM64 Windows PCs through
Windows' x64 emulation. A native ARM64 package waits on vcpkg's Unicorn package.
