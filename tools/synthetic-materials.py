# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import struct,sys
root=Path(sys.argv[1])
(root/"main").mkdir(parents=True,exist_ok=True)
(root/"zone").mkdir(parents=True,exist_ok=True)
for name,rgba in [("stone",(80,130,220,255)),("wood",(210,140,60,255))]:
    r,g,b,a=rgba
    header=b"IWi"+bytes([6,1,2])+struct.pack("<3H4I",1,1,1,32,0,0,0)
    (root/"main"/(name+".iwi")).write_bytes(header+bytes([b,g,r,a]))
