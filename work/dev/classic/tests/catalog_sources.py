"""Read-only inventory of recovered factories and their source callback bodies.
No color algorithm, no execution graph. Used by R2 differential and inventory.
"""
import hashlib
from pathlib import Path
import re
from selection_reference import member
W='w1f-corner-closure/SystemUITitan/sources/com/google/ux/material/libmonet/dynamiccolor/'
C='v18.23-cam-neutral500-closure/sources/'
PROPS=['palette','tone','background','secondBackground','toneDeltaPair','contrastCurve','chromaMultiplier','opacity']
class Sources:
    def __init__(self,base): self.base=Path(base);self.hashes={}
    def read(self,p):
        d=(self.base/p).read_bytes();self.hashes[p]=hashlib.sha256(d).hexdigest();return d.decode()
    def callback(self,cls,index):
        paths=[f'v18.43-spec2025-final-role-closure/lambdas/{cls}.java',f'v18.42-exact-role-tone-closure/lambdas/{cls}.java',W+cls+'.java']
        p=next(p for p in paths if (self.base/p).is_file());text=self.read(p)
        body=member(text,'public final Object apply(')
        switch=body.index('switch (');start=body.index('{',switch)+1
        matches=list(re.finditer(r'^            (case ([^:]+):|default:)',body[start:],re.M))
        chunks={}
        for i,m in enumerate(matches):
            label=m[2];key='default' if label is None else int(re.search(r'(\d+)(?:\s*\*/)?\s*$',label)[1])
            end=matches[i+1].start() if i+1<len(matches) else body[start:].rfind('        }')
            chunks[key]=body[start+m.end():start+end].strip()
        return {'class':cls,'case':index,'path':p,'body':chunks.get(index,chunks.get('default')),'preamble':body[:switch]}
    def factory(self,body):
        ints=dict(re.findall(r'int (\w+) = (\d+);',body));variables={}
        for m in re.finditer(r'([\w$]+) = new (ColorSpec\d+\$\$ExternalSyntheticLambda\d+)\((\w+)\);',body):
            variables[m[1]]=(m[2],int(ints.get(m[3],m[3])))
        data={}
        for prop in PROPS:
            match=re.search(r'builder\.'+prop+r' = ([^;]+);',body)
            if not match:data[prop]=None;continue
            expr=match[1];match=re.fullmatch(r'new (ColorSpec\d+\$\$ExternalSyntheticLambda\d+)\((\w+)\)',expr)
            cls,num=(match[1],int(ints.get(match[2],match[2]))) if match else variables[expr]
            data[prop]=self.callback(cls,num)
        alias=re.search(r'Builder builder = (\w+)\(\).toBuilder\(\)',body)
        data['alias']=alias[1] if alias else None
        data['isBackground']='builder.isBackground = true;' in body
        return data
    def inventory(self):
        out={};previous={}
        for version in [2021,2025,2026]:
            path=C+f'Monet-ColorSpec{version}.java';t=self.read(path);roles={k:dict(v,inherited_from=v.get('defined_in')) for k,v in previous.items()}
            for sig in re.findall(r'public (?:final )?DynamicColor \w+\(\)',t):
                body=member(t,sig);name=re.search(r'builder.name = "(.*?)";',body)[1];method=sig.split('DynamicColor ')[1].split('(')[0]
                roles[name]=dict(self.factory(body),name=name,method=method,defined_in=version,source=path,factory_body=body)
            out[str(version)]=roles;previous=roles
        extra={}
        for n in [0,3]:
            path=W+f'MaterialDynamicColors$$ExternalSyntheticLambda{n}.java';t=self.read(path)
            for m in re.finditer(r'DynamicColor.Builder (builder\d*) = new DynamicColor.Builder\(\);',t):
                end=t.index('return '+m[1]+'.build();',m.end())+len('return '+m[1]+'.build();')
                body=re.sub(r'\b'+m[1]+r'\b','builder',t[m.start():end])
                name=re.search(r'builder.name = "(.*?)"',body)[1]
                extra[name]=dict(self.factory(body),name=name,method=None,defined_in='supplier',source=path,factory_body=body)
        for roles in out.values():roles.update(extra)
        return out
