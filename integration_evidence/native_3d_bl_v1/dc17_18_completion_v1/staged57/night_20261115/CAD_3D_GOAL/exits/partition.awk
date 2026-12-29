BEGIN { FS="," }
FNR == 1 { next }
FNR == NR { count[$1,$2,$3]=$7; next }
{
  if (!(($1,$2,$3) in count)) exit 2
  row=count[$1,$2,$3]
  kind=($12>1.8?"long":$13>1?"jump":"ordinary")" " ($9<.2?"short":"other")
  n[kind]++
  failures[kind]+=row
  if ($12>1.8 && !$6) full++
  sum+=row
  total++
}
END {
  for (k in n) print k,n[k],failures[k]
  print total,sum,full
  if (total!=20902 || sum!=39281 || full!=973) exit 3
}
