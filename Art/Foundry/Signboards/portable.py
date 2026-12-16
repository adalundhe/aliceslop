"""Validate the six shader-side images of a Maya sign before moving its workspace."""
import re
from pathlib import Path

# Maya also records resolved full paths for its Asset Editor. Only remove that
# derived table. Never rewrite custom family, part, ownership or order data.
_CACHE=re.compile(rb'^dataStructure -fmt "raw" -as "name=externalContentTable:string=node:string=key:string=upath:uint32=upathcrc:string=rpath:string=roles";[ \t]*\r?\n'
                  rb'applyMetadata -fmt "raw" -v "channel\\nname externalContentTable\\n[^\r\n]+?endAssociations\\n"\s+-scn;[ \t]*\r?\n?',re.M)
_NODE=re.compile(rb'^createNode file -n "([^"]+)";[ \t]*\r?\n((?:\t[^\r\n]*\r?\n)+)',re.M)
_PATH=re.compile(rb'(setAttr\s+"\.(?:ftn|fileTextureName)"\s+-type\s+"string"\s+")([^"]+)(")')
_PAINT={'LetteringPaint':'colour.png','LetteringFolds':'finish.png','LetteringLeaf':'leaf.png'}
_CAST={'ChasingPaint':'return.png','ChasingFolds':'engraving.png','ChasingLeaf':'patina.png'}

def expected(metal):
    return {**_PAINT,**(_CAST if metal else {})}

def portable(scene,metal,rewrite=False):
    source=scene.read_bytes()
    data=_CACHE.sub(b'',source) if rewrite else source
    if b'externalContentTable' in data:raise ValueError('Encoded an unbound path cache')
    names=expected(metal)
    links={}
    for name,body in _NODE.findall(data):
        node=name.decode('utf8')
        values=_PATH.findall(body)
        if len(values)!=1 or node not in names or node in links:raise ValueError('Unexpected file node '+node)
        key=values[0][1].decode('utf8')
        member=scene.parent/names[node]
        if (not member.is_file() or member.is_symlink() or (scene.parent/key).resolve()!=member.resolve()
            or (not rewrite and key!=member.name)):
            raise ValueError('Wrong source for '+node)
        links[node]=member.name
    if len(_PATH.findall(data))!=len(names) or links!=names:raise ValueError('Missing or extra images')
    if rewrite:
        data=_PATH.sub(lambda m:m.group(1)+Path(m.group(2).decode()).name.encode()+m.group(3),data)
        if data!=source:scene.write_bytes(data)
        portable(scene,metal)
