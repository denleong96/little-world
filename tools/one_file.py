"""site/install/index.html -> one page that carries the firmware inside it: open it from disk in Chrome or Edge"""
import base64,json,re,sys
from pathlib import Path
site,out=Path(sys.argv[1]),Path(sys.argv[2]); h=(site/"install/index.html").read_text(encoding="utf-8")
m=re.search(r"const meta = (\{.*?\});\n",h); meta=json.loads(m.group(1)); pkg=(site/"install"/meta["pkg"]).resolve()
meta["pkg"]="data:application/octet-stream;base64,"+base64.b64encode(pkg.read_bytes()).decode(); meta["boot"]=None
h=h[:m.start(1)]+json.dumps(meta)+h[m.end(1):]; h=h.replace("</head>","<style>.baklink{display:none!important}</style></head>",1); h,n=re.subn(r'<p><a href="\.\./" data-t="manual">','<p hidden><a href="../" data-t="manual">',h); assert n==1; out.write_text(h,encoding="utf-8"); print(out,len(h)//1024,"KB",meta["product"])
