# Compare the common prefix of two time-limited G3 logs in input order.
function point(line, key) {
  key=line
  sub(/^.*"point":\[[0-9]+,/,"",key)
  sub(/\].*$/,"",key)
  return key
}
function edge(line, key) {
  key=line
  sub(/^.*"edge":\[/,"",key)
  sub(/\].*$/,"",key)
  return key
}
/"stage":"accepted_split"/ {
  if(NR==FNR) {
    old[++n]=$0
    next
  }
  ++i
  if(i>n || old[i]==$0) next
  changed++
  print i,edge(old[i]),edge($0),point(old[i]),point($0)
  if (pending) {
    if (pending+1!=i || point(old[i])!=point(prior) || edge(old[i])!=edge(prior) ||
        point(old[pending])!=point($0) || edge(old[pending])!=edge($0)) bad=1
    pending=0
  } else {
    pending=i
    prior=$0
  }
}
END {
  print "splits",n,i,"changed",changed,"only adjacent pairs",!(pending||bad)
  if(!i || !n || pending || bad)exit 1
}
