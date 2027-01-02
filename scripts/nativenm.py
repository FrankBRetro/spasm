"""lib/nativenm.h from lib/gem.h: the functions of GEM get other names in native programs. python3 scripts/nativenm.py, in spasm's folder.
Copyright (c) 2027 Francis C Bullen. MIT licence."""
import re
h=open('lib/gem.h').read(); g=set(re.findall(r'\b(\w+)\s*\([^()]*(?:\([^()]*\)[^()]*)*\);',h))
g|={'vq_extnd'}
g={x for x in g if re.match(r'(appl|evnt|menu|objc|form|graf|scrp|fsel|wind|rsrc|shel|v|vs|vr|vro|vrt|vsf|vsl|vst|vsw|vswr|vq|vqt|rc|aes|vdi)_',x)}
open('lib/nativenm.h','w').write('/* made by scripts/nativenm.py from gem.h: see native.h */\n'+''.join('#define %s sp_%s\n'%(x,x) for x in sorted(g)))
