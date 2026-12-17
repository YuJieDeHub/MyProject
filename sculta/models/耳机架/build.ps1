$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
function Invoke-ScultaBuild([string]$code,[string[]]$flags){
 $code | node ../../bin/sculta.mjs eval --strict --scene @flags
 if($LASTEXITCODE){throw "Sculta failed"}
}
node design.mjs
node design.mjs --open
$f=Get-Content fit.txt -Raw
foreach($v in 'stand','open'){
 $s=Get-Content "$v.sculta" -Raw
 $p=if($v -eq 'stand') {''}else{'open-'}
 Invoke-ScultaBuild $s @('--critique','--view','iso','--size','960','--render',"${p}iso.png",'--out',"$v.step")
 Invoke-ScultaBuild $s @('--view','quad','--size','1280','--render',"${p}quad.png",'--out',"$v.glb")
 foreach($ext in '3mf','stl'){
  Invoke-ScultaBuild ($s.Replace('stand = _part | rot(90,0,0)','stand = _part | move(0,0,38)')) @('--out',"${p}print.$ext")
 }
 Invoke-ScultaBuild ($s+$f) @('--view','iso','--size','1024','--render',"${p}fit.png",'--out',"${p}fit.glb")
 Invoke-ScultaBuild ($s+$f) @('--view','front','--size','760','--render',"${p}side.png")
}
