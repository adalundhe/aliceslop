# Indexed face sweep

## Evidence and decisions

G1 found a 0.86–1.41 cm gap at each of four proxy entries. On steps 101 and 555 the unconstrained endpoints intersected beyond the winning probe's incident triangles. This motivates checking both complete indexed faces supplied by the caller. Those snapshots do not establish arrival time.

- [Tang et al., abstract](https://pubmed.ncbi.nlm.nih.gov/25568589/) describe testing polynomial signs in the Bernstein basis. Here equal strict signs on all four cubic controls permit a cheap rejection. Only the abstract was inspected. The implementation and floating-point filters are local.
- [Wang et al., Root Parity, abstract](https://continuous-collision-detection.github.io/root_parity/) count the parity of coplanarity roots. Two crossings can yield even parity. A chronological witness needs more information. [Their CCD benchmark, table 1 and p. 9](https://continuous-collision-detection.github.io/tight_inclusion/CCD-benchmark-paper-350ppi.pdf#page=9) also documents numerical failures and the cost of terminating refinement early.
- [Brochu and Bridson, pp. 3–4](https://www.cs.ubc.ca/sites/default/files/tr/2009/TR-2009-03_0.pdf#page=3) reduce singular configurations to lower dimensions. Here coplanarity throughout a sweep promotes vertex–edge tests and persistent collinearity promotes point pairs. Their spacetime discretization differs from our linear vertex paths.
- [Shewchuk, robust predicates](https://www.cs.cmu.edu/~quake/robust.html) explains sign loss near a zero determinant and adaptive exact arithmetic. This solver uses double precision with residual checks. An exact predicate fallback remains open.

## Contract

Use one shared centimetre frame for both free endpoint poses. Preserve corner order, actor generation, stable section offsets and topology revision outside the math. Split intervals at visibility or topology changes. The caller owns curved-path refinement, ordering across candidate pairs and the one committed contact effect.

For each of six vertex–face and nine edge–edge features, the separation is `p − x u − y v` for linear vectors. The determinant vanishes at coplanarity. Split cubics at derivative roots, include stationary candidates and isolate sign changes. Solve quadratics with a cancellation-resistant discriminant. Clamp coordinates to the feature domain and check the resulting 3D residual. At most 135 events fit the local array. Stable insertion preserves tie order.

Between consecutive boundary events intersection status is constant in exact arithmetic. Require a separating projection in the preceding open interval. This removes exits and sustained overlap while admitting re-entry. An isolated tangency can have zero normal speed. Require positive closing speed before issuing any impulse. A default hit with fraction 2 means no accepted entry.

## Numerical limits

Assume finite binary32 input, IEEE round-to-nearest binary64 operations and no fast-math reassociation. Let `e = 2^-52`. For a fixed candidate axis the rejection tests bound projection roundoff by 16e times the absolute dot-product sum at an endpoint and 32e using interpolated absolute components inside the interval. The 512e product-of-maxima margin is a filter for cubic controls. It never authorizes contact.

For each component define `S = max|p| + x max|u| + y max|v|` over the two endpoints. The accepted double residual is at most `128 e S` componentwise. For the same computed time and weights the arithmetic path through subtraction, interpolation, multiplication and summation has fewer than 16 rounded operations per term. Allowing their forward error and evaluation of S gives a conservative `160 e S` reconstruction envelope before output rounding. Casting the fraction and each weight to float adds at most half an output ULP per scalar. Reconstruct in a nearby frame and include changes from those rounded times and weights when checking seams.

The residual bounds cannot certify root existence. Near coincident roots, extreme aspect ratios or nearly singular determinants can still lose or merge events. Bisection stops at adjacent doubles or after 204 halvings. A bound exhausted without a valid residual earns no credit. A float reply cannot distinguish times closer than its representation.

[FaceSweepTest.cpp](../../tests/FaceSweepTest.cpp) stages analytic fixtures for vertex–face in both orders, edge-only contact, three roots, nearly parallel edges, translated paths, collapsed faces, clipping, tiny initial gaps, one-ULP misses and coplanar re-entry. Compilation, execution, timing, comparison with an exact oracle, posed asset integration and rendered replay remain unverified in this isolated pass.
