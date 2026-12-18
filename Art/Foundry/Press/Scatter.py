"""Capture the actual Maya transmission scatter colour as a function of section.

The sampled variable is a dimensionless Maya shader input. The transfer is
only admissible when the original connected network agrees with it at every
printed texel. It never supplies the amount, salinity or age of a liquid.
"""
import math
from maya import cmds as c


def incoming(plug):
    links = c.listConnections(plug, plugs=True, source=True, destination=False) or []
    if len(links) != 1:
        raise ValueError('Expected a single incoming connection at ' + plug)
    return links[0]


def uid(node):
    found = c.ls(node, uuid=True)
    if len(found) != 1:
        raise ValueError('Ambiguous source node ' + node)
    return found[0]


def transmission(material, colour, parameters, intervals):
    if not 2 <= intervals <= 65535:
        raise ValueError('Invalid transmission curve extent')
    if c.currentUnit(q=True, linear=True) != 'cm':
        raise ValueError('Liquid optical path must be supplied in centimetres')
    if (c.nodeType(material) != 'aiStandardSurface' or
            not c.isConnected(colour, material + '.transmissionColor')):
        raise ValueError('Unregistered transmission tint on ' + material)
    composer = parameters.split('.')[0]
    if (c.nodeType(composer) != 'multiplyDivide' or c.getAttr(composer + '.operation') != 1
        or c.getAttr(composer + '.input2X') != 1. or c.connectionInfo(
            composer + '.input2X', isDestination=True)):
        raise ValueError('Optical section is not a direct reading')
    section = incoming(composer + '.input1X')
    cloud = incoming(material + '.transmissionScatter')
    ramp, output = cloud.split('.', 1)
    if (c.nodeType(ramp) != 'ramp' or output != 'outColor' or
            incoming(ramp + '.vCoord') != section):
        raise ValueError('Scattering colour is not driven by the printed section')
    links = c.listConnections(ramp, plugs=True, source=True, destination=False) or []
    if links != [section]:
        raise ValueError('Additional unrepresented ramp inputs on ' + ramp)
    if c.getAttr(ramp + '.type') != 0:
        raise ValueError('Cloudiness must be a function of the signed V input alone')
    physical = {}
    for attr, label in [('specularIOR','ior'), ('transmission','weight'),
                        ('transmissionDepth','referenceCm'), ('depthCm','sectionCm')]:
        plug = material + '.' + attr
        if c.connectionInfo(plug, isDestination=True):
            raise ValueError('Nonconstant response on ' + plug)
        v = c.getAttr(plug)
        if not math.isfinite(v) or v <= 0:
            raise ValueError('Invalid response on ' + plug)
        physical[label] = v
    if physical['weight'] > 1 or physical['ior'] < 1:
        raise ValueError('Invalid transmission weight or index')
    # An Arnold liquid may be in a multi-material scene. Query the authored
    # ramp in this disposable Maya session, never a new default colour ramp.
    # Restore its exact upstream signal before sampling the connected graph.
    vplug = ramp + '.vCoord'
    samples = []
    c.disconnectAttr(section, vplug)
    try:
        if c.listConnections(ramp, source=True, destination=False):
            raise ValueError('The ramp retained an extra input')
        for i in range(intervals + 1):
            c.setAttr(vplug, i / intervals)
            rgb = c.getAttr(cloud)[0]
            if len(rgb) != 3 or any(not (0 <= component <= 1) for component in rgb):
                raise ValueError('Invalid colour returned by ' + ramp)
            samples.append(list(rgb))
    finally:
        c.connectAttr(section, vplug)
    if incoming(ramp + '.vCoord') != section or incoming(material + '.transmissionScatter') != cloud:
        raise ValueError('Changed connection during measurement')
    return dict(schema_version=1, node=material, nodeUuid=uid(material),
                section=section, sectionUuid=uid(section.split('.')[0]), scatter=cloud,
                scatterUuid=uid(ramp), rgb=samples, **physical)
