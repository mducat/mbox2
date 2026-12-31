<#
Fenêtre pour publier une release de Music Box 2 : elle lance tools\release.ps1 et
affiche son avancement. À ouvrir avec « Publier une release.cmd ».
#>
[CmdletBinding()]
param(
    # Used by the window itself: do one job in a second, hidden PowerShell.
    [ValidateSet('', 'Info', 'Update', 'Build', 'Draft', 'Publish')] [string] $Job = '',
    [ValidateSet('Patch', 'Minor', 'Major')] [string] $Part = 'Patch',
    [string] $CancelFile = ''
)

# Keep this file in UTF-8 with BOM: Windows PowerShell 5.1 needs it for the accents.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if ($Job) {
    [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding $false
    $env:GIT_TERMINAL_PROMPT = '0'    # no terminal to answer in: fail instead of waiting
    try {
        if ($Job -eq 'Update') {
            Set-Location $root
            git pull --ff-only origin main
            if ($LASTEXITCODE -ne 0) { throw "La mise à jour a échoué (voir le détail ci-dessus)." }
        }
        else {
            $options = @{}
            if ($Job -eq 'Info') { $options.Info = $true }
            if ($Job -in 'Draft', 'Publish') {
                $options[$Job] = $true
                $options.CancelFile = $CancelFile
                if ($Part -ne 'Patch') { $options[$Part] = $true }
            }
            & (Join-Path $PSScriptRoot 'release.ps1') @options
        }
        exit 0
    }
    catch {
        Write-Host "ERREUR $($_.Exception.Message)"
        exit 1
    }
}

Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase

[xml] $xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="Music Box 2 : publier une release" Width="720" Height="680" MinWidth="600" MinHeight="560"
        WindowStartupLocation="CenterScreen" Background="#F6F6F9" FontFamily="Segoe UI" FontSize="14">
  <Window.Resources>
    <Style TargetType="Button">
      <Setter Property="Padding" Value="14,8"/>
      <Setter Property="Margin" Value="8,0,0,0"/>
    </Style>
    <Style TargetType="RadioButton">
      <Setter Property="Margin" Value="0,5"/>
      <Setter Property="VerticalContentAlignment" Value="Center"/>
    </Style>
  </Window.Resources>
  <Grid Margin="20">
    <Grid.RowDefinitions>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="*"/>
      <RowDefinition Height="Auto"/>
    </Grid.RowDefinitions>

    <DockPanel>
      <Button x:Name="Refresh" DockPanel.Dock="Right" Content="Revérifier" VerticalAlignment="Center"/>
      <StackPanel>
        <TextBlock Text="Publier une release" FontSize="22" FontWeight="SemiBold"/>
        <TextBlock x:Name="Latest" Foreground="#666677" Margin="0,2,0,0"/>
      </StackPanel>
    </DockPanel>

    <Border Grid.Row="1" Background="White" BorderBrush="#DDDDE6" BorderThickness="1" CornerRadius="6" Padding="16,10" Margin="0,16,0,0">
      <StackPanel x:Name="Versions">
        <RadioButton x:Name="Patch" IsChecked="True"/>
        <RadioButton x:Name="Minor"/>
        <RadioButton x:Name="Major"/>
      </StackPanel>
    </Border>

    <Border x:Name="NoticeBox" Grid.Row="2" Background="#FFF6DD" BorderBrush="#E8CF8A" BorderThickness="1" CornerRadius="6" Padding="14,10" Margin="0,12,0,0" Visibility="Collapsed">
      <DockPanel>
        <Button x:Name="Update" DockPanel.Dock="Right" Content="Mettre à jour" VerticalAlignment="Center"/>
        <ScrollViewer MaxHeight="120" VerticalScrollBarVisibility="Auto">
          <TextBlock x:Name="Notice" TextWrapping="Wrap" VerticalAlignment="Center"/>
        </ScrollViewer>
      </DockPanel>
    </Border>

    <StackPanel Grid.Row="3" Margin="0,16,0,8">
      <TextBlock x:Name="Status" TextWrapping="Wrap" FontWeight="SemiBold"/>
      <ProgressBar x:Name="Progress" Height="5" Margin="0,8,0,0" Visibility="Hidden"/>
    </StackPanel>

    <TextBox x:Name="Log" Grid.Row="4" IsReadOnly="True" FontFamily="Consolas" FontSize="12" Background="#1E1E28" Foreground="#DCDCE6"
             BorderThickness="0" Padding="10" VerticalScrollBarVisibility="Auto" HorizontalScrollBarVisibility="Auto"/>

    <DockPanel Grid.Row="5" Margin="0,16,0,0" LastChildFill="False">
      <Button x:Name="Open" DockPanel.Dock="Left" Margin="0" Visibility="Collapsed"/>
      <Button x:Name="Publish" DockPanel.Dock="Right" Content="Publier" FontWeight="SemiBold">
        <Button.Style>
          <Style TargetType="Button" BasedOn="{StaticResource {x:Type Button}}">
            <Setter Property="Background" Value="#4B3FA8"/>
            <Setter Property="Foreground" Value="White"/>
            <Style.Triggers>
              <Trigger Property="IsEnabled" Value="False">
                <Setter Property="Foreground" Value="#838383"/>
              </Trigger>
            </Style.Triggers>
          </Style>
        </Button.Style>
      </Button>
      <Button x:Name="Draft" DockPanel.Dock="Right" Content="Envoyer un brouillon" ToolTip="La release est envoyée sur GitHub sans être visible : tu la relis, puis tu la publies là-bas."/>
      <Button x:Name="Build" DockPanel.Dock="Right" Content="Tester sans publier" ToolTip="Compile, lance les tests et crée le zip. Rien n'est envoyé."/>
      <Button x:Name="Stop" DockPanel.Dock="Right" Content="Arrêter" Visibility="Collapsed"/>
    </DockPanel>
  </Grid>
