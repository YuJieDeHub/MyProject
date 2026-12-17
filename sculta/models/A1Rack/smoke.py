from pathlib import Path
s=Path('A1Rack.html').read_text(encoding='utf8')
Path('smoke.html').write_text(s+'''<script>
let tmp=document.createElement('div');tmp.style='position:fixed;inset:0;background:white'
for(let id of ['park','end','topview','detail']){
document.getElementById(id).click()
let a=document.createElement('img');a.width=520;a.src=document.getElementById('view').toDataURL();tmp.append(a)
}
document.body.append(tmp)
</script>''',encoding='utf8')
