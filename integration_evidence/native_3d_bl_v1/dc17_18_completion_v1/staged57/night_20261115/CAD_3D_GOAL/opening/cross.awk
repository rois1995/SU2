# forced-initial.csv columns.csv wall-step.csv
BEGIN {FS=","}
function fail() {bad=1; exit 1}
function key(a,b) {return a+0<b+0 ? a SUBSEP b : b SUBSEP a}
FNR==1 {++file;next}
file==1 {
  k=key($1,$2)
  if (k in bound || !($6>1.8 && $7>=$6)) fail()
  bound[k]=$6; d[k,$1]=$4; d[k,$2]=$5; chord[k]=$3;actual[k]=$7
  keep[$1]=keep[$2]=1
  next
}
file==2 {
  if ($1 in keep) {
    t=$11*($22^$14-1)/($22-1)
    depth[$1]=t<$13?t:$13
    for(i=1;i<=3;i++) p[$1,i]=$(14+i)
  }
  next
}
file==3 {
  for(i=1;i<=3;i++) {
    j=i%3+1
    k=key($i,$j)
    if (k in bound) {
      seen[k]++
      if ($4==1) strip[k]=1
    }
  }
}
function same(x,y) {return (x-y)^2 <= 1.e-24*(1+x*x)}
END {
  if (file!=3 || bad) exit 1
  for(k in bound) {
    if (seen[k]!=1 && seen[k]!=2) fail()
    split(k,a,SUBSEP)
    ++n
    if (strip[k]) ++s
    if (!(a[1] in depth && a[2] in depth)) fail()
    if (!same(depth[a[1]],d[k,a[1]]) || !same(depth[a[2]],d[k,a[2]])) continue
    ++live
    if (strip[k]) ++kept
    if (bound[k]>largest) {largest=bound[k]; w=k}
  }
  if (!live) fail()
  split(w,a,SUBSEP)
  for(i=1;i<=3;i++) dist+=(p[a[1],i]-p[a[2],i])^2
  print "forced",n,"strip",s,"retained depths",live,"of which strip",kept
  print "worst",a[1],a[2],"bound",largest,"actual",actual[w],"wall",chord[w],"front",sqrt(dist)
}
