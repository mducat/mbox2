<#
Compile Music Box 2 en Release sur ce PC, lance les tests, crée le zip et, sur
demande, publie la release GitHub. La même chose dans une fenêtre, d'un double-clic :
« tools\Publier une release.cmd ».

    powershell -ExecutionPolicy Bypass -File tools\release.ps1 [-Draft | -Publish] [-Minor | -Major]

    sans option   compile, teste et crée le zip, sans rien publier
    -Draft        ... puis envoie un brouillon, à relire et publier sur GitHub
    -Publish      ... puis publie la release, visible de tous

La version augmente toute seule à chaque release : 0.1.0 devient 0.1.1, ou 0.2.0
avec -Minor, ou 1.0.0 avec -Major. Une fois les tests passés, elle est écrite
dans CMakeLists.txt, commitée et poussée sur main, et la release porte le tag
vx.y.z. Relancer après un échec garde le même numéro. Les binaires ne sont pas
signés.
#>
[CmdletBinding()]
param(
    [switch] $Publish,
    [switch] $Draft,
    [switch] $Minor,
    [switch] $Major,
    # For release-gui.ps1: print the state of the repository as JSON, and do nothing else.
    [switch] $Info,
    # For release-gui.ps1: if this file appears during the build, stop before publishing.
    [string] $CancelFile
)

# Keep this file in UTF-8 with BOM: Windows PowerShell 5.1 needs it for the accents.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
# A build tree of its own: known options, and no clash with an app running from build/.
$buildDir = Join-Path $root 'build-release'
$distDir = Join-Path $buildDir 'dist'
$upload = $Publish -or $Draft

function Write-Step([string] $text) { Write-Host "`n== $text" -ForegroundColor Cyan }

function Assert-ExitCode([string] $what) {
    if ($LASTEXITCODE -ne 0) { throw "$what a échoué (code $LASTEXITCODE)." }
}

function Find-CMake {
    $command = Get-Command cmake -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($command) { return $command.Source }

    # Otherwise, the one that comes with Visual Studio or its Build Tools.
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $found = & $vswhere -latest -products * -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' |
            Select-Object -First 1
        if ($found) { return $found }
    }
    throw 'CMake est introuvable : installe Visual Studio (ou Build Tools) avec « Développement Desktop en C++ ».'
}

function Find-GitHubCli {
    $command = Get-Command gh -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($command) { return $command.Source }
    # Just installed: not on the PATH of the terminals already open.
    $default = Join-Path $env:ProgramFiles 'GitHub CLI\gh.exe'
    if (Test-Path $default) { return $default }
    throw "GitHub CLI n'est pas installé. Lance : winget install --id GitHub.cli   puis : gh auth login"
}

function Get-Head {
    $head = git rev-parse HEAD
    Assert-ExitCode 'git rev-parse'
    return $head
}

# The latest vx.y.z tag on GitHub, or nothing before the first release.
function Get-LatestRelease {
    $lines = git ls-remote --tags origin
    Assert-ExitCode 'git ls-remote'
    $lines | ForEach-Object {
        if ($_ -match '^(\w+)\s+refs/tags/v(\d+\.\d+\.\d+)(\^\{\})?$') {
            # An annotated tag has a second line, ending in ^{}, with its commit.
            [pscustomobject]@{ Commit = $Matches[1]; Version = [version] $Matches[2]; Peeled = [bool] $Matches[3] }
        }
    } | Sort-Object Version, Peeled | Select-Object -Last 1
}

function Get-NextVersion([version] $current, $latest, [string] $part) {
    if (-not $latest) { return $current }
    $last = $latest.Version
    if ($part -eq 'Major') { $next = [version] "$($last.Major + 1).0.0" }
    elseif ($part -eq 'Minor') { $next = [version] "$($last.Major).$($last.Minor + 1).0" }
    else { $next = [version] "$($last.Major).$($last.Minor).$($last.Build + 1)" }
    # Already raised: by hand, or by a run whose upload failed. No number is skipped.
    if ($current -gt $next) { return $current }
    return $next
}

