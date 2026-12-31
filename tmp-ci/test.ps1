$ErrorActionPreference='Continue'
$src=(Get-Location).Path; $shots="$src\shots"; mkdir $shots | Out-Null
$w='C:\gt'; mkdir "$w\bin" | Out-Null
$code=@'
using System;using System.IO;using System.Threading;using System.Diagnostics;
class P{static int Main(string[] a){
 string me=Path.GetFileNameWithoutExtension(Process.GetCurrentProcess().MainModule.FileName).ToLower(); string all=string.Join(" ",a);
 File.AppendAllText(@"C:\gt\calls.txt",me+" "+all+"\n");
 Console.Error.WriteLine(me+": message sur stderr");
 if(me=="gh"){ if(all.StartsWith("release list"))Console.WriteLine("[{\"tagName\":\"v0.2.0\",\"isDraft\":false}]");
  if(all.StartsWith("release create"))Console.WriteLine("https://github.com/mducat/mbox2/releases/tag/"+a[2]); return 0;}
 if(me=="cmake"&&a[0]=="--build"){ for(int i=0;i<50;i++){Console.WriteLine("  fichier"+i+".cpp");Thread.Sleep(200);} }
 return 0;}}
'@
Add-Type -TypeDefinition $code -OutputAssembly "$w\bin\cmake.exe" -OutputType ConsoleApplication
copy "$w\bin\cmake.exe" "$w\bin\ctest.exe"; copy "$w\bin\cmake.exe" "$w\bin\gh.exe"
$env:PATH="$w\bin;$env:PATH"
git config --global user.name t; git config --global user.email t@example.com; git config --global core.autocrlf true
git init -q --bare "$w\origin.git"; git -C "$w\origin.git" symbolic-ref HEAD refs/heads/main
mkdir "$w\repo\plugin\Resources\fonts" | Out-Null
robocopy "$src\tools" "$w\repo\tools" /E | Out-Null
copy CMakeLists.txt,LICENSE,THIRD_PARTY_NOTICES.md,.gitignore "$w\repo"
copy plugin\Resources\fonts\Bravura-OFL.txt "$w\repo\plugin\Resources\fonts"
cd "$w\repo"
$j="build-release\_deps\juce-src"
foreach($m in (Select-String -Path tools\release.ps1 -Pattern "= '((LICENSE.md|modules)[^']*)'" )){ New-Item -Force -ItemType File "$j\$($m.Matches[0].Groups[1].Value)" -Value x | Out-Null }
$art='build-release\plugin\MusicBox2_artefacts\Release'
New-Item -Force -ItemType File "$art\Standalone\Music Box 2.exe" -Value x | Out-Null
New-Item -Force -ItemType File "$art\VST3\Music Box 2.vst3\a" -Value x | Out-Null
git init -q -b main; git add -A; git commit -qm a; git tag v0.2.0; git commit -q --allow-empty -m b
git remote add origin "$w\origin.git"; git push -q origin main --tags
git clone -q "$w\origin.git" "$w\other"

Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,System.Windows.Forms,System.Drawing
$A=[Windows.Automation.AutomationElement]
function Shot($n){ $b=[Windows.Forms.SystemInformation]::VirtualScreen; $i=New-Object Drawing.Bitmap $b.Width,$b.Height; $g=[Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location,[Drawing.Point]::Empty,$b.Size); $i.Save("$shots\$n.png") }
function El($id,$prop=$A::AutomationIdProperty){ $win.FindFirst('Descendants',(New-Object Windows.Automation.PropertyCondition $prop,$id)) }
function Status { (El 'Status').Current.Name }
function Click($id){ $e=El $id; "click $id enabled=$($e.Current.IsEnabled) '$($e.Current.Name)'"; if($e.Current.IsEnabled){$e.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()} }
function WaitFor($re,$s=60){ $t=Get-Date; while(((Get-Date)-$t).TotalSeconds -lt $s){ $x=Status; if($x -match $re){ "STATUS: $x"; return }; Start-Sleep -m 200 }; "TIMEOUT waiting $re, status: $(Status)" }
& cmd /c '"tools\Publier une release.cmd"'
for($k=0;$k -lt 60 -and -not $win;$k++){ Start-Sleep -m 500; $win=$A::RootElement.FindFirst('Children',(New-Object Windows.Automation.PropertyCondition $A::NameProperty,'Music Box 2 : publier une release')) }
"window: $([bool]$win)"; if(-not $win){Shot none; exit 1}
WaitFor 'prêt|impossible|échou'; Start-Sleep 1; Shot 1-pret
(El 'Minor').GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Select()
"publish label: $((El 'Publish').Current.Name)"
'--- cancel a draft'; Click Draft; WaitFor '^Compilation'; Start-Sleep 3; Shot 2-compilation; "version during: $(Select-String CMakeLists.txt -Pattern 'MusicBox2\s+VERSION')"; Click Stop; WaitFor 'Arrêté|Échec|brouillon'; Start-Sleep 5; Shot 3-arrete
"tree after cancel: [$(git status --porcelain)] $(Select-String CMakeLists.txt -Pattern 'MusicBox2\s+VERSION')"; Get-Content "$w\calls.txt"
'--- behind'; git -C "$w\other" commit -q --allow-empty -m c; git -C "$w\other" push -q
Click Refresh; WaitFor 'impossible'; Start-Sleep 1; Shot 4-retard; Click Update; Start-Sleep 1; WaitFor 'prêt'
'--- publish'; Click Publish; Start-Sleep 2; Shot 5-confirmer
$ok=El 'OK' $A::NameProperty; if(-not $ok){$ok=$A::RootElement.FindFirst('Descendants',(New-Object Windows.Automation.PropertyCondition $A::NameProperty,'OK'))}
$ok.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()
WaitFor 'publiée|Échec'; Start-Sleep 5; Shot 6-publiee
Get-Content "$w\calls.txt" | Select-String 'release create'; git log --oneline -4 origin/main; "tree: [$(git status --porcelain)]"
"LOG:"; (El 'Log').GetCurrentPattern([Windows.Automation.TextPattern]::Pattern).DocumentRange.GetText(-1)
