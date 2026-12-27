def sub(p,pairs):
    b=open(p,'rb').read().decode('utf-8'); crlf='\r\n' in b
    if crlf: b=b.replace('\r\n','\n')
    for a,c in pairs:
        assert b.count(a)==1,(p,b.count(a),a[:90]); b=b.replace(a,c)
    if crlf: b=b.replace('\n','\r\n')
    open(p,'wb').write(b.encode('utf-8'))
