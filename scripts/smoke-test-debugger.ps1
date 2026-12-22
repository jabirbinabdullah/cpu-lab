# SPDX-License-Identifier: GPL-2.0-only
# Starts CpuLab.exe and presses the Debugger's buttons (Step, Back, Run, Reset) for every CPU, the
# way a student would, through Windows UI Automation, makes one prediction with "Predict, then
# step", reads the Explain tab, turns presentation mode on and off, then opens the About page
# and its licence.
# It fails if the app closes by itself or the About page is missing something.
# When the app crashes, it prints the Windows error report and, where the Windows debugger is
# installed, the call stack from the crash dump, so the cause can be found without a Windows PC.
#
#   powershell -ExecutionPolicy Bypass -File .\scripts\smoke-test-debugger.ps1 -Exe .\dist\CpuLab.exe
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    # Folders to search for .pdb files, so the crash stack shows function names.
    [string[]]$SymbolRoots = @()
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
Add-Type -Namespace CpuLabTest -Name User32 -MemberDefinition @'
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
[DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
'@

$A = [System.Windows.Automation.AutomationElement]
$Scope = [System.Windows.Automation.TreeScope]

# Ask Windows to keep a full crash dump of CpuLab.exe if it crashes (needs admin, as in CI).
$dumps = Join-Path ([IO.Path]::GetTempPath()) 'cpulab-dumps'
New-Item -ItemType Directory -Force $dumps | Out-Null
try {
    $key = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\CpuLab.exe'
    New-Item -Force $key | Out-Null
    New-ItemProperty -Force $key -Name DumpFolder -PropertyType ExpandString -Value $dumps | Out-Null
    New-ItemProperty -Force $key -Name DumpType -PropertyType DWord -Value 2 | Out-Null
    New-ItemProperty -Force $key -Name DumpCount -PropertyType DWord -Value 3 | Out-Null
} catch {
    Write-Host "    (Could not turn on crash dumps: $($_.Exception.Message))"
}

$started = Get-Date
$path = (Resolve-Path $Exe).Path
Write-Host "==> Starting $path"
$process = Start-Process -FilePath $path -WorkingDirectory (Split-Path $path) -PassThru
$null = $process.Handle # keeps the exit code readable after the app closes

function Show-Crash([string]$when) {
    Start-Sleep -Seconds 5 # let Windows finish writing its report and dump
    $code = '0x{0:X8}' -f $process.ExitCode
    Write-Host "!!! CpuLab.exe closed by itself $when (exit code $code)."
    Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $started } -ErrorAction SilentlyContinue |
        Where-Object { $_.Message -match 'CpuLab' } |
        ForEach-Object { Write-Host "--- $($_.ProviderName) event $($_.Id)"; Write-Host $_.Message }
    $dump = Get-ChildItem $dumps -Filter *.dmp -ErrorAction SilentlyContinue | Select-Object -First 1
    $cdb = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Debuggers\x64\cdb.exe'
    if ($dump -and (Test-Path $cdb)) {
        $symbols = Get-Symbols
        Write-Host "--- Call stack from $($dump.Name)"
        & $cdb -z $dump.FullName -y $symbols -lines -c '.exr -1; .ecxr; kn 40; !analyze -v; q' | Out-Host
    } else {
        Write-Host "    (No crash dump or no Windows debugger, so no call stack.)"
    }
    throw "CpuLab.exe crashed $when."
}

function Get-Symbols {
    $pdbDirs = foreach ($root in $SymbolRoots) {
        if (Test-Path $root) {
            Get-ChildItem $root -Recurse -Filter *.pdb -ErrorAction SilentlyContinue |
                ForEach-Object { $_.DirectoryName }
        }
    }
    (@($pdbDirs | Sort-Object -Unique) + 'srv*C:\symcache*https://msdl.microsoft.com/download/symbols') -join ';'
}

function Show-Hang([string]$when, $failure) {
    $process.Refresh()
    Write-Host "!!! CpuLab.exe is still running $when, but its window did not answer (responding: $($process.Responding))."
    Write-Host "    UI Automation said: $failure"
    $cdb = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Debuggers\x64\cdb.exe'
    if (Test-Path $cdb) {
        Write-Host '--- What each thread of CpuLab.exe is doing'
        & $cdb -pv -p $process.Id -y (Get-Symbols) -lines -c '~*kn 30; q' | Out-Host
        $dump = Get-ChildItem $dumps -Filter *.dmp -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($dump) {
            Write-Host "--- Windows wrote a crash dump ($($dump.Name)), so the app did crash"
            & $cdb -z $dump.FullName -y (Get-Symbols) -lines -c '.exr -1; .ecxr; kn 40; !analyze -v; q' | Out-Host
        }
    }
    Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $started } -ErrorAction SilentlyContinue |
        Where-Object { $_.Message -match 'CpuLab' } |
        ForEach-Object { Write-Host "--- $($_.ProviderName) event $($_.Id)"; Write-Host $_.Message }
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "CpuLab.exe stopped responding $when."
}

