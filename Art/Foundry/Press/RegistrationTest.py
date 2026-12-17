"""Check source registration independently of the scene index and the production plate.
Usage from the project root under the shared job runner.
"""
import argparse
import copy
import importlib.util
from pathlib import Path
import sys
import index
import package
from Collection import registered

def must_reject(fn):
    try:
        fn()
    except (ValueError,KeyError):
        return 1
    raise AssertionError('Accepted broken registration')

def run(root,control=None):
    table,air=registered(root)
    charts=table['stock']
    index.require(len(air)>0,'No volumetric material')
    prior=set()
    if control:
        # Load the comparison before a source landing. The installed compiler is
        # never a substitute for the scene and print history of each book.
        file=control/'Art/Foundry/Press/index.py'
        spec=importlib.util.spec_from_file_location("reference",file)
        previous=importlib.util.module_from_spec(spec)
        spec.loader.exec_module(previous)
        before=previous.read(control)
        prior=set(before['scenes'])
        for name,original in before['scenes'].items():
            index.require(original==table['scenes'][name],'Lost original book '+name)
        original={c['uuid']:c for c in before['stock']}
        current=[c for c in charts if c['book'] in prior]
        index.require(all(c==original[c['uuid']] for c in current) and
                      package.bind(before['stock'])==package.bind(current),'Replaced an issued chart')
        print('Unchanged',len(current),'registrations in',len(prior),'books')
    refused=must_reject(lambda:package.bind(charts+[charts[-1]]))
    by_key={(c['book'],c['key']):c for c in charts}
    receivers={c['uuid']:c for c in charts}
    paired=0
    for card in charts:
        if 'transfer' not in card:continue
        index.validate_receiver(card,receivers)
        paired+=1
        for field,value in [('registration','0'*64),('book','WrongBook'),('key','WrongFace'),('uuid',card['uuid'])]:
            bad=copy.deepcopy(card)
            bad['transfer']['receiver'][field]=value
            refused+=must_reject(lambda:index.validate_receiver(bad,receivers))
    index.require(paired,'Missing liquid receiver registrations')
    print('Liquid receiver pairs',paired)
    sections=contacts=0
    for card in charts:
        if 'layerUuid' not in card:
            continue
        index.validate_section(card,receivers)
        sections+=1
        rules=card['placementRules']
        if rules['support']:
            contacts+=1
            for field,value in [('digest','0'*64),('asset','Unknown'),('book','Wrong'),('uuid',card['uuid'])]:
                bad=copy.deepcopy(card)
                bad['placementRules']['support'][field]=value
                refused+=must_reject(lambda:index.validate_section(bad,receivers))
        if rules['opposite']:
            bad=copy.deepcopy(card)
            bad['placementRules']['opposite']=bad['uuid']
            refused+=must_reject(lambda:index.validate_section(bad,receivers))
    print('Sections',sections,'declared supports or plans',contacts)
    checked=0
    for book,entry in table['scenes'].items():
        if 'approval' not in entry:continue
        path=root/'Art/Foundry'/entry['folder']/book
        rows=index.document(path.with_suffix('.json'))
        seals=index.document(path.with_suffix('.check.json'))
        nodes,links=index.graph(path.with_suffix('.ma').read_text())
        def verify(stamp):
            index.validate_readings(path,rows,stamp,entry['scene'])
        for remove in ('book','side','scene','outputs','versions','negativeChecks'):
            bad=copy.deepcopy(seals)
            del bad[remove]
            refused+=must_reject(lambda:verify(bad))
        for field,value in (('digest','wrongHash'),('uuid',rows[-1]['uuid']),
                            ('key','missing'),('quantiles',[[1,1,1]]*5)):
            bad=copy.deepcopy(seals)
            bad['outputs'][0][field]=value
            refused+=must_reject(lambda:verify(bad))
        for row in rows:
            view=index.link(row,nodes,links)
            material,pigment,reading=index.scene_names(row)
            probe=reading.split('.')[0]
            record=by_key[book,row['key']]
            index.require(all(record[k]==v for k,v in view.items()),'Incorrect material view')
            pins=[material+'.base_color',material+'.specular_roughness',probe+'.i1x',probe+'.i1y']
            if index.solid_interval(row):
                pins.append(material+'.transmission_color')
                for k in ('amount','referenceMm'):
                    bad=copy.deepcopy(row)
                    index.solid_interval(bad)[k]*=.5
                    refused+=must_reject(lambda:index.link(bad,nodes,links))
                crossed=dict(links)
                crossed[material+'.transmission_color']=material+'Finish.oc'
                refused+=must_reject(lambda:index.link(row,nodes,crossed))
            if 'filmField' in record:
                pins.extend(material+input_name for input_name,_ in index.film_inputs())
                wrong=copy.deepcopy(row)
                wrong['maya']['filmIOR']+=.11
                refused+=must_reject(lambda:index.link(wrong,nodes,links))
            if record.get('coverageMode')=='cutout':
                pins.extend((material+'.opacity',probe+'.i1z'))
                for field,wrong in [('coverageDigest',''),('full',0),('bare',0),('area',float('nan'))]:
                    invalid=copy.deepcopy(seals)
                    vote=next(s for s in invalid['outputs'] if s['key']==row['key'])
                    vote[field]=wrong
                    refused+=must_reject(lambda:index.check_reading(row,vote,seals['side']))
            if row['liquid']:
                pins.extend([material+'.transmission_color',material+'.transmission_scatter'])
                bad=dict(record,optics=dict(record['optics'],transmission=0))
                refused+=must_reject(lambda:package.bind([bad]))
            else:
                pins.extend([material+'.n',links[material+'.n'].split('.')[0]+'.bv'])
            for pin in pins:
                broken=links.copy()
                del broken[pin]
                refused+=must_reject(lambda:index.link(row,nodes,broken))
            altered=copy.deepcopy(row)
            key=next(k for k,v in row['maya'].items() if v==pigment)
            altered['maya'][key]=pigment.split('.')[0]+'.notARealOutput'
            refused+=must_reject(lambda:index.link(altered,nodes,links))
            checked+=1
    index.require(checked>0,'Missing current registration')
    print('Maya receipts',checked,'rejected controls',refused)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--root',type=Path,default=Path.cwd())
    p.add_argument('--control',type=Path)
    args=p.parse_args()
    run(args.root.resolve(),args.control)
