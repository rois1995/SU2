# awk -f wall_summary.awk final-faces.csv final-witness.csv
BEGIN { FS="," }
NR==1 { if ($1!="tri" || $15!="tol") exit 2; next }
NR==FNR {
    if (($1 in tol) || NF!=16 || $15<=0) exit 3
    tol[$1]=$15; fid[$1]=$14; fresh[$1]=1-$16
    ax=$8-$5; ay=$9-$6; az=$10-$7
    bx=$11-$5; by=$12-$6; bz=$13-$7
    area[$1]=sqrt((ay*bz-az*by)^2+(az*bx-ax*bz)^2+(ax*by-ay*bx)^2)/2
    if (area[$1]<=0) exit 4
    n++
    next
}
{
    if (!($1 in tol) || seen[$1]++ || NF!=17) exit 5
    k=fid[$1]; r=$4/tol[$1]
    if (r>1) {
        bad[k]++; newbad[k]+=fresh[$1]; count++; steep[k]+=(r>10)
        impacted[k]+=area[$1]; excess+=area[$1]*(r-1)
        if (r>peak[k]) peak[k]=r
        if ($4>raw) raw=$4
    }
}
END {
    if (n<1 || n!=FNR) exit 6
    for (k in bad)
        printf "support=%d violations=%d new=%d above10=%d area_in2=%.12g max_over_tol=%.12g\n",k,bad[k],newbad[k],steep[k],impacted[k],peak[k]
    printf "checked=%d violations=%d max_in=%.17g weighted_excess_in2=%.12g\n",n,count,raw,excess
}
