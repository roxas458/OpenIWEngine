# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import subprocess, sys, tempfile
root = Path(__file__).resolve().parents[1]
output = Path(sys.argv[1])
compiler = sys.argv[2] if len(sys.argv)>2 else "glslangValidator"
output.parent.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory() as tmp:
    chunks = ["#pragma once"]
    for stage in ("vert","frag"):
        dst = Path(tmp)/("mesh."+stage+".spv")
        subprocess.run([compiler,"-V",str(root/"shaders"/("mesh."+stage)),"-o",str(dst)],check=True)
        data = dst.read_bytes()
        chunks.append("alignas(4) static const unsigned char mesh_"+stage+"[]={"+",".join(str(x) for x in data)+"};")
    output.write_text("\n".join(chunks)+"\n",encoding="utf-8")
