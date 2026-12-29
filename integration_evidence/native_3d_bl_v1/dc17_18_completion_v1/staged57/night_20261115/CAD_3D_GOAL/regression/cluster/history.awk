# Compare the last cycle, including every saved physical quantity. Only the two adaptation counters differ.
BEGIN { FS = "," }
function reject(reason) { print "Mismatch",reason,FILENAME,FNR; failed=1; exit 1 }
NR==1 {
  if (NF!=23 || $4!="\"Adap_Cycle\"" || $5!="\"Adap_Iter\"") reject("schema")
  header=$0
  next
}
NR==FNR && $4+0!=2 { next }
FNR==1 {
  if ($0!=header || stored!=500) reject("reference")
  next
}
{
  if (NF!=23) reject("columns")
  for (j=1;j<=NF;j++) if ($j !~ /^[[:space:]]*[+-]?[0-9]+([.][0-9]*)?([eE][+-]?[0-9]+)?[[:space:]]*$/) reject("invalid " j)
  line=$1 "," $2 "," $3
  for (j=6;j<=NF;j++) line=line "," $j
  if (NR==FNR) {
    if ($3+0!=stored || $5+0!=520+stored) reject("reference iteration")
    rows[stored++]=line
  } else {
    if ($3+0!=count || $4+0!=1 || $5+0!=count+1) reject("replay iteration")
    if (line!=rows[count+0]) reject("physical values")
    count++
  }
}
END {
  if (failed || stored!=500 || count!=stored) exit 1
  print "Equal CFD histories",count,"rows with 18 physical values and 3 time and iteration fields"
}
