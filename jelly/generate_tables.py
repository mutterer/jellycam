"""Regenerate integer stroke coverage; run with Python 3 from any directory."""
from pathlib import Path
import math

out='// Generated coverage: Q8 distance squared is quantized in steps of 256.\n'
for name,radius,alpha in [('tentacle',.825,165/255),('bell',.9,1)]:
    values=[round(max(0,min(1,radius-math.sqrt((i+.5)/256)))*alpha*256) for i in range(256)]
    out+='static const unsigned char '+name+'_coverage[256] = {\n'+','.join(map(str,values))+'\n};\n'
(Path(__file__).parent/'src/coverage_table.h').write_text(out)