function Assert-CleanTree([string] $except) {
    $changes = git status --porcelain | Where-Object { -not $except -or $_ -ne " M $except" }
    Assert-ExitCode 'git status'
    if ($changes) {
        throw "Il y a des modifications non commitées : commite-les ou mets-les de côté avant de publier.`n$($changes -join "`n")"
    }
}

# A draft has no tag yet: without this check, each run would add another one.
function Assert-NoDraft([string] $gh) {
    $releases = & $gh release list --limit 100 --json tagName,isDraft
    Assert-ExitCode 'La liste des releases'
    # Two steps: ConvertFrom-Json of PowerShell 5.1 returns the whole list as one object.
    $releases = $releases | ConvertFrom-Json
    $pending = @($releases | Where-Object { $_.isDraft } | ForEach-Object { $_.tagName })
    if ($pending) {
        throw "Un brouillon attend déjà sur GitHub ($($pending -join ', ')) : publie-le ou supprime-le d'abord."
    }
}

# What the window shows before a release. The same checks run again in the release itself.
function Get-ReleaseInfo([string] $current) {
    $buildProblem = ''
    try { Find-CMake | Out-Null } catch { $buildProblem = $_.Exception.Message }

    $result = [ordered]@{ current = $current; latest = ''; behind = 0; buildProblem = $buildProblem }
    $problems = @()
    try {
        $gh = Find-GitHubCli
        & $gh auth status | Out-Null
        Assert-ExitCode 'La connexion à GitHub (lance « gh auth login »)'
        Assert-NoDraft $gh
    }
    catch { $problems += $_.Exception.Message }

    try { Assert-CleanTree } catch { $problems += $_.Exception.Message }

    $latest = $null
    try {
        git fetch --quiet origin main
        Assert-ExitCode 'git fetch'
        $latest = Get-LatestRelease
        if ($latest) { $result.latest = $latest.Version.ToString() }

        $branch = git branch --show-current
        if ($branch -ne 'main') { $problems += "Une release se fait depuis la branche main (branche actuelle : $branch)." }
        else {
            $ahead, $behind = (git rev-list --left-right --count HEAD...origin/main) -split '\s+'
            if ([int] $ahead -gt 0) { $problems += "$ahead commit(s) de ce PC ne sont pas encore sur GitHub : lance « git push »." }
            if ([int] $behind -gt 0) { $result.behind = [int] $behind }
            elseif ($latest -and $latest.Commit -eq (Get-Head)) {
                $problems += "Rien de nouveau depuis la version $($latest.Version)."
            }
        }
    }
    catch { $problems += $_.Exception.Message }

    foreach ($name in 'Patch', 'Minor', 'Major') {
        $result[$name.ToLower()] = (Get-NextVersion $current $latest $name).ToString()
    }
    $result.problems = [string[]] $problems
    return $result
}

if (($Minor -or $Major) -and -not $upload) { throw '-Minor et -Major vont avec -Draft ou -Publish.' }
if ($Minor -and $Major) { throw 'Choisis -Minor ou -Major, pas les deux.' }
$part = if ($Major) { 'Major' } elseif ($Minor) { 'Minor' } else { 'Patch' }

$cmakePath = Join-Path $root 'CMakeLists.txt'
$original = $null    # CMakeLists.txt before the script changed it, until that change is committed

Push-Location $root
try {
    $cmakeLists = [IO.File]::ReadAllText($cmakePath)
    if ($cmakeLists -notmatch '(project\s*\(\s*MusicBox2\s+VERSION\s+)(\d+\.\d+\.\d+)') {
        throw 'Version introuvable dans CMakeLists.txt.'
    }
    $declaration = $Matches[1]
    $version = $current = $Matches[2]

    if ($Info) {
        Write-Host ('INFO ' + (Get-ReleaseInfo $current | ConvertTo-Json -Compress))
        return
    }

    $cmake = Find-CMake

    # Everything that could prevent the upload is checked before the long build.
    if ($upload) {
        Write-Step 'Vérifications avant la release'
        $gh = Find-GitHubCli
        & $gh auth status
        Assert-ExitCode 'La connexion à GitHub (lance « gh auth login »)'

        $branch = git branch --show-current
        if ($branch -ne 'main') { throw 'Une release se fait depuis la branche main : lance « git switch main ».' }
        Assert-CleanTree
        $commit = Get-Head
        git fetch --quiet origin main
        Assert-ExitCode 'git fetch'
        if ($commit -ne (git rev-parse origin/main)) {
            throw "Ta branche main n'est pas identique à celle de GitHub : lance « git pull », puis « git push »."
        }

        $latest = Get-LatestRelease
        if ($latest -and $latest.Commit -eq $commit) { throw "Rien de nouveau depuis la version $($latest.Version)." }
        $version = (Get-NextVersion $current $latest $part).ToString()

        Assert-NoDraft $gh

        if ($version -ne $current) {
            Write-Host "Version : $current -> $version"
            $bumped = $cmakeLists.Replace("$declaration$current", "$declaration$version")
            $original = $cmakeLists
            [IO.File]::WriteAllText($cmakePath, $bumped)
        }
    }
    $tag = "v$version"

    Write-Step "Compilation de Music Box 2 $version (la première fois est longue)"
    & $cmake -S $root -B $buildDir -A x64 -DMBOX_BUILD_PLUGIN=ON -DMBOX_BUILD_TESTS=ON `
        -DMBOX_BUILD_BENCHMARK=OFF -DMBOX_BUILD_VIDEO_TOOL=OFF -DMBOX_LTO=ON
    Assert-ExitCode 'La configuration CMake'
    & $cmake --build $buildDir --config Release --parallel
    Assert-ExitCode 'La compilation'

    Write-Step 'Tests'
    & (Join-Path (Split-Path -Parent $cmake) 'ctest.exe') --test-dir $buildDir -C Release --output-on-failure --parallel $env:NUMBER_OF_PROCESSORS
    Assert-ExitCode 'Au moins un test'

    Write-Step 'Création du zip'
    $name = "MusicBox2-$version-Windows-x64"
    $stage = Join-Path $distDir $name
    $zip = "$stage.zip"
    foreach ($old in $stage, $zip) {
        if (Test-Path $old) { Remove-Item $old -Recurse -Force }
    }
    New-Item -ItemType Directory -Path $stage -Force | Out-Null

    $artefacts = Join-Path $buildDir 'plugin\MusicBox2_artefacts\Release'
    Copy-Item (Join-Path $artefacts 'Standalone\Music Box 2.exe') $stage
    Copy-Item (Join-Path $artefacts 'VST3\Music Box 2.vst3') $stage -Recurse
    Copy-Item (Join-Path $root 'LICENSE') (Join-Path $stage 'LICENSE.txt')
    Copy-Item (Join-Path $root 'THIRD_PARTY_NOTICES.md') $stage

    # Licence texts that must come with the binaries. A missing file stops the
    # script: after a JUCE update, check its LICENSE.md and this list.
    $licenses = Join-Path $stage 'LICENSES'
    New-Item -ItemType Directory -Path $licenses | Out-Null
    Copy-Item (Join-Path $root 'plugin\Resources\fonts\Bravura-OFL.txt') $licenses
    $juce = Join-Path $buildDir '_deps\juce-src'
    $thirdParty = [ordered]@{
        'JUCE.md'                       = 'LICENSE.md'
        'VST3-SDK.txt'                  = 'modules\juce_audio_processors\format_types\VST3_SDK\LICENSE.txt'
        'VST3-SDK-base.txt'             = 'modules\juce_audio_processors\format_types\VST3_SDK\base\LICENSE.txt'
        'VST3-SDK-public.sdk.txt'       = 'modules\juce_audio_processors\format_types\VST3_SDK\public.sdk\LICENSE.txt'
        'LV2.txt'                       = 'modules\juce_audio_processors\format_types\LV2_SDK\lv2\COPYING'
        'FLAC.txt'                      = 'modules\juce_audio_formats\codecs\flac\Flac Licence.txt'
        'Ogg-Vorbis.txt'                = 'modules\juce_audio_formats\codecs\oggvorbis\libvorbis-1.3.7\COPYING'
        'zlib.txt'                      = 'modules\juce_core\zip\zlib\LICENSE'
        'libpng.txt'                    = 'modules\juce_graphics\image_formats\pnglib\LICENSE'
        'jpeglib.txt'                   = 'modules\juce_graphics\image_formats\jpglib\README'
        'HarfBuzz.txt'                  = 'modules\juce_graphics\fonts\harfbuzz\COPYING'
        'Apache-2.0 (SheenBidi, Basic Pitch).txt' = 'modules\juce_graphics\unicode\sheenbidi\LICENSE'
    }
    foreach ($entry in $thirdParty.GetEnumerator()) {
        Copy-Item (Join-Path $juce $entry.Value) (Join-Path $licenses $entry.Key)
    }

    $readme = @"
Music Box 2 $version (Windows 64 bits)

Application : lancer « Music Box 2.exe ».
Plugin VST3 : copier le dossier « Music Box 2.vst3 » dans
              C:\Program Files\Common Files\VST3
              puis relancer la recherche de plugins du DAW.

Le programme n'est pas signé : si Windows affiche « Windows a protégé votre
ordinateur », cliquer sur « Informations complémentaires », puis « Exécuter
quand même ».

Logiciel libre sous licence GNU AGPL v3, sans aucune garantie (LICENSE.txt).
Composants tiers : THIRD_PARTY_NOTICES.md et dossier LICENSES.
Code source de cette version : https://github.com/mducat/mbox2/tree/$tag
"@
    Set-Content (Join-Path $stage 'LISEZMOI.txt') $readme -Encoding UTF8

    Compress-Archive -Path $stage -DestinationPath $zip
    Write-Host ('{0} ({1:N1} Mo)' -f $zip, ((Get-Item $zip).Length / 1MB))

    if (-not $upload) {
        Write-Host "`nRien n'a été publié. Pour publier, ajoute -Publish à la commande." -ForegroundColor Green
        return
    }

    if ($CancelFile -and (Test-Path -LiteralPath $CancelFile)) { throw 'Arrêté avant la publication.' }

    # The sources may have moved during the build: the tag must match the binaries.
    if ((Get-Head) -ne $commit) { throw 'Le commit a changé pendant la compilation : relance le script.' }
    if ($original) {
        Assert-CleanTree -except 'CMakeLists.txt'
        if ([IO.File]::ReadAllText($cmakePath) -cne $bumped) {
            throw 'CMakeLists.txt a changé pendant la compilation : relance le script.'
        }

        Write-Step "Version $version sur main"
        git commit --quiet -m "Version $version" -- CMakeLists.txt
        Assert-ExitCode 'git commit'
        $original = $null
        git push --quiet origin main
        if ($LASTEXITCODE -ne 0) {
            git reset --quiet --keep $commit    # as before the script: nothing half done
            throw "L'envoi de la version sur main a échoué : lance « git pull », puis relance le script."
        }
        $commit = Get-Head
    }
    else {
        Assert-CleanTree
    }

    Write-Step "Envoi de la release $tag"
    $notes = Join-Path $distDir 'notes.md'
    # In English, like the pull request titles that GitHub lists below: musicbox2.com shows both.
    $notesText = "64-bit Windows: standalone application and VST3 plugin, in the same zip. " +
        "Run ``Music Box 2.exe``, or copy the ``Music Box 2.vst3`` folder to ``C:\Program Files\Common Files\VST3``.`n`n" +
        "The program is not signed: if Windows shows a warning, click 'More info', then 'Run anyway'.`n"
    [IO.File]::WriteAllText($notes, $notesText)

    $ghArgs = @('release', 'create', $tag, $zip, '--target', $commit, '--title', "Music Box 2 $version",
        '--notes-file', $notes, '--generate-notes')
    if ($Draft) { $ghArgs += '--draft' }
    & $gh @ghArgs
    Assert-ExitCode "L'envoi de la release"
}
finally {
    # Stopped before the commit (error or Ctrl+C): the version goes back, unless the file was edited meanwhile.
    if ($original -and [IO.File]::ReadAllText($cmakePath) -ceq $bumped) {
        [IO.File]::WriteAllText($cmakePath, $original)
    }
    Pop-Location
}
