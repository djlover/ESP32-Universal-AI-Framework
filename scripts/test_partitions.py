import csv
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"loader/partitions.csv"
rows=list(csv.reader(line for line in p.read_text().splitlines() if line.strip() and not line.startswith("#")))
last=0x9000
slots=[]
for name,typ,sub,offset,size,*_ in rows:
    offset,size=int(offset,0),int(size,0)
    assert offset>=last and offset%0x1000==0 and size%0x1000==0
    last=offset+size
    if typ=="app":
        assert offset%0x10000==0
        slots.append((sub,size))
assert last<=4*1024*1024
assert slots==[("ota_0",0x1e0000),("ota_1",0x1e0000)]
print("Partition layout OK")
