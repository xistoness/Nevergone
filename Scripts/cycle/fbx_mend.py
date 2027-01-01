# The FBX of the zombie's rig are written by a script of their own, and the
# engine's reader refuses two things in them: the flag 'Shading' of each object
# has a type it does not know (the file is "corrupted"), and no object says
# which of its attributes is the one in use (the mesh "has no bones").
# mend() writes a copy with both as every other exporter writes them, and
# nothing else changed. A file that has neither comes out the same.
import struct

def _nodes(data, at, end):
    out = []
    while at < end:
        stop, count, size, n = struct.unpack_from('<IIIB', data, at)
        if stop == 0: return out, True
        head = at + 13 + n
        kids, closed = _nodes(data, head + size, stop) if head + size < stop else ([], False)
        out.append([data[at + 13:head], count, data[head:head + size], kids, closed]); at = stop
    return out, False

def _write(nodes, at):
    out = b''
    for name, count, props, kids, closed in nodes:
        start = at + len(out); inside = start + 13 + len(name) + len(props)
        body = _write(kids, inside) + (b'\0' * 13 if closed else b'')
        out += struct.pack('<IIIB', inside + len(body), count, len(props), len(name)) + name + props + body
    return out

def _text(s): return b'S' + struct.pack('<I', len(s)) + s

def mend(source, copy):
    with open(source, 'rb') as f: data = f.read()
    version = struct.unpack_from('<I', data, 23)[0]
    if not data.startswith(b'Kaydara FBX Binary') or version >= 7500: raise RuntimeError('not an FBX this knows: ' + source)
    top, _ = _nodes(data, 27, len(data)); changed = 0
    for section in top:
        if section[0] != b'Objects': continue
        for thing in section[3]:
            for k in thing[3]:
                if k[0] == b'Shading' and k[2][:1] == b'B': k[2] = b'C' + k[2][1:]; changed += 1
                if thing[0] == b'Model' and k[0] == b'Properties70' and not any(_text(b'DefaultAttributeIndex') in p[2] for p in k[3]):
                    k[3].append([b'P', 5, _text(b'DefaultAttributeIndex') + _text(b'int') + _text(b'Integer') + _text(b'') + b'I\0\0\0\0', [], False]); changed += 1
    body = data[:27] + _write(top, 27) + b'\0' * 13
    # The footer: a fixed mark, zeros up to a multiple of 16, the version, 120 zeros, a fixed mark.
    body += bytes.fromhex('fabcab09d0c8d466b176fb831cf7267e') + b'\0' * 4
    body += b'\0' * ((16 - len(body) % 16) or 16) + struct.pack('<I', version) + b'\0' * 120 + bytes.fromhex('f85a8c6adef5d97eece90ce3758f290b')
    with open(copy, 'wb') as f: f.write(body)
    return changed