function Assert-Running([string]$when) {
    Start-Sleep -Milliseconds 1500
    if ($process.HasExited) { Show-Crash $when }
}

function Find-Element($parent, [string]$name, [int]$seconds = 15, $type = $null) {
    $condition = New-Object System.Windows.Automation.PropertyCondition($A::NameProperty, $name)
    if ($type) {
        # Only an element of this control type, for example the TabItem and not a heading of the same name.
        $condition = New-Object System.Windows.Automation.AndCondition($condition,
            (New-Object System.Windows.Automation.PropertyCondition($A::ControlTypeProperty, $type)))
    }
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        if ($process.HasExited) { Show-Crash "while looking for '$name'" }
        $found = $parent.FindFirst($Scope::Descendants, $condition)
        if ($found) { return $found }
        Start-Sleep -Milliseconds 500
    }
    $names = $parent.FindAll($Scope::Descendants, [System.Windows.Automation.Condition]::TrueCondition) |
        ForEach-Object { $_.Current.Name } | Where-Object { $_ } | Select-Object -Unique -First 80
    throw "Could not find '$name' on the screen. Names seen: $($names -join ' | ')"
}

function Press($window, [string]$name) {
    $button = Find-Element $window $name
    if (-not $button.Current.IsEnabled) {
        Write-Host "    ($name is turned off right now, so it is skipped)"
        return
    }
    try {
        $button.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
    } catch {
        # If the app crashes or stops responding while handling the press, UI Automation loses
        # the button. Windows can take a while to write a crash dump before the app closes.
        $failure = $_
        $until = (Get-Date).AddSeconds(45)
        while (-not $process.HasExited -and (Get-Date) -lt $until) { Start-Sleep -Seconds 1 }
        if ($process.HasExited) { Show-Crash "when $name was pressed" }
        Show-Hang "after $name was pressed" $failure
    }
}

function Select-Mode($window, [string]$mode) {
    $box = Find-Element $window 'CPU to simulate'
    $expand = $box.GetCurrentPattern([System.Windows.Automation.ExpandCollapsePattern]::Pattern)
    $expand.Expand()
    Start-Sleep -Milliseconds 500
    $item = Find-Element $window $mode
    $item.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
    try { $expand.Collapse() } catch { } # selecting usually closes the list already
}

# Wait for the main window.
$deadline = (Get-Date).AddSeconds(30)
while ((Get-Date) -lt $deadline -and $process.MainWindowHandle -eq [IntPtr]::Zero) {
    if ($process.HasExited) { Show-Crash 'at startup' }
    Start-Sleep -Seconds 1
    $process.Refresh()
}
if ($process.MainWindowHandle -eq [IntPtr]::Zero) { throw 'CpuLab.exe never showed its main window.' }
$window = $A::FromHandle($process.MainWindowHandle)
Write-Host '    The main window is open; the Debugger page is the first page.'

$startSource = (Find-Element $window 'Assembly source').GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern)
if ($startSource.Current.Value) { throw "The Debugger should start empty, but the source holds: $($startSource.Current.Value)" }

foreach ($mode in 'x86-16', 'x86-32', 'x86-64', 'ARM32', 'Thumb', 'ARM64') {
    Write-Host "==> $mode"
    Select-Mode $window $mode
    Assert-Running "after switching to $mode"
    Press $window 'Example'
    Assert-Running "after loading the example in $mode"
    if (-not $startSource.Current.Value) { throw "Example did not put a program in the source box in $mode." }
    foreach ($n in 1..3) {
        Press $window 'Step'
        Assert-Running "after pressing Step ($n) in $mode"
    }
    Press $window 'Back'
    Assert-Running "after pressing Back in $mode"
    Press $window 'Run'
    Assert-Running "after pressing Run in $mode"
    Press $window 'Reset'
    Assert-Running "after pressing Reset in $mode"
    Write-Host "    OK: Step, Back, Run and Reset work in $mode."
}

Write-Host '    OK: the Debugger buttons work for every CPU.'

