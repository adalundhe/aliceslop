//Maya ASCII 2027ff03 scene
//Name: Kiln.ma
//Last modified: Tue, Dec 15, 2026 06:06:30 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "F53C0CA5-2841-598D-C14F-78B1C7D2FCAB";
createNode transform -s -n "persp";
	rename -uid "62209715-C946-183E-004D-15BEEEB515EE";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "AC53727F-254C-0CD2-E28C-4BB0D05E5E94";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "98BDA958-564D-FF5B-F0CA-C6A9E9D11956";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "1E18EEA9-FD47-7A88-2E3A-138426AC90A6";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "top";
	setAttr ".den" -type "string" "top_depth";
	setAttr ".man" -type "string" "top_mask";
	setAttr ".hc" -type "string" "viewSet -t %camera";
	setAttr ".o" yes;
createNode transform -s -n "front";
	rename -uid "D53564FE-F44A-4A8B-BB5B-9CBC77BB212E";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "0D84F47A-C845-8F0C-5F21-7AA83E67CE53";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "front";
	setAttr ".den" -type "string" "front_depth";
	setAttr ".man" -type "string" "front_mask";
	setAttr ".hc" -type "string" "viewSet -f %camera";
	setAttr ".o" yes;
createNode transform -s -n "side";
	rename -uid "D8238E86-EB43-7E44-23F4-D389A56D414C";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "0DCC5B18-5F49-3F90-2275-E489F753A3A3";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "StoneEncausticTilesBench";
	rename -uid "E95929EC-614D-386E-5212-DC9791173126";
createNode mesh -n "StoneEncausticTilesBenchShape" -p "StoneEncausticTilesBench";
	rename -uid "7AF2D324-7444-139D-9DF8-228351190D5B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneSaltGlazedStonewareBench";
	rename -uid "42949B24-F142-6700-0F73-EF93A70A1A01";
	setAttr ".t" -type "double3" 84 0 0 ;
createNode mesh -n "StoneSaltGlazedStonewareBenchShape" -p "StoneSaltGlazedStonewareBench";
	rename -uid "5B8A5145-B043-18A2-1975-52A1A95ADA74";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneRubbedRedBrickBench";
	rename -uid "43D24C6A-864B-E877-6458-85BAC58687D7";
	setAttr ".t" -type "double3" 168 0 0 ;
createNode mesh -n "StoneRubbedRedBrickBenchShape" -p "StoneRubbedRedBrickBench";
	rename -uid "0CCC40BB-7744-0084-FE6F-5ABE5729AB58";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneCreamGaultBrickBench";
	rename -uid "8B9F2A88-E548-8F8B-BB73-71AA901360C6";
	setAttr ".t" -type "double3" 252 0 0 ;
createNode mesh -n "StoneCreamGaultBrickBenchShape" -p "StoneCreamGaultBrickBench";
	rename -uid "C9236949-3F40-6700-4339-B681F9C61345";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneBlueStableBrickBench";
	rename -uid "19A7A216-8242-F559-4A9C-FEA65581FD50";
	setAttr ".t" -type "double3" 336 0 0 ;
createNode mesh -n "StoneBlueStableBrickBenchShape" -p "StoneBlueStableBrickBench";
	rename -uid "F40023EA-3147-AD32-334D-8188C9F63266";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneSaltGlazedSewerPipeBench";
	rename -uid "CDDF6F00-E042-5B4E-98E6-6E960C2570A3";
	setAttr ".t" -type "double3" 420 0 0 ;
createNode mesh -n "StoneSaltGlazedSewerPipeBenchShape" -p "StoneSaltGlazedSewerPipeBench";
	rename -uid "D9E7C0D2-BF42-AEF1-63A1-AB99CB9A0B98";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneFacingTerracottaBench";
	rename -uid "D3E83121-704A-C442-C6C2-D4A0892293B0";
	setAttr ".t" -type "double3" 0 0 84 ;
createNode mesh -n "StoneFacingTerracottaBenchShape" -p "StoneFacingTerracottaBench";
	rename -uid "0AE8307D-924D-F34E-4C19-9996A8ABA168";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneDecorativeFaienceBench";
	rename -uid "A1C96684-4C4E-8656-7B1A-ED92A6C6D0D8";
	setAttr ".t" -type "double3" 84 0 84 ;
createNode mesh -n "StoneDecorativeFaienceBenchShape" -p "StoneDecorativeFaienceBench";
	rename -uid "AF384CB6-E74F-9A34-ECDF-E8816F028EEB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneFireclayBench";
	rename -uid "15DC6B05-F342-23D6-BB6D-C2BFD3B018C6";
	setAttr ".t" -type "double3" 168 0 84 ;
createNode mesh -n "StoneFireclayBenchShape" -p "StoneFireclayBench";
	rename -uid "4C3F58C9-674E-7F2A-25AF-9DA2D8ADFFA1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneQuarryTilesBench";
	rename -uid "2FF535B6-DD47-D235-B0BB-5AB0E7DA7D35";
	setAttr ".t" -type "double3" 252 0 84 ;
createNode mesh -n "StoneQuarryTilesBenchShape" -p "StoneQuarryTilesBench";
	rename -uid "B9123D51-2B46-016C-295D-7A815E50735C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneGlazedCeramicTilesBench";
	rename -uid "9A43227E-8946-A308-7A9B-EBBC992ACBA1";
	setAttr ".t" -type "double3" 336 0 84 ;
createNode mesh -n "StoneGlazedCeramicTilesBenchShape" -p "StoneGlazedCeramicTilesBench";
	rename -uid "C70F05F4-F842-0764-E77E-9891CB604B3E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneRidgeTilesBench";
	rename -uid "383D7503-C549-9372-0B36-D3A03FA3F37F";
	setAttr ".t" -type "double3" 420 0 84 ;
createNode mesh -n "StoneRidgeTilesBenchShape" -p "StoneRidgeTilesBench";
	rename -uid "6CC277FA-EA44-768B-58A4-3E875C2706FB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePantilesBench";
	rename -uid "C68B7FCD-884A-BA22-61AE-6FBE33479FA3";
	setAttr ".t" -type "double3" 0 0 168 ;
createNode mesh -n "StonePantilesBenchShape" -p "StonePantilesBench";
	rename -uid "175DB6D5-6244-EC00-9567-41B796ED51CB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePlainClayRoofTilesBench";
	rename -uid "911CD2DC-4241-D8BA-F2AD-4E86A7A3323E";
	setAttr ".t" -type "double3" 84 0 168 ;
createNode mesh -n "StonePlainClayRoofTilesBenchShape" -p "StonePlainClayRoofTilesBench";
	rename -uid "7FA0CD5B-574D-7B4B-BAF2-37825D8F55BD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneChimneyPotClayBench";
	rename -uid "FF9063CF-324D-BB3B-4B3D-36B860D759B6";
	setAttr ".t" -type "double3" 168 0 168 ;
createNode mesh -n "StoneChimneyPotClayBenchShape" -p "StoneChimneyPotClayBench";
	rename -uid "B87C3B2D-794F-DFB1-CA99-C09FC1968C96";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneSlipwareBench";
	rename -uid "A5130245-FC45-57A9-2B99-25AB8D14401C";
	setAttr ".t" -type "double3" 252 0 168 ;
createNode mesh -n "StoneSlipwareBenchShape" -p "StoneSlipwareBench";
	rename -uid "1D061257-724D-A993-44B9-92BDCC57BE5D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneLeadGlazedEarthenwareBench";
	rename -uid "C7EDF8BE-2947-9181-6C5C-9BB1C9E35C17";
	setAttr ".t" -type "double3" 336 0 168 ;
createNode mesh -n "StoneLeadGlazedEarthenwareBenchShape" -p "StoneLeadGlazedEarthenwareBench";
	rename -uid "128A0553-F946-3846-A69F-23919B4CECFC";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePorcelainBench";
	rename -uid "7794EEA4-494F-13C8-135A-EF8507B8E096";
	setAttr ".t" -type "double3" 420 0 168 ;
createNode mesh -n "StonePorcelainBenchShape" -p "StonePorcelainBench";
	rename -uid "C2991C98-FC41-B7BE-4F9E-BEA2EA2CC3C7";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneBoneChinaBench";
	rename -uid "EA25C4E5-194D-ABE2-CF43-59A7A90E3454";
	setAttr ".t" -type "double3" 0 0 252 ;
createNode mesh -n "StoneBoneChinaBenchShape" -p "StoneBoneChinaBench";
	rename -uid "DA5F46D5-9245-46CA-77A4-2C98647C5AD4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneIronstoneChinaBench";
	rename -uid "F798C12C-C04B-AAA8-2B7B-43A265CAB86B";
	setAttr ".t" -type "double3" 84 0 252 ;
createNode mesh -n "StoneIronstoneChinaBenchShape" -p "StoneIronstoneChinaBench";
	rename -uid "9C59B569-E54E-3D74-5C57-EDB42ECA639C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneParianWareBench";
	rename -uid "096DACB2-B647-F84B-A9D1-75967399AB98";
	setAttr ".t" -type "double3" 168 0 252 ;
createNode mesh -n "StoneParianWareBenchShape" -p "StoneParianWareBench";
	rename -uid "F7ADBA31-064F-E924-6635-9BA29D9A3ED4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneMajolicaBench";
	rename -uid "1A51024F-F740-080F-E4AF-0E914FEDAD02";
	setAttr ".t" -type "double3" 252 0 252 ;
createNode mesh -n "StoneMajolicaBenchShape" -p "StoneMajolicaBench";
	rename -uid "14D54BFE-7F4C-EC20-9E3D-5C8A4D0561B1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneCreamwareBench";
	rename -uid "79653660-A544-4626-DEB9-A79216772E13";
	setAttr ".t" -type "double3" 336 0 252 ;
createNode mesh -n "StoneCreamwareBenchShape" -p "StoneCreamwareBench";
	rename -uid "D1AE8E6A-2E42-5E69-52F0-B59649815375";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneMouldedCableBrickBench";
	rename -uid "53A3EA76-6A49-805C-94AA-8EBB03E5B13F";
	setAttr ".t" -type "double3" 420 0 252 ;
createNode mesh -n "StoneMouldedCableBrickBenchShape" -p "StoneMouldedCableBrickBench";
	rename -uid "82E02C5E-584D-5648-568F-AE9A1DCB205C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneFrostedGreenCrackleTileBench";
	rename -uid "DC1CF5A9-F749-FD87-6E7B-05B67D549FBA";
	setAttr ".t" -type "double3" 0 0 336 ;
createNode mesh -n "StoneFrostedGreenCrackleTileBenchShape" -p "StoneFrostedGreenCrackleTileBench";
	rename -uid "61234AA8-DD47-658A-5994-87A4246349A7";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneBlueBullnoseCopingBench";
	rename -uid "AD06C6D8-F24D-1B39-1812-159FF924C9C1";
	setAttr ".t" -type "double3" 84 0 336 ;
createNode mesh -n "StoneBlueBullnoseCopingBenchShape" -p "StoneBlueBullnoseCopingBench";
	rename -uid "94A84E5D-F743-47E8-66EE-ED92CB60F703";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneChocolateDadoTileBench";
	rename -uid "79B2F700-6E4E-4D35-ABEF-B699D6D70DD4";
	setAttr ".t" -type "double3" 168 0 336 ;
createNode mesh -n "StoneChocolateDadoTileBenchShape" -p "StoneChocolateDadoTileBench";
	rename -uid "2FF43D0C-4E46-5974-C4C3-D5B5B3A7A965";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneFireclayChannelInvertBench";
	rename -uid "0441CF96-2340-A1CC-0184-A3B453A2A229";
	setAttr ".t" -type "double3" 252 0 336 ;
createNode mesh -n "StoneFireclayChannelInvertBenchShape" -p "StoneFireclayChannelInvertBench";
	rename -uid "88ACCDAB-E948-9092-E0D8-3C9E7281EE1C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode lightLinker -s -n "lightLinker1";
	rename -uid "1E5021C6-9042-A5B2-FB04-C0B59E38CE09";
	setAttr -s 30 ".lnk";
	setAttr -s 30 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "79A1CF38-1648-C819-FFD9-0B89D88CC0AC";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "98343452-D246-31F1-0FB2-AFBF9EB38B1E";
createNode displayLayerManager -n "layerManager";
	rename -uid "D4340379-4548-36A9-54F1-049894E8A6B4";
createNode displayLayer -n "defaultLayer";
	rename -uid "3D1C4C82-864F-C38F-8CD8-138840BEA1C7";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "EFFC1E1F-B94F-5B8B-E220-E89FCD1CF1D4";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "1C3C3CA7-3F42-3BD4-B956-16BBA98275ED";
	setAttr ".g" yes;
createNode noise -n "StoneEncausticTilesBisque";
	rename -uid "191BF2B8-E644-9C53-55B6-E2B293807E4E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneEncausticTilesBisqueScale";
	rename -uid "452A52B5-A740-7E95-B08D-D39DDF97A04D";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.57852173 0.29736328 ;
createNode noise -n "StoneEncausticTilesFlux";
	rename -uid "63712BA6-0344-141E-463F-5293AA954FF1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 63;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneEncausticTilesFluxScale";
	rename -uid "D6590BA2-834E-A725-2FD4-5E9084B9F2D8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.13040161 0.18284607 ;
createNode ramp -n "StoneEncausticTilesArris";
	rename -uid "95DCF1E9-C449-A362-1B63-92A5048E7B14";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.96090000867843628;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.97699999809265137;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.99149000644683838;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneEncausticTilesArrisScale";
	rename -uid "43FC26FD-1C49-5D77-199E-0DBB46446C04";
createNode ramp -n "StoneEncausticTilesFillets";
	rename -uid "9A1A2DA6-6549-A904-5073-08BB06E90C41";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.83700001239776611;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.85000002384185791;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.86599999666213989;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 0.89999997615814209;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 0.91399997472763062;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[6].ep" 0.92299997806549072;
	setAttr ".cel[6].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[7].ep" 0.93400001525878906;
	setAttr ".cel[7].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StoneEncausticTilesFilletsScale";
	rename -uid "7DD3A463-9340-8D76-6612-71848CAD23A2";
createNode ramp -n "StoneEncausticTilesPetal";
	rename -uid "D0A7971F-7E4D-4F50-B16F-79A35F352487";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[3].ep" 0.68199998140335083;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.72000002861022949;
	setAttr ".cel[4].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneEncausticTilesPetalScale";
	rename -uid "BEB0BECB-904C-039B-B9D8-5DACF616A92D";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StoneEncausticTilesRoundel";
	rename -uid "0CACCA9B-8343-8D1B-7CAC-4E865509EB39";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.090000003576278687;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.80400002002716064;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.82999998331069946;
	setAttr ".cel[4].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StoneEncausticTilesRoundelScale";
	rename -uid "AFC20EA7-0242-5CF4-629E-5382AF865321";
createNode multiplyDivide -n "StoneEncausticTilesFoil";
	rename -uid "9C09BD5D-F14C-3F4F-7779-A88F7C4258CD";
createNode blendColors -n "StoneEncausticTilesPipeClay";
	rename -uid "1F39F859-8348-DE8C-DF95-8C829B48A034";
	setAttr ".c1" -type "float3" 0.97000003 0 0 ;
createNode plusMinusAverage -n "StoneEncausticTilesIntarsia";
	rename -uid "471167AE-7A4B-A04A-7E3F-88B6269817B8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneEncausticTilesIntarsia0";
	rename -uid "29E41935-264D-5E81-D0ED-6483D86BD4A5";
	setAttr ".i2" 0.57;
createNode multDL -n "StoneEncausticTilesIntarsia1";
	rename -uid "6956BCEC-5844-A78C-4023-369AA4DF751F";
	setAttr ".i2" 0.15;
createNode multDL -n "StoneEncausticTilesIntarsia2";
	rename -uid "5DC047C7-974B-A2AF-248F-A5B4B95A2CE4";
	setAttr ".i2" 0.2;
createNode multDL -n "StoneEncausticTilesIntarsia3";
	rename -uid "EB231988-AD4F-E007-A6EA-369AF8EBFE43";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneEncausticTilesPress";
	rename -uid "F813D1E0-6F43-CBCC-B649-568262E5A3BE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneEncausticTilesPress0";
	rename -uid "373C9C57-864D-47E5-741D-50A0E282F971";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneEncausticTilesPress1";
	rename -uid "BC2A3C1B-9943-7394-8BD4-4DAF41C380B6";
	setAttr ".i2" 0.07;
createNode multDL -n "StoneEncausticTilesPress2";
	rename -uid "0D6068A4-D54E-EF9B-EFE3-9287B5E3160E";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneEncausticTilesPress3";
	rename -uid "F5249B55-D14D-93F8-1477-2FAB380FD8D8";
	setAttr ".i2" 0.08;
createNode noise -n "StoneEncausticTilesFirePores";
	rename -uid "0C9CA66B-D64C-A9BD-7B1E-EC8AFDBBD857";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneEncausticTilesFirePoresScale";
	rename -uid "6F7AD761-B742-1515-30A9-969B9ACCDC40";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.78639221 0.26171875 ;
createNode noise -n "StoneEncausticTilesSlipDrag";
	rename -uid "964501BA-4D4F-82D6-88F1-2496F690B5EE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneEncausticTilesSlipDragScale";
	rename -uid "28D5B291-BE40-FDB4-DECD-008A10F1A733";
	setAttr ".re" -type "float2" 1 5 ;
	setAttr ".of" -type "float2" 0.37954712 0.52093506 ;
createNode blendColors -n "StoneEncausticTilesExposure";
	rename -uid "20A03EDB-104F-0903-2002-E498A72A6AAA";
createNode plusMinusAverage -n "StoneEncausticTilesBody";
	rename -uid "2A0401B2-B245-4E84-F1F2-9E8C8D46D2CF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneEncausticTilesBody0";
	rename -uid "83AA9E03-3249-34FF-A458-27BFDFAC83EC";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneEncausticTilesBody1";
	rename -uid "26753005-4749-40AF-DDF5-C284BA6EACAD";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneEncausticTilesBody2";
	rename -uid "03CACA38-9848-7A41-7955-58864BAE868A";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneEncausticTilesRelief";
	rename -uid "BB7CDB11-3C45-7016-A67B-49A3C5743C9C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneEncausticTilesRelief0";
	rename -uid "6F9FACB0-BD42-A2AE-EF68-D0A9488C66A4";
	setAttr ".i2" 0.931;
createNode multDL -n "StoneEncausticTilesRelief1";
	rename -uid "9E3C8B8B-7E49-FA82-0D64-E8ADB293B02A";
	setAttr ".i2" 0.069;
createNode plusMinusAverage -n "StoneEncausticTilesContact";
	rename -uid "60ED0B5D-C846-9676-DB69-ABBBC03C3E71";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneEncausticTilesContact0";
	rename -uid "69750B8D-3C46-D8AD-2E91-668CEBDDFB33";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneEncausticTilesContact1";
	rename -uid "19A3CFF0-3E4F-FB35-7CDB-97B6CFEF5545";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneEncausticTilesContact2";
	rename -uid "E4299D99-0F47-9C87-7FD3-D0A0C8235B34";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneEncausticTilesContact3";
	rename -uid "30D85D77-0143-5957-0D4B-1CA6BE82676A";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneEncausticTilesScatterRange";
	rename -uid "A711075D-114B-1504-8EA6-A1A9E143477C";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneEncausticTilesScatter";
	rename -uid "5B57C545-674F-3B33-4392-E698EE6D7DD6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.5869 0.5869 0.5869 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.41 0.41 0.41 ;
createNode clamp -n "StoneEncausticTilesLinearRange";
	rename -uid "827B3AE1-6544-3264-BADC-A6AF54515184";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneEncausticTilesPigment";
	rename -uid "9D97F5B1-0245-88A1-EC33-559796C1F08F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.056128491 0.015208514 0.012286488 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.23455058 0.035601314 0.022173885 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.65837485 0.41254261 0.1682694 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.8796224 0.68668532 0.33245152 ;
createNode bump2d -n "StoneEncausticTilesStrike";
	rename -uid "20ABF805-6E49-2E59-858E-D1AFF8C2A25F";
	setAttr ".bd" 0.14000000059604645;
createNode aiStandardSurface -n "StoneEncausticTiles";
	rename -uid "9966C63E-CF45-B955-5871-F2A0A0A46183";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15.24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 15.24 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.4 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 152.4 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.2 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.21 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.41 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.7 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Buff and ferric red clays\", \"family\": \"Kiln\", \"finish\": \"pressed\", \"key\": \"EncausticTiles\", \"method\": \"inlay\", \"name\": \"Encaustic tiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"43211d 853529 d4ac72 f1d89c\", \"profile\": {\"heightCm\": 15.24, \"inclusionMm\": 1.2, \"reliefMm\": 1.4, \"roughMax\": 0.7, \"roughMin\": 0.41, \"spacingMm\": 152.4, \"toothMm\": 0.21, \"widthCm\": 15.24}, \"source\": \"Encaustic tiles\", \"structure\": \"Inlaid quatrefoil enclosed by a double fillet\", \"substrate\": \"fired clay\", \"technique\": \"Fill the moulded recess with contrasting clay\", \"trade\": \"Kilns and tileworks\", \"uid\": \"fd54d1b2-781f-59ef-bf67-78cc0d756e72\", \"variant\": \"inlay/pressed\"}";
createNode shadingEngine -n "StoneEncausticTilesSG";
	rename -uid "A56640C1-4C4E-8CAC-9722-E1BF3235EC0B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "5DF50ABC-4B40-BC5F-4370-4A99B594729D";
createNode multiplyDivide -n "StoneEncausticTilesReading";
	rename -uid "DB45B3CE-BB4A-93D8-DC2B-C4ACF6495521";
	setAttr ".i1" -type "float3" 0.17307395 0.54230022 1 ;
createNode polyPlane -n "polyPlane1";
	rename -uid "98E40CE7-4046-43B1-B626-02BF6D3BE058";
	setAttr ".w" 15.24;
	setAttr ".h" 15.24;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneSaltGlazedStonewareBisque";
	rename -uid "DAA8659B-E242-8953-969B-639AF713A925";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 34;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedStonewareBisqueScale";
	rename -uid "D2A3ED61-114E-59F6-4192-53A0C1558AA7";
	setAttr ".of" -type "float2" 0.37333679 0.50602722 ;
createNode noise -n "StoneSaltGlazedStonewareFlux";
	rename -uid "774E40BF-4B48-7F39-69F9-43A39D8609BB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 57;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSaltGlazedStonewareFluxScale";
	rename -uid "F477682B-8641-CA0A-D548-AE8DBD8492DB";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.38934326 0.24697876 ;
createNode ramp -n "StoneSaltGlazedStonewareWheel";
	rename -uid "D6F3AD5C-F94A-470C-2DBA-8CA1BBDCD0B2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.61000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
createNode place2dTexture -n "StoneSaltGlazedStonewareWheelScale";
	rename -uid "927A9CC7-E248-60A6-BAE2-B4B510A74F29";
	setAttr ".re" -type "float2" 1 12 ;
createNode multDL -n "StoneSaltGlazedStonewareWheelSwell";
	rename -uid "C2223F51-9649-1799-0746-AAA0E243E3B7";
	setAttr ".i2" 0.11;
createNode noise -n "StoneSaltGlazedStonewareBrownSlip";
	rename -uid "958A59E6-BC49-9E06-5599-7A8E3EB3E129";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedStonewareBrownSlipScale";
	rename -uid "148E099D-6948-BA3F-6EB1-558E6B96AF6F";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.43229675 0.46551514 ;
createNode clamp -n "StoneSaltGlazedStonewareShoulderRange";
	rename -uid "2784EFDB-A947-676F-B0BB-E8BF772DB422";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSaltGlazedStonewareShoulder";
	rename -uid "042044FD-7A4D-86AF-8365-79865E23CDB1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[3].ep" 0.93999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
createNode plusMinusAverage -n "StoneSaltGlazedStonewareDip";
	rename -uid "70622950-C648-547C-251D-75BFE000FF83";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSaltGlazedStonewareDip0";
	rename -uid "0EEA7E6E-4A4E-9F87-0A4D-67A0E620090B";
	setAttr ".i2" 0.59;
createNode multDL -n "StoneSaltGlazedStonewareDip1";
	rename -uid "5604FB5F-E24E-2A30-F3A8-F788C09634D2";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSaltGlazedStonewareDip2";
	rename -uid "0C102AE9-634C-73CE-7B68-E9A19E3F9C14";
	setAttr ".i2" 0.15;
createNode multDL -n "StoneSaltGlazedStonewareDip3";
	rename -uid "09A01FC4-474C-7F30-1169-2EB933519F34";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneSaltGlazedStonewareOrangePeel";
	rename -uid "16E5C054-9A4E-FB25-B5AC-B6987E642DCF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSaltGlazedStonewareOrangePeel0";
	rename -uid "72FCD4F8-D040-F215-A416-3F82D076FEAC";
	setAttr ".i2" 0.5;
createNode multDL -n "StoneSaltGlazedStonewareOrangePeel1";
	rename -uid "F40429A4-EA4C-D9BF-E4C6-1F91645C5ED0";
	setAttr ".i2" 0.16;
createNode multDL -n "StoneSaltGlazedStonewareOrangePeel2";
	rename -uid "FB57DEA7-B547-4531-6354-8787A662225D";
	setAttr ".i2" 0.34;
createNode noise -n "StoneSaltGlazedStonewareFirePores";
	rename -uid "F7FA6FD4-E14A-F75A-7BAE-32AF696FDA75";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSaltGlazedStonewareFirePoresScale";
	rename -uid "1AE31B1D-B940-70CD-B759-5BB8AE4C11CA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.61508179 0.76925659 ;
createNode noise -n "StoneSaltGlazedStonewareSlipDrag";
	rename -uid "7E4F689F-1E40-2422-6B7D-41A10072B583";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedStonewareSlipDragScale";
	rename -uid "53A71557-1440-F702-6FAD-788D0BDA8A64";
	setAttr ".re" -type "float2" 1 5 ;
	setAttr ".of" -type "float2" 0.58097839 0.389328 ;
createNode blendColors -n "StoneSaltGlazedStonewareExposure";
	rename -uid "CB14E5B1-0F48-10C7-D7E6-F69EF984A15F";
createNode plusMinusAverage -n "StoneSaltGlazedStonewareBody";
	rename -uid "03286B91-9D49-0CD8-1D6F-1A9F50746584";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSaltGlazedStonewareBody0";
	rename -uid "0AABE2F0-0A40-93B4-EC59-59A2C4DCB74B";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneSaltGlazedStonewareBody1";
	rename -uid "93246C68-724A-DD22-76EC-E9BF064B7AA9";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneSaltGlazedStonewareBody2";
	rename -uid "A9D246A2-294A-83BA-0E52-D58E051A8F81";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneSaltGlazedStonewareRelief";
	rename -uid "CB3899D5-9648-16B2-B3B1-83A69FBE88F6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSaltGlazedStonewareRelief0";
	rename -uid "F6B48250-004C-683E-3C54-4BA8D6AB227E";
	setAttr ".i2" 0.9158536585365854;
createNode multDL -n "StoneSaltGlazedStonewareRelief1";
	rename -uid "9A1059B8-6F46-123C-7E22-F18D3C479DF4";
	setAttr ".i2" 0.084146341463414639;
createNode plusMinusAverage -n "StoneSaltGlazedStonewareContact";
	rename -uid "A998B255-6542-BA34-2DDA-C590BB5DC3E9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSaltGlazedStonewareContact0";
	rename -uid "4459096A-0D46-E910-2F66-EC8A62F79B7C";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneSaltGlazedStonewareContact1";
	rename -uid "BB66EA45-AB42-AFEF-1D06-CD932C214516";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneSaltGlazedStonewareContact2";
	rename -uid "84AE6C46-5C41-6D18-956F-61B513DF9D6D";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSaltGlazedStonewareContact3";
	rename -uid "4AC74EAF-9543-7A29-10AB-C3A188A5B8CD";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneSaltGlazedStonewareScatterRange";
	rename -uid "CB7C3D1B-3A46-D16F-4D58-CF8BC8A118B7";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSaltGlazedStonewareScatter";
	rename -uid "631AF20B-1D47-B6B7-14DC-9183BF674D5E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.31299999 0.31299999 0.31299999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
createNode clamp -n "StoneSaltGlazedStonewareLinearRange";
	rename -uid "F6205C03-DB4C-FFEF-B503-1EBD59A84D6E";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSaltGlazedStonewarePigment";
	rename -uid "EE4F79DF-6D43-42D4-84FD-2B9A7EEAD12B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.036889449 0.012286488 0.0069954102 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.17788842 0.052860647 0.019382361 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.39675522 0.18447499 0.05780543 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.81484658 0.46207699 0.19806932 ;
createNode bump2d -n "StoneSaltGlazedStonewareStrike";
	rename -uid "AE7E51BC-2441-9E5A-0593-F8B8F86138BA";
	setAttr ".bd" 0.082000002264976501;
createNode aiStandardSurface -n "StoneSaltGlazedStoneware";
	rename -uid "02E66163-264E-3F72-9EDB-9DA29EE3CD51";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 10 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.82 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 8.2 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.88 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.15 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.43 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Iron flecked vitrified body and sodium glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"SaltGlazedStoneware\", \"method\": \"peel\", \"name\": \"Salt-glazed stoneware\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"361d14 754126 a97744 e9b57b\", \"profile\": {\"heightCm\": 10.0, \"inclusionMm\": 0.88, \"reliefMm\": 0.82, \"roughMax\": 0.43, \"roughMin\": 0.13, \"spacingMm\": 8.2, \"toothMm\": 0.15, \"widthCm\": 12.0}, \"source\": \"Salt-glazed stoneware\", \"structure\": \"Small rounded orange peel over a thrown body\", \"substrate\": \"fired clay\", \"technique\": \"Throw close rings and salt fire\", \"trade\": \"Kilns and tileworks\", \"uid\": \"a7950cab-d911-58cc-8b41-96db26462591\", \"variant\": \"peel/glaze\"}";
createNode shadingEngine -n "StoneSaltGlazedStonewareSG";
	rename -uid "2473BF58-BF46-2664-ACFE-4099574B6D48";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "73B4DFA6-4A41-2727-4121-F796D5FB1900";
createNode multiplyDivide -n "StoneSaltGlazedStonewareReading";
	rename -uid "467C1B39-A04C-6039-54DF-B5B2C10DBF41";
	setAttr ".i1" -type "float3" 0.21099219 0.406091 1 ;
createNode polyPlane -n "polyPlane2";
	rename -uid "90BE2217-F44F-4995-3AC7-69BD3CD921D6";
	setAttr ".w" 12;
	setAttr ".h" 10;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneRubbedRedBrickBisque";
	rename -uid "46C5536A-194A-EC8C-0A65-8C93334B96CB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 20;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRubbedRedBrickBisqueScale";
	rename -uid "293A5A2F-DD4E-AD24-5AAE-77A00C3C608A";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.10397339 0.76727295 ;
createNode noise -n "StoneRubbedRedBrickFlux";
	rename -uid "3AFA2648-474D-0A03-2CFF-FCB31281011E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 50;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneRubbedRedBrickFluxScale";
	rename -uid "54E60284-7540-D2E5-1E99-44AA3D24C080";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 2 ;
	setAttr ".of" -type "float2" 0.53927612 0.99414062 ;
createNode ramp -n "StoneRubbedRedBrickArris";
	rename -uid "361E97F1-4E41-33B8-36F0-78A1A6F90515";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.97619998455047607;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.98600000143051147;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.9948199987411499;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneRubbedRedBrickArrisScale";
	rename -uid "8B726E81-4844-3401-6CF1-44AF56FEC868";
createNode noise -n "StoneRubbedRedBrickSanding";
	rename -uid "C0455FD8-344A-1B39-5617-EEB9AB1F5EEA";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 50;
	setAttr ".d" 0.5899999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneRubbedRedBrickSandingScale";
	rename -uid "2478AD52-A04D-0289-F8DD-24A97536BC3B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.66981506 0.1958313 ;
createNode noise -n "StoneRubbedRedBrickRub";
	rename -uid "34BAE72B-3F42-354D-DAC3-7B96C326CF12";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 20;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRubbedRedBrickRubScale";
	rename -uid "69508444-0F4B-8D79-3E28-0882F8D4B395";
	setAttr ".re" -type "float2" 1 4 ;
	setAttr ".of" -type "float2" 0.18635559 0.34385681 ;
createNode plusMinusAverage -n "StoneRubbedRedBrickRubbing";
	rename -uid "97FEAFFB-2A44-16FA-8122-BBBD528C83F5";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneRubbedRedBrickRubbing0";
	rename -uid "0945EBF9-3D4E-65C2-C71A-0892BF003E93";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneRubbedRedBrickRubbing1";
	rename -uid "DEB44A05-A44A-0127-D404-5B83AD9D47B7";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneRubbedRedBrickFiring";
	rename -uid "B0E601FE-E542-4A27-185B-ABB3846585EB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRubbedRedBrickFiring0";
	rename -uid "7E548EDE-944C-4015-FE26-DDA3A12A4151";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneRubbedRedBrickFiring1";
	rename -uid "F21AB82F-4349-D1F2-636E-E481102E46B0";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneRubbedRedBrickFiring2";
	rename -uid "290925C5-E040-1624-BD8D-8DA23D13A1C6";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneRubbedRedBrickClayFace";
	rename -uid "74A97877-E042-D501-CC1E-C3B9E25CAD90";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRubbedRedBrickClayFace0";
	rename -uid "C72F08F7-904F-2D3B-6F8E-F38E302D2F26";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneRubbedRedBrickClayFace1";
	rename -uid "41F09FCD-8240-20A1-1488-36AD6751F266";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneRubbedRedBrickClayFace2";
	rename -uid "D6517073-2345-01D3-99DD-73BEA3D87FAC";
	setAttr ".i2" 0.42000000000000004;
createNode noise -n "StoneRubbedRedBrickFirePores";
	rename -uid "A1227E39-6A41-A211-9913-EE8C72B1E82B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneRubbedRedBrickFirePoresScale";
	rename -uid "6916623C-8542-D366-3118-C58CCBEE3AE5";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 12 4 ;
	setAttr ".of" -type "float2" 0.76164246 0.49740601 ;
createNode noise -n "StoneRubbedRedBrickSlipDrag";
	rename -uid "CB9F1608-1C49-1D38-E7B9-39893ABD60C8";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRubbedRedBrickSlipDragScale";
	rename -uid "C2609E78-0A4F-A924-859E-B8A36BA4A40F";
	setAttr ".re" -type "float2" 3 3 ;
	setAttr ".of" -type "float2" 0.10177612 0.81523132 ;
createNode blendColors -n "StoneRubbedRedBrickExposure";
	rename -uid "2BD693B7-BD4A-4F0B-644C-5F9A58695260";
createNode plusMinusAverage -n "StoneRubbedRedBrickBody";
	rename -uid "FD1CDA03-7246-878C-4985-94960273AF3B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRubbedRedBrickBody0";
	rename -uid "BB11A185-D841-5410-660D-55A569A0FC01";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneRubbedRedBrickBody1";
	rename -uid "41D739BE-1A40-A7BE-FA10-64A856388A17";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneRubbedRedBrickBody2";
	rename -uid "D1F4E089-E74B-962B-EA82-0A905EC39E70";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneRubbedRedBrickRelief";
	rename -uid "3DEC3695-624B-A43A-7974-B78F20C74EDA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneRubbedRedBrickRelief0";
	rename -uid "7CE89977-6048-9A10-FE2D-579663BEEC42";
	setAttr ".i2" 0.93148936170212759;
createNode multDL -n "StoneRubbedRedBrickRelief1";
	rename -uid "993128B7-B84C-9FBD-19A4-3087AA31CB24";
	setAttr ".i2" 0.068510638297872364;
createNode plusMinusAverage -n "StoneRubbedRedBrickContact";
	rename -uid "B58F3DA8-7248-FD6B-CB9F-C8B7F5BC3A2D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneRubbedRedBrickContact0";
	rename -uid "4241DC88-E349-AD3A-6140-F996D2B35BB1";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneRubbedRedBrickContact1";
	rename -uid "BCD389B9-B149-7136-C9CF-E189222DDAF5";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneRubbedRedBrickContact2";
	rename -uid "1DF32454-2B4A-1483-53E2-959B590C672A";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneRubbedRedBrickContact3";
	rename -uid "F9A592D4-0F44-5F2A-CF05-7AB6BE5F846A";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneRubbedRedBrickScatterRange";
	rename -uid "F7B2279B-514C-9A1B-54C3-279F9C79B1CC";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneRubbedRedBrickScatter";
	rename -uid "A2E2E301-D541-02E1-AFCE-D3AE632811AF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.67079997 0.67079997 0.67079997 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode clamp -n "StoneRubbedRedBrickLinearRange";
	rename -uid "B1DB8228-C745-DC7F-2DC6-D398CD5D7403";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneRubbedRedBrickPigment";
	rename -uid "B5DCDE61-9D4D-3FAA-4AFA-E3898D381C2F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.11953843 0.020288562 0.012983033 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.27889428 0.042311411 0.02121901 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.45641103 0.086500458 0.038204372 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.66538727 0.18782078 0.070360094 ;
createNode bump2d -n "StoneRubbedRedBrickStrike";
	rename -uid "B5C0912E-3949-D5B5-6539-8D9FF0DD6087";
	setAttr ".bd" 0.093999996781349182;
createNode aiStandardSurface -n "StoneRubbedRedBrick";
	rename -uid "A3D8E5DB-7246-9302-2D33-D5AF7A16C716";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 22.86 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 6.67 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.94 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.66 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.5 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.78 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Fine ferruginous brickearth\", \"family\": \"Kiln\", \"finish\": \"rubbed\", \"key\": \"RubbedRedBrick\", \"method\": \"rubber\", \"name\": \"Rubbed red brick\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"61271e 903a28 b45337 d5784b\", \"profile\": {\"heightCm\": 6.67, \"inclusionMm\": 0.66, \"reliefMm\": 0.94, \"roughMax\": 0.78, \"roughMin\": 0.5, \"spacingMm\": 13.0, \"toothMm\": 0.14, \"widthCm\": 22.86}, \"source\": \"Rubbed red brick\", \"structure\": \"Soft red face with straight fine rubbing marks and sharp margins\", \"substrate\": \"fired clay\", \"technique\": \"Rub to a tight gauged bed\", \"trade\": \"Kilns and tileworks\", \"uid\": \"b6b08b71-4026-5cbe-9ac2-667726515224\", \"variant\": \"rubber/rubbed\"}";
createNode shadingEngine -n "StoneRubbedRedBrickSG";
	rename -uid "30CE73FA-F74F-6352-13BE-0CBB11D165AB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "7DC6DE50-BB4D-6043-C764-55AA3311EB5F";
createNode multiplyDivide -n "StoneRubbedRedBrickReading";
	rename -uid "91023651-A840-A844-9719-65A70413575C";
	setAttr ".i1" -type "float3" 0.34715495 0.73515636 1 ;
createNode polyPlane -n "polyPlane3";
	rename -uid "314D2F36-C247-874B-6878-A4A663B5514C";
	setAttr ".w" 22.86;
	setAttr ".h" 6.67;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneCreamGaultBrickBisque";
	rename -uid "F70342C3-4E40-BD01-FEBC-BB899B36A344";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 9;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCreamGaultBrickBisqueScale";
	rename -uid "A205DECA-0240-BE92-6E5A-1391C222B7D3";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.77684021 0.77941895 ;
createNode noise -n "StoneCreamGaultBrickFlux";
	rename -uid "5FF4FE24-1A42-F600-7832-AF9F4BD2F443";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 17;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCreamGaultBrickFluxScale";
	rename -uid "BEC0E046-7848-4033-1E41-F6B141F4459D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 2 ;
	setAttr ".of" -type "float2" 0.24507141 0.65696716 ;
createNode ramp -n "StoneCreamGaultBrickArris";
	rename -uid "674ED781-F94E-97CF-9B23-D98640A602FC";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.9473000168800354;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.96899998188018799;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.98852998018264771;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneCreamGaultBrickArrisScale";
	rename -uid "E3EBD391-5F4D-2DAB-262B-AEA8CA8EE3AA";
createNode noise -n "StoneCreamGaultBrickSanding";
	rename -uid "B13EB9EE-2143-F484-3625-EF90633355C3";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 17;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCreamGaultBrickSandingScale";
	rename -uid "FC6ABF9B-A84C-8458-17C7-75983CC750E0";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.24467468 0.20303345 ;
createNode noise -n "StoneCreamGaultBrickStockFold";
	rename -uid "504F7B95-7C4D-F35B-627F-39A48E1FD1AA";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCreamGaultBrickStockFoldScale";
	rename -uid "4466F89E-C14E-0BB1-BDA4-F1A7824B8881";
	setAttr ".of" -type "float2" 0.82476807 0.095596313 ;
createNode plusMinusAverage -n "StoneCreamGaultBrickMouldStrike";
	rename -uid "E451E700-C241-4718-F978-9F99D4D35DAF";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCreamGaultBrickMouldStrike0";
	rename -uid "0AD6F0F8-2742-6782-4C55-8DA41CEC594A";
	setAttr ".i2" 0.61;
createNode multDL -n "StoneCreamGaultBrickMouldStrike1";
	rename -uid "DB77DA85-9446-9FB9-AE0E-A8A328F9D359";
	setAttr ".i2" 0.39;
createNode plusMinusAverage -n "StoneCreamGaultBrickFiring";
	rename -uid "7993B542-9743-F1D9-4EA6-FCA9DCC1F717";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamGaultBrickFiring0";
	rename -uid "B64C7FF4-8544-B41A-1999-EC977E557F77";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneCreamGaultBrickFiring1";
	rename -uid "41E2EAB7-6A4D-B824-E0C5-889F68770732";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneCreamGaultBrickFiring2";
	rename -uid "DB6CCE13-C14B-DF89-7E1D-69A4431DEE39";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneCreamGaultBrickClayFace";
	rename -uid "A82822D3-4645-D12C-8187-95AF5317C79C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamGaultBrickClayFace0";
	rename -uid "20A4924D-9041-C396-17B1-50B35494967E";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneCreamGaultBrickClayFace1";
	rename -uid "023C7D2B-4C4D-96EA-B479-BFA3DCC042A9";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneCreamGaultBrickClayFace2";
	rename -uid "B79FFF70-B647-6DDA-BC7B-FE8813C805E4";
	setAttr ".i2" 0.42000000000000004;
createNode noise -n "StoneCreamGaultBrickFirePores";
	rename -uid "60905DBE-7144-0F6D-23A7-19AE510E6312";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCreamGaultBrickFirePoresScale";
	rename -uid "ABB53B84-1B45-B474-E497-689CE684093B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 4 ;
	setAttr ".of" -type "float2" 0.5370636 0.519104 ;
createNode noise -n "StoneCreamGaultBrickSlipDrag";
	rename -uid "175AD4C9-2541-C85B-F75B-8CBE3C60F87E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCreamGaultBrickSlipDragScale";
	rename -uid "A81DE0BB-D447-754B-DCAF-A899DEDA82CD";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.97389221 0.71368408 ;
createNode blendColors -n "StoneCreamGaultBrickExposure";
	rename -uid "734B3D6B-E349-8834-2C8C-22B307AA3E62";
createNode plusMinusAverage -n "StoneCreamGaultBrickBody";
	rename -uid "D71A9D10-424D-D037-810D-E29C8E6A35B2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamGaultBrickBody0";
	rename -uid "CF946A57-7540-6CE0-15A9-EB9DE48E71B3";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneCreamGaultBrickBody1";
	rename -uid "F2F0C9B4-7649-A3F8-F17D-23B8ACF09454";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneCreamGaultBrickBody2";
	rename -uid "A2AD9F52-C54D-94AF-FF60-6086FDE4465B";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneCreamGaultBrickRelief";
	rename -uid "EE2E5F3C-D546-F96F-92DA-2D960143F4D3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCreamGaultBrickRelief0";
	rename -uid "F0D27240-5640-03C8-F273-35B3CF72B9B2";
	setAttr ".i2" 0.958;
createNode multDL -n "StoneCreamGaultBrickRelief1";
	rename -uid "18F582A6-CE45-8494-3203-948B80E45CAD";
	setAttr ".i2" 0.042;
createNode plusMinusAverage -n "StoneCreamGaultBrickContact";
	rename -uid "8FAB1FCC-A445-87CB-6CBB-1A873F28BC5C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCreamGaultBrickContact0";
	rename -uid "4581D154-D848-A9CB-2115-CA8EF5D7A314";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneCreamGaultBrickContact1";
	rename -uid "87F97107-9D44-FF11-13CD-6188D874FDEE";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneCreamGaultBrickContact2";
	rename -uid "5C8FFE51-7940-C03D-A3A9-1C81C751B171";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCreamGaultBrickContact3";
	rename -uid "50B3E5E2-8F47-9DF4-F559-CA8350A0F36E";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneCreamGaultBrickScatterRange";
	rename -uid "868A6A87-784F-D0CD-AC8B-02B677B1EDB9";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCreamGaultBrickScatter";
	rename -uid "A48B7DAF-E94D-EA71-7EF2-EF897045D6D7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.72689998 0.72689998 0.72689998 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode clamp -n "StoneCreamGaultBrickLinearRange";
	rename -uid "C029ED2C-D44E-4328-E958-DCADC4AA7FD1";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCreamGaultBrickPigment";
	rename -uid "245662EE-9C48-FBBF-C1D9-C1A5924739F7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.15292615 0.086500458 0.048171826 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.3712377 0.23455058 0.099898726 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.56471151 0.42326766 0.2158605 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.76052451 0.64447969 0.3712377 ;
createNode bump2d -n "StoneCreamGaultBrickStrike";
	rename -uid "0D1BCD90-5A47-FFEF-DFB3-B2BE4E6AE306";
	setAttr ".bd" 0.23000000417232513;
createNode aiStandardSurface -n "StoneCreamGaultBrick";
	rename -uid "E88645E5-BE4F-5003-C6E9-08A358E1F897";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 22.5 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 7.3 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.3 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.1 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.21 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.55 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.84 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Pale calcareous brick clay\", \"family\": \"Kiln\", \"finish\": \"sandstock\", \"key\": \"CreamGaultBrick\", \"method\": \"gault\", \"name\": \"Cream gault brick\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"6d533e a48559 c6ae80 e2d2a4\", \"profile\": {\"heightCm\": 7.3, \"inclusionMm\": 2.1, \"reliefMm\": 2.3, \"roughMax\": 0.84, \"roughMin\": 0.55, \"spacingMm\": 32.0, \"toothMm\": 0.21, \"widthCm\": 22.5}, \"source\": \"Cream gault brick\", \"structure\": \"Buff flecked stock with folded pressure creases\", \"substrate\": \"fired clay\", \"technique\": \"Sand a timber mould and strike level\", \"trade\": \"Kilns and tileworks\", \"uid\": \"968f2f77-6580-5115-870f-e89d782ecf1e\", \"variant\": \"gault/sandstock\"}";
createNode shadingEngine -n "StoneCreamGaultBrickSG";
	rename -uid "DD640F85-E949-6608-13FF-EF91176CABDD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "FD283B54-9945-E74C-D556-34A8CB3D616C";
createNode multiplyDivide -n "StoneCreamGaultBrickReading";
	rename -uid "04C7E894-3149-52D1-A440-469DD2D0740B";
	setAttr ".i1" -type "float3" 0.30543149 0.70789856 1 ;
createNode polyPlane -n "polyPlane4";
	rename -uid "BD76CD12-3848-A424-C153-83A7C2A9AB22";
	setAttr ".w" 22.5;
	setAttr ".h" 7.3;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneBlueStableBrickBisque";
	rename -uid "FBA50638-0045-37BD-A076-BAAB5927C4C5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBlueStableBrickBisqueScale";
	rename -uid "07DCA9F4-0346-BF1B-CBA8-C6AC4407FB4F";
	setAttr ".of" -type "float2" 0.033721924 0.80903625 ;
createNode noise -n "StoneBlueStableBrickFlux";
	rename -uid "CF8A22F7-F349-A87A-981A-A8B9AED94A80";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 44;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBlueStableBrickFluxScale";
	rename -uid "3C5286C6-2B4C-0A61-1880-37A4AA1C0AAF";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.10302734 0.22584534 ;
createNode ramp -n "StoneBlueStableBrickArris";
	rename -uid "6FE00FA5-BC4F-B679-16B8-E0B784ADA886";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.9473000168800354;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.96899998188018799;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.98852998018264771;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneBlueStableBrickArrisScale";
	rename -uid "34F3875C-934D-F4FA-5EAA-9BAF898FC472";
createNode noise -n "StoneBlueStableBrickSanding";
	rename -uid "BDB0622F-7644-387C-9774-149B91D45199";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 44;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBlueStableBrickSandingScale";
	rename -uid "DA121D01-C046-E163-8B17-199B3FD855C6";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.65203857 0.11434937 ;
createNode ramp -n "StoneBlueStableBrickGrip";
	rename -uid "B6A5BB32-0741-F36D-D30C-DB8B55BF87A8";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.75180000066757202;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.85399997234344482;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.9459800124168396;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneBlueStableBrickGripScale";
	rename -uid "1EC9BD69-3745-53F0-443F-D6B0E364E449";
	setAttr ".re" -type "float2" 4 2 ;
createNode multiplyDivide -n "StoneBlueStableBrickTread";
	rename -uid "7DAD8BAD-9445-C91A-52D8-11BDC180DC4E";
createNode plusMinusAverage -n "StoneBlueStableBrickFiring";
	rename -uid "BE078F6D-8D4D-F00B-B895-AB9A3395838D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueStableBrickFiring0";
	rename -uid "2953FBE8-6C41-B274-6BC7-449D71E88A34";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneBlueStableBrickFiring1";
	rename -uid "F6545E0F-1140-6524-BBEA-B6A9AF24F526";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneBlueStableBrickFiring2";
	rename -uid "A77A4CD5-DB4D-9D10-321E-FBA1D7B0D233";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneBlueStableBrickClayFace";
	rename -uid "AA210211-EE4E-6B10-0733-FB885FE7F154";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueStableBrickClayFace0";
	rename -uid "B445D8CB-984B-5EA2-2432-9F91EA9742BB";
	setAttr ".i2" 0.69;
createNode multDL -n "StoneBlueStableBrickClayFace1";
	rename -uid "61861F29-0342-1549-9B39-99888BD36344";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneBlueStableBrickClayFace2";
	rename -uid "006A22AA-4C46-FCB4-B810-6292B1359836";
	setAttr ".i2" 0.19000000000000006;
createNode noise -n "StoneBlueStableBrickFirePores";
	rename -uid "F6BF954E-C844-24D3-8AAA-03A1ED2333FE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBlueStableBrickFirePoresScale";
	rename -uid "BA81F179-5447-364E-B93D-2F9C4AAB5309";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 0.9355011 0.053970337 ;
createNode noise -n "StoneBlueStableBrickSlipDrag";
	rename -uid "6448DDB2-B94B-5DFF-0BE3-2A947EE3DF99";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBlueStableBrickSlipDragScale";
	rename -uid "E3CEE7F0-3D4B-46A2-D280-9AB3175BBD0F";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.10070801 0.31629944 ;
createNode blendColors -n "StoneBlueStableBrickExposure";
	rename -uid "BDE9B7D8-894A-1A21-1722-07898FFA962B";
createNode plusMinusAverage -n "StoneBlueStableBrickBody";
	rename -uid "161D53C7-A648-5E84-51EF-F9A792F1F26F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueStableBrickBody0";
	rename -uid "E6CF921B-1340-066B-BB84-DF8AD3A1FC62";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneBlueStableBrickBody1";
	rename -uid "6F0E5867-8B48-0CD0-00D8-D8A47723AD42";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneBlueStableBrickBody2";
	rename -uid "863804D0-434B-CAE7-FF2B-7C8CE7A3F585";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneBlueStableBrickRelief";
	rename -uid "29624484-4145-FECF-6578-7F8D3E7CCC61";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBlueStableBrickRelief0";
	rename -uid "6C8AE8B2-C649-625B-25A4-F1AFF6FDB462";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneBlueStableBrickRelief1";
	rename -uid "98C43523-DC4B-DD16-F921-CCB77B0FB7B9";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneBlueStableBrickContact";
	rename -uid "0EFA4CD5-4C40-119E-BBB6-DFA6E71930EE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBlueStableBrickContact0";
	rename -uid "0BDDA88B-E44B-264B-70D0-81A21ADC20A8";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBlueStableBrickContact1";
	rename -uid "F3B38CB8-B049-E66B-EA28-60ADCF5783BB";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneBlueStableBrickContact2";
	rename -uid "FCEC42DE-C04B-5EEF-B767-EF9821AC383E";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBlueStableBrickContact3";
	rename -uid "B3680A2F-624A-5AA6-3CEF-7EB382E8EE9B";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneBlueStableBrickScatterRange";
	rename -uid "E968AA0B-0C4D-ADB6-D44B-1998437E7A44";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBlueStableBrickScatter";
	rename -uid "499E9492-4347-2DD0-1A0F-CE83099354BA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.54909998 0.54909998 0.54909998 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
createNode clamp -n "StoneBlueStableBrickLinearRange";
	rename -uid "5B0BC6C0-004D-79B5-DBB5-C598BDE634C3";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBlueStableBrickPigment";
	rename -uid "6C0FC5BD-8E47-6FFE-7B94-97889430D512";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0097212177 0.0074990322 0.015208514 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.02121901 0.019382361 0.031896032 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.049706567 0.052860647 0.076185383 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.13286832 0.13013647 0.16513219 ;
createNode bump2d -n "StoneBlueStableBrickStrike";
	rename -uid "087A7A38-644A-2532-F055-25AD127D476F";
	setAttr ".bd" 0.60000002384185791;
createNode aiStandardSurface -n "StoneBlueStableBrick";
	rename -uid "1525AFF8-EB45-B5EE-386A-638CE9DE7AA4";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 11.5 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 57.5 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.3 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.26 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.36 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.67 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Hard fired blue engineering clay\", \"family\": \"Kiln\", \"finish\": \"pressed\", \"key\": \"BlueStableBrick\", \"method\": \"stable\", \"name\": \"Blue stable brick\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"191521 282632 3f414e 666571\", \"profile\": {\"heightCm\": 11.5, \"inclusionMm\": 1.3, \"reliefMm\": 6.0, \"roughMax\": 0.67, \"roughMin\": 0.36, \"spacingMm\": 57.5, \"toothMm\": 0.26, \"widthCm\": 23.0}, \"source\": \"Blue stable brick\", \"structure\": \"Raised rectangular grips with radiused cheeks and deep gutters\", \"substrate\": \"fired clay\", \"technique\": \"Press the tread before firing\", \"trade\": \"Kilns and tileworks\", \"uid\": \"eebf1b8c-aef7-57cb-9355-b2b205a4ac9c\", \"variant\": \"stable/pressed\"}";
createNode shadingEngine -n "StoneBlueStableBrickSG";
	rename -uid "CD1AE58B-7143-0D87-148B-34A96AF4662A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "54A826B5-B94E-F0AC-5ACA-7382FDA8511E";
createNode multiplyDivide -n "StoneBlueStableBrickReading";
	rename -uid "53BE1D90-4548-3D63-9705-03B3BD84C0D9";
	setAttr ".i1" -type "float3" 0.1680157 0.53931314 1 ;
createNode polyPlane -n "polyPlane5";
	rename -uid "A94DC4BB-4C43-0EBC-8673-839A778967C2";
	setAttr ".w" 23;
	setAttr ".h" 11.5;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneSaltGlazedSewerPipeBisque";
	rename -uid "9DDE942A-E64F-489C-BCB2-66A1606DCFAB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 21;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeBisqueScale";
	rename -uid "37212F24-B241-2ACD-E9A2-95BA54914E3E";
	setAttr ".of" -type "float2" 0.61390686 0.2444458 ;
createNode noise -n "StoneSaltGlazedSewerPipeFlux";
	rename -uid "5ED1F0ED-A240-311B-FD31-F5856F6A1B9F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 84;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeFluxScale";
	rename -uid "EB379892-E64D-C876-7F02-8EBFA4583041";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.7875061 0.14848328 ;
createNode noise -n "StoneSaltGlazedSewerPipeDraw";
	rename -uid "DC501058-184E-4045-E377-3EA8562B229F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 11;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeDrawScale";
	rename -uid "DBD778E0-EF44-D4B6-3986-12B362491259";
	setAttr ".re" -type "float2" 1 7 ;
	setAttr ".of" -type "float2" 0.27220154 0.14311218 ;
createNode ramp -n "StoneSaltGlazedSewerPipeRoll";
	rename -uid "12A72D65-3D45-0A61-97B0-8DBC7F766A08";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeRollScale";
	rename -uid "09D31536-9045-35C1-DA64-1D8D5AF08680";
	setAttr ".re" -type "float2" 1 7 ;
createNode multDL -n "StoneSaltGlazedSewerPipeRollSwell";
	rename -uid "E12F168F-944D-2A5F-3DD9-758E8B77DF48";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeSurface";
	rename -uid "1473B818-9C41-936E-07AB-AE9DA2BDF137";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeSurface0";
	rename -uid "E974D961-7848-762F-C8A8-779ED2D76CE1";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneSaltGlazedSewerPipeSurface1";
	rename -uid "999E7C89-AB45-2D29-15D9-3DB8A4FEE51D";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeKilnSkin";
	rename -uid "1769BE5D-414E-8D6F-A703-46B3BE9D288D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeKilnSkin0";
	rename -uid "F59953D8-5B43-606D-3E97-0E9C50A9604C";
	setAttr ".i2" 0.61;
createNode multDL -n "StoneSaltGlazedSewerPipeKilnSkin1";
	rename -uid "482DA1E6-6848-D903-9298-0E85DE13B93E";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneSaltGlazedSewerPipeKilnSkin2";
	rename -uid "2A048855-7648-05BA-0C62-0196F4EDF8D1";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeContour";
	rename -uid "5EDF0EDD-1B45-02A3-EFB4-23A87D668478";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeContour0";
	rename -uid "B8F6242F-2249-1A8A-1CB8-638918B0F6AD";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneSaltGlazedSewerPipeContour1";
	rename -uid "EB23C9E2-3E4B-D4B0-E703-A09BA996798F";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneSaltGlazedSewerPipeContour2";
	rename -uid "CFFCE3F3-5D45-400D-FB73-18A2B24AFA0B";
	setAttr ".i2" 0.19;
createNode noise -n "StoneSaltGlazedSewerPipeFirePores";
	rename -uid "7C8F7635-E048-A842-82D7-E8A55BF390CE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeFirePoresScale";
	rename -uid "06796106-0742-54B1-C21D-B39FA2803D52";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 8 ;
	setAttr ".of" -type "float2" 0.36801147 0.47221375 ;
createNode noise -n "StoneSaltGlazedSewerPipeSlipDrag";
	rename -uid "7E5FE347-5B4D-635B-A9AF-5C92CE60AD92";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSaltGlazedSewerPipeSlipDragScale";
	rename -uid "6B3B11BD-9D4C-3BBF-4452-75AEE8B38B9A";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.80484009 0.034835815 ;
createNode blendColors -n "StoneSaltGlazedSewerPipeExposure";
	rename -uid "2553A680-AC42-43B9-56EA-889D69E5894D";
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeBody";
	rename -uid "5712AE2B-9D49-5427-D8AA-1BA9B54010ED";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeBody0";
	rename -uid "49FA79AC-B84F-EF84-8F04-1597B3D675CA";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneSaltGlazedSewerPipeBody1";
	rename -uid "0EAFF109-E94E-8572-A722-F181A431EBBF";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneSaltGlazedSewerPipeBody2";
	rename -uid "E0CF3977-844E-F66E-B535-7FAAF584F5BD";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeRelief";
	rename -uid "65FAB628-534D-3019-9ED9-5ABA25130346";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeRelief0";
	rename -uid "D1E0192B-0649-B64B-0E67-59A058CEA462";
	setAttr ".i2" 0.8954545454545455;
createNode multDL -n "StoneSaltGlazedSewerPipeRelief1";
	rename -uid "1F93EC05-FF4C-B7E7-787D-42A96F570D76";
	setAttr ".i2" 0.10454545454545455;
createNode plusMinusAverage -n "StoneSaltGlazedSewerPipeContact";
	rename -uid "FB7475AA-6F49-CC7C-C83A-C19AA8BAB498";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSaltGlazedSewerPipeContact0";
	rename -uid "0FF23EB8-D545-C5CB-2360-949CA924E319";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneSaltGlazedSewerPipeContact1";
	rename -uid "291D3E89-E24A-7F8B-002B-48860434F9DF";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneSaltGlazedSewerPipeContact2";
	rename -uid "402DE8DF-3943-57F7-28A6-1C99927FE89E";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSaltGlazedSewerPipeContact3";
	rename -uid "0CE2FE8E-F045-467B-5442-B9BB449A348F";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneSaltGlazedSewerPipeScatterRange";
	rename -uid "887EDE2D-FB4D-67DC-C48E-1289F8B19671";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSaltGlazedSewerPipeScatter";
	rename -uid "1B96B8B6-064F-8B62-1203-F1B48BAE9378";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.29859999 0.29859999 0.29859999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
createNode clamp -n "StoneSaltGlazedSewerPipeLinearRange";
	rename -uid "322089DF-3646-8976-D6C1-C69B23D9A50A";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSaltGlazedSewerPipePigment";
	rename -uid "AC3C54A6-564F-A475-0C02-24A2AF5F8D0D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.025186859 0.010960094 0.0080231931 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.040915199 0.01850022 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.31398872 0.11953843 0.043735031 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.55201143 0.27889428 0.099898726 ;
createNode bump2d -n "StoneSaltGlazedSewerPipeStrike";
	rename -uid "C9468B06-A743-574B-09BA-87B8C9178F13";
	setAttr ".bd" 0.13199999928474426;
createNode aiStandardSurface -n "StoneSaltGlazedSewerPipe";
	rename -uid "7FBF4A0A-E741-40B1-7649-D6B08D23108C";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 38 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.32 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 41 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.67 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.3 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.4 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Vitrified clay barrel with brown sodium glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"SaltGlazedSewerPipe\", \"method\": \"pipe\", \"name\": \"Salt-glazed sewer pipe\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"2c1b16 623925 98613b c49059\", \"profile\": {\"heightCm\": 28.0, \"inclusionMm\": 1.67, \"reliefMm\": 1.32, \"roughMax\": 0.4, \"roughMin\": 0.14, \"spacingMm\": 41.0, \"toothMm\": 0.3, \"widthCm\": 38.0}, \"source\": \"Salt-glazed sewer pipe\", \"structure\": \"Axial extrusion streaks beneath stippled pooling glaze\", \"substrate\": \"fired clay\", \"technique\": \"Extrude with U axial and salt fire\", \"trade\": \"Kilns and tileworks\", \"uid\": \"866c382a-0a3f-5127-9fa9-280178dcf1ac\", \"variant\": \"pipe/glaze\"}";
createNode shadingEngine -n "StoneSaltGlazedSewerPipeSG";
	rename -uid "81134289-1D44-673B-B358-A08D83D1A289";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "310BD8A7-8948-02D6-0768-BD80D7F37399";
createNode multiplyDivide -n "StoneSaltGlazedSewerPipeReading";
	rename -uid "4F18C58B-A044-D6A8-54EB-6EBC3718CBD7";
	setAttr ".i1" -type "float3" 0.39655757 0.33668342 1 ;
createNode polyPlane -n "polyPlane6";
	rename -uid "D26E1353-D04F-D035-4F7C-2E98D55EAD50";
	setAttr ".w" 38;
	setAttr ".h" 28;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneFacingTerracottaBisque";
	rename -uid "2E7C1F60-1D40-2BD2-98CF-4BA057D2B19C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 16;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFacingTerracottaBisqueScale";
	rename -uid "A9999D08-EE4B-63D8-BC8B-C1A52249ACCE";
	setAttr ".of" -type "float2" 0.91772461 0.20405579 ;
createNode noise -n "StoneFacingTerracottaFlux";
	rename -uid "72C01DB5-8148-75B2-9243-19B8F1B57406";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 48;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFacingTerracottaFluxScale";
	rename -uid "5C6AB0DB-6F4E-24BE-9B49-BC849B4E435A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.079925537 0.26298523 ;
createNode ramp -n "StoneFacingTerracottaArris";
	rename -uid "79C3B224-F747-1A9E-010B-A184AE8EF5D6";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.9473000168800354;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.96899998188018799;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.98852998018264771;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneFacingTerracottaArrisScale";
	rename -uid "267CDC79-3441-5625-E4BE-6F80206326AA";
createNode noise -n "StoneFacingTerracottaSanding";
	rename -uid "D36B163E-E34C-3863-2D7A-6FA98D0B855E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 48;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFacingTerracottaSandingScale";
	rename -uid "57223A57-414F-8BB7-637E-69B3B4849A6A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.71420288 0.5970459 ;
createNode noise -n "StoneFacingTerracottaMouldSkin";
	rename -uid "C7260E36-7B45-87F6-FE76-C9BB0C2F421A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFacingTerracottaMouldSkinScale";
	rename -uid "BE91B8DA-8F44-EFA0-D91B-E2971507740A";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".of" -type "float2" 0.74449158 0.62995911 ;
createNode plusMinusAverage -n "StoneFacingTerracottaWrapper";
	rename -uid "F4123496-D549-C412-C3C3-E1B32A69FA85";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFacingTerracottaWrapper0";
	rename -uid "A5E63A63-7C4E-62BF-FF27-F2A470C33EA4";
	setAttr ".i2" 0.82;
createNode multDL -n "StoneFacingTerracottaWrapper1";
	rename -uid "F249B2D6-2E4D-51D5-BA74-01AA29FC89CB";
	setAttr ".i2" 0.18;
createNode plusMinusAverage -n "StoneFacingTerracottaFiring";
	rename -uid "EFB78346-F049-8846-9C24-F0A2B76DB6A8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFacingTerracottaFiring0";
	rename -uid "E3A2DDFB-9340-D984-4F3B-8D9C3078134C";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneFacingTerracottaFiring1";
	rename -uid "C07E291F-9E43-DD0D-FAF5-FF9196AA7093";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneFacingTerracottaFiring2";
	rename -uid "663078F5-8B49-BF05-449A-B1A5F2F0B5F8";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneFacingTerracottaClayFace";
	rename -uid "366E983F-384F-6C68-5D3B-5794563AE4E6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFacingTerracottaClayFace0";
	rename -uid "D3FA10D4-7F49-A38F-58C5-FBB63314620D";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneFacingTerracottaClayFace1";
	rename -uid "FDE1EF7E-3247-71D4-FB2A-3E8C9563D7FA";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneFacingTerracottaClayFace2";
	rename -uid "DF050E43-CB47-5600-1483-7DB724C7FBC8";
	setAttr ".i2" 0.42000000000000004;
createNode noise -n "StoneFacingTerracottaFirePores";
	rename -uid "435F1C0F-1B4B-F8EB-516A-CFB2BB1B71ED";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFacingTerracottaFirePoresScale";
	rename -uid "177DE90E-6947-62F6-05C4-CA83240118FD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 6 ;
	setAttr ".of" -type "float2" 0.64450073 0.21018982 ;
createNode noise -n "StoneFacingTerracottaSlipDrag";
	rename -uid "9A2AA936-EF4B-2093-7DFC-3CBBFBB2AB8A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFacingTerracottaSlipDragScale";
	rename -uid "478F112E-0441-91D7-0D1B-959472E9D188";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.36880493 0.58764648 ;
createNode blendColors -n "StoneFacingTerracottaExposure";
	rename -uid "6AAE5C78-0540-DD06-6C3F-84AC2B822F9C";
createNode plusMinusAverage -n "StoneFacingTerracottaBody";
	rename -uid "CEB87175-3747-00C8-452B-FA9ECDA83C39";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFacingTerracottaBody0";
	rename -uid "0AFC3332-D94D-CBB7-C123-AAB9E4656752";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneFacingTerracottaBody1";
	rename -uid "1D275172-704F-D73B-75E5-CEB015DABA5B";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneFacingTerracottaBody2";
	rename -uid "A5BA4E6E-724C-C00F-1ADB-5EA2183ACEFC";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneFacingTerracottaRelief";
	rename -uid "0C2C9D21-F14B-B3F2-F368-FCAD161D6C72";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFacingTerracottaRelief0";
	rename -uid "5DE49EEF-444E-F798-B3C5-02BF93310AD1";
	setAttr ".i2" 0.93209523809523809;
createNode multDL -n "StoneFacingTerracottaRelief1";
	rename -uid "5ED6EAA6-5C49-3494-397D-96A6244F9643";
	setAttr ".i2" 0.067904761904761898;
createNode plusMinusAverage -n "StoneFacingTerracottaContact";
	rename -uid "7281DBF0-864B-97B3-046C-B5BEA2303B6E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneFacingTerracottaContact0";
	rename -uid "5B6E20D5-F84E-A72A-DEAC-FE98F4D90529";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneFacingTerracottaContact1";
	rename -uid "5B58144F-D040-1691-0E6B-AEBF88C365C1";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneFacingTerracottaContact2";
	rename -uid "B89ABEDE-194D-989E-2617-DA954A523B28";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneFacingTerracottaContact3";
	rename -uid "182C0202-CE46-8C7C-4124-C9839C526889";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneFacingTerracottaScatterRange";
	rename -uid "3B74357D-7242-D85A-B462-24BA80EFFB8D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFacingTerracottaScatter";
	rename -uid "A5A7548F-0E4F-6F6C-6023-10B66A908671";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.63300002 0.63300002 0.63300002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode clamp -n "StoneFacingTerracottaLinearRange";
	rename -uid "043EF25D-1F42-C8BD-43A1-C3883EA3BB2D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFacingTerracottaPigment";
	rename -uid "9C40DEAF-3E4C-1689-56DB-F3A86E79BAFC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.097587347 0.025186859 0.016807375 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.25818285 0.05780543 0.030713445 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.47353148 0.13563333 0.056128491 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.73046076 0.29613826 0.13563333 ;
createNode bump2d -n "StoneFacingTerracottaStrike";
	rename -uid "4F5BAE0C-734E-A654-9BC1-F98ECAB48542";
	setAttr ".bd" 0.20999999344348907;
createNode aiStandardSurface -n "StoneFacingTerracotta";
	rename -uid "57A19A41-A943-AE23-CC07-268B4D2ADF8E";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 39 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.1 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 56 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.5 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.31 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.45 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.75 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Ferruginous clay and grog\", \"family\": \"Kiln\", \"finish\": \"biscuit\", \"key\": \"FacingTerracotta\", \"method\": \"press\", \"name\": \"Facing terracotta\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"582c23 8b4431 b76743 de9467\", \"profile\": {\"heightCm\": 24.0, \"inclusionMm\": 2.5, \"reliefMm\": 2.1, \"roughMax\": 0.75, \"roughMin\": 0.45, \"spacingMm\": 56.0, \"toothMm\": 0.31, \"widthCm\": 39.0}, \"source\": \"Facing terracotta\", \"structure\": \"Fine external mould skin over darker fired grit\", \"substrate\": \"fired clay\", \"technique\": \"Press a facing block against the case\", \"trade\": \"Kilns and tileworks\", \"uid\": \"c8746935-e67e-503c-99ff-225d28939b4d\", \"variant\": \"press/biscuit\"}";
createNode shadingEngine -n "StoneFacingTerracottaSG";
	rename -uid "D52087D4-8642-7A3E-05FB-598CF6CEC7AC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "046038A3-C240-52F9-2E61-EE8F78392268";
createNode multiplyDivide -n "StoneFacingTerracottaReading";
	rename -uid "99B933F5-1E44-219F-7619-76A4D1A85BDB";
	setAttr ".i1" -type "float3" 0.29465598 0.74464667 1 ;
createNode polyPlane -n "polyPlane7";
	rename -uid "3A29560D-9B40-CB98-6924-1CBE3BD203CA";
	setAttr ".w" 39;
	setAttr ".h" 24;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneDecorativeFaienceBisque";
	rename -uid "5742A403-194A-E75D-A6ED-E6B5C70AB7E4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 18;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneDecorativeFaienceBisqueScale";
	rename -uid "DD816E3E-4846-969A-0BD9-5D8A0EF4623E";
	setAttr ".of" -type "float2" 0.63430786 0.42497253 ;
createNode noise -n "StoneDecorativeFaienceFlux";
	rename -uid "BAFEDE3A-0D4A-0E25-007A-E989751FAB63";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 53;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneDecorativeFaienceFluxScale";
	rename -uid "1BABEEE3-794A-B185-9968-EBADB3530443";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.54078674 0.13777161 ;
createNode ramp -n "StoneDecorativeFaienceMoulding";
	rename -uid "4D7F078E-8E49-F41C-C4D2-A5999192B621";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "StoneDecorativeFaienceMouldingScale";
	rename -uid "71D2B8C2-444F-D43C-7711-0CABBD07DC7B";
	setAttr ".re" -type "float2" 8 1 ;
createNode plusMinusAverage -n "StoneDecorativeFaiencePool";
	rename -uid "5A96D26E-1E48-F394-93A7-CB85166F124E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneDecorativeFaiencePool0";
	rename -uid "442A4953-E842-5A84-781C-D5A9B45FC0FC";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneDecorativeFaiencePool1";
	rename -uid "017567BA-3A4F-0D80-49BD-4B9FE82518DC";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneDecorativeFaienceColouredSlip";
	rename -uid "AF0C828D-F54F-D4DC-8FE4-6EABAABF72CB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneDecorativeFaienceColouredSlip0";
	rename -uid "0B75E13A-D146-080E-A1EB-189FDD1CA8F6";
	setAttr ".i2" 0.51;
createNode multDL -n "StoneDecorativeFaienceColouredSlip1";
	rename -uid "9AFD21EA-B447-7602-0D8E-829616787C6C";
	setAttr ".i2" 0.39;
createNode multDL -n "StoneDecorativeFaienceColouredSlip2";
	rename -uid "3D705EB1-1148-3645-C6E9-A696E9AA54EB";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneDecorativeFaienceGlost";
	rename -uid "1328DA61-904F-F087-D6FC-EABAC855A3FC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneDecorativeFaienceGlost0";
	rename -uid "57C3C7EF-B244-8C45-859C-82A7C0A6C38F";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneDecorativeFaienceGlost1";
	rename -uid "A7DA5EF3-0348-AA8C-B2BC-C9B8BBE89E92";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneDecorativeFaienceGlost2";
	rename -uid "FE501610-6546-1282-EEA7-CBB5AB9C108C";
	setAttr ".i2" 0.16;
createNode noise -n "StoneDecorativeFaienceFirePores";
	rename -uid "310F84B9-9342-827C-A477-80AC3D14174D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneDecorativeFaienceFirePoresScale";
	rename -uid "87F89742-5E45-726E-2E06-CFB0306994A4";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 8 ;
	setAttr ".of" -type "float2" 0.35198975 0.65292358 ;
createNode noise -n "StoneDecorativeFaienceSlipDrag";
	rename -uid "3C8DB5D2-F34D-A6AA-1960-B58ECEB2D697";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneDecorativeFaienceSlipDragScale";
	rename -uid "CEFC7322-A149-E76E-11E6-CC9F21A8448F";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.15487671 0.67578125 ;
createNode blendColors -n "StoneDecorativeFaienceExposure";
	rename -uid "1D21B372-7843-A8F8-0C5F-84A2C0D4994B";
createNode plusMinusAverage -n "StoneDecorativeFaienceBody";
	rename -uid "18D75591-9742-9D86-EBF8-EF82EA872263";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneDecorativeFaienceBody0";
	rename -uid "FBD732F0-764C-E4B1-67E4-91AA340F2534";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneDecorativeFaienceBody1";
	rename -uid "8F11DD2C-A44B-AEE7-85EF-62BD9DCDD17C";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneDecorativeFaienceBody2";
	rename -uid "7122D836-C94A-7D7D-862E-BBA7699F4615";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneDecorativeFaienceRelief";
	rename -uid "7B829913-C64F-D5B4-10C3-599C3A4192FF";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneDecorativeFaienceRelief0";
	rename -uid "3826D323-BA4E-7B30-BEC8-679DFA9C2A5F";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneDecorativeFaienceRelief1";
	rename -uid "FB996CA4-6249-292F-08BE-E7A1C4EAE61D";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneDecorativeFaienceContact";
	rename -uid "B6332870-484D-A21F-0074-7E874C4120AC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneDecorativeFaienceContact0";
	rename -uid "95E5A791-8748-FF0B-FBD7-098816F53FFA";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneDecorativeFaienceContact1";
	rename -uid "C7CCEB92-0543-7238-94BD-2BA6E9A75CDD";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneDecorativeFaienceContact2";
	rename -uid "98050772-3B41-F220-C0B2-369DBF037751";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneDecorativeFaienceContact3";
	rename -uid "B81FE7F2-9943-FF0F-8963-058234776EDE";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneDecorativeFaienceScatterRange";
	rename -uid "1BD9B249-7A48-E932-A6B9-0886308E7777";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneDecorativeFaienceScatter";
	rename -uid "40331AB2-C14B-6E55-3007-92BDDDB41A9E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.3008 0.3008 0.3008 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
createNode clamp -n "StoneDecorativeFaienceLinearRange";
	rename -uid "60377D16-534B-0048-BEF8-BEA9C9C60077";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneDecorativeFaiencePigment";
	rename -uid "E638B914-534E-5DF8-D7AA-2FA6A7756114";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0030352699 0.013702083 0.014443844 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.0074990322 0.054480277 0.048171826 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.030713445 0.17144111 0.13013647 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.2195262 0.38132602 0.25415209 ;
createNode bump2d -n "StoneDecorativeFaienceStrike";
	rename -uid "C060364C-3048-DCAD-3DCA-679401239697";
	setAttr ".bd" 0.54000002145767212;
createNode aiStandardSurface -n "StoneDecorativeFaience";
	rename -uid "4C449F6E-814A-759B-F563-34AEC5CAFF4B";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 30 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 20 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 5.4 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 38 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.89 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.23 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.41 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Architectural terracotta with green flowing glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"DecorativeFaience\", \"method\": \"faience\", \"name\": \"Decorative faience\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"0a1f20 15423e 317365 81a68a\", \"profile\": {\"heightCm\": 20.0, \"inclusionMm\": 1.89, \"reliefMm\": 5.4, \"roughMax\": 0.41, \"roughMin\": 0.13, \"spacingMm\": 38.0, \"toothMm\": 0.23, \"widthCm\": 30.0}, \"source\": \"Decorative faience\", \"structure\": \"Rolled flutes pooling dark green along the coves\", \"substrate\": \"fired clay\", \"technique\": \"Mould a fluted facing and glaze\", \"trade\": \"Kilns and tileworks\", \"uid\": \"2a36d0c5-7d11-5ffd-9cd5-8956100088b1\", \"variant\": \"faience/glaze\"}";
createNode shadingEngine -n "StoneDecorativeFaienceSG";
	rename -uid "638EF034-B846-68F3-7371-7BB3FF4F2A58";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "9F5C839C-834D-29BA-AA30-E386E52D0A75";
createNode multiplyDivide -n "StoneDecorativeFaienceReading";
	rename -uid "CDB62649-3A4C-79AE-64E7-7F9CDB944B40";
	setAttr ".i1" -type "float3" 0.1686316 0.3784759 1 ;
createNode polyPlane -n "polyPlane8";
	rename -uid "F6345403-C04D-4112-F248-9DA1248FA455";
	setAttr ".w" 30;
	setAttr ".h" 20;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneFireclayBisque";
	rename -uid "25E1A938-6140-46BD-C911-FD86218A764B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 26;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFireclayBisqueScale";
	rename -uid "B7C74DC8-D44B-5C1E-5D85-0DB27A60AC41";
	setAttr ".of" -type "float2" 0.71652222 0.86573792 ;
createNode noise -n "StoneFireclayFlux";
	rename -uid "B5853DAA-9A42-5150-16DD-0D8990775DD0";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 16;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFireclayFluxScale";
	rename -uid "7212616D-B045-56CC-3F26-6CAE6DC285A0";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.38548279 0.70535278 ;
createNode ramp -n "StoneFireclayArris";
	rename -uid "8B0F3D64-E34E-8E39-773B-89A21191C265";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.9473000168800354;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.96899998188018799;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.98852998018264771;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneFireclayArrisScale";
	rename -uid "AE91AD53-0A4A-DC20-32C2-89BB6B24478D";
createNode noise -n "StoneFireclaySanding";
	rename -uid "5F2CD227-DF4E-E21D-E988-2389AB14F7A2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 16;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFireclaySandingScale";
	rename -uid "3EA0E39D-E944-E8DC-3705-53837F833B19";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.58117676 0.56063843 ;
createNode plusMinusAverage -n "StoneFireclayFiring";
	rename -uid "98787F70-CF43-A65F-C0D0-48AA430F6BD0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayFiring0";
	rename -uid "ED561D86-1547-25E6-967A-B790072B8E53";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneFireclayFiring1";
	rename -uid "F09F6D0F-B543-2AEB-D5DA-86B07BB8BCA8";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneFireclayFiring2";
	rename -uid "97BBE3D7-0346-2B68-F77B-B0950D6DDB85";
	setAttr ".i2" 0.25;
createNode plusMinusAverage -n "StoneFireclayClayFace";
	rename -uid "378711FB-624D-199B-D54E-408406DF15BF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayClayFace0";
	rename -uid "67E35864-8041-2BCF-1DF7-1CB6CDCD9353";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneFireclayClayFace1";
	rename -uid "FC8D8B94-BC4A-3B5D-8E1A-709CED77DB75";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneFireclayClayFace2";
	rename -uid "BCAC5CE1-EC4D-71A1-595F-35A9DF8D7163";
	setAttr ".i2" 0.26;
createNode noise -n "StoneFireclayFirePores";
	rename -uid "D502ECEA-0D47-AFF1-4452-C385622F03A8";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFireclayFirePoresScale";
	rename -uid "A37A6CC2-6348-DD51-4282-E3928114AD65";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 4 ;
	setAttr ".of" -type "float2" 0.80314636 0.20675659 ;
createNode noise -n "StoneFireclaySlipDrag";
	rename -uid "377926F9-D64B-71B3-71E2-629C9E890C80";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFireclaySlipDragScale";
	rename -uid "1BC6781D-184F-DF65-5A5B-AA91BAE1E5BC";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.23893738 0.42346191 ;
createNode blendColors -n "StoneFireclayExposure";
	rename -uid "C0CE614D-604A-824B-D677-D0A87EE41B31";
createNode plusMinusAverage -n "StoneFireclayBody";
	rename -uid "0CC964CD-D14F-3017-5F37-5C8DAE0AC00F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayBody0";
	rename -uid "59B5C97F-024F-6DB6-F36B-AC9E7141B53D";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneFireclayBody1";
	rename -uid "58B8E9AC-9144-25A2-CB56-A8987E906E37";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneFireclayBody2";
	rename -uid "9EC7EF70-C141-CC0D-1D39-EEA80FCD6C14";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneFireclayRelief";
	rename -uid "15C9B653-7049-12F2-45E0-8EB462159FC8";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFireclayRelief0";
	rename -uid "AA605D3B-5F44-1BF0-E297-BF8489CD86DF";
	setAttr ".i2" 0.95336405529953916;
createNode multDL -n "StoneFireclayRelief1";
	rename -uid "9B68A851-7C46-B85D-366D-EC88EA9F117C";
	setAttr ".i2" 0.046635944700460827;
createNode plusMinusAverage -n "StoneFireclayContact";
	rename -uid "389C0D5B-A144-4384-51DD-6DB74933A1EE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneFireclayContact0";
	rename -uid "56613FCC-0B43-45C6-7C22-3A9160FB7DEE";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneFireclayContact1";
	rename -uid "5BD2721A-444E-F9C1-36CA-0696CFECF3E0";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneFireclayContact2";
	rename -uid "A02DDBA6-4D43-D280-C12B-1BA0BE7F2626";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneFireclayContact3";
	rename -uid "F6BEA1FC-5145-7F0C-E46B-1AA9C2B942C9";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneFireclayScatterRange";
	rename -uid "5EB8213A-E649-9A66-2EBF-5797FD373702";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFireclayScatter";
	rename -uid "5E813760-E844-126C-6A65-0BA69CB76879";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.77469999 0.77469999 0.77469999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
createNode clamp -n "StoneFireclayLinearRange";
	rename -uid "E9DB9556-B44A-71B2-9ABF-A8A51431080C";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFireclayPigment";
	rename -uid "6381AAB3-E347-AB9D-62A3-49A70ABDC196";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.1682694 0.088655584 0.040915199 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.41254261 0.23074006 0.072271854 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.57112485 0.3662526 0.15896083 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.79910272 0.60382736 0.30498731 ;
createNode bump2d -n "StoneFireclayStrike";
	rename -uid "6B5F7FA2-0C45-694F-56B1-82897D7CEECE";
	setAttr ".bd" 0.21699999272823334;
createNode aiStandardSurface -n "StoneFireclay";
	rename -uid "026021A2-CA4A-5EE2-0118-769791F53AF7";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 11.4 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.17 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 3.6 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.61 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.88 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Refractory clay and granular grog\", \"family\": \"Kiln\", \"finish\": \"pressed\", \"key\": \"Fireclay\", \"method\": \"firebrick\", \"name\": \"Fireclay\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"725439 ac844c c7a36f e7cc96\", \"profile\": {\"heightCm\": 11.4, \"inclusionMm\": 3.6, \"reliefMm\": 2.17, \"roughMax\": 0.88, \"roughMin\": 0.61, \"spacingMm\": 17.0, \"toothMm\": 0.22, \"widthCm\": 23.0}, \"source\": \"Fireclay\", \"structure\": \"Coarse pale grog embedded in buff pressed clay\", \"substrate\": \"fired clay\", \"technique\": \"Compact refractory stock\", \"trade\": \"Kilns and tileworks\", \"uid\": \"cfaeda61-e869-587e-bbab-c99614eb22b9\", \"variant\": \"firebrick/pressed\"}";
createNode shadingEngine -n "StoneFireclaySG";
	rename -uid "6C06BBB5-8E4F-5CF1-FAB6-9C979BC3779B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "38FE88BD-7D46-959E-4B3E-9AA86F58F1D7";
createNode multiplyDivide -n "StoneFireclayReading";
	rename -uid "2322BFD8-5243-ECA7-38F7-B9A7BC25A232";
	setAttr ".i1" -type "float3" 0.17453906 0.84402096 1 ;
createNode polyPlane -n "polyPlane9";
	rename -uid "B9D552E4-F346-5D3E-74EE-95A6DA39678B";
	setAttr ".w" 23;
	setAttr ".h" 11.4;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneQuarryTilesBisque";
	rename -uid "7146AAFC-E146-07B5-5F4C-608C2CEDB78F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneQuarryTilesBisqueScale";
	rename -uid "9C3ADE5F-4340-294A-F272-B7B47138B20E";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.58647156 0.49383545 ;
createNode noise -n "StoneQuarryTilesFlux";
	rename -uid "D32BA77F-E242-F00E-648D-59A44787999F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 53;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneQuarryTilesFluxScale";
	rename -uid "507463DF-0C41-03DC-5062-5EAFECF09968";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.53874207 0.1413269 ;
createNode ramp -n "StoneQuarryTilesArris";
	rename -uid "56B5F62B-6A45-92F6-8E91-58B591D72862";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.92690002918243408;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.9570000171661377;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.98408997058868408;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneQuarryTilesArrisScale";
	rename -uid "5C7BDC0F-F144-68E3-00AF-8C9C72F2DE92";
createNode noise -n "StoneQuarryTilesSanding";
	rename -uid "97BDDD57-1F40-B8B8-1CFA-CA8D72F8AB22";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 36;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneQuarryTilesSandingScale";
	rename -uid "0958954F-5749-3A55-FB8C-20B526FC4C5D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.39361572 0.52844238 ;
createNode plusMinusAverage -n "StoneQuarryTilesFiring";
	rename -uid "B6349EB0-774C-86CB-D4C1-99BFE672288B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneQuarryTilesFiring0";
	rename -uid "841C90D2-8247-F956-9490-AD8F605CD0F5";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneQuarryTilesFiring1";
	rename -uid "AFEBA59F-354F-A2F5-902F-57A34E7F1958";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneQuarryTilesFiring2";
	rename -uid "0AE2CEE2-A845-6758-8673-EAA2DA411733";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneQuarryTilesClayFace";
	rename -uid "C41A69A7-DB4D-C29F-D35C-89B8CE4203D9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneQuarryTilesClayFace0";
	rename -uid "445A76DB-0444-16B8-1E67-5584590C2EEF";
	setAttr ".i2" 0.69;
createNode multDL -n "StoneQuarryTilesClayFace1";
	rename -uid "82BECC8E-7643-E9FD-9E14-D18CFA72CF0B";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneQuarryTilesClayFace2";
	rename -uid "1BAC14BB-854E-D8FF-E561-1EA0DA178A98";
	setAttr ".i2" 0.19000000000000006;
createNode noise -n "StoneQuarryTilesFirePores";
	rename -uid "14822913-FD4A-AC75-B3A1-F791088D310E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneQuarryTilesFirePoresScale";
	rename -uid "889A1951-C744-78A4-52B6-25AE54DD3CF0";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.46980286 0.14804077 ;
createNode noise -n "StoneQuarryTilesSlipDrag";
	rename -uid "9AD8B6E6-1843-39C5-510F-E391986FEE90";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneQuarryTilesSlipDragScale";
	rename -uid "ABF955FC-E440-21E4-96D2-8F92F01BBF2B";
	setAttr ".re" -type "float2" 1 5 ;
	setAttr ".of" -type "float2" 0.74975586 0.39779663 ;
createNode blendColors -n "StoneQuarryTilesExposure";
	rename -uid "03A8FBA6-7541-8C8B-C740-F9B818F0FC0D";
createNode plusMinusAverage -n "StoneQuarryTilesBody";
	rename -uid "A1ACA460-8848-A0D3-808E-FEB52A32FEFB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneQuarryTilesBody0";
	rename -uid "2F0155D0-574D-E541-41BD-F78E18FEB472";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneQuarryTilesBody1";
	rename -uid "72B87ADA-D949-3FEB-A0A6-FF9B8E7A45BB";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneQuarryTilesBody2";
	rename -uid "B360466A-7D4C-1640-1CDD-0380A5995419";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneQuarryTilesRelief";
	rename -uid "4A2FE00B-3942-8066-E6FD-BA9D64B86F69";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneQuarryTilesRelief0";
	rename -uid "FD7AA2CC-6F4E-A333-4C48-8485CEC51BBC";
	setAttr ".i2" 0.9517;
createNode multDL -n "StoneQuarryTilesRelief1";
	rename -uid "4B8BF9D2-C845-0616-8A79-F5B59F0C8C3A";
	setAttr ".i2" 0.0483;
createNode plusMinusAverage -n "StoneQuarryTilesContact";
	rename -uid "A3DBF1CA-2048-8014-1B5D-E88ACD415E56";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneQuarryTilesContact0";
	rename -uid "84C2BF3E-454A-B26B-A789-EE8058A19A69";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneQuarryTilesContact1";
	rename -uid "84B63530-1443-1CD9-244D-228502AD2F38";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneQuarryTilesContact2";
	rename -uid "58D9DD85-8B46-F564-F7CD-CCABC3699538";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneQuarryTilesContact3";
	rename -uid "2B665CC6-2E44-2899-54F1-16A2605203F8";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneQuarryTilesScatterRange";
	rename -uid "EEA2589B-6845-552C-5210-2FB3D1BBD434";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneQuarryTilesScatter";
	rename -uid "6A0D2FE3-5D48-11E7-8027-1986A65503C0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.5952 0.5952 0.5952 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
createNode clamp -n "StoneQuarryTilesLinearRange";
	rename -uid "2570FC05-0644-C07A-1E36-D2A20C1C68F5";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneQuarryTilesPigment";
	rename -uid "92A761C3-074B-3911-BB1C-EA8C49659AD7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.088655584 0.01850022 0.012983033 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.23839757 0.036889449 0.01850022 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.38642943 0.063010015 0.029556835 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.57112485 0.14412847 0.05780543 ;
createNode bump2d -n "StoneQuarryTilesStrike";
	rename -uid "4FFBA32C-D24A-7B4C-0E6E-51AE1B9CAF59";
	setAttr ".bd" 0.20000000298023224;
createNode aiStandardSurface -n "StoneQuarryTiles";
	rename -uid "0AEEE503-F242-F7A3-5A0D-A3B00D55C122";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15.24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 15.24 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 43 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.42 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.21 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.4 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.72 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Dense red floor clay\", \"family\": \"Kiln\", \"finish\": \"pressed\", \"key\": \"QuarryTiles\", \"method\": \"quarry\", \"name\": \"Quarry tiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"54251e 863625 a74730 c76a44\", \"profile\": {\"heightCm\": 15.24, \"inclusionMm\": 1.42, \"reliefMm\": 2.0, \"roughMax\": 0.72, \"roughMin\": 0.4, \"spacingMm\": 43.0, \"toothMm\": 0.21, \"widthCm\": 15.24}, \"source\": \"Quarry tiles\", \"structure\": \"Tight open pores at a gently rounded pressed edge\", \"substrate\": \"fired clay\", \"technique\": \"Lay a square unglazed floor tile\", \"trade\": \"Kilns and tileworks\", \"uid\": \"b863d2e6-a965-509e-9b77-5a1f30f98420\", \"variant\": \"quarry/pressed\"}";
createNode shadingEngine -n "StoneQuarryTilesSG";
	rename -uid "5802FBAA-A641-BF24-2010-9997B70DAACF";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "255EE9E3-DA46-A90D-490F-ACBDF1F9CDAD";
createNode multiplyDivide -n "StoneQuarryTilesReading";
	rename -uid "F449DD12-AB43-CAF8-A581-B999AAF12980";
	setAttr ".i1" -type "float3" 0.18638825 0.69489771 1 ;
createNode polyPlane -n "polyPlane10";
	rename -uid "3333BBCD-624A-563F-8DBF-D780BE188BD5";
	setAttr ".w" 15.24;
	setAttr ".h" 15.24;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneGlazedCeramicTilesBisque";
	rename -uid "50038CDC-3345-92C1-CD15-589160271377";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 21;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneGlazedCeramicTilesBisqueScale";
	rename -uid "588BE49B-D843-3E35-5E63-B782E3FBEE73";
	setAttr ".of" -type "float2" 0.25418091 0.31781006 ;
createNode noise -n "StoneGlazedCeramicTilesFlux";
	rename -uid "1C7E53AA-5D41-7A8D-C34C-0BB467371448";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 28;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneGlazedCeramicTilesFluxScale";
	rename -uid "3EA6AFF6-0A4E-B77D-8705-45A822F23CFC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.7414856 0.53930664 ;
createNode ramp -n "StoneGlazedCeramicTilesArris";
	rename -uid "16196119-7D48-0270-0D9C-1780592B2067";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.86909997463226318;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.92299997806549072;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.97150999307632446;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneGlazedCeramicTilesArrisScale";
	rename -uid "DCDF1B7D-7548-5B14-30AB-9E963F520363";
createNode noise -n "StoneGlazedCeramicTilesSanding";
	rename -uid "AED4BFE1-9947-3286-41DB-028B71E431CE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 28;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneGlazedCeramicTilesSandingScale";
	rename -uid "EE334044-5D4A-D5C8-5CA1-6AACCDD3625B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.32875061 0.83876038 ;
createNode plusMinusAverage -n "StoneGlazedCeramicTilesFiring";
	rename -uid "587E138B-104E-EA14-11F4-6384EA31869D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneGlazedCeramicTilesFiring0";
	rename -uid "650E0B41-914D-A820-0E54-47B89563A525";
	setAttr ".i2" 0.55;
createNode multDL -n "StoneGlazedCeramicTilesFiring1";
	rename -uid "EF0E8572-C244-14FD-022F-A591AFA205B2";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneGlazedCeramicTilesFiring2";
	rename -uid "B54023A8-554F-D515-69C0-2A947DC250FB";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StoneGlazedCeramicTilesClayFace";
	rename -uid "1CE1E78F-474F-955E-093B-1DA588FA4B8F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneGlazedCeramicTilesClayFace0";
	rename -uid "E4E2E8FA-FE4D-6155-5804-B9BF93970DAF";
	setAttr ".i2" 0.69;
createNode multDL -n "StoneGlazedCeramicTilesClayFace1";
	rename -uid "092DC4CE-0A4A-24CC-69C0-78B965573CF1";
	setAttr ".i2" 0.12;
createNode multDL -n "StoneGlazedCeramicTilesClayFace2";
	rename -uid "C0B7BAFC-A04F-E809-434D-98B7BC8C5FB1";
	setAttr ".i2" 0.19000000000000006;
createNode noise -n "StoneGlazedCeramicTilesFirePores";
	rename -uid "437F434C-B64B-DA19-4E07-CD8C563AD226";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneGlazedCeramicTilesFirePoresScale";
	rename -uid "5AF08BC1-3E44-9F5E-DA36-C580494F4C08";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.58094788 0.90989685 ;
createNode noise -n "StoneGlazedCeramicTilesSlipDrag";
	rename -uid "E8DA6CDF-734D-86EB-C69A-E9A798AAB785";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneGlazedCeramicTilesSlipDragScale";
	rename -uid "35B7E2FB-E544-A9AA-9B29-25815F3272AF";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.81257629 0.73138428 ;
createNode blendColors -n "StoneGlazedCeramicTilesExposure";
	rename -uid "E770D01E-DA4F-5184-DAA6-D9A1EFFE5344";
createNode plusMinusAverage -n "StoneGlazedCeramicTilesBody";
	rename -uid "E1846253-C949-05FF-D003-3D86E1E9856D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneGlazedCeramicTilesBody0";
	rename -uid "D0DA8F9B-3C4A-5BEA-6F87-85A5DE369BD9";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneGlazedCeramicTilesBody1";
	rename -uid "AC238512-3144-E67F-4883-BAAB53AADCB3";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneGlazedCeramicTilesBody2";
	rename -uid "C6058F68-CF48-4B17-54C0-F7B503AE5E4C";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneGlazedCeramicTilesRelief";
	rename -uid "0FBF0AD4-8546-87F3-A7FD-248FEA0BFFA1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneGlazedCeramicTilesRelief0";
	rename -uid "ECCE288E-3D4F-9A90-BF7D-2B818F64F27F";
	setAttr ".i2" 0.9650292397660819;
createNode multDL -n "StoneGlazedCeramicTilesRelief1";
	rename -uid "6825010A-5745-A928-5F62-68B51018A7FB";
	setAttr ".i2" 0.034970760233918131;
createNode plusMinusAverage -n "StoneGlazedCeramicTilesContact";
	rename -uid "08688E3F-2E40-A452-57BA-0AB1AE8040B1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneGlazedCeramicTilesContact0";
	rename -uid "2CD1BD52-564D-87C7-1D54-179382971297";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneGlazedCeramicTilesContact1";
	rename -uid "AE22F7EE-9E43-2690-2EEF-729A893E2BA1";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneGlazedCeramicTilesContact2";
	rename -uid "A8A6C4B5-9648-37CB-4751-6CA3C0F8D650";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneGlazedCeramicTilesContact3";
	rename -uid "97F3DE82-3C42-89FD-6A68-E4B9C851BF8B";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneGlazedCeramicTilesScatterRange";
	rename -uid "889CCCAE-B44B-EDA9-0556-EB92CCA70516";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneGlazedCeramicTilesScatter";
	rename -uid "6DF03554-DA47-1FD0-3D9E-859D255D6938";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.25639999 0.25639999 0.25639999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.11 0.11 0.11 ;
createNode clamp -n "StoneGlazedCeramicTilesLinearRange";
	rename -uid "F3599F15-0247-BBA0-3285-44B189D3FD89";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneGlazedCeramicTilesPigment";
	rename -uid "C1DB5111-8740-BF79-EC0F-D49E65ADDE96";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.038204372 0.004024717 0.0080231931 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.006048833 0.016807375 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.2704978 0.017641954 0.030713445 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.50888133 0.059511237 0.051269457 ;
createNode bump2d -n "StoneGlazedCeramicTilesStrike";
	rename -uid "45B758CB-4F47-2FD0-6728-3D9AE3149887";
	setAttr ".bd" 0.17100000381469727;
createNode aiStandardSurface -n "StoneGlazedCeramicTiles";
	rename -uid "8FE1BFA4-6B4D-F177-E406-EB96C6E3491D";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 7.5 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.71 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 14 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.34 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.11 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.35 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"White earthenware with oxblood glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"GlazedCeramicTiles\", \"method\": \"field\", \"name\": \"Glazed ceramic tiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"370d16 621223 8e2431 bd4540\", \"profile\": {\"heightCm\": 7.5, \"inclusionMm\": 1.34, \"reliefMm\": 1.71, \"roughMax\": 0.35, \"roughMin\": 0.11, \"spacingMm\": 14.0, \"toothMm\": 0.13, \"widthCm\": 15.0}, \"source\": \"Glazed ceramic tiles\", \"structure\": \"Dark meniscus along the bevel and glassy face\", \"substrate\": \"fired clay\", \"technique\": \"Fire an oxblood field tile\", \"trade\": \"Kilns and tileworks\", \"uid\": \"7963c358-f04e-57af-bd9c-8e3d3c7d508d\", \"variant\": \"field/glaze\"}";
createNode shadingEngine -n "StoneGlazedCeramicTilesSG";
	rename -uid "F9439DAB-1D4D-78B0-BC98-BBAD65BF6494";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "F4084569-3A4E-7E89-5AE9-0E8BFF825EA1";
createNode multiplyDivide -n "StoneGlazedCeramicTilesReading";
	rename -uid "E0941188-6840-62B9-E1FC-3EAE8DC12842";
	setAttr ".i1" -type "float3" 0.24411109 0.33424214 1 ;
createNode polyPlane -n "polyPlane11";
	rename -uid "2D3723C9-AA42-E4E7-BC7E-4B8C63B4BA6E";
	setAttr ".w" 15;
	setAttr ".h" 7.5;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneRidgeTilesBisque";
	rename -uid "CF5A7026-8148-6EAE-1BEC-5783E0BBBFC5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 23;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRidgeTilesBisqueScale";
	rename -uid "0AC854F7-C34F-7A37-4F3B-CA8EF49CC562";
	setAttr ".of" -type "float2" 0.025802612 0.98339844 ;
createNode noise -n "StoneRidgeTilesFlux";
	rename -uid "05653FB6-554E-0231-1CB2-619FBDBD5716";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 66;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneRidgeTilesFluxScale";
	rename -uid "8B67C0E9-0444-44B0-51F3-9E946B51A0CB";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.36560059 0.53292847 ;
createNode noise -n "StoneRidgeTilesDraw";
	rename -uid "95C2FB00-E946-CC35-B867-4FAB348D1D94";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRidgeTilesDrawScale";
	rename -uid "81C372FF-6B41-4FF6-BBD5-FD9B6076DD17";
	setAttr ".re" -type "float2" 1 8 ;
	setAttr ".of" -type "float2" 0.81904602 0.54220581 ;
createNode ramp -n "StoneRidgeTilesRoll";
	rename -uid "950F4D61-254D-6E3F-0973-A6A5AD0D8D69";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StoneRidgeTilesRollScale";
	rename -uid "F69B8324-A845-A076-F8EE-DCA5B9BE421E";
	setAttr ".re" -type "float2" 1 8 ;
createNode multDL -n "StoneRidgeTilesRollSwell";
	rename -uid "4EB43B26-2647-47EB-A40D-7B93A537D78E";
	setAttr ".i2" 0.19;
createNode ramp -n "StoneRidgeTilesCollar";
	rename -uid "14C39301-4147-3E0D-D5A4-368F738E400D";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[1].ep" 0.045000001788139343;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.068999998271465302;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.10300000011920929;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.14000000059604645;
	setAttr ".cel[4].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[5].ep" 0.15999999642372131;
	setAttr ".cel[5].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[6].ep" 0.18000000715255737;
	setAttr ".cel[6].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[7].ep" 0.23000000417232513;
	setAttr ".cel[7].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[8].ep" 0.86000001430511475;
	setAttr ".cel[8].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[9].ep" 0.93999999761581421;
	setAttr ".cel[9].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.16 0.16 0.16 ;
createNode place2dTexture -n "StoneRidgeTilesCollarScale";
	rename -uid "4E72BE1D-DD4B-03B2-322F-9DB0E21371DC";
createNode plusMinusAverage -n "StoneRidgeTilesSurface";
	rename -uid "56DF75BD-604F-D43B-0EB6-E7A980BB4656";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneRidgeTilesSurface0";
	rename -uid "2392138D-1C45-CDA1-1E6F-BC9253C2E38F";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneRidgeTilesSurface1";
	rename -uid "7ED300E6-6949-C1F8-8FEB-92AC5E7B4719";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StoneRidgeTilesKilnSkin";
	rename -uid "2F241F4D-0F41-EBB0-8DB6-FF9518F500B0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRidgeTilesKilnSkin0";
	rename -uid "B2AE20C6-FA4D-8C7D-AA98-14811A6F2D64";
	setAttr ".i2" 0.61;
createNode multDL -n "StoneRidgeTilesKilnSkin1";
	rename -uid "5D869A69-6B48-2522-9D96-9499ACBC1A66";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneRidgeTilesKilnSkin2";
	rename -uid "1A44B9DC-5342-DA24-6507-B6A3EB375DD7";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StoneRidgeTilesContour";
	rename -uid "FCAFB0EB-6347-0578-5B34-4F9D2F763E1F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRidgeTilesContour0";
	rename -uid "79D6F29B-E744-53CC-93EE-BDB83E3E7007";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneRidgeTilesContour1";
	rename -uid "43559AAA-DF43-D82E-18CF-4F8D8865AD96";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneRidgeTilesContour2";
	rename -uid "2B06321D-F441-59BF-4053-14A1735C2F2E";
	setAttr ".i2" 0.19;
createNode noise -n "StoneRidgeTilesFirePores";
	rename -uid "F62AD3BA-584A-8748-1730-888419670673";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneRidgeTilesFirePoresScale";
	rename -uid "33548916-E640-028F-24E8-AD9562652866";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.69801331 0.25210571 ;
createNode noise -n "StoneRidgeTilesSlipDrag";
	rename -uid "309A9B73-B845-3B0C-C732-FC8BF2E3CB67";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneRidgeTilesSlipDragScale";
	rename -uid "F410A3D6-9642-7BF3-C038-8DAF39EC29CD";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.55334473 0.72566223 ;
createNode blendColors -n "StoneRidgeTilesExposure";
	rename -uid "70AC51B3-E64F-E505-F7D4-BC9CB0F9F2A3";
createNode plusMinusAverage -n "StoneRidgeTilesBody";
	rename -uid "73F8C2AA-7D49-1FCD-E752-5EA48150B3A7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneRidgeTilesBody0";
	rename -uid "A57A7687-0C47-4864-1CD0-2F9ABFE6C161";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneRidgeTilesBody1";
	rename -uid "68335C58-7744-FB67-C487-60A44294CB67";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneRidgeTilesBody2";
	rename -uid "7ED2AE4F-CD45-E59E-F49F-AAA0E8E0E0D2";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneRidgeTilesRelief";
	rename -uid "32DBFCB6-354B-B692-0284-93B45593737E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneRidgeTilesRelief0";
	rename -uid "6E74BA9A-DD48-4AEC-6A77-59B76BEC3034";
	setAttr ".i2" 0.9644912280701754;
createNode multDL -n "StoneRidgeTilesRelief1";
	rename -uid "A0D96EED-9F4E-0BB5-E626-F89A023ACAD7";
	setAttr ".i2" 0.035508771929824559;
createNode plusMinusAverage -n "StoneRidgeTilesContact";
	rename -uid "2342FFD7-0C4D-5C84-C946-FFB792A54C2E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneRidgeTilesContact0";
	rename -uid "ADE16214-DE44-5B1F-205D-C7AB11569661";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneRidgeTilesContact1";
	rename -uid "EE07E41C-4E47-8022-1D9F-87AD69A600AF";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneRidgeTilesContact2";
	rename -uid "30B08BF0-0C42-57A3-B4D0-589FB58354F1";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneRidgeTilesContact3";
	rename -uid "5DD00419-C041-68B5-F342-4BA95C3EF0F3";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneRidgeTilesScatterRange";
	rename -uid "B85D6B6E-784A-2342-E5D3-17898835A24D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneRidgeTilesScatter";
	rename -uid "49E85FF8-364B-B924-C20B-83AAA0606D6A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.7335 0.7335 0.7335 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode clamp -n "StoneRidgeTilesLinearRange";
	rename -uid "DCD93163-554C-F87D-A3C8-7C8FA297EEB7";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneRidgeTilesPigment";
	rename -uid "E5A61688-694E-0939-8EF5-B6A31AAED4F5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.025186859 0.016807375 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.2195262 0.052860647 0.030713445 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.3662526 0.093058966 0.039546236 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.62396038 0.23839757 0.090841711 ;
createNode bump2d -n "StoneRidgeTilesStrike";
	rename -uid "EF11C52E-A245-F0B9-4EE7-59949580F659";
	setAttr ".bd" 0.56999999284744263;
createNode aiStandardSurface -n "StoneRidgeTiles";
	rename -uid "09192EBB-7B40-812A-F8E1-C192067D6C97";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 45 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 36 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 5.7 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 45 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.71 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.44 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.52 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.87 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Sandy red roofing clay\", \"family\": \"Kiln\", \"finish\": \"handmade\", \"key\": \"RidgeTiles\", \"method\": \"ridge\", \"name\": \"Ridge tiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"522c23 814131 a35638 cf8655\", \"profile\": {\"heightCm\": 36.0, \"inclusionMm\": 2.71, \"reliefMm\": 5.7, \"roughMax\": 0.87, \"roughMin\": 0.52, \"spacingMm\": 45.0, \"toothMm\": 0.44, \"widthCm\": 45.0}, \"source\": \"Ridge tiles\", \"structure\": \"Combed overlap and ribbed collar on the developed ridge\", \"substrate\": \"fired clay\", \"technique\": \"Roll a collar across one end\", \"trade\": \"Kilns and tileworks\", \"uid\": \"f27d0079-54a5-518f-8c58-3f29ad278695\", \"variant\": \"ridge/handmade\"}";
createNode shadingEngine -n "StoneRidgeTilesSG";
	rename -uid "981C4E3D-0E4D-CDF3-C690-E5A4839905B1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "11D6EDCB-3749-969F-CAB6-E29330E87966";
createNode multiplyDivide -n "StoneRidgeTilesReading";
	rename -uid "680B629A-FC48-319D-7978-1D84F0BBD579";
	setAttr ".i1" -type "float3" 0.31373182 0.75430065 1 ;
createNode polyPlane -n "polyPlane12";
	rename -uid "0E0E1669-D94C-43D5-8D7F-9CBD245B03FB";
	setAttr ".w" 45;
	setAttr ".h" 36;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePantilesBisque";
	rename -uid "8C8B79C2-B14D-E5B9-52B3-FE99771A8AEE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 10;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePantilesBisqueScale";
	rename -uid "8B49586D-0146-267D-0F93-4286A2A2CA54";
	setAttr ".of" -type "float2" 0.88108826 0.82476807 ;
createNode noise -n "StonePantilesFlux";
	rename -uid "82683A2A-E048-CBE2-BB98-D090C69802BB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 50;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePantilesFluxScale";
	rename -uid "666F75DC-864F-268F-D660-0387F59E92FA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.39390564 0.70593262 ;
createNode noise -n "StonePantilesDraw";
	rename -uid "C166425D-814B-D16F-BAE3-9A9309CEB7CC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 7;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePantilesDrawScale";
	rename -uid "C86ABD5A-0646-DEAE-8BF8-BFA758C86017";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".of" -type "float2" 0.90969849 0.71130371 ;
createNode ramp -n "StonePantilesRoll";
	rename -uid "53F990D4-AE45-F6A7-7689-81AAAB13E245";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StonePantilesRollScale";
	rename -uid "07E38876-364B-5582-00C1-EF9E9B678A41";
	setAttr ".re" -type "float2" 1 3 ;
createNode multDL -n "StonePantilesRollSwell";
	rename -uid "B8A77391-1144-9FED-0B50-DEA48D3CD666";
	setAttr ".i2" 0.19;
createNode ramp -n "StonePantilesNose";
	rename -uid "C7BC09DA-AE48-3195-E85A-74B87A336A2D";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[4].ep" 0.9660000205039978;
	setAttr ".cel[4].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StonePantilesNoseScale";
	rename -uid "61032C7C-644D-5275-379B-12852783B513";
createNode plusMinusAverage -n "StonePantilesLap";
	rename -uid "C2C12C88-B24E-E287-24FF-38B1E5EFDB4B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePantilesLap0";
	rename -uid "D3C8BF1A-804A-2E41-7DD4-8C8E31B90BCB";
	setAttr ".i2" 0.54;
createNode multDL -n "StonePantilesLap1";
	rename -uid "A0CA52D7-4A47-324F-76BE-5C8875DD86C1";
	setAttr ".i2" 0.46;
createNode plusMinusAverage -n "StonePantilesSurface";
	rename -uid "3F5C0F8D-E548-4D55-824B-21ACF73B3BA1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePantilesSurface0";
	rename -uid "9E4CB8CB-FF4E-BC93-59C0-D882621CD836";
	setAttr ".i2" 0.34;
createNode multDL -n "StonePantilesSurface1";
	rename -uid "66E63058-1A4A-A0F8-F03E-70BC33B366EC";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StonePantilesKilnSkin";
	rename -uid "53506CB2-3E4E-A6EB-2594-80A0D8D7A803";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePantilesKilnSkin0";
	rename -uid "A84650F7-1447-BEA8-D588-CB98C67990F3";
	setAttr ".i2" 0.61;
createNode multDL -n "StonePantilesKilnSkin1";
	rename -uid "33ADF058-294B-1AB4-4744-009D42887124";
	setAttr ".i2" 0.19;
createNode multDL -n "StonePantilesKilnSkin2";
	rename -uid "03E40C17-1E4F-AC75-0692-C9B93E62C8BD";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StonePantilesContour";
	rename -uid "CC06D1CD-4E40-1F01-B245-A092CC922414";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePantilesContour0";
	rename -uid "8726F90D-594B-3082-69B3-998D51C4CC61";
	setAttr ".i2" 0.64;
createNode multDL -n "StonePantilesContour1";
	rename -uid "BBD7B6F4-A044-93FB-7A7A-A99588776293";
	setAttr ".i2" 0.17;
createNode multDL -n "StonePantilesContour2";
	rename -uid "3AF03CC3-C64B-FA63-806A-CDA6E355CCEE";
	setAttr ".i2" 0.19;
createNode noise -n "StonePantilesFirePores";
	rename -uid "DFE0A50E-A049-98A0-C3B7-4193EC70C78E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePantilesFirePoresScale";
	rename -uid "2BC06A09-BC43-6551-A874-6AA4A9938F1C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.97850037 0.92964172 ;
createNode noise -n "StonePantilesSlipDrag";
	rename -uid "BA71D53F-A64F-4FD1-9082-0798C98E279C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePantilesSlipDragScale";
	rename -uid "8FA30F59-6846-DB6C-05B2-C2BD6ABED756";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.022491455 0.66023254 ;
createNode blendColors -n "StonePantilesExposure";
	rename -uid "4BB0D70D-3847-4E2D-ADEA-A2A7A4C72E2E";
createNode plusMinusAverage -n "StonePantilesBody";
	rename -uid "37A490F0-3E48-5B31-A670-F0AA18CF7631";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePantilesBody0";
	rename -uid "9FFA25AB-0040-9789-38F9-74B491E66B67";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePantilesBody1";
	rename -uid "A6211654-2048-11AC-5D0B-66B173F08799";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePantilesBody2";
	rename -uid "51C04071-EF4E-E1A6-A0C7-7496304CFE9C";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePantilesRelief";
	rename -uid "376B6746-754C-26E0-BA8F-19AB258E3C11";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePantilesRelief0";
	rename -uid "F78E2E56-0540-3F75-73BA-69B4BC5FAAA5";
	setAttr ".i2" 0.95911111111111114;
createNode multDL -n "StonePantilesRelief1";
	rename -uid "3F537862-AD47-1DFC-80FE-A2A1CF144068";
	setAttr ".i2" 0.040888888888888884;
createNode plusMinusAverage -n "StonePantilesContact";
	rename -uid "95D98CBF-BF4E-5A2A-9C7A-BB80B2C7D004";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePantilesContact0";
	rename -uid "FFE000BA-AE49-4389-0EAB-459F2B71F56C";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePantilesContact1";
	rename -uid "ED01DF80-A045-C2A5-9A0D-168A6884C17B";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePantilesContact2";
	rename -uid "D2041684-BD4C-4582-9688-14BCE929484A";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePantilesContact3";
	rename -uid "7A30309D-704C-31FF-0367-2795671B3DDA";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePantilesScatterRange";
	rename -uid "134D22E6-2440-9A13-DD5A-66BBAD60C844";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePantilesScatter";
	rename -uid "FD8CA844-E147-3784-8034-54925D652AA0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.73519999 0.73519999 0.73519999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode clamp -n "StonePantilesLinearRange";
	rename -uid "C82E301A-6B49-4EE2-70DA-66890BB6383F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePantilesPigment";
	rename -uid "46B340B0-6243-842D-4090-BF884906C3DA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.029556835 0.019382361 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.27889428 0.063010015 0.030713445 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.45078579 0.11953843 0.049706567 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.25415209 0.097587347 ;
createNode bump2d -n "StonePantilesStrike";
	rename -uid "FDE18CFF-4B46-A70C-EE68-BBA0E1BB8A81";
	setAttr ".bd" 0.36000001430511475;
createNode aiStandardSurface -n "StonePantiles";
	rename -uid "83D8A1BD-C94E-F7BB-FD13-0FB443DE8671";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 36 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 3.6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 82 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.32 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.54 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.86 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Iron-rich clay with coarse sand\", \"family\": \"Kiln\", \"finish\": \"handmade\", \"key\": \"Pantiles\", \"method\": \"pan\", \"name\": \"Pantiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"643026 904731 b3613f d88a58\", \"profile\": {\"heightCm\": 24.0, \"inclusionMm\": 2.4, \"reliefMm\": 3.6, \"roughMax\": 0.86, \"roughMin\": 0.54, \"spacingMm\": 82.0, \"toothMm\": 0.32, \"widthCm\": 36.0}, \"source\": \"Pantiles\", \"structure\": \"Wiped long ribs following the axial roll with an overlap edge\", \"substrate\": \"fired clay\", \"technique\": \"Map U down the extruded pan profile\", \"trade\": \"Kilns and tileworks\", \"uid\": \"87b99a38-92f6-55fc-bbe9-ae6650231ba1\", \"variant\": \"pan/handmade\"}";
createNode shadingEngine -n "StonePantilesSG";
	rename -uid "6A099BB9-D349-CE5A-19D9-B0A5279990AF";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "2708F6CC-1C4C-34EE-63FA-FBAA33FE7BB8";
createNode multiplyDivide -n "StonePantilesReading";
	rename -uid "A700DA98-2247-3BB7-C6EA-01829E5CB750";
	setAttr ".i1" -type "float3" 0.20800045 0.842058 1 ;
createNode polyPlane -n "polyPlane13";
	rename -uid "489E7A72-0C42-BD7B-7A62-9C9FBB2E037C";
	setAttr ".w" 36;
	setAttr ".h" 24;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePlainClayRoofTilesBisque";
	rename -uid "20824B04-C640-3859-7334-F08C54D3C9D1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 19;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePlainClayRoofTilesBisqueScale";
	rename -uid "D7C1BC91-7344-5A62-8306-7392EF7780B7";
	setAttr ".of" -type "float2" 0.52603149 0.46795654 ;
createNode noise -n "StonePlainClayRoofTilesFlux";
	rename -uid "B83B8CF3-FD4B-DCD7-C8E2-FDBA1433E9E4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 38;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePlainClayRoofTilesFluxScale";
	rename -uid "12BE8629-1647-FF71-20D5-7C83D5C654EE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.75079346 0.079147339 ;
createNode noise -n "StonePlainClayRoofTilesDraw";
	rename -uid "DFE68382-6F40-D39E-BD1C-33ABD5F30DFA";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePlainClayRoofTilesDrawScale";
	rename -uid "34C7D253-7744-E25F-75E0-97BE352F2568";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".of" -type "float2" 0.29689026 0.089401245 ;
createNode ramp -n "StonePlainClayRoofTilesRoll";
	rename -uid "E67CA934-B34C-2340-75CB-D9BC525949A2";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StonePlainClayRoofTilesRollScale";
	rename -uid "F7E4C5C6-514D-81CC-4CA1-06BD8AE543CC";
	setAttr ".re" -type "float2" 1 5 ;
createNode multDL -n "StonePlainClayRoofTilesRollSwell";
	rename -uid "336BF084-954D-D273-DA8A-CABB15F17A98";
	setAttr ".i2" 0.19;
createNode ramp -n "StonePlainClayRoofTilesNose";
	rename -uid "8BA11EF5-4746-3F1A-5765-B8AC346C15E7";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[4].ep" 0.9660000205039978;
	setAttr ".cel[4].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StonePlainClayRoofTilesNoseScale";
	rename -uid "16D1F333-FE42-292B-CF49-AA854D3D340D";
createNode plusMinusAverage -n "StonePlainClayRoofTilesLap";
	rename -uid "A2749BAA-324E-4776-3F56-AEBFEB588F26";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePlainClayRoofTilesLap0";
	rename -uid "F2098A3C-F74B-5E9D-5F38-1599FC1ECF57";
	setAttr ".i2" 0.76;
createNode multDL -n "StonePlainClayRoofTilesLap1";
	rename -uid "3FCFFBA7-C14B-F131-1B8A-B9BB95F8C318";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "StonePlainClayRoofTilesSurface";
	rename -uid "05E79B99-B241-BDC3-1BE5-08BE1AE7EAE3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePlainClayRoofTilesSurface0";
	rename -uid "7B0B2A91-BA4F-4FEC-E9B4-699DBCFB328D";
	setAttr ".i2" 0.34;
createNode multDL -n "StonePlainClayRoofTilesSurface1";
	rename -uid "903100B5-EE41-EDD0-8CED-08A74A76D78F";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StonePlainClayRoofTilesKilnSkin";
	rename -uid "8FBB2C9D-704B-3CFF-5BA9-83BC3DF81AA2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePlainClayRoofTilesKilnSkin0";
	rename -uid "9F448D36-CD49-EE2F-1862-3E8F950C0384";
	setAttr ".i2" 0.61;
createNode multDL -n "StonePlainClayRoofTilesKilnSkin1";
	rename -uid "70224991-6F47-2B78-D016-BD8B6F5E3D1F";
	setAttr ".i2" 0.19;
createNode multDL -n "StonePlainClayRoofTilesKilnSkin2";
	rename -uid "EF98474A-F640-EC2F-5982-6499552296D5";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StonePlainClayRoofTilesContour";
	rename -uid "3FF579DE-8A4F-A773-6961-FCA614A246E4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePlainClayRoofTilesContour0";
	rename -uid "91785CC0-6D48-347D-3605-4AA8A25CB0C2";
	setAttr ".i2" 0.64;
createNode multDL -n "StonePlainClayRoofTilesContour1";
	rename -uid "43D507B6-2342-C074-8592-A5993E396186";
	setAttr ".i2" 0.17;
createNode multDL -n "StonePlainClayRoofTilesContour2";
	rename -uid "48E8B29B-CA4C-4635-1480-B386B6457526";
	setAttr ".i2" 0.19;
createNode noise -n "StonePlainClayRoofTilesFirePores";
	rename -uid "9407D98C-954E-1409-A171-0B8D8E958E75";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePlainClayRoofTilesFirePoresScale";
	rename -uid "D2758306-9448-77F5-D8CA-98B093979E1D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.91397095 0.34017944 ;
createNode noise -n "StonePlainClayRoofTilesSlipDrag";
	rename -uid "30D1EB2A-8B47-ED3F-19E1-9DA7CA2F6C1B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePlainClayRoofTilesSlipDragScale";
	rename -uid "4EA3AA80-BF4D-954D-9EB8-E2906CE97FE2";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.52035522 0.57080078 ;
createNode blendColors -n "StonePlainClayRoofTilesExposure";
	rename -uid "E8767197-0C48-905A-38CE-0CB78BF95E38";
createNode plusMinusAverage -n "StonePlainClayRoofTilesBody";
	rename -uid "7BA1BD81-DD44-E432-D53C-22998C697096";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePlainClayRoofTilesBody0";
	rename -uid "E3F0CEE2-194D-66CF-27E0-B782FD7BB9E0";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePlainClayRoofTilesBody1";
	rename -uid "3E1B720E-5A4F-3167-563D-5A99607FDAD9";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePlainClayRoofTilesBody2";
	rename -uid "293C2CEE-6E49-B1DF-6B84-1583A2235AD0";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePlainClayRoofTilesRelief";
	rename -uid "84D7F77D-4E42-14A1-A44A-DCB8D1B6BE54";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePlainClayRoofTilesRelief0";
	rename -uid "F9D0EDD2-AD42-C221-32F6-D3907F989FD7";
	setAttr ".i2" 0.9586;
createNode multDL -n "StonePlainClayRoofTilesRelief1";
	rename -uid "882741A1-CA45-5223-8842-A38FD7005B22";
	setAttr ".i2" 0.041400000000000006;
createNode plusMinusAverage -n "StonePlainClayRoofTilesContact";
	rename -uid "B9061E10-F64E-CA37-4F78-F6BDE2BE9F2D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePlainClayRoofTilesContact0";
	rename -uid "4E3A0B40-7C4F-2524-8068-64979FE575F8";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePlainClayRoofTilesContact1";
	rename -uid "B02AD716-B341-8374-9F2A-9EBD1165606B";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePlainClayRoofTilesContact2";
	rename -uid "48672289-9049-2AF0-1E06-5983CA238BF1";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePlainClayRoofTilesContact3";
	rename -uid "8EA1134B-E142-81B4-5769-A69B47A0BFFB";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePlainClayRoofTilesScatterRange";
	rename -uid "8541BF6B-0F4B-2B89-ED0D-BEBAA92BB86F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePlainClayRoofTilesScatter";
	rename -uid "555DC36E-B548-A2AD-34A3-BFA1263D9B56";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.71740001 0.71740001 0.71740001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
createNode clamp -n "StonePlainClayRoofTilesLinearRange";
	rename -uid "961CA722-AE4B-8444-DAEE-A5A2841104E1";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePlainClayRoofTilesPigment";
	rename -uid "7C42FF32-AA46-68F4-8A65-4A9EF47739EB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.022173885 0.01850022 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.18447499 0.043735031 0.029556835 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.34670407 0.08021982 0.046665087 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.57758045 0.19806932 0.090841711 ;
createNode bump2d -n "StonePlainClayRoofTilesStrike";
	rename -uid "0C8FBC47-644C-A8EA-69BB-87BC662AB0DA";
	setAttr ".bd" 0.30000001192092896;
createNode aiStandardSurface -n "StonePlainClayRoofTiles";
	rename -uid "D1E12B14-8343-7952-2377-0DB7310E33CA";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 26.7 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 16.5 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 3 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 33 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.18 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.27 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.51 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.85 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Red tile clay sanded on the mould\", \"family\": \"Kiln\", \"finish\": \"sandstock\", \"key\": \"PlainClayRoofTiles\", \"method\": \"peg\", \"name\": \"Plain clay roof tiles\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"522925 773b30 9f503d c87b55\", \"profile\": {\"heightCm\": 16.5, \"inclusionMm\": 2.18, \"reliefMm\": 3.0, \"roughMax\": 0.85, \"roughMin\": 0.51, \"spacingMm\": 33.0, \"toothMm\": 0.27, \"widthCm\": 26.7}, \"source\": \"Plain clay roof tiles\", \"structure\": \"Sanded skin with a slightly thickened nose and subtle finger drags\", \"substrate\": \"fired clay\", \"technique\": \"Use the long direction toward the lap\", \"trade\": \"Kilns and tileworks\", \"uid\": \"3f0b554e-a403-56eb-84db-dfcdf42eee13\", \"variant\": \"peg/sandstock\"}";
createNode shadingEngine -n "StonePlainClayRoofTilesSG";
	rename -uid "2A06A45D-484B-16C8-34CA-95AA2F4C67A0";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "A9CC3FF9-9145-D5DC-E778-8D84F712E72C";
createNode multiplyDivide -n "StonePlainClayRoofTilesReading";
	rename -uid "27F0C030-C54A-0EE5-D347-84B053BFD90D";
	setAttr ".i1" -type "float3" 0.14888224 0.84440863 1 ;
createNode polyPlane -n "polyPlane14";
	rename -uid "3B2268F7-4840-CD56-3D4C-F19E2647452C";
	setAttr ".w" 26.7;
	setAttr ".h" 16.5;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneChimneyPotClayBisque";
	rename -uid "15968931-D042-2EFA-DCF4-399D571A366C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 22;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChimneyPotClayBisqueScale";
	rename -uid "D28B83ED-7944-584E-4921-4394C5B78D18";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.19238281 0.21705627 ;
createNode noise -n "StoneChimneyPotClayFlux";
	rename -uid "FF6F52DE-C047-836C-375A-339D5DAB13D2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 99;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChimneyPotClayFluxScale";
	rename -uid "C7CC693E-D244-1926-5824-C696DFC975AD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.91946411 0.62590027 ;
createNode noise -n "StoneChimneyPotClayDraw";
	rename -uid "D01371EE-EA45-CA6C-9CC2-B2B5A37AA0D5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 10;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChimneyPotClayDrawScale";
	rename -uid "6425ACE4-FE44-DBBB-555D-21B8A7EEF5B1";
	setAttr ".re" -type "float2" 1 9 ;
	setAttr ".of" -type "float2" 0.40367126 0.63517761 ;
createNode ramp -n "StoneChimneyPotClayRoll";
	rename -uid "2634CF01-854F-FD27-510F-D18A08E815BC";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StoneChimneyPotClayRollScale";
	rename -uid "288ACDAA-994C-2542-DCD6-55A22A9430B2";
	setAttr ".re" -type "float2" 1 9 ;
createNode multDL -n "StoneChimneyPotClayRollSwell";
	rename -uid "529A267A-3A4B-0531-62DB-A6B82AD27DD9";
	setAttr ".i2" 0.19;
createNode ramp -n "StoneChimneyPotClayCollar";
	rename -uid "598E1684-CB41-BF22-B8BE-178FB84963D3";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[1].ep" 0.045000001788139343;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.068999998271465302;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.10300000011920929;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.14000000059604645;
	setAttr ".cel[4].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[5].ep" 0.15999999642372131;
	setAttr ".cel[5].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[6].ep" 0.18000000715255737;
	setAttr ".cel[6].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[7].ep" 0.23000000417232513;
	setAttr ".cel[7].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[8].ep" 0.86000001430511475;
	setAttr ".cel[8].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[9].ep" 0.93999999761581421;
	setAttr ".cel[9].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.16 0.16 0.16 ;
createNode place2dTexture -n "StoneChimneyPotClayCollarScale";
	rename -uid "93A259D5-1C42-232C-05AB-2CAE50C53497";
createNode plusMinusAverage -n "StoneChimneyPotClaySurface";
	rename -uid "22591E26-FE42-A719-5BB7-709DE0577526";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChimneyPotClaySurface0";
	rename -uid "E65F941A-C741-94F8-944D-C6B2FD91BE99";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneChimneyPotClaySurface1";
	rename -uid "9C766B1E-264A-B7E3-8A87-9E87A7E83F0B";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StoneChimneyPotClayKilnSkin";
	rename -uid "4F0F9502-5E41-89DA-7E8A-2494C576CED2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChimneyPotClayKilnSkin0";
	rename -uid "F30CDE27-8E4E-B450-2179-D4B4A864485A";
	setAttr ".i2" 0.61;
createNode multDL -n "StoneChimneyPotClayKilnSkin1";
	rename -uid "3ECA1A72-AF48-C59D-0999-FDB65D0D0D76";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneChimneyPotClayKilnSkin2";
	rename -uid "F2E46B79-6E4C-C23E-6EBF-11A823D375A2";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StoneChimneyPotClayContour";
	rename -uid "C786EB13-E741-D3DD-5CDB-D5B0AACB0B8A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChimneyPotClayContour0";
	rename -uid "B4E56BEC-944E-D0CB-7D71-1BB96E3E05A8";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneChimneyPotClayContour1";
	rename -uid "1284EFED-E840-1149-FA85-53B4528AC6F0";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneChimneyPotClayContour2";
	rename -uid "2E0F4C5A-7A4F-C921-9C76-F192D3E6CD18";
	setAttr ".i2" 0.19;
createNode noise -n "StoneChimneyPotClayFirePores";
	rename -uid "49E0C792-9042-31A9-8075-7B8E4010EB33";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChimneyPotClayFirePoresScale";
	rename -uid "F16921BD-CE4F-D2CA-ABDD-B2B2254D8226";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.66397095 0.30171204 ;
createNode noise -n "StoneChimneyPotClaySlipDrag";
	rename -uid "47BA7E55-DB4C-245E-E16A-A1B20FC6A38C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChimneyPotClaySlipDragScale";
	rename -uid "71532778-934C-8607-2182-46A44F0CBD38";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.9692688 0.38946533 ;
createNode blendColors -n "StoneChimneyPotClayExposure";
	rename -uid "2B751D09-F141-46D1-4B00-89A8483077AB";
createNode plusMinusAverage -n "StoneChimneyPotClayBody";
	rename -uid "C946BD52-2343-0724-18D9-8EA99C037C74";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChimneyPotClayBody0";
	rename -uid "9D44F4F9-E242-59A5-2FEE-2AB7E526D36F";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneChimneyPotClayBody1";
	rename -uid "30C672B4-4549-C2E6-A44D-2288974C13C6";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneChimneyPotClayBody2";
	rename -uid "0259C869-A045-974C-B432-859A76835D0D";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneChimneyPotClayRelief";
	rename -uid "F3684349-004D-59D8-C7D5-669EE39B3D53";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChimneyPotClayRelief0";
	rename -uid "649BA5B2-D240-ADF7-1934-13AB211934DB";
	setAttr ".i2" 0.95624390243902435;
createNode multDL -n "StoneChimneyPotClayRelief1";
	rename -uid "12A1E92E-6141-61B9-25AB-8F963BF4050B";
	setAttr ".i2" 0.043756097560975614;
createNode plusMinusAverage -n "StoneChimneyPotClayContact";
	rename -uid "2A13F9EE-C54B-020D-C53B-B49117E56430";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChimneyPotClayContact0";
	rename -uid "4CEB8AEC-F443-9958-A371-D49B6A30F3C8";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneChimneyPotClayContact1";
	rename -uid "F7913D91-BA4E-61BF-6B1A-1EBD0DC49744";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneChimneyPotClayContact2";
	rename -uid "27FF9458-2A45-D922-EEF1-1E953A9B88F0";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChimneyPotClayContact3";
	rename -uid "3BCB499C-5742-290D-7CF6-04AB9C64C5FD";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneChimneyPotClayScatterRange";
	rename -uid "EEC63D87-924F-03CD-C551-EC853F1F6BEC";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChimneyPotClayScatter";
	rename -uid "84612381-A34C-1424-E2AE-E2AEB2942451";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.72469997 0.72469997 0.72469997 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
createNode clamp -n "StoneChimneyPotClayLinearRange";
	rename -uid "3A9B3949-C145-06BF-17CA-91A81BA197AB";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChimneyPotClayPigment";
	rename -uid "5ABE9E56-B846-5A47-DB25-53951C1D8AA7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.095307469 0.02121901 0.012983033 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.25818285 0.046665087 0.022173885 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.47932017 0.090841711 0.029556835 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.19461784 0.059511237 ;
createNode bump2d -n "StoneChimneyPotClayStrike";
	rename -uid "B26A4D42-E643-4D81-BEA2-309E1100A7BD";
	setAttr ".bd" 0.40999999642372131;
createNode aiStandardSurface -n "StoneChimneyPotClay";
	rename -uid "420A59E6-B34F-C76C-A1FA-A7AE964429C9";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 40 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 37 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 42 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.86 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.39 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.56 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.83 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Burnt orange chimney clay\", \"family\": \"Kiln\", \"finish\": \"turned\", \"key\": \"ChimneyPotClay\", \"method\": \"pot\", \"name\": \"Chimney pot clay\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"57281e 8b3d29 b85530 d87a45\", \"profile\": {\"heightCm\": 37.0, \"inclusionMm\": 1.86, \"reliefMm\": 4.1, \"roughMax\": 0.83, \"roughMin\": 0.56, \"spacingMm\": 42.0, \"toothMm\": 0.39, \"widthCm\": 40.0}, \"source\": \"Chimney pot clay\", \"structure\": \"Close turning ridges and twin bands at a thrown collar\", \"substrate\": \"fired clay\", \"technique\": \"Map U around the pot\", \"trade\": \"Kilns and tileworks\", \"uid\": \"e8b0b49c-7552-5f53-83e0-55d48ab88274\", \"variant\": \"pot/turned\"}";
createNode shadingEngine -n "StoneChimneyPotClaySG";
	rename -uid "AEE1B35E-A245-B6BB-E0D4-8A8E7D7D8499";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "1A45B2EA-EE4C-47EF-974F-0E96BCEE26B4";
createNode multiplyDivide -n "StoneChimneyPotClayReading";
	rename -uid "6EFA6FF4-0F4E-3C53-9055-4FBA4F59DBC1";
	setAttr ".i1" -type "float3" 0.32812279 0.71464717 1 ;
createNode polyPlane -n "polyPlane15";
	rename -uid "07256B45-7D40-018F-7111-E2A95830C502";
	setAttr ".w" 40;
	setAttr ".h" 37;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneSlipwareBisque";
	rename -uid "49630951-A44A-3AE6-057C-4FBA78983CE4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 16;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSlipwareBisqueScale";
	rename -uid "88C45BF3-AB4A-79D2-191C-18AA4B3AE3D8";
	setAttr ".of" -type "float2" 0.42829895 0.37466431 ;
createNode noise -n "StoneSlipwareFlux";
	rename -uid "3A35F623-0F4C-1DAF-689D-5BAD9439A626";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 68;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSlipwareFluxScale";
	rename -uid "0EB34A16-734A-9E50-A99B-74BF481D58F4";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.370224 0.95094299 ;
createNode noise -n "StoneSlipwareTrail";
	rename -uid "8A834A61-D34D-1A2D-BC6B-7D91697F5A34";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSlipwareTrailScale";
	rename -uid "F66612CD-8D4E-C332-0DBD-2F899545BAD9";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.15724182 0.44490051 ;
createNode ramp -n "StoneSlipwareCombed";
	rename -uid "14B9A10C-F142-4EAF-4C14-169CB5BB4BA0";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.4699999988079071;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.68999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[6].ep" 0.72000002861022949;
	setAttr ".cel[6].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[7].ep" 0.79000002145767212;
	setAttr ".cel[7].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.14 0.14 0.14 ;
createNode place2dTexture -n "StoneSlipwareCombedScale";
	rename -uid "8B0FF6B6-2848-788E-81AF-28831FC75236";
	setAttr ".re" -type "float2" 1 5 ;
createNode multDL -n "StoneSlipwareCombedSwell";
	rename -uid "EC43D874-4B40-7A4E-3676-988DC5F79A76";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "StoneSlipwareEnamel";
	rename -uid "70E7160F-4E40-96E6-248D-169C56059EBB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSlipwareEnamel0";
	rename -uid "9B4FFD3A-7243-8C62-32E7-B18CCA11125D";
	setAttr ".i2" 0.58;
createNode multDL -n "StoneSlipwareEnamel1";
	rename -uid "ECB250A4-154E-E2E1-73E8-99A3D7C46608";
	setAttr ".i2" 0.32000000000000006;
createNode multDL -n "StoneSlipwareEnamel2";
	rename -uid "85DB6132-0640-BDEB-F063-D8BEA748719C";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneSlipwareBead";
	rename -uid "D346F2B5-FD40-4B33-3FFB-D7899BA95B8C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSlipwareBead0";
	rename -uid "9AB44E4E-D34D-1BAD-EC36-C4987D8BE04C";
	setAttr ".i2" 0.16000000000000003;
createNode multDL -n "StoneSlipwareBead1";
	rename -uid "56D4D10E-1C41-4A72-A00F-C180C482C0A2";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneSlipwareBead2";
	rename -uid "00B8B3D4-4743-51A4-E64D-2A84249F05F3";
	setAttr ".i2" 0.2;
createNode noise -n "StoneSlipwareFirePores";
	rename -uid "E3B0BE37-724D-0802-0F73-BDB5AE179CA6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSlipwareFirePoresScale";
	rename -uid "A28B7868-4D43-398A-F5C8-FA8B09522E06";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.0047149658 0.2023468 ;
createNode noise -n "StoneSlipwareSlipDrag";
	rename -uid "E52FBB09-E24D-AB62-914E-E681C62D1AB2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSlipwareSlipDragScale";
	rename -uid "669B074B-B34F-4121-8F0A-9AB47F02CBE0";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.53977966 0.13427734 ;
createNode blendColors -n "StoneSlipwareExposure";
	rename -uid "87958D21-6D4A-B519-4A71-7FBAFD322872";
createNode plusMinusAverage -n "StoneSlipwareBody";
	rename -uid "7D4E2B89-D64A-9B2E-25EC-499E9A3BF867";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSlipwareBody0";
	rename -uid "15A72506-9040-8C54-5CD6-C9BE933ACBD8";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneSlipwareBody1";
	rename -uid "4D435372-EE48-74C3-CB7C-DCBFC211CC68";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneSlipwareBody2";
	rename -uid "E1EE6C7C-D04E-8F60-C6F7-5FA4A745C484";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneSlipwareRelief";
	rename -uid "9C8463EC-9E44-4A09-7BBB-30A5FA8646C5";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSlipwareRelief0";
	rename -uid "B5EB11BF-4D40-E57A-3D17-0CB5BE317325";
	setAttr ".i2" 0.94102564102564101;
createNode multDL -n "StoneSlipwareRelief1";
	rename -uid "CDAFF99C-2143-97C7-FBBB-A9BB343B868D";
	setAttr ".i2" 0.05897435897435898;
createNode plusMinusAverage -n "StoneSlipwareContact";
	rename -uid "CB718F65-E84A-5718-C2ED-86BB18371859";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSlipwareContact0";
	rename -uid "A2D99894-0344-EEC6-5458-6F8594BF54BC";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneSlipwareContact1";
	rename -uid "193CCEA1-0045-7F16-8FC8-60824D97EF68";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneSlipwareContact2";
	rename -uid "60A775EE-0848-9A69-9553-C092A41AA9C5";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSlipwareContact3";
	rename -uid "0936E8B2-974C-99CC-8179-7ABC3B35E0F5";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneSlipwareScatterRange";
	rename -uid "EF7238DC-DC46-A7E7-CAD7-7185F0C8EC70";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSlipwareScatter";
	rename -uid "31A18648-7F4B-BA3F-C903-479DCFE8308E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.3186 0.3186 0.3186 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
createNode clamp -n "StoneSlipwareLinearRange";
	rename -uid "75554CF2-7546-6188-9B90-1A9D15419BD4";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSlipwarePigment";
	rename -uid "59907B6F-D242-CEF1-A782-72A860E4D007";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.059511237 0.017641954 0.0091340588 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.2158605 0.064803265 0.013702083 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.52711511 0.28744084 0.066625938 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.8713671 0.69387174 0.35640013 ;
createNode bump2d -n "StoneSlipwareStrike";
	rename -uid "6EDC6AF4-CF4B-F46D-F327-A3BADA95F0F9";
	setAttr ".bd" 0.15600000321865082;
createNode aiStandardSurface -n "StoneSlipware";
	rename -uid "D2FB2745-2148-0DA1-C0CE-99AF390F0185";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 16 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.56 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 34 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.18 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.2 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.42 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Warm red earthenware and pale slip\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"Slipware\", \"method\": \"slip\", \"name\": \"Slipware\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"452418 80481f c09249 f0d9a1\", \"profile\": {\"heightCm\": 16.0, \"inclusionMm\": 1.18, \"reliefMm\": 1.56, \"roughMax\": 0.42, \"roughMin\": 0.16, \"spacingMm\": 34.0, \"toothMm\": 0.2, \"widthCm\": 24.0}, \"source\": \"Slipware\", \"structure\": \"Pale trailed waves raised over a ground of brown slip\", \"substrate\": \"fired clay\", \"technique\": \"Trail light slip under a clear glaze\", \"trade\": \"Kilns and tileworks\", \"uid\": \"80f26eed-bf12-53bc-b500-e401bffc9152\", \"variant\": \"slip/glaze\"}";
createNode shadingEngine -n "StoneSlipwareSG";
	rename -uid "71ADC206-3F4F-4746-88A9-5E9CAA1CB8CB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "324DE3C7-DA4A-8847-5751-5FA37D9607C3";
createNode multiplyDivide -n "StoneSlipwareReading";
	rename -uid "2AE7DDCE-E94C-ABA3-8148-0EBFA4F0B820";
	setAttr ".i1" -type "float3" 0.56572825 0.37407705 1 ;
createNode polyPlane -n "polyPlane16";
	rename -uid "D0EFD68A-B347-6DFD-698B-3DA203F0BD0F";
	setAttr ".w" 24;
	setAttr ".h" 16;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneLeadGlazedEarthenwareBisque";
	rename -uid "D30F9EA5-6B43-828D-45A6-50B568FF27E4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 12;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneLeadGlazedEarthenwareBisqueScale";
	rename -uid "6142004D-1541-4212-914C-53AA7E685A61";
	setAttr ".of" -type "float2" 0.35861206 0.37762451 ;
createNode noise -n "StoneLeadGlazedEarthenwareFlux";
	rename -uid "4715778A-E743-3994-13EF-2AA1804FDF96";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 31;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneLeadGlazedEarthenwareFluxScale";
	rename -uid "50745296-6B40-5045-FF4A-0EBB7FDAD4FD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.69075012 0.4793396 ;
createNode ramp -n "StoneLeadGlazedEarthenwareThrow";
	rename -uid "68734F9C-4C4B-257F-C34C-149DEBB901F2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.73000001907348633;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
createNode place2dTexture -n "StoneLeadGlazedEarthenwareThrowScale";
	rename -uid "14CD491E-4F4B-82C4-86F1-13A29B1C5F75";
	setAttr ".re" -type "float2" 1 4 ;
createNode multDL -n "StoneLeadGlazedEarthenwareThrowSwell";
	rename -uid "06714BA6-EC43-55F9-BEFF-90A86E5CE3DF";
	setAttr ".i2" 0.09;
createNode plusMinusAverage -n "StoneLeadGlazedEarthenwareEnamel";
	rename -uid "C6F73C06-A140-FC35-E1B8-B9B8C2912D5F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneLeadGlazedEarthenwareEnamel0";
	rename -uid "1FD40362-244F-AB5C-85F3-548A51A00959";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneLeadGlazedEarthenwareEnamel1";
	rename -uid "58CDC8CF-544D-F09A-6DF7-F9AF6C85AC34";
	setAttr ".i2" 0.59000000000000008;
createNode multDL -n "StoneLeadGlazedEarthenwareEnamel2";
	rename -uid "8C28D868-D145-1869-E99F-C69D7A47F644";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneLeadGlazedEarthenwareBead";
	rename -uid "DB1EB87F-8C46-B48A-BBC6-868A74AF5D56";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneLeadGlazedEarthenwareBead0";
	rename -uid "4B4D6496-6D4E-AAC7-0948-B7BEC0F55A12";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneLeadGlazedEarthenwareBead1";
	rename -uid "B12B9092-D741-77C6-DC78-768AE5BC2155";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneLeadGlazedEarthenwareBead2";
	rename -uid "0B05E228-AF4A-33F7-DA63-C5A2BEFBF49E";
	setAttr ".i2" 0.2;
createNode noise -n "StoneLeadGlazedEarthenwareFirePores";
	rename -uid "D0EDEFB1-A241-660A-EA20-859D98915A4D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneLeadGlazedEarthenwareFirePoresScale";
	rename -uid "DFF224C3-BB43-F4D7-1B82-DABF2C11F5B7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.31291199 0.38250732 ;
createNode noise -n "StoneLeadGlazedEarthenwareSlipDrag";
	rename -uid "8A1B26AE-3743-DD00-D592-4AAE7EB43393";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneLeadGlazedEarthenwareSlipDragScale";
	rename -uid "BA7FF0C6-A546-52B1-CBEB-97BBCB9D2527";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.57269287 0.42118835 ;
createNode blendColors -n "StoneLeadGlazedEarthenwareExposure";
	rename -uid "FF4572BC-764E-6AA5-8B65-50A9385ABC7F";
createNode plusMinusAverage -n "StoneLeadGlazedEarthenwareBody";
	rename -uid "7305E5BE-174A-923B-EEC7-2EB22FFDE1E6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneLeadGlazedEarthenwareBody0";
	rename -uid "7BB97F1F-3842-1049-4A2B-6EA2F2C30F1F";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneLeadGlazedEarthenwareBody1";
	rename -uid "AACFC73B-7243-8C99-B16A-449AB674A75F";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneLeadGlazedEarthenwareBody2";
	rename -uid "CA6D584B-E348-2D62-39E7-09A078415AC3";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneLeadGlazedEarthenwareRelief";
	rename -uid "84A17046-D241-9204-4F82-1488B98B74D4";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneLeadGlazedEarthenwareRelief0";
	rename -uid "79F4AC65-764C-23A7-8F7B-72B409447F9E";
	setAttr ".i2" 0.90345679012345681;
createNode multDL -n "StoneLeadGlazedEarthenwareRelief1";
	rename -uid "E49A7EEC-594D-2C9F-BA6E-3E8AB25A1C9F";
	setAttr ".i2" 0.096543209876543204;
createNode plusMinusAverage -n "StoneLeadGlazedEarthenwareContact";
	rename -uid "92759875-7F40-CE2D-DC90-AB9667A3A210";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneLeadGlazedEarthenwareContact0";
	rename -uid "540925BF-434C-9F07-CDBF-36BA6030B2D4";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneLeadGlazedEarthenwareContact1";
	rename -uid "061DE0D4-EB47-8CDA-D991-5DA52840CCEB";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneLeadGlazedEarthenwareContact2";
	rename -uid "34EC4F9E-E642-50BC-7FC2-469EB1B1828B";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneLeadGlazedEarthenwareContact3";
	rename -uid "44A4D8A3-3749-2AAB-56B1-F5A834884D77";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneLeadGlazedEarthenwareScatterRange";
	rename -uid "52057A23-2B40-4FB2-2511-AFA37FB405DA";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneLeadGlazedEarthenwareScatter";
	rename -uid "35E92949-D144-4303-F26D-3BBF3BDD41FE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.26809999 0.26809999 0.26809999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
createNode clamp -n "StoneLeadGlazedEarthenwareLinearRange";
	rename -uid "FEE2682E-0346-4B46-AC4C-39B161FB0B6E";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneLeadGlazedEarthenwarePigment";
	rename -uid "18D412ED-0D44-50B9-FADC-8D94C0BD16D8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.08021982 0.017641954 0.0091340588 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.30498731 0.061246052 0.012286488 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.19806932 0.030713445 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.76052451 0.40724021 0.088655584 ;
createNode bump2d -n "StoneLeadGlazedEarthenwareStrike";
	rename -uid "3CC08A6B-7743-3BF1-47CC-19BD567C24FE";
	setAttr ".bd" 0.081000000238418579;
createNode aiStandardSurface -n "StoneLeadGlazedEarthenware";
	rename -uid "641A0089-624D-C8DA-E463-FC84759B43C4";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 10 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.81 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.61 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.17 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.35 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Red body under amber lead glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"LeadGlazedEarthenware\", \"method\": \"lead\", \"name\": \"Lead-glazed earthenware\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"502418 96461d c37b31 e2ab54\", \"profile\": {\"heightCm\": 10.0, \"inclusionMm\": 1.61, \"reliefMm\": 0.81, \"roughMax\": 0.35, \"roughMin\": 0.14, \"spacingMm\": 28.0, \"toothMm\": 0.17, \"widthCm\": 15.0}, \"source\": \"Lead-glazed earthenware\", \"structure\": \"Warm thin high spots grading to dark pooling channels\", \"substrate\": \"fired clay\", \"technique\": \"Throw and coat with amber glaze\", \"trade\": \"Kilns and tileworks\", \"uid\": \"66a8fd62-b568-532a-bb9f-70a587332006\", \"variant\": \"lead/glaze\"}";
createNode shadingEngine -n "StoneLeadGlazedEarthenwareSG";
	rename -uid "48210004-6444-AB04-5F63-67A1A1AE48E3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "9284523C-AD44-E388-09C3-9F8C6C35C0DE";
createNode multiplyDivide -n "StoneLeadGlazedEarthenwareReading";
	rename -uid "EDA7003C-6543-0ADF-9A39-B289FFAFF66E";
	setAttr ".i1" -type "float3" 0.54471916 0.26734963 1 ;
createNode polyPlane -n "polyPlane17";
	rename -uid "B9273949-854E-2CB5-9E35-7884376F3CC3";
	setAttr ".w" 15;
	setAttr ".h" 10;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePorcelainBisque";
	rename -uid "B7A72777-FA43-6F31-7E16-5FB954B6A5A3";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 34;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePorcelainBisqueScale";
	rename -uid "0FA712F2-2749-7F6C-DE06-00B242D1F68C";
	setAttr ".of" -type "float2" 0.67984009 0.22731018 ;
createNode noise -n "StonePorcelainFlux";
	rename -uid "CDDDB085-5742-999D-B339-319D03145E18";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 79;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePorcelainFluxScale";
	rename -uid "2A47C257-B247-7D5B-33AF-CD965B8741A3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.94761658 0.50892639 ;
createNode ramp -n "StonePorcelainThrow";
	rename -uid "3EAE5B87-6749-716F-7073-17A0FCC99B81";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.73000001907348633;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
createNode place2dTexture -n "StonePorcelainThrowScale";
	rename -uid "CEF7FBE7-BC4C-0236-787E-649E8ADDECE2";
	setAttr ".re" -type "float2" 1 11 ;
createNode multDL -n "StonePorcelainThrowSwell";
	rename -uid "78025F7B-4748-BC23-0BA5-15B66E7AC3A4";
	setAttr ".i2" 0.09;
createNode plusMinusAverage -n "StonePorcelainEnamel";
	rename -uid "BD3746E4-3E45-3BFA-B537-04AD1880B552";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePorcelainEnamel0";
	rename -uid "343A2CEA-6145-D4A4-9F23-16A9B4F837BA";
	setAttr ".i2" 0.14;
createNode multDL -n "StonePorcelainEnamel1";
	rename -uid "2C4E9663-C345-C8F0-4729-60BD92612C8B";
	setAttr ".i2" 0.76;
createNode multDL -n "StonePorcelainEnamel2";
	rename -uid "A035E8A5-B64A-DA01-849A-B6ADE3C0F5F4";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StonePorcelainBead";
	rename -uid "28819DD1-4745-A62B-7E04-F98AA2A6DAF9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePorcelainBead0";
	rename -uid "B62AE399-F947-6807-E32F-3299B7AAAC44";
	setAttr ".i2" 0.52;
createNode multDL -n "StonePorcelainBead1";
	rename -uid "9EF1F863-3E49-3F6D-659E-EFA1614C72CC";
	setAttr ".i2" 0.28;
createNode multDL -n "StonePorcelainBead2";
	rename -uid "41532106-FE41-7290-1B19-AB9EA6892EB8";
	setAttr ".i2" 0.2;
createNode noise -n "StonePorcelainFirePores";
	rename -uid "3AAAE6EA-714F-42E7-68E2-08A2E4361F8A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePorcelainFirePoresScale";
	rename -uid "D218A409-224B-5B48-1649-9ABCF90BA9CD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.58148193 0.063461304 ;
createNode noise -n "StonePorcelainSlipDrag";
	rename -uid "72FE52DA-4C4C-8309-B9A7-03B1C22BE717";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePorcelainSlipDragScale";
	rename -uid "95CA0EC5-F84E-C4D2-DE4B-9192D93D3095";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.8626709 0.037384033 ;
createNode blendColors -n "StonePorcelainExposure";
	rename -uid "0A35DEF2-C84B-97CE-C49F-238E64672A58";
createNode plusMinusAverage -n "StonePorcelainBody";
	rename -uid "F2E4DB34-8E42-299E-E42E-09B1E6E407F6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePorcelainBody0";
	rename -uid "756EB01A-F64C-F970-89EE-C99117A279C6";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePorcelainBody1";
	rename -uid "8BFD4226-5649-7793-7532-DBBEB1DB373D";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePorcelainBody2";
	rename -uid "0A533F09-8D43-D718-BFC6-FFBC6B1BEF8E";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePorcelainRelief";
	rename -uid "2541A9BA-A64A-33FE-86CF-A7990CAD9388";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePorcelainRelief0";
	rename -uid "36439720-B845-A747-2EA1-33A9DC919001";
	setAttr ".i2" 0.78;
createNode multDL -n "StonePorcelainRelief1";
	rename -uid "98A51600-8745-C407-F457-A5A413EA6264";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "StonePorcelainContact";
	rename -uid "BEFEED67-BC4B-CCD6-87D3-EB89800A8BF9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePorcelainContact0";
	rename -uid "276C744B-6547-10E1-384C-4B82452364A9";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePorcelainContact1";
	rename -uid "7FF80DED-3D45-5207-02BD-BC842916D564";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePorcelainContact2";
	rename -uid "CF5D372B-3C45-C064-92AA-E38E38394721";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePorcelainContact3";
	rename -uid "D2B8FF8B-5745-5255-2791-428ECCD9FCDB";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePorcelainScatterRange";
	rename -uid "DFBD3156-4D4D-23DA-F76B-80873EBACD59";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePorcelainScatter";
	rename -uid "14E237F7-CC44-5016-314D-2CB7E59A8C97";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.1732 0.1732 0.1732 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.1 0.1 0.1 ;
createNode clamp -n "StonePorcelainLinearRange";
	rename -uid "2967DEBC-064B-4EE6-2F33-8BA9170CB08C";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePorcelainPigment";
	rename -uid "CC8A651E-A647-D457-61A1-1982E70F7685";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.32314321 0.33245152 0.35153261 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.56471151 0.59061885 0.63075715 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.76052451 0.79129791 0.81484658 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.90466118 0.92158186 0.89626938 ;
createNode bump2d -n "StonePorcelainStrike";
	rename -uid "AA91E3DF-B741-A991-009D-479FA73CB208";
	setAttr ".bd" 0.02199999988079071;
createNode aiStandardSurface -n "StonePorcelain";
	rename -uid "55282F30-AD40-D975-2E91-5294617843F2";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 9 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 8.2 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.57 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.12 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.1 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Vitrified pale kaolin body and clear glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"Porcelain\", \"method\": \"porcelain\", \"name\": \"Porcelain\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"9a9ca0 c6cad0 e2e6e9 f4f6f3\", \"profile\": {\"heightCm\": 9.0, \"inclusionMm\": 0.57, \"reliefMm\": 0.22, \"roughMax\": 0.22, \"roughMin\": 0.1, \"spacingMm\": 8.2, \"toothMm\": 0.12, \"widthCm\": 12.0}, \"source\": \"Porcelain\", \"structure\": \"Cool white fine skin with a delicate thrown line\", \"substrate\": \"fired clay\", \"technique\": \"Glost a thrown body\", \"trade\": \"Kilns and tileworks\", \"uid\": \"390353d3-bce8-5275-8c03-4cf2a6746896\", \"variant\": \"porcelain/glaze\"}";
createNode shadingEngine -n "StonePorcelainSG";
	rename -uid "FFF6C4ED-CE4C-35D3-E51A-1CA7E0D9BC49";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "D830FA4F-C342-7383-5C0A-488BC38B6996";
createNode multiplyDivide -n "StonePorcelainReading";
	rename -uid "A72389D3-904F-7B89-A962-C38D1700C5C9";
	setAttr ".i1" -type "float3" 0.4394266 0.19091436 1 ;
createNode polyPlane -n "polyPlane18";
	rename -uid "648BDC2D-E149-DF74-FCDE-BEAAD3A7C8AE";
	setAttr ".w" 12;
	setAttr ".h" 9;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneBoneChinaBisque";
	rename -uid "C4240FE4-2540-4044-72BD-50A66A30DF7A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 28;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBoneChinaBisqueScale";
	rename -uid "5CD5DD23-AF4D-1CD5-D3C4-AAA53FE11C60";
	setAttr ".of" -type "float2" 0.2592926 0.54301453 ;
createNode noise -n "StoneBoneChinaFlux";
	rename -uid "881EBD61-494A-73B0-547A-84A241068589";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 83;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBoneChinaFluxScale";
	rename -uid "DBFF34CA-754C-9230-376D-F0845B678B39";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.04473877 0.51838684 ;
createNode ramp -n "StoneBoneChinaMoulding";
	rename -uid "DBD9A1A1-4E4F-0411-6EA9-4ABCE7D08277";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.065999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 0.15000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 0.23999999463558197;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[5].ep" 0.30000001192092896;
	setAttr ".cel[5].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[6].ep" 0.55000001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[7].ep" 0.72000002861022949;
	setAttr ".cel[7].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[8].ep" 0.87000000476837158;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[9].ep" 0.93000000715255737;
	setAttr ".cel[9].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "StoneBoneChinaMouldingScale";
	rename -uid "8237F559-554B-D6C8-2ED3-30810A341FFC";
	setAttr ".re" -type "float2" 1 9 ;
createNode ramp -n "StoneBoneChinaRim";
	rename -uid "4AEC6AAC-A049-7054-EE7A-87AD8953B531";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode place2dTexture -n "StoneBoneChinaRimScale";
	rename -uid "4F1993BA-E243-7473-0B7D-67BA9D796BF5";
createNode blendColors -n "StoneBoneChinaLining";
	rename -uid "301EE660-DB43-B1D5-0226-AEB26D59C6FF";
	setAttr ".c2" -type "float3" 0.47999999 0 1 ;
createNode plusMinusAverage -n "StoneBoneChinaPool";
	rename -uid "EE785D41-CA40-7F5E-C797-67962FC339C5";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBoneChinaPool0";
	rename -uid "862E0822-5C4E-45CC-14F8-BB99D2525F97";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneBoneChinaPool1";
	rename -uid "189AD445-614C-DF67-EF0C-9A84812F14DE";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneBoneChinaColouredSlip";
	rename -uid "A2BA71B0-3340-80C3-4C5A-9BB93C48F961";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBoneChinaColouredSlip0";
	rename -uid "AF4E6616-8C45-A806-73D5-6899BD078E38";
	setAttr ".i2" 0.73;
createNode multDL -n "StoneBoneChinaColouredSlip1";
	rename -uid "7440F117-9349-3212-2704-BEAB84BD1813";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneBoneChinaColouredSlip2";
	rename -uid "5953BFF8-4E4B-0895-755D-8797B550E72A";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneBoneChinaGlost";
	rename -uid "6C7C79F5-E843-C437-3F77-EB8C39585C24";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBoneChinaGlost0";
	rename -uid "ED7FF998-9448-BD5E-73D0-FFB3F3645090";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneBoneChinaGlost1";
	rename -uid "C529FE85-E749-8639-62E7-C387921C615C";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneBoneChinaGlost2";
	rename -uid "37B3B8A4-F840-A900-BF0E-4DBF73876D7D";
	setAttr ".i2" 0.16;
createNode noise -n "StoneBoneChinaFirePores";
	rename -uid "71373F04-8A49-8362-A7FC-F6B73FBD7F3C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBoneChinaFirePoresScale";
	rename -uid "E1A02BC8-9542-88B9-3392-A3BE2393223F";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.36639404 0.43214417 ;
createNode noise -n "StoneBoneChinaSlipDrag";
	rename -uid "A9BF19DE-A04D-C635-54B2-748669F18BC6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBoneChinaSlipDragScale";
	rename -uid "5EA52230-EB42-5E0C-2926-1486AD3A4B02";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.44465637 0.14903259 ;
createNode blendColors -n "StoneBoneChinaExposure";
	rename -uid "FA5CCD35-4F4B-C9E3-C65E-52A8A4699805";
createNode plusMinusAverage -n "StoneBoneChinaBody";
	rename -uid "2D0BBEDA-CD46-9FD4-9616-3283F21588BE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBoneChinaBody0";
	rename -uid "77A61ADD-7F40-1170-F1AF-FEB0BDDC1962";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneBoneChinaBody1";
	rename -uid "5E59ABCC-9448-0991-2AEA-8AAE8B530D66";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneBoneChinaBody2";
	rename -uid "773D1258-D441-0ECE-C7F8-478B39496F63";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneBoneChinaRelief";
	rename -uid "00842EA6-DA44-44D9-B2CC-F4A2B5C29184";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBoneChinaRelief0";
	rename -uid "8A39ED17-8647-A18D-BCC9-2283A6F9D865";
	setAttr ".i2" 0.84666666666666668;
createNode multDL -n "StoneBoneChinaRelief1";
	rename -uid "23276C9A-E74B-24CA-ABC7-E5B36D0A5F87";
	setAttr ".i2" 0.15333333333333338;
createNode plusMinusAverage -n "StoneBoneChinaContact";
	rename -uid "7185948E-334B-C405-1FFD-A9B87A410BC6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBoneChinaContact0";
	rename -uid "B5007F7E-6C4B-171D-0137-10B8312DA6EB";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBoneChinaContact1";
	rename -uid "8691EE7F-E345-2772-5F38-5884A3D82A82";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneBoneChinaContact2";
	rename -uid "43FB894D-4446-E8CE-DA28-0C9A4F6952B1";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBoneChinaContact3";
	rename -uid "3F841759-A149-45F9-498E-92B71222C251";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneBoneChinaScatterRange";
	rename -uid "A4B94A21-6449-D034-3313-25BA8808F5A0";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBoneChinaScatter";
	rename -uid "E311B655-144B-5584-B346-DD9E4B7293F3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.1893 0.1893 0.1893 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.11 0.11 0.11 ;
createNode clamp -n "StoneBoneChinaLinearRange";
	rename -uid "E3785F21-5A49-2098-826D-1EB479C9363F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBoneChinaPigment";
	rename -uid "627EDDF5-8D4F-4A1F-8ADE-048DA7D3798E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.42326766 0.3277781 0.20155625 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.68668532 0.58407843 0.42869049 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.8796224 0.79129791 0.65837485 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.98225057 0.92158186 0.838799 ;
createNode bump2d -n "StoneBoneChinaStrike";
	rename -uid "5F949637-1641-4330-EAA5-86887B231249";
	setAttr ".bd" 0.041999999433755875;
createNode aiStandardSurface -n "StoneBoneChina";
	rename -uid "D92ECC2F-7F4C-2AB9-5554-21B387E6CA64";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 16 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.42 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.72 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.11 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Bone ash china with clear glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"BoneChina\", \"method\": \"bone\", \"name\": \"Bone china\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"ae9b7c d8c9af f1e6d4 fdf6ec\", \"profile\": {\"heightCm\": 12.0, \"inclusionMm\": 0.72, \"reliefMm\": 0.42, \"roughMax\": 0.24, \"roughMin\": 0.11, \"spacingMm\": 13.0, \"toothMm\": 0.14, \"widthCm\": 16.0}, \"source\": \"Bone china\", \"structure\": \"Ivory ground with fine concentric mould beads\", \"substrate\": \"fired clay\", \"technique\": \"Fire a fine ridged rim\", \"trade\": \"Kilns and tileworks\", \"uid\": \"60796c3e-fbc7-5902-815d-0bed15a36dfd\", \"variant\": \"bone/glaze\"}";
createNode shadingEngine -n "StoneBoneChinaSG";
	rename -uid "244901C9-394C-336E-B2AF-218827D4C2C0";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "8937724B-5D46-27B3-4543-999D56373B05";
createNode multiplyDivide -n "StoneBoneChinaReading";
	rename -uid "107A854E-9442-B44D-5FF9-A8BEEC7ECB34";
	setAttr ".i1" -type "float3" 0.14057043 0.23531997 1 ;
createNode polyPlane -n "polyPlane19";
	rename -uid "67DBCCBB-324F-C4A3-E784-AD92EDE0B9F7";
	setAttr ".w" 16;
	setAttr ".h" 12;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneIronstoneChinaBisque";
	rename -uid "1A172241-5742-54FF-4D99-ABBE7005C742";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 15;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneIronstoneChinaBisqueScale";
	rename -uid "C950847A-2344-C067-AE95-2D83833D4CFE";
	setAttr ".of" -type "float2" 0.85241699 0.54560852 ;
createNode noise -n "StoneIronstoneChinaFlux";
	rename -uid "818F099D-1A41-A702-71A3-E5B342A42147";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 75;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneIronstoneChinaFluxScale";
	rename -uid "54E0D673-1B41-D257-CB8D-98A5472F55DF";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.25628662 0.80282593 ;
createNode ramp -n "StoneIronstoneChinaMoulding";
	rename -uid "C55A3B58-994D-618D-1212-2D9EBE4C3ED1";
	setAttr ".in" 2;
	setAttr -s 10 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[4].ep" 0.20999999344348907;
	setAttr ".cel[4].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[5].ep" 0.25999999046325684;
	setAttr ".cel[5].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[6].ep" 0.28999999165534973;
	setAttr ".cel[6].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[7].ep" 0.36000001430511475;
	setAttr ".cel[7].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[8].ep" 0.38999998569488525;
	setAttr ".cel[8].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[9].ep" 1;
	setAttr ".cel[9].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
createNode place2dTexture -n "StoneIronstoneChinaMouldingScale";
	rename -uid "BFF723FE-E643-81F3-8054-22BCD0978381";
createNode plusMinusAverage -n "StoneIronstoneChinaPool";
	rename -uid "BFD656E4-E64D-5CE6-9A44-13808EA5A975";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneIronstoneChinaPool0";
	rename -uid "7722A8C7-404C-7549-6486-00AC5F93AB6E";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneIronstoneChinaPool1";
	rename -uid "506AB3A1-7949-E6BC-65BE-3DA85693B306";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneIronstoneChinaColouredSlip";
	rename -uid "785FF8C0-D647-8FAC-284C-4A91998AF492";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneIronstoneChinaColouredSlip0";
	rename -uid "C5385A45-CF48-5813-96D5-0BACADEE92B6";
	setAttr ".i2" 0.21999999999999997;
createNode multDL -n "StoneIronstoneChinaColouredSlip1";
	rename -uid "CEAEAF22-F648-C3A9-6805-65AFD25E0D20";
	setAttr ".i2" 0.68;
createNode multDL -n "StoneIronstoneChinaColouredSlip2";
	rename -uid "1FF01A9F-3B45-F333-640E-96998DF556C1";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneIronstoneChinaGlost";
	rename -uid "1AED25DA-1C46-5423-F808-F585EC7E7D95";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneIronstoneChinaGlost0";
	rename -uid "44EF3FD3-634D-1E42-4104-5DA8ECF1C819";
	setAttr ".i2" 0.09;
createNode multDL -n "StoneIronstoneChinaGlost1";
	rename -uid "60CF46F6-4A44-BCEE-FC3C-64AB1801C813";
	setAttr ".i2" 0.75;
createNode multDL -n "StoneIronstoneChinaGlost2";
	rename -uid "37F7BE10-8E45-93C7-6507-738416B4C05F";
	setAttr ".i2" 0.16;
createNode noise -n "StoneIronstoneChinaFirePores";
	rename -uid "2130FF97-A34A-15DD-D0DA-C3A9421B8AA6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneIronstoneChinaFirePoresScale";
	rename -uid "BA380151-BC42-9A36-2F05-2CB14AE52DDD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 8 ;
	setAttr ".of" -type "float2" 0.77365112 0.52041626 ;
createNode noise -n "StoneIronstoneChinaSlipDrag";
	rename -uid "4E7A0BBB-EF4E-68F8-7067-289311364A6D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneIronstoneChinaSlipDragScale";
	rename -uid "06BDFFC0-B044-CFCE-DB64-759161A6A582";
	setAttr ".re" -type "float2" 3 6 ;
	setAttr ".of" -type "float2" 0.54711914 0.70132446 ;
createNode blendColors -n "StoneIronstoneChinaExposure";
	rename -uid "37AA873B-C74C-6205-1611-C397B548BFD3";
createNode plusMinusAverage -n "StoneIronstoneChinaBody";
	rename -uid "27F4629D-BB43-53B4-B882-83AFCA55256A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneIronstoneChinaBody0";
	rename -uid "FB2733FF-E749-E715-3839-E3A075931765";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneIronstoneChinaBody1";
	rename -uid "D5E151EE-4E4B-D161-C7EB-1481720169BD";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneIronstoneChinaBody2";
	rename -uid "F631E9A2-8F4A-F842-9B96-C3AE97CDD6EF";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneIronstoneChinaRelief";
	rename -uid "B6F4A48E-2A4E-2B18-8A75-D7861A239A41";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneIronstoneChinaRelief0";
	rename -uid "CEA49307-7C43-9634-E67E-B09214A0D920";
	setAttr ".i2" 0.85;
createNode multDL -n "StoneIronstoneChinaRelief1";
	rename -uid "A618DCF0-CC49-7F03-BD39-CC8A1FE0F1C8";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "StoneIronstoneChinaContact";
	rename -uid "3A0B7670-CD44-24B2-358F-E7962CCCCFC4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneIronstoneChinaContact0";
	rename -uid "59CBB19E-B244-CBB4-5266-44BDCA6EF5F5";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneIronstoneChinaContact1";
	rename -uid "BD5D58C4-1743-53EF-5F68-38BD9E33F8D2";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneIronstoneChinaContact2";
	rename -uid "AA25CDD9-D84D-BEBB-4668-41812BE6C8FB";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneIronstoneChinaContact3";
	rename -uid "1FFF2DD3-CC48-19C2-C97C-ED9F605BE7C5";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneIronstoneChinaScatterRange";
	rename -uid "9A2680DE-8C4A-578E-1964-6F9589CD2F44";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneIronstoneChinaScatter";
	rename -uid "5993F261-D947-073D-DFE6-23B279F25A18";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.2237 0.2237 0.2237 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.12 0.12 0.12 ;
createNode clamp -n "StoneIronstoneChinaLinearRange";
	rename -uid "E4493075-994A-C9C1-FB27-20A62B50EB52";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneIronstoneChinaPigment";
	rename -uid "974B7A9E-9E42-78E7-BDB1-0DA54909C311";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.013702083 0.036889449 0.082282707 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.036889449 0.08021982 0.18782078 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.58407843 0.57112485 0.48514995 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.80695224 0.78353781 0.67244315 ;
createNode bump2d -n "StoneIronstoneChinaStrike";
	rename -uid "04C47225-1C47-7873-8DAC-028A0CCEE25E";
	setAttr ".bd" 0.046000000089406967;
createNode aiStandardSurface -n "StoneIronstoneChina";
	rename -uid "9347CC77-D644-97FF-E71E-81967A45BE08";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 21 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.46 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.86 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.15 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.12 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.29 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Thick pale earthenware with cobalt decoration\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"IronstoneChina\", \"method\": \"ironstone\", \"name\": \"Ironstone china\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"1f3651 365078 c9c7b9 e8e5d6\", \"profile\": {\"heightCm\": 13.0, \"inclusionMm\": 0.86, \"reliefMm\": 0.46, \"roughMax\": 0.29, \"roughMin\": 0.12, \"spacingMm\": 32.0, \"toothMm\": 0.15, \"widthCm\": 21.0}, \"source\": \"Ironstone china\", \"structure\": \"Paired cobalt bands under smooth glaze\", \"substrate\": \"fired clay\", \"technique\": \"Apply two underglaze bands\", \"trade\": \"Kilns and tileworks\", \"uid\": \"06cd9b5e-ef84-53fc-9dd6-0604af34a8f2\", \"variant\": \"ironstone/glaze\"}";
createNode shadingEngine -n "StoneIronstoneChinaSG";
	rename -uid "E165B70F-AB42-4D2A-9B69-A1AEBFE23337";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "E34004B4-0341-32C9-0DA6-EAA51CFC4CB5";
createNode multiplyDivide -n "StoneIronstoneChinaReading";
	rename -uid "2BB02255-A949-6236-F811-AE8ADD277CD6";
	setAttr ".i1" -type "float3" 0.52133679 0.22146764 1 ;
createNode polyPlane -n "polyPlane20";
	rename -uid "1D008DB1-2F47-BCE2-E760-BC86D3EC6D14";
	setAttr ".w" 21;
	setAttr ".h" 13;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneParianWareBisque";
	rename -uid "167D4057-D543-0DF0-2CF0-3F875DA93D98";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 36;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneParianWareBisqueScale";
	rename -uid "546968C8-B143-5738-AE09-BDBE040D1611";
	setAttr ".of" -type "float2" 0.089431763 0.43074036 ;
createNode noise -n "StoneParianWareFlux";
	rename -uid "70ADEEB7-AF41-9626-9964-54A267283825";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 113;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneParianWareFluxScale";
	rename -uid "CEF9947C-DF4C-3A48-053E-FFB9A6ABCFBA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.35926819 0.40531921 ;
createNode ramp -n "StoneParianWareMoulding";
	rename -uid "110C7896-9346-7EA2-F141-08BBA83C94B0";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "StoneParianWareMouldingScale";
	rename -uid "15672DCF-874F-516C-5504-3D9C942AF9F9";
	setAttr ".re" -type "float2" 1 12 ;
createNode plusMinusAverage -n "StoneParianWarePool";
	rename -uid "D4AD2919-6446-01F7-6969-9CBBA881318C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneParianWarePool0";
	rename -uid "4A125675-5D4A-43E7-61F8-039945BE7DFF";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneParianWarePool1";
	rename -uid "47F6A1AF-AE48-9C23-D874-94ABE1302226";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneParianWareColouredSlip";
	rename -uid "C6E30459-7E4C-3A37-9F0E-D587B7FDD8FC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneParianWareColouredSlip0";
	rename -uid "A67BCF1F-B841-59C3-D12B-1BBE8B31DFDC";
	setAttr ".i2" 0.73;
createNode multDL -n "StoneParianWareColouredSlip1";
	rename -uid "665911A4-B74E-CC91-2F56-4699F255761C";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneParianWareColouredSlip2";
	rename -uid "CE639D8A-7344-CA78-F00F-3CB049D59B30";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneParianWareGlost";
	rename -uid "304AEA13-C440-E36A-859C-C881D784D4D1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneParianWareGlost0";
	rename -uid "367DECE3-3346-99EE-3D8D-558E10C53321";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneParianWareGlost1";
	rename -uid "03D918A0-4244-5ED2-4DF2-B583CB898DC0";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneParianWareGlost2";
	rename -uid "4051F978-CD4A-94BD-13C2-A5B8371A532F";
	setAttr ".i2" 0.16;
createNode noise -n "StoneParianWareFirePores";
	rename -uid "6A60D228-F045-5E26-4636-2A8B4DB7D6B9";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneParianWareFirePoresScale";
	rename -uid "065CD72B-FB49-7EE9-F44A-D5B3E450E8CC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.57226562 0.78889465 ;
createNode noise -n "StoneParianWareSlipDrag";
	rename -uid "18228141-9C45-2443-93A2-77B8AF8E85CB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneParianWareSlipDragScale";
	rename -uid "EEC22DF6-1744-5C68-59D7-5D9C074BAD67";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.36012268 0.085174561 ;
createNode blendColors -n "StoneParianWareExposure";
	rename -uid "D251A783-8840-B136-9547-1594A1DA3896";
createNode plusMinusAverage -n "StoneParianWareBody";
	rename -uid "7A3DE955-304D-4233-5F4B-A68CE03BEFF5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneParianWareBody0";
	rename -uid "23185F70-A345-0CB5-FACD-9BB796F82D76";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneParianWareBody1";
	rename -uid "A10F66DB-2842-71F8-B9AE-5DA86E1F5C99";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneParianWareBody2";
	rename -uid "DD007FC9-334C-580B-9C3A-3797CA286D9B";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneParianWareRelief";
	rename -uid "669EE851-F641-4B08-12E1-3386BCD17A57";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneParianWareRelief0";
	rename -uid "A23AAC9B-104F-992F-3675-88A347B862B0";
	setAttr ".i2" 0.93204545454545451;
createNode multDL -n "StoneParianWareRelief1";
	rename -uid "E4E39E48-3E4A-5FF8-D895-8BBAF2E81AC9";
	setAttr ".i2" 0.067954545454545462;
createNode plusMinusAverage -n "StoneParianWareContact";
	rename -uid "880D61BE-E741-3E66-5CDC-E6A30FF7BC01";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneParianWareContact0";
	rename -uid "A41F93E7-F345-96B4-C289-209E92579B10";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneParianWareContact1";
	rename -uid "252AA323-0D4F-26E8-F86D-70A7711A73F6";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneParianWareContact2";
	rename -uid "BBF377EE-4141-24D5-99A4-43BFC0046896";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneParianWareContact3";
	rename -uid "1C711027-C841-0817-5589-928558587C66";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneParianWareScatterRange";
	rename -uid "AAFDACEC-5B43-DD1B-AB5B-E08E41F56F15";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneParianWareScatter";
	rename -uid "30151107-E74E-4BC4-3C64-528D28B8F680";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.5108 0.5108 0.5108 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.34 0.34 0.34 ;
createNode clamp -n "StoneParianWareLinearRange";
	rename -uid "D01F410B-9246-2880-1BF4-819F34EE79B8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneParianWarePigment";
	rename -uid "7C3CCD76-3E40-B749-C859-75A572B153B5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.28744084 0.23455058 0.18116425 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.53327638 0.43965718 0.31854677 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.7529422 0.67244315 0.52099556 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.90466118 0.84687322 0.70837575 ;
createNode bump2d -n "StoneParianWareStrike";
	rename -uid "0B4D3B20-F048-1CD6-11E4-C3907D50991E";
	setAttr ".bd" 0.087999999523162842;
createNode aiStandardSurface -n "StoneParianWare";
	rename -uid "9EDEA7EF-DF45-594A-6910-0BBB0A5E2CCE";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 14 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 11 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.88 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 8.9 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.47 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.34 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.62 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Unglazed statuary porcelain\", \"family\": \"Kiln\", \"finish\": \"biscuit\", \"key\": \"ParianWare\", \"method\": \"parian\", \"name\": \"Parian ware\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"928576 c1b199 e1d6bf f4eddb\", \"profile\": {\"heightCm\": 11.0, \"inclusionMm\": 0.47, \"reliefMm\": 0.88, \"roughMax\": 0.62, \"roughMin\": 0.34, \"spacingMm\": 8.9, \"toothMm\": 0.13, \"widthCm\": 14.0}, \"source\": \"Parian ware\", \"structure\": \"Ivory satin relief cut in restrained convex reeds\", \"substrate\": \"fired clay\", \"technique\": \"Press a narrow ribbed statuary return\", \"trade\": \"Kilns and tileworks\", \"uid\": \"7ed959b1-f236-5fd1-a666-d2f35cf1d438\", \"variant\": \"parian/biscuit\"}";
createNode shadingEngine -n "StoneParianWareSG";
	rename -uid "0F7064EC-C949-B06B-42C1-739E6B66A26D";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "80DEBA03-B748-9959-DB02-8AA7D31AAE07";
createNode multiplyDivide -n "StoneParianWareReading";
	rename -uid "1647D135-E049-23EB-4FF7-DD8A71F11CCC";
	setAttr ".i1" -type "float3" 0.28691062 0.51019752 1 ;
createNode polyPlane -n "polyPlane21";
	rename -uid "0EE14A71-534A-E856-4A73-8E91BFA05991";
	setAttr ".w" 14;
	setAttr ".h" 11;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneMajolicaBisque";
	rename -uid "D0F09FA6-B54D-0BE0-2DCB-33B9BA0C3CAC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 14;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMajolicaBisqueScale";
	rename -uid "26872BE0-B342-05C1-5097-2EB356C3894D";
	setAttr ".of" -type "float2" 0.44207764 0.49476624 ;
createNode noise -n "StoneMajolicaFlux";
	rename -uid "A2A488EF-6B47-D247-BD05-EAA9D01AA5C9";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 63;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMajolicaFluxScale";
	rename -uid "5620C812-E248-BC08-B88F-C68167277AC3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.21611023 0.47305298 ;
createNode ramp -n "StoneMajolicaShield";
	rename -uid "996991CC-2545-BED0-6EBC-B392F748B436";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StoneMajolicaShieldScale";
	rename -uid "11E8D027-D844-535A-DF4D-9CA5547DD727";
	setAttr ".re" -type "float2" 6 4 ;
createNode ramp -n "StoneMajolicaScale";
	rename -uid "240215C8-2C43-3024-AA3A-B2A8E43D8108";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[2].ep" 0.40999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.17 0.17 0.17 ;
createNode place2dTexture -n "StoneMajolicaScaleScale";
	rename -uid "95A2CAD7-254B-193E-A8A7-58AE1BE6296D";
	setAttr ".re" -type "float2" 6 4 ;
createNode plusMinusAverage -n "StoneMajolicaLozenge";
	rename -uid "96856235-9344-4BC1-E6AC-008E8A99B24C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneMajolicaLozenge0";
	rename -uid "F3B15736-5141-FF7C-E245-AAA4476480C1";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneMajolicaLozenge1";
	rename -uid "D6004E1F-974A-2E76-2378-8F8A4B53001B";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StoneMajolicaEnamel";
	rename -uid "1EC66BFA-5942-5C5A-1BBC-9E957827EEAF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMajolicaEnamel0";
	rename -uid "EDA193E1-9A4E-872A-4BCF-F7BF2FA7EBFA";
	setAttr ".i2" 0.48;
createNode multDL -n "StoneMajolicaEnamel1";
	rename -uid "C24D1700-6041-8D3C-E0CA-B4A46C6FFE97";
	setAttr ".i2" 0.42000000000000004;
createNode multDL -n "StoneMajolicaEnamel2";
	rename -uid "6DBDAC41-1B4B-D759-FAF6-EA94C376127E";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneMajolicaBead";
	rename -uid "6017D981-484E-FF44-5826-8F90EC62ABF1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMajolicaBead0";
	rename -uid "25467B36-6E42-39F9-4BDE-0885315593BC";
	setAttr ".i2" 0.080000000000000071;
createNode multDL -n "StoneMajolicaBead1";
	rename -uid "59645276-A242-8455-B471-82AD03BC8ECF";
	setAttr ".i2" 0.72;
createNode multDL -n "StoneMajolicaBead2";
	rename -uid "63AA74DB-A540-AABD-2705-55B673554C2A";
	setAttr ".i2" 0.2;
createNode noise -n "StoneMajolicaFirePores";
	rename -uid "3702D5EF-7545-CFB5-E4EF-D9991622C9F6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMajolicaFirePoresScale";
	rename -uid "B2514BBF-1944-F783-D6BC-CA97F85FED19";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.42352295 0.83024597 ;
createNode noise -n "StoneMajolicaSlipDrag";
	rename -uid "B12C621D-7B43-76EB-AD54-04831EFE94AF";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMajolicaSlipDragScale";
	rename -uid "D412CF6D-7246-D748-6166-43AFC09CF839";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.82862854 0.85986328 ;
createNode blendColors -n "StoneMajolicaExposure";
	rename -uid "6FA6DFEC-CA4C-AA7F-C07B-F6BFB077D42C";
createNode plusMinusAverage -n "StoneMajolicaBody";
	rename -uid "1035F9DB-ED4E-9830-0FF9-6BA4FA98B7B3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMajolicaBody0";
	rename -uid "F014660D-B742-6D7E-2B78-08A7A6F98D3F";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneMajolicaBody1";
	rename -uid "976ED132-E84F-62F5-9ADB-08A5201E665A";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneMajolicaBody2";
	rename -uid "ADDDCF55-C247-C9B1-C250-F2BC8D07064B";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneMajolicaRelief";
	rename -uid "ED24A573-4D41-D95F-CB7D-02BE92D493D4";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneMajolicaRelief0";
	rename -uid "E959C4F0-C443-CB29-5345-AA94C0EECAA1";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneMajolicaRelief1";
	rename -uid "09279171-8043-2C70-2D55-218B7D89FFA2";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneMajolicaContact";
	rename -uid "DD51C1BD-FD40-00B6-2550-36ADE90690C6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneMajolicaContact0";
	rename -uid "0A2C98B6-F648-76D2-D705-97A4F8610C73";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneMajolicaContact1";
	rename -uid "B7AA0748-3640-78AE-1CD6-8F9D7370E69E";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneMajolicaContact2";
	rename -uid "F7063C69-324E-7DE5-CF53-BF94D7E585A8";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneMajolicaContact3";
	rename -uid "F005085B-8F45-F219-C02E-94851CB58F3E";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneMajolicaScatterRange";
	rename -uid "C426AE10-0645-B2B9-9D73-948CBB4A8566";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMajolicaScatter";
	rename -uid "DC7EE6D6-804D-E504-446D-7288D905CC21";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.2764 0.2764 0.2764 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
createNode clamp -n "StoneMajolicaLinearRange";
	rename -uid "0C5D5AEB-F140-C207-8BEB-359529527708";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMajolicaPigment";
	rename -uid "0121E982-9E4E-6D3B-0640-CFB905A1E74F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0065120906 0.034339808 0.022173885 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.026241222 0.10702311 0.045186203 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.30054379 0.17144111 0.026241222 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.70837575 0.40724021 0.072271854 ;
createNode bump2d -n "StoneMajolicaStrike";
	rename -uid "D1CBA9EC-5A45-5C06-E6E1-10BCC1DE051C";
	setAttr ".bd" 0.44600000977516174;
createNode aiStandardSurface -n "StoneMajolica";
	rename -uid "F3A1B417-FF4B-C18F-4FBF-6AAAD8246B95";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.46 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 39 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.34 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.37 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Moulded ceramic with green and honey glazes\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"Majolica\", \"method\": \"majolica\", \"name\": \"Majolica\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"133429 2d5c3c 95732d dbab4c\", \"profile\": {\"heightCm\": 17.0, \"inclusionMm\": 1.34, \"reliefMm\": 4.46, \"roughMax\": 0.37, \"roughMin\": 0.13, \"spacingMm\": 39.0, \"toothMm\": 0.22, \"widthCm\": 24.0}, \"source\": \"Majolica\", \"structure\": \"Raised overlapping lozenges carrying pooled colour\", \"substrate\": \"fired clay\", \"technique\": \"Pick out moulded scales in two glazes\", \"trade\": \"Kilns and tileworks\", \"uid\": \"280476e9-57d6-5b10-a023-f3f8d1bf420b\", \"variant\": \"majolica/glaze\"}";
createNode shadingEngine -n "StoneMajolicaSG";
	rename -uid "A8A88457-F042-81FD-8735-0C8E71F90ECD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "FE24A5C9-654F-A330-22BE-78AE99082EDD";
createNode multiplyDivide -n "StoneMajolicaReading";
	rename -uid "C9690A44-EE48-412E-8A23-559AAA19C7E3";
	setAttr ".i1" -type "float3" 0.1326918 0.35350847 1 ;
createNode polyPlane -n "polyPlane22";
	rename -uid "AA6D5132-7D4A-04C4-A2E8-5F80B98A1D49";
	setAttr ".w" 24;
	setAttr ".h" 17;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneCreamwareBisque";
	rename -uid "C0B039C5-B346-917D-1874-0AA3F853250A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 20;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCreamwareBisqueScale";
	rename -uid "E10EFC19-6E42-6597-D410-72AE9A337ACA";
	setAttr ".of" -type "float2" 0.63320923 0.16517639 ;
createNode noise -n "StoneCreamwareFlux";
	rename -uid "09919755-AA42-37B0-169B-8E863DA4B36A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 72;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCreamwareFluxScale";
	rename -uid "8C7F5A1E-FE42-D482-932E-69B644A36525";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.10430908 0.57595825 ;
createNode ramp -n "StoneCreamwareMoulding";
	rename -uid "B8557983-E944-0365-070F-CFB6513DAB0C";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.065999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 0.15000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 0.23999999463558197;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[5].ep" 0.30000001192092896;
	setAttr ".cel[5].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[6].ep" 0.55000001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[7].ep" 0.72000002861022949;
	setAttr ".cel[7].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[8].ep" 0.87000000476837158;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[9].ep" 0.93000000715255737;
	setAttr ".cel[9].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "StoneCreamwareMouldingScale";
	rename -uid "7ABAA397-324B-AB0A-263F-1DAF44AEA189";
createNode ramp -n "StoneCreamwareRim";
	rename -uid "8A233974-5341-7F11-38A6-DAAD1FB1EC0E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode place2dTexture -n "StoneCreamwareRimScale";
	rename -uid "66BF0968-9E47-E5E0-A5C9-1E9EE707B591";
createNode blendColors -n "StoneCreamwareLining";
	rename -uid "C957C519-0045-7891-A91E-F6A8F58ED8D6";
	setAttr ".c2" -type "float3" 0.47999999 0 1 ;
createNode plusMinusAverage -n "StoneCreamwarePool";
	rename -uid "F3A7B327-4449-B00E-877F-67817E8BB528";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCreamwarePool0";
	rename -uid "0D2CBE94-5E42-7473-C3DC-69A4774620FC";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneCreamwarePool1";
	rename -uid "51E5C3D8-A24F-77A0-91E4-0E8569D5605D";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneCreamwareColouredSlip";
	rename -uid "6A9CBC62-3A42-7E84-7C26-47A62EDAC268";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamwareColouredSlip0";
	rename -uid "C9ED2DFA-B048-A1C7-7F86-9292F99EB1C3";
	setAttr ".i2" 0.73;
createNode multDL -n "StoneCreamwareColouredSlip1";
	rename -uid "8AEA9A0B-A547-199E-EA37-ED85500C2C5D";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneCreamwareColouredSlip2";
	rename -uid "061E0FFA-6D46-0C3F-D044-92BAD84AEFCA";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneCreamwareGlost";
	rename -uid "9C0E5D41-CF47-EF80-8A3B-4B9EA2251639";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamwareGlost0";
	rename -uid "4291DFC9-E14F-A14E-7F56-5BADA8AFBDB4";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneCreamwareGlost1";
	rename -uid "B8E9C988-CD4A-B609-300D-BDACC36EE6E9";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneCreamwareGlost2";
	rename -uid "8F7C3A1F-8D45-8E5A-3D70-B2B3BC03B841";
	setAttr ".i2" 0.16;
createNode noise -n "StoneCreamwareFirePores";
	rename -uid "8DDEB506-D049-9F94-40F4-AEBCB789F31D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCreamwareFirePoresScale";
	rename -uid "31DB7C42-4C41-5F39-9BC3-48A626D3F160";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.50680542 0.993927 ;
createNode noise -n "StoneCreamwareSlipDrag";
	rename -uid "9FAE96F9-364D-EA4E-2D09-ACADF3BF3F24";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCreamwareSlipDragScale";
	rename -uid "CB92679D-0F43-7BA2-B7D0-9E918E97637D";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.57363892 0.29257202 ;
createNode blendColors -n "StoneCreamwareExposure";
	rename -uid "827CB27A-7445-10FA-D9AF-A1B2AD82BED9";
createNode plusMinusAverage -n "StoneCreamwareBody";
	rename -uid "D1CE34F0-A94C-337E-755A-B3A228629012";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCreamwareBody0";
	rename -uid "72E82FA9-E746-C0D5-3994-8F8C1677675A";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneCreamwareBody1";
	rename -uid "234D2665-E042-9DA9-ED7A-2CBBE0E72B4B";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneCreamwareBody2";
	rename -uid "62C66B91-2741-2F37-7D5B-4BAEEE06D174";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneCreamwareRelief";
	rename -uid "90AFDB2A-624E-568F-CFCD-E198793CB788";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCreamwareRelief0";
	rename -uid "9795AF21-1F4D-C70D-E7C6-08AC83F61668";
	setAttr ".i2" 0.92999999999999994;
createNode multDL -n "StoneCreamwareRelief1";
	rename -uid "2FEC7BD0-2F41-D0DA-97C6-7F8BEC5A9449";
	setAttr ".i2" 0.07;
createNode plusMinusAverage -n "StoneCreamwareContact";
	rename -uid "E9AF6AE4-5F4E-8F81-5B1F-2289189CD488";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCreamwareContact0";
	rename -uid "73F936F8-0C45-CB8A-F5AC-D8AF3F21C498";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneCreamwareContact1";
	rename -uid "EED23DE9-B847-708B-6BB7-CABD38D8B38B";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneCreamwareContact2";
	rename -uid "80037ACF-5A41-1DE1-7937-3D9398F0D9A7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCreamwareContact3";
	rename -uid "20974E61-9344-C82D-ABA5-DEA54F14B77E";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneCreamwareScatterRange";
	rename -uid "3D1B79BC-EF4D-CD00-FAF7-18AF58A1C670";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCreamwareScatter";
	rename -uid "154026A0-B140-581F-4ED6-2D907C2847BA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.2254 0.2254 0.2254 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
createNode clamp -n "StoneCreamwareLinearRange";
	rename -uid "64746A9E-C948-5EBD-CC67-4AB8826B0230";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCreamwarePigment";
	rename -uid "BF38E528-EE47-49AF-8051-CBADF2EFA664";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.34191442 0.23839757 0.11697067 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.56471151 0.41788507 0.20507874 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.77582222 0.65837485 0.41788507 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92158186 0.81484658 0.60382736 ;
createNode bump2d -n "StoneCreamwareStrike";
	rename -uid "7D3053B6-694A-92D1-72CF-FEB7466E84F3";
	setAttr ".bd" 0.092000000178813934;
createNode aiStandardSurface -n "StoneCreamware";
	rename -uid "ABC50183-2B4F-E541-C0C0-338B905ABF3B";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.92 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.83 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.28 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Cream refined earthenware under clear glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"Creamware\", \"method\": \"cream\", \"name\": \"Creamware\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"9e8660 c6ad7d e4d4ad f6e9cc\", \"profile\": {\"heightCm\": 12.0, \"inclusionMm\": 0.83, \"reliefMm\": 0.92, \"roughMax\": 0.28, \"roughMin\": 0.14, \"spacingMm\": 17.0, \"toothMm\": 0.14, \"widthCm\": 15.0}, \"source\": \"Creamware\", \"structure\": \"Subtle cream glaze and a moulded edge with a fine bead\", \"substrate\": \"fired clay\", \"technique\": \"Press a cream border\", \"trade\": \"Kilns and tileworks\", \"uid\": \"4261ec82-a7fc-5cbd-8f5d-378924b54117\", \"variant\": \"cream/glaze\"}";
createNode shadingEngine -n "StoneCreamwareSG";
	rename -uid "3F03FCFE-2E47-A8BF-D107-96B973DAF8E1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "4FBF62C1-934A-1658-BA18-A0B6A72F2317";
createNode multiplyDivide -n "StoneCreamwareReading";
	rename -uid "7251EA68-E249-05BD-A965-789A9B8602E8";
	setAttr ".i1" -type "float3" 0.3250984 0.22498858 1 ;
createNode polyPlane -n "polyPlane23";
	rename -uid "78CE84C0-514F-4911-9519-98B0CE5C3556";
	setAttr ".w" 15;
	setAttr ".h" 12;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneMouldedCableBrickBisque";
	rename -uid "E33F292C-E044-B356-943A-74A74A7DD6C5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 10;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMouldedCableBrickBisqueScale";
	rename -uid "2AFCA1FF-2B4C-8035-A687-B88290F6ACE8";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.12545776 0.71264648 ;
createNode noise -n "StoneMouldedCableBrickFlux";
	rename -uid "F13F4044-944B-5023-A946-9C9BD8062B21";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 31;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMouldedCableBrickFluxScale";
	rename -uid "A8122887-534A-A616-1E52-408AB107C98F";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 2 ;
	setAttr ".of" -type "float2" 0.2162323 0.63330078 ;
createNode ramp -n "StoneMouldedCableBrickMoulding";
	rename -uid "8B8CD470-734B-FA9F-A9BD-BB800D792000";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.065999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 0.15000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 0.23999999463558197;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[5].ep" 0.30000001192092896;
	setAttr ".cel[5].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[6].ep" 0.55000001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[7].ep" 0.72000002861022949;
	setAttr ".cel[7].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[8].ep" 0.87000000476837158;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[9].ep" 0.93000000715255737;
	setAttr ".cel[9].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "StoneMouldedCableBrickMouldingScale";
	rename -uid "894F7798-0D45-CD56-4D7E-DDA9358D264C";
	setAttr ".re" -type "float2" 1 3 ;
createNode plusMinusAverage -n "StoneMouldedCableBrickPool";
	rename -uid "2FD4395C-FD40-C56C-DD01-A3A0B67C6FFB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneMouldedCableBrickPool0";
	rename -uid "13267284-C845-C4EB-3859-E6B543431EA4";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneMouldedCableBrickPool1";
	rename -uid "ECEED96D-344B-9B0D-E41D-1881744D9D7B";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneMouldedCableBrickColouredSlip";
	rename -uid "290FCC8E-B348-F6D3-F628-898DCA872D04";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMouldedCableBrickColouredSlip0";
	rename -uid "78DDB7DD-084F-D65B-3E15-D4B87F6449BC";
	setAttr ".i2" 0.73;
createNode multDL -n "StoneMouldedCableBrickColouredSlip1";
	rename -uid "BADDCF8A-264B-DBE7-583B-D5BDA616188E";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneMouldedCableBrickColouredSlip2";
	rename -uid "0BEE0DA4-8A49-7CCA-679E-F4879C38CDC3";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneMouldedCableBrickGlost";
	rename -uid "6E07A9FE-0E46-BEB9-7D86-36BB20A46A8B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMouldedCableBrickGlost0";
	rename -uid "81C854D2-9F40-5C49-AF4E-6495CABF652C";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneMouldedCableBrickGlost1";
	rename -uid "211ADC3E-7E4E-221B-562D-61BBFFF82B20";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneMouldedCableBrickGlost2";
	rename -uid "D58F3E6A-BC43-5EB5-C040-1CB2CF074716";
	setAttr ".i2" 0.16;
createNode noise -n "StoneMouldedCableBrickFirePores";
	rename -uid "D6A63535-A44F-993D-F14E-6AAA978F1A42";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMouldedCableBrickFirePoresScale";
	rename -uid "F8144A1B-1447-C10E-8A0C-7888271ACBE8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 2 ;
	setAttr ".of" -type "float2" 0.35643005 0.68669128 ;
createNode noise -n "StoneMouldedCableBrickSlipDrag";
	rename -uid "759EA604-A54E-7154-5268-80B4DDA491B3";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMouldedCableBrickSlipDragScale";
	rename -uid "5BB0F864-B140-2C98-D1D1-728901B623F1";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.16374207 0.17669678 ;
createNode blendColors -n "StoneMouldedCableBrickExposure";
	rename -uid "00540354-0545-9E2E-451C-C1B9EA263767";
createNode plusMinusAverage -n "StoneMouldedCableBrickBody";
	rename -uid "0CE6D044-1343-3C2C-E542-B68A4D2BAB61";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMouldedCableBrickBody0";
	rename -uid "BD129B24-FD4B-E263-C706-94951CBD2D7C";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneMouldedCableBrickBody1";
	rename -uid "A846763B-B948-211D-82CB-82A2E5270341";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneMouldedCableBrickBody2";
	rename -uid "648DF41C-C64B-F704-FA52-95811A9F3804";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneMouldedCableBrickRelief";
	rename -uid "7C2783A7-8B41-CA8B-D969-D9868EBEB20F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneMouldedCableBrickRelief0";
	rename -uid "740D068A-7547-D93B-8C93-60A36177907C";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneMouldedCableBrickRelief1";
	rename -uid "FECF5CAF-C844-1CAA-ED84-06977363A44D";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneMouldedCableBrickContact";
	rename -uid "C1CED9AE-2947-3E68-3CB3-97AB724EDA46";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneMouldedCableBrickContact0";
	rename -uid "5BF9F301-174E-123B-E213-CABA3F8DF290";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneMouldedCableBrickContact1";
	rename -uid "32A53F05-7F42-550D-EE69-38AC76DCE2E4";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneMouldedCableBrickContact2";
	rename -uid "9B45545C-6844-3023-248C-8880D365E9B7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneMouldedCableBrickContact3";
	rename -uid "870F111B-9B45-63AF-AA71-508E158B32ED";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneMouldedCableBrickScatterRange";
	rename -uid "78BF4EC4-A446-5327-7662-8D84884AF3B3";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMouldedCableBrickScatter";
	rename -uid "327B2AA6-0640-FBEF-6F3E-8888AB30F04A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.67519999 0.67519999 0.67519999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
createNode clamp -n "StoneMouldedCableBrickLinearRange";
	rename -uid "CE4FFC3B-9145-07C9-0DBF-63A4307ED08B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMouldedCableBrickPigment";
	rename -uid "21CD6EC4-9048-9584-6FE9-61B1A7193812";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.10224173 0.01850022 0.011612245 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.23455058 0.035601314 0.02121901 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.39157248 0.064803265 0.034339808 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.63075715 0.19120169 0.082282707 ;
createNode bump2d -n "StoneMouldedCableBrickStrike";
	rename -uid "77397C1F-D94F-3E57-4E66-EE854B330CED";
	setAttr ".bd" 0.51999998092651367;
createNode aiStandardSurface -n "StoneMouldedCableBrick";
	rename -uid "0545394F-0748-BBFE-FB61-A1B0FFE92EF1";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 7.5 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 5.2 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 29 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.2 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.48 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.8 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Red pressed brick clay\", \"family\": \"Kiln\", \"finish\": \"biscuit\", \"key\": \"MouldedCableBrick\", \"method\": \"cable\", \"name\": \"Moulded cable brick\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"5a251c 853528 a84834 d07951\", \"profile\": {\"heightCm\": 7.5, \"inclusionMm\": 1.2, \"reliefMm\": 5.2, \"roughMax\": 0.8, \"roughMin\": 0.48, \"spacingMm\": 29.0, \"toothMm\": 0.24, \"widthCm\": 23.0}, \"source\": \"\", \"structure\": \"Twinned convex shafts over a recessed quirk\", \"substrate\": \"fired clay\", \"technique\": \"Press a sunk string moulding\", \"trade\": \"Kilns and tileworks\", \"uid\": \"be400d76-70a2-5d24-95cc-da29c2fca557\", \"variant\": \"cable/biscuit\"}";
createNode shadingEngine -n "StoneMouldedCableBrickSG";
	rename -uid "157BE6E8-FE4E-C6D8-6B83-CF90672FBBBE";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "DD2E3810-AB46-BFE4-0DA0-4B9872FE2524";
createNode multiplyDivide -n "StoneMouldedCableBrickReading";
	rename -uid "F853701A-D64A-A526-66DA-9686CBFB081B";
	setAttr ".i1" -type "float3" 0.1354517 0.73676836 1 ;
createNode polyPlane -n "polyPlane24";
	rename -uid "0B0F06D7-9941-3881-84E6-D28C520C45E3";
	setAttr ".w" 23;
	setAttr ".h" 7.5;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneFrostedGreenCrackleTileBisque";
	rename -uid "50F795CA-E843-086D-B37C-3A9B5776B64C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 16;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFrostedGreenCrackleTileBisqueScale";
	rename -uid "BFA7FA9A-D240-4B4E-84E6-0DAB19CD69B0";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.68878174 0.56083679 ;
createNode noise -n "StoneFrostedGreenCrackleTileFlux";
	rename -uid "DDAF9C57-B74C-CDD1-98B2-3E9A8E35FEFC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 56;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFrostedGreenCrackleTileFluxScale";
	rename -uid "701A34F2-0D4F-641E-92DD-168991D56437";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.79029846 0.32911682 ;
createNode noise -n "StoneFrostedGreenCrackleTileNetwork";
	rename -uid "000DAACF-2D48-2630-1E1F-7E9800247C3F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 6;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFrostedGreenCrackleTileNetworkScale";
	rename -uid "2A27B4B8-3B4E-E8E1-ACF2-488F0A35C8A0";
	setAttr ".of" -type "float2" 0.85527039 0.34350586 ;
createNode clamp -n "StoneFrostedGreenCrackleTileCraquelureRange";
	rename -uid "865F0D3B-A340-2147-477E-C2BDCE781012";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFrostedGreenCrackleTileCraquelure";
	rename -uid "E961B403-3E4E-CF4D-17A4-1F8AC006CFDD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[1].ep" 0.024000000208616257;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.052000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode plusMinusAverage -n "StoneFrostedGreenCrackleTileEnamel";
	rename -uid "1779891B-1A41-6A83-89E9-49960EA1523C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFrostedGreenCrackleTileEnamel0";
	rename -uid "39DFEB7C-9B45-BECD-D9D8-749AB057E4D3";
	setAttr ".i2" 0.42;
createNode multDL -n "StoneFrostedGreenCrackleTileEnamel1";
	rename -uid "C7481EF0-6943-0F57-F5A4-63B3E43E1553";
	setAttr ".i2" 0.48000000000000004;
createNode multDL -n "StoneFrostedGreenCrackleTileEnamel2";
	rename -uid "A22F3B79-BE4B-9749-B622-FF854E4A6326";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneFrostedGreenCrackleTileBead";
	rename -uid "F3CD394B-1B4B-46D2-A1EC-6D954FADFFF5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFrostedGreenCrackleTileBead0";
	rename -uid "210DC481-1B4D-FB34-B2C6-9AA7854B1764";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneFrostedGreenCrackleTileBead1";
	rename -uid "95F7D234-EE46-4945-9765-FC96B4E572BB";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneFrostedGreenCrackleTileBead2";
	rename -uid "322B7793-E24F-AB91-E5CF-66AF164A8514";
	setAttr ".i2" 0.2;
createNode noise -n "StoneFrostedGreenCrackleTileFirePores";
	rename -uid "0F9CE0AA-034B-3B8B-EE32-FBB465E8BC94";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFrostedGreenCrackleTileFirePoresScale";
	rename -uid "E6E8B2CA-4F48-E008-9636-8CB33BC9F102";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 8 ;
	setAttr ".of" -type "float2" 0.41711426 0.60357666 ;
createNode noise -n "StoneFrostedGreenCrackleTileSlipDrag";
	rename -uid "DD813708-EA4F-7BC6-5F49-71BA83C2C836";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFrostedGreenCrackleTileSlipDragScale";
	rename -uid "C335C822-3743-ECE6-3A27-599507605819";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.14360046 0.84236145 ;
createNode blendColors -n "StoneFrostedGreenCrackleTileExposure";
	rename -uid "305D2CB8-F743-0E6D-0C76-3A887F9F8FF4";
createNode plusMinusAverage -n "StoneFrostedGreenCrackleTileBody";
	rename -uid "E5A18721-BC4B-AE62-A55F-CEA8F4D84228";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFrostedGreenCrackleTileBody0";
	rename -uid "2CFDD67E-654A-D78A-9A1E-45ACFC06E977";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneFrostedGreenCrackleTileBody1";
	rename -uid "13EF2495-6942-780E-B60B-2BB66050DA7A";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneFrostedGreenCrackleTileBody2";
	rename -uid "690A7AB8-EF48-CAA7-5AB6-8AB85F636085";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneFrostedGreenCrackleTileRelief";
	rename -uid "31BAF04C-DA42-7E55-7D29-CD8FAF2F52E9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFrostedGreenCrackleTileRelief0";
	rename -uid "30C7D60A-634E-72C0-6986-E291B05579CC";
	setAttr ".i2" 0.83764705882352941;
createNode multDL -n "StoneFrostedGreenCrackleTileRelief1";
	rename -uid "751820ED-ED4A-B33E-5F3A-C09633E0F675";
	setAttr ".i2" 0.16235294117647059;
createNode plusMinusAverage -n "StoneFrostedGreenCrackleTileContact";
	rename -uid "DD4F3CC9-2C42-DDBE-C512-BB8EA855F4B6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneFrostedGreenCrackleTileContact0";
	rename -uid "E8B5B38E-A546-660E-E3F3-C1A8796B24C6";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneFrostedGreenCrackleTileContact1";
	rename -uid "63B21BE7-F04C-5935-5231-5A9F5EAB0EE7";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneFrostedGreenCrackleTileContact2";
	rename -uid "53172F03-3B4D-2EFD-3DBC-3CB23C17AA99";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneFrostedGreenCrackleTileContact3";
	rename -uid "9D1B7809-804D-9F8B-2172-6BBAC345164F";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneFrostedGreenCrackleTileScatterRange";
	rename -uid "FEFBBF44-2B4A-2D71-6DD5-1383C7FDC18F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFrostedGreenCrackleTileScatter";
	rename -uid "F39527FC-D048-FD7B-0D39-C09528CAE188";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.2886 0.2886 0.2886 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
createNode clamp -n "StoneFrostedGreenCrackleTileLinearRange";
	rename -uid "23A4327C-F84C-99CD-2290-4EB9F6EA90B5";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFrostedGreenCrackleTilePigment";
	rename -uid "8C048CE6-9D41-50C3-5927-CBA396E4D669";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0069954102 0.025186859 0.029556835 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.049706567 0.13013647 0.12743768 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.18447499 0.35153261 0.30946892 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.48514995 0.59720176 0.47353148 ;
createNode bump2d -n "StoneFrostedGreenCrackleTileStrike";
	rename -uid "BDCDA27C-C74F-78B3-5D2F-D299E317CAD9";
	setAttr ".bd" 0.050999999046325684;
createNode aiStandardSurface -n "StoneFrostedGreenCrackleTile";
	rename -uid "6CCDA66B-2440-A280-81F4-259CD1B967E1";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.51 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 21 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.34 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.18 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.39 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Crazed ceramic glaze over a pale earthen body\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"FrostedGreenCrackleTile\", \"method\": \"craze\", \"name\": \"Frosted green crackle tile\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"142c30 3f6564 77a097 b9cbb7\", \"profile\": {\"heightCm\": 15.0, \"inclusionMm\": 1.34, \"reliefMm\": 0.51, \"roughMax\": 0.39, \"roughMin\": 0.13, \"spacingMm\": 21.0, \"toothMm\": 0.18, \"widthCm\": 15.0}, \"source\": \"\", \"structure\": \"Narrow dark crazing seams within a cool glaze\", \"substrate\": \"fired clay\", \"technique\": \"Select a deliberately crackled finish\", \"trade\": \"Kilns and tileworks\", \"uid\": \"870f61f3-f40c-53ce-897a-99d3e0e9b319\", \"variant\": \"craze/glaze\"}";
createNode shadingEngine -n "StoneFrostedGreenCrackleTileSG";
	rename -uid "856DA111-F34B-F1D8-A890-BDA365507B76";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "2C0C584C-2B4A-161B-0777-DB8508BA7582";
createNode multiplyDivide -n "StoneFrostedGreenCrackleTileReading";
	rename -uid "E1A03AD7-8144-6B8A-DEB6-FDBB2846A36B";
	setAttr ".i1" -type "float3" 0.54519641 0.35466921 1 ;
createNode polyPlane -n "polyPlane25";
	rename -uid "C6F754F7-6549-EB66-D1CC-F9846446BE5B";
	setAttr ".w" 15;
	setAttr ".h" 15;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneBlueBullnoseCopingBisque";
	rename -uid "54423511-8041-7861-85DF-15B671045C96";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 30;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBlueBullnoseCopingBisqueScale";
	rename -uid "4EE89D7D-F74E-2073-1CBC-48A8DFD1F728";
	setAttr ".of" -type "float2" 0.92953491 0.91882324 ;
createNode noise -n "StoneBlueBullnoseCopingFlux";
	rename -uid "83BF511D-9E4C-6935-E644-1CA56A43D066";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 60;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBlueBullnoseCopingFluxScale";
	rename -uid "30AEE110-9543-94BB-DB5C-9D98C37F9DCE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.4928894 0.10667419 ;
createNode noise -n "StoneBlueBullnoseCopingDraw";
	rename -uid "7C4D4EEC-FF4B-1052-2506-CE98E15C4A34";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBlueBullnoseCopingDrawScale";
	rename -uid "22BE7F93-3541-3281-9785-B0905BDBDA45";
	setAttr ".re" -type "float2" 1 7 ;
	setAttr ".of" -type "float2" 0.94572449 0.1013031 ;
createNode ramp -n "StoneBlueBullnoseCopingRoll";
	rename -uid "44A816F6-404B-6BE1-EC33-388CAC6D6863";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.69999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode place2dTexture -n "StoneBlueBullnoseCopingRollScale";
	rename -uid "331FF86D-D34C-FB01-E378-658EDD334AD8";
	setAttr ".re" -type "float2" 1 10 ;
createNode multDL -n "StoneBlueBullnoseCopingRollSwell";
	rename -uid "A929BC0F-8847-8D44-704D-8DA7576C7B8D";
	setAttr ".i2" 0.19;
createNode ramp -n "StoneBlueBullnoseCopingCollar";
	rename -uid "1AD5D599-C24D-5494-CFC4-EABD55017C41";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[1].ep" 0.045000001788139343;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.068999998271465302;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.10300000011920929;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.14000000059604645;
	setAttr ".cel[4].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[5].ep" 0.15999999642372131;
	setAttr ".cel[5].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[6].ep" 0.18000000715255737;
	setAttr ".cel[6].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[7].ep" 0.23000000417232513;
	setAttr ".cel[7].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[8].ep" 0.86000001430511475;
	setAttr ".cel[8].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[9].ep" 0.93999999761581421;
	setAttr ".cel[9].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.16 0.16 0.16 ;
createNode place2dTexture -n "StoneBlueBullnoseCopingCollarScale";
	rename -uid "B86E343E-2D46-10A3-D749-CFA3A1B2278D";
createNode plusMinusAverage -n "StoneBlueBullnoseCopingSurface";
	rename -uid "007A1647-DD46-0676-1DF2-C78D40FBF008";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingSurface0";
	rename -uid "F2ADCB08-FC43-B16E-DB48-34908E716BFA";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneBlueBullnoseCopingSurface1";
	rename -uid "C8FCCF28-9143-7D9C-AC51-5CB39F8B470D";
	setAttr ".i2" 0.66;
createNode plusMinusAverage -n "StoneBlueBullnoseCopingKilnSkin";
	rename -uid "25FB1915-1142-7AEC-BDF5-2FAE06F6F8B8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingKilnSkin0";
	rename -uid "73221B35-0F43-9D9A-035E-689A1FFD893D";
	setAttr ".i2" 0.61;
createNode multDL -n "StoneBlueBullnoseCopingKilnSkin1";
	rename -uid "BECFC64D-BF40-4BF7-65E8-3B9D304A1509";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneBlueBullnoseCopingKilnSkin2";
	rename -uid "78C1CB2B-9346-579F-9387-799D8D7C6E7F";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StoneBlueBullnoseCopingContour";
	rename -uid "84EEF65A-F548-753F-BAF1-5F959829E5D5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingContour0";
	rename -uid "6B30CF16-A748-7DE1-B807-4C9208E03EA0";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneBlueBullnoseCopingContour1";
	rename -uid "A0B30D86-AE4F-77FF-3621-95BCD7E469C3";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneBlueBullnoseCopingContour2";
	rename -uid "3A4A8CEB-444E-F04C-EB10-68A3B75DDAE7";
	setAttr ".i2" 0.19;
createNode noise -n "StoneBlueBullnoseCopingFirePores";
	rename -uid "7EC37997-774E-476A-A260-A68D6027339D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBlueBullnoseCopingFirePoresScale";
	rename -uid "77DC5DFB-E045-8AE4-BA60-868103234C0A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 8 ;
	setAttr ".of" -type "float2" 0.72990417 0.056289673 ;
createNode noise -n "StoneBlueBullnoseCopingSlipDrag";
	rename -uid "38A5FCD4-3349-A528-4F6D-AFA8BBC37AAC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBlueBullnoseCopingSlipDragScale";
	rename -uid "C865E8BE-B64B-FD27-6FD1-DA8BBB5111F3";
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 0.7003479 0.36837769 ;
createNode blendColors -n "StoneBlueBullnoseCopingExposure";
	rename -uid "42D5B806-274B-54A6-636E-BA8D49CEC903";
createNode plusMinusAverage -n "StoneBlueBullnoseCopingBody";
	rename -uid "EB30288D-334F-8E72-8E46-CAAE2123EBB0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingBody0";
	rename -uid "77B37C79-4A4A-F781-A069-A29FF1EA78B9";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneBlueBullnoseCopingBody1";
	rename -uid "654C0F8B-2B41-6A40-2064-F59862F39A68";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneBlueBullnoseCopingBody2";
	rename -uid "D7C08237-854C-270E-B35F-698D856BEC50";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneBlueBullnoseCopingRelief";
	rename -uid "CFFB88CA-2741-E06C-9EB7-DD9AEEA1F0B5";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingRelief0";
	rename -uid "9429185B-434D-CEAA-A149-F184B6617A47";
	setAttr ".i2" 0.97307317073170729;
createNode multDL -n "StoneBlueBullnoseCopingRelief1";
	rename -uid "037DD6E0-F94E-2BED-7B16-04B349E4B499";
	setAttr ".i2" 0.026926829268292686;
createNode plusMinusAverage -n "StoneBlueBullnoseCopingContact";
	rename -uid "0DE279F5-2542-2394-6BCC-4CAE7D2EEECD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBlueBullnoseCopingContact0";
	rename -uid "C7DB8E6D-5443-D2BC-F588-51A274484BBC";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBlueBullnoseCopingContact1";
	rename -uid "2844E71D-E44B-D043-D28B-6DA90BEB526C";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneBlueBullnoseCopingContact2";
	rename -uid "0846F6BE-BC4D-4058-D9CC-74BD175A4003";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBlueBullnoseCopingContact3";
	rename -uid "76E9731C-5943-EFA3-9649-76893B70C13B";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneBlueBullnoseCopingScatterRange";
	rename -uid "C7414F00-3147-F2F4-14D0-32854E3CFE30";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBlueBullnoseCopingScatter";
	rename -uid "C8FE41EB-D941-86D1-F03A-DC95FD18A1DB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.53130001 0.53130001 0.53130001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode clamp -n "StoneBlueBullnoseCopingLinearRange";
	rename -uid "4D9CB52E-0E43-B1DB-E6B4-238A122B85B0";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBlueBullnoseCopingPigment";
	rename -uid "4DF671B6-AB4C-7D1D-42C1-E4ADB85BEDF0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.011612245 0.019382361 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.036889449 0.029556835 0.045186203 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.070360094 0.063010015 0.084376208 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.15896083 0.16202937 0.17788842 ;
createNode bump2d -n "StoneBlueBullnoseCopingStrike";
	rename -uid "3D5A18A3-AA46-F8CF-2055-A79665566933";
	setAttr ".bd" 0.40999999642372131;
createNode aiStandardSurface -n "StoneBlueBullnoseCoping";
	rename -uid "6DFB74C1-2943-62B2-B494-1391EB5EFB80";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 30 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 22.5 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.86 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.33 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.66 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Dense blue clay with partly vitrified arris\", \"family\": \"Kiln\", \"finish\": \"salt\", \"key\": \"BlueBullnoseCoping\", \"method\": \"coping\", \"name\": \"Blue bullnose coping\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"231c26 36303c 4b4752 6f7075\", \"profile\": {\"heightCm\": 22.5, \"inclusionMm\": 1.86, \"reliefMm\": 4.1, \"roughMax\": 0.66, \"roughMin\": 0.33, \"spacingMm\": 23.0, \"toothMm\": 0.24, \"widthCm\": 30.0}, \"source\": \"\", \"structure\": \"Rolled outer shoulder and a deeper drip line\", \"substrate\": \"fired clay\", \"technique\": \"Form a water drip on the return\", \"trade\": \"Kilns and tileworks\", \"uid\": \"9a646ebb-9e0c-5f22-b07f-1371323187ea\", \"variant\": \"coping/salt\"}";
createNode shadingEngine -n "StoneBlueBullnoseCopingSG";
	rename -uid "4A4FAE1B-F348-FDB8-5AD8-6EB774330097";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo26";
	rename -uid "082FC69B-6643-8415-49D3-F785CDFCC083";
createNode multiplyDivide -n "StoneBlueBullnoseCopingReading";
	rename -uid "9193AEDB-824C-AF12-5D80-47A237133528";
	setAttr ".i1" -type "float3" 0.31585073 0.52595061 1 ;
createNode polyPlane -n "polyPlane26";
	rename -uid "A53CB1C6-A749-9C89-7862-7B925A318D62";
	setAttr ".w" 30;
	setAttr ".h" 22.5;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneChocolateDadoTileBisque";
	rename -uid "2EF9024E-EA4D-C9A1-6347-4CB91134AC2C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 12;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChocolateDadoTileBisqueScale";
	rename -uid "D61DC0CB-3447-76CE-AF2F-849ED2020A5A";
	setAttr ".of" -type "float2" 0.86482239 0.2131958 ;
createNode noise -n "StoneChocolateDadoTileFlux";
	rename -uid "912C471E-EF46-41C5-1E7C-37B2FBBEFA7B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 46;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChocolateDadoTileFluxScale";
	rename -uid "20204517-EA41-C86D-B304-53ADD41908E7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.43577576 0.52548218 ;
createNode ramp -n "StoneChocolateDadoTileMoulding";
	rename -uid "84B2CD64-2F4C-7AAD-2169-59934BE73B8A";
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.065999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 0.15000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 0.23999999463558197;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[5].ep" 0.30000001192092896;
	setAttr ".cel[5].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[6].ep" 0.55000001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[7].ep" 0.72000002861022949;
	setAttr ".cel[7].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[8].ep" 0.87000000476837158;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[9].ep" 0.93000000715255737;
	setAttr ".cel[9].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "StoneChocolateDadoTileMouldingScale";
	rename -uid "C782956C-2646-1265-355C-86A52B91EE57";
createNode plusMinusAverage -n "StoneChocolateDadoTilePool";
	rename -uid "9B5DFEAE-8544-C4AB-730A-68A9F0ACB2D6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChocolateDadoTilePool0";
	rename -uid "475AA001-5A4B-E3F8-365C-32B9593AB646";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneChocolateDadoTilePool1";
	rename -uid "C2BA374A-A641-2886-F9CC-5E81FC985DB3";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneChocolateDadoTileColouredSlip";
	rename -uid "18A63D53-644E-CFCF-A8D4-DBA0DEB1B7CA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChocolateDadoTileColouredSlip0";
	rename -uid "61020D1D-D243-86AE-2869-B4947A8FBD93";
	setAttr ".i2" 0.51;
createNode multDL -n "StoneChocolateDadoTileColouredSlip1";
	rename -uid "F2D3223D-C345-AE3F-E47D-BEBFC6F5B3B9";
	setAttr ".i2" 0.39;
createNode multDL -n "StoneChocolateDadoTileColouredSlip2";
	rename -uid "A238BF6C-A74A-364C-2CEA-87906D209BA5";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneChocolateDadoTileGlost";
	rename -uid "AE037A73-E045-1585-5F46-30B42FC21C71";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChocolateDadoTileGlost0";
	rename -uid "1F96A13F-2F40-2EBE-A7BA-9AAE6AD407EB";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneChocolateDadoTileGlost1";
	rename -uid "D1732483-E445-DE9A-04F2-DC9B6640703C";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneChocolateDadoTileGlost2";
	rename -uid "60FFC850-6345-5337-BBED-AC8A508A49F0";
	setAttr ".i2" 0.16;
createNode noise -n "StoneChocolateDadoTileFirePores";
	rename -uid "AFC02CE0-1D4E-B4DE-0EC3-CFAFAB8F0844";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChocolateDadoTileFirePoresScale";
	rename -uid "58624B3F-DC4E-3128-F3F1-128A783445D7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.3969574 0.94180298 ;
createNode noise -n "StoneChocolateDadoTileSlipDrag";
	rename -uid "7C1D95E1-B448-8B6C-7CA4-8183C87F551C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChocolateDadoTileSlipDragScale";
	rename -uid "32B816D3-6642-9B0E-DD17-0A820FEC3084";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.52958679 0.13664246 ;
createNode blendColors -n "StoneChocolateDadoTileExposure";
	rename -uid "E2BCBAE0-E441-67E6-C630-EBAAD67F593A";
createNode plusMinusAverage -n "StoneChocolateDadoTileBody";
	rename -uid "DD93B0F7-D24B-983A-AB22-EE96221D252B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChocolateDadoTileBody0";
	rename -uid "9299E964-044C-0EB3-EB04-379EBE4E99AE";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneChocolateDadoTileBody1";
	rename -uid "D5B58255-6948-3CF2-B245-19AC794761E5";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneChocolateDadoTileBody2";
	rename -uid "831A954F-024F-5223-23E3-53A47D48222D";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneChocolateDadoTileRelief";
	rename -uid "77C14308-D94C-54CE-A771-59AB38E68336";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChocolateDadoTileRelief0";
	rename -uid "D9B6E202-2F4D-D9EF-A160-40BDD59DEACA";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneChocolateDadoTileRelief1";
	rename -uid "B6B9C446-4C45-5DD7-2444-85BAF8483BA5";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneChocolateDadoTileContact";
	rename -uid "7B293F55-0449-66FD-8397-89B1CDD04021";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChocolateDadoTileContact0";
	rename -uid "1E61DD4E-A444-E551-79BD-299D88968D4A";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneChocolateDadoTileContact1";
	rename -uid "1305D37D-5E44-6558-C7A8-82A56DBEADE3";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneChocolateDadoTileContact2";
	rename -uid "07DE36BB-3B49-C2E5-CA14-99808169A173";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChocolateDadoTileContact3";
	rename -uid "29B7E854-474D-290E-3A9F-2BA172924CF2";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneChocolateDadoTileScatterRange";
	rename -uid "86906DB6-1E49-BC45-122B-70BD5FF31907";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChocolateDadoTileScatter";
	rename -uid "4C7D85F4-0048-0752-C9A2-4FBCD6BB4F1F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.2237 0.2237 0.2237 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.12 0.12 0.12 ;
createNode clamp -n "StoneChocolateDadoTileLinearRange";
	rename -uid "0CE0B4E5-6643-7734-0903-56A4D1091EEA";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChocolateDadoTilePigment";
	rename -uid "06BAC663-4146-F158-9CF6-C79657E52E00";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.02121901 0.0065120906 0.0069954102 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.064803265 0.015208514 0.011612245 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.17144111 0.045186203 0.025186859 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.30498731 0.093058966 0.040915199 ;
createNode bump2d -n "StoneChocolateDadoTileStrike";
	rename -uid "BF97B459-494D-667D-9762-828F82E3168A";
	setAttr ".bd" 0.46000000834465027;
createNode aiStandardSurface -n "StoneChocolateDadoTile";
	rename -uid "DA56B7AE-0B4B-C99A-7735-D6AE0EF4C700";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 15.2 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 10.1 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.1 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.12 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.29 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Pressed earthenware with dark brown glaze\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"ChocolateDadoTile\", \"method\": \"dado\", \"name\": \"Chocolate dado tile\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"281314 48211c 733c2c 965639\", \"profile\": {\"heightCm\": 10.1, \"inclusionMm\": 1.1, \"reliefMm\": 4.6, \"roughMax\": 0.29, \"roughMin\": 0.12, \"spacingMm\": 28.0, \"toothMm\": 0.16, \"widthCm\": 15.2}, \"source\": \"\", \"structure\": \"Alternating torus and narrow quirk bands\", \"substrate\": \"fired clay\", \"technique\": \"Press a dado return and dip glaze\", \"trade\": \"Kilns and tileworks\", \"uid\": \"2300d147-0cca-56d4-8f29-c0d0f0b1520a\", \"variant\": \"dado/glaze\"}";
createNode shadingEngine -n "StoneChocolateDadoTileSG";
	rename -uid "3854B452-894E-8F57-1513-DD8A09CA0FBC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo27";
	rename -uid "9BE12BDA-A842-75AA-D210-1B9A869CC37E";
createNode multiplyDivide -n "StoneChocolateDadoTileReading";
	rename -uid "0960C0B5-2D45-1FEF-8D59-00BDEBB6B888";
	setAttr ".i1" -type "float3" 0.10353076 0.28748837 1 ;
createNode polyPlane -n "polyPlane27";
	rename -uid "5B916127-D54F-BE8C-7B27-68B033BB94ED";
	setAttr ".w" 15.2;
	setAttr ".h" 10.1;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneFireclayChannelInvertBisque";
	rename -uid "D251C140-D644-A1FF-FA28-1FBD3FB268ED";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 22;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFireclayChannelInvertBisqueScale";
	rename -uid "3B4887E3-5F46-E054-0CBE-FB8B4C52FA62";
	setAttr ".of" -type "float2" 0.98670959 0.42778015 ;
createNode noise -n "StoneFireclayChannelInvertFlux";
	rename -uid "54F62B7B-264B-3B04-98B6-51BA75943424";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 76;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFireclayChannelInvertFluxScale";
	rename -uid "726C48C7-5B41-812D-4DCE-BBB4A7E80B60";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.33978271 0.020614624 ;
createNode ramp -n "StoneFireclayChannelInvertMoulding";
	rename -uid "5965548D-5948-1E79-0509-D89B2D85EE97";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "StoneFireclayChannelInvertMouldingScale";
	rename -uid "436B1423-664C-BB37-0F77-5795B116F307";
	setAttr ".re" -type "float2" 1 6 ;
createNode plusMinusAverage -n "StoneFireclayChannelInvertPool";
	rename -uid "804B9136-1447-149B-E20D-1E817F70857E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFireclayChannelInvertPool0";
	rename -uid "E16CB9EE-1649-85BB-C27B-AB9AEB1CE13A";
	setAttr ".i2" 0.64;
createNode multDL -n "StoneFireclayChannelInvertPool1";
	rename -uid "0A7AAD82-384F-2E39-5CF0-649BD2E39DB3";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StoneFireclayChannelInvertColouredSlip";
	rename -uid "B3E8811F-E042-ED1C-E772-F68BD57935D8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayChannelInvertColouredSlip0";
	rename -uid "C4514F59-3A4C-8ECC-6EE1-D2988E9ED08F";
	setAttr ".i2" 0.73;
createNode multDL -n "StoneFireclayChannelInvertColouredSlip1";
	rename -uid "F9566D28-B143-B542-9130-80ABE51378EA";
	setAttr ".i2" 0.17;
createNode multDL -n "StoneFireclayChannelInvertColouredSlip2";
	rename -uid "7C74BDAC-DE43-3485-8CF5-A287822FF778";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "StoneFireclayChannelInvertGlost";
	rename -uid "D5948D27-A94B-14DD-E936-AD9141A1ED64";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayChannelInvertGlost0";
	rename -uid "D764A8AB-C54D-3A08-EF16-77B1DADBF204";
	setAttr ".i2" 0.76;
createNode multDL -n "StoneFireclayChannelInvertGlost1";
	rename -uid "87AFCA48-624F-E81E-9F08-DCB8217ECF3A";
	setAttr ".i2" 0.07999999999999996;
createNode multDL -n "StoneFireclayChannelInvertGlost2";
	rename -uid "8FBF0021-034D-FDB0-5C49-5E94EE4AA6FD";
	setAttr ".i2" 0.16;
createNode noise -n "StoneFireclayChannelInvertFirePores";
	rename -uid "C6CFF49F-174E-D704-BD5A-0D8E19F25899";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.74000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneFireclayChannelInvertFirePoresScale";
	rename -uid "8050919B-F44B-AE94-40C1-AD9BBDCCF29A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.49737549 0.2598877 ;
createNode noise -n "StoneFireclayChannelInvertSlipDrag";
	rename -uid "07993552-2046-EC43-E9FA-85B368F14279";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneFireclayChannelInvertSlipDragScale";
	rename -uid "2202831A-0D47-597A-D8EF-D8A6062B1B9C";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.38444519 0.83830261 ;
createNode blendColors -n "StoneFireclayChannelInvertExposure";
	rename -uid "3E7A5803-9C4F-DD45-72ED-4C8867427E16";
createNode plusMinusAverage -n "StoneFireclayChannelInvertBody";
	rename -uid "7B3F0103-684D-2763-64F8-B5B859BF1AF9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneFireclayChannelInvertBody0";
	rename -uid "744FDBDC-F143-97A4-3C3B-3C981675B4C0";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneFireclayChannelInvertBody1";
	rename -uid "E5042095-3D45-F7CC-09FC-1EB0BEBBB92C";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneFireclayChannelInvertBody2";
	rename -uid "99C994E1-C74B-71C4-9DE4-38B1A1709165";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneFireclayChannelInvertRelief";
	rename -uid "6B5466CC-A746-733D-4919-79BE30F914F9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneFireclayChannelInvertRelief0";
	rename -uid "EE1C581C-F24B-D948-CE5F-47A7B4A72386";
	setAttr ".i2" 0.954;
createNode multDL -n "StoneFireclayChannelInvertRelief1";
	rename -uid "CE4DBF96-CF4C-B2BD-14B4-DB9E895566C9";
	setAttr ".i2" 0.046000000000000006;
createNode plusMinusAverage -n "StoneFireclayChannelInvertContact";
	rename -uid "0821ED68-F640-3BDC-6C04-1BA66844F576";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneFireclayChannelInvertContact0";
	rename -uid "6F1813B4-C94A-E3F9-4384-A78905D9E193";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneFireclayChannelInvertContact1";
	rename -uid "2C45C10A-3E45-AD88-7F8F-70BAB18A96C6";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneFireclayChannelInvertContact2";
	rename -uid "9F766AA7-B04B-0324-0E48-A39975009B16";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneFireclayChannelInvertContact3";
	rename -uid "DFCF6B49-5542-E3D2-429D-A7A85AADBE67";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneFireclayChannelInvertScatterRange";
	rename -uid "1C8119D4-2F4E-5C62-4FB0-71BB69534F5D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFireclayChannelInvertScatter";
	rename -uid "2F45C71C-5C4B-DEE6-62AF-DE872BCF714A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.29249999 0.29249999 0.29249999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
createNode clamp -n "StoneFireclayChannelInvertLinearRange";
	rename -uid "65D90A50-C243-7D1B-2951-9293703D6153";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneFireclayChannelInvertPigment";
	rename -uid "B5D8FBDC-1F48-21C3-6615-1497ED04FDF3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.1682694 0.093058966 0.040915199 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.43965718 0.30054379 0.15592647 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.73791039 0.59720176 0.34670407 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92158186 0.8307699 0.60382736 ;
createNode bump2d -n "StoneFireclayChannelInvertStrike";
	rename -uid "E0E49C43-444B-1708-15CE-EDAB8F5DCEAF";
	setAttr ".bd" 0.25999999046325684;
createNode aiStandardSurface -n "StoneFireclayChannelInvert";
	rename -uid "513867E6-AB4F-4378-8C9D-24A467B54F25";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 31 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 21 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 33 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.37 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.26 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.39 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.43000000715255737;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Ivory glazed fireclay sanitary lining\", \"family\": \"Kiln\", \"finish\": \"glaze\", \"key\": \"FireclayChannelInvert\", \"method\": \"invert\", \"name\": \"Fireclay channel invert\", \"orientation\": \"U along bed or throwing line\", \"palette\": \"725639 b1956e dfcb9f f6ebcc\", \"profile\": {\"heightCm\": 21.0, \"inclusionMm\": 1.37, \"reliefMm\": 2.6, \"roughMax\": 0.39, \"roughMin\": 0.14, \"spacingMm\": 33.0, \"toothMm\": 0.26, \"widthCm\": 31.0}, \"source\": \"\", \"structure\": \"Cream channel with shallow flow flutes and dark edge pools\", \"substrate\": \"fired clay\", \"technique\": \"Lay U downstream on the channel\", \"trade\": \"Kilns and tileworks\", \"uid\": \"3d53bf34-60b7-5f38-b79a-950250537db4\", \"variant\": \"invert/glaze\"}";
createNode shadingEngine -n "StoneFireclayChannelInvertSG";
	rename -uid "EF07E782-AF48-B78C-FCC4-0C80291DC35F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo28";
	rename -uid "98C01E2F-8843-0C5A-F0A1-879796420E27";
createNode multiplyDivide -n "StoneFireclayChannelInvertReading";
	rename -uid "92412B4C-BA43-3700-2ABE-5393C463F2A8";
	setAttr ".i1" -type "float3" 0.26758039 0.33283117 1 ;
createNode polyPlane -n "polyPlane28";
	rename -uid "4CCD213E-E946-BDDA-261B-9483E47635E8";
	setAttr ".w" 31;
	setAttr ".h" 21;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "389CBC90-544B-A047-0805-568C75E38995";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "BC1E670E-7C48-641D-4569-CAA29A6AE818";
	setAttr ".b" -type "string" "playbackOptions -min 1 -max 120 -ast 1 -aet 200 ";
	setAttr ".st" 6;
select -ne :time1;
	setAttr ".o" 1;
	setAttr ".unw" 1;
select -ne :hardwareRenderingGlobals;
	setAttr ".otfna" -type "stringArray" 22 "NURBS Curves" "NURBS Surfaces" "Polygons" "Subdiv Surface" "Particles" "Particle Instance" "Fluids" "Strokes" "Image Planes" "UI" "Lights" "Cameras" "Locators" "Joints" "IK Handles" "Deformers" "Motion Trails" "Components" "Hair Systems" "Follicles" "Misc. UI" "Ornaments"  ;
	setAttr ".otfva" -type "Int32Array" 22 0 1 1 1 1 1
		 1 1 1 0 0 0 0 0 0 0 0 0
		 0 0 0 0 ;
	setAttr ".fprt" yes;
	setAttr ".rtfm" 3;
select -ne :renderPartition;
	setAttr -s 30 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 34 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 950 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 228 ".tx";
select -ne :standardSurface1;
	setAttr ".bc" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".sr" 0.5;
select -ne :openPBR_shader1;
	setAttr ".bc" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".sr" 0.5;
select -ne :initialShadingGroup;
	setAttr ".ro" yes;
select -ne :initialParticleSE;
	setAttr ".ro" yes;
select -ne :defaultRenderGlobals;
	addAttr -ci true -h true -sn "dss" -ln "defaultSurfaceShader" -dt "string";
	setAttr ".dss" -type "string" "openPBR_shader1";
select -ne :defaultResolution;
	setAttr ".pa" 1;
select -ne :defaultColorMgtGlobals;
	setAttr ".cfe" yes;
	setAttr ".cfp" -type "string" "<MAYA_RESOURCES>/OCIO-configs/Maya2022-default/config.ocio";
	setAttr ".vtn" -type "string" "ACES 1.0 SDR-video (sRGB)";
	setAttr ".vn" -type "string" "ACES 1.0 SDR-video";
	setAttr ".dn" -type "string" "sRGB";
	setAttr ".wsn" -type "string" "ACEScg";
	setAttr ".otn" -type "string" "ACES 1.0 SDR-video (sRGB)";
	setAttr ".potn" -type "string" "ACES 1.0 SDR-video (sRGB)";
select -ne :hardwareRenderGlobals;
	setAttr ".ctrs" 256;
	setAttr ".btrs" 512;
connectAttr "polyPlane1.out" "StoneEncausticTilesBenchShape.i";
connectAttr "polyPlane2.out" "StoneSaltGlazedStonewareBenchShape.i";
connectAttr "polyPlane3.out" "StoneRubbedRedBrickBenchShape.i";
connectAttr "polyPlane4.out" "StoneCreamGaultBrickBenchShape.i";
connectAttr "polyPlane5.out" "StoneBlueStableBrickBenchShape.i";
connectAttr "polyPlane6.out" "StoneSaltGlazedSewerPipeBenchShape.i";
connectAttr "polyPlane7.out" "StoneFacingTerracottaBenchShape.i";
connectAttr "polyPlane8.out" "StoneDecorativeFaienceBenchShape.i";
connectAttr "polyPlane9.out" "StoneFireclayBenchShape.i";
connectAttr "polyPlane10.out" "StoneQuarryTilesBenchShape.i";
connectAttr "polyPlane11.out" "StoneGlazedCeramicTilesBenchShape.i";
connectAttr "polyPlane12.out" "StoneRidgeTilesBenchShape.i";
connectAttr "polyPlane13.out" "StonePantilesBenchShape.i";
connectAttr "polyPlane14.out" "StonePlainClayRoofTilesBenchShape.i";
connectAttr "polyPlane15.out" "StoneChimneyPotClayBenchShape.i";
connectAttr "polyPlane16.out" "StoneSlipwareBenchShape.i";
connectAttr "polyPlane17.out" "StoneLeadGlazedEarthenwareBenchShape.i";
connectAttr "polyPlane18.out" "StonePorcelainBenchShape.i";
connectAttr "polyPlane19.out" "StoneBoneChinaBenchShape.i";
connectAttr "polyPlane20.out" "StoneIronstoneChinaBenchShape.i";
connectAttr "polyPlane21.out" "StoneParianWareBenchShape.i";
connectAttr "polyPlane22.out" "StoneMajolicaBenchShape.i";
connectAttr "polyPlane23.out" "StoneCreamwareBenchShape.i";
connectAttr "polyPlane24.out" "StoneMouldedCableBrickBenchShape.i";
connectAttr "polyPlane25.out" "StoneFrostedGreenCrackleTileBenchShape.i";
connectAttr "polyPlane26.out" "StoneBlueBullnoseCopingBenchShape.i";
connectAttr "polyPlane27.out" "StoneChocolateDadoTileBenchShape.i";
connectAttr "polyPlane28.out" "StoneFireclayChannelInvertBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneEncausticTilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneSaltGlazedStonewareSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneRubbedRedBrickSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneCreamGaultBrickSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneBlueStableBrickSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneSaltGlazedSewerPipeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneFacingTerracottaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneDecorativeFaienceSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneFireclaySG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneQuarryTilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneGlazedCeramicTilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneRidgeTilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePantilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePlainClayRoofTilesSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneChimneyPotClaySG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneSlipwareSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneLeadGlazedEarthenwareSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePorcelainSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneBoneChinaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneIronstoneChinaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneParianWareSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneMajolicaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneCreamwareSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneMouldedCableBrickSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneFrostedGreenCrackleTileSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneBlueBullnoseCopingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneChocolateDadoTileSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneFireclayChannelInvertSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneEncausticTilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneSaltGlazedStonewareSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneRubbedRedBrickSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneCreamGaultBrickSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneBlueStableBrickSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneSaltGlazedSewerPipeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneFacingTerracottaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneDecorativeFaienceSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneFireclaySG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneQuarryTilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneGlazedCeramicTilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneRidgeTilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePantilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePlainClayRoofTilesSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneChimneyPotClaySG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneSlipwareSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneLeadGlazedEarthenwareSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePorcelainSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneBoneChinaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneIronstoneChinaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneParianWareSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneMajolicaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneCreamwareSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneMouldedCableBrickSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneFrostedGreenCrackleTileSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneBlueBullnoseCopingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneChocolateDadoTileSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneFireclayChannelInvertSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "StoneEncausticTilesBisqueScale.o" "StoneEncausticTilesBisque.uv";
connectAttr "StoneEncausticTilesBisqueScale.ofs" "StoneEncausticTilesBisque.fs";
connectAttr "StoneEncausticTilesFluxScale.o" "StoneEncausticTilesFlux.uv";
connectAttr "StoneEncausticTilesFluxScale.ofs" "StoneEncausticTilesFlux.fs";
connectAttr "StoneEncausticTilesArrisScale.o" "StoneEncausticTilesArris.uv";
connectAttr "StoneEncausticTilesArrisScale.ofs" "StoneEncausticTilesArris.fs";
connectAttr "StoneEncausticTilesFilletsScale.o" "StoneEncausticTilesFillets.uv";
connectAttr "StoneEncausticTilesFilletsScale.ofs" "StoneEncausticTilesFillets.fs"
		;
connectAttr "StoneEncausticTilesPetalScale.o" "StoneEncausticTilesPetal.uv";
connectAttr "StoneEncausticTilesPetalScale.ofs" "StoneEncausticTilesPetal.fs";
connectAttr "StoneEncausticTilesRoundelScale.o" "StoneEncausticTilesRoundel.uv";
connectAttr "StoneEncausticTilesRoundelScale.ofs" "StoneEncausticTilesRoundel.fs"
		;
connectAttr "StoneEncausticTilesPetal.ocr" "StoneEncausticTilesFoil.i1x";
connectAttr "StoneEncausticTilesRoundel.ocr" "StoneEncausticTilesFoil.i2x";
connectAttr "StoneEncausticTilesFoil.ox" "StoneEncausticTilesPipeClay.c2r";
connectAttr "StoneEncausticTilesFillets.ocr" "StoneEncausticTilesPipeClay.b";
connectAttr "StoneEncausticTilesIntarsia0.o" "StoneEncausticTilesIntarsia.i1[0]"
		;
connectAttr "StoneEncausticTilesIntarsia1.o" "StoneEncausticTilesIntarsia.i1[1]"
		;
connectAttr "StoneEncausticTilesIntarsia2.o" "StoneEncausticTilesIntarsia.i1[2]"
		;
connectAttr "StoneEncausticTilesIntarsia3.o" "StoneEncausticTilesIntarsia.i1[3]"
		;
connectAttr "StoneEncausticTilesPipeClay.opr" "StoneEncausticTilesIntarsia0.i1";
connectAttr "StoneEncausticTilesArris.ocr" "StoneEncausticTilesIntarsia1.i1";
connectAttr "StoneEncausticTilesBisque.ocr" "StoneEncausticTilesIntarsia2.i1";
connectAttr "StoneEncausticTilesFlux.ocr" "StoneEncausticTilesIntarsia3.i1";
connectAttr "StoneEncausticTilesPress0.o" "StoneEncausticTilesPress.i1[0]";
connectAttr "StoneEncausticTilesPress1.o" "StoneEncausticTilesPress.i1[1]";
connectAttr "StoneEncausticTilesPress2.o" "StoneEncausticTilesPress.i1[2]";
connectAttr "StoneEncausticTilesPress3.o" "StoneEncausticTilesPress.i1[3]";
connectAttr "StoneEncausticTilesArris.ocr" "StoneEncausticTilesPress0.i1";
connectAttr "StoneEncausticTilesPipeClay.opr" "StoneEncausticTilesPress1.i1";
connectAttr "StoneEncausticTilesBisque.ocr" "StoneEncausticTilesPress2.i1";
connectAttr "StoneEncausticTilesFlux.ocr" "StoneEncausticTilesPress3.i1";
connectAttr "StoneEncausticTilesFirePoresScale.o" "StoneEncausticTilesFirePores.uv"
		;
connectAttr "StoneEncausticTilesFirePoresScale.ofs" "StoneEncausticTilesFirePores.fs"
		;
connectAttr "StoneEncausticTilesSlipDragScale.o" "StoneEncausticTilesSlipDrag.uv"
		;
connectAttr "StoneEncausticTilesSlipDragScale.ofs" "StoneEncausticTilesSlipDrag.fs"
		;
connectAttr "StoneEncausticTilesSlipDrag.ocr" "StoneEncausticTilesExposure.c1r";
connectAttr "StoneEncausticTilesFirePores.ocr" "StoneEncausticTilesExposure.c2r"
		;
connectAttr "StoneEncausticTilesFlux.ocr" "StoneEncausticTilesExposure.b";
connectAttr "StoneEncausticTilesBody0.o" "StoneEncausticTilesBody.i1[0]";
connectAttr "StoneEncausticTilesBody1.o" "StoneEncausticTilesBody.i1[1]";
connectAttr "StoneEncausticTilesBody2.o" "StoneEncausticTilesBody.i1[2]";
connectAttr "StoneEncausticTilesIntarsia.o1" "StoneEncausticTilesBody0.i1";
connectAttr "StoneEncausticTilesExposure.opr" "StoneEncausticTilesBody1.i1";
connectAttr "StoneEncausticTilesSlipDrag.ocr" "StoneEncausticTilesBody2.i1";
connectAttr "StoneEncausticTilesRelief0.o" "StoneEncausticTilesRelief.i1[0]";
connectAttr "StoneEncausticTilesRelief1.o" "StoneEncausticTilesRelief.i1[1]";
connectAttr "StoneEncausticTilesPress.o1" "StoneEncausticTilesRelief0.i1";
connectAttr "StoneEncausticTilesExposure.opr" "StoneEncausticTilesRelief1.i1";
connectAttr "StoneEncausticTilesContact0.o" "StoneEncausticTilesContact.i1[0]";
connectAttr "StoneEncausticTilesContact1.o" "StoneEncausticTilesContact.i1[1]";
connectAttr "StoneEncausticTilesContact2.o" "StoneEncausticTilesContact.i1[2]";
connectAttr "StoneEncausticTilesContact3.o" "StoneEncausticTilesContact.i1[3]";
connectAttr "StoneEncausticTilesFlux.ocr" "StoneEncausticTilesContact0.i1";
connectAttr "StoneEncausticTilesPress.o1" "StoneEncausticTilesContact1.i1";
connectAttr "StoneEncausticTilesFirePores.ocr" "StoneEncausticTilesContact2.i1";
connectAttr "StoneEncausticTilesSlipDrag.ocr" "StoneEncausticTilesContact3.i1";
connectAttr "StoneEncausticTilesContact.o1" "StoneEncausticTilesScatterRange.ipr"
		;
connectAttr "StoneEncausticTilesScatterRange.opr" "StoneEncausticTilesScatter.v"
		;
connectAttr "StoneEncausticTilesBody.o1" "StoneEncausticTilesLinearRange.ipr";
connectAttr "StoneEncausticTilesLinearRange.opr" "StoneEncausticTilesPigment.v";
connectAttr "StoneEncausticTilesRelief.o1" "StoneEncausticTilesStrike.bv";
connectAttr "StoneEncausticTilesPigment.oc" "StoneEncausticTiles.base_color";
connectAttr "StoneEncausticTilesScatter.ocr" "StoneEncausticTiles.specular_roughness"
		;
connectAttr "StoneEncausticTilesStrike.o" "StoneEncausticTiles.n";
connectAttr "StoneEncausticTiles.out" "StoneEncausticTilesSG.ss";
connectAttr "StoneEncausticTilesBenchShape.iog" "StoneEncausticTilesSG.dsm" -na;
connectAttr "StoneEncausticTilesSG.msg" "materialInfo1.sg";
connectAttr "StoneEncausticTilesRelief.o1" "StoneEncausticTilesReading.i1x";
connectAttr "StoneEncausticTilesScatter.ocr" "StoneEncausticTilesReading.i1y";
connectAttr "StoneSaltGlazedStonewareBisqueScale.o" "StoneSaltGlazedStonewareBisque.uv"
		;
connectAttr "StoneSaltGlazedStonewareBisqueScale.ofs" "StoneSaltGlazedStonewareBisque.fs"
		;
connectAttr "StoneSaltGlazedStonewareFluxScale.o" "StoneSaltGlazedStonewareFlux.uv"
		;
connectAttr "StoneSaltGlazedStonewareFluxScale.ofs" "StoneSaltGlazedStonewareFlux.fs"
		;
connectAttr "StoneSaltGlazedStonewareWheelScale.o" "StoneSaltGlazedStonewareWheel.uv"
		;
connectAttr "StoneSaltGlazedStonewareWheelScale.ofs" "StoneSaltGlazedStonewareWheel.fs"
		;
connectAttr "StoneSaltGlazedStonewareWheelSwell.o" "StoneSaltGlazedStonewareWheelScale.ofv"
		;
connectAttr "StoneSaltGlazedStonewareBisque.ocr" "StoneSaltGlazedStonewareWheelSwell.i1"
		;
connectAttr "StoneSaltGlazedStonewareBrownSlipScale.o" "StoneSaltGlazedStonewareBrownSlip.uv"
		;
connectAttr "StoneSaltGlazedStonewareBrownSlipScale.ofs" "StoneSaltGlazedStonewareBrownSlip.fs"
		;
connectAttr "StoneSaltGlazedStonewareFlux.ocr" "StoneSaltGlazedStonewareShoulderRange.ipr"
		;
connectAttr "StoneSaltGlazedStonewareShoulderRange.opr" "StoneSaltGlazedStonewareShoulder.v"
		;
connectAttr "StoneSaltGlazedStonewareDip0.o" "StoneSaltGlazedStonewareDip.i1[0]"
		;
connectAttr "StoneSaltGlazedStonewareDip1.o" "StoneSaltGlazedStonewareDip.i1[1]"
		;
connectAttr "StoneSaltGlazedStonewareDip2.o" "StoneSaltGlazedStonewareDip.i1[2]"
		;
connectAttr "StoneSaltGlazedStonewareDip3.o" "StoneSaltGlazedStonewareDip.i1[3]"
		;
connectAttr "StoneSaltGlazedStonewareBrownSlip.ocr" "StoneSaltGlazedStonewareDip0.i1"
		;
connectAttr "StoneSaltGlazedStonewareBisque.ocr" "StoneSaltGlazedStonewareDip1.i1"
		;
connectAttr "StoneSaltGlazedStonewareShoulder.ocr" "StoneSaltGlazedStonewareDip2.i1"
		;
connectAttr "StoneSaltGlazedStonewareWheel.ocr" "StoneSaltGlazedStonewareDip3.i1"
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel0.o" "StoneSaltGlazedStonewareOrangePeel.i1[0]"
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel1.o" "StoneSaltGlazedStonewareOrangePeel.i1[1]"
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel2.o" "StoneSaltGlazedStonewareOrangePeel.i1[2]"
		;
connectAttr "StoneSaltGlazedStonewareShoulder.ocr" "StoneSaltGlazedStonewareOrangePeel0.i1"
		;
connectAttr "StoneSaltGlazedStonewareBisque.ocr" "StoneSaltGlazedStonewareOrangePeel1.i1"
		;
connectAttr "StoneSaltGlazedStonewareWheel.ocr" "StoneSaltGlazedStonewareOrangePeel2.i1"
		;
connectAttr "StoneSaltGlazedStonewareFirePoresScale.o" "StoneSaltGlazedStonewareFirePores.uv"
		;
connectAttr "StoneSaltGlazedStonewareFirePoresScale.ofs" "StoneSaltGlazedStonewareFirePores.fs"
		;
connectAttr "StoneSaltGlazedStonewareSlipDragScale.o" "StoneSaltGlazedStonewareSlipDrag.uv"
		;
connectAttr "StoneSaltGlazedStonewareSlipDragScale.ofs" "StoneSaltGlazedStonewareSlipDrag.fs"
		;
connectAttr "StoneSaltGlazedStonewareSlipDrag.ocr" "StoneSaltGlazedStonewareExposure.c1r"
		;
connectAttr "StoneSaltGlazedStonewareFirePores.ocr" "StoneSaltGlazedStonewareExposure.c2r"
		;
connectAttr "StoneSaltGlazedStonewareShoulder.ocr" "StoneSaltGlazedStonewareExposure.b"
		;
connectAttr "StoneSaltGlazedStonewareBody0.o" "StoneSaltGlazedStonewareBody.i1[0]"
		;
connectAttr "StoneSaltGlazedStonewareBody1.o" "StoneSaltGlazedStonewareBody.i1[1]"
		;
connectAttr "StoneSaltGlazedStonewareBody2.o" "StoneSaltGlazedStonewareBody.i1[2]"
		;
connectAttr "StoneSaltGlazedStonewareDip.o1" "StoneSaltGlazedStonewareBody0.i1";
connectAttr "StoneSaltGlazedStonewareExposure.opr" "StoneSaltGlazedStonewareBody1.i1"
		;
connectAttr "StoneSaltGlazedStonewareSlipDrag.ocr" "StoneSaltGlazedStonewareBody2.i1"
		;
connectAttr "StoneSaltGlazedStonewareRelief0.o" "StoneSaltGlazedStonewareRelief.i1[0]"
		;
connectAttr "StoneSaltGlazedStonewareRelief1.o" "StoneSaltGlazedStonewareRelief.i1[1]"
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel.o1" "StoneSaltGlazedStonewareRelief0.i1"
		;
connectAttr "StoneSaltGlazedStonewareExposure.opr" "StoneSaltGlazedStonewareRelief1.i1"
		;
connectAttr "StoneSaltGlazedStonewareContact0.o" "StoneSaltGlazedStonewareContact.i1[0]"
		;
connectAttr "StoneSaltGlazedStonewareContact1.o" "StoneSaltGlazedStonewareContact.i1[1]"
		;
connectAttr "StoneSaltGlazedStonewareContact2.o" "StoneSaltGlazedStonewareContact.i1[2]"
		;
connectAttr "StoneSaltGlazedStonewareContact3.o" "StoneSaltGlazedStonewareContact.i1[3]"
		;
connectAttr "StoneSaltGlazedStonewareShoulder.ocr" "StoneSaltGlazedStonewareContact0.i1"
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel.o1" "StoneSaltGlazedStonewareContact1.i1"
		;
connectAttr "StoneSaltGlazedStonewareFirePores.ocr" "StoneSaltGlazedStonewareContact2.i1"
		;
connectAttr "StoneSaltGlazedStonewareSlipDrag.ocr" "StoneSaltGlazedStonewareContact3.i1"
		;
connectAttr "StoneSaltGlazedStonewareContact.o1" "StoneSaltGlazedStonewareScatterRange.ipr"
		;
connectAttr "StoneSaltGlazedStonewareScatterRange.opr" "StoneSaltGlazedStonewareScatter.v"
		;
connectAttr "StoneSaltGlazedStonewareBody.o1" "StoneSaltGlazedStonewareLinearRange.ipr"
		;
connectAttr "StoneSaltGlazedStonewareLinearRange.opr" "StoneSaltGlazedStonewarePigment.v"
		;
connectAttr "StoneSaltGlazedStonewareRelief.o1" "StoneSaltGlazedStonewareStrike.bv"
		;
connectAttr "StoneSaltGlazedStonewareScatter.ocr" "StoneSaltGlazedStoneware.coat_roughness"
		;
connectAttr "StoneSaltGlazedStonewarePigment.oc" "StoneSaltGlazedStoneware.base_color"
		;
connectAttr "StoneSaltGlazedStonewareScatter.ocr" "StoneSaltGlazedStoneware.specular_roughness"
		;
connectAttr "StoneSaltGlazedStonewareStrike.o" "StoneSaltGlazedStoneware.n";
connectAttr "StoneSaltGlazedStoneware.out" "StoneSaltGlazedStonewareSG.ss";
connectAttr "StoneSaltGlazedStonewareBenchShape.iog" "StoneSaltGlazedStonewareSG.dsm"
		 -na;
connectAttr "StoneSaltGlazedStonewareSG.msg" "materialInfo2.sg";
connectAttr "StoneSaltGlazedStonewareRelief.o1" "StoneSaltGlazedStonewareReading.i1x"
		;
connectAttr "StoneSaltGlazedStonewareScatter.ocr" "StoneSaltGlazedStonewareReading.i1y"
		;
connectAttr "StoneRubbedRedBrickBisqueScale.o" "StoneRubbedRedBrickBisque.uv";
connectAttr "StoneRubbedRedBrickBisqueScale.ofs" "StoneRubbedRedBrickBisque.fs";
connectAttr "StoneRubbedRedBrickFluxScale.o" "StoneRubbedRedBrickFlux.uv";
connectAttr "StoneRubbedRedBrickFluxScale.ofs" "StoneRubbedRedBrickFlux.fs";
connectAttr "StoneRubbedRedBrickArrisScale.o" "StoneRubbedRedBrickArris.uv";
connectAttr "StoneRubbedRedBrickArrisScale.ofs" "StoneRubbedRedBrickArris.fs";
connectAttr "StoneRubbedRedBrickSandingScale.o" "StoneRubbedRedBrickSanding.uv";
connectAttr "StoneRubbedRedBrickSandingScale.ofs" "StoneRubbedRedBrickSanding.fs"
		;
connectAttr "StoneRubbedRedBrickRubScale.o" "StoneRubbedRedBrickRub.uv";
connectAttr "StoneRubbedRedBrickRubScale.ofs" "StoneRubbedRedBrickRub.fs";
connectAttr "StoneRubbedRedBrickRubbing0.o" "StoneRubbedRedBrickRubbing.i1[0]";
connectAttr "StoneRubbedRedBrickRubbing1.o" "StoneRubbedRedBrickRubbing.i1[1]";
connectAttr "StoneRubbedRedBrickArris.ocr" "StoneRubbedRedBrickRubbing0.i1";
connectAttr "StoneRubbedRedBrickRub.ocr" "StoneRubbedRedBrickRubbing1.i1";
connectAttr "StoneRubbedRedBrickFiring0.o" "StoneRubbedRedBrickFiring.i1[0]";
connectAttr "StoneRubbedRedBrickFiring1.o" "StoneRubbedRedBrickFiring.i1[1]";
connectAttr "StoneRubbedRedBrickFiring2.o" "StoneRubbedRedBrickFiring.i1[2]";
connectAttr "StoneRubbedRedBrickBisque.ocr" "StoneRubbedRedBrickFiring0.i1";
connectAttr "StoneRubbedRedBrickSanding.ocr" "StoneRubbedRedBrickFiring1.i1";
connectAttr "StoneRubbedRedBrickRubbing.o1" "StoneRubbedRedBrickFiring2.i1";
connectAttr "StoneRubbedRedBrickClayFace0.o" "StoneRubbedRedBrickClayFace.i1[0]"
		;
connectAttr "StoneRubbedRedBrickClayFace1.o" "StoneRubbedRedBrickClayFace.i1[1]"
		;
connectAttr "StoneRubbedRedBrickClayFace2.o" "StoneRubbedRedBrickClayFace.i1[2]"
		;
connectAttr "StoneRubbedRedBrickRubbing.o1" "StoneRubbedRedBrickClayFace0.i1";
connectAttr "StoneRubbedRedBrickSanding.ocr" "StoneRubbedRedBrickClayFace1.i1";
connectAttr "StoneRubbedRedBrickBisque.ocr" "StoneRubbedRedBrickClayFace2.i1";
connectAttr "StoneRubbedRedBrickFirePoresScale.o" "StoneRubbedRedBrickFirePores.uv"
		;
connectAttr "StoneRubbedRedBrickFirePoresScale.ofs" "StoneRubbedRedBrickFirePores.fs"
		;
connectAttr "StoneRubbedRedBrickSlipDragScale.o" "StoneRubbedRedBrickSlipDrag.uv"
		;
connectAttr "StoneRubbedRedBrickSlipDragScale.ofs" "StoneRubbedRedBrickSlipDrag.fs"
		;
connectAttr "StoneRubbedRedBrickSlipDrag.ocr" "StoneRubbedRedBrickExposure.c1r";
connectAttr "StoneRubbedRedBrickFirePores.ocr" "StoneRubbedRedBrickExposure.c2r"
		;
connectAttr "StoneRubbedRedBrickFlux.ocr" "StoneRubbedRedBrickExposure.b";
connectAttr "StoneRubbedRedBrickBody0.o" "StoneRubbedRedBrickBody.i1[0]";
connectAttr "StoneRubbedRedBrickBody1.o" "StoneRubbedRedBrickBody.i1[1]";
connectAttr "StoneRubbedRedBrickBody2.o" "StoneRubbedRedBrickBody.i1[2]";
connectAttr "StoneRubbedRedBrickFiring.o1" "StoneRubbedRedBrickBody0.i1";
connectAttr "StoneRubbedRedBrickExposure.opr" "StoneRubbedRedBrickBody1.i1";
connectAttr "StoneRubbedRedBrickSlipDrag.ocr" "StoneRubbedRedBrickBody2.i1";
connectAttr "StoneRubbedRedBrickRelief0.o" "StoneRubbedRedBrickRelief.i1[0]";
connectAttr "StoneRubbedRedBrickRelief1.o" "StoneRubbedRedBrickRelief.i1[1]";
connectAttr "StoneRubbedRedBrickClayFace.o1" "StoneRubbedRedBrickRelief0.i1";
connectAttr "StoneRubbedRedBrickExposure.opr" "StoneRubbedRedBrickRelief1.i1";
connectAttr "StoneRubbedRedBrickContact0.o" "StoneRubbedRedBrickContact.i1[0]";
connectAttr "StoneRubbedRedBrickContact1.o" "StoneRubbedRedBrickContact.i1[1]";
connectAttr "StoneRubbedRedBrickContact2.o" "StoneRubbedRedBrickContact.i1[2]";
connectAttr "StoneRubbedRedBrickContact3.o" "StoneRubbedRedBrickContact.i1[3]";
connectAttr "StoneRubbedRedBrickFlux.ocr" "StoneRubbedRedBrickContact0.i1";
connectAttr "StoneRubbedRedBrickClayFace.o1" "StoneRubbedRedBrickContact1.i1";
connectAttr "StoneRubbedRedBrickFirePores.ocr" "StoneRubbedRedBrickContact2.i1";
connectAttr "StoneRubbedRedBrickSlipDrag.ocr" "StoneRubbedRedBrickContact3.i1";
connectAttr "StoneRubbedRedBrickContact.o1" "StoneRubbedRedBrickScatterRange.ipr"
		;
connectAttr "StoneRubbedRedBrickScatterRange.opr" "StoneRubbedRedBrickScatter.v"
		;
connectAttr "StoneRubbedRedBrickBody.o1" "StoneRubbedRedBrickLinearRange.ipr";
connectAttr "StoneRubbedRedBrickLinearRange.opr" "StoneRubbedRedBrickPigment.v";
connectAttr "StoneRubbedRedBrickRelief.o1" "StoneRubbedRedBrickStrike.bv";
connectAttr "StoneRubbedRedBrickPigment.oc" "StoneRubbedRedBrick.base_color";
connectAttr "StoneRubbedRedBrickScatter.ocr" "StoneRubbedRedBrick.specular_roughness"
		;
connectAttr "StoneRubbedRedBrickStrike.o" "StoneRubbedRedBrick.n";
connectAttr "StoneRubbedRedBrick.out" "StoneRubbedRedBrickSG.ss";
connectAttr "StoneRubbedRedBrickBenchShape.iog" "StoneRubbedRedBrickSG.dsm" -na;
connectAttr "StoneRubbedRedBrickSG.msg" "materialInfo3.sg";
connectAttr "StoneRubbedRedBrickRelief.o1" "StoneRubbedRedBrickReading.i1x";
connectAttr "StoneRubbedRedBrickScatter.ocr" "StoneRubbedRedBrickReading.i1y";
connectAttr "StoneCreamGaultBrickBisqueScale.o" "StoneCreamGaultBrickBisque.uv";
connectAttr "StoneCreamGaultBrickBisqueScale.ofs" "StoneCreamGaultBrickBisque.fs"
		;
connectAttr "StoneCreamGaultBrickFluxScale.o" "StoneCreamGaultBrickFlux.uv";
connectAttr "StoneCreamGaultBrickFluxScale.ofs" "StoneCreamGaultBrickFlux.fs";
connectAttr "StoneCreamGaultBrickArrisScale.o" "StoneCreamGaultBrickArris.uv";
connectAttr "StoneCreamGaultBrickArrisScale.ofs" "StoneCreamGaultBrickArris.fs";
connectAttr "StoneCreamGaultBrickSandingScale.o" "StoneCreamGaultBrickSanding.uv"
		;
connectAttr "StoneCreamGaultBrickSandingScale.ofs" "StoneCreamGaultBrickSanding.fs"
		;
connectAttr "StoneCreamGaultBrickStockFoldScale.o" "StoneCreamGaultBrickStockFold.uv"
		;
connectAttr "StoneCreamGaultBrickStockFoldScale.ofs" "StoneCreamGaultBrickStockFold.fs"
		;
connectAttr "StoneCreamGaultBrickMouldStrike0.o" "StoneCreamGaultBrickMouldStrike.i1[0]"
		;
connectAttr "StoneCreamGaultBrickMouldStrike1.o" "StoneCreamGaultBrickMouldStrike.i1[1]"
		;
connectAttr "StoneCreamGaultBrickArris.ocr" "StoneCreamGaultBrickMouldStrike0.i1"
		;
connectAttr "StoneCreamGaultBrickStockFold.ocr" "StoneCreamGaultBrickMouldStrike1.i1"
		;
connectAttr "StoneCreamGaultBrickFiring0.o" "StoneCreamGaultBrickFiring.i1[0]";
connectAttr "StoneCreamGaultBrickFiring1.o" "StoneCreamGaultBrickFiring.i1[1]";
connectAttr "StoneCreamGaultBrickFiring2.o" "StoneCreamGaultBrickFiring.i1[2]";
connectAttr "StoneCreamGaultBrickBisque.ocr" "StoneCreamGaultBrickFiring0.i1";
connectAttr "StoneCreamGaultBrickSanding.ocr" "StoneCreamGaultBrickFiring1.i1";
connectAttr "StoneCreamGaultBrickMouldStrike.o1" "StoneCreamGaultBrickFiring2.i1"
		;
connectAttr "StoneCreamGaultBrickClayFace0.o" "StoneCreamGaultBrickClayFace.i1[0]"
		;
connectAttr "StoneCreamGaultBrickClayFace1.o" "StoneCreamGaultBrickClayFace.i1[1]"
		;
connectAttr "StoneCreamGaultBrickClayFace2.o" "StoneCreamGaultBrickClayFace.i1[2]"
		;
connectAttr "StoneCreamGaultBrickMouldStrike.o1" "StoneCreamGaultBrickClayFace0.i1"
		;
connectAttr "StoneCreamGaultBrickSanding.ocr" "StoneCreamGaultBrickClayFace1.i1"
		;
connectAttr "StoneCreamGaultBrickBisque.ocr" "StoneCreamGaultBrickClayFace2.i1";
connectAttr "StoneCreamGaultBrickFirePoresScale.o" "StoneCreamGaultBrickFirePores.uv"
		;
connectAttr "StoneCreamGaultBrickFirePoresScale.ofs" "StoneCreamGaultBrickFirePores.fs"
		;
connectAttr "StoneCreamGaultBrickSlipDragScale.o" "StoneCreamGaultBrickSlipDrag.uv"
		;
connectAttr "StoneCreamGaultBrickSlipDragScale.ofs" "StoneCreamGaultBrickSlipDrag.fs"
		;
connectAttr "StoneCreamGaultBrickSlipDrag.ocr" "StoneCreamGaultBrickExposure.c1r"
		;
connectAttr "StoneCreamGaultBrickFirePores.ocr" "StoneCreamGaultBrickExposure.c2r"
		;
connectAttr "StoneCreamGaultBrickFlux.ocr" "StoneCreamGaultBrickExposure.b";
connectAttr "StoneCreamGaultBrickBody0.o" "StoneCreamGaultBrickBody.i1[0]";
connectAttr "StoneCreamGaultBrickBody1.o" "StoneCreamGaultBrickBody.i1[1]";
connectAttr "StoneCreamGaultBrickBody2.o" "StoneCreamGaultBrickBody.i1[2]";
connectAttr "StoneCreamGaultBrickFiring.o1" "StoneCreamGaultBrickBody0.i1";
connectAttr "StoneCreamGaultBrickExposure.opr" "StoneCreamGaultBrickBody1.i1";
connectAttr "StoneCreamGaultBrickSlipDrag.ocr" "StoneCreamGaultBrickBody2.i1";
connectAttr "StoneCreamGaultBrickRelief0.o" "StoneCreamGaultBrickRelief.i1[0]";
connectAttr "StoneCreamGaultBrickRelief1.o" "StoneCreamGaultBrickRelief.i1[1]";
connectAttr "StoneCreamGaultBrickClayFace.o1" "StoneCreamGaultBrickRelief0.i1";
connectAttr "StoneCreamGaultBrickExposure.opr" "StoneCreamGaultBrickRelief1.i1";
connectAttr "StoneCreamGaultBrickContact0.o" "StoneCreamGaultBrickContact.i1[0]"
		;
connectAttr "StoneCreamGaultBrickContact1.o" "StoneCreamGaultBrickContact.i1[1]"
		;
connectAttr "StoneCreamGaultBrickContact2.o" "StoneCreamGaultBrickContact.i1[2]"
		;
connectAttr "StoneCreamGaultBrickContact3.o" "StoneCreamGaultBrickContact.i1[3]"
		;
connectAttr "StoneCreamGaultBrickFlux.ocr" "StoneCreamGaultBrickContact0.i1";
connectAttr "StoneCreamGaultBrickClayFace.o1" "StoneCreamGaultBrickContact1.i1";
connectAttr "StoneCreamGaultBrickFirePores.ocr" "StoneCreamGaultBrickContact2.i1"
		;
connectAttr "StoneCreamGaultBrickSlipDrag.ocr" "StoneCreamGaultBrickContact3.i1"
		;
connectAttr "StoneCreamGaultBrickContact.o1" "StoneCreamGaultBrickScatterRange.ipr"
		;
connectAttr "StoneCreamGaultBrickScatterRange.opr" "StoneCreamGaultBrickScatter.v"
		;
connectAttr "StoneCreamGaultBrickBody.o1" "StoneCreamGaultBrickLinearRange.ipr";
connectAttr "StoneCreamGaultBrickLinearRange.opr" "StoneCreamGaultBrickPigment.v"
		;
connectAttr "StoneCreamGaultBrickRelief.o1" "StoneCreamGaultBrickStrike.bv";
connectAttr "StoneCreamGaultBrickPigment.oc" "StoneCreamGaultBrick.base_color";
connectAttr "StoneCreamGaultBrickScatter.ocr" "StoneCreamGaultBrick.specular_roughness"
		;
connectAttr "StoneCreamGaultBrickStrike.o" "StoneCreamGaultBrick.n";
connectAttr "StoneCreamGaultBrick.out" "StoneCreamGaultBrickSG.ss";
connectAttr "StoneCreamGaultBrickBenchShape.iog" "StoneCreamGaultBrickSG.dsm" -na
		;
connectAttr "StoneCreamGaultBrickSG.msg" "materialInfo4.sg";
connectAttr "StoneCreamGaultBrickRelief.o1" "StoneCreamGaultBrickReading.i1x";
connectAttr "StoneCreamGaultBrickScatter.ocr" "StoneCreamGaultBrickReading.i1y";
connectAttr "StoneBlueStableBrickBisqueScale.o" "StoneBlueStableBrickBisque.uv";
connectAttr "StoneBlueStableBrickBisqueScale.ofs" "StoneBlueStableBrickBisque.fs"
		;
connectAttr "StoneBlueStableBrickFluxScale.o" "StoneBlueStableBrickFlux.uv";
connectAttr "StoneBlueStableBrickFluxScale.ofs" "StoneBlueStableBrickFlux.fs";
connectAttr "StoneBlueStableBrickArrisScale.o" "StoneBlueStableBrickArris.uv";
connectAttr "StoneBlueStableBrickArrisScale.ofs" "StoneBlueStableBrickArris.fs";
connectAttr "StoneBlueStableBrickSandingScale.o" "StoneBlueStableBrickSanding.uv"
		;
connectAttr "StoneBlueStableBrickSandingScale.ofs" "StoneBlueStableBrickSanding.fs"
		;
connectAttr "StoneBlueStableBrickGripScale.o" "StoneBlueStableBrickGrip.uv";
connectAttr "StoneBlueStableBrickGripScale.ofs" "StoneBlueStableBrickGrip.fs";
connectAttr "StoneBlueStableBrickGrip.ocr" "StoneBlueStableBrickTread.i1x";
connectAttr "StoneBlueStableBrickArris.ocr" "StoneBlueStableBrickTread.i2x";
connectAttr "StoneBlueStableBrickFiring0.o" "StoneBlueStableBrickFiring.i1[0]";
connectAttr "StoneBlueStableBrickFiring1.o" "StoneBlueStableBrickFiring.i1[1]";
connectAttr "StoneBlueStableBrickFiring2.o" "StoneBlueStableBrickFiring.i1[2]";
connectAttr "StoneBlueStableBrickBisque.ocr" "StoneBlueStableBrickFiring0.i1";
connectAttr "StoneBlueStableBrickSanding.ocr" "StoneBlueStableBrickFiring1.i1";
connectAttr "StoneBlueStableBrickTread.ox" "StoneBlueStableBrickFiring2.i1";
connectAttr "StoneBlueStableBrickClayFace0.o" "StoneBlueStableBrickClayFace.i1[0]"
		;
connectAttr "StoneBlueStableBrickClayFace1.o" "StoneBlueStableBrickClayFace.i1[1]"
		;
connectAttr "StoneBlueStableBrickClayFace2.o" "StoneBlueStableBrickClayFace.i1[2]"
		;
connectAttr "StoneBlueStableBrickTread.ox" "StoneBlueStableBrickClayFace0.i1";
connectAttr "StoneBlueStableBrickSanding.ocr" "StoneBlueStableBrickClayFace1.i1"
		;
connectAttr "StoneBlueStableBrickBisque.ocr" "StoneBlueStableBrickClayFace2.i1";
connectAttr "StoneBlueStableBrickFirePoresScale.o" "StoneBlueStableBrickFirePores.uv"
		;
connectAttr "StoneBlueStableBrickFirePoresScale.ofs" "StoneBlueStableBrickFirePores.fs"
		;
connectAttr "StoneBlueStableBrickSlipDragScale.o" "StoneBlueStableBrickSlipDrag.uv"
		;
connectAttr "StoneBlueStableBrickSlipDragScale.ofs" "StoneBlueStableBrickSlipDrag.fs"
		;
connectAttr "StoneBlueStableBrickSlipDrag.ocr" "StoneBlueStableBrickExposure.c1r"
		;
connectAttr "StoneBlueStableBrickFirePores.ocr" "StoneBlueStableBrickExposure.c2r"
		;
connectAttr "StoneBlueStableBrickFlux.ocr" "StoneBlueStableBrickExposure.b";
connectAttr "StoneBlueStableBrickBody0.o" "StoneBlueStableBrickBody.i1[0]";
connectAttr "StoneBlueStableBrickBody1.o" "StoneBlueStableBrickBody.i1[1]";
connectAttr "StoneBlueStableBrickBody2.o" "StoneBlueStableBrickBody.i1[2]";
connectAttr "StoneBlueStableBrickFiring.o1" "StoneBlueStableBrickBody0.i1";
connectAttr "StoneBlueStableBrickExposure.opr" "StoneBlueStableBrickBody1.i1";
connectAttr "StoneBlueStableBrickSlipDrag.ocr" "StoneBlueStableBrickBody2.i1";
connectAttr "StoneBlueStableBrickRelief0.o" "StoneBlueStableBrickRelief.i1[0]";
connectAttr "StoneBlueStableBrickRelief1.o" "StoneBlueStableBrickRelief.i1[1]";
connectAttr "StoneBlueStableBrickClayFace.o1" "StoneBlueStableBrickRelief0.i1";
connectAttr "StoneBlueStableBrickExposure.opr" "StoneBlueStableBrickRelief1.i1";
connectAttr "StoneBlueStableBrickContact0.o" "StoneBlueStableBrickContact.i1[0]"
		;
connectAttr "StoneBlueStableBrickContact1.o" "StoneBlueStableBrickContact.i1[1]"
		;
connectAttr "StoneBlueStableBrickContact2.o" "StoneBlueStableBrickContact.i1[2]"
		;
connectAttr "StoneBlueStableBrickContact3.o" "StoneBlueStableBrickContact.i1[3]"
		;
connectAttr "StoneBlueStableBrickFlux.ocr" "StoneBlueStableBrickContact0.i1";
connectAttr "StoneBlueStableBrickClayFace.o1" "StoneBlueStableBrickContact1.i1";
connectAttr "StoneBlueStableBrickFirePores.ocr" "StoneBlueStableBrickContact2.i1"
		;
connectAttr "StoneBlueStableBrickSlipDrag.ocr" "StoneBlueStableBrickContact3.i1"
		;
connectAttr "StoneBlueStableBrickContact.o1" "StoneBlueStableBrickScatterRange.ipr"
		;
connectAttr "StoneBlueStableBrickScatterRange.opr" "StoneBlueStableBrickScatter.v"
		;
connectAttr "StoneBlueStableBrickBody.o1" "StoneBlueStableBrickLinearRange.ipr";
connectAttr "StoneBlueStableBrickLinearRange.opr" "StoneBlueStableBrickPigment.v"
		;
connectAttr "StoneBlueStableBrickRelief.o1" "StoneBlueStableBrickStrike.bv";
connectAttr "StoneBlueStableBrickPigment.oc" "StoneBlueStableBrick.base_color";
connectAttr "StoneBlueStableBrickScatter.ocr" "StoneBlueStableBrick.specular_roughness"
		;
connectAttr "StoneBlueStableBrickStrike.o" "StoneBlueStableBrick.n";
connectAttr "StoneBlueStableBrick.out" "StoneBlueStableBrickSG.ss";
connectAttr "StoneBlueStableBrickBenchShape.iog" "StoneBlueStableBrickSG.dsm" -na
		;
connectAttr "StoneBlueStableBrickSG.msg" "materialInfo5.sg";
connectAttr "StoneBlueStableBrickRelief.o1" "StoneBlueStableBrickReading.i1x";
connectAttr "StoneBlueStableBrickScatter.ocr" "StoneBlueStableBrickReading.i1y";
connectAttr "StoneSaltGlazedSewerPipeBisqueScale.o" "StoneSaltGlazedSewerPipeBisque.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeBisqueScale.ofs" "StoneSaltGlazedSewerPipeBisque.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeFluxScale.o" "StoneSaltGlazedSewerPipeFlux.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeFluxScale.ofs" "StoneSaltGlazedSewerPipeFlux.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeDrawScale.o" "StoneSaltGlazedSewerPipeDraw.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeDrawScale.ofs" "StoneSaltGlazedSewerPipeDraw.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeRollScale.o" "StoneSaltGlazedSewerPipeRoll.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeRollScale.ofs" "StoneSaltGlazedSewerPipeRoll.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeRollSwell.o" "StoneSaltGlazedSewerPipeRollScale.ofv"
		;
connectAttr "StoneSaltGlazedSewerPipeBisque.ocr" "StoneSaltGlazedSewerPipeRollSwell.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeSurface0.o" "StoneSaltGlazedSewerPipeSurface.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeSurface1.o" "StoneSaltGlazedSewerPipeSurface.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeDraw.ocr" "StoneSaltGlazedSewerPipeSurface0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeFlux.ocr" "StoneSaltGlazedSewerPipeSurface1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin0.o" "StoneSaltGlazedSewerPipeKilnSkin.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin1.o" "StoneSaltGlazedSewerPipeKilnSkin.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin2.o" "StoneSaltGlazedSewerPipeKilnSkin.i1[2]"
		;
connectAttr "StoneSaltGlazedSewerPipeBisque.ocr" "StoneSaltGlazedSewerPipeKilnSkin0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeRoll.ocr" "StoneSaltGlazedSewerPipeKilnSkin1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeSurface.o1" "StoneSaltGlazedSewerPipeKilnSkin2.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeContour0.o" "StoneSaltGlazedSewerPipeContour.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeContour1.o" "StoneSaltGlazedSewerPipeContour.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeContour2.o" "StoneSaltGlazedSewerPipeContour.i1[2]"
		;
connectAttr "StoneSaltGlazedSewerPipeRoll.ocr" "StoneSaltGlazedSewerPipeContour0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeDraw.ocr" "StoneSaltGlazedSewerPipeContour1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeFlux.ocr" "StoneSaltGlazedSewerPipeContour2.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeFirePoresScale.o" "StoneSaltGlazedSewerPipeFirePores.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeFirePoresScale.ofs" "StoneSaltGlazedSewerPipeFirePores.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDragScale.o" "StoneSaltGlazedSewerPipeSlipDrag.uv"
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDragScale.ofs" "StoneSaltGlazedSewerPipeSlipDrag.fs"
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDrag.ocr" "StoneSaltGlazedSewerPipeExposure.c1r"
		;
connectAttr "StoneSaltGlazedSewerPipeFirePores.ocr" "StoneSaltGlazedSewerPipeExposure.c2r"
		;
connectAttr "StoneSaltGlazedSewerPipeSurface.o1" "StoneSaltGlazedSewerPipeExposure.b"
		;
connectAttr "StoneSaltGlazedSewerPipeBody0.o" "StoneSaltGlazedSewerPipeBody.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeBody1.o" "StoneSaltGlazedSewerPipeBody.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeBody2.o" "StoneSaltGlazedSewerPipeBody.i1[2]"
		;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin.o1" "StoneSaltGlazedSewerPipeBody0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeExposure.opr" "StoneSaltGlazedSewerPipeBody1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDrag.ocr" "StoneSaltGlazedSewerPipeBody2.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeRelief0.o" "StoneSaltGlazedSewerPipeRelief.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeRelief1.o" "StoneSaltGlazedSewerPipeRelief.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeContour.o1" "StoneSaltGlazedSewerPipeRelief0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeExposure.opr" "StoneSaltGlazedSewerPipeRelief1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeContact0.o" "StoneSaltGlazedSewerPipeContact.i1[0]"
		;
connectAttr "StoneSaltGlazedSewerPipeContact1.o" "StoneSaltGlazedSewerPipeContact.i1[1]"
		;
connectAttr "StoneSaltGlazedSewerPipeContact2.o" "StoneSaltGlazedSewerPipeContact.i1[2]"
		;
connectAttr "StoneSaltGlazedSewerPipeContact3.o" "StoneSaltGlazedSewerPipeContact.i1[3]"
		;
connectAttr "StoneSaltGlazedSewerPipeSurface.o1" "StoneSaltGlazedSewerPipeContact0.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeContour.o1" "StoneSaltGlazedSewerPipeContact1.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeFirePores.ocr" "StoneSaltGlazedSewerPipeContact2.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDrag.ocr" "StoneSaltGlazedSewerPipeContact3.i1"
		;
connectAttr "StoneSaltGlazedSewerPipeContact.o1" "StoneSaltGlazedSewerPipeScatterRange.ipr"
		;
connectAttr "StoneSaltGlazedSewerPipeScatterRange.opr" "StoneSaltGlazedSewerPipeScatter.v"
		;
connectAttr "StoneSaltGlazedSewerPipeBody.o1" "StoneSaltGlazedSewerPipeLinearRange.ipr"
		;
connectAttr "StoneSaltGlazedSewerPipeLinearRange.opr" "StoneSaltGlazedSewerPipePigment.v"
		;
connectAttr "StoneSaltGlazedSewerPipeRelief.o1" "StoneSaltGlazedSewerPipeStrike.bv"
		;
connectAttr "StoneSaltGlazedSewerPipeScatter.ocr" "StoneSaltGlazedSewerPipe.coat_roughness"
		;
connectAttr "StoneSaltGlazedSewerPipePigment.oc" "StoneSaltGlazedSewerPipe.base_color"
		;
connectAttr "StoneSaltGlazedSewerPipeScatter.ocr" "StoneSaltGlazedSewerPipe.specular_roughness"
		;
connectAttr "StoneSaltGlazedSewerPipeStrike.o" "StoneSaltGlazedSewerPipe.n";
connectAttr "StoneSaltGlazedSewerPipe.out" "StoneSaltGlazedSewerPipeSG.ss";
connectAttr "StoneSaltGlazedSewerPipeBenchShape.iog" "StoneSaltGlazedSewerPipeSG.dsm"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeSG.msg" "materialInfo6.sg";
connectAttr "StoneSaltGlazedSewerPipeRelief.o1" "StoneSaltGlazedSewerPipeReading.i1x"
		;
connectAttr "StoneSaltGlazedSewerPipeScatter.ocr" "StoneSaltGlazedSewerPipeReading.i1y"
		;
connectAttr "StoneFacingTerracottaBisqueScale.o" "StoneFacingTerracottaBisque.uv"
		;
connectAttr "StoneFacingTerracottaBisqueScale.ofs" "StoneFacingTerracottaBisque.fs"
		;
connectAttr "StoneFacingTerracottaFluxScale.o" "StoneFacingTerracottaFlux.uv";
connectAttr "StoneFacingTerracottaFluxScale.ofs" "StoneFacingTerracottaFlux.fs";
connectAttr "StoneFacingTerracottaArrisScale.o" "StoneFacingTerracottaArris.uv";
connectAttr "StoneFacingTerracottaArrisScale.ofs" "StoneFacingTerracottaArris.fs"
		;
connectAttr "StoneFacingTerracottaSandingScale.o" "StoneFacingTerracottaSanding.uv"
		;
connectAttr "StoneFacingTerracottaSandingScale.ofs" "StoneFacingTerracottaSanding.fs"
		;
connectAttr "StoneFacingTerracottaMouldSkinScale.o" "StoneFacingTerracottaMouldSkin.uv"
		;
connectAttr "StoneFacingTerracottaMouldSkinScale.ofs" "StoneFacingTerracottaMouldSkin.fs"
		;
connectAttr "StoneFacingTerracottaWrapper0.o" "StoneFacingTerracottaWrapper.i1[0]"
		;
connectAttr "StoneFacingTerracottaWrapper1.o" "StoneFacingTerracottaWrapper.i1[1]"
		;
connectAttr "StoneFacingTerracottaArris.ocr" "StoneFacingTerracottaWrapper0.i1";
connectAttr "StoneFacingTerracottaMouldSkin.ocr" "StoneFacingTerracottaWrapper1.i1"
		;
connectAttr "StoneFacingTerracottaFiring0.o" "StoneFacingTerracottaFiring.i1[0]"
		;
connectAttr "StoneFacingTerracottaFiring1.o" "StoneFacingTerracottaFiring.i1[1]"
		;
connectAttr "StoneFacingTerracottaFiring2.o" "StoneFacingTerracottaFiring.i1[2]"
		;
connectAttr "StoneFacingTerracottaBisque.ocr" "StoneFacingTerracottaFiring0.i1";
connectAttr "StoneFacingTerracottaSanding.ocr" "StoneFacingTerracottaFiring1.i1"
		;
connectAttr "StoneFacingTerracottaWrapper.o1" "StoneFacingTerracottaFiring2.i1";
connectAttr "StoneFacingTerracottaClayFace0.o" "StoneFacingTerracottaClayFace.i1[0]"
		;
connectAttr "StoneFacingTerracottaClayFace1.o" "StoneFacingTerracottaClayFace.i1[1]"
		;
connectAttr "StoneFacingTerracottaClayFace2.o" "StoneFacingTerracottaClayFace.i1[2]"
		;
connectAttr "StoneFacingTerracottaWrapper.o1" "StoneFacingTerracottaClayFace0.i1"
		;
connectAttr "StoneFacingTerracottaSanding.ocr" "StoneFacingTerracottaClayFace1.i1"
		;
connectAttr "StoneFacingTerracottaBisque.ocr" "StoneFacingTerracottaClayFace2.i1"
		;
connectAttr "StoneFacingTerracottaFirePoresScale.o" "StoneFacingTerracottaFirePores.uv"
		;
connectAttr "StoneFacingTerracottaFirePoresScale.ofs" "StoneFacingTerracottaFirePores.fs"
		;
connectAttr "StoneFacingTerracottaSlipDragScale.o" "StoneFacingTerracottaSlipDrag.uv"
		;
connectAttr "StoneFacingTerracottaSlipDragScale.ofs" "StoneFacingTerracottaSlipDrag.fs"
		;
connectAttr "StoneFacingTerracottaSlipDrag.ocr" "StoneFacingTerracottaExposure.c1r"
		;
connectAttr "StoneFacingTerracottaFirePores.ocr" "StoneFacingTerracottaExposure.c2r"
		;
connectAttr "StoneFacingTerracottaFlux.ocr" "StoneFacingTerracottaExposure.b";
connectAttr "StoneFacingTerracottaBody0.o" "StoneFacingTerracottaBody.i1[0]";
connectAttr "StoneFacingTerracottaBody1.o" "StoneFacingTerracottaBody.i1[1]";
connectAttr "StoneFacingTerracottaBody2.o" "StoneFacingTerracottaBody.i1[2]";
connectAttr "StoneFacingTerracottaFiring.o1" "StoneFacingTerracottaBody0.i1";
connectAttr "StoneFacingTerracottaExposure.opr" "StoneFacingTerracottaBody1.i1";
connectAttr "StoneFacingTerracottaSlipDrag.ocr" "StoneFacingTerracottaBody2.i1";
connectAttr "StoneFacingTerracottaRelief0.o" "StoneFacingTerracottaRelief.i1[0]"
		;
connectAttr "StoneFacingTerracottaRelief1.o" "StoneFacingTerracottaRelief.i1[1]"
		;
connectAttr "StoneFacingTerracottaClayFace.o1" "StoneFacingTerracottaRelief0.i1"
		;
connectAttr "StoneFacingTerracottaExposure.opr" "StoneFacingTerracottaRelief1.i1"
		;
connectAttr "StoneFacingTerracottaContact0.o" "StoneFacingTerracottaContact.i1[0]"
		;
connectAttr "StoneFacingTerracottaContact1.o" "StoneFacingTerracottaContact.i1[1]"
		;
connectAttr "StoneFacingTerracottaContact2.o" "StoneFacingTerracottaContact.i1[2]"
		;
connectAttr "StoneFacingTerracottaContact3.o" "StoneFacingTerracottaContact.i1[3]"
		;
connectAttr "StoneFacingTerracottaFlux.ocr" "StoneFacingTerracottaContact0.i1";
connectAttr "StoneFacingTerracottaClayFace.o1" "StoneFacingTerracottaContact1.i1"
		;
connectAttr "StoneFacingTerracottaFirePores.ocr" "StoneFacingTerracottaContact2.i1"
		;
connectAttr "StoneFacingTerracottaSlipDrag.ocr" "StoneFacingTerracottaContact3.i1"
		;
connectAttr "StoneFacingTerracottaContact.o1" "StoneFacingTerracottaScatterRange.ipr"
		;
connectAttr "StoneFacingTerracottaScatterRange.opr" "StoneFacingTerracottaScatter.v"
		;
connectAttr "StoneFacingTerracottaBody.o1" "StoneFacingTerracottaLinearRange.ipr"
		;
connectAttr "StoneFacingTerracottaLinearRange.opr" "StoneFacingTerracottaPigment.v"
		;
connectAttr "StoneFacingTerracottaRelief.o1" "StoneFacingTerracottaStrike.bv";
connectAttr "StoneFacingTerracottaPigment.oc" "StoneFacingTerracotta.base_color"
		;
connectAttr "StoneFacingTerracottaScatter.ocr" "StoneFacingTerracotta.specular_roughness"
		;
connectAttr "StoneFacingTerracottaStrike.o" "StoneFacingTerracotta.n";
connectAttr "StoneFacingTerracotta.out" "StoneFacingTerracottaSG.ss";
connectAttr "StoneFacingTerracottaBenchShape.iog" "StoneFacingTerracottaSG.dsm" 
		-na;
connectAttr "StoneFacingTerracottaSG.msg" "materialInfo7.sg";
connectAttr "StoneFacingTerracottaRelief.o1" "StoneFacingTerracottaReading.i1x";
connectAttr "StoneFacingTerracottaScatter.ocr" "StoneFacingTerracottaReading.i1y"
		;
connectAttr "StoneDecorativeFaienceBisqueScale.o" "StoneDecorativeFaienceBisque.uv"
		;
connectAttr "StoneDecorativeFaienceBisqueScale.ofs" "StoneDecorativeFaienceBisque.fs"
		;
connectAttr "StoneDecorativeFaienceFluxScale.o" "StoneDecorativeFaienceFlux.uv";
connectAttr "StoneDecorativeFaienceFluxScale.ofs" "StoneDecorativeFaienceFlux.fs"
		;
connectAttr "StoneDecorativeFaienceMouldingScale.o" "StoneDecorativeFaienceMoulding.uv"
		;
connectAttr "StoneDecorativeFaienceMouldingScale.ofs" "StoneDecorativeFaienceMoulding.fs"
		;
connectAttr "StoneDecorativeFaiencePool0.o" "StoneDecorativeFaiencePool.i1[0]";
connectAttr "StoneDecorativeFaiencePool1.o" "StoneDecorativeFaiencePool.i1[1]";
connectAttr "StoneDecorativeFaienceMoulding.ocr" "StoneDecorativeFaiencePool0.i1"
		;
connectAttr "StoneDecorativeFaienceFlux.ocr" "StoneDecorativeFaiencePool1.i1";
connectAttr "StoneDecorativeFaienceColouredSlip0.o" "StoneDecorativeFaienceColouredSlip.i1[0]"
		;
connectAttr "StoneDecorativeFaienceColouredSlip1.o" "StoneDecorativeFaienceColouredSlip.i1[1]"
		;
connectAttr "StoneDecorativeFaienceColouredSlip2.o" "StoneDecorativeFaienceColouredSlip.i1[2]"
		;
connectAttr "StoneDecorativeFaienceBisque.ocr" "StoneDecorativeFaienceColouredSlip0.i1"
		;
connectAttr "StoneDecorativeFaienceMoulding.ocr" "StoneDecorativeFaienceColouredSlip1.i1"
		;
connectAttr "StoneDecorativeFaienceFlux.ocr" "StoneDecorativeFaienceColouredSlip2.i1"
		;
connectAttr "StoneDecorativeFaienceGlost0.o" "StoneDecorativeFaienceGlost.i1[0]"
		;
connectAttr "StoneDecorativeFaienceGlost1.o" "StoneDecorativeFaienceGlost.i1[1]"
		;
connectAttr "StoneDecorativeFaienceGlost2.o" "StoneDecorativeFaienceGlost.i1[2]"
		;
connectAttr "StoneDecorativeFaienceMoulding.ocr" "StoneDecorativeFaienceGlost0.i1"
		;
connectAttr "StoneDecorativeFaienceBisque.ocr" "StoneDecorativeFaienceGlost1.i1"
		;
connectAttr "StoneDecorativeFaienceFlux.ocr" "StoneDecorativeFaienceGlost2.i1";
connectAttr "StoneDecorativeFaienceFirePoresScale.o" "StoneDecorativeFaienceFirePores.uv"
		;
connectAttr "StoneDecorativeFaienceFirePoresScale.ofs" "StoneDecorativeFaienceFirePores.fs"
		;
connectAttr "StoneDecorativeFaienceSlipDragScale.o" "StoneDecorativeFaienceSlipDrag.uv"
		;
connectAttr "StoneDecorativeFaienceSlipDragScale.ofs" "StoneDecorativeFaienceSlipDrag.fs"
		;
connectAttr "StoneDecorativeFaienceSlipDrag.ocr" "StoneDecorativeFaienceExposure.c1r"
		;
connectAttr "StoneDecorativeFaienceFirePores.ocr" "StoneDecorativeFaienceExposure.c2r"
		;
connectAttr "StoneDecorativeFaiencePool.o1" "StoneDecorativeFaienceExposure.b";
connectAttr "StoneDecorativeFaienceBody0.o" "StoneDecorativeFaienceBody.i1[0]";
connectAttr "StoneDecorativeFaienceBody1.o" "StoneDecorativeFaienceBody.i1[1]";
connectAttr "StoneDecorativeFaienceBody2.o" "StoneDecorativeFaienceBody.i1[2]";
connectAttr "StoneDecorativeFaienceColouredSlip.o1" "StoneDecorativeFaienceBody0.i1"
		;
connectAttr "StoneDecorativeFaienceExposure.opr" "StoneDecorativeFaienceBody1.i1"
		;
connectAttr "StoneDecorativeFaienceSlipDrag.ocr" "StoneDecorativeFaienceBody2.i1"
		;
connectAttr "StoneDecorativeFaienceRelief0.o" "StoneDecorativeFaienceRelief.i1[0]"
		;
connectAttr "StoneDecorativeFaienceRelief1.o" "StoneDecorativeFaienceRelief.i1[1]"
		;
connectAttr "StoneDecorativeFaienceGlost.o1" "StoneDecorativeFaienceRelief0.i1";
connectAttr "StoneDecorativeFaienceExposure.opr" "StoneDecorativeFaienceRelief1.i1"
		;
connectAttr "StoneDecorativeFaienceContact0.o" "StoneDecorativeFaienceContact.i1[0]"
		;
connectAttr "StoneDecorativeFaienceContact1.o" "StoneDecorativeFaienceContact.i1[1]"
		;
connectAttr "StoneDecorativeFaienceContact2.o" "StoneDecorativeFaienceContact.i1[2]"
		;
connectAttr "StoneDecorativeFaienceContact3.o" "StoneDecorativeFaienceContact.i1[3]"
		;
connectAttr "StoneDecorativeFaiencePool.o1" "StoneDecorativeFaienceContact0.i1";
connectAttr "StoneDecorativeFaienceGlost.o1" "StoneDecorativeFaienceContact1.i1"
		;
connectAttr "StoneDecorativeFaienceFirePores.ocr" "StoneDecorativeFaienceContact2.i1"
		;
connectAttr "StoneDecorativeFaienceSlipDrag.ocr" "StoneDecorativeFaienceContact3.i1"
		;
connectAttr "StoneDecorativeFaienceContact.o1" "StoneDecorativeFaienceScatterRange.ipr"
		;
connectAttr "StoneDecorativeFaienceScatterRange.opr" "StoneDecorativeFaienceScatter.v"
		;
connectAttr "StoneDecorativeFaienceBody.o1" "StoneDecorativeFaienceLinearRange.ipr"
		;
connectAttr "StoneDecorativeFaienceLinearRange.opr" "StoneDecorativeFaiencePigment.v"
		;
connectAttr "StoneDecorativeFaienceRelief.o1" "StoneDecorativeFaienceStrike.bv";
connectAttr "StoneDecorativeFaienceScatter.ocr" "StoneDecorativeFaience.coat_roughness"
		;
connectAttr "StoneDecorativeFaiencePigment.oc" "StoneDecorativeFaience.base_color"
		;
connectAttr "StoneDecorativeFaienceScatter.ocr" "StoneDecorativeFaience.specular_roughness"
		;
connectAttr "StoneDecorativeFaienceStrike.o" "StoneDecorativeFaience.n";
connectAttr "StoneDecorativeFaience.out" "StoneDecorativeFaienceSG.ss";
connectAttr "StoneDecorativeFaienceBenchShape.iog" "StoneDecorativeFaienceSG.dsm"
		 -na;
connectAttr "StoneDecorativeFaienceSG.msg" "materialInfo8.sg";
connectAttr "StoneDecorativeFaienceRelief.o1" "StoneDecorativeFaienceReading.i1x"
		;
connectAttr "StoneDecorativeFaienceScatter.ocr" "StoneDecorativeFaienceReading.i1y"
		;
connectAttr "StoneFireclayBisqueScale.o" "StoneFireclayBisque.uv";
connectAttr "StoneFireclayBisqueScale.ofs" "StoneFireclayBisque.fs";
connectAttr "StoneFireclayFluxScale.o" "StoneFireclayFlux.uv";
connectAttr "StoneFireclayFluxScale.ofs" "StoneFireclayFlux.fs";
connectAttr "StoneFireclayArrisScale.o" "StoneFireclayArris.uv";
connectAttr "StoneFireclayArrisScale.ofs" "StoneFireclayArris.fs";
connectAttr "StoneFireclaySandingScale.o" "StoneFireclaySanding.uv";
connectAttr "StoneFireclaySandingScale.ofs" "StoneFireclaySanding.fs";
connectAttr "StoneFireclayFiring0.o" "StoneFireclayFiring.i1[0]";
connectAttr "StoneFireclayFiring1.o" "StoneFireclayFiring.i1[1]";
connectAttr "StoneFireclayFiring2.o" "StoneFireclayFiring.i1[2]";
connectAttr "StoneFireclayBisque.ocr" "StoneFireclayFiring0.i1";
connectAttr "StoneFireclaySanding.ocr" "StoneFireclayFiring1.i1";
connectAttr "StoneFireclayArris.ocr" "StoneFireclayFiring2.i1";
connectAttr "StoneFireclayClayFace0.o" "StoneFireclayClayFace.i1[0]";
connectAttr "StoneFireclayClayFace1.o" "StoneFireclayClayFace.i1[1]";
connectAttr "StoneFireclayClayFace2.o" "StoneFireclayClayFace.i1[2]";
connectAttr "StoneFireclayArris.ocr" "StoneFireclayClayFace0.i1";
connectAttr "StoneFireclaySanding.ocr" "StoneFireclayClayFace1.i1";
connectAttr "StoneFireclayBisque.ocr" "StoneFireclayClayFace2.i1";
connectAttr "StoneFireclayFirePoresScale.o" "StoneFireclayFirePores.uv";
connectAttr "StoneFireclayFirePoresScale.ofs" "StoneFireclayFirePores.fs";
connectAttr "StoneFireclaySlipDragScale.o" "StoneFireclaySlipDrag.uv";
connectAttr "StoneFireclaySlipDragScale.ofs" "StoneFireclaySlipDrag.fs";
connectAttr "StoneFireclaySlipDrag.ocr" "StoneFireclayExposure.c1r";
connectAttr "StoneFireclayFirePores.ocr" "StoneFireclayExposure.c2r";
connectAttr "StoneFireclayFlux.ocr" "StoneFireclayExposure.b";
connectAttr "StoneFireclayBody0.o" "StoneFireclayBody.i1[0]";
connectAttr "StoneFireclayBody1.o" "StoneFireclayBody.i1[1]";
connectAttr "StoneFireclayBody2.o" "StoneFireclayBody.i1[2]";
connectAttr "StoneFireclayFiring.o1" "StoneFireclayBody0.i1";
connectAttr "StoneFireclayExposure.opr" "StoneFireclayBody1.i1";
connectAttr "StoneFireclaySlipDrag.ocr" "StoneFireclayBody2.i1";
connectAttr "StoneFireclayRelief0.o" "StoneFireclayRelief.i1[0]";
connectAttr "StoneFireclayRelief1.o" "StoneFireclayRelief.i1[1]";
connectAttr "StoneFireclayClayFace.o1" "StoneFireclayRelief0.i1";
connectAttr "StoneFireclayExposure.opr" "StoneFireclayRelief1.i1";
connectAttr "StoneFireclayContact0.o" "StoneFireclayContact.i1[0]";
connectAttr "StoneFireclayContact1.o" "StoneFireclayContact.i1[1]";
connectAttr "StoneFireclayContact2.o" "StoneFireclayContact.i1[2]";
connectAttr "StoneFireclayContact3.o" "StoneFireclayContact.i1[3]";
connectAttr "StoneFireclayFlux.ocr" "StoneFireclayContact0.i1";
connectAttr "StoneFireclayClayFace.o1" "StoneFireclayContact1.i1";
connectAttr "StoneFireclayFirePores.ocr" "StoneFireclayContact2.i1";
connectAttr "StoneFireclaySlipDrag.ocr" "StoneFireclayContact3.i1";
connectAttr "StoneFireclayContact.o1" "StoneFireclayScatterRange.ipr";
connectAttr "StoneFireclayScatterRange.opr" "StoneFireclayScatter.v";
connectAttr "StoneFireclayBody.o1" "StoneFireclayLinearRange.ipr";
connectAttr "StoneFireclayLinearRange.opr" "StoneFireclayPigment.v";
connectAttr "StoneFireclayRelief.o1" "StoneFireclayStrike.bv";
connectAttr "StoneFireclayPigment.oc" "StoneFireclay.base_color";
connectAttr "StoneFireclayScatter.ocr" "StoneFireclay.specular_roughness";
connectAttr "StoneFireclayStrike.o" "StoneFireclay.n";
connectAttr "StoneFireclay.out" "StoneFireclaySG.ss";
connectAttr "StoneFireclayBenchShape.iog" "StoneFireclaySG.dsm" -na;
connectAttr "StoneFireclaySG.msg" "materialInfo9.sg";
connectAttr "StoneFireclayRelief.o1" "StoneFireclayReading.i1x";
connectAttr "StoneFireclayScatter.ocr" "StoneFireclayReading.i1y";
connectAttr "StoneQuarryTilesBisqueScale.o" "StoneQuarryTilesBisque.uv";
connectAttr "StoneQuarryTilesBisqueScale.ofs" "StoneQuarryTilesBisque.fs";
connectAttr "StoneQuarryTilesFluxScale.o" "StoneQuarryTilesFlux.uv";
connectAttr "StoneQuarryTilesFluxScale.ofs" "StoneQuarryTilesFlux.fs";
connectAttr "StoneQuarryTilesArrisScale.o" "StoneQuarryTilesArris.uv";
connectAttr "StoneQuarryTilesArrisScale.ofs" "StoneQuarryTilesArris.fs";
connectAttr "StoneQuarryTilesSandingScale.o" "StoneQuarryTilesSanding.uv";
connectAttr "StoneQuarryTilesSandingScale.ofs" "StoneQuarryTilesSanding.fs";
connectAttr "StoneQuarryTilesFiring0.o" "StoneQuarryTilesFiring.i1[0]";
connectAttr "StoneQuarryTilesFiring1.o" "StoneQuarryTilesFiring.i1[1]";
connectAttr "StoneQuarryTilesFiring2.o" "StoneQuarryTilesFiring.i1[2]";
connectAttr "StoneQuarryTilesBisque.ocr" "StoneQuarryTilesFiring0.i1";
connectAttr "StoneQuarryTilesSanding.ocr" "StoneQuarryTilesFiring1.i1";
connectAttr "StoneQuarryTilesArris.ocr" "StoneQuarryTilesFiring2.i1";
connectAttr "StoneQuarryTilesClayFace0.o" "StoneQuarryTilesClayFace.i1[0]";
connectAttr "StoneQuarryTilesClayFace1.o" "StoneQuarryTilesClayFace.i1[1]";
connectAttr "StoneQuarryTilesClayFace2.o" "StoneQuarryTilesClayFace.i1[2]";
connectAttr "StoneQuarryTilesArris.ocr" "StoneQuarryTilesClayFace0.i1";
connectAttr "StoneQuarryTilesSanding.ocr" "StoneQuarryTilesClayFace1.i1";
connectAttr "StoneQuarryTilesBisque.ocr" "StoneQuarryTilesClayFace2.i1";
connectAttr "StoneQuarryTilesFirePoresScale.o" "StoneQuarryTilesFirePores.uv";
connectAttr "StoneQuarryTilesFirePoresScale.ofs" "StoneQuarryTilesFirePores.fs";
connectAttr "StoneQuarryTilesSlipDragScale.o" "StoneQuarryTilesSlipDrag.uv";
connectAttr "StoneQuarryTilesSlipDragScale.ofs" "StoneQuarryTilesSlipDrag.fs";
connectAttr "StoneQuarryTilesSlipDrag.ocr" "StoneQuarryTilesExposure.c1r";
connectAttr "StoneQuarryTilesFirePores.ocr" "StoneQuarryTilesExposure.c2r";
connectAttr "StoneQuarryTilesFlux.ocr" "StoneQuarryTilesExposure.b";
connectAttr "StoneQuarryTilesBody0.o" "StoneQuarryTilesBody.i1[0]";
connectAttr "StoneQuarryTilesBody1.o" "StoneQuarryTilesBody.i1[1]";
connectAttr "StoneQuarryTilesBody2.o" "StoneQuarryTilesBody.i1[2]";
connectAttr "StoneQuarryTilesFiring.o1" "StoneQuarryTilesBody0.i1";
connectAttr "StoneQuarryTilesExposure.opr" "StoneQuarryTilesBody1.i1";
connectAttr "StoneQuarryTilesSlipDrag.ocr" "StoneQuarryTilesBody2.i1";
connectAttr "StoneQuarryTilesRelief0.o" "StoneQuarryTilesRelief.i1[0]";
connectAttr "StoneQuarryTilesRelief1.o" "StoneQuarryTilesRelief.i1[1]";
connectAttr "StoneQuarryTilesClayFace.o1" "StoneQuarryTilesRelief0.i1";
connectAttr "StoneQuarryTilesExposure.opr" "StoneQuarryTilesRelief1.i1";
connectAttr "StoneQuarryTilesContact0.o" "StoneQuarryTilesContact.i1[0]";
connectAttr "StoneQuarryTilesContact1.o" "StoneQuarryTilesContact.i1[1]";
connectAttr "StoneQuarryTilesContact2.o" "StoneQuarryTilesContact.i1[2]";
connectAttr "StoneQuarryTilesContact3.o" "StoneQuarryTilesContact.i1[3]";
connectAttr "StoneQuarryTilesFlux.ocr" "StoneQuarryTilesContact0.i1";
connectAttr "StoneQuarryTilesClayFace.o1" "StoneQuarryTilesContact1.i1";
connectAttr "StoneQuarryTilesFirePores.ocr" "StoneQuarryTilesContact2.i1";
connectAttr "StoneQuarryTilesSlipDrag.ocr" "StoneQuarryTilesContact3.i1";
connectAttr "StoneQuarryTilesContact.o1" "StoneQuarryTilesScatterRange.ipr";
connectAttr "StoneQuarryTilesScatterRange.opr" "StoneQuarryTilesScatter.v";
connectAttr "StoneQuarryTilesBody.o1" "StoneQuarryTilesLinearRange.ipr";
connectAttr "StoneQuarryTilesLinearRange.opr" "StoneQuarryTilesPigment.v";
connectAttr "StoneQuarryTilesRelief.o1" "StoneQuarryTilesStrike.bv";
connectAttr "StoneQuarryTilesPigment.oc" "StoneQuarryTiles.base_color";
connectAttr "StoneQuarryTilesScatter.ocr" "StoneQuarryTiles.specular_roughness";
connectAttr "StoneQuarryTilesStrike.o" "StoneQuarryTiles.n";
connectAttr "StoneQuarryTiles.out" "StoneQuarryTilesSG.ss";
connectAttr "StoneQuarryTilesBenchShape.iog" "StoneQuarryTilesSG.dsm" -na;
connectAttr "StoneQuarryTilesSG.msg" "materialInfo10.sg";
connectAttr "StoneQuarryTilesRelief.o1" "StoneQuarryTilesReading.i1x";
connectAttr "StoneQuarryTilesScatter.ocr" "StoneQuarryTilesReading.i1y";
connectAttr "StoneGlazedCeramicTilesBisqueScale.o" "StoneGlazedCeramicTilesBisque.uv"
		;
connectAttr "StoneGlazedCeramicTilesBisqueScale.ofs" "StoneGlazedCeramicTilesBisque.fs"
		;
connectAttr "StoneGlazedCeramicTilesFluxScale.o" "StoneGlazedCeramicTilesFlux.uv"
		;
connectAttr "StoneGlazedCeramicTilesFluxScale.ofs" "StoneGlazedCeramicTilesFlux.fs"
		;
connectAttr "StoneGlazedCeramicTilesArrisScale.o" "StoneGlazedCeramicTilesArris.uv"
		;
connectAttr "StoneGlazedCeramicTilesArrisScale.ofs" "StoneGlazedCeramicTilesArris.fs"
		;
connectAttr "StoneGlazedCeramicTilesSandingScale.o" "StoneGlazedCeramicTilesSanding.uv"
		;
connectAttr "StoneGlazedCeramicTilesSandingScale.ofs" "StoneGlazedCeramicTilesSanding.fs"
		;
connectAttr "StoneGlazedCeramicTilesFiring0.o" "StoneGlazedCeramicTilesFiring.i1[0]"
		;
connectAttr "StoneGlazedCeramicTilesFiring1.o" "StoneGlazedCeramicTilesFiring.i1[1]"
		;
connectAttr "StoneGlazedCeramicTilesFiring2.o" "StoneGlazedCeramicTilesFiring.i1[2]"
		;
connectAttr "StoneGlazedCeramicTilesBisque.ocr" "StoneGlazedCeramicTilesFiring0.i1"
		;
connectAttr "StoneGlazedCeramicTilesSanding.ocr" "StoneGlazedCeramicTilesFiring1.i1"
		;
connectAttr "StoneGlazedCeramicTilesArris.ocr" "StoneGlazedCeramicTilesFiring2.i1"
		;
connectAttr "StoneGlazedCeramicTilesClayFace0.o" "StoneGlazedCeramicTilesClayFace.i1[0]"
		;
connectAttr "StoneGlazedCeramicTilesClayFace1.o" "StoneGlazedCeramicTilesClayFace.i1[1]"
		;
connectAttr "StoneGlazedCeramicTilesClayFace2.o" "StoneGlazedCeramicTilesClayFace.i1[2]"
		;
connectAttr "StoneGlazedCeramicTilesArris.ocr" "StoneGlazedCeramicTilesClayFace0.i1"
		;
connectAttr "StoneGlazedCeramicTilesSanding.ocr" "StoneGlazedCeramicTilesClayFace1.i1"
		;
connectAttr "StoneGlazedCeramicTilesBisque.ocr" "StoneGlazedCeramicTilesClayFace2.i1"
		;
connectAttr "StoneGlazedCeramicTilesFirePoresScale.o" "StoneGlazedCeramicTilesFirePores.uv"
		;
connectAttr "StoneGlazedCeramicTilesFirePoresScale.ofs" "StoneGlazedCeramicTilesFirePores.fs"
		;
connectAttr "StoneGlazedCeramicTilesSlipDragScale.o" "StoneGlazedCeramicTilesSlipDrag.uv"
		;
connectAttr "StoneGlazedCeramicTilesSlipDragScale.ofs" "StoneGlazedCeramicTilesSlipDrag.fs"
		;
connectAttr "StoneGlazedCeramicTilesSlipDrag.ocr" "StoneGlazedCeramicTilesExposure.c1r"
		;
connectAttr "StoneGlazedCeramicTilesFirePores.ocr" "StoneGlazedCeramicTilesExposure.c2r"
		;
connectAttr "StoneGlazedCeramicTilesFlux.ocr" "StoneGlazedCeramicTilesExposure.b"
		;
connectAttr "StoneGlazedCeramicTilesBody0.o" "StoneGlazedCeramicTilesBody.i1[0]"
		;
connectAttr "StoneGlazedCeramicTilesBody1.o" "StoneGlazedCeramicTilesBody.i1[1]"
		;
connectAttr "StoneGlazedCeramicTilesBody2.o" "StoneGlazedCeramicTilesBody.i1[2]"
		;
connectAttr "StoneGlazedCeramicTilesFiring.o1" "StoneGlazedCeramicTilesBody0.i1"
		;
connectAttr "StoneGlazedCeramicTilesExposure.opr" "StoneGlazedCeramicTilesBody1.i1"
		;
connectAttr "StoneGlazedCeramicTilesSlipDrag.ocr" "StoneGlazedCeramicTilesBody2.i1"
		;
connectAttr "StoneGlazedCeramicTilesRelief0.o" "StoneGlazedCeramicTilesRelief.i1[0]"
		;
connectAttr "StoneGlazedCeramicTilesRelief1.o" "StoneGlazedCeramicTilesRelief.i1[1]"
		;
connectAttr "StoneGlazedCeramicTilesClayFace.o1" "StoneGlazedCeramicTilesRelief0.i1"
		;
connectAttr "StoneGlazedCeramicTilesExposure.opr" "StoneGlazedCeramicTilesRelief1.i1"
		;
connectAttr "StoneGlazedCeramicTilesContact0.o" "StoneGlazedCeramicTilesContact.i1[0]"
		;
connectAttr "StoneGlazedCeramicTilesContact1.o" "StoneGlazedCeramicTilesContact.i1[1]"
		;
connectAttr "StoneGlazedCeramicTilesContact2.o" "StoneGlazedCeramicTilesContact.i1[2]"
		;
connectAttr "StoneGlazedCeramicTilesContact3.o" "StoneGlazedCeramicTilesContact.i1[3]"
		;
connectAttr "StoneGlazedCeramicTilesFlux.ocr" "StoneGlazedCeramicTilesContact0.i1"
		;
connectAttr "StoneGlazedCeramicTilesClayFace.o1" "StoneGlazedCeramicTilesContact1.i1"
		;
connectAttr "StoneGlazedCeramicTilesFirePores.ocr" "StoneGlazedCeramicTilesContact2.i1"
		;
connectAttr "StoneGlazedCeramicTilesSlipDrag.ocr" "StoneGlazedCeramicTilesContact3.i1"
		;
connectAttr "StoneGlazedCeramicTilesContact.o1" "StoneGlazedCeramicTilesScatterRange.ipr"
		;
connectAttr "StoneGlazedCeramicTilesScatterRange.opr" "StoneGlazedCeramicTilesScatter.v"
		;
connectAttr "StoneGlazedCeramicTilesBody.o1" "StoneGlazedCeramicTilesLinearRange.ipr"
		;
connectAttr "StoneGlazedCeramicTilesLinearRange.opr" "StoneGlazedCeramicTilesPigment.v"
		;
connectAttr "StoneGlazedCeramicTilesRelief.o1" "StoneGlazedCeramicTilesStrike.bv"
		;
connectAttr "StoneGlazedCeramicTilesScatter.ocr" "StoneGlazedCeramicTiles.coat_roughness"
		;
connectAttr "StoneGlazedCeramicTilesPigment.oc" "StoneGlazedCeramicTiles.base_color"
		;
connectAttr "StoneGlazedCeramicTilesScatter.ocr" "StoneGlazedCeramicTiles.specular_roughness"
		;
connectAttr "StoneGlazedCeramicTilesStrike.o" "StoneGlazedCeramicTiles.n";
connectAttr "StoneGlazedCeramicTiles.out" "StoneGlazedCeramicTilesSG.ss";
connectAttr "StoneGlazedCeramicTilesBenchShape.iog" "StoneGlazedCeramicTilesSG.dsm"
		 -na;
connectAttr "StoneGlazedCeramicTilesSG.msg" "materialInfo11.sg";
connectAttr "StoneGlazedCeramicTilesRelief.o1" "StoneGlazedCeramicTilesReading.i1x"
		;
connectAttr "StoneGlazedCeramicTilesScatter.ocr" "StoneGlazedCeramicTilesReading.i1y"
		;
connectAttr "StoneRidgeTilesBisqueScale.o" "StoneRidgeTilesBisque.uv";
connectAttr "StoneRidgeTilesBisqueScale.ofs" "StoneRidgeTilesBisque.fs";
connectAttr "StoneRidgeTilesFluxScale.o" "StoneRidgeTilesFlux.uv";
connectAttr "StoneRidgeTilesFluxScale.ofs" "StoneRidgeTilesFlux.fs";
connectAttr "StoneRidgeTilesDrawScale.o" "StoneRidgeTilesDraw.uv";
connectAttr "StoneRidgeTilesDrawScale.ofs" "StoneRidgeTilesDraw.fs";
connectAttr "StoneRidgeTilesRollScale.o" "StoneRidgeTilesRoll.uv";
connectAttr "StoneRidgeTilesRollScale.ofs" "StoneRidgeTilesRoll.fs";
connectAttr "StoneRidgeTilesRollSwell.o" "StoneRidgeTilesRollScale.ofv";
connectAttr "StoneRidgeTilesBisque.ocr" "StoneRidgeTilesRollSwell.i1";
connectAttr "StoneRidgeTilesCollarScale.o" "StoneRidgeTilesCollar.uv";
connectAttr "StoneRidgeTilesCollarScale.ofs" "StoneRidgeTilesCollar.fs";
connectAttr "StoneRidgeTilesSurface0.o" "StoneRidgeTilesSurface.i1[0]";
connectAttr "StoneRidgeTilesSurface1.o" "StoneRidgeTilesSurface.i1[1]";
connectAttr "StoneRidgeTilesDraw.ocr" "StoneRidgeTilesSurface0.i1";
connectAttr "StoneRidgeTilesFlux.ocr" "StoneRidgeTilesSurface1.i1";
connectAttr "StoneRidgeTilesKilnSkin0.o" "StoneRidgeTilesKilnSkin.i1[0]";
connectAttr "StoneRidgeTilesKilnSkin1.o" "StoneRidgeTilesKilnSkin.i1[1]";
connectAttr "StoneRidgeTilesKilnSkin2.o" "StoneRidgeTilesKilnSkin.i1[2]";
connectAttr "StoneRidgeTilesBisque.ocr" "StoneRidgeTilesKilnSkin0.i1";
connectAttr "StoneRidgeTilesCollar.ocr" "StoneRidgeTilesKilnSkin1.i1";
connectAttr "StoneRidgeTilesSurface.o1" "StoneRidgeTilesKilnSkin2.i1";
connectAttr "StoneRidgeTilesContour0.o" "StoneRidgeTilesContour.i1[0]";
connectAttr "StoneRidgeTilesContour1.o" "StoneRidgeTilesContour.i1[1]";
connectAttr "StoneRidgeTilesContour2.o" "StoneRidgeTilesContour.i1[2]";
connectAttr "StoneRidgeTilesCollar.ocr" "StoneRidgeTilesContour0.i1";
connectAttr "StoneRidgeTilesDraw.ocr" "StoneRidgeTilesContour1.i1";
connectAttr "StoneRidgeTilesFlux.ocr" "StoneRidgeTilesContour2.i1";
connectAttr "StoneRidgeTilesFirePoresScale.o" "StoneRidgeTilesFirePores.uv";
connectAttr "StoneRidgeTilesFirePoresScale.ofs" "StoneRidgeTilesFirePores.fs";
connectAttr "StoneRidgeTilesSlipDragScale.o" "StoneRidgeTilesSlipDrag.uv";
connectAttr "StoneRidgeTilesSlipDragScale.ofs" "StoneRidgeTilesSlipDrag.fs";
connectAttr "StoneRidgeTilesSlipDrag.ocr" "StoneRidgeTilesExposure.c1r";
connectAttr "StoneRidgeTilesFirePores.ocr" "StoneRidgeTilesExposure.c2r";
connectAttr "StoneRidgeTilesSurface.o1" "StoneRidgeTilesExposure.b";
connectAttr "StoneRidgeTilesBody0.o" "StoneRidgeTilesBody.i1[0]";
connectAttr "StoneRidgeTilesBody1.o" "StoneRidgeTilesBody.i1[1]";
connectAttr "StoneRidgeTilesBody2.o" "StoneRidgeTilesBody.i1[2]";
connectAttr "StoneRidgeTilesKilnSkin.o1" "StoneRidgeTilesBody0.i1";
connectAttr "StoneRidgeTilesExposure.opr" "StoneRidgeTilesBody1.i1";
connectAttr "StoneRidgeTilesSlipDrag.ocr" "StoneRidgeTilesBody2.i1";
connectAttr "StoneRidgeTilesRelief0.o" "StoneRidgeTilesRelief.i1[0]";
connectAttr "StoneRidgeTilesRelief1.o" "StoneRidgeTilesRelief.i1[1]";
connectAttr "StoneRidgeTilesContour.o1" "StoneRidgeTilesRelief0.i1";
connectAttr "StoneRidgeTilesExposure.opr" "StoneRidgeTilesRelief1.i1";
connectAttr "StoneRidgeTilesContact0.o" "StoneRidgeTilesContact.i1[0]";
connectAttr "StoneRidgeTilesContact1.o" "StoneRidgeTilesContact.i1[1]";
connectAttr "StoneRidgeTilesContact2.o" "StoneRidgeTilesContact.i1[2]";
connectAttr "StoneRidgeTilesContact3.o" "StoneRidgeTilesContact.i1[3]";
connectAttr "StoneRidgeTilesSurface.o1" "StoneRidgeTilesContact0.i1";
connectAttr "StoneRidgeTilesContour.o1" "StoneRidgeTilesContact1.i1";
connectAttr "StoneRidgeTilesFirePores.ocr" "StoneRidgeTilesContact2.i1";
connectAttr "StoneRidgeTilesSlipDrag.ocr" "StoneRidgeTilesContact3.i1";
connectAttr "StoneRidgeTilesContact.o1" "StoneRidgeTilesScatterRange.ipr";
connectAttr "StoneRidgeTilesScatterRange.opr" "StoneRidgeTilesScatter.v";
connectAttr "StoneRidgeTilesBody.o1" "StoneRidgeTilesLinearRange.ipr";
connectAttr "StoneRidgeTilesLinearRange.opr" "StoneRidgeTilesPigment.v";
connectAttr "StoneRidgeTilesRelief.o1" "StoneRidgeTilesStrike.bv";
connectAttr "StoneRidgeTilesPigment.oc" "StoneRidgeTiles.base_color";
connectAttr "StoneRidgeTilesScatter.ocr" "StoneRidgeTiles.specular_roughness";
connectAttr "StoneRidgeTilesStrike.o" "StoneRidgeTiles.n";
connectAttr "StoneRidgeTiles.out" "StoneRidgeTilesSG.ss";
connectAttr "StoneRidgeTilesBenchShape.iog" "StoneRidgeTilesSG.dsm" -na;
connectAttr "StoneRidgeTilesSG.msg" "materialInfo12.sg";
connectAttr "StoneRidgeTilesRelief.o1" "StoneRidgeTilesReading.i1x";
connectAttr "StoneRidgeTilesScatter.ocr" "StoneRidgeTilesReading.i1y";
connectAttr "StonePantilesBisqueScale.o" "StonePantilesBisque.uv";
connectAttr "StonePantilesBisqueScale.ofs" "StonePantilesBisque.fs";
connectAttr "StonePantilesFluxScale.o" "StonePantilesFlux.uv";
connectAttr "StonePantilesFluxScale.ofs" "StonePantilesFlux.fs";
connectAttr "StonePantilesDrawScale.o" "StonePantilesDraw.uv";
connectAttr "StonePantilesDrawScale.ofs" "StonePantilesDraw.fs";
connectAttr "StonePantilesRollScale.o" "StonePantilesRoll.uv";
connectAttr "StonePantilesRollScale.ofs" "StonePantilesRoll.fs";
connectAttr "StonePantilesRollSwell.o" "StonePantilesRollScale.ofv";
connectAttr "StonePantilesBisque.ocr" "StonePantilesRollSwell.i1";
connectAttr "StonePantilesNoseScale.o" "StonePantilesNose.uv";
connectAttr "StonePantilesNoseScale.ofs" "StonePantilesNose.fs";
connectAttr "StonePantilesLap0.o" "StonePantilesLap.i1[0]";
connectAttr "StonePantilesLap1.o" "StonePantilesLap.i1[1]";
connectAttr "StonePantilesNose.ocr" "StonePantilesLap0.i1";
connectAttr "StonePantilesRoll.ocr" "StonePantilesLap1.i1";
connectAttr "StonePantilesSurface0.o" "StonePantilesSurface.i1[0]";
connectAttr "StonePantilesSurface1.o" "StonePantilesSurface.i1[1]";
connectAttr "StonePantilesDraw.ocr" "StonePantilesSurface0.i1";
connectAttr "StonePantilesFlux.ocr" "StonePantilesSurface1.i1";
connectAttr "StonePantilesKilnSkin0.o" "StonePantilesKilnSkin.i1[0]";
connectAttr "StonePantilesKilnSkin1.o" "StonePantilesKilnSkin.i1[1]";
connectAttr "StonePantilesKilnSkin2.o" "StonePantilesKilnSkin.i1[2]";
connectAttr "StonePantilesBisque.ocr" "StonePantilesKilnSkin0.i1";
connectAttr "StonePantilesLap.o1" "StonePantilesKilnSkin1.i1";
connectAttr "StonePantilesSurface.o1" "StonePantilesKilnSkin2.i1";
connectAttr "StonePantilesContour0.o" "StonePantilesContour.i1[0]";
connectAttr "StonePantilesContour1.o" "StonePantilesContour.i1[1]";
connectAttr "StonePantilesContour2.o" "StonePantilesContour.i1[2]";
connectAttr "StonePantilesLap.o1" "StonePantilesContour0.i1";
connectAttr "StonePantilesDraw.ocr" "StonePantilesContour1.i1";
connectAttr "StonePantilesFlux.ocr" "StonePantilesContour2.i1";
connectAttr "StonePantilesFirePoresScale.o" "StonePantilesFirePores.uv";
connectAttr "StonePantilesFirePoresScale.ofs" "StonePantilesFirePores.fs";
connectAttr "StonePantilesSlipDragScale.o" "StonePantilesSlipDrag.uv";
connectAttr "StonePantilesSlipDragScale.ofs" "StonePantilesSlipDrag.fs";
connectAttr "StonePantilesSlipDrag.ocr" "StonePantilesExposure.c1r";
connectAttr "StonePantilesFirePores.ocr" "StonePantilesExposure.c2r";
connectAttr "StonePantilesSurface.o1" "StonePantilesExposure.b";
connectAttr "StonePantilesBody0.o" "StonePantilesBody.i1[0]";
connectAttr "StonePantilesBody1.o" "StonePantilesBody.i1[1]";
connectAttr "StonePantilesBody2.o" "StonePantilesBody.i1[2]";
connectAttr "StonePantilesKilnSkin.o1" "StonePantilesBody0.i1";
connectAttr "StonePantilesExposure.opr" "StonePantilesBody1.i1";
connectAttr "StonePantilesSlipDrag.ocr" "StonePantilesBody2.i1";
connectAttr "StonePantilesRelief0.o" "StonePantilesRelief.i1[0]";
connectAttr "StonePantilesRelief1.o" "StonePantilesRelief.i1[1]";
connectAttr "StonePantilesContour.o1" "StonePantilesRelief0.i1";
connectAttr "StonePantilesExposure.opr" "StonePantilesRelief1.i1";
connectAttr "StonePantilesContact0.o" "StonePantilesContact.i1[0]";
connectAttr "StonePantilesContact1.o" "StonePantilesContact.i1[1]";
connectAttr "StonePantilesContact2.o" "StonePantilesContact.i1[2]";
connectAttr "StonePantilesContact3.o" "StonePantilesContact.i1[3]";
connectAttr "StonePantilesSurface.o1" "StonePantilesContact0.i1";
connectAttr "StonePantilesContour.o1" "StonePantilesContact1.i1";
connectAttr "StonePantilesFirePores.ocr" "StonePantilesContact2.i1";
connectAttr "StonePantilesSlipDrag.ocr" "StonePantilesContact3.i1";
connectAttr "StonePantilesContact.o1" "StonePantilesScatterRange.ipr";
connectAttr "StonePantilesScatterRange.opr" "StonePantilesScatter.v";
connectAttr "StonePantilesBody.o1" "StonePantilesLinearRange.ipr";
connectAttr "StonePantilesLinearRange.opr" "StonePantilesPigment.v";
connectAttr "StonePantilesRelief.o1" "StonePantilesStrike.bv";
connectAttr "StonePantilesPigment.oc" "StonePantiles.base_color";
connectAttr "StonePantilesScatter.ocr" "StonePantiles.specular_roughness";
connectAttr "StonePantilesStrike.o" "StonePantiles.n";
connectAttr "StonePantiles.out" "StonePantilesSG.ss";
connectAttr "StonePantilesBenchShape.iog" "StonePantilesSG.dsm" -na;
connectAttr "StonePantilesSG.msg" "materialInfo13.sg";
connectAttr "StonePantilesRelief.o1" "StonePantilesReading.i1x";
connectAttr "StonePantilesScatter.ocr" "StonePantilesReading.i1y";
connectAttr "StonePlainClayRoofTilesBisqueScale.o" "StonePlainClayRoofTilesBisque.uv"
		;
connectAttr "StonePlainClayRoofTilesBisqueScale.ofs" "StonePlainClayRoofTilesBisque.fs"
		;
connectAttr "StonePlainClayRoofTilesFluxScale.o" "StonePlainClayRoofTilesFlux.uv"
		;
connectAttr "StonePlainClayRoofTilesFluxScale.ofs" "StonePlainClayRoofTilesFlux.fs"
		;
connectAttr "StonePlainClayRoofTilesDrawScale.o" "StonePlainClayRoofTilesDraw.uv"
		;
connectAttr "StonePlainClayRoofTilesDrawScale.ofs" "StonePlainClayRoofTilesDraw.fs"
		;
connectAttr "StonePlainClayRoofTilesRollScale.o" "StonePlainClayRoofTilesRoll.uv"
		;
connectAttr "StonePlainClayRoofTilesRollScale.ofs" "StonePlainClayRoofTilesRoll.fs"
		;
connectAttr "StonePlainClayRoofTilesRollSwell.o" "StonePlainClayRoofTilesRollScale.ofv"
		;
connectAttr "StonePlainClayRoofTilesBisque.ocr" "StonePlainClayRoofTilesRollSwell.i1"
		;
connectAttr "StonePlainClayRoofTilesNoseScale.o" "StonePlainClayRoofTilesNose.uv"
		;
connectAttr "StonePlainClayRoofTilesNoseScale.ofs" "StonePlainClayRoofTilesNose.fs"
		;
connectAttr "StonePlainClayRoofTilesLap0.o" "StonePlainClayRoofTilesLap.i1[0]";
connectAttr "StonePlainClayRoofTilesLap1.o" "StonePlainClayRoofTilesLap.i1[1]";
connectAttr "StonePlainClayRoofTilesNose.ocr" "StonePlainClayRoofTilesLap0.i1";
connectAttr "StonePlainClayRoofTilesRoll.ocr" "StonePlainClayRoofTilesLap1.i1";
connectAttr "StonePlainClayRoofTilesSurface0.o" "StonePlainClayRoofTilesSurface.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesSurface1.o" "StonePlainClayRoofTilesSurface.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesDraw.ocr" "StonePlainClayRoofTilesSurface0.i1"
		;
connectAttr "StonePlainClayRoofTilesFlux.ocr" "StonePlainClayRoofTilesSurface1.i1"
		;
connectAttr "StonePlainClayRoofTilesKilnSkin0.o" "StonePlainClayRoofTilesKilnSkin.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesKilnSkin1.o" "StonePlainClayRoofTilesKilnSkin.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesKilnSkin2.o" "StonePlainClayRoofTilesKilnSkin.i1[2]"
		;
connectAttr "StonePlainClayRoofTilesBisque.ocr" "StonePlainClayRoofTilesKilnSkin0.i1"
		;
connectAttr "StonePlainClayRoofTilesLap.o1" "StonePlainClayRoofTilesKilnSkin1.i1"
		;
connectAttr "StonePlainClayRoofTilesSurface.o1" "StonePlainClayRoofTilesKilnSkin2.i1"
		;
connectAttr "StonePlainClayRoofTilesContour0.o" "StonePlainClayRoofTilesContour.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesContour1.o" "StonePlainClayRoofTilesContour.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesContour2.o" "StonePlainClayRoofTilesContour.i1[2]"
		;
connectAttr "StonePlainClayRoofTilesLap.o1" "StonePlainClayRoofTilesContour0.i1"
		;
connectAttr "StonePlainClayRoofTilesDraw.ocr" "StonePlainClayRoofTilesContour1.i1"
		;
connectAttr "StonePlainClayRoofTilesFlux.ocr" "StonePlainClayRoofTilesContour2.i1"
		;
connectAttr "StonePlainClayRoofTilesFirePoresScale.o" "StonePlainClayRoofTilesFirePores.uv"
		;
connectAttr "StonePlainClayRoofTilesFirePoresScale.ofs" "StonePlainClayRoofTilesFirePores.fs"
		;
connectAttr "StonePlainClayRoofTilesSlipDragScale.o" "StonePlainClayRoofTilesSlipDrag.uv"
		;
connectAttr "StonePlainClayRoofTilesSlipDragScale.ofs" "StonePlainClayRoofTilesSlipDrag.fs"
		;
connectAttr "StonePlainClayRoofTilesSlipDrag.ocr" "StonePlainClayRoofTilesExposure.c1r"
		;
connectAttr "StonePlainClayRoofTilesFirePores.ocr" "StonePlainClayRoofTilesExposure.c2r"
		;
connectAttr "StonePlainClayRoofTilesSurface.o1" "StonePlainClayRoofTilesExposure.b"
		;
connectAttr "StonePlainClayRoofTilesBody0.o" "StonePlainClayRoofTilesBody.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesBody1.o" "StonePlainClayRoofTilesBody.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesBody2.o" "StonePlainClayRoofTilesBody.i1[2]"
		;
connectAttr "StonePlainClayRoofTilesKilnSkin.o1" "StonePlainClayRoofTilesBody0.i1"
		;
connectAttr "StonePlainClayRoofTilesExposure.opr" "StonePlainClayRoofTilesBody1.i1"
		;
connectAttr "StonePlainClayRoofTilesSlipDrag.ocr" "StonePlainClayRoofTilesBody2.i1"
		;
connectAttr "StonePlainClayRoofTilesRelief0.o" "StonePlainClayRoofTilesRelief.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesRelief1.o" "StonePlainClayRoofTilesRelief.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesContour.o1" "StonePlainClayRoofTilesRelief0.i1"
		;
connectAttr "StonePlainClayRoofTilesExposure.opr" "StonePlainClayRoofTilesRelief1.i1"
		;
connectAttr "StonePlainClayRoofTilesContact0.o" "StonePlainClayRoofTilesContact.i1[0]"
		;
connectAttr "StonePlainClayRoofTilesContact1.o" "StonePlainClayRoofTilesContact.i1[1]"
		;
connectAttr "StonePlainClayRoofTilesContact2.o" "StonePlainClayRoofTilesContact.i1[2]"
		;
connectAttr "StonePlainClayRoofTilesContact3.o" "StonePlainClayRoofTilesContact.i1[3]"
		;
connectAttr "StonePlainClayRoofTilesSurface.o1" "StonePlainClayRoofTilesContact0.i1"
		;
connectAttr "StonePlainClayRoofTilesContour.o1" "StonePlainClayRoofTilesContact1.i1"
		;
connectAttr "StonePlainClayRoofTilesFirePores.ocr" "StonePlainClayRoofTilesContact2.i1"
		;
connectAttr "StonePlainClayRoofTilesSlipDrag.ocr" "StonePlainClayRoofTilesContact3.i1"
		;
connectAttr "StonePlainClayRoofTilesContact.o1" "StonePlainClayRoofTilesScatterRange.ipr"
		;
connectAttr "StonePlainClayRoofTilesScatterRange.opr" "StonePlainClayRoofTilesScatter.v"
		;
connectAttr "StonePlainClayRoofTilesBody.o1" "StonePlainClayRoofTilesLinearRange.ipr"
		;
connectAttr "StonePlainClayRoofTilesLinearRange.opr" "StonePlainClayRoofTilesPigment.v"
		;
connectAttr "StonePlainClayRoofTilesRelief.o1" "StonePlainClayRoofTilesStrike.bv"
		;
connectAttr "StonePlainClayRoofTilesPigment.oc" "StonePlainClayRoofTiles.base_color"
		;
connectAttr "StonePlainClayRoofTilesScatter.ocr" "StonePlainClayRoofTiles.specular_roughness"
		;
connectAttr "StonePlainClayRoofTilesStrike.o" "StonePlainClayRoofTiles.n";
connectAttr "StonePlainClayRoofTiles.out" "StonePlainClayRoofTilesSG.ss";
connectAttr "StonePlainClayRoofTilesBenchShape.iog" "StonePlainClayRoofTilesSG.dsm"
		 -na;
connectAttr "StonePlainClayRoofTilesSG.msg" "materialInfo14.sg";
connectAttr "StonePlainClayRoofTilesRelief.o1" "StonePlainClayRoofTilesReading.i1x"
		;
connectAttr "StonePlainClayRoofTilesScatter.ocr" "StonePlainClayRoofTilesReading.i1y"
		;
connectAttr "StoneChimneyPotClayBisqueScale.o" "StoneChimneyPotClayBisque.uv";
connectAttr "StoneChimneyPotClayBisqueScale.ofs" "StoneChimneyPotClayBisque.fs";
connectAttr "StoneChimneyPotClayFluxScale.o" "StoneChimneyPotClayFlux.uv";
connectAttr "StoneChimneyPotClayFluxScale.ofs" "StoneChimneyPotClayFlux.fs";
connectAttr "StoneChimneyPotClayDrawScale.o" "StoneChimneyPotClayDraw.uv";
connectAttr "StoneChimneyPotClayDrawScale.ofs" "StoneChimneyPotClayDraw.fs";
connectAttr "StoneChimneyPotClayRollScale.o" "StoneChimneyPotClayRoll.uv";
connectAttr "StoneChimneyPotClayRollScale.ofs" "StoneChimneyPotClayRoll.fs";
connectAttr "StoneChimneyPotClayRollSwell.o" "StoneChimneyPotClayRollScale.ofv";
connectAttr "StoneChimneyPotClayBisque.ocr" "StoneChimneyPotClayRollSwell.i1";
connectAttr "StoneChimneyPotClayCollarScale.o" "StoneChimneyPotClayCollar.uv";
connectAttr "StoneChimneyPotClayCollarScale.ofs" "StoneChimneyPotClayCollar.fs";
connectAttr "StoneChimneyPotClaySurface0.o" "StoneChimneyPotClaySurface.i1[0]";
connectAttr "StoneChimneyPotClaySurface1.o" "StoneChimneyPotClaySurface.i1[1]";
connectAttr "StoneChimneyPotClayDraw.ocr" "StoneChimneyPotClaySurface0.i1";
connectAttr "StoneChimneyPotClayFlux.ocr" "StoneChimneyPotClaySurface1.i1";
connectAttr "StoneChimneyPotClayKilnSkin0.o" "StoneChimneyPotClayKilnSkin.i1[0]"
		;
connectAttr "StoneChimneyPotClayKilnSkin1.o" "StoneChimneyPotClayKilnSkin.i1[1]"
		;
connectAttr "StoneChimneyPotClayKilnSkin2.o" "StoneChimneyPotClayKilnSkin.i1[2]"
		;
connectAttr "StoneChimneyPotClayBisque.ocr" "StoneChimneyPotClayKilnSkin0.i1";
connectAttr "StoneChimneyPotClayCollar.ocr" "StoneChimneyPotClayKilnSkin1.i1";
connectAttr "StoneChimneyPotClaySurface.o1" "StoneChimneyPotClayKilnSkin2.i1";
connectAttr "StoneChimneyPotClayContour0.o" "StoneChimneyPotClayContour.i1[0]";
connectAttr "StoneChimneyPotClayContour1.o" "StoneChimneyPotClayContour.i1[1]";
connectAttr "StoneChimneyPotClayContour2.o" "StoneChimneyPotClayContour.i1[2]";
connectAttr "StoneChimneyPotClayCollar.ocr" "StoneChimneyPotClayContour0.i1";
connectAttr "StoneChimneyPotClayDraw.ocr" "StoneChimneyPotClayContour1.i1";
connectAttr "StoneChimneyPotClayFlux.ocr" "StoneChimneyPotClayContour2.i1";
connectAttr "StoneChimneyPotClayFirePoresScale.o" "StoneChimneyPotClayFirePores.uv"
		;
connectAttr "StoneChimneyPotClayFirePoresScale.ofs" "StoneChimneyPotClayFirePores.fs"
		;
connectAttr "StoneChimneyPotClaySlipDragScale.o" "StoneChimneyPotClaySlipDrag.uv"
		;
connectAttr "StoneChimneyPotClaySlipDragScale.ofs" "StoneChimneyPotClaySlipDrag.fs"
		;
connectAttr "StoneChimneyPotClaySlipDrag.ocr" "StoneChimneyPotClayExposure.c1r";
connectAttr "StoneChimneyPotClayFirePores.ocr" "StoneChimneyPotClayExposure.c2r"
		;
connectAttr "StoneChimneyPotClaySurface.o1" "StoneChimneyPotClayExposure.b";
connectAttr "StoneChimneyPotClayBody0.o" "StoneChimneyPotClayBody.i1[0]";
connectAttr "StoneChimneyPotClayBody1.o" "StoneChimneyPotClayBody.i1[1]";
connectAttr "StoneChimneyPotClayBody2.o" "StoneChimneyPotClayBody.i1[2]";
connectAttr "StoneChimneyPotClayKilnSkin.o1" "StoneChimneyPotClayBody0.i1";
connectAttr "StoneChimneyPotClayExposure.opr" "StoneChimneyPotClayBody1.i1";
connectAttr "StoneChimneyPotClaySlipDrag.ocr" "StoneChimneyPotClayBody2.i1";
connectAttr "StoneChimneyPotClayRelief0.o" "StoneChimneyPotClayRelief.i1[0]";
connectAttr "StoneChimneyPotClayRelief1.o" "StoneChimneyPotClayRelief.i1[1]";
connectAttr "StoneChimneyPotClayContour.o1" "StoneChimneyPotClayRelief0.i1";
connectAttr "StoneChimneyPotClayExposure.opr" "StoneChimneyPotClayRelief1.i1";
connectAttr "StoneChimneyPotClayContact0.o" "StoneChimneyPotClayContact.i1[0]";
connectAttr "StoneChimneyPotClayContact1.o" "StoneChimneyPotClayContact.i1[1]";
connectAttr "StoneChimneyPotClayContact2.o" "StoneChimneyPotClayContact.i1[2]";
connectAttr "StoneChimneyPotClayContact3.o" "StoneChimneyPotClayContact.i1[3]";
connectAttr "StoneChimneyPotClaySurface.o1" "StoneChimneyPotClayContact0.i1";
connectAttr "StoneChimneyPotClayContour.o1" "StoneChimneyPotClayContact1.i1";
connectAttr "StoneChimneyPotClayFirePores.ocr" "StoneChimneyPotClayContact2.i1";
connectAttr "StoneChimneyPotClaySlipDrag.ocr" "StoneChimneyPotClayContact3.i1";
connectAttr "StoneChimneyPotClayContact.o1" "StoneChimneyPotClayScatterRange.ipr"
		;
connectAttr "StoneChimneyPotClayScatterRange.opr" "StoneChimneyPotClayScatter.v"
		;
connectAttr "StoneChimneyPotClayBody.o1" "StoneChimneyPotClayLinearRange.ipr";
connectAttr "StoneChimneyPotClayLinearRange.opr" "StoneChimneyPotClayPigment.v";
connectAttr "StoneChimneyPotClayRelief.o1" "StoneChimneyPotClayStrike.bv";
connectAttr "StoneChimneyPotClayPigment.oc" "StoneChimneyPotClay.base_color";
connectAttr "StoneChimneyPotClayScatter.ocr" "StoneChimneyPotClay.specular_roughness"
		;
connectAttr "StoneChimneyPotClayStrike.o" "StoneChimneyPotClay.n";
connectAttr "StoneChimneyPotClay.out" "StoneChimneyPotClaySG.ss";
connectAttr "StoneChimneyPotClayBenchShape.iog" "StoneChimneyPotClaySG.dsm" -na;
connectAttr "StoneChimneyPotClaySG.msg" "materialInfo15.sg";
connectAttr "StoneChimneyPotClayRelief.o1" "StoneChimneyPotClayReading.i1x";
connectAttr "StoneChimneyPotClayScatter.ocr" "StoneChimneyPotClayReading.i1y";
connectAttr "StoneSlipwareBisqueScale.o" "StoneSlipwareBisque.uv";
connectAttr "StoneSlipwareBisqueScale.ofs" "StoneSlipwareBisque.fs";
connectAttr "StoneSlipwareFluxScale.o" "StoneSlipwareFlux.uv";
connectAttr "StoneSlipwareFluxScale.ofs" "StoneSlipwareFlux.fs";
connectAttr "StoneSlipwareTrailScale.o" "StoneSlipwareTrail.uv";
connectAttr "StoneSlipwareTrailScale.ofs" "StoneSlipwareTrail.fs";
connectAttr "StoneSlipwareCombedScale.o" "StoneSlipwareCombed.uv";
connectAttr "StoneSlipwareCombedScale.ofs" "StoneSlipwareCombed.fs";
connectAttr "StoneSlipwareCombedSwell.o" "StoneSlipwareCombedScale.ofv";
connectAttr "StoneSlipwareTrail.ocr" "StoneSlipwareCombedSwell.i1";
connectAttr "StoneSlipwareEnamel0.o" "StoneSlipwareEnamel.i1[0]";
connectAttr "StoneSlipwareEnamel1.o" "StoneSlipwareEnamel.i1[1]";
connectAttr "StoneSlipwareEnamel2.o" "StoneSlipwareEnamel.i1[2]";
connectAttr "StoneSlipwareCombed.ocr" "StoneSlipwareEnamel0.i1";
connectAttr "StoneSlipwareBisque.ocr" "StoneSlipwareEnamel1.i1";
connectAttr "StoneSlipwareFlux.ocr" "StoneSlipwareEnamel2.i1";
connectAttr "StoneSlipwareBead0.o" "StoneSlipwareBead.i1[0]";
connectAttr "StoneSlipwareBead1.o" "StoneSlipwareBead.i1[1]";
connectAttr "StoneSlipwareBead2.o" "StoneSlipwareBead.i1[2]";
connectAttr "StoneSlipwareBisque.ocr" "StoneSlipwareBead0.i1";
connectAttr "StoneSlipwareCombed.ocr" "StoneSlipwareBead1.i1";
connectAttr "StoneSlipwareFlux.ocr" "StoneSlipwareBead2.i1";
connectAttr "StoneSlipwareFirePoresScale.o" "StoneSlipwareFirePores.uv";
connectAttr "StoneSlipwareFirePoresScale.ofs" "StoneSlipwareFirePores.fs";
connectAttr "StoneSlipwareSlipDragScale.o" "StoneSlipwareSlipDrag.uv";
connectAttr "StoneSlipwareSlipDragScale.ofs" "StoneSlipwareSlipDrag.fs";
connectAttr "StoneSlipwareSlipDrag.ocr" "StoneSlipwareExposure.c1r";
connectAttr "StoneSlipwareFirePores.ocr" "StoneSlipwareExposure.c2r";
connectAttr "StoneSlipwareFlux.ocr" "StoneSlipwareExposure.b";
connectAttr "StoneSlipwareBody0.o" "StoneSlipwareBody.i1[0]";
connectAttr "StoneSlipwareBody1.o" "StoneSlipwareBody.i1[1]";
connectAttr "StoneSlipwareBody2.o" "StoneSlipwareBody.i1[2]";
connectAttr "StoneSlipwareEnamel.o1" "StoneSlipwareBody0.i1";
connectAttr "StoneSlipwareExposure.opr" "StoneSlipwareBody1.i1";
connectAttr "StoneSlipwareSlipDrag.ocr" "StoneSlipwareBody2.i1";
connectAttr "StoneSlipwareRelief0.o" "StoneSlipwareRelief.i1[0]";
connectAttr "StoneSlipwareRelief1.o" "StoneSlipwareRelief.i1[1]";
connectAttr "StoneSlipwareBead.o1" "StoneSlipwareRelief0.i1";
connectAttr "StoneSlipwareExposure.opr" "StoneSlipwareRelief1.i1";
connectAttr "StoneSlipwareContact0.o" "StoneSlipwareContact.i1[0]";
connectAttr "StoneSlipwareContact1.o" "StoneSlipwareContact.i1[1]";
connectAttr "StoneSlipwareContact2.o" "StoneSlipwareContact.i1[2]";
connectAttr "StoneSlipwareContact3.o" "StoneSlipwareContact.i1[3]";
connectAttr "StoneSlipwareFlux.ocr" "StoneSlipwareContact0.i1";
connectAttr "StoneSlipwareBead.o1" "StoneSlipwareContact1.i1";
connectAttr "StoneSlipwareFirePores.ocr" "StoneSlipwareContact2.i1";
connectAttr "StoneSlipwareSlipDrag.ocr" "StoneSlipwareContact3.i1";
connectAttr "StoneSlipwareContact.o1" "StoneSlipwareScatterRange.ipr";
connectAttr "StoneSlipwareScatterRange.opr" "StoneSlipwareScatter.v";
connectAttr "StoneSlipwareBody.o1" "StoneSlipwareLinearRange.ipr";
connectAttr "StoneSlipwareLinearRange.opr" "StoneSlipwarePigment.v";
connectAttr "StoneSlipwareRelief.o1" "StoneSlipwareStrike.bv";
connectAttr "StoneSlipwareScatter.ocr" "StoneSlipware.coat_roughness";
connectAttr "StoneSlipwarePigment.oc" "StoneSlipware.base_color";
connectAttr "StoneSlipwareScatter.ocr" "StoneSlipware.specular_roughness";
connectAttr "StoneSlipwareStrike.o" "StoneSlipware.n";
connectAttr "StoneSlipware.out" "StoneSlipwareSG.ss";
connectAttr "StoneSlipwareBenchShape.iog" "StoneSlipwareSG.dsm" -na;
connectAttr "StoneSlipwareSG.msg" "materialInfo16.sg";
connectAttr "StoneSlipwareRelief.o1" "StoneSlipwareReading.i1x";
connectAttr "StoneSlipwareScatter.ocr" "StoneSlipwareReading.i1y";
connectAttr "StoneLeadGlazedEarthenwareBisqueScale.o" "StoneLeadGlazedEarthenwareBisque.uv"
		;
connectAttr "StoneLeadGlazedEarthenwareBisqueScale.ofs" "StoneLeadGlazedEarthenwareBisque.fs"
		;
connectAttr "StoneLeadGlazedEarthenwareFluxScale.o" "StoneLeadGlazedEarthenwareFlux.uv"
		;
connectAttr "StoneLeadGlazedEarthenwareFluxScale.ofs" "StoneLeadGlazedEarthenwareFlux.fs"
		;
connectAttr "StoneLeadGlazedEarthenwareThrowScale.o" "StoneLeadGlazedEarthenwareThrow.uv"
		;
connectAttr "StoneLeadGlazedEarthenwareThrowScale.ofs" "StoneLeadGlazedEarthenwareThrow.fs"
		;
connectAttr "StoneLeadGlazedEarthenwareThrowSwell.o" "StoneLeadGlazedEarthenwareThrowScale.ofv"
		;
connectAttr "StoneLeadGlazedEarthenwareBisque.ocr" "StoneLeadGlazedEarthenwareThrowSwell.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareEnamel0.o" "StoneLeadGlazedEarthenwareEnamel.i1[0]"
		;
connectAttr "StoneLeadGlazedEarthenwareEnamel1.o" "StoneLeadGlazedEarthenwareEnamel.i1[1]"
		;
connectAttr "StoneLeadGlazedEarthenwareEnamel2.o" "StoneLeadGlazedEarthenwareEnamel.i1[2]"
		;
connectAttr "StoneLeadGlazedEarthenwareThrow.ocr" "StoneLeadGlazedEarthenwareEnamel0.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareBisque.ocr" "StoneLeadGlazedEarthenwareEnamel1.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareFlux.ocr" "StoneLeadGlazedEarthenwareEnamel2.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareBead0.o" "StoneLeadGlazedEarthenwareBead.i1[0]"
		;
connectAttr "StoneLeadGlazedEarthenwareBead1.o" "StoneLeadGlazedEarthenwareBead.i1[1]"
		;
connectAttr "StoneLeadGlazedEarthenwareBead2.o" "StoneLeadGlazedEarthenwareBead.i1[2]"
		;
connectAttr "StoneLeadGlazedEarthenwareBisque.ocr" "StoneLeadGlazedEarthenwareBead0.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareThrow.ocr" "StoneLeadGlazedEarthenwareBead1.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareFlux.ocr" "StoneLeadGlazedEarthenwareBead2.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareFirePoresScale.o" "StoneLeadGlazedEarthenwareFirePores.uv"
		;
connectAttr "StoneLeadGlazedEarthenwareFirePoresScale.ofs" "StoneLeadGlazedEarthenwareFirePores.fs"
		;
connectAttr "StoneLeadGlazedEarthenwareSlipDragScale.o" "StoneLeadGlazedEarthenwareSlipDrag.uv"
		;
connectAttr "StoneLeadGlazedEarthenwareSlipDragScale.ofs" "StoneLeadGlazedEarthenwareSlipDrag.fs"
		;
connectAttr "StoneLeadGlazedEarthenwareSlipDrag.ocr" "StoneLeadGlazedEarthenwareExposure.c1r"
		;
connectAttr "StoneLeadGlazedEarthenwareFirePores.ocr" "StoneLeadGlazedEarthenwareExposure.c2r"
		;
connectAttr "StoneLeadGlazedEarthenwareFlux.ocr" "StoneLeadGlazedEarthenwareExposure.b"
		;
connectAttr "StoneLeadGlazedEarthenwareBody0.o" "StoneLeadGlazedEarthenwareBody.i1[0]"
		;
connectAttr "StoneLeadGlazedEarthenwareBody1.o" "StoneLeadGlazedEarthenwareBody.i1[1]"
		;
connectAttr "StoneLeadGlazedEarthenwareBody2.o" "StoneLeadGlazedEarthenwareBody.i1[2]"
		;
connectAttr "StoneLeadGlazedEarthenwareEnamel.o1" "StoneLeadGlazedEarthenwareBody0.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareExposure.opr" "StoneLeadGlazedEarthenwareBody1.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareSlipDrag.ocr" "StoneLeadGlazedEarthenwareBody2.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareRelief0.o" "StoneLeadGlazedEarthenwareRelief.i1[0]"
		;
connectAttr "StoneLeadGlazedEarthenwareRelief1.o" "StoneLeadGlazedEarthenwareRelief.i1[1]"
		;
connectAttr "StoneLeadGlazedEarthenwareBead.o1" "StoneLeadGlazedEarthenwareRelief0.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareExposure.opr" "StoneLeadGlazedEarthenwareRelief1.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareContact0.o" "StoneLeadGlazedEarthenwareContact.i1[0]"
		;
connectAttr "StoneLeadGlazedEarthenwareContact1.o" "StoneLeadGlazedEarthenwareContact.i1[1]"
		;
connectAttr "StoneLeadGlazedEarthenwareContact2.o" "StoneLeadGlazedEarthenwareContact.i1[2]"
		;
connectAttr "StoneLeadGlazedEarthenwareContact3.o" "StoneLeadGlazedEarthenwareContact.i1[3]"
		;
connectAttr "StoneLeadGlazedEarthenwareFlux.ocr" "StoneLeadGlazedEarthenwareContact0.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareBead.o1" "StoneLeadGlazedEarthenwareContact1.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareFirePores.ocr" "StoneLeadGlazedEarthenwareContact2.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareSlipDrag.ocr" "StoneLeadGlazedEarthenwareContact3.i1"
		;
connectAttr "StoneLeadGlazedEarthenwareContact.o1" "StoneLeadGlazedEarthenwareScatterRange.ipr"
		;
connectAttr "StoneLeadGlazedEarthenwareScatterRange.opr" "StoneLeadGlazedEarthenwareScatter.v"
		;
connectAttr "StoneLeadGlazedEarthenwareBody.o1" "StoneLeadGlazedEarthenwareLinearRange.ipr"
		;
connectAttr "StoneLeadGlazedEarthenwareLinearRange.opr" "StoneLeadGlazedEarthenwarePigment.v"
		;
connectAttr "StoneLeadGlazedEarthenwareRelief.o1" "StoneLeadGlazedEarthenwareStrike.bv"
		;
connectAttr "StoneLeadGlazedEarthenwareScatter.ocr" "StoneLeadGlazedEarthenware.coat_roughness"
		;
connectAttr "StoneLeadGlazedEarthenwarePigment.oc" "StoneLeadGlazedEarthenware.base_color"
		;
connectAttr "StoneLeadGlazedEarthenwareScatter.ocr" "StoneLeadGlazedEarthenware.specular_roughness"
		;
connectAttr "StoneLeadGlazedEarthenwareStrike.o" "StoneLeadGlazedEarthenware.n";
connectAttr "StoneLeadGlazedEarthenware.out" "StoneLeadGlazedEarthenwareSG.ss";
connectAttr "StoneLeadGlazedEarthenwareBenchShape.iog" "StoneLeadGlazedEarthenwareSG.dsm"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareSG.msg" "materialInfo17.sg";
connectAttr "StoneLeadGlazedEarthenwareRelief.o1" "StoneLeadGlazedEarthenwareReading.i1x"
		;
connectAttr "StoneLeadGlazedEarthenwareScatter.ocr" "StoneLeadGlazedEarthenwareReading.i1y"
		;
connectAttr "StonePorcelainBisqueScale.o" "StonePorcelainBisque.uv";
connectAttr "StonePorcelainBisqueScale.ofs" "StonePorcelainBisque.fs";
connectAttr "StonePorcelainFluxScale.o" "StonePorcelainFlux.uv";
connectAttr "StonePorcelainFluxScale.ofs" "StonePorcelainFlux.fs";
connectAttr "StonePorcelainThrowScale.o" "StonePorcelainThrow.uv";
connectAttr "StonePorcelainThrowScale.ofs" "StonePorcelainThrow.fs";
connectAttr "StonePorcelainThrowSwell.o" "StonePorcelainThrowScale.ofv";
connectAttr "StonePorcelainBisque.ocr" "StonePorcelainThrowSwell.i1";
connectAttr "StonePorcelainEnamel0.o" "StonePorcelainEnamel.i1[0]";
connectAttr "StonePorcelainEnamel1.o" "StonePorcelainEnamel.i1[1]";
connectAttr "StonePorcelainEnamel2.o" "StonePorcelainEnamel.i1[2]";
connectAttr "StonePorcelainThrow.ocr" "StonePorcelainEnamel0.i1";
connectAttr "StonePorcelainBisque.ocr" "StonePorcelainEnamel1.i1";
connectAttr "StonePorcelainFlux.ocr" "StonePorcelainEnamel2.i1";
connectAttr "StonePorcelainBead0.o" "StonePorcelainBead.i1[0]";
connectAttr "StonePorcelainBead1.o" "StonePorcelainBead.i1[1]";
connectAttr "StonePorcelainBead2.o" "StonePorcelainBead.i1[2]";
connectAttr "StonePorcelainBisque.ocr" "StonePorcelainBead0.i1";
connectAttr "StonePorcelainThrow.ocr" "StonePorcelainBead1.i1";
connectAttr "StonePorcelainFlux.ocr" "StonePorcelainBead2.i1";
connectAttr "StonePorcelainFirePoresScale.o" "StonePorcelainFirePores.uv";
connectAttr "StonePorcelainFirePoresScale.ofs" "StonePorcelainFirePores.fs";
connectAttr "StonePorcelainSlipDragScale.o" "StonePorcelainSlipDrag.uv";
connectAttr "StonePorcelainSlipDragScale.ofs" "StonePorcelainSlipDrag.fs";
connectAttr "StonePorcelainSlipDrag.ocr" "StonePorcelainExposure.c1r";
connectAttr "StonePorcelainFirePores.ocr" "StonePorcelainExposure.c2r";
connectAttr "StonePorcelainFlux.ocr" "StonePorcelainExposure.b";
connectAttr "StonePorcelainBody0.o" "StonePorcelainBody.i1[0]";
connectAttr "StonePorcelainBody1.o" "StonePorcelainBody.i1[1]";
connectAttr "StonePorcelainBody2.o" "StonePorcelainBody.i1[2]";
connectAttr "StonePorcelainEnamel.o1" "StonePorcelainBody0.i1";
connectAttr "StonePorcelainExposure.opr" "StonePorcelainBody1.i1";
connectAttr "StonePorcelainSlipDrag.ocr" "StonePorcelainBody2.i1";
connectAttr "StonePorcelainRelief0.o" "StonePorcelainRelief.i1[0]";
connectAttr "StonePorcelainRelief1.o" "StonePorcelainRelief.i1[1]";
connectAttr "StonePorcelainBead.o1" "StonePorcelainRelief0.i1";
connectAttr "StonePorcelainExposure.opr" "StonePorcelainRelief1.i1";
connectAttr "StonePorcelainContact0.o" "StonePorcelainContact.i1[0]";
connectAttr "StonePorcelainContact1.o" "StonePorcelainContact.i1[1]";
connectAttr "StonePorcelainContact2.o" "StonePorcelainContact.i1[2]";
connectAttr "StonePorcelainContact3.o" "StonePorcelainContact.i1[3]";
connectAttr "StonePorcelainFlux.ocr" "StonePorcelainContact0.i1";
connectAttr "StonePorcelainBead.o1" "StonePorcelainContact1.i1";
connectAttr "StonePorcelainFirePores.ocr" "StonePorcelainContact2.i1";
connectAttr "StonePorcelainSlipDrag.ocr" "StonePorcelainContact3.i1";
connectAttr "StonePorcelainContact.o1" "StonePorcelainScatterRange.ipr";
connectAttr "StonePorcelainScatterRange.opr" "StonePorcelainScatter.v";
connectAttr "StonePorcelainBody.o1" "StonePorcelainLinearRange.ipr";
connectAttr "StonePorcelainLinearRange.opr" "StonePorcelainPigment.v";
connectAttr "StonePorcelainRelief.o1" "StonePorcelainStrike.bv";
connectAttr "StonePorcelainScatter.ocr" "StonePorcelain.coat_roughness";
connectAttr "StonePorcelainPigment.oc" "StonePorcelain.base_color";
connectAttr "StonePorcelainScatter.ocr" "StonePorcelain.specular_roughness";
connectAttr "StonePorcelainStrike.o" "StonePorcelain.n";
connectAttr "StonePorcelain.out" "StonePorcelainSG.ss";
connectAttr "StonePorcelainBenchShape.iog" "StonePorcelainSG.dsm" -na;
connectAttr "StonePorcelainSG.msg" "materialInfo18.sg";
connectAttr "StonePorcelainRelief.o1" "StonePorcelainReading.i1x";
connectAttr "StonePorcelainScatter.ocr" "StonePorcelainReading.i1y";
connectAttr "StoneBoneChinaBisqueScale.o" "StoneBoneChinaBisque.uv";
connectAttr "StoneBoneChinaBisqueScale.ofs" "StoneBoneChinaBisque.fs";
connectAttr "StoneBoneChinaFluxScale.o" "StoneBoneChinaFlux.uv";
connectAttr "StoneBoneChinaFluxScale.ofs" "StoneBoneChinaFlux.fs";
connectAttr "StoneBoneChinaMouldingScale.o" "StoneBoneChinaMoulding.uv";
connectAttr "StoneBoneChinaMouldingScale.ofs" "StoneBoneChinaMoulding.fs";
connectAttr "StoneBoneChinaRimScale.o" "StoneBoneChinaRim.uv";
connectAttr "StoneBoneChinaRimScale.ofs" "StoneBoneChinaRim.fs";
connectAttr "StoneBoneChinaMoulding.ocr" "StoneBoneChinaLining.c1r";
connectAttr "StoneBoneChinaRim.ocr" "StoneBoneChinaLining.b";
connectAttr "StoneBoneChinaPool0.o" "StoneBoneChinaPool.i1[0]";
connectAttr "StoneBoneChinaPool1.o" "StoneBoneChinaPool.i1[1]";
connectAttr "StoneBoneChinaLining.opr" "StoneBoneChinaPool0.i1";
connectAttr "StoneBoneChinaFlux.ocr" "StoneBoneChinaPool1.i1";
connectAttr "StoneBoneChinaColouredSlip0.o" "StoneBoneChinaColouredSlip.i1[0]";
connectAttr "StoneBoneChinaColouredSlip1.o" "StoneBoneChinaColouredSlip.i1[1]";
connectAttr "StoneBoneChinaColouredSlip2.o" "StoneBoneChinaColouredSlip.i1[2]";
connectAttr "StoneBoneChinaBisque.ocr" "StoneBoneChinaColouredSlip0.i1";
connectAttr "StoneBoneChinaLining.opr" "StoneBoneChinaColouredSlip1.i1";
connectAttr "StoneBoneChinaFlux.ocr" "StoneBoneChinaColouredSlip2.i1";
connectAttr "StoneBoneChinaGlost0.o" "StoneBoneChinaGlost.i1[0]";
connectAttr "StoneBoneChinaGlost1.o" "StoneBoneChinaGlost.i1[1]";
connectAttr "StoneBoneChinaGlost2.o" "StoneBoneChinaGlost.i1[2]";
connectAttr "StoneBoneChinaLining.opr" "StoneBoneChinaGlost0.i1";
connectAttr "StoneBoneChinaBisque.ocr" "StoneBoneChinaGlost1.i1";
connectAttr "StoneBoneChinaFlux.ocr" "StoneBoneChinaGlost2.i1";
connectAttr "StoneBoneChinaFirePoresScale.o" "StoneBoneChinaFirePores.uv";
connectAttr "StoneBoneChinaFirePoresScale.ofs" "StoneBoneChinaFirePores.fs";
connectAttr "StoneBoneChinaSlipDragScale.o" "StoneBoneChinaSlipDrag.uv";
connectAttr "StoneBoneChinaSlipDragScale.ofs" "StoneBoneChinaSlipDrag.fs";
connectAttr "StoneBoneChinaSlipDrag.ocr" "StoneBoneChinaExposure.c1r";
connectAttr "StoneBoneChinaFirePores.ocr" "StoneBoneChinaExposure.c2r";
connectAttr "StoneBoneChinaPool.o1" "StoneBoneChinaExposure.b";
connectAttr "StoneBoneChinaBody0.o" "StoneBoneChinaBody.i1[0]";
connectAttr "StoneBoneChinaBody1.o" "StoneBoneChinaBody.i1[1]";
connectAttr "StoneBoneChinaBody2.o" "StoneBoneChinaBody.i1[2]";
connectAttr "StoneBoneChinaColouredSlip.o1" "StoneBoneChinaBody0.i1";
connectAttr "StoneBoneChinaExposure.opr" "StoneBoneChinaBody1.i1";
connectAttr "StoneBoneChinaSlipDrag.ocr" "StoneBoneChinaBody2.i1";
connectAttr "StoneBoneChinaRelief0.o" "StoneBoneChinaRelief.i1[0]";
connectAttr "StoneBoneChinaRelief1.o" "StoneBoneChinaRelief.i1[1]";
connectAttr "StoneBoneChinaGlost.o1" "StoneBoneChinaRelief0.i1";
connectAttr "StoneBoneChinaExposure.opr" "StoneBoneChinaRelief1.i1";
connectAttr "StoneBoneChinaContact0.o" "StoneBoneChinaContact.i1[0]";
connectAttr "StoneBoneChinaContact1.o" "StoneBoneChinaContact.i1[1]";
connectAttr "StoneBoneChinaContact2.o" "StoneBoneChinaContact.i1[2]";
connectAttr "StoneBoneChinaContact3.o" "StoneBoneChinaContact.i1[3]";
connectAttr "StoneBoneChinaPool.o1" "StoneBoneChinaContact0.i1";
connectAttr "StoneBoneChinaGlost.o1" "StoneBoneChinaContact1.i1";
connectAttr "StoneBoneChinaFirePores.ocr" "StoneBoneChinaContact2.i1";
connectAttr "StoneBoneChinaSlipDrag.ocr" "StoneBoneChinaContact3.i1";
connectAttr "StoneBoneChinaContact.o1" "StoneBoneChinaScatterRange.ipr";
connectAttr "StoneBoneChinaScatterRange.opr" "StoneBoneChinaScatter.v";
connectAttr "StoneBoneChinaBody.o1" "StoneBoneChinaLinearRange.ipr";
connectAttr "StoneBoneChinaLinearRange.opr" "StoneBoneChinaPigment.v";
connectAttr "StoneBoneChinaRelief.o1" "StoneBoneChinaStrike.bv";
connectAttr "StoneBoneChinaScatter.ocr" "StoneBoneChina.coat_roughness";
connectAttr "StoneBoneChinaPigment.oc" "StoneBoneChina.base_color";
connectAttr "StoneBoneChinaScatter.ocr" "StoneBoneChina.specular_roughness";
connectAttr "StoneBoneChinaStrike.o" "StoneBoneChina.n";
connectAttr "StoneBoneChina.out" "StoneBoneChinaSG.ss";
connectAttr "StoneBoneChinaBenchShape.iog" "StoneBoneChinaSG.dsm" -na;
connectAttr "StoneBoneChinaSG.msg" "materialInfo19.sg";
connectAttr "StoneBoneChinaRelief.o1" "StoneBoneChinaReading.i1x";
connectAttr "StoneBoneChinaScatter.ocr" "StoneBoneChinaReading.i1y";
connectAttr "StoneIronstoneChinaBisqueScale.o" "StoneIronstoneChinaBisque.uv";
connectAttr "StoneIronstoneChinaBisqueScale.ofs" "StoneIronstoneChinaBisque.fs";
connectAttr "StoneIronstoneChinaFluxScale.o" "StoneIronstoneChinaFlux.uv";
connectAttr "StoneIronstoneChinaFluxScale.ofs" "StoneIronstoneChinaFlux.fs";
connectAttr "StoneIronstoneChinaMouldingScale.o" "StoneIronstoneChinaMoulding.uv"
		;
connectAttr "StoneIronstoneChinaMouldingScale.ofs" "StoneIronstoneChinaMoulding.fs"
		;
connectAttr "StoneIronstoneChinaPool0.o" "StoneIronstoneChinaPool.i1[0]";
connectAttr "StoneIronstoneChinaPool1.o" "StoneIronstoneChinaPool.i1[1]";
connectAttr "StoneIronstoneChinaMoulding.ocr" "StoneIronstoneChinaPool0.i1";
connectAttr "StoneIronstoneChinaFlux.ocr" "StoneIronstoneChinaPool1.i1";
connectAttr "StoneIronstoneChinaColouredSlip0.o" "StoneIronstoneChinaColouredSlip.i1[0]"
		;
connectAttr "StoneIronstoneChinaColouredSlip1.o" "StoneIronstoneChinaColouredSlip.i1[1]"
		;
connectAttr "StoneIronstoneChinaColouredSlip2.o" "StoneIronstoneChinaColouredSlip.i1[2]"
		;
connectAttr "StoneIronstoneChinaBisque.ocr" "StoneIronstoneChinaColouredSlip0.i1"
		;
connectAttr "StoneIronstoneChinaMoulding.ocr" "StoneIronstoneChinaColouredSlip1.i1"
		;
connectAttr "StoneIronstoneChinaFlux.ocr" "StoneIronstoneChinaColouredSlip2.i1";
connectAttr "StoneIronstoneChinaGlost0.o" "StoneIronstoneChinaGlost.i1[0]";
connectAttr "StoneIronstoneChinaGlost1.o" "StoneIronstoneChinaGlost.i1[1]";
connectAttr "StoneIronstoneChinaGlost2.o" "StoneIronstoneChinaGlost.i1[2]";
connectAttr "StoneIronstoneChinaMoulding.ocr" "StoneIronstoneChinaGlost0.i1";
connectAttr "StoneIronstoneChinaBisque.ocr" "StoneIronstoneChinaGlost1.i1";
connectAttr "StoneIronstoneChinaFlux.ocr" "StoneIronstoneChinaGlost2.i1";
connectAttr "StoneIronstoneChinaFirePoresScale.o" "StoneIronstoneChinaFirePores.uv"
		;
connectAttr "StoneIronstoneChinaFirePoresScale.ofs" "StoneIronstoneChinaFirePores.fs"
		;
connectAttr "StoneIronstoneChinaSlipDragScale.o" "StoneIronstoneChinaSlipDrag.uv"
		;
connectAttr "StoneIronstoneChinaSlipDragScale.ofs" "StoneIronstoneChinaSlipDrag.fs"
		;
connectAttr "StoneIronstoneChinaSlipDrag.ocr" "StoneIronstoneChinaExposure.c1r";
connectAttr "StoneIronstoneChinaFirePores.ocr" "StoneIronstoneChinaExposure.c2r"
		;
connectAttr "StoneIronstoneChinaPool.o1" "StoneIronstoneChinaExposure.b";
connectAttr "StoneIronstoneChinaBody0.o" "StoneIronstoneChinaBody.i1[0]";
connectAttr "StoneIronstoneChinaBody1.o" "StoneIronstoneChinaBody.i1[1]";
connectAttr "StoneIronstoneChinaBody2.o" "StoneIronstoneChinaBody.i1[2]";
connectAttr "StoneIronstoneChinaColouredSlip.o1" "StoneIronstoneChinaBody0.i1";
connectAttr "StoneIronstoneChinaExposure.opr" "StoneIronstoneChinaBody1.i1";
connectAttr "StoneIronstoneChinaSlipDrag.ocr" "StoneIronstoneChinaBody2.i1";
connectAttr "StoneIronstoneChinaRelief0.o" "StoneIronstoneChinaRelief.i1[0]";
connectAttr "StoneIronstoneChinaRelief1.o" "StoneIronstoneChinaRelief.i1[1]";
connectAttr "StoneIronstoneChinaGlost.o1" "StoneIronstoneChinaRelief0.i1";
connectAttr "StoneIronstoneChinaExposure.opr" "StoneIronstoneChinaRelief1.i1";
connectAttr "StoneIronstoneChinaContact0.o" "StoneIronstoneChinaContact.i1[0]";
connectAttr "StoneIronstoneChinaContact1.o" "StoneIronstoneChinaContact.i1[1]";
connectAttr "StoneIronstoneChinaContact2.o" "StoneIronstoneChinaContact.i1[2]";
connectAttr "StoneIronstoneChinaContact3.o" "StoneIronstoneChinaContact.i1[3]";
connectAttr "StoneIronstoneChinaPool.o1" "StoneIronstoneChinaContact0.i1";
connectAttr "StoneIronstoneChinaGlost.o1" "StoneIronstoneChinaContact1.i1";
connectAttr "StoneIronstoneChinaFirePores.ocr" "StoneIronstoneChinaContact2.i1";
connectAttr "StoneIronstoneChinaSlipDrag.ocr" "StoneIronstoneChinaContact3.i1";
connectAttr "StoneIronstoneChinaContact.o1" "StoneIronstoneChinaScatterRange.ipr"
		;
connectAttr "StoneIronstoneChinaScatterRange.opr" "StoneIronstoneChinaScatter.v"
		;
connectAttr "StoneIronstoneChinaBody.o1" "StoneIronstoneChinaLinearRange.ipr";
connectAttr "StoneIronstoneChinaLinearRange.opr" "StoneIronstoneChinaPigment.v";
connectAttr "StoneIronstoneChinaRelief.o1" "StoneIronstoneChinaStrike.bv";
connectAttr "StoneIronstoneChinaScatter.ocr" "StoneIronstoneChina.coat_roughness"
		;
connectAttr "StoneIronstoneChinaPigment.oc" "StoneIronstoneChina.base_color";
connectAttr "StoneIronstoneChinaScatter.ocr" "StoneIronstoneChina.specular_roughness"
		;
connectAttr "StoneIronstoneChinaStrike.o" "StoneIronstoneChina.n";
connectAttr "StoneIronstoneChina.out" "StoneIronstoneChinaSG.ss";
connectAttr "StoneIronstoneChinaBenchShape.iog" "StoneIronstoneChinaSG.dsm" -na;
connectAttr "StoneIronstoneChinaSG.msg" "materialInfo20.sg";
connectAttr "StoneIronstoneChinaRelief.o1" "StoneIronstoneChinaReading.i1x";
connectAttr "StoneIronstoneChinaScatter.ocr" "StoneIronstoneChinaReading.i1y";
connectAttr "StoneParianWareBisqueScale.o" "StoneParianWareBisque.uv";
connectAttr "StoneParianWareBisqueScale.ofs" "StoneParianWareBisque.fs";
connectAttr "StoneParianWareFluxScale.o" "StoneParianWareFlux.uv";
connectAttr "StoneParianWareFluxScale.ofs" "StoneParianWareFlux.fs";
connectAttr "StoneParianWareMouldingScale.o" "StoneParianWareMoulding.uv";
connectAttr "StoneParianWareMouldingScale.ofs" "StoneParianWareMoulding.fs";
connectAttr "StoneParianWarePool0.o" "StoneParianWarePool.i1[0]";
connectAttr "StoneParianWarePool1.o" "StoneParianWarePool.i1[1]";
connectAttr "StoneParianWareMoulding.ocr" "StoneParianWarePool0.i1";
connectAttr "StoneParianWareFlux.ocr" "StoneParianWarePool1.i1";
connectAttr "StoneParianWareColouredSlip0.o" "StoneParianWareColouredSlip.i1[0]"
		;
connectAttr "StoneParianWareColouredSlip1.o" "StoneParianWareColouredSlip.i1[1]"
		;
connectAttr "StoneParianWareColouredSlip2.o" "StoneParianWareColouredSlip.i1[2]"
		;
connectAttr "StoneParianWareBisque.ocr" "StoneParianWareColouredSlip0.i1";
connectAttr "StoneParianWareMoulding.ocr" "StoneParianWareColouredSlip1.i1";
connectAttr "StoneParianWareFlux.ocr" "StoneParianWareColouredSlip2.i1";
connectAttr "StoneParianWareGlost0.o" "StoneParianWareGlost.i1[0]";
connectAttr "StoneParianWareGlost1.o" "StoneParianWareGlost.i1[1]";
connectAttr "StoneParianWareGlost2.o" "StoneParianWareGlost.i1[2]";
connectAttr "StoneParianWareMoulding.ocr" "StoneParianWareGlost0.i1";
connectAttr "StoneParianWareBisque.ocr" "StoneParianWareGlost1.i1";
connectAttr "StoneParianWareFlux.ocr" "StoneParianWareGlost2.i1";
connectAttr "StoneParianWareFirePoresScale.o" "StoneParianWareFirePores.uv";
connectAttr "StoneParianWareFirePoresScale.ofs" "StoneParianWareFirePores.fs";
connectAttr "StoneParianWareSlipDragScale.o" "StoneParianWareSlipDrag.uv";
connectAttr "StoneParianWareSlipDragScale.ofs" "StoneParianWareSlipDrag.fs";
connectAttr "StoneParianWareSlipDrag.ocr" "StoneParianWareExposure.c1r";
connectAttr "StoneParianWareFirePores.ocr" "StoneParianWareExposure.c2r";
connectAttr "StoneParianWarePool.o1" "StoneParianWareExposure.b";
connectAttr "StoneParianWareBody0.o" "StoneParianWareBody.i1[0]";
connectAttr "StoneParianWareBody1.o" "StoneParianWareBody.i1[1]";
connectAttr "StoneParianWareBody2.o" "StoneParianWareBody.i1[2]";
connectAttr "StoneParianWareColouredSlip.o1" "StoneParianWareBody0.i1";
connectAttr "StoneParianWareExposure.opr" "StoneParianWareBody1.i1";
connectAttr "StoneParianWareSlipDrag.ocr" "StoneParianWareBody2.i1";
connectAttr "StoneParianWareRelief0.o" "StoneParianWareRelief.i1[0]";
connectAttr "StoneParianWareRelief1.o" "StoneParianWareRelief.i1[1]";
connectAttr "StoneParianWareGlost.o1" "StoneParianWareRelief0.i1";
connectAttr "StoneParianWareExposure.opr" "StoneParianWareRelief1.i1";
connectAttr "StoneParianWareContact0.o" "StoneParianWareContact.i1[0]";
connectAttr "StoneParianWareContact1.o" "StoneParianWareContact.i1[1]";
connectAttr "StoneParianWareContact2.o" "StoneParianWareContact.i1[2]";
connectAttr "StoneParianWareContact3.o" "StoneParianWareContact.i1[3]";
connectAttr "StoneParianWarePool.o1" "StoneParianWareContact0.i1";
connectAttr "StoneParianWareGlost.o1" "StoneParianWareContact1.i1";
connectAttr "StoneParianWareFirePores.ocr" "StoneParianWareContact2.i1";
connectAttr "StoneParianWareSlipDrag.ocr" "StoneParianWareContact3.i1";
connectAttr "StoneParianWareContact.o1" "StoneParianWareScatterRange.ipr";
connectAttr "StoneParianWareScatterRange.opr" "StoneParianWareScatter.v";
connectAttr "StoneParianWareBody.o1" "StoneParianWareLinearRange.ipr";
connectAttr "StoneParianWareLinearRange.opr" "StoneParianWarePigment.v";
connectAttr "StoneParianWareRelief.o1" "StoneParianWareStrike.bv";
connectAttr "StoneParianWarePigment.oc" "StoneParianWare.base_color";
connectAttr "StoneParianWareScatter.ocr" "StoneParianWare.specular_roughness";
connectAttr "StoneParianWareStrike.o" "StoneParianWare.n";
connectAttr "StoneParianWare.out" "StoneParianWareSG.ss";
connectAttr "StoneParianWareBenchShape.iog" "StoneParianWareSG.dsm" -na;
connectAttr "StoneParianWareSG.msg" "materialInfo21.sg";
connectAttr "StoneParianWareRelief.o1" "StoneParianWareReading.i1x";
connectAttr "StoneParianWareScatter.ocr" "StoneParianWareReading.i1y";
connectAttr "StoneMajolicaBisqueScale.o" "StoneMajolicaBisque.uv";
connectAttr "StoneMajolicaBisqueScale.ofs" "StoneMajolicaBisque.fs";
connectAttr "StoneMajolicaFluxScale.o" "StoneMajolicaFlux.uv";
connectAttr "StoneMajolicaFluxScale.ofs" "StoneMajolicaFlux.fs";
connectAttr "StoneMajolicaShieldScale.o" "StoneMajolicaShield.uv";
connectAttr "StoneMajolicaShieldScale.ofs" "StoneMajolicaShield.fs";
connectAttr "StoneMajolicaScaleScale.o" "StoneMajolicaScale.uv";
connectAttr "StoneMajolicaScaleScale.ofs" "StoneMajolicaScale.fs";
connectAttr "StoneMajolicaLozenge0.o" "StoneMajolicaLozenge.i1[0]";
connectAttr "StoneMajolicaLozenge1.o" "StoneMajolicaLozenge.i1[1]";
connectAttr "StoneMajolicaShield.ocr" "StoneMajolicaLozenge0.i1";
connectAttr "StoneMajolicaScale.ocr" "StoneMajolicaLozenge1.i1";
connectAttr "StoneMajolicaEnamel0.o" "StoneMajolicaEnamel.i1[0]";
connectAttr "StoneMajolicaEnamel1.o" "StoneMajolicaEnamel.i1[1]";
connectAttr "StoneMajolicaEnamel2.o" "StoneMajolicaEnamel.i1[2]";
connectAttr "StoneMajolicaLozenge.o1" "StoneMajolicaEnamel0.i1";
connectAttr "StoneMajolicaBisque.ocr" "StoneMajolicaEnamel1.i1";
connectAttr "StoneMajolicaFlux.ocr" "StoneMajolicaEnamel2.i1";
connectAttr "StoneMajolicaBead0.o" "StoneMajolicaBead.i1[0]";
connectAttr "StoneMajolicaBead1.o" "StoneMajolicaBead.i1[1]";
connectAttr "StoneMajolicaBead2.o" "StoneMajolicaBead.i1[2]";
connectAttr "StoneMajolicaBisque.ocr" "StoneMajolicaBead0.i1";
connectAttr "StoneMajolicaLozenge.o1" "StoneMajolicaBead1.i1";
connectAttr "StoneMajolicaFlux.ocr" "StoneMajolicaBead2.i1";
connectAttr "StoneMajolicaFirePoresScale.o" "StoneMajolicaFirePores.uv";
connectAttr "StoneMajolicaFirePoresScale.ofs" "StoneMajolicaFirePores.fs";
connectAttr "StoneMajolicaSlipDragScale.o" "StoneMajolicaSlipDrag.uv";
connectAttr "StoneMajolicaSlipDragScale.ofs" "StoneMajolicaSlipDrag.fs";
connectAttr "StoneMajolicaSlipDrag.ocr" "StoneMajolicaExposure.c1r";
connectAttr "StoneMajolicaFirePores.ocr" "StoneMajolicaExposure.c2r";
connectAttr "StoneMajolicaFlux.ocr" "StoneMajolicaExposure.b";
connectAttr "StoneMajolicaBody0.o" "StoneMajolicaBody.i1[0]";
connectAttr "StoneMajolicaBody1.o" "StoneMajolicaBody.i1[1]";
connectAttr "StoneMajolicaBody2.o" "StoneMajolicaBody.i1[2]";
connectAttr "StoneMajolicaEnamel.o1" "StoneMajolicaBody0.i1";
connectAttr "StoneMajolicaExposure.opr" "StoneMajolicaBody1.i1";
connectAttr "StoneMajolicaSlipDrag.ocr" "StoneMajolicaBody2.i1";
connectAttr "StoneMajolicaRelief0.o" "StoneMajolicaRelief.i1[0]";
connectAttr "StoneMajolicaRelief1.o" "StoneMajolicaRelief.i1[1]";
connectAttr "StoneMajolicaBead.o1" "StoneMajolicaRelief0.i1";
connectAttr "StoneMajolicaExposure.opr" "StoneMajolicaRelief1.i1";
connectAttr "StoneMajolicaContact0.o" "StoneMajolicaContact.i1[0]";
connectAttr "StoneMajolicaContact1.o" "StoneMajolicaContact.i1[1]";
connectAttr "StoneMajolicaContact2.o" "StoneMajolicaContact.i1[2]";
connectAttr "StoneMajolicaContact3.o" "StoneMajolicaContact.i1[3]";
connectAttr "StoneMajolicaFlux.ocr" "StoneMajolicaContact0.i1";
connectAttr "StoneMajolicaBead.o1" "StoneMajolicaContact1.i1";
connectAttr "StoneMajolicaFirePores.ocr" "StoneMajolicaContact2.i1";
connectAttr "StoneMajolicaSlipDrag.ocr" "StoneMajolicaContact3.i1";
connectAttr "StoneMajolicaContact.o1" "StoneMajolicaScatterRange.ipr";
connectAttr "StoneMajolicaScatterRange.opr" "StoneMajolicaScatter.v";
connectAttr "StoneMajolicaBody.o1" "StoneMajolicaLinearRange.ipr";
connectAttr "StoneMajolicaLinearRange.opr" "StoneMajolicaPigment.v";
connectAttr "StoneMajolicaRelief.o1" "StoneMajolicaStrike.bv";
connectAttr "StoneMajolicaScatter.ocr" "StoneMajolica.coat_roughness";
connectAttr "StoneMajolicaPigment.oc" "StoneMajolica.base_color";
connectAttr "StoneMajolicaScatter.ocr" "StoneMajolica.specular_roughness";
connectAttr "StoneMajolicaStrike.o" "StoneMajolica.n";
connectAttr "StoneMajolica.out" "StoneMajolicaSG.ss";
connectAttr "StoneMajolicaBenchShape.iog" "StoneMajolicaSG.dsm" -na;
connectAttr "StoneMajolicaSG.msg" "materialInfo22.sg";
connectAttr "StoneMajolicaRelief.o1" "StoneMajolicaReading.i1x";
connectAttr "StoneMajolicaScatter.ocr" "StoneMajolicaReading.i1y";
connectAttr "StoneCreamwareBisqueScale.o" "StoneCreamwareBisque.uv";
connectAttr "StoneCreamwareBisqueScale.ofs" "StoneCreamwareBisque.fs";
connectAttr "StoneCreamwareFluxScale.o" "StoneCreamwareFlux.uv";
connectAttr "StoneCreamwareFluxScale.ofs" "StoneCreamwareFlux.fs";
connectAttr "StoneCreamwareMouldingScale.o" "StoneCreamwareMoulding.uv";
connectAttr "StoneCreamwareMouldingScale.ofs" "StoneCreamwareMoulding.fs";
connectAttr "StoneCreamwareRimScale.o" "StoneCreamwareRim.uv";
connectAttr "StoneCreamwareRimScale.ofs" "StoneCreamwareRim.fs";
connectAttr "StoneCreamwareMoulding.ocr" "StoneCreamwareLining.c1r";
connectAttr "StoneCreamwareRim.ocr" "StoneCreamwareLining.b";
connectAttr "StoneCreamwarePool0.o" "StoneCreamwarePool.i1[0]";
connectAttr "StoneCreamwarePool1.o" "StoneCreamwarePool.i1[1]";
connectAttr "StoneCreamwareLining.opr" "StoneCreamwarePool0.i1";
connectAttr "StoneCreamwareFlux.ocr" "StoneCreamwarePool1.i1";
connectAttr "StoneCreamwareColouredSlip0.o" "StoneCreamwareColouredSlip.i1[0]";
connectAttr "StoneCreamwareColouredSlip1.o" "StoneCreamwareColouredSlip.i1[1]";
connectAttr "StoneCreamwareColouredSlip2.o" "StoneCreamwareColouredSlip.i1[2]";
connectAttr "StoneCreamwareBisque.ocr" "StoneCreamwareColouredSlip0.i1";
connectAttr "StoneCreamwareLining.opr" "StoneCreamwareColouredSlip1.i1";
connectAttr "StoneCreamwareFlux.ocr" "StoneCreamwareColouredSlip2.i1";
connectAttr "StoneCreamwareGlost0.o" "StoneCreamwareGlost.i1[0]";
connectAttr "StoneCreamwareGlost1.o" "StoneCreamwareGlost.i1[1]";
connectAttr "StoneCreamwareGlost2.o" "StoneCreamwareGlost.i1[2]";
connectAttr "StoneCreamwareLining.opr" "StoneCreamwareGlost0.i1";
connectAttr "StoneCreamwareBisque.ocr" "StoneCreamwareGlost1.i1";
connectAttr "StoneCreamwareFlux.ocr" "StoneCreamwareGlost2.i1";
connectAttr "StoneCreamwareFirePoresScale.o" "StoneCreamwareFirePores.uv";
connectAttr "StoneCreamwareFirePoresScale.ofs" "StoneCreamwareFirePores.fs";
connectAttr "StoneCreamwareSlipDragScale.o" "StoneCreamwareSlipDrag.uv";
connectAttr "StoneCreamwareSlipDragScale.ofs" "StoneCreamwareSlipDrag.fs";
connectAttr "StoneCreamwareSlipDrag.ocr" "StoneCreamwareExposure.c1r";
connectAttr "StoneCreamwareFirePores.ocr" "StoneCreamwareExposure.c2r";
connectAttr "StoneCreamwarePool.o1" "StoneCreamwareExposure.b";
connectAttr "StoneCreamwareBody0.o" "StoneCreamwareBody.i1[0]";
connectAttr "StoneCreamwareBody1.o" "StoneCreamwareBody.i1[1]";
connectAttr "StoneCreamwareBody2.o" "StoneCreamwareBody.i1[2]";
connectAttr "StoneCreamwareColouredSlip.o1" "StoneCreamwareBody0.i1";
connectAttr "StoneCreamwareExposure.opr" "StoneCreamwareBody1.i1";
connectAttr "StoneCreamwareSlipDrag.ocr" "StoneCreamwareBody2.i1";
connectAttr "StoneCreamwareRelief0.o" "StoneCreamwareRelief.i1[0]";
connectAttr "StoneCreamwareRelief1.o" "StoneCreamwareRelief.i1[1]";
connectAttr "StoneCreamwareGlost.o1" "StoneCreamwareRelief0.i1";
connectAttr "StoneCreamwareExposure.opr" "StoneCreamwareRelief1.i1";
connectAttr "StoneCreamwareContact0.o" "StoneCreamwareContact.i1[0]";
connectAttr "StoneCreamwareContact1.o" "StoneCreamwareContact.i1[1]";
connectAttr "StoneCreamwareContact2.o" "StoneCreamwareContact.i1[2]";
connectAttr "StoneCreamwareContact3.o" "StoneCreamwareContact.i1[3]";
connectAttr "StoneCreamwarePool.o1" "StoneCreamwareContact0.i1";
connectAttr "StoneCreamwareGlost.o1" "StoneCreamwareContact1.i1";
connectAttr "StoneCreamwareFirePores.ocr" "StoneCreamwareContact2.i1";
connectAttr "StoneCreamwareSlipDrag.ocr" "StoneCreamwareContact3.i1";
connectAttr "StoneCreamwareContact.o1" "StoneCreamwareScatterRange.ipr";
connectAttr "StoneCreamwareScatterRange.opr" "StoneCreamwareScatter.v";
connectAttr "StoneCreamwareBody.o1" "StoneCreamwareLinearRange.ipr";
connectAttr "StoneCreamwareLinearRange.opr" "StoneCreamwarePigment.v";
connectAttr "StoneCreamwareRelief.o1" "StoneCreamwareStrike.bv";
connectAttr "StoneCreamwareScatter.ocr" "StoneCreamware.coat_roughness";
connectAttr "StoneCreamwarePigment.oc" "StoneCreamware.base_color";
connectAttr "StoneCreamwareScatter.ocr" "StoneCreamware.specular_roughness";
connectAttr "StoneCreamwareStrike.o" "StoneCreamware.n";
connectAttr "StoneCreamware.out" "StoneCreamwareSG.ss";
connectAttr "StoneCreamwareBenchShape.iog" "StoneCreamwareSG.dsm" -na;
connectAttr "StoneCreamwareSG.msg" "materialInfo23.sg";
connectAttr "StoneCreamwareRelief.o1" "StoneCreamwareReading.i1x";
connectAttr "StoneCreamwareScatter.ocr" "StoneCreamwareReading.i1y";
connectAttr "StoneMouldedCableBrickBisqueScale.o" "StoneMouldedCableBrickBisque.uv"
		;
connectAttr "StoneMouldedCableBrickBisqueScale.ofs" "StoneMouldedCableBrickBisque.fs"
		;
connectAttr "StoneMouldedCableBrickFluxScale.o" "StoneMouldedCableBrickFlux.uv";
connectAttr "StoneMouldedCableBrickFluxScale.ofs" "StoneMouldedCableBrickFlux.fs"
		;
connectAttr "StoneMouldedCableBrickMouldingScale.o" "StoneMouldedCableBrickMoulding.uv"
		;
connectAttr "StoneMouldedCableBrickMouldingScale.ofs" "StoneMouldedCableBrickMoulding.fs"
		;
connectAttr "StoneMouldedCableBrickPool0.o" "StoneMouldedCableBrickPool.i1[0]";
connectAttr "StoneMouldedCableBrickPool1.o" "StoneMouldedCableBrickPool.i1[1]";
connectAttr "StoneMouldedCableBrickMoulding.ocr" "StoneMouldedCableBrickPool0.i1"
		;
connectAttr "StoneMouldedCableBrickFlux.ocr" "StoneMouldedCableBrickPool1.i1";
connectAttr "StoneMouldedCableBrickColouredSlip0.o" "StoneMouldedCableBrickColouredSlip.i1[0]"
		;
connectAttr "StoneMouldedCableBrickColouredSlip1.o" "StoneMouldedCableBrickColouredSlip.i1[1]"
		;
connectAttr "StoneMouldedCableBrickColouredSlip2.o" "StoneMouldedCableBrickColouredSlip.i1[2]"
		;
connectAttr "StoneMouldedCableBrickBisque.ocr" "StoneMouldedCableBrickColouredSlip0.i1"
		;
connectAttr "StoneMouldedCableBrickMoulding.ocr" "StoneMouldedCableBrickColouredSlip1.i1"
		;
connectAttr "StoneMouldedCableBrickFlux.ocr" "StoneMouldedCableBrickColouredSlip2.i1"
		;
connectAttr "StoneMouldedCableBrickGlost0.o" "StoneMouldedCableBrickGlost.i1[0]"
		;
connectAttr "StoneMouldedCableBrickGlost1.o" "StoneMouldedCableBrickGlost.i1[1]"
		;
connectAttr "StoneMouldedCableBrickGlost2.o" "StoneMouldedCableBrickGlost.i1[2]"
		;
connectAttr "StoneMouldedCableBrickMoulding.ocr" "StoneMouldedCableBrickGlost0.i1"
		;
connectAttr "StoneMouldedCableBrickBisque.ocr" "StoneMouldedCableBrickGlost1.i1"
		;
connectAttr "StoneMouldedCableBrickFlux.ocr" "StoneMouldedCableBrickGlost2.i1";
connectAttr "StoneMouldedCableBrickFirePoresScale.o" "StoneMouldedCableBrickFirePores.uv"
		;
connectAttr "StoneMouldedCableBrickFirePoresScale.ofs" "StoneMouldedCableBrickFirePores.fs"
		;
connectAttr "StoneMouldedCableBrickSlipDragScale.o" "StoneMouldedCableBrickSlipDrag.uv"
		;
connectAttr "StoneMouldedCableBrickSlipDragScale.ofs" "StoneMouldedCableBrickSlipDrag.fs"
		;
connectAttr "StoneMouldedCableBrickSlipDrag.ocr" "StoneMouldedCableBrickExposure.c1r"
		;
connectAttr "StoneMouldedCableBrickFirePores.ocr" "StoneMouldedCableBrickExposure.c2r"
		;
connectAttr "StoneMouldedCableBrickPool.o1" "StoneMouldedCableBrickExposure.b";
connectAttr "StoneMouldedCableBrickBody0.o" "StoneMouldedCableBrickBody.i1[0]";
connectAttr "StoneMouldedCableBrickBody1.o" "StoneMouldedCableBrickBody.i1[1]";
connectAttr "StoneMouldedCableBrickBody2.o" "StoneMouldedCableBrickBody.i1[2]";
connectAttr "StoneMouldedCableBrickColouredSlip.o1" "StoneMouldedCableBrickBody0.i1"
		;
connectAttr "StoneMouldedCableBrickExposure.opr" "StoneMouldedCableBrickBody1.i1"
		;
connectAttr "StoneMouldedCableBrickSlipDrag.ocr" "StoneMouldedCableBrickBody2.i1"
		;
connectAttr "StoneMouldedCableBrickRelief0.o" "StoneMouldedCableBrickRelief.i1[0]"
		;
connectAttr "StoneMouldedCableBrickRelief1.o" "StoneMouldedCableBrickRelief.i1[1]"
		;
connectAttr "StoneMouldedCableBrickGlost.o1" "StoneMouldedCableBrickRelief0.i1";
connectAttr "StoneMouldedCableBrickExposure.opr" "StoneMouldedCableBrickRelief1.i1"
		;
connectAttr "StoneMouldedCableBrickContact0.o" "StoneMouldedCableBrickContact.i1[0]"
		;
connectAttr "StoneMouldedCableBrickContact1.o" "StoneMouldedCableBrickContact.i1[1]"
		;
connectAttr "StoneMouldedCableBrickContact2.o" "StoneMouldedCableBrickContact.i1[2]"
		;
connectAttr "StoneMouldedCableBrickContact3.o" "StoneMouldedCableBrickContact.i1[3]"
		;
connectAttr "StoneMouldedCableBrickPool.o1" "StoneMouldedCableBrickContact0.i1";
connectAttr "StoneMouldedCableBrickGlost.o1" "StoneMouldedCableBrickContact1.i1"
		;
connectAttr "StoneMouldedCableBrickFirePores.ocr" "StoneMouldedCableBrickContact2.i1"
		;
connectAttr "StoneMouldedCableBrickSlipDrag.ocr" "StoneMouldedCableBrickContact3.i1"
		;
connectAttr "StoneMouldedCableBrickContact.o1" "StoneMouldedCableBrickScatterRange.ipr"
		;
connectAttr "StoneMouldedCableBrickScatterRange.opr" "StoneMouldedCableBrickScatter.v"
		;
connectAttr "StoneMouldedCableBrickBody.o1" "StoneMouldedCableBrickLinearRange.ipr"
		;
connectAttr "StoneMouldedCableBrickLinearRange.opr" "StoneMouldedCableBrickPigment.v"
		;
connectAttr "StoneMouldedCableBrickRelief.o1" "StoneMouldedCableBrickStrike.bv";
connectAttr "StoneMouldedCableBrickPigment.oc" "StoneMouldedCableBrick.base_color"
		;
connectAttr "StoneMouldedCableBrickScatter.ocr" "StoneMouldedCableBrick.specular_roughness"
		;
connectAttr "StoneMouldedCableBrickStrike.o" "StoneMouldedCableBrick.n";
connectAttr "StoneMouldedCableBrick.out" "StoneMouldedCableBrickSG.ss";
connectAttr "StoneMouldedCableBrickBenchShape.iog" "StoneMouldedCableBrickSG.dsm"
		 -na;
connectAttr "StoneMouldedCableBrickSG.msg" "materialInfo24.sg";
connectAttr "StoneMouldedCableBrickRelief.o1" "StoneMouldedCableBrickReading.i1x"
		;
connectAttr "StoneMouldedCableBrickScatter.ocr" "StoneMouldedCableBrickReading.i1y"
		;
connectAttr "StoneFrostedGreenCrackleTileBisqueScale.o" "StoneFrostedGreenCrackleTileBisque.uv"
		;
connectAttr "StoneFrostedGreenCrackleTileBisqueScale.ofs" "StoneFrostedGreenCrackleTileBisque.fs"
		;
connectAttr "StoneFrostedGreenCrackleTileFluxScale.o" "StoneFrostedGreenCrackleTileFlux.uv"
		;
connectAttr "StoneFrostedGreenCrackleTileFluxScale.ofs" "StoneFrostedGreenCrackleTileFlux.fs"
		;
connectAttr "StoneFrostedGreenCrackleTileNetworkScale.o" "StoneFrostedGreenCrackleTileNetwork.uv"
		;
connectAttr "StoneFrostedGreenCrackleTileNetworkScale.ofs" "StoneFrostedGreenCrackleTileNetwork.fs"
		;
connectAttr "StoneFrostedGreenCrackleTileNetwork.ocr" "StoneFrostedGreenCrackleTileCraquelureRange.ipr"
		;
connectAttr "StoneFrostedGreenCrackleTileCraquelureRange.opr" "StoneFrostedGreenCrackleTileCraquelure.v"
		;
connectAttr "StoneFrostedGreenCrackleTileEnamel0.o" "StoneFrostedGreenCrackleTileEnamel.i1[0]"
		;
connectAttr "StoneFrostedGreenCrackleTileEnamel1.o" "StoneFrostedGreenCrackleTileEnamel.i1[1]"
		;
connectAttr "StoneFrostedGreenCrackleTileEnamel2.o" "StoneFrostedGreenCrackleTileEnamel.i1[2]"
		;
connectAttr "StoneFrostedGreenCrackleTileCraquelure.ocr" "StoneFrostedGreenCrackleTileEnamel0.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileBisque.ocr" "StoneFrostedGreenCrackleTileEnamel1.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileFlux.ocr" "StoneFrostedGreenCrackleTileEnamel2.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileBead0.o" "StoneFrostedGreenCrackleTileBead.i1[0]"
		;
connectAttr "StoneFrostedGreenCrackleTileBead1.o" "StoneFrostedGreenCrackleTileBead.i1[1]"
		;
connectAttr "StoneFrostedGreenCrackleTileBead2.o" "StoneFrostedGreenCrackleTileBead.i1[2]"
		;
connectAttr "StoneFrostedGreenCrackleTileBisque.ocr" "StoneFrostedGreenCrackleTileBead0.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileCraquelure.ocr" "StoneFrostedGreenCrackleTileBead1.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileFlux.ocr" "StoneFrostedGreenCrackleTileBead2.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileFirePoresScale.o" "StoneFrostedGreenCrackleTileFirePores.uv"
		;
connectAttr "StoneFrostedGreenCrackleTileFirePoresScale.ofs" "StoneFrostedGreenCrackleTileFirePores.fs"
		;
connectAttr "StoneFrostedGreenCrackleTileSlipDragScale.o" "StoneFrostedGreenCrackleTileSlipDrag.uv"
		;
connectAttr "StoneFrostedGreenCrackleTileSlipDragScale.ofs" "StoneFrostedGreenCrackleTileSlipDrag.fs"
		;
connectAttr "StoneFrostedGreenCrackleTileSlipDrag.ocr" "StoneFrostedGreenCrackleTileExposure.c1r"
		;
connectAttr "StoneFrostedGreenCrackleTileFirePores.ocr" "StoneFrostedGreenCrackleTileExposure.c2r"
		;
connectAttr "StoneFrostedGreenCrackleTileFlux.ocr" "StoneFrostedGreenCrackleTileExposure.b"
		;
connectAttr "StoneFrostedGreenCrackleTileBody0.o" "StoneFrostedGreenCrackleTileBody.i1[0]"
		;
connectAttr "StoneFrostedGreenCrackleTileBody1.o" "StoneFrostedGreenCrackleTileBody.i1[1]"
		;
connectAttr "StoneFrostedGreenCrackleTileBody2.o" "StoneFrostedGreenCrackleTileBody.i1[2]"
		;
connectAttr "StoneFrostedGreenCrackleTileEnamel.o1" "StoneFrostedGreenCrackleTileBody0.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileExposure.opr" "StoneFrostedGreenCrackleTileBody1.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileSlipDrag.ocr" "StoneFrostedGreenCrackleTileBody2.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileRelief0.o" "StoneFrostedGreenCrackleTileRelief.i1[0]"
		;
connectAttr "StoneFrostedGreenCrackleTileRelief1.o" "StoneFrostedGreenCrackleTileRelief.i1[1]"
		;
connectAttr "StoneFrostedGreenCrackleTileBead.o1" "StoneFrostedGreenCrackleTileRelief0.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileExposure.opr" "StoneFrostedGreenCrackleTileRelief1.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileContact0.o" "StoneFrostedGreenCrackleTileContact.i1[0]"
		;
connectAttr "StoneFrostedGreenCrackleTileContact1.o" "StoneFrostedGreenCrackleTileContact.i1[1]"
		;
connectAttr "StoneFrostedGreenCrackleTileContact2.o" "StoneFrostedGreenCrackleTileContact.i1[2]"
		;
connectAttr "StoneFrostedGreenCrackleTileContact3.o" "StoneFrostedGreenCrackleTileContact.i1[3]"
		;
connectAttr "StoneFrostedGreenCrackleTileFlux.ocr" "StoneFrostedGreenCrackleTileContact0.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileBead.o1" "StoneFrostedGreenCrackleTileContact1.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileFirePores.ocr" "StoneFrostedGreenCrackleTileContact2.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileSlipDrag.ocr" "StoneFrostedGreenCrackleTileContact3.i1"
		;
connectAttr "StoneFrostedGreenCrackleTileContact.o1" "StoneFrostedGreenCrackleTileScatterRange.ipr"
		;
connectAttr "StoneFrostedGreenCrackleTileScatterRange.opr" "StoneFrostedGreenCrackleTileScatter.v"
		;
connectAttr "StoneFrostedGreenCrackleTileBody.o1" "StoneFrostedGreenCrackleTileLinearRange.ipr"
		;
connectAttr "StoneFrostedGreenCrackleTileLinearRange.opr" "StoneFrostedGreenCrackleTilePigment.v"
		;
connectAttr "StoneFrostedGreenCrackleTileRelief.o1" "StoneFrostedGreenCrackleTileStrike.bv"
		;
connectAttr "StoneFrostedGreenCrackleTileScatter.ocr" "StoneFrostedGreenCrackleTile.coat_roughness"
		;
connectAttr "StoneFrostedGreenCrackleTilePigment.oc" "StoneFrostedGreenCrackleTile.base_color"
		;
connectAttr "StoneFrostedGreenCrackleTileScatter.ocr" "StoneFrostedGreenCrackleTile.specular_roughness"
		;
connectAttr "StoneFrostedGreenCrackleTileStrike.o" "StoneFrostedGreenCrackleTile.n"
		;
connectAttr "StoneFrostedGreenCrackleTile.out" "StoneFrostedGreenCrackleTileSG.ss"
		;
connectAttr "StoneFrostedGreenCrackleTileBenchShape.iog" "StoneFrostedGreenCrackleTileSG.dsm"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileSG.msg" "materialInfo25.sg";
connectAttr "StoneFrostedGreenCrackleTileRelief.o1" "StoneFrostedGreenCrackleTileReading.i1x"
		;
connectAttr "StoneFrostedGreenCrackleTileScatter.ocr" "StoneFrostedGreenCrackleTileReading.i1y"
		;
connectAttr "StoneBlueBullnoseCopingBisqueScale.o" "StoneBlueBullnoseCopingBisque.uv"
		;
connectAttr "StoneBlueBullnoseCopingBisqueScale.ofs" "StoneBlueBullnoseCopingBisque.fs"
		;
connectAttr "StoneBlueBullnoseCopingFluxScale.o" "StoneBlueBullnoseCopingFlux.uv"
		;
connectAttr "StoneBlueBullnoseCopingFluxScale.ofs" "StoneBlueBullnoseCopingFlux.fs"
		;
connectAttr "StoneBlueBullnoseCopingDrawScale.o" "StoneBlueBullnoseCopingDraw.uv"
		;
connectAttr "StoneBlueBullnoseCopingDrawScale.ofs" "StoneBlueBullnoseCopingDraw.fs"
		;
connectAttr "StoneBlueBullnoseCopingRollScale.o" "StoneBlueBullnoseCopingRoll.uv"
		;
connectAttr "StoneBlueBullnoseCopingRollScale.ofs" "StoneBlueBullnoseCopingRoll.fs"
		;
connectAttr "StoneBlueBullnoseCopingRollSwell.o" "StoneBlueBullnoseCopingRollScale.ofv"
		;
connectAttr "StoneBlueBullnoseCopingBisque.ocr" "StoneBlueBullnoseCopingRollSwell.i1"
		;
connectAttr "StoneBlueBullnoseCopingCollarScale.o" "StoneBlueBullnoseCopingCollar.uv"
		;
connectAttr "StoneBlueBullnoseCopingCollarScale.ofs" "StoneBlueBullnoseCopingCollar.fs"
		;
connectAttr "StoneBlueBullnoseCopingSurface0.o" "StoneBlueBullnoseCopingSurface.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingSurface1.o" "StoneBlueBullnoseCopingSurface.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingDraw.ocr" "StoneBlueBullnoseCopingSurface0.i1"
		;
connectAttr "StoneBlueBullnoseCopingFlux.ocr" "StoneBlueBullnoseCopingSurface1.i1"
		;
connectAttr "StoneBlueBullnoseCopingKilnSkin0.o" "StoneBlueBullnoseCopingKilnSkin.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingKilnSkin1.o" "StoneBlueBullnoseCopingKilnSkin.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingKilnSkin2.o" "StoneBlueBullnoseCopingKilnSkin.i1[2]"
		;
connectAttr "StoneBlueBullnoseCopingBisque.ocr" "StoneBlueBullnoseCopingKilnSkin0.i1"
		;
connectAttr "StoneBlueBullnoseCopingCollar.ocr" "StoneBlueBullnoseCopingKilnSkin1.i1"
		;
connectAttr "StoneBlueBullnoseCopingSurface.o1" "StoneBlueBullnoseCopingKilnSkin2.i1"
		;
connectAttr "StoneBlueBullnoseCopingContour0.o" "StoneBlueBullnoseCopingContour.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingContour1.o" "StoneBlueBullnoseCopingContour.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingContour2.o" "StoneBlueBullnoseCopingContour.i1[2]"
		;
connectAttr "StoneBlueBullnoseCopingCollar.ocr" "StoneBlueBullnoseCopingContour0.i1"
		;
connectAttr "StoneBlueBullnoseCopingDraw.ocr" "StoneBlueBullnoseCopingContour1.i1"
		;
connectAttr "StoneBlueBullnoseCopingFlux.ocr" "StoneBlueBullnoseCopingContour2.i1"
		;
connectAttr "StoneBlueBullnoseCopingFirePoresScale.o" "StoneBlueBullnoseCopingFirePores.uv"
		;
connectAttr "StoneBlueBullnoseCopingFirePoresScale.ofs" "StoneBlueBullnoseCopingFirePores.fs"
		;
connectAttr "StoneBlueBullnoseCopingSlipDragScale.o" "StoneBlueBullnoseCopingSlipDrag.uv"
		;
connectAttr "StoneBlueBullnoseCopingSlipDragScale.ofs" "StoneBlueBullnoseCopingSlipDrag.fs"
		;
connectAttr "StoneBlueBullnoseCopingSlipDrag.ocr" "StoneBlueBullnoseCopingExposure.c1r"
		;
connectAttr "StoneBlueBullnoseCopingFirePores.ocr" "StoneBlueBullnoseCopingExposure.c2r"
		;
connectAttr "StoneBlueBullnoseCopingSurface.o1" "StoneBlueBullnoseCopingExposure.b"
		;
connectAttr "StoneBlueBullnoseCopingBody0.o" "StoneBlueBullnoseCopingBody.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingBody1.o" "StoneBlueBullnoseCopingBody.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingBody2.o" "StoneBlueBullnoseCopingBody.i1[2]"
		;
connectAttr "StoneBlueBullnoseCopingKilnSkin.o1" "StoneBlueBullnoseCopingBody0.i1"
		;
connectAttr "StoneBlueBullnoseCopingExposure.opr" "StoneBlueBullnoseCopingBody1.i1"
		;
connectAttr "StoneBlueBullnoseCopingSlipDrag.ocr" "StoneBlueBullnoseCopingBody2.i1"
		;
connectAttr "StoneBlueBullnoseCopingRelief0.o" "StoneBlueBullnoseCopingRelief.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingRelief1.o" "StoneBlueBullnoseCopingRelief.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingContour.o1" "StoneBlueBullnoseCopingRelief0.i1"
		;
connectAttr "StoneBlueBullnoseCopingExposure.opr" "StoneBlueBullnoseCopingRelief1.i1"
		;
connectAttr "StoneBlueBullnoseCopingContact0.o" "StoneBlueBullnoseCopingContact.i1[0]"
		;
connectAttr "StoneBlueBullnoseCopingContact1.o" "StoneBlueBullnoseCopingContact.i1[1]"
		;
connectAttr "StoneBlueBullnoseCopingContact2.o" "StoneBlueBullnoseCopingContact.i1[2]"
		;
connectAttr "StoneBlueBullnoseCopingContact3.o" "StoneBlueBullnoseCopingContact.i1[3]"
		;
connectAttr "StoneBlueBullnoseCopingSurface.o1" "StoneBlueBullnoseCopingContact0.i1"
		;
connectAttr "StoneBlueBullnoseCopingContour.o1" "StoneBlueBullnoseCopingContact1.i1"
		;
connectAttr "StoneBlueBullnoseCopingFirePores.ocr" "StoneBlueBullnoseCopingContact2.i1"
		;
connectAttr "StoneBlueBullnoseCopingSlipDrag.ocr" "StoneBlueBullnoseCopingContact3.i1"
		;
connectAttr "StoneBlueBullnoseCopingContact.o1" "StoneBlueBullnoseCopingScatterRange.ipr"
		;
connectAttr "StoneBlueBullnoseCopingScatterRange.opr" "StoneBlueBullnoseCopingScatter.v"
		;
connectAttr "StoneBlueBullnoseCopingBody.o1" "StoneBlueBullnoseCopingLinearRange.ipr"
		;
connectAttr "StoneBlueBullnoseCopingLinearRange.opr" "StoneBlueBullnoseCopingPigment.v"
		;
connectAttr "StoneBlueBullnoseCopingRelief.o1" "StoneBlueBullnoseCopingStrike.bv"
		;
connectAttr "StoneBlueBullnoseCopingPigment.oc" "StoneBlueBullnoseCoping.base_color"
		;
connectAttr "StoneBlueBullnoseCopingScatter.ocr" "StoneBlueBullnoseCoping.specular_roughness"
		;
connectAttr "StoneBlueBullnoseCopingStrike.o" "StoneBlueBullnoseCoping.n";
connectAttr "StoneBlueBullnoseCoping.out" "StoneBlueBullnoseCopingSG.ss";
connectAttr "StoneBlueBullnoseCopingBenchShape.iog" "StoneBlueBullnoseCopingSG.dsm"
		 -na;
connectAttr "StoneBlueBullnoseCopingSG.msg" "materialInfo26.sg";
connectAttr "StoneBlueBullnoseCopingRelief.o1" "StoneBlueBullnoseCopingReading.i1x"
		;
connectAttr "StoneBlueBullnoseCopingScatter.ocr" "StoneBlueBullnoseCopingReading.i1y"
		;
connectAttr "StoneChocolateDadoTileBisqueScale.o" "StoneChocolateDadoTileBisque.uv"
		;
connectAttr "StoneChocolateDadoTileBisqueScale.ofs" "StoneChocolateDadoTileBisque.fs"
		;
connectAttr "StoneChocolateDadoTileFluxScale.o" "StoneChocolateDadoTileFlux.uv";
connectAttr "StoneChocolateDadoTileFluxScale.ofs" "StoneChocolateDadoTileFlux.fs"
		;
connectAttr "StoneChocolateDadoTileMouldingScale.o" "StoneChocolateDadoTileMoulding.uv"
		;
connectAttr "StoneChocolateDadoTileMouldingScale.ofs" "StoneChocolateDadoTileMoulding.fs"
		;
connectAttr "StoneChocolateDadoTilePool0.o" "StoneChocolateDadoTilePool.i1[0]";
connectAttr "StoneChocolateDadoTilePool1.o" "StoneChocolateDadoTilePool.i1[1]";
connectAttr "StoneChocolateDadoTileMoulding.ocr" "StoneChocolateDadoTilePool0.i1"
		;
connectAttr "StoneChocolateDadoTileFlux.ocr" "StoneChocolateDadoTilePool1.i1";
connectAttr "StoneChocolateDadoTileColouredSlip0.o" "StoneChocolateDadoTileColouredSlip.i1[0]"
		;
connectAttr "StoneChocolateDadoTileColouredSlip1.o" "StoneChocolateDadoTileColouredSlip.i1[1]"
		;
connectAttr "StoneChocolateDadoTileColouredSlip2.o" "StoneChocolateDadoTileColouredSlip.i1[2]"
		;
connectAttr "StoneChocolateDadoTileBisque.ocr" "StoneChocolateDadoTileColouredSlip0.i1"
		;
connectAttr "StoneChocolateDadoTileMoulding.ocr" "StoneChocolateDadoTileColouredSlip1.i1"
		;
connectAttr "StoneChocolateDadoTileFlux.ocr" "StoneChocolateDadoTileColouredSlip2.i1"
		;
connectAttr "StoneChocolateDadoTileGlost0.o" "StoneChocolateDadoTileGlost.i1[0]"
		;
connectAttr "StoneChocolateDadoTileGlost1.o" "StoneChocolateDadoTileGlost.i1[1]"
		;
connectAttr "StoneChocolateDadoTileGlost2.o" "StoneChocolateDadoTileGlost.i1[2]"
		;
connectAttr "StoneChocolateDadoTileMoulding.ocr" "StoneChocolateDadoTileGlost0.i1"
		;
connectAttr "StoneChocolateDadoTileBisque.ocr" "StoneChocolateDadoTileGlost1.i1"
		;
connectAttr "StoneChocolateDadoTileFlux.ocr" "StoneChocolateDadoTileGlost2.i1";
connectAttr "StoneChocolateDadoTileFirePoresScale.o" "StoneChocolateDadoTileFirePores.uv"
		;
connectAttr "StoneChocolateDadoTileFirePoresScale.ofs" "StoneChocolateDadoTileFirePores.fs"
		;
connectAttr "StoneChocolateDadoTileSlipDragScale.o" "StoneChocolateDadoTileSlipDrag.uv"
		;
connectAttr "StoneChocolateDadoTileSlipDragScale.ofs" "StoneChocolateDadoTileSlipDrag.fs"
		;
connectAttr "StoneChocolateDadoTileSlipDrag.ocr" "StoneChocolateDadoTileExposure.c1r"
		;
connectAttr "StoneChocolateDadoTileFirePores.ocr" "StoneChocolateDadoTileExposure.c2r"
		;
connectAttr "StoneChocolateDadoTilePool.o1" "StoneChocolateDadoTileExposure.b";
connectAttr "StoneChocolateDadoTileBody0.o" "StoneChocolateDadoTileBody.i1[0]";
connectAttr "StoneChocolateDadoTileBody1.o" "StoneChocolateDadoTileBody.i1[1]";
connectAttr "StoneChocolateDadoTileBody2.o" "StoneChocolateDadoTileBody.i1[2]";
connectAttr "StoneChocolateDadoTileColouredSlip.o1" "StoneChocolateDadoTileBody0.i1"
		;
connectAttr "StoneChocolateDadoTileExposure.opr" "StoneChocolateDadoTileBody1.i1"
		;
connectAttr "StoneChocolateDadoTileSlipDrag.ocr" "StoneChocolateDadoTileBody2.i1"
		;
connectAttr "StoneChocolateDadoTileRelief0.o" "StoneChocolateDadoTileRelief.i1[0]"
		;
connectAttr "StoneChocolateDadoTileRelief1.o" "StoneChocolateDadoTileRelief.i1[1]"
		;
connectAttr "StoneChocolateDadoTileGlost.o1" "StoneChocolateDadoTileRelief0.i1";
connectAttr "StoneChocolateDadoTileExposure.opr" "StoneChocolateDadoTileRelief1.i1"
		;
connectAttr "StoneChocolateDadoTileContact0.o" "StoneChocolateDadoTileContact.i1[0]"
		;
connectAttr "StoneChocolateDadoTileContact1.o" "StoneChocolateDadoTileContact.i1[1]"
		;
connectAttr "StoneChocolateDadoTileContact2.o" "StoneChocolateDadoTileContact.i1[2]"
		;
connectAttr "StoneChocolateDadoTileContact3.o" "StoneChocolateDadoTileContact.i1[3]"
		;
connectAttr "StoneChocolateDadoTilePool.o1" "StoneChocolateDadoTileContact0.i1";
connectAttr "StoneChocolateDadoTileGlost.o1" "StoneChocolateDadoTileContact1.i1"
		;
connectAttr "StoneChocolateDadoTileFirePores.ocr" "StoneChocolateDadoTileContact2.i1"
		;
connectAttr "StoneChocolateDadoTileSlipDrag.ocr" "StoneChocolateDadoTileContact3.i1"
		;
connectAttr "StoneChocolateDadoTileContact.o1" "StoneChocolateDadoTileScatterRange.ipr"
		;
connectAttr "StoneChocolateDadoTileScatterRange.opr" "StoneChocolateDadoTileScatter.v"
		;
connectAttr "StoneChocolateDadoTileBody.o1" "StoneChocolateDadoTileLinearRange.ipr"
		;
connectAttr "StoneChocolateDadoTileLinearRange.opr" "StoneChocolateDadoTilePigment.v"
		;
connectAttr "StoneChocolateDadoTileRelief.o1" "StoneChocolateDadoTileStrike.bv";
connectAttr "StoneChocolateDadoTileScatter.ocr" "StoneChocolateDadoTile.coat_roughness"
		;
connectAttr "StoneChocolateDadoTilePigment.oc" "StoneChocolateDadoTile.base_color"
		;
connectAttr "StoneChocolateDadoTileScatter.ocr" "StoneChocolateDadoTile.specular_roughness"
		;
connectAttr "StoneChocolateDadoTileStrike.o" "StoneChocolateDadoTile.n";
connectAttr "StoneChocolateDadoTile.out" "StoneChocolateDadoTileSG.ss";
connectAttr "StoneChocolateDadoTileBenchShape.iog" "StoneChocolateDadoTileSG.dsm"
		 -na;
connectAttr "StoneChocolateDadoTileSG.msg" "materialInfo27.sg";
connectAttr "StoneChocolateDadoTileRelief.o1" "StoneChocolateDadoTileReading.i1x"
		;
connectAttr "StoneChocolateDadoTileScatter.ocr" "StoneChocolateDadoTileReading.i1y"
		;
connectAttr "StoneFireclayChannelInvertBisqueScale.o" "StoneFireclayChannelInvertBisque.uv"
		;
connectAttr "StoneFireclayChannelInvertBisqueScale.ofs" "StoneFireclayChannelInvertBisque.fs"
		;
connectAttr "StoneFireclayChannelInvertFluxScale.o" "StoneFireclayChannelInvertFlux.uv"
		;
connectAttr "StoneFireclayChannelInvertFluxScale.ofs" "StoneFireclayChannelInvertFlux.fs"
		;
connectAttr "StoneFireclayChannelInvertMouldingScale.o" "StoneFireclayChannelInvertMoulding.uv"
		;
connectAttr "StoneFireclayChannelInvertMouldingScale.ofs" "StoneFireclayChannelInvertMoulding.fs"
		;
connectAttr "StoneFireclayChannelInvertPool0.o" "StoneFireclayChannelInvertPool.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertPool1.o" "StoneFireclayChannelInvertPool.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertMoulding.ocr" "StoneFireclayChannelInvertPool0.i1"
		;
connectAttr "StoneFireclayChannelInvertFlux.ocr" "StoneFireclayChannelInvertPool1.i1"
		;
connectAttr "StoneFireclayChannelInvertColouredSlip0.o" "StoneFireclayChannelInvertColouredSlip.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertColouredSlip1.o" "StoneFireclayChannelInvertColouredSlip.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertColouredSlip2.o" "StoneFireclayChannelInvertColouredSlip.i1[2]"
		;
connectAttr "StoneFireclayChannelInvertBisque.ocr" "StoneFireclayChannelInvertColouredSlip0.i1"
		;
connectAttr "StoneFireclayChannelInvertMoulding.ocr" "StoneFireclayChannelInvertColouredSlip1.i1"
		;
connectAttr "StoneFireclayChannelInvertFlux.ocr" "StoneFireclayChannelInvertColouredSlip2.i1"
		;
connectAttr "StoneFireclayChannelInvertGlost0.o" "StoneFireclayChannelInvertGlost.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertGlost1.o" "StoneFireclayChannelInvertGlost.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertGlost2.o" "StoneFireclayChannelInvertGlost.i1[2]"
		;
connectAttr "StoneFireclayChannelInvertMoulding.ocr" "StoneFireclayChannelInvertGlost0.i1"
		;
connectAttr "StoneFireclayChannelInvertBisque.ocr" "StoneFireclayChannelInvertGlost1.i1"
		;
connectAttr "StoneFireclayChannelInvertFlux.ocr" "StoneFireclayChannelInvertGlost2.i1"
		;
connectAttr "StoneFireclayChannelInvertFirePoresScale.o" "StoneFireclayChannelInvertFirePores.uv"
		;
connectAttr "StoneFireclayChannelInvertFirePoresScale.ofs" "StoneFireclayChannelInvertFirePores.fs"
		;
connectAttr "StoneFireclayChannelInvertSlipDragScale.o" "StoneFireclayChannelInvertSlipDrag.uv"
		;
connectAttr "StoneFireclayChannelInvertSlipDragScale.ofs" "StoneFireclayChannelInvertSlipDrag.fs"
		;
connectAttr "StoneFireclayChannelInvertSlipDrag.ocr" "StoneFireclayChannelInvertExposure.c1r"
		;
connectAttr "StoneFireclayChannelInvertFirePores.ocr" "StoneFireclayChannelInvertExposure.c2r"
		;
connectAttr "StoneFireclayChannelInvertPool.o1" "StoneFireclayChannelInvertExposure.b"
		;
connectAttr "StoneFireclayChannelInvertBody0.o" "StoneFireclayChannelInvertBody.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertBody1.o" "StoneFireclayChannelInvertBody.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertBody2.o" "StoneFireclayChannelInvertBody.i1[2]"
		;
connectAttr "StoneFireclayChannelInvertColouredSlip.o1" "StoneFireclayChannelInvertBody0.i1"
		;
connectAttr "StoneFireclayChannelInvertExposure.opr" "StoneFireclayChannelInvertBody1.i1"
		;
connectAttr "StoneFireclayChannelInvertSlipDrag.ocr" "StoneFireclayChannelInvertBody2.i1"
		;
connectAttr "StoneFireclayChannelInvertRelief0.o" "StoneFireclayChannelInvertRelief.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertRelief1.o" "StoneFireclayChannelInvertRelief.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertGlost.o1" "StoneFireclayChannelInvertRelief0.i1"
		;
connectAttr "StoneFireclayChannelInvertExposure.opr" "StoneFireclayChannelInvertRelief1.i1"
		;
connectAttr "StoneFireclayChannelInvertContact0.o" "StoneFireclayChannelInvertContact.i1[0]"
		;
connectAttr "StoneFireclayChannelInvertContact1.o" "StoneFireclayChannelInvertContact.i1[1]"
		;
connectAttr "StoneFireclayChannelInvertContact2.o" "StoneFireclayChannelInvertContact.i1[2]"
		;
connectAttr "StoneFireclayChannelInvertContact3.o" "StoneFireclayChannelInvertContact.i1[3]"
		;
connectAttr "StoneFireclayChannelInvertPool.o1" "StoneFireclayChannelInvertContact0.i1"
		;
connectAttr "StoneFireclayChannelInvertGlost.o1" "StoneFireclayChannelInvertContact1.i1"
		;
connectAttr "StoneFireclayChannelInvertFirePores.ocr" "StoneFireclayChannelInvertContact2.i1"
		;
connectAttr "StoneFireclayChannelInvertSlipDrag.ocr" "StoneFireclayChannelInvertContact3.i1"
		;
connectAttr "StoneFireclayChannelInvertContact.o1" "StoneFireclayChannelInvertScatterRange.ipr"
		;
connectAttr "StoneFireclayChannelInvertScatterRange.opr" "StoneFireclayChannelInvertScatter.v"
		;
connectAttr "StoneFireclayChannelInvertBody.o1" "StoneFireclayChannelInvertLinearRange.ipr"
		;
connectAttr "StoneFireclayChannelInvertLinearRange.opr" "StoneFireclayChannelInvertPigment.v"
		;
connectAttr "StoneFireclayChannelInvertRelief.o1" "StoneFireclayChannelInvertStrike.bv"
		;
connectAttr "StoneFireclayChannelInvertScatter.ocr" "StoneFireclayChannelInvert.coat_roughness"
		;
connectAttr "StoneFireclayChannelInvertPigment.oc" "StoneFireclayChannelInvert.base_color"
		;
connectAttr "StoneFireclayChannelInvertScatter.ocr" "StoneFireclayChannelInvert.specular_roughness"
		;
connectAttr "StoneFireclayChannelInvertStrike.o" "StoneFireclayChannelInvert.n";
connectAttr "StoneFireclayChannelInvert.out" "StoneFireclayChannelInvertSG.ss";
connectAttr "StoneFireclayChannelInvertBenchShape.iog" "StoneFireclayChannelInvertSG.dsm"
		 -na;
connectAttr "StoneFireclayChannelInvertSG.msg" "materialInfo28.sg";
connectAttr "StoneFireclayChannelInvertRelief.o1" "StoneFireclayChannelInvertReading.i1x"
		;
connectAttr "StoneFireclayChannelInvertScatter.ocr" "StoneFireclayChannelInvertReading.i1y"
		;
connectAttr "StoneEncausticTilesSG.pa" ":renderPartition.st" -na;
connectAttr "StoneSaltGlazedStonewareSG.pa" ":renderPartition.st" -na;
connectAttr "StoneRubbedRedBrickSG.pa" ":renderPartition.st" -na;
connectAttr "StoneCreamGaultBrickSG.pa" ":renderPartition.st" -na;
connectAttr "StoneBlueStableBrickSG.pa" ":renderPartition.st" -na;
connectAttr "StoneSaltGlazedSewerPipeSG.pa" ":renderPartition.st" -na;
connectAttr "StoneFacingTerracottaSG.pa" ":renderPartition.st" -na;
connectAttr "StoneDecorativeFaienceSG.pa" ":renderPartition.st" -na;
connectAttr "StoneFireclaySG.pa" ":renderPartition.st" -na;
connectAttr "StoneQuarryTilesSG.pa" ":renderPartition.st" -na;
connectAttr "StoneGlazedCeramicTilesSG.pa" ":renderPartition.st" -na;
connectAttr "StoneRidgeTilesSG.pa" ":renderPartition.st" -na;
connectAttr "StonePantilesSG.pa" ":renderPartition.st" -na;
connectAttr "StonePlainClayRoofTilesSG.pa" ":renderPartition.st" -na;
connectAttr "StoneChimneyPotClaySG.pa" ":renderPartition.st" -na;
connectAttr "StoneSlipwareSG.pa" ":renderPartition.st" -na;
connectAttr "StoneLeadGlazedEarthenwareSG.pa" ":renderPartition.st" -na;
connectAttr "StonePorcelainSG.pa" ":renderPartition.st" -na;
connectAttr "StoneBoneChinaSG.pa" ":renderPartition.st" -na;
connectAttr "StoneIronstoneChinaSG.pa" ":renderPartition.st" -na;
connectAttr "StoneParianWareSG.pa" ":renderPartition.st" -na;
connectAttr "StoneMajolicaSG.pa" ":renderPartition.st" -na;
connectAttr "StoneCreamwareSG.pa" ":renderPartition.st" -na;
connectAttr "StoneMouldedCableBrickSG.pa" ":renderPartition.st" -na;
connectAttr "StoneFrostedGreenCrackleTileSG.pa" ":renderPartition.st" -na;
connectAttr "StoneBlueBullnoseCopingSG.pa" ":renderPartition.st" -na;
connectAttr "StoneChocolateDadoTileSG.pa" ":renderPartition.st" -na;
connectAttr "StoneFireclayChannelInvertSG.pa" ":renderPartition.st" -na;
connectAttr "StoneEncausticTiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneSaltGlazedStoneware.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneRubbedRedBrick.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneCreamGaultBrick.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneBlueStableBrick.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneSaltGlazedSewerPipe.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneFacingTerracotta.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneDecorativeFaience.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneFireclay.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneQuarryTiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneGlazedCeramicTiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneRidgeTiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePantiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePlainClayRoofTiles.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneChimneyPotClay.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneSlipware.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneLeadGlazedEarthenware.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePorcelain.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneBoneChina.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneIronstoneChina.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneParianWare.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneMajolica.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneCreamware.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneMouldedCableBrick.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneFrostedGreenCrackleTile.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneBlueBullnoseCoping.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneChocolateDadoTile.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneFireclayChannelInvert.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneEncausticTilesBisqueScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneEncausticTilesFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesArrisScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesFilletsScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneEncausticTilesPetalScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesRoundelScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneEncausticTilesFoil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesPipeClay.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesIntarsia.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesIntarsia0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesIntarsia1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesIntarsia2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesIntarsia3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesPress.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesPress0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesPress1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesPress2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesPress3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneEncausticTilesSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneEncausticTilesExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneEncausticTilesScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneEncausticTilesLinearRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneEncausticTilesStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneEncausticTilesReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSaltGlazedStonewareBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareWheelScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareWheelSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareBrownSlipScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareShoulderRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareDip.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareDip0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareDip1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareDip2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareDip3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareOrangePeel.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareOrangePeel0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareOrangePeel1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareOrangePeel2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedStonewareRelief.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSaltGlazedStonewareRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedStonewareStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSaltGlazedStonewareReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneRubbedRedBrickBisqueScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneRubbedRedBrickFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickArrisScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickSandingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneRubbedRedBrickRubScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickRubbing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickRubbing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickRubbing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickFiring.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickFiring0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickFiring1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickFiring2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickClayFace.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickClayFace0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickClayFace1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickClayFace2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneRubbedRedBrickSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneRubbedRedBrickExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRubbedRedBrickScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneRubbedRedBrickLinearRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneRubbedRedBrickStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRubbedRedBrickReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickArrisScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCreamGaultBrickSandingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickStockFoldScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickMouldStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickMouldStrike0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickMouldStrike1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickFiring.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickFiring0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickFiring1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickFiring2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickClayFace.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickClayFace0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickClayFace1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickClayFace2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamGaultBrickScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCreamGaultBrickStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamGaultBrickReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickArrisScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueStableBrickSandingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickGripScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickTread.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickFiring.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickFiring0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickFiring1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickFiring2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickClayFace.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickClayFace0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickClayFace1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickClayFace2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueStableBrickScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueStableBrickStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBlueStableBrickReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedSewerPipeBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeDrawScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeRollScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeRollSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeSurface.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeSurface0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeSurface1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeKilnSkin2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedSewerPipeBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedSewerPipeBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedSewerPipeBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSaltGlazedSewerPipeRelief.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSaltGlazedSewerPipeRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSaltGlazedSewerPipeStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSaltGlazedSewerPipeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaFluxScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFacingTerracottaArrisScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaSandingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaMouldSkinScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaWrapper.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaWrapper0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaWrapper1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaFiring.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaFiring0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaFiring1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaFiring2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaClayFace.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaClayFace0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFacingTerracottaClayFace1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFacingTerracottaClayFace2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFacingTerracottaFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFacingTerracottaBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFacingTerracottaBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFacingTerracottaBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFacingTerracottaRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFacingTerracottaStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFacingTerracottaReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceMouldingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaiencePool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneDecorativeFaiencePool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaiencePool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceColouredSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceColouredSlip0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceColouredSlip1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceColouredSlip2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceGlost.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceGlost0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceGlost1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceGlost2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceExposure.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDecorativeFaienceBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneDecorativeFaienceBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDecorativeFaienceContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDecorativeFaienceContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDecorativeFaienceContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDecorativeFaienceScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDecorativeFaienceStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDecorativeFaienceReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFireclayBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayArrisScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclaySandingScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFiring.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFiring0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFiring1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFiring2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayClayFace.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayClayFace0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayClayFace1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayClayFace2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFireclaySlipDragScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneFireclayReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesBisqueScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneQuarryTilesFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesArrisScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesSandingScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneQuarryTilesFiring.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesFiring0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesFiring1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesFiring2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesClayFace.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesClayFace0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesClayFace1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesClayFace2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesFirePoresScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneQuarryTilesSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneQuarryTilesExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesScatterRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneQuarryTilesLinearRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneQuarryTilesStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneQuarryTilesReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneGlazedCeramicTilesBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesArrisScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesSandingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesFiring.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesFiring0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesFiring1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesFiring2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesClayFace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesClayFace0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesClayFace1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesClayFace2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesRelief0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesRelief1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneGlazedCeramicTilesContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneGlazedCeramicTilesStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneGlazedCeramicTilesReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneRidgeTilesBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesDrawScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesRollScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesRollSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesCollarScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesSurface.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesSurface0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesSurface1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesKilnSkin.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesKilnSkin0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesKilnSkin1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesKilnSkin2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContour.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContour0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContour1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContour2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRidgeTilesSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRidgeTilesExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesScatterRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneRidgeTilesLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneRidgeTilesReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesDrawScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesRollScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesRollSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesNoseScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesLap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesLap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesLap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesSurface.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesSurface0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesSurface1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesKilnSkin.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesKilnSkin0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesKilnSkin1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesKilnSkin2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContour.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContour0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContour1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContour2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePantilesSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePantilesReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePlainClayRoofTilesBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesDrawScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesRollScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesRollSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesNoseScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesLap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePlainClayRoofTilesLap0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesLap1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesSurface.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePlainClayRoofTilesSurface0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesSurface1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesKilnSkin.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesKilnSkin0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesKilnSkin1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesKilnSkin2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePlainClayRoofTilesContour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesRelief0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePlainClayRoofTilesRelief1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePlainClayRoofTilesContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePlainClayRoofTilesContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePlainClayRoofTilesStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePlainClayRoofTilesReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChimneyPotClayBisqueScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChimneyPotClayFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayDrawScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayRollScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayRollSwell.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayCollarScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChimneyPotClaySurface.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClaySurface0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClaySurface1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayKilnSkin.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayKilnSkin0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayKilnSkin1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayKilnSkin2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContour.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayContour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChimneyPotClaySlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChimneyPotClayExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChimneyPotClayScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChimneyPotClayLinearRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChimneyPotClayStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChimneyPotClayReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareTrailScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareCombedScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareCombedSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareEnamel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareEnamel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareEnamel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareEnamel2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBead0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBead1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBead2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSlipwareSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSlipwareReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneLeadGlazedEarthenwareBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareThrowScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareThrowSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareEnamel.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareEnamel0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareEnamel1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareEnamel2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBead.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneLeadGlazedEarthenwareBead0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBead1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBead2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBody.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneLeadGlazedEarthenwareBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneLeadGlazedEarthenwareReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePorcelainBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainThrowScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainThrowSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainEnamel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainEnamel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainEnamel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainEnamel2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBead0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBead1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBead2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePorcelainSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePorcelainExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePorcelainReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaMouldingScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaRimScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaLining.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaPool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaPool0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaPool1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaColouredSlip.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaColouredSlip0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaColouredSlip1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaColouredSlip2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaGlost.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaGlost0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaGlost1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaGlost2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBoneChinaExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBoneChinaReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaBisqueScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneIronstoneChinaFluxScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaMouldingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaPool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaPool0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaPool1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaColouredSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaColouredSlip0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaColouredSlip1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaColouredSlip2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaGlost.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaGlost0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaGlost1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaGlost2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneIronstoneChinaScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneIronstoneChinaLinearRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneIronstoneChinaStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneIronstoneChinaReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareMouldingScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWarePool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWarePool0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWarePool1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareColouredSlip.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareColouredSlip0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareColouredSlip1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareColouredSlip2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareGlost.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareGlost0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareGlost1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareGlost2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareScatterRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneParianWareLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneParianWareReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaShieldScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaScaleScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaLozenge.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaLozenge0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaLozenge1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaEnamel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaEnamel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaEnamel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaEnamel2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBead0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBead1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBead2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMajolicaSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMajolicaReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareBisqueScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareFluxScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareMouldingScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareRimScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareLining.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwarePool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwarePool0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwarePool1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareColouredSlip.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareColouredSlip0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareColouredSlip1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareColouredSlip2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareGlost.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareGlost0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareGlost1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareGlost2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareFirePoresScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareSlipDragScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCreamwareExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCreamwareReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMouldedCableBrickBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickMouldingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickPool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMouldedCableBrickPool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickPool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickColouredSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickColouredSlip0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickColouredSlip1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickColouredSlip2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickGlost.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickGlost0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickGlost1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickGlost2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickExposure.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMouldedCableBrickBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMouldedCableBrickBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMouldedCableBrickContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMouldedCableBrickContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMouldedCableBrickContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMouldedCableBrickScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMouldedCableBrickStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMouldedCableBrickReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFrostedGreenCrackleTileBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileNetworkScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileCraquelureRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileEnamel.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileEnamel0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileEnamel1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileEnamel2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBead.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBead0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBead1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBead2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingDrawScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingRollScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingRollSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingCollarScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingSurface.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueBullnoseCopingSurface0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingSurface1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingKilnSkin.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingKilnSkin0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingKilnSkin1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingKilnSkin2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueBullnoseCopingContour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingRelief0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueBullnoseCopingRelief1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueBullnoseCopingContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBlueBullnoseCopingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBlueBullnoseCopingStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBlueBullnoseCopingReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileMouldingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTilePool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChocolateDadoTilePool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTilePool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileColouredSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileColouredSlip0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileColouredSlip1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileColouredSlip2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileGlost.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileGlost0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileGlost1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileGlost2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileExposure.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChocolateDadoTileBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChocolateDadoTileScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChocolateDadoTileStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneChocolateDadoTileReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneFireclayChannelInvertBisqueScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertFluxScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertMouldingScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertPool.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFireclayChannelInvertPool0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertPool1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertColouredSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertColouredSlip0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertColouredSlip1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertColouredSlip2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertGlost.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertGlost0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertGlost1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertGlost2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertFirePoresScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertSlipDragScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertBody.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneFireclayChannelInvertBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneFireclayChannelInvertReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "StoneEncausticTilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesFillets.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesRoundel.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneEncausticTilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedStonewareBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedStonewareFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedStonewareWheel.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedStonewareBrownSlip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedStonewareShoulder.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedStonewareFirePores.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedStonewareSlipDrag.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedStonewareScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedStonewarePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickRub.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRubbedRedBrickPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickStockFold.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamGaultBrickPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickGrip.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueStableBrickPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipeBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipeFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipeDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipeRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipeFirePores.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedSewerPipeSlipDrag.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSaltGlazedSewerPipeScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSaltGlazedSewerPipePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaMouldSkin.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFacingTerracottaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaienceScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDecorativeFaiencePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclaySanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclaySlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneQuarryTilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesArris.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesSanding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesFirePores.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneGlazedCeramicTilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneGlazedCeramicTilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesCollar.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneRidgeTilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesNose.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePantilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesNose.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesFirePores.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StonePlainClayRoofTilesSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePlainClayRoofTilesPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayCollar.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClaySlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChimneyPotClayPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareTrail.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareCombed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwareScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSlipwarePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneLeadGlazedEarthenwareBisque.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneLeadGlazedEarthenwareFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneLeadGlazedEarthenwareThrow.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneLeadGlazedEarthenwareFirePores.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneLeadGlazedEarthenwareSlipDrag.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneLeadGlazedEarthenwareScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneLeadGlazedEarthenwarePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StonePorcelainBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainThrow.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePorcelainPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBoneChinaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneIronstoneChinaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWareScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneParianWarePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaShield.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaScale.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMajolicaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwareScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCreamwarePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMouldedCableBrickPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFrostedGreenCrackleTileBisque.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFrostedGreenCrackleTileFlux.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFrostedGreenCrackleTileNetwork.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneFrostedGreenCrackleTileCraquelure.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileFirePores.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileSlipDrag.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneFrostedGreenCrackleTileScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneFrostedGreenCrackleTilePigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneBlueBullnoseCopingBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingDraw.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingRoll.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingCollar.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingFirePores.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneBlueBullnoseCopingSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBlueBullnoseCopingPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileBisque.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileMoulding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileFirePores.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileSlipDrag.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTileScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChocolateDadoTilePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayChannelInvertBisque.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFireclayChannelInvertFlux.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneFireclayChannelInvertMoulding.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFireclayChannelInvertFirePores.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneFireclayChannelInvertSlipDrag.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFireclayChannelInvertScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneFireclayChannelInvertPigment.msg" ":defaultTextureList1.tx" -na
		;
// End of Kiln.ma
