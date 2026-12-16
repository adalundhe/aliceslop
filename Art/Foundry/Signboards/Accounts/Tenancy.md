# One tenant per premises

Import frontage before tenancy to use the expected local merchant and placard modules. Place tenancy.py alongside merchant.py in Accounts. The input is the complete, authored collection of frontage.Address records for the participating premises. One seed must identify a let unit, not an entire multi-tenant building. Face IDs identify separate supports on the same business.

```python
import frontage
import tenancy

placed = tenancy.assign(addresses)
outputs = [frontage.design(a,conditions[a.premises,a.face]) for a in placed]
tenants = tenancy.check(placed,[state for _,_,state in outputs])
```

The selector intersects each site's eligibility, district, permitted layouts, board inscription methods and any pinned media. It rejects contradictory trades or owners, invalid combinations and repeated face keys. Candidate scores depend on the premises and stable trade key alone. Each source is evaluated independently of encounter order. A compatible new face cannot promote a lower ranked candidate. Any explicit owner propagates to all the property's faces. Generated names remain implicit so the compositor can use the correct full and short forms for a common owner. An incompatible new face may narrow an unresolved list. Persist the assigned trade and any explicit owner through streaming. A later incompatible face must be revised when the trade is pinned. One ungrouped unpinned draw in the base API has its original selection rule. To preserve an existing business when migrating it, retain its recorded trade key in the group.

The checker takes the immutable resolved address list and the returned states in any order. It re-resolves identities against the accounts and compares media, provenance, user-facing copy and roles, proprietor, house, emblem, schedule, hours, category and placement. Its purpose is account continuity. It does not verify the final path coordinates, legibility or material. A changed roof, drip or repair may alter a paint or support response. These observations have no place in the tenant selection inputs.

## Reproduction

On the frozen front103 accounts the same Bell Street shop with seed −312046, independently filtered across a cast fascia, painted hanging sign, glass-gilded window, incised door and paper label, chose safe, diorama, tablet, hearing and diorama respectively. Intersecting the five faces selected one business. The original data admitted a cemetery office on that shop. The Chambers alternative restricts that office to Vale and gives this group a wreath maker. It also gives textile warehouses a yard board where appropriate. In the original data use panel and label for warehouse samples in the Gardens and Opera districts. Both datasets have 438 trade keys. Moving a catalogue between revisions can alter an unpinned tenant.

Run `python3 -B check_tenancy.py /path/to/folder-containing-frontage.py` in the lightweight workflow. It invokes the real Python Address, Condition, support construction, width measurement and frontage.design. The check includes two signs at each of 60 site and district combinations. It repeats them after simultaneous changes to roof exposure, wind, drip, handling, chimney, age, repair and earlier lettering. All 120 wear and wetting readbacks changed and the tenant identity, text, material, registration and support remained stable. A neighbouring property's records, face order, compatible additional face, a culled partner, a persisted override, JSON round trip, named TEA control and 14 explicit failure cases are included. This is an offline composition check with the supplied Python sources. It does not launch Maya or the game.
