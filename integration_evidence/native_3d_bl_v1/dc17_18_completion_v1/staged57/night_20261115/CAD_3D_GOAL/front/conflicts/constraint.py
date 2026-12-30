"""Inspect the active component with the greatest LP multiplier and its complete stars."""
from linear import *
critical=np.argmin(sol.ineqlin.marginals)
print('row',critical,'id',data['rows'][critical],t[critical],'step',s[critical],
      'free',free[t[critical]],'directions',axes[t[critical]],'r',r[critical])
for title,points in [('start',x0),('end original',x),('resumed',q)]:
    z=points[t[critical]]
    uv=mag(z[i]-z[j])
    print(title,z,'lengths',uv.tolist(),'area2',mag(np.cross(z[faces[:,1]]-z[faces[:,0]],z[faces[:,2]]-z[faces[:,0]])),
          'ratio',evaluate(points)[-1][critical])
for a,b in zip(i,j):
    u,v=t[critical,[a,b]]
    mask=(t==u).any(axis=1)&(t==v).any(axis=1)
    print('edge',u,v,'adj',mask.sum(),'under_1e-6',np.sum(y[mask]<1.e-6),'bl',bl[mask].sum(),'min',r[mask].min(),'max',r[mask].max(),
          'normals',np.dot(axes[u],axes[v]),'gap',np.dot(q[u]-q[v],axes[u]))
u,v=t[critical,2:4]
chord=x0[v]-x0[u]
for label,points in [('original',x),('resumed',q)]:
    result=np.dot(points[v]-points[u],chord)/np.dot(chord,chord)
    print(label,'signed chord relative spacing',result)
    assert result<0.
a,b,c=t[critical,[0,2,3]]
assert not free[[a,b,c]].any()
direction=np.cross(q[b]-q[a],q[c]-q[a])
area2=mag(direction)
old=mag(np.cross(x0[b]-x0[a],x0[c]-x0[a]))
print('fixed face double area',old,area2,'ratio',area2/old)
assert area2<1.e-6*old