</Window>
'@

$window = [Windows.Markup.XamlReader]::Load((New-Object System.Xml.XmlNodeReader $xaml))
$ui = @{}
foreach ($node in $xaml.SelectNodes('//*[@*[local-name()="Name"]]')) {
    $name = $node.GetAttribute('Name', 'http://schemas.microsoft.com/winfx/2006/xaml')
    $ui[$name] = $window.FindName($name)
}

$script:info = $null       # last answer of release.ps1 -Info
$script:process = $null    # the job in progress
$script:openTarget = ''
$cancelFile = Join-Path ([IO.Path]::GetTempPath()) "mbox2-release-$PID.cancel"

function Get-Part {
    foreach ($name in 'Minor', 'Major') { if ($ui[$name].IsChecked) { return $name } }
    return 'Patch'
}

function Update-Controls {
    $busy = $null -ne $script:process
    $info = $script:info
    $canBuild = -not $busy -and $info -and -not $info.buildProblem
    $canPublish = $canBuild -and -not $info.problems -and $info.behind -eq 0

    $ui.Versions.IsEnabled = -not $busy -and $info
    $ui.Refresh.IsEnabled = -not $busy
    $ui.Update.IsEnabled = -not $busy
    $ui.Build.IsEnabled = $canBuild
    $ui.Draft.IsEnabled = $canPublish
    $ui.Publish.IsEnabled = $canPublish

    $releasing = $busy -and $script:job -in 'Build', 'Draft', 'Publish'
    foreach ($name in 'Build', 'Draft', 'Publish') { $ui[$name].Visibility = if ($releasing) { 'Collapsed' } else { 'Visible' } }
    $ui.Stop.Visibility = if ($releasing) { 'Visible' } else { 'Collapsed' }
    # Once the version goes to main, stopping would leave a release half done.
    $ui.Stop.IsEnabled = $releasing -and -not $script:cancelling -and $script:step -notmatch '^(Version|Envoi)'

    $ui.Progress.Visibility = if ($busy) { 'Visible' } else { 'Hidden' }
    $ui.Progress.IsIndeterminate = $busy
    if ($info) { $ui.Publish.Content = "Publier la version $($info.((Get-Part).ToLower()))" }
}

