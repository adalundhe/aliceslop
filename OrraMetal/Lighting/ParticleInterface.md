# Particle light in Saint Orra

Physics owns events, units, age, material ID, density, wetness, interpolated pose and the previous submitted pose. The renderer only consumes those quantities. Rebase the earlier centre into the earlier submitted district. A newly spawned instance has no earlier silhouette. Never reuse the motion of the previous occupant of its slot. Movies and live draws use this same input.

[ParticleLight.metal](ParticleLight.metal) is concatenated after Glass and before the physics entry points. `solidParticleLight` and `transparentParticleLight` consume district-relative centimetres, a unit normal and wetness in [0,1]. Both return linear light before exposure, including aerial transport. The per-material extinction and finish are authored appearance choices. They are independent of collision density.

| Fragment input | Binding |
| --- | --- |
| View, LocalShadows | buffers 1, 3 |
| Gas A, clerestory, moon, gas B, close moon, close clerestory | depth textures 0 through 5 |
| District diffuse return | 3D half texture 6 |
| Resolved depth, opaque scene colour | textures 7 and 8 for transparency |
| First opaque wall per gas light and direction | 2D R16Uint texture 9 |

Solids write colour, motion and a zero skin term with the same multisample state as other opaque meshes. They submit geometry to each relevant light. The transparent pass clips the chord to opaque depth and supplies its positive length in cm and a separate optical multiplier. Use the returned `opticalDepth` for accumulation and `1 - exp(-opticalDepth)` for the opacity of an isolated particle. The returned RGB radiance is straight. Multiply only once by the weight used for motion and depth. For compatibility with the fibre pass encode depth as (view depth in cm minus the focus distance) / 32. Keep newly uncovered backgrounds free from old particle velocity.

IDs 1, 8, 10, 12 and 15 are absorbing or refracting particles. IDs 5, 9 and 17 scatter as dust, smoke and snow. ID 18 combines cloudy ice scattering and refraction for sleet. See [Transport](Research/Transport.md). IDs 2, 3, 4, 6, 7, 11, 13, 14 and 16 shade opaque material. See `particleFinish` for authored values. The optical solution uses [dielectric Fresnel and Snell transport](https://pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission), [transmittance](https://pbr-book.org/4ed/Volume_Scattering/Transmittance) and a [Henyey–Greenstein phase function](https://pbr-book.org/4ed/Volume_Scattering/Phase_Functions). The incident direction points along light propagation for the phase cosine.

Transparent fragments approximate one effective chord against opaque colour. The resolved colour cannot reveal offscreen geometry or a second refracted transparent particle. A closer depth terminates the offset. Aggregate opacity and motion share weighted transparency with the groom. The simulation, wetness, and contact calculations remain independent of the camera. See the lighting verification record for actual coverage and limits.

## Shared bindings for the optical integration trial

In the private combined build, transient light records use buffer 19 and their first opaque hit uses **texture 47** in the fragment, mesh and tile stages. The wet timber chart uses **material 47**, a separate namespace, and environment surface arrays on textures 45 and 46. Fibre density uses 43 and 44. The proposed integrated air pass reserves textures 48 and 49. Preserve those allocations in the engine and in diagnostic pipelines. The presence of a binding alone is no evidence of a visible effect.

