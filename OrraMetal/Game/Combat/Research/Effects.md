# Armor, afflictions and magic

Reviewed 14 December 2026. These references are published descriptions of game mechanics, APIs and accessibility practices. They supply comparison questions. The values and interactions in Orra are authored gameplay choices. No injury or tissue predictions are inferred.

## A defended hit must have a readable consequence

[Sucker Punch’s combat design retrospective](https://blog.playstation.com/2020/11/25/honoring-the-blade-the-lethality-contract-and-combat-balance-in-ghost-of-tsushima/) reports poor player response to simply relabelling extra health as armor. It also describes the shift toward variable stagger opportunities when frequent automatic defense discouraged initiative. [Ubisoft’s progression overview, Gear and Enemy Resistance](https://www.ubisoft.com/en-us/game/assassins-creed/news/1uXFMBPEpXS1vSH7lPICnN/assassins-creed-shadows-deep-dive-into-progression) separates equipment attributes, enemy resistance and feedback about the likely outcome.

In [Damage.hpp](../../Damage.hpp), inspect the actual struck part after wear and record its guard result. Reducing vitality loss must preserve the contact impulse and local load. Use the same contact and vary only armor, integrity and guard side. Retest after the piece becomes disabled. Record the number of effective contacts, the first loss of function and the first visible change separately. A long exchange with no readable change is a reason to inspect the entire policy before raising damage on one enemy. Compare a rigid surface, a yielding garment and a moving current. The current score weights do not have human calibration.

## Why separate an effect from its delivery?

[Epic’s explanation of ability ownership and execution](https://dev.epicgames.com/documentation/unreal-engine/understanding-the-unreal-engine-gameplay-ability-system?lang=en-US) describes retaining the owner through a delayed effect. [Epic’s effect lifetime and stacking reference](https://dev.epicgames.com/documentation/unreal-engine/gameplay-effects-for-the-gameplay-ability-system-in-unreal-engine?lang=en-US) documents instant and persistent effects, duration refresh, stacking and cosmetic cues. This is comparative design research. OrraMetal has its own implementation.

A spell can move an actor. A hex changes the recipient’s state without mass or impulse. Both require an actual crossing and respect world cover. Turning a travelling effect cancels that effect at the receiving surface. No material is released from a caster standing elsewhere. A moving wave or swarm still has an actual physical counterpart and can receive local feedback. Test change of focus during travel, two arrivals in opposite source order, an actor behind cover and a wrong-side guard. Keep a control with no receiver and no visual effects.

[Ubisoft’s Afflictions section](https://www.ubisoft.com/en-us/game/assassins-creed/news/1uXFMBPEpXS1vSH7lPICnN/assassins-creed-shadows-deep-dive-into-progression) describes a buildup interval and modifiers. [FromSoftware’s Elden Ring PS5 manual, player status gauge, in Japanese](https://www.fromsoftware.jp/manual/eldenring/ps5/screen.html) distinguishes progress toward an affliction from remaining recovery time. Orra currently applies an eligible effect immediately and refreshes its duration. This choice has a disadvantage in dense encounters. A succession of small incidents can deny recovery indefinitely. Test repeated exposure near expiry and whether the player can recognize the source. Record that evidence before choosing buildup, resistance or a period of immunity.

## A magical answer

[Square Enix’s White Mage guide, Esuna](https://na.finalfantasyxiv.com/jobguide/whitemage/) describes removing one adverse effect. [Final Fantasy XVI release notes, version 1.10](https://www.square-enix-games.com/en_US/documents/update-final-fantasy-xvi) document a separate adjustment to magical action availability after a parry. Neither source specifies Orra’s rule.

In Orra a correctly timed return of a spell carrying an affliction the defender already has removes **that one affliction** and spends the current opportunity to reclaim life. Turning chill can free a chilled defender while leaving poison intact. This makes an incoming spell potentially valuable and creates a cost for turning it. A simple held guard, a missed offer and a projectile with the same tag do not dispel anything. A second observation of the same result grants nothing. Only a confirmed spell interception can provide the matching tag. A hex provides no timed offer of its own. These interactions have synthetic coverage. Their readability, difficulty and value in authored encounters remain open.

## What the player must be able to tell

[Microsoft XAG 103, Additional channels for visual and audio cues](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/103) recommends redundant sensory channels for essential information and alternatives to color alone. [Santa Monica Studio’s accessibility overview, Audio Cues](https://blog.playstation.com/2022/05/19/god-of-war-ragnarok-accessibility-features-revealed/) describes paired audio and on-screen interaction prompts. That example does not establish combat cue timings.

For the next live pass, ask reviewers to distinguish passive armor, a held block, a timed return, a break, a removable effect and an unreturnable hex before inspecting the trace. Repeat in shadow, in bright water reflections, without hue and with sound off. Track recognition errors and the remaining response time. Keep sound, light and particles downstream of the committed result. An invisible status that passes a numerical test is an open presentation defect.
