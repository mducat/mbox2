<#
Compile Music Box 2 en Release sur ce PC, lance les tests, crée le zip et, sur
demande, publie la release GitHub.

    powershell -ExecutionPolicy Bypass -File tools\release.ps1 [-Draft | -Publish]

    sans option   compile, teste et crée le zip, sans rien publier
    -Draft        ... puis envoie un brouillon, à relire et publier sur GitHub
    -Publish      ... puis publie la release, visible de tous

La version est celle de project(... VERSION x.y.z) dans CMakeLists.txt ; la
release porte le tag vx.y.z. Les binaires ne sont pas signés.
#>
[CmdletBinding()]
param(
    [switch] $Publish,
    [switch] $Draft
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

function Assert-CleanTree {
    $changes = git status --porcelain
    Assert-ExitCode 'git status'
    if ($changes) {
        throw "Il y a des modifications non commitées : commite-les ou mets-les de côté avant de publier.`n$($changes -join "`n")"
    }
}

Push-Location $root
try {
    $cmakeLists = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw -Encoding UTF8
    if ($cmakeLists -notmatch 'project\s*\(\s*MusicBox2\s+VERSION\s+(\d+\.\d+\.\d+)') {
        throw 'Version introuvable dans CMakeLists.txt.'
    }
    $version = $Matches[1]
    $tag = "v$version"
    $cmake = Find-CMake

    # Everything that could prevent the upload is checked before the long build.
    if ($upload) {
        Write-Step "Vérifications avant la release $tag"
        $gh = Find-GitHubCli
        & $gh auth status
        Assert-ExitCode 'La connexion à GitHub (lance « gh auth login »)'

        Assert-CleanTree
        $commit = Get-Head
        git fetch --quiet origin main
        Assert-ExitCode 'git fetch'
        git merge-base --is-ancestor $commit origin/main
        if ($LASTEXITCODE -ne 0) { throw "Le commit actuel n'est pas sur main côté GitHub : pousse-le d'abord." }

        $existing = git ls-remote --tags origin "refs/tags/$tag"
        Assert-ExitCode 'git ls-remote'
        if ($existing) { throw "$tag existe déjà : augmente VERSION dans CMakeLists.txt, commite et pousse." }
    }

    Write-Step "Compilation de Music Box 2 $version (la première fois est longue)"
    & $cmake -S $root -B $buildDir -A x64 -DMBOX_BUILD_PLUGIN=ON -DMBOX_BUILD_TESTS=ON `
        -DMBOX_BUILD_BENCHMARK=OFF -DMBOX_BUILD_VIDEO_TOOL=OFF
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

    # The sources may have moved during the build: the tag must match the binaries.
    Assert-CleanTree
    if ((Get-Head) -ne $commit) { throw 'Le commit a changé pendant la compilation : relance le script.' }

    Write-Step "Envoi de la release $tag"
    $notes = Join-Path $distDir 'notes.md'
    $notesText = "Windows 64 bits : application autonome et plugin VST3, dans le même zip (voir ``LISEZMOI.txt``).`n`n" +
        "Le programme n'est pas signé : si Windows affiche un avertissement, cliquer sur « Informations complémentaires », puis « Exécuter quand même ».`n"
    [IO.File]::WriteAllText($notes, $notesText)

    $ghArgs = @('release', 'create', $tag, $zip, '--target', $commit, '--title', "Music Box 2 $version",
        '--notes-file', $notes, '--generate-notes')
    if ($Draft) { $ghArgs += '--draft' }
    & $gh @ghArgs
    Assert-ExitCode "L'envoi de la release"
}
finally {
    Pop-Location
}
