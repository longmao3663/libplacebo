# SPDX-License-Identifier: LGPL-2.1-or-later
"""Generate compute test GLSL directly from the portable production snippets."""
import ast
from pathlib import Path
import re
import sys
repo = Path(__file__).resolve().parents[2]
src=(repo/'src/shaders/dovi_reference.c').read_text(encoding='utf-8')
def extract(marker, names):
    end=src.index(marker)
    start=src.rindex('GLSLH(', 0, end)
    tokens=re.findall(r'"(?:\\.|[^"\\])*"|[$]', src[start:end])
    out=''.join(s if s=='$' else ast.literal_eval(s) for s in tokens)
    for name in names:
        out=out.replace('$',name,1)
    assert '$' not in out
    return out
shader = '#version 450\n'
shader += extract(', umul);', ['wide_umul'])
shader += extract(', mul, umul);', ['wide_mul', 'wide_umul'])
shader += extract(', qmul, umul);', ['wide_qmul', 'wide_umul'])
shader += extract(',coefficient_mul,umul);', ['wide_signed', 'wide_umul'])
shader += """
layout(local_size_x=64) in;
layout(std430, binding=0) readonly buffer Input { uvec4 values[]; } src;
layout(std430, binding=1) writeonly buffer Output { uint data[]; } dst;
void main() {
  uint i=gl_GlobalInvocationID.x;
  if(i>=src.values.length())return;
  uvec4 v=src.values[i];
  uvec2 u=wide_umul(v.x,v.y);
  uvec2 w=wide_mul(uvec2(v.x,v.z),v.y);
  uvec2 s=wide_signed(uvec2(v.x,v.z),v.y);
  dst.data[5u*i]=u.x; dst.data[5u*i+1u]=u.y;
  dst.data[5u*i+2u]=s.y; dst.data[5u*i+3u]=w.y;
  dst.data[5u*i+4u]=wide_qmul(v.x,v.y);
}
"""
if len(sys.argv)!=2:
    sys.exit("output GLSL required")
Path(sys.argv[1]).write_text(shader,encoding='utf-8')
