import numpy as np
from collections import Counter
d=np.load('C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete/demi.npz'); v,t,line=d['v'],d['t'],d['line']
lip=line[line[:,2]==2]; on=set(lip[:,:2].ravel().tolist())
q=(v-[11.037,0,0.075])/0.75
print('LIGNE sommets', len(on), 'aretes', len(lip))
c=Counter(lip[:,:2].ravel().tolist()); print('LIGNE voisins', Counter(c.values()))
tri=[x for x in t.tolist() if sum(k in on for k in x)==3]; print('LIGNE triangles a trois sommets', len(tri), [np.round(q[x].mean(0),3).tolist() for x in tri[:8]])
e=Counter(tuple(sorted(p)) for x in t.tolist() for p in ((x[0],x[1]),(x[1],x[2]),(x[2],x[0])))
L={tuple(sorted(x)) for x in lip[:,:2].tolist()}
r=[p for p in e if p[0] in on and p[1] in on and p not in L]; print('LIGNE raccourcis', len(r), [np.round(q[list(p)].mean(0),3).tolist() for p in r[:8]])
m=[p for p in L if p not in e]; print('LIGNE absentes', len(m))
import sys; sys.path.insert(0,'C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete')
import forme as F
g=q[:,2]-F.lip_z(q[:,0]); mid=q[t].mean(1); gm=mid[:,2]-F.lip_z(mid[:,0])
w=[i for i,x in enumerate(t.tolist()) if any(k in on for k in x)]
bad=[i for i in w if (min(g[k] for k in t[i] if k not in on) if any(k not in on for k in t[i]) else 0)*(max(g[k] for k in t[i] if k not in on) if any(k not in on for k in t[i]) else 0)<0]
print('LIGNE triangles a cheval', len(bad), [(np.round(mid[i],3).tolist(), [round(float(g[k]),4) for k in t[i]]) for i in bad[:8]])
