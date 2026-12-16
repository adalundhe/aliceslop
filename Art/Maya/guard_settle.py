"""Nell's sustained response. Maya 2027.

The native player evaluates two independent groups on this sheet. The hand
reads the current authored closure demand. The shoulder reads the measured
progress of the held pose, including an interrupted return. Neither is an
elapsed-time loop. Joint trims are in the signed units of NellHand.
"""
from orra_phrase import Phrase

CHANNELS = {
    # Leading side at the upper limit. The near arm carries through the
    # rise before setting back. Keep the other elbow close to the ribs.
    "carryForwardCm": ((0,0),(9,1.17),(21,.91),(42,-1.7),(60,-2.61)),
    "carrySideCm": ((0,0),(6,.63),(19,.38),(37,-1.08),(60,-1.97)),
    "carryHighCm": ((0,0),(9,.76),(22,.24),(46,-1.23),(60,-1.67)),
    "supportFrontCm": ((0,0),(7,1.67),(18,1.31),(33,-.91),(60,-3.84)),
    "supportWidthCm": ((0,0),(12,.49),(24,-1.7),(49,-2.25),(60,-1.98)),
    "supportHeightCm": ((0,0),(11,-.77),(29,1.31),(50,3.27),(60,3.08)),
    "relaxRibsDeg": ((0,0),(8,.67),(19,.21),(39,-2.51),(60,-3.31)),
    "relaxLeanDeg": ((0,0),(14,.91),(34,.09),(50,-1.33),(60,-1.69)),
    "easeShoulderCm": ((0,0),(6,.14),(30,-.51),(46,-.81),(60,-.84)),
    "unwindDeg": ((0,0),(8,.71),(20,.19),(42,-1.06),(60,-1.44)),
    "releaseGrip": ((0,0),(13,.05),(25,.02),(47,-.09),(60,-.083)),
    # Shorten the palm and let the little finger and ring finger gather
    # first. The thumb remains outside the arc of the index tip.
    "thumbRoot": ((0,0),(15,.015),(28,.083),(36,.27),(45,.74),(53,.937),(60,.9792)),
    "thumbEnd": ((0,0),(22,.028),(34,.062),(42,.142),(51,.27),(60,.338)),
    "thumbOppose": ((0,0),(15,.014),(30,.050),(47,.124),(60,.1394)),
    "thumbFan": ((0,0),(16,.084),(37,.18),(52,.237),(60,.25)),
    "thumbClear": ((0,0),(10,.13),(26,.31),(34,.39),(47,.618),(60,.7047)),
    "thumbWrap": ((0,0),(18,.038),(35,.142),(49,.413),(60,.51)),
    "cup": ((0,0),(6,.09),(24,.41),(47,.69),(60,.79)),
    # Keep the index knuckle back while the two smaller joints finish.
    # This leaves the pad outside the raised palm on the way into the
    # fitted end shape. Preserve the rolling approach from the ulnar side.
    "indexBase": ((0,0),(12,.019),(24,.092),(33,.239),(39,.412),(46,.674),(52,.904),(56,.977),(60,.9934)),
    "indexMiddle": ((0,0),(8,.095),(20,.48),(28,.75),(35,.929),(43,.987),(51,.9977),(60,.99838)),
    "indexEnd": ((0,0),(11,.064),(19,.29),(26,.62),(33,.868),(41,.965),(50,.9947),(60,.9961)),
    "indexRoll": ((0,0),(22,.14),(46,.61),(60,.81)),
    "middleBase": ((0,0),(8,.076),(19,.337),(32,.712),(43,.928),(60,.9949)),
    "middleMiddle": ((0,0),(6,.11),(16,.405),(28,.78),(44,.965),(60,.99874)),
    "middleEnd": ((0,0),(9,.16),(24,.56),(37,.849),(50,.97),(60,.9979)),
    "middleRoll": ((0,0),(16,.14),(38,.49),(60,.88)),
    "ringBase": ((0,0),(7,.104),(18,.395),(31,.76),(41,.922),(60,.99637)),
    "ringMiddle": ((0,0),(8,.191),(18,.493),(29,.809),(44,.976),(60,.99904)),
    "ringEnd": ((0,0),(8,.139),(20,.44),(31,.758),(48,.968),(60,.99814)),
    "ringRoll": ((0,0),(12,.11),(28,.49),(60,.92)),
    "littleBase": ((0,0),(7,.153),(16,.406),(27,.716),(42,.941),(60,.99778)),
    "littleMiddle": ((0,0),(9,.312),(20,.582),(31,.858),(44,.978),(60,.99847)),
    "littleEnd": ((0,0),(9,.263),(20,.563),(31,.78),(46,.957),(60,.99706)),
    "littleRoll": ((0,0),(11,.22),(28,.44),(60,.89)),
}

if __name__ == "__main__":
    Phrase("NellCollect", "Nell_Collect", "80bfb27a-a362-4462-ba86-88cabd3abe29",
           CHANNELS, returns=False).run()
