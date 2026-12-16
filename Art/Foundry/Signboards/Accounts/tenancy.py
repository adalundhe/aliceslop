"""Assign one business to all the known faces of a premises before layout.
Import after frontage so its Accounts and Boards are the authoritative inputs.
"""
from collections import defaultdict
from dataclasses import asdict, replace
from functools import lru_cache
from hashlib import blake2b
import merchant
import placard

def _one(xs,what,number):
    values={x for x in xs if x}
    if len(values)>1:
        raise ValueError('Conflicting '+what+' at premises '+str(number))
    return next(iter(values),'')

def _district(a):
    return merchant._district(a.district)

@lru_cache(maxsize=1024)
def _eligible(site,district,layout,medium,board):
    if layout not in merchant.SITE_LAYOUTS.get(site,merchant.LAYOUTS):
        return frozenset()
    methods=set(merchant.LAYOUTS[layout])
    if board:
        kind,accepted,*_=placard.PATTERNS[board]
        if kind!=layout:
            raise ValueError('Mismatched support '+board)
        methods.intersection_update(accepted.split())
    if medium:
        methods.intersection_update((medium,))
    return frozenset(t.key for t in merchant.read()
                     if site in t.sites and layout in t.layouts
                     and (not district or district in t.districts)
                     and methods.intersection(t.media))

def _faces(addresses):
    sites=defaultdict(list)
    seen=set()
    for a in addresses:
        if (a.premises,a.face) in seen:
            raise ValueError('Repeated sign face '+str((a.premises,a.face)))
        seen.add((a.premises,a.face))
        sites[a.premises].append(a)
    return sites

def _rank(premises,trade):
    # One stable score per candidate retains the winner when another
    # compatible face is added. Resolve even a score collision by key.
    tag=(str(premises)+'/'+trade).encode('ascii')
    return blake2b(tag,person=b'Orra.Tenant.1',digest_size=12).digest(),trade

def assign(addresses):
    """Return immutable Address replacements in input order.

    Apply once to the complete authored tenant, before culling or streaming.
    Carry the resulting keys when loading a subset or extending a business.
    A rejected extension should be corrected at the physical support.
    """
    addresses=tuple(addresses)
    pins={}
    for n,faces in _faces(addresses).items():
        trade=_one((a.trade for a in faces),'trade',n)
        owner=_one((a.owner for a in faces),'owner',n)
        district=_one((_district(a) for a in faces),'district',n)
        if owner:
            merchant._text(owner)
        choices=None
        for a in faces:
            allowed=_eligible(a.site,district,a.layout,a.medium,a.board)
            choices=allowed if choices is None else choices & allowed
        if trade and trade not in choices:
            raise ValueError('Ineligible pinned business '+trade+' at premises '+str(n))
        if not choices:
            raise ValueError('No common trade for premises '+str(n))
        selected=trade or max(choices,key=lambda t:_rank(n,t))
        # Keep a generated proprietor implicit. Passing the long printed
        # version back as a literal would disable legitimate short forms.
        pins[n]=dict(trade=selected,owner=owner)
    return tuple(replace(a,**pins[a.premises]) for a in addresses)

def _tuple(value):
    # Account receipts may have gone through JSON between creation and read.
    return tuple(_tuple(t) for t in value) if isinstance(value,(tuple,list)) else value

def check(addresses,states):
    """Compare actual output records, independent of output order or wear."""
    addresses=tuple(addresses)
    bykey={(a.premises,a.face):a for a in addresses}
    if not addresses or assign(addresses)!=addresses:
        raise ValueError('Missing or unresolved premises')
    seen={}
    for state in states:
        source=state['placement']
        index=source['premises'],source['face']
        a=bykey.pop(index,None)
        if not a or source!=asdict(a):
            raise ValueError('Unknown, changed or repeated placement '+str(index))
        kind,accepted,*_=placard.PATTERNS[state['key']]
        medium=state['medium']
        if (kind!=a.layout or medium not in accepted.split() or
            (a.medium and medium!=a.medium) or (a.board and a.board!=state['key'])):
            raise ValueError('Changed stock or medium '+str(index))
        tenant=merchant.choose(a.premises,a.site,a.district,medium,a.trade,layout=a.layout)
        # Check the resolved identity against the source even for a singleton
        # or if every export were accidentally overwritten with the same firm.
        expected=asdict(merchant.write(tenant,a.premises,a.layout,(512,),
                        owner=a.owner,street=a.street,number=a.number,medium=medium))
        actual=state['trade']
        for attr in ('trade','owner','emblem','house','schedule','hours','category',
                     'site','district','flags','quality','layout','medium','hand'):
            if _tuple(actual[attr])!=expected[attr]:
                raise ValueError('Incorrect '+attr+' at '+str(index))
        if (not actual['lines'] or len(actual['roles'])!=len(actual['lines']) or
            state['text']!=' / '.join(actual['lines'])):
            raise ValueError('Missing trade copy at '+str(index))
        identity=tuple(_tuple(actual[t]) for t in ('trade','owner','house','emblem','hours'))
        if seen.setdefault(a.premises,identity)!=identity:
            raise ValueError('Changed business at '+str(a.premises))
    if bykey:
        raise ValueError('Missing sign face '+str(next(iter(bykey))))
    return seen
