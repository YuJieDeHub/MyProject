$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
function Invoke-ModelExport([string]$source,[string[]]$options){
 $source | node ../../bin/sculta.mjs eval --strict --scene --critique @options | Select-String 'WARN|query:|ERR'
 if($LASTEXITCODE){throw 'Export failed'}
}
$r=Get-Content rack.sculta -Raw
$g=Get-Content gauge.sculta -Raw
$p=Get-Content panel.txt -Raw
$m=Get-Content mouse.txt -Raw
Invoke-ModelExport $r @('--view','iso','--render','iso.png','--size','850','--out','rack.glb')
Invoke-ModelExport $r @('--view','back','--render','back.png','--size','660')
Invoke-ModelExport ($r+$p+$m) @('--view','iso','--render','fit.png','--size','950','--out','fit.glb')
foreach($i in 2,1,3,4,5){
 $d="board-$i"+"mm"
 New-Item -ItemType Directory -Force $d | Out-Null
 $part=$r.Replace('thick = 2',"thick = $i")
 Invoke-ModelExport ($g.Replace('thick = 2',"thick = $i")) @('--out',"$d/gauge-$i.3mf")
 foreach($ext in '3mf','stl','step'){
    $export=$part
  if($ext -ne 'step'){ $export=$part.Replace('rack = _part','rack = _part | rot(0,90,0) | align(z,min,0)') }
  Invoke-ModelExport $export @('--out',"$d/G304-$i.$ext")
 }
 foreach($offset in 0,2){
  Invoke-ModelExport ($part+$p.Replace('drop = 2',"drop = $offset")) @()
 }
}