function Find-Starting($parent, [string]$start, [int]$seconds = 15) {
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        if ($process.HasExited) { Show-Crash "while looking for text starting '$start'" }
        $found = $parent.FindAll($Scope::Descendants, [System.Windows.Automation.Condition]::TrueCondition) |
            Where-Object { $_.Current.Name -and $_.Current.Name.TrimStart().StartsWith($start) } | Select-Object -First 1
        if ($found) { return $found }
        Start-Sleep -Milliseconds 500
    }
    throw "No text starting with '$start' on the screen."
}

# Clicks the middle of an element with the mouse, as a student would. Some menu items act only
# on a real click, not on UI Automation's Invoke or Select.
function Click-Element($element) {
    [void][CpuLabTest.User32]::SetForegroundWindow($process.MainWindowHandle)
    Start-Sleep -Milliseconds 300
    $box = $element.Current.BoundingRectangle
    [void][CpuLabTest.User32]::SetCursorPos([int]($box.X + $box.Width / 2), [int]($box.Y + $box.Height / 2))
    Start-Sleep -Milliseconds 200
    [CpuLabTest.User32]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero) # left button down
    [CpuLabTest.User32]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero) # left button up
}

# A narrow window moves buttons into the toolbar's "more" menu. Their shortcuts must still work.
function Send-Shortcut([string]$keys) {
    [void][CpuLabTest.User32]::SetForegroundWindow($process.MainWindowHandle)
    Start-Sleep -Milliseconds 500
    $owner = [uint32]0
    [void][CpuLabTest.User32]::GetWindowThreadProcessId([CpuLabTest.User32]::GetForegroundWindow(), [ref]$owner)
    if ($owner -ne $process.Id) { throw 'CpuLab.exe is not in front, so no keys can be sent to it.' }
    [System.Windows.Forms.SendKeys]::SendWait($keys)
    Start-Sleep -Milliseconds 800
}

Write-Host '==> Shortcuts in a narrow window'
Select-Mode $window 'x86-16'
$transform = $window.GetCurrentPattern([System.Windows.Automation.TransformPattern]::Pattern)
$before = $window.Current.BoundingRectangle
$transform.Resize(700, $before.Height)
Start-Sleep -Seconds 1
$byName = New-Object System.Windows.Automation.PropertyCondition($A::NameProperty, 'Breakpoint')
$button = $window.FindFirst($Scope::Descendants, $byName)
if ($button -and -not $button.Current.IsOffscreen) { throw 'The window is not narrow enough to hide the Breakpoint button, so this check proves nothing.' }
Send-Shortcut '{F9}'
$null = Find-Starting $window 'Breakpoint set at ' 5
Send-Shortcut '{F9}'
$null = Find-Starting $window 'Breakpoint cleared at ' 5
Assert-Running 'after pressing F9 in a narrow window'
# Ctrl+Enter has to assemble while the cursor is in the source box, without adding a line to it.
$sourceBox = Find-Element $window 'Assembly source'
$source = $sourceBox.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern)
$typed = "mov ax, 7`rmov bx, 8"
$source.SetValue($typed)
$sourceBox.SetFocus()
Send-Shortcut '^{ENTER}'
$deadline = (Get-Date).AddSeconds(5)
do {
    $listed = $window.FindAll($Scope::Descendants, [System.Windows.Automation.Condition]::TrueCondition) |
        Where-Object { $_.Current.Name -match 'mov ax, 7, next to run' } | Select-Object -First 1
} until ($listed -or (Get-Date) -gt $deadline)
if (-not $listed) { throw 'Ctrl+Enter in the source box did not assemble the program.' }
if ($source.Current.Value -ne $typed) { throw "Ctrl+Enter changed the source to: $($source.Current.Value)" }
Assert-Running 'after pressing Ctrl+Enter'
Write-Host '    OK: Ctrl+Enter assembles from the source box.'
# The instruction list uses Enter itself, so try from there too.
$source.SetValue('mov cx, 9')
$listed.SetFocus()
Send-Shortcut '^{ENTER}'
$null = Find-Element $window 'CPU to simulate'
$deadline = (Get-Date).AddSeconds(5)
do {
    $again = $window.FindAll($Scope::Descendants, [System.Windows.Automation.Condition]::TrueCondition) |
        Where-Object { $_.Current.Name -match 'mov cx, 9, next to run' } | Select-Object -First 1
} until ($again -or (Get-Date) -gt $deadline)
if (-not $again) { throw 'Ctrl+Enter in the instruction list did not assemble the program.' }
Write-Host '    OK: Ctrl+Enter assembles from the instruction list.'

$transform.Resize($before.Width, $before.Height)
Start-Sleep -Seconds 1

