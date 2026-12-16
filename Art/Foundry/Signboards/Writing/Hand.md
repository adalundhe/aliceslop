# Roman capitals on joined fascia boards

`Writing/signwriter.py` delegates the Roman letters A E F H I L T V to `Writing/brackets.py`. A single continuous contour describes each outside edge. The second loop in A is its counter. The cut stencil keeps the original stroke construction. The change applies to the typeface across inscriptions.

## Diagnosis

I examined Previews/Reviews/Environment/Materials/Tea-104.png, the actual 1664 × 800 review, against the unchanged drawing and the three plank registrations. The old three letters were 22 overlapping pieces per pass. E's top stroke met a separately capped upright with a step along its upper edge. T had two short, almost square end additions. A's strokes ended in a pair of divergent sloping cuts. The old registered A gave two intervals across a horizontal line 5.2 mm below the highest point. There is a 2.51 mm notch between local peaks. These are outline faults present ahead of any surface damage. The shadow of T crossed the upper seam at three distinct horizontal intervals and E's at two. The gold itself stopped slightly above it. The open join remains intentional.

## Drawing

Use a short, flaring upper terminal and a longer lower one. The return curves from the extremity of each arm to an inside tangent. Stems have a short square foot and a cubic bracket. The middle of E has a double-ended terminal. A has parallel inside and outside rails meeting one narrow crown, a lighter rising leg and heavier falling leg, and a separate rising counter with positive clearance. V reverses the leg order above the point. Hand pressure is shared across the body. The edge drift follows entire pulls, including across the lining. The cap width still agrees with the original advance. Separate wear and exposed grain can break the paint on the board.

A longer test return would have left 0.9–1.7 cm deep detached painted tips below the upper or above the lower seam. The selected profile leaves both terminal and shadow on one plank. Only verticals and legs cross the physical joins. The seam remains visible through them. This choice tested the existing marked board in its actual coordinates. A different composition can put a seam through a letter. The algorithm does not move or conceal joints.

| Layer | Smallest clearance above upper joint | E return below lower joint |
|---|---:|---:|
| Paint | 15.806 mm | 13.761 mm |
| Key | 13.042 mm | 11.092 mm |
| Shadow | 2.472 mm | 21.662 mm |

Values are conservative differences from the extrema of the registered board seam profiles. These are vector margins. Texture damage, rounding and reflections remain to be checked in a new image.

## Evidence and limitations

[Letterform Archive, W. G. Sutherland, 1898](https://letterformarchive.org/news/w.g.-sutherland-the-sign-writer-and-glass-embosser-manchester-london-1898/) identifies the British trade manual and its range of sign and glass processes. [Frank Chouteau Brown, Letters and Lettering](https://www.gutenberg.org/cache/epub/20590/pg20590-images.html), the 1921 edition, chapter I discussion around Figs. 3, 14 and 34, distinguishes thick falling strokes, lighter bars and deliberate placement of the central bars. His remarks on T width inform spacing. This is later comparative lettering advice. [National Trust, Lettering and Signs on Buildings c. 1850–1900](https://www.nationaltrust.org.au/wp-content/uploads/2016/07/lettering-Signs-on-Buildings-c1850-1900.pdf#page=9) distinguishes the thinner finishing strokes from slab styles, and describes other faces as more common externally in its Australian survey. The frequency is regional. The lettering above is an original, somewhat heavier display hand. These sources were consulted as text and catalogue accounts, without extracting alphabets or depicting plates.

From the signboard directory run `python3 -B Writing/hand_proof.py`. Sixty-four registered profiles at two seeds and four weights passed. Checks include counter containment, paint inside lining with no intersecting edges, literal shadow offset, unchanged advance, all cut and other-family controls, and old and new section counts around the apex and the physical joints. The normal stock ranges were sampled. Extreme lining widths can close the A counter, as happens when the applied lining exceeds the open distance. These controls inspect the drawing. The rendered checks are recorded separately in the signboard README.
