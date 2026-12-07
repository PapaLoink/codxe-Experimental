import zlib,sys
C=0x2000
def decode_bytes(d):
    data=bytearray(); pos=8204; n=0
    while pos<len(d):
        if n%257!=0: data+=d[pos:pos+C]
        pos+=C; n+=1
    z=zlib.decompressobj(); res=bytearray(); p=0
    while p<len(data):
        res+=z.decompress(bytes(data[p:p+65536])); p+=65536
        if z.eof: break
    return bytes(res)
def encode(orig,zone,level=6):
    head=bytes(orig[:8204])                      # 12-byte header + auth chunk (signature not checked by codxe patch)
    comp=zlib.compress(zone,level)
    out=bytearray(head)
    chunks=[comp[i:i+C] for i in range(0,len(comp),C)]
    for g in range(0,len(chunks),256):
        out+=bytes(C)                            # hash chunk (not checked)
        for c in chunks[g:g+256]: out+=c
    return bytes(out)
if __name__=="__main__":
    src=open(sys.argv[1],"rb").read(); zone=decode_bytes(src)
    new=encode(src,zone); back=decode_bytes(new)
    print("orig ff",len(src),"zone",len(zone),"repacked ff",len(new),"roundtrip equal",back==zone)
    open(sys.argv[2],"wb").write(new)
