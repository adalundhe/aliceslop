"""Low walk, from one offered heel to the next. Maya 2027.

The independent axis is progression over a placed boot. The native
controller advances it by actual travel in the supporting frame.
Distance is centimetres. A side is reflected only for a weight shift.
Finger and shoulder actions keep their own roles through both supports.
"""
from orra_phrase import Phrase

CHANNELS = {
    # Roll the supporting shoe gradually. The other boot clears before
    # it draws inward and the heel descends before the ends of the step.
    "loadedRoll": ((0,0),(12,0),(18,.052),(24,.22),(31,.52),(42,.86),(51,.988),(57,1),(60,1)),
    "returnLevel": ((0,0),(8,0),(17,.054),(24,.22),(33,.62),(43,.958),(50,1),(60,1)),
    "clearCm": ((0,0),(6,0),(11,.52),(18,2.08),(27,4.23),(34,4.69),(41,3.28),(50,.81),(57,0),(60,0)),
    "sweep": ((0,0),(7,0),(11,.022),(19,.164),(27,.372),(34,.586),(44,.842),(52,.972),(57,1),(60,1)),
    "heelArcCm": ((0,0),(9,0),(17,.95),(29,2.07),(39,1.82),(51,.22),(57,0),(60,0)),
    "kneeArcCm": ((0,0),(10,.24),(17,1.03),(26,2.57),(34,3.08),(44,1.11),(55,.13),(60,0)),
    # The pelvis rises for the passing knee. The loaded hip accepts
    # the weight first. Let the chest come back to centre a little later.
    "riseCm": ((0,0),(8,.65),(17,2.39),(26,4.84),(31,5.27),(39,4.24),(50,1.25),(60,0)),
    "carryCm": ((0,0),(9,.9),(17,1.68),(28,.63),(40,-.81),(51,-.58),(60,0)),
    "weightCm": ((0,0),(10,2.05),(22,5.11),(28,5.52),(39,4.15),(49,1.97),(60,0)),
    "sideChange": ((0,0),(10,.045),(20,.22),(30,.46),(39,.715),(51,.95),(60,1)),
    "riseRibDeg": ((0,0),(10,.25),(20,1.12),(30,2.44),(37,2.66),(49,1.03),(60,0)),
    "bowDeg": ((0,0),(9,.96),(18,1.41),(26,.41),(40,-1.38),(51,-.86),(60,0)),
    "rollDeg": ((0,0),(12,1.84),(22,2.83),(32,1.71),(46,.42),(60,0)),
    "scapulaDeg": ((0,0),(9,.66),(22,2.67),(33,3.21),(39,2.64),(54,.59),(60,0)),
    "chinDeg": ((0,0),(17,.38),(29,.87),(40,.53),(53,-.12),(60,0)),
    # The unoccupied arm opens its elbow first. Keep the other upper
    # arm more upright while the pads complete the gesture.
    "nearDriveDeg": ((0,0),(9,1.7),(18,6.35),(26,10.8),(31,11.4),(44,6.03),(55,.82),(60,0)),
    "nearElbowDeg": ((0,0),(12,.66),(21,4.91),(34,11.45),(39,9.62),(49,4.05),(58,.42),(60,0)),
    "nearOpenDeg": ((0,0),(10,.85),(20,3.61),(33,4.75),(44,3.26),(52,1.72),(60,0)),
    "farDriveDeg": ((0,0),(11,.54),(21,2.8),(34,5.12),(43,4.61),(53,1.52),(60,0)),
    "farElbowDeg": ((0,0),(15,1.8),(28,6.4),(39,7.3),(49,4.18),(60,0)),
    "farOpenDeg": ((0,0),(9,1.74),(17,4.46),(27,7.34),(36,6.44),(47,3.11),(60,0)),
    "nearPad": ((0,0),(9,.018),(19,.112),(31,.061),(39,-.041),(49,-.074),(58,-.013),(60,0)),
    "farPad": ((0,0),(13,-.046),(19,-.064),(31,-.018),(42,.056),(53,.017),(60,0)),
}

if __name__ == "__main__":
    Phrase("NellLowPass", "Nell_LoadStep", "5ae55dcb-1e23-4b4d-a766-44d0dd65e228", CHANNELS, returns=False).run()