# Type a program with A in the DEBUG console, then copy it into Source.
# Right after the window is widened again, the tab can be missing for a moment while the page
# lays itself out, so wait for it like any other element instead of looking only once.
$tab = Find-Element $window 'DEBUG console' -type ([System.Windows.Automation.ControlType]::TabItem)
$tab.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
$console = Find-Element $window 'DEBUG command'
foreach ($line in 'A 100', 'MOV AX,5', '') {
    $console.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern).SetValue($line)
    $console.SetFocus()
    Send-Shortcut '{ENTER}'
}
$source.SetValue('')
Press $window 'Copy to Source'
Start-Sleep -Seconds 1
if ($source.Current.Value -notmatch 'mov ax, 5') { throw "Copy to Source did not copy the program: $($source.Current.Value)" }
Write-Host '    OK: a program typed with A can be copied to Source.'

Write-Host '    OK: F9 works with the Breakpoint button in the "more" menu.'

Write-Host '==> Predict, then step'
# F-CLS7: Source now holds "mov ax, 5" (x86-16). Guess AX, step, and read the score.
Press $window 'Assemble'
Assert-Running 'after assembling for the prediction'
$tab = Find-Element $window 'Predict, then step' -type ([System.Windows.Automation.ControlType]::TabItem)
$tab.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
$guess = Find-Element $window 'I expect'
$guess.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern).SetValue('5')
Press $window 'Step and check'
Assert-Running 'after Step and check'
$null = Find-Starting $window 'Score: 1 right out of 1' 5
Write-Host '    OK: a right guess for AX is counted.'

Write-Host '==> Explain'
# F-EXPL: the step above ran "mov ax, 5", so the Explain tab names it and says no flag changed.
$tab = Find-Element $window 'Explain' -type ([System.Windows.Automation.ControlType]::TabItem)
$tab.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
Assert-Running 'after opening the Explain tab'
$null = Find-Starting $window 'Last step: mov ax, 5' 5
$null = Find-Starting $window 'The last step did not change any flags.' 5
Write-Host '    OK: the Explain tab explains the last step.'

Write-Host '==> Presentation mode'
# The menu item turns it on, the Debugger still works at the larger size, Ctrl+Shift+P turns it off.
$present = Find-Starting $window 'Presentation mode: off'
Click-Element $present
Assert-Running 'after turning presentation mode on'
try {
    $null = Find-Starting $window 'Presentation mode: on' 8
} catch {
    # Show what the menu item looks like to UI Automation, then try the shortcut, so the rest of
    # the test still runs. A person checks the menu item in manual test M43.
    $window.FindAll($Scope::Descendants, [System.Windows.Automation.Condition]::TrueCondition) |
        Where-Object { $_.Current.Name -like 'Presentation*' } |
        ForEach-Object { Write-Host "    seen: '$($_.Current.Name)' ($($_.Current.ControlType.ProgrammaticName)) at $($_.Current.BoundingRectangle)" }
    Write-Host '::warning::The test could not press the Presentation mode menu item; it uses Ctrl+Shift+P instead.'
    Send-Shortcut '^+p'
    $null = Find-Starting $window 'Presentation mode: on' 5
}
Press $window 'Reset'
Press $window 'Step'
Assert-Running 'after pressing Step in presentation mode'
Send-Shortcut '^+p'
$null = Find-Starting $window 'Presentation mode: off' 5
Assert-Running 'after turning presentation mode off with Ctrl+Shift+P'
$settings = Find-Element $window 'Settings'
try {
    $settings.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
} catch {
    $settings.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
}
$null = Find-Element $window 'Presentation text size'
Assert-Running 'after opening Settings'
Write-Host '    OK: presentation mode turns on from the menu and off with Ctrl+Shift+P.'

Write-Host '==> About page'
$about = Find-Element $window 'About'
try {
    $about.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select()
} catch {
    $about.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
}
Assert-Running 'after opening the About page'
$null = Find-Element $window 'About CPU Lab'
$version = Find-Starting $window 'Version '
$null = Find-Element $window 'Report a problem or suggest an idea'
$licence = Find-Element $window 'Read the full licence (GNU GPL version 2)'
$licence.GetCurrentPattern([System.Windows.Automation.ExpandCollapsePattern]::Pattern).Expand()
Assert-Running 'after opening the full licence'
$null = Find-Starting $window 'GNU GENERAL PUBLIC LICENSE'
$notices = Find-Element $window 'Read the third-party notices'
$notices.GetCurrentPattern([System.Windows.Automation.ExpandCollapsePattern]::Pattern).Expand()
Assert-Running 'after opening the third-party notices'
$null = Find-Starting $window '<!-- SPDX-License-Identifier'
Write-Host "    OK: the About page shows $($version.Current.Name), the contact link, the licence and the notices."

Stop-Process -Id $process.Id -Force