function Show-Info {
    $info = $script:info
    $ui.Latest.Text = if ($info.latest) { "Dernière version publiée : $($info.latest)" } else { 'Aucune version publiée pour le moment' }
    $ui.Patch.Content = "$($info.patch)   Petite mise à jour : corrections, petits ajouts"
    $ui.Minor.Content = "$($info.minor)   Nouvelles fonctions"
    $ui.Major.Content = "$($info.major)   Version majeure"

    $lines = @(@($info.buildProblem) + @($info.problems) | Where-Object { $_ })
    if ($info.behind -gt 0) { $lines += "GitHub a $($info.behind) commit(s) que ce PC n'a pas encore." }
    $ui.Notice.Text = $lines -join "`n"
    $ui.NoticeBox.Visibility = if ($lines) { 'Visible' } else { 'Collapsed' }
    $ui.Update.Visibility = if ($info.behind -gt 0) { 'Visible' } else { 'Collapsed' }
}

function Start-Work([string] $job) {
    $script:job = $job
    $script:step = ''
    $script:lastError = ''
    $script:url = ''
    $script:cancelling = $false
    $script:exitedAt = $null
    $script:startedAt = Get-Date
    Remove-Item -LiteralPath $cancelFile -ErrorAction SilentlyContinue
    if ($job -ne 'Info') {
        $ui.Log.Clear()
        $ui.Open.Visibility = 'Collapsed'
    }

    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = Join-Path $PSHOME 'powershell.exe'
    $start.Arguments = "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Job $job -Part $(Get-Part) -CancelFile `"$cancelFile`""
    $start.WorkingDirectory = $root
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = $start.StandardErrorEncoding = New-Object System.Text.UTF8Encoding $false
    $script:process = [System.Diagnostics.Process]::Start($start)
    $script:process.StandardInput.Close()
    $script:streams = @(
        @{ Reader = $script:process.StandardOutput; Task = $script:process.StandardOutput.ReadLineAsync() }
        @{ Reader = $script:process.StandardError; Task = $script:process.StandardError.ReadLineAsync() }
    )
    Update-Controls
    $timer.Start()
}

function Read-Line([string] $line) {
    if ($line.StartsWith('INFO ')) {
        $script:info = $line.Substring(5) | ConvertFrom-Json
        return
    }
    if ($line.StartsWith('ERREUR ')) { $script:lastError = $line.Substring(7) }
    elseif ($line.StartsWith('== ')) {
        $script:step = $line.Substring(3)
        Update-Controls
    }
    elseif ($line -match '^https://github\.com/\S+/releases/\S+$') { $script:url = $line }
    [void] $script:pending.AppendLine($line)
}

# Stops the tools that release.ps1 started, not release.ps1 itself: it then
# fails like after any error, and puts CMakeLists.txt back as it was.
function Stop-BuildTools {
    if ($script:step -notmatch '^(Compilation|Tests)') { return }
    Get-CimInstance Win32_Process -Filter "ParentProcessId=$($script:process.Id)" |
        Where-Object { $_.Name -ne 'conhost.exe' } |
        ForEach-Object { Start-Process taskkill.exe "/PID $($_.ProcessId) /T /F" -WindowStyle Hidden }
}

function Complete-Job {
    $timer.Stop()
    $ok = $script:process.ExitCode -eq 0
    $script:process.Dispose()
    $script:process = $null
    Remove-Item -LiteralPath $cancelFile -ErrorAction SilentlyContinue

    switch ($script:job) {
        'Info' {
            if ($ok -and $script:info) { Show-Info }
            $message = if (-not $ok) { "La vérification a échoué : $($script:lastError)" }
                elseif ($script:info.problems -or $script:info.buildProblem -or $script:info.behind) { 'Publication impossible pour l''instant : voir ci-dessus.' }
                else { 'Tout est prêt.' }
            # After a release, its result stays on screen.
            if ($script:result) { $message = $script:result }
            $ui.Status.Text = $message
            Update-Controls
            return
        }
        'Update' { $script:result = if ($ok) { '' } else { $script:lastError } }
        default {
            $script:result = if (-not $ok -and $script:cancelling) { "Arrêté. Rien n'a été publié." }
                elseif (-not $ok) { "Échec : $($script:lastError)" }
                elseif ($script:job -eq 'Build') { "Tout fonctionne et le zip est créé. Rien n'a été publié." }
                elseif ($script:job -eq 'Draft') { 'Le brouillon est sur GitHub : relis-le, puis publie-le là-bas.' }
                else { 'La release est publiée !' }
            if ($ok -and $script:job -eq 'Build') {
                $script:openTarget = Join-Path $root 'build-release\dist'
                $ui.Open.Content = 'Ouvrir le dossier du zip'
                $ui.Open.Visibility = 'Visible'
            }
            elseif ($ok -and $script:url) {
                $script:openTarget = $script:url
                $ui.Open.Content = 'Voir sur GitHub'
                $ui.Open.Visibility = 'Visible'
            }
        }
    }
    # The state changed: version, commits, draft.
    $script:info = $null
    Start-Work 'Info'
}

$timer = New-Object Windows.Threading.DispatcherTimer
$timer.Interval = [TimeSpan]::FromMilliseconds(200)
$script:lastKill = [datetime]::MinValue
$timer.Add_Tick({
    $script:pending = New-Object System.Text.StringBuilder
    $open = $false
    foreach ($stream in $script:streams) {
        for ($i = 0; $i -lt 500 -and $stream.Task -and $stream.Task.IsCompleted; $i++) {
            $line = $stream.Task.Result
            if ($null -eq $line) { $stream.Task = $null; break }
            Read-Line $line
            $stream.Task = $stream.Reader.ReadLineAsync()
        }
        if ($stream.Task) { $open = $true }
    }
    if ($script:job -ne 'Info' -and $script:pending.Length) {
        $ui.Log.AppendText($script:pending.ToString())
        $ui.Log.ScrollToEnd()
    }

    if ($script:process.HasExited) {
        if (-not $script:exitedAt) { $script:exitedAt = Get-Date }
        # MSBuild can leave helpers that hold the output open: do not wait for them.
        if (-not $open -or ((Get-Date) - $script:exitedAt).TotalSeconds -gt 2) { Complete-Job }
        return
    }

    if ($script:cancelling -and ((Get-Date) - $script:lastKill).TotalSeconds -gt 1) {
        $script:lastKill = Get-Date
        Stop-BuildTools
    }
    $elapsed = '{0:mm\:ss}' -f ((Get-Date) - $script:startedAt)
    $ui.Status.Text = if ($script:cancelling) { 'Arrêt en cours...' }
        elseif ($script:job -eq 'Info') { if ($script:result) { $script:result } else { 'Vérification...' } }
        elseif ($script:job -eq 'Update') { 'Mise à jour...' }
        elseif ($script:step) { "$($script:step)   $elapsed" }
        else { 'Démarrage...' }
})

$ui.Refresh.Add_Click({ $script:result = ''; Start-Work 'Info' })
$ui.Update.Add_Click({ Start-Work 'Update' })
$ui.Build.Add_Click({ Start-Work 'Build' })
$ui.Draft.Add_Click({ Start-Work 'Draft' })
$ui.Publish.Add_Click({
    $version = $script:info.((Get-Part).ToLower())
    $answer = [Windows.MessageBox]::Show($window, "Publier la version $version ? Elle sera visible de tous dès que la compilation et les tests seront passés.",
        'Publier une release', 'OKCancel', 'Question')
    if ($answer -eq 'OK') { Start-Work 'Publish' }
})
$ui.Stop.Add_Click({
    [IO.File]::WriteAllText($cancelFile, '')
    $script:cancelling = $true
    Update-Controls
})
$ui.Open.Add_Click({ Start-Process $script:openTarget })
foreach ($name in 'Patch', 'Minor', 'Major') { $ui[$name].Add_Checked({ Update-Controls }) }

$window.Add_Closing({
    param($source, $e)
    if ($script:process -and $script:job -ne 'Info') {
        $e.Cancel = $true
        [void] [Windows.MessageBox]::Show($window, 'Un travail est en cours : attends sa fin, ou clique d''abord sur « Arrêter ».', 'Publier une release', 'OK', 'Information')
    }
})
$window.Add_ContentRendered({ Start-Work 'Info' })

$script:result = ''
Update-Controls
[void] $window.ShowDialog()
