"""Reusable sections and face sizes. W and H span the writing support.
Projecting irons, consoles, frame returns and anchors are measured separately.
"""
from smith import stream

# Defaults, lower and upper tested limits (cm).
SITES = {
    'fascia':((290,48),(80,23),(560,100)),
    'hanging':((104,50),(45,26),(150,90)),
    'panel':((110,72),(30,20),(190,158)),
    'window':((82,70),(25,18),(190,150)),
    'door':((35,22),(10,8),(68,65)),
    'yard':((185,88),(50,25),(320,155)),
    'label':((16,8),(7,4),(48,31)),
}


# Supporting layout, accepted writing systems, finish, plate thickness and
# cut. The sign writer owns relief lettering and each registered optical layer.
PATTERNS = {
    'TeaBoard':('hanging','painted gilt','GreenOil',2.7,'saddle'),
    'Fleur':('hanging','painted gilt','OxideOil',3.8,'spear'),
    'Bale':('hanging','painted','TarOil',3.2,'round'),
    'CountingHouse':('fascia','painted gilt cut','GreenOil',3.85,'cornice'),
    'Italianate':('fascia','painted gilt cut','WineOil',4.7,'console'),
    'LetterRail':('fascia','painted cast cut','TarOil',4.2,'beaded'),
    'Arcade':('fascia','painted gilt cast cut','RoyalOil',4.4,'cove'),
    'Bill':('panel','painted gilt','IvoryOil',3.8,'ledge'),
    'Cartouche':('panel','painted gilt','WineOil',3.85,'returns'),
    'Tablet':('panel','incised','Slate',3.6,'step'),
    'Vitreous':('panel','painted','BlueEnamel',.24,'fold'),
    'Patent':('panel','cast','BlackCasting',1.15,'pillow'),
    'AcidLight':('window','glass','GroundGlass',.67,'clip'),
    'SignGlass':('window','glass glass_gilt','ClearGlass',.81,'putty'),
    'Fanlight':('window','glass glass_gilt','ClearGlass',.76,'crown'),
    'Escutcheon':('door','incised cast','Brass',.55,'shield'),
    'Pottery':('door','painted','Porcelain',1.14,'oval'),
    'Banded':('door','cast painted','BlackCasting',1.28,'round'),
    'Slab':('door','incised','Slate',1.84,'lozenge'),
    'Depot':('yard','painted cut','TarOil',3.9,'weather'),
    'Tally':('yard','painted cut','IvoryOil',3.9,'dogs'),
    'Traffic':('yard','cast','BlackCasting',1.25,'lugs'),
    'Bond':('yard','incised','Freestone',7.,'chamfer'),
    'Consignment':('label','paper','Rag',.033,'paste'),
    'Parcel':('label','paper','Straw',.042,'snip'),
    'TinTag':('label','painted','BlueEnamel',.14,'hem'),
    'BoneTag':('label','painted','Porcelain',.61,'capsule')
}


def catalogue():
    return list(PATTERNS)


def select(layout,medium,quality,seed=0):
    if quality not in ('plain','sound','fine'):
        raise ValueError('Unknown grade '+quality)
    choices = [key for key,(kind,methods,*_) in PATTERNS.items()
               if kind==layout and medium in methods.split()]
    if not choices:
        raise ValueError('Unsupported layout and inscription '+layout+'/'+medium)
    richer = ('Fleur','Italianate','Cartouche','Fanlight','Escutcheon','Bond','BoneTag')
    lean = ('Bale','LetterRail','Bill','AcidLight','Pottery','Depot','Consignment')
    preference = richer if quality=='fine' else lean if quality=='plain' else ()
    choices.extend([k for k in choices if k in preference]*2)
    return stream(layout,seed,quality+'_'+medium).choice(choices)
