# Bell Street reflection controls

Diagnostic frames only. The same 1280 × 720 native camera renders the storm with four samples at site 0, yaw .635, zoom 1, climate 104, software rays. The two saved frames are the end of 16 submissions. These tests precede the corrected angular sampling and surveyed cobbles.

Build `bd4da5dc888f4c1d7940cc182728682abba1098e92f0196dd03700bcf3f5536e`

- Standard from `Night467`, verified set `d6a5498eea05872aa229c2a5a14c3a99958a569c43791418df8b7b3569405a55`
- HistoryOnly from `Temporal488`, verified set `1aea41638cae64a74adffd2407a2aaa140d54d0f458561809b824c65765ace22`
- SpatialOnly from `Spatial488`, verified set `2c89bb527118bd0ee157e6bf7da6d4572a8c46247b98ffc95b4a7976936bc6ef`
- Neither from `Crisp484`, verified set `926937f3be2cd7e73b1aa92f9c66f5552ff595d87997288eb580fdeaa44939f6`
- FullResolution from `Full484`, verified set `d2d5a192344c9d7c4465eb9b48f3d61f43fe79b5dcfa6320f5fec8817626dac4`

Standard traces at half resolution and uses both filters. FullResolution changes only the trace grid. The other three tests change only temporal or spatial filtering or both. The primary colour, pre-reflection colour, source, surface data and depth match exactly across all five tests on the saved frames.

On frame 15, disabling history alone changed 3,664 pixels by five or more display levels. Disabling the spatial filter alone changed 144. The amber reflection near the skirt has more distinct highlights without history, along with isolated points that need a motion check.
