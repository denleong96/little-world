import base64,re
R='/home/claude/little-world/'
panel=re.sub(r'^export ','',open(R+'base/web/fm1panel.js').read(),flags=re.M)
wasm=base64.b64encode(open(R+'world/build/emu/app.wasm','rb').read()).decode()
page=open(R+'page.html').read().replace('/*PANEL*/',panel).replace('/*WASM*/',wasm)
assert '</script' not in panel
open(R+'site/index.html','w').write(page); print(len(page)//1024,'KB')
