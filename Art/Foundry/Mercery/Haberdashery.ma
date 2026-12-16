//Maya ASCII 2027ff03 scene
//Name: Haberdashery.ma
//Last modified: Tue, Dec 15, 2026 07:03:11 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "C5AF196C-3145-B7A6-297E-B3ADF8F81A07";
createNode transform -s -n "persp";
	rename -uid "30045FA8-C848-4A3C-0D95-0EB0A89DAD9B";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "64FCC9CA-A948-BF13-CA4C-FC904286A4E5";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "55D500C9-4E45-3B87-541D-52810D65F25F";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "02DB9AB6-E44E-9DE5-FAB9-9DAE05DF8195";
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
	rename -uid "352E2089-2841-FBD4-B09B-BCA1CE47C6C8";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "5498C1C7-9C48-2ADB-D292-8DA2D2C2672C";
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
	rename -uid "7D22A9B8-FC4D-C167-E1F1-C686688F89C7";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "C52C01AE-104E-ADD8-DBE5-4999A8782A2F";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "StockFlockWallpaperBench";
	rename -uid "9ABCEDB7-B54E-B1B1-D704-1EA46F803B7B";
createNode mesh -n "StockFlockWallpaperBenchShape" -p "StockFlockWallpaperBench";
	rename -uid "642159F4-414B-9C0F-2735-509CFC696FD1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPrintedWallpaperBench";
	rename -uid "3E753D53-9A44-0D05-C1FC-9482D4394CCE";
	setAttr ".t" -type "double3" 48 0 0 ;
createNode mesh -n "StockPrintedWallpaperBenchShape" -p "StockPrintedWallpaperBench";
	rename -uid "B0F31B7F-C543-8731-31F1-AE8028BBCEC3";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEmbossedPaperBench";
	rename -uid "3EF233C0-AC48-E686-1C96-07B1F5F13D9D";
	setAttr ".t" -type "double3" 96 0 0 ;
createNode mesh -n "StockEmbossedPaperBenchShape" -p "StockEmbossedPaperBench";
	rename -uid "EA9C2EEB-3249-6C76-F281-0A8B4A9C6782";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockLincrustaBench";
	rename -uid "C8C7C0D7-704E-C992-B7BF-78AB284ED22A";
	setAttr ".t" -type "double3" 144 0 0 ;
createNode mesh -n "StockLincrustaBenchShape" -p "StockLincrustaBench";
	rename -uid "8E9773E1-2A42-8C64-0AE0-57BE2C1D0E7E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPaintedFloorclothBench";
	rename -uid "39963B58-EB40-7574-E74C-52BE2C7DD0C6";
	setAttr ".t" -type "double3" 192 0 0 ;
createNode mesh -n "StockPaintedFloorclothBenchShape" -p "StockPaintedFloorclothBench";
	rename -uid "4460EE12-4842-A3A1-F4A4-13951A95732E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockKamptuliconBench";
	rename -uid "637C297D-E244-967B-21C0-54965F2277A4";
	setAttr ".t" -type "double3" 240 0 0 ;
createNode mesh -n "StockKamptuliconBenchShape" -p "StockKamptuliconBench";
	rename -uid "BA120EE9-1541-EF36-438A-08B31D91A4EA";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockLinoleumBench";
	rename -uid "85656216-7E43-0B68-9D83-818F96C0B2D2";
	setAttr ".t" -type "double3" 0 0 48 ;
createNode mesh -n "StockLinoleumBenchShape" -p "StockLinoleumBench";
	rename -uid "F3868098-604D-A207-996F-4A8E9FC882F1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPulpReliefCeilingPaperBench";
	rename -uid "DDD8407B-6A48-6507-6EB1-88ABE637374D";
	setAttr ".t" -type "double3" 48 0 48 ;
createNode mesh -n "StockPulpReliefCeilingPaperBenchShape" -p "StockPulpReliefCeilingPaperBench";
	rename -uid "50FA1941-1345-0068-56D3-F5AD6911D429";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockImitationGiltLeatherHangingBench";
	rename -uid "B21E0986-BE47-A46D-EB5A-C2A24D2F3247";
	setAttr ".t" -type "double3" 96 0 48 ;
createNode mesh -n "StockImitationGiltLeatherHangingBenchShape" -p "StockImitationGiltLeatherHangingBench";
	rename -uid "8EACD9E0-9842-2412-8729-2A8DB5D1880A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockWoodgrainPaperHangingBench";
	rename -uid "4F1DF93C-9845-22D4-35D7-E2BEBD14CE6D";
	setAttr ".t" -type "double3" 144 0 48 ;
createNode mesh -n "StockWoodgrainPaperHangingBenchShape" -p "StockWoodgrainPaperHangingBench";
	rename -uid "F1C9EF38-A345-7E46-0DBA-EE8B8F04F6F0";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockInlaidCorkFloorCoveringBench";
	rename -uid "8F6A2B46-9540-FE29-C5A4-3CA2702A0C10";
	setAttr ".t" -type "double3" 192 0 48 ;
createNode mesh -n "StockInlaidCorkFloorCoveringBenchShape" -p "StockInlaidCorkFloorCoveringBench";
	rename -uid "D76B5E75-B94C-772A-AB57-5E889F893CF9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEmbossedBookbindersClothBench";
	rename -uid "323FD1FB-8041-82DE-C3FC-6BB9474FC19E";
	setAttr ".t" -type "double3" 240 0 48 ;
createNode mesh -n "StockEmbossedBookbindersClothBenchShape" -p "StockEmbossedBookbindersClothBench";
	rename -uid "6A13C11B-EE47-DBF2-F158-CCA6817492F1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockNeedlepointCanvasBench";
	rename -uid "FF64F3AC-5747-4F85-24A2-3380BC2F314D";
	setAttr ".t" -type "double3" 0 0 96 ;
createNode mesh -n "StockNeedlepointCanvasBenchShape" -p "StockNeedlepointCanvasBench";
	rename -uid "1CD6C600-004D-7939-C875-88B47ECC0457";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBerlinWoolWorkBench";
	rename -uid "A0313D26-254F-45AA-04A0-24BDFCC01196";
	setAttr ".t" -type "double3" 48 0 96 ;
createNode mesh -n "StockBerlinWoolWorkBenchShape" -p "StockBerlinWoolWorkBench";
	rename -uid "58B119A2-8E43-1CBD-814C-62AF51A7964B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockGuipureInsertionBench";
	rename -uid "529805FB-1D49-DB9B-33AA-A685D42EAA8A";
	setAttr ".t" -type "double3" 96 0 96 ;
createNode mesh -n "StockGuipureInsertionBenchShape" -p "StockGuipureInsertionBench";
	rename -uid "672F6AE5-4747-64BA-0058-1DA6A19EF97F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockElasticBootGussetBench";
	rename -uid "C2C0F7D0-164F-172A-A45A-838C81DF5BAF";
	setAttr ".t" -type "double3" 144 0 96 ;
createNode mesh -n "StockElasticBootGussetBenchShape" -p "StockElasticBootGussetBench";
	rename -uid "4FD71EE4-4142-FDF6-5229-A799C2B29026";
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
	rename -uid "D125E0FB-E34C-9DA1-5474-4B8417A8E1F8";
	setAttr -s 18 ".lnk";
	setAttr -s 18 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "71099974-3643-46F4-7246-5EAD85F7CCEE";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "71FB2666-1341-9478-6D6D-FEBF45E61285";
createNode displayLayerManager -n "layerManager";
	rename -uid "9847D4A6-4840-1102-396D-CD899D76AC37";
createNode displayLayer -n "defaultLayer";
	rename -uid "EC9495D4-BA40-5B8E-ACBE-71B289C5FBAD";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "AE4BC749-4E43-1435-347E-46AE5D5FF019";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "29FC4224-254B-154D-F71D-F6BFF613B04E";
	setAttr ".g" yes;
createNode fractal -n "StockFlockWallpaperFormation";
	rename -uid "5742222A-BA47-2A4B-086B-7A9100FCFC06";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockFlockWallpaperFormationChart";
	rename -uid "47036AB2-DE4D-EB69-1CD0-C18064E4C6D4";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 4.6921463 3.1639349 ;
createNode fractal -n "StockFlockWallpaperStriation";
	rename -uid "97CC9D46-C04F-47DC-4C61-FF9BB73C746F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFlockWallpaperStriationChart";
	rename -uid "FA3E27FE-9E49-E6BA-9294-DA8C59754133";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 5.1387873 3.465107 ;
createNode fractal -n "StockFlockWallpaperFibreTips";
	rename -uid "65DD35FF-A14B-20AD-8D4D-0E90BC100233";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFlockWallpaperFibreTipsChart";
	rename -uid "63A2D52F-F84A-D27B-D8CA-61AF516977E8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 224 ;
	setAttr ".of" -type "float2" 5.5854282 3.766279 ;
createNode place2dTexture -n "StockFlockWallpaperGuardHairSpacing";
	rename -uid "AB1BC136-CB41-2318-E85A-6EA1C4A0CCB7";
	setAttr ".re" -type "float2" 318 1 ;
createNode ramp -n "StockFlockWallpaperGuardHair";
	rename -uid "868431B7-1340-E55E-1497-C5BDA9F3B17D";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode fractal -n "StockFlockWallpaperUndercoat";
	rename -uid "D3C94C3F-FD46-E85A-9E8E-24BD36B384EF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockFlockWallpaperUndercoatChart";
	rename -uid "6330852A-EF4A-D820-56C8-628E12FB7D8D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 228 362 ;
	setAttr ".of" -type "float2" 6.0320692 4.067451 ;
createNode plusMinusAverage -n "StockFlockWallpaperPoints";
	rename -uid "3375277B-C440-3958-5E9F-2B96577FA984";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperPoints0";
	rename -uid "14AF5B4A-1341-449D-E3E0-789D435065BE";
	setAttr ".i2" 0.57;
createNode multDL -n "StockFlockWallpaperPoints1";
	rename -uid "9C788328-5945-E54F-6FCE-208A61712C3D";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockFlockWallpaperCombDirection";
	rename -uid "1ADC0A61-0340-821A-E6FD-FE84F17CFCCC";
createNode place2dTexture -n "StockFlockWallpaperArchSpacing";
	rename -uid "BA227396-4D48-652E-942F-C7ABC42D6D81";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockFlockWallpaperArch";
	rename -uid "7A48F696-0B42-1B28-60E0-97A522CF6EDC";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockFlockWallpaperCrossingSpacing";
	rename -uid "34BFE44D-934A-B4B1-3F95-C29FB44F5FB2";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockFlockWallpaperCrossing";
	rename -uid "9BCABDB8-684F-B0B3-46D4-14B43BCF7FC6";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockFlockWallpaperLattice";
	rename -uid "7951D20B-074C-684C-03D1-52AAECEDA127";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperLattice0";
	rename -uid "07778812-A04E-2292-B7D7-778C51DC0E25";
	setAttr ".i2" 0.5;
createNode multDL -n "StockFlockWallpaperLattice1";
	rename -uid "30F9B594-5649-F54D-B118-848790F2CE2D";
	setAttr ".i2" 0.5;
createNode ramp -n "StockFlockWallpaperOgee";
	rename -uid "EDD8C773-1C40-A23F-ABFE-149DA2A2399A";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockFlockWallpaperCrownLSpacing";
	rename -uid "1B2ABF25-E24B-B4F2-10EC-96BFDD665CEC";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.145 -0.127 ;
createNode ramp -n "StockFlockWallpaperCrownL";
	rename -uid "F6585F47-1247-15A8-34C6-5C89AEFD8C1E";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockFlockWallpaperCrownRSpacing";
	rename -uid "DF1411F2-6547-F8C4-7D0E-F9B6AEDDC5FD";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.145 -0.127 ;
createNode ramp -n "StockFlockWallpaperCrownR";
	rename -uid "DAB52831-D746-E9B1-2C52-51AF9AF227B3";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockFlockWallpaperCrownOverlap";
	rename -uid "319C7809-7C4B-CE67-F79E-F0A5F0F4903D";
	setAttr ".op" 4;
createNode ramp -n "StockFlockWallpaperCrownEdge";
	rename -uid "8B01B486-094A-11BC-0F24-7E98B3B35144";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockFlockWallpaperLeftLSpacing";
	rename -uid "30ACEDF6-164F-AEDB-5272-B9B0CDCFC10F";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.192 0.082000002 ;
createNode ramp -n "StockFlockWallpaperLeftL";
	rename -uid "99BC2320-4A44-8067-C910-7A8E4051527E";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockFlockWallpaperLeftRSpacing";
	rename -uid "B45E0E07-1149-196F-BC71-EA87D2F99472";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.012 -0.108 ;
createNode ramp -n "StockFlockWallpaperLeftR";
	rename -uid "CED33566-6B41-DA57-9324-5EA1F2D5F0FA";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockFlockWallpaperLeftOverlap";
	rename -uid "66F35CAB-C149-81E8-79DB-429997C5F7F4";
	setAttr ".op" 4;
createNode ramp -n "StockFlockWallpaperLeftEdge";
	rename -uid "A712B888-0D42-6B8F-2EF9-798D42A1BC9D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockFlockWallpaperRightLSpacing";
	rename -uid "1578CBC0-234B-A066-CA20-98A89BCC4B6F";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.192 0.082000002 ;
createNode ramp -n "StockFlockWallpaperRightL";
	rename -uid "9B903254-3840-5A21-C9D3-6ABF7E3DBD07";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockFlockWallpaperRightRSpacing";
	rename -uid "2E7BD028-4D40-E58F-3DA6-E6AE386049CE";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.012 -0.108 ;
createNode ramp -n "StockFlockWallpaperRightR";
	rename -uid "ADFD2152-1C4B-44DB-DDBC-0FA4A17E8AC4";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockFlockWallpaperRightOverlap";
	rename -uid "77ED1B5C-2645-F66B-F0A1-B1B1484A2093";
	setAttr ".op" 4;
createNode ramp -n "StockFlockWallpaperRightEdge";
	rename -uid "FBA9046C-754E-6D5D-FF07-4889DD3487F5";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode condition -n "StockFlockWallpaperLeafPair";
	rename -uid "12CCC90D-B241-C6C9-6E5A-40AEF9C5DAD4";
	setAttr ".op" 2;
createNode condition -n "StockFlockWallpaperFleur";
	rename -uid "41EFD068-9A4F-2CFB-C1E2-EFA203E0ADB2";
	setAttr ".op" 2;
createNode place2dTexture -n "StockFlockWallpaperBudSpacing";
	rename -uid "2A251A86-4A44-8B16-596D-AB9AD3E3C274";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0 0.19 ;
createNode ramp -n "StockFlockWallpaperBud";
	rename -uid "8333D6F5-5E43-EE2E-C427-0A8D12052C54";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode condition -n "StockFlockWallpaperTrefoil";
	rename -uid "E2181F59-4A41-6F79-9220-DC9E80C45432";
	setAttr ".op" 2;
createNode place2dTexture -n "StockFlockWallpaperHalfDropSpacing";
	rename -uid "CDA93F75-D749-171C-3B3E-71B0CFAF5393";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockFlockWallpaperHalfDrop";
	rename -uid "71D2C5BE-6043-7CB6-6774-4480C6778ACC";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode condition -n "StockFlockWallpaperFrame";
	rename -uid "4391A63E-F443-2BB0-CBFC-179F4E4DCCB0";
	setAttr ".op" 2;
createNode condition -n "StockFlockWallpaperRelief";
	rename -uid "B50C0A09-6A48-FC41-8956-289E913BFD8D";
	setAttr ".op" 2;
createNode ramp -n "StockFlockWallpaperGlueBed";
	rename -uid "FFDBA880-A347-3C93-532F-568BF44475F8";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.13500001 0.13500001 0.13500001 ;
	setAttr ".cel[2].ep" 0.40999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[3].ep" 0.63999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockFlockWallpaperVelvet";
	rename -uid "410309FC-764F-693A-0CE0-B0A93D88CD84";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperVelvet0";
	rename -uid "308C2DBB-0547-24A8-6FBD-EE99C1D97D72";
	setAttr ".i2" 0.71;
createNode multDL -n "StockFlockWallpaperVelvet1";
	rename -uid "E02D4D70-3A47-9D61-550C-C4BB046ED3F9";
	setAttr ".i2" 0.29;
createNode blendColors -n "StockFlockWallpaperCutNap";
	rename -uid "F7DBF4F1-3649-8F3D-05F0-80AF71E69285";
createNode plusMinusAverage -n "StockFlockWallpaperImpression";
	rename -uid "6C68FF63-DE4C-6083-57BB-2390BA6617BE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperImpression0";
	rename -uid "C9420E84-5447-2647-4C30-95BF6D19E5B8";
	setAttr ".i2" 0.7;
createNode multDL -n "StockFlockWallpaperImpression1";
	rename -uid "F7C71CBD-D84D-5CA1-0890-B2BBE386A859";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFlockWallpaperImpression2";
	rename -uid "F3741E46-B542-E0C9-25C4-DBABFD71984F";
	setAttr ".i2" 0.1;
createNode multDL -n "StockFlockWallpaperImpression3";
	rename -uid "CF92F501-6742-D52F-5056-7EBB7DD88A2B";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockFlockWallpaperContact";
	rename -uid "1816700F-9D44-821A-8109-449957D35480";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperContact0";
	rename -uid "FCC4FA80-3F42-5B24-25F7-079C8EC02B39";
	setAttr ".i2" 0.66;
createNode multDL -n "StockFlockWallpaperContact1";
	rename -uid "2E19BAB9-7541-7A28-6FAD-6690D597E371";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFlockWallpaperContact2";
	rename -uid "8BB8027D-AE4F-DA09-0353-C9BF1C139D8D";
	setAttr ".i2" 0.17;
createNode multDL -n "StockFlockWallpaperContact3";
	rename -uid "3B011CD5-CE4A-3624-0F9B-77A83E428B4D";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockFlockWallpaperSizing";
	rename -uid "9A6B7FDE-474E-8463-60BA-6AB23420AE31";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperSizing0";
	rename -uid "73DA1531-CB47-84A6-00E8-D48DDA3E1468";
	setAttr ".i2" 0.56;
createNode multDL -n "StockFlockWallpaperSizing1";
	rename -uid "AB5A2A8D-CD41-F46D-5017-51B961F50139";
	setAttr ".i2" 0.23;
createNode multDL -n "StockFlockWallpaperSizing2";
	rename -uid "88330514-C247-0412-97DC-F7B7563FEE27";
	setAttr ".i2" 0.13;
createNode multDL -n "StockFlockWallpaperSizing3";
	rename -uid "C480DB19-3045-1BF6-E1F8-288E97440578";
	setAttr ".i2" 0.08;
createNode ramp -n "StockFlockWallpaperPigment";
	rename -uid "4AAE495A-DE41-94F2-25F7-F79FA29B1A7B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.0080231931 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.099898726 0.035601314 0.019382361 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.29613826 0.056128491 0.035601314 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.47353148 0.13013647 0.063010015 ;
createNode ramp -n "StockFlockWallpaperScatter";
	rename -uid "592383CD-4B47-C177-D6F3-99806F4DB3FA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.85500002 0.85500002 0.85500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
createNode ramp -n "StockFlockWallpaperSection";
	rename -uid "AAF770B2-A94F-58EB-B2AC-D581903BD0A4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockFlockWallpaperStrike";
	rename -uid "A66C6118-E641-3496-3AB4-63BD19DDCE4B";
	setAttr ".bd" 0.092000000178813934;
createNode aiStandardSurface -n "StockFlockWallpaper";
	rename -uid "D11421CD-374E-FAB7-2B7B-1E8DA39D9748";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 21 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 28 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.81999999284744263;
	setAttr ".sheen_roughness" 0.86100000143051147;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.74000000953674316;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"ground paper, printed size, cropped wool\", \"family\": \"wall covering\", \"finish\": \"velvet flock\", \"key\": \"FlockWallpaper\", \"name\": \"Flock wallpaper\", \"profile\": {\"chartCm\": [21.0, 28.0, 0.092], \"coat\": 0.0, \"coverage\": 1.0, \"detail\": \"tufts\", \"formation\": [2, 2, 0], \"palette\": [\"241614\", \"593526\", \"944335\", \"b76547\"], \"repeat\": \"paired placements\", \"roughRange\": [0.74, 0.97], \"section\": \"panel\", \"sheen\": 0.82, \"technique\": \"floret\"}, \"source\": \"Flock wallpaper\", \"structure\": \"lozenge lattice with raised wool florets\"}";
createNode shadingEngine -n "StockFlockWallpaperSG";
	rename -uid "E72D3765-CE41-ADE5-C086-CAB26F1C8D58";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "4B8C43C2-494F-E909-F1A8-DA94638449D7";
createNode polyPlane -n "polyPlane1";
	rename -uid "B52CC527-6345-6874-9E51-4A893047BB31";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex1";
	rename -uid "5B8FAF53-E744-A95C-FB7E-C28D548C2555";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.616 0 ;
	setAttr ".rs" 1039738620;
createNode polyMoveVertex -n "polyMoveVertex2";
	rename -uid "AF8822EE-2542-E6C3-BD06-23BCDF725872";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.252 0 ;
	setAttr ".pvt" -type "float3" 0 -0.616 14 ;
	setAttr ".rs" 1333717646;
createNode polyMoveVertex -n "polyMoveVertex3";
	rename -uid "6611A64D-724E-7E03-0E5F-F88FB6CD42B7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.056 0 ;
	setAttr ".pvt" -type "float3" 0 -0.252 11.666667 ;
	setAttr ".rs" 1962820518;
createNode polyMoveVertex -n "polyMoveVertex4";
	rename -uid "E6B961C6-F942-5A68-BE44-2EABE18D8FB2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.14 0 ;
	setAttr ".pvt" -type "float3" 0 0.056000002 -11.666666 ;
	setAttr ".rs" 38569825;
createNode multiplyDivide -n "StockFlockWallpaperReading";
	rename -uid "F13F912D-0C49-470E-47B4-93A9B98C5BDC";
	setAttr ".i1" -type "float3" 0.08415255 0.8937456 1 ;
createNode fractal -n "StockPrintedWallpaperFormation";
	rename -uid "E50CF72D-9443-2223-4425-9B8B0AC9519F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPrintedWallpaperFormationChart";
	rename -uid "F3AE044F-6F4B-387D-21DB-AD8C4777441E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 3.7661977 2.5395637 ;
createNode fractal -n "StockPrintedWallpaperStriation";
	rename -uid "04011AAC-ED4A-F0A1-6064-0F8B57E07782";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPrintedWallpaperStriationChart";
	rename -uid "0F1CE4C6-4E49-134A-2F5F-099341A0A921";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 4.2128386 2.8407357 ;
createNode fractal -n "StockPrintedWallpaperFibreTips";
	rename -uid "A25C9CC4-1A4C-338B-F95B-D7BAB71D934E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPrintedWallpaperFibreTipsChart";
	rename -uid "DB3CA422-794E-F71A-6F9C-71B89E9C4A82";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 4.6594796 3.1419077 ;
createNode fractal -n "StockPrintedWallpaperFeltSide";
	rename -uid "445D9F00-9646-060B-608D-68AEF4E646F0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPrintedWallpaperFeltSideChart";
	rename -uid "AA4D9D83-554E-1995-947F-EEBB1F731F45";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 5.1061206 3.4430797 ;
createNode ramp -n "StockPrintedWallpaperFibreEnds";
	rename -uid "31988201-8D46-2929-3A9E-4AA3EA79B8D4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockPrintedWallpaperShortFibre";
	rename -uid "BEF1BD80-9249-B952-6B6F-C1AB97970DD9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPrintedWallpaperShortFibre0";
	rename -uid "09452996-ED49-9CA0-0F2C-BFA0D9A762A0";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPrintedWallpaperShortFibre1";
	rename -uid "A529C191-B143-FABD-75B1-F580EF25A8C3";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPrintedWallpaperShortFibre2";
	rename -uid "1C48AB6D-5248-92A6-5BC7-D3BC4A24C680";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPrintedWallpaperArchSpacing";
	rename -uid "14FFC046-E54F-5012-A8CC-F386170CA882";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockPrintedWallpaperArch";
	rename -uid "BEBB0BF8-2047-A3B6-B002-BFAF969AE03C";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockPrintedWallpaperCrossingSpacing";
	rename -uid "1E62FF6B-B84E-A9AA-6946-E28817DF165D";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockPrintedWallpaperCrossing";
	rename -uid "A8C69A01-BF4F-1F19-52D4-BF80DC114D51";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockPrintedWallpaperLattice";
	rename -uid "6C4E7722-074B-CE41-CAEA-4F8D9D270536";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPrintedWallpaperLattice0";
	rename -uid "8FA0F91F-6E48-0E27-CE3A-00AD0FC9BED5";
	setAttr ".i2" 0.5;
createNode multDL -n "StockPrintedWallpaperLattice1";
	rename -uid "04F28AEF-1342-51AF-4DD8-8097E63BEF71";
	setAttr ".i2" 0.5;
createNode ramp -n "StockPrintedWallpaperOgee";
	rename -uid "ADAC52E9-5B43-6346-AF3D-FB9DE89F2ECE";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockPrintedWallpaperCrownLSpacing";
	rename -uid "590F7869-6747-0C49-7E18-4287D2E4199B";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.145 -0.127 ;
createNode ramp -n "StockPrintedWallpaperCrownL";
	rename -uid "3157094D-EA4B-C47F-DFEC-6F8B6EA436D4";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockPrintedWallpaperCrownRSpacing";
	rename -uid "DF924003-FF4C-D795-C8CA-0694C344D63C";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" -0.145 -0.127 ;
createNode ramp -n "StockPrintedWallpaperCrownR";
	rename -uid "2E492354-474C-9A4F-2981-6BB80FF10CE5";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockPrintedWallpaperCrownOverlap";
	rename -uid "131BA199-2847-3F60-3827-F5B69CED0D13";
	setAttr ".op" 4;
createNode ramp -n "StockPrintedWallpaperCrownEdge";
	rename -uid "12219E18-6F41-20FD-0A17-B8AAE1AC2B50";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockPrintedWallpaperLeftLSpacing";
	rename -uid "8AB3FA03-7443-9C59-904D-F09658AAC7C0";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.192 0.082000002 ;
createNode ramp -n "StockPrintedWallpaperLeftL";
	rename -uid "D783986C-5E4F-509F-6ABB-5489683FFAA7";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockPrintedWallpaperLeftRSpacing";
	rename -uid "3A14473D-154F-C1F8-B2C4-C38EA44826AA";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.012 -0.108 ;
createNode ramp -n "StockPrintedWallpaperLeftR";
	rename -uid "1818BFCC-D948-8B07-DB4B-1C8DC6F00748";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockPrintedWallpaperLeftOverlap";
	rename -uid "A754F89D-714F-1747-B230-DFA5FD953255";
	setAttr ".op" 4;
createNode ramp -n "StockPrintedWallpaperLeftEdge";
	rename -uid "4B1B12BB-BD44-F0A6-A675-B1B40D62658C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockPrintedWallpaperRightLSpacing";
	rename -uid "B2542B3D-5E4C-AFC0-3E56-7195C83DC5CD";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" -0.192 0.082000002 ;
createNode ramp -n "StockPrintedWallpaperRightL";
	rename -uid "DA37EDCA-C546-C57C-7535-8FBBE1C15E01";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockPrintedWallpaperRightRSpacing";
	rename -uid "9717ACFC-7D49-7008-007F-5B915872A961";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" -0.012 -0.108 ;
createNode ramp -n "StockPrintedWallpaperRightR";
	rename -uid "DC99E44C-7B40-19BD-B82C-B8A1988C88A7";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockPrintedWallpaperRightOverlap";
	rename -uid "0E4C8AA3-FF4F-337F-049E-CA9841C40A58";
	setAttr ".op" 4;
createNode ramp -n "StockPrintedWallpaperRightEdge";
	rename -uid "4713AA1B-1E4C-B54B-E05C-FA8E2336399E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode condition -n "StockPrintedWallpaperLeafPair";
	rename -uid "9AC341E3-144E-8033-2308-97A125DA3877";
	setAttr ".op" 2;
createNode condition -n "StockPrintedWallpaperFleur";
	rename -uid "A85DC78A-4C41-A615-F22F-04A38CAC22C6";
	setAttr ".op" 2;
createNode place2dTexture -n "StockPrintedWallpaperBudSpacing";
	rename -uid "A7053868-DE4C-765D-415F-CE86C7ECD987";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0 0.19 ;
createNode ramp -n "StockPrintedWallpaperBud";
	rename -uid "1CA03C28-5F4E-0E68-1A07-1AA1112C88F0";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode condition -n "StockPrintedWallpaperTrefoil";
	rename -uid "9872F208-9E4F-426B-1CFD-3D82C28B9E18";
	setAttr ".op" 2;
createNode place2dTexture -n "StockPrintedWallpaperHalfDropSpacing";
	rename -uid "B0342A80-1D41-6846-0FF4-58A43FF39A9B";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockPrintedWallpaperHalfDrop";
	rename -uid "F652B9CB-3644-800E-9FE7-39A3A2A64049";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode condition -n "StockPrintedWallpaperFrame";
	rename -uid "A25EC1EB-BD4D-6840-BF6E-0499A7A77F0F";
	setAttr ".op" 2;
createNode condition -n "StockPrintedWallpaperRelief";
	rename -uid "80D134D1-BF41-8CC9-F1C0-87B95B567BA1";
	setAttr ".op" 2;
createNode ramp -n "StockPrintedWallpaperFirstBlock";
	rename -uid "83E8EFED-A442-B994-B92B-218C0353BE35";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
createNode ramp -n "StockPrintedWallpaperOverprint";
	rename -uid "B80685E2-7F4F-7033-0C43-6C9C8C489934";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.043000001460313797;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[3].ep" 0.60000002384185791;
	setAttr ".cel[3].ec" -type "float3" 0.089000002 0.089000002 0.089000002 ;
	setAttr ".cel[4].ep" 0.87999999523162842;
	setAttr ".cel[4].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
createNode blendColors -n "StockPrintedWallpaperImpressionColour";
	rename -uid "531A9614-4348-C456-B000-AB89D07885D2";
createNode plusMinusAverage -n "StockPrintedWallpaperBlockPrint";
	rename -uid "D6334D37-9446-C9C5-71F2-BAAAD80568F4";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPrintedWallpaperBlockPrint0";
	rename -uid "FFFC717D-D74F-648D-A714-70B156F111CE";
	setAttr ".i2" 0.25;
createNode multDL -n "StockPrintedWallpaperBlockPrint1";
	rename -uid "A3D28A7F-EF43-043F-81FB-C183D7A86684";
	setAttr ".i2" 0.75;
createNode plusMinusAverage -n "StockPrintedWallpaperImpression";
	rename -uid "41F03F2F-9B4B-99CC-2D4B-C19020EE1D81";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperImpression0";
	rename -uid "219F1955-FB4A-B7CD-3A00-F4847F4514E7";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPrintedWallpaperImpression1";
	rename -uid "DD3121E9-A64A-390E-2E3A-3F8B5C285356";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPrintedWallpaperImpression2";
	rename -uid "A09C68F2-D74A-454F-8E5D-E790376EDEB7";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPrintedWallpaperImpression3";
	rename -uid "E23AD3EA-4D48-CC77-30A2-DEA31E9D706E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPrintedWallpaperContact";
	rename -uid "3DF28F89-5341-4AEC-91FB-E185A4E10A1D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperContact0";
	rename -uid "C1C9ABAA-4642-6397-6CF2-04A59541EC69";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPrintedWallpaperContact1";
	rename -uid "0F43561C-5C4F-CF3D-1496-A98D9635A20A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPrintedWallpaperContact2";
	rename -uid "27CA2F86-C048-3B50-69B2-D999344D56BA";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPrintedWallpaperContact3";
	rename -uid "67BEE8DB-BB47-DCCD-E0F5-F09AA1D79A1C";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPrintedWallpaperSizing";
	rename -uid "ACCA2FC5-284B-5957-B015-01A1A238DE5C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperSizing0";
	rename -uid "F85056B3-7141-3AB7-61BF-D18BDA6692A7";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPrintedWallpaperSizing1";
	rename -uid "9AE75212-2845-A1EE-A133-10B4159D705A";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPrintedWallpaperSizing2";
	rename -uid "74C9855D-E746-29FD-6675-DDB0D0933702";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPrintedWallpaperSizing3";
	rename -uid "F6669F93-1C4A-4072-3BAD-F1A75E91370C";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPrintedWallpaperPigment";
	rename -uid "3C520676-404B-A8B9-DACB-1185BB35B0EE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.039546236 0.030713445 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.056128491 0.12743768 0.090841711 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.38132602 0.34670407 0.14126329 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.72305512 0.57112485 0.25818285 ;
createNode ramp -n "StockPrintedWallpaperScatter";
	rename -uid "D372C205-5A4D-0712-1CB7-2BA1CFE6F386";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode ramp -n "StockPrintedWallpaperSection";
	rename -uid "50CF62E3-404D-A7D1-BC25-F180DC4CCC9F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPrintedWallpaperStrike";
	rename -uid "49DBCC0A-8143-1C3F-87F5-3A9CB0DE76A9";
	setAttr ".bd" 0.012000000104308128;
createNode aiStandardSurface -n "StockPrintedWallpaper";
	rename -uid "F8E739DB-0345-E618-599E-858BFA61B7C0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 26 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.079999998211860657;
	setAttr ".sheen_roughness" 0.45399999618530273;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.51999998092651367;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag paper, distemper, block pigment\", \"family\": \"wall covering\", \"finish\": \"two block impressions\", \"key\": \"PrintedWallpaper\", \"name\": \"Printed wallpaper\", \"profile\": {\"chartCm\": [19.0, 26.0, 0.012], \"coat\": 0.0, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [2, 4, 0], \"palette\": [\"233831\", \"436455\", \"a69f69\", \"ddc78b\"], \"repeat\": \"paired placements\", \"roughRange\": [0.52, 0.84], \"section\": \"panel\", \"sheen\": 0.08, \"technique\": \"slip\"}, \"source\": \"Printed wallpaper\", \"structure\": \"offset trefoil and counterchange on rolled pulp\"}";
createNode shadingEngine -n "StockPrintedWallpaperSG";
	rename -uid "315CFA06-FC45-26A7-8D38-7EAC23022F79";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "37B0D932-CD43-4416-31ED-3BB6BA13E7AC";
createNode polyPlane -n "polyPlane2";
	rename -uid "DEC39068-8B44-73A6-D7BB-8BB45EC9FC89";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex5";
	rename -uid "DA434866-454C-BE7C-6FDB-FC9AA9C8FA7A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.572 0 ;
	setAttr ".rs" 1274661681;
createNode polyMoveVertex -n "polyMoveVertex6";
	rename -uid "7445628F-3A41-E28E-2D33-2CAE34B7EFD8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.23399999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 -0.57200003 13 ;
	setAttr ".rs" 1550240961;
createNode polyMoveVertex -n "polyMoveVertex7";
	rename -uid "8789FCB6-3149-6EC2-9AED-C09BCE1BE211";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.052000000000000005 0 ;
	setAttr ".pvt" -type "float3" 0 -0.234 10.833333 ;
	setAttr ".rs" 1066367314;
createNode polyMoveVertex -n "polyMoveVertex8";
	rename -uid "27716088-D642-86C7-F7E6-658485D35B11";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.13 0 ;
	setAttr ".pvt" -type "float3" 0 0.052000001 -10.833334 ;
	setAttr ".rs" 115340253;
createNode multiplyDivide -n "StockPrintedWallpaperReading";
	rename -uid "4424AC8A-1E4F-3F34-900E-C8981EBE6EBF";
	setAttr ".i1" -type "float3" 0.97000003 0.83619124 1 ;
createNode fractal -n "StockEmbossedPaperFormation";
	rename -uid "F7627765-B74E-85DC-AEC1-B29D1C41AF11";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedPaperFormationChart";
	rename -uid "18518253-4C41-91FB-2157-5FA5C0089FCD";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.93166161 0.62822354 ;
createNode fractal -n "StockEmbossedPaperStriation";
	rename -uid "AB671329-A64B-AC1F-6947-4C8DDD3B419F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedPaperStriationChart";
	rename -uid "D2471F20-3B4B-CBDF-B6AB-78AE80CC7FE7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 6 ;
	setAttr ".of" -type "float2" 1.3783026 0.92939556 ;
createNode fractal -n "StockEmbossedPaperFibreTips";
	rename -uid "0281D631-2548-67CC-DA6D-78B760054751";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedPaperFibreTipsChart";
	rename -uid "88A02E1D-9748-1CBF-38C4-B2AF3D60FB4C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 276 318 ;
	setAttr ".of" -type "float2" 1.8249437 1.2305676 ;
createNode fractal -n "StockEmbossedPaperFeltSide";
	rename -uid "843C95CA-104C-76FC-EFC7-A497C753D356";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedPaperFeltSideChart";
	rename -uid "6B4A08E7-464A-BF44-5B9C-8296EEC70052";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 188 104 ;
	setAttr ".of" -type "float2" 2.2715845 1.5317396 ;
createNode ramp -n "StockEmbossedPaperFibreEnds";
	rename -uid "46439163-4B40-02FE-0A78-A49BA764E4BC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockEmbossedPaperShortFibre";
	rename -uid "3F5009D8-AA43-AA27-2AB2-14A267D4F470";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockEmbossedPaperShortFibre0";
	rename -uid "83430A75-4D47-CE11-D1CD-B292AC41111B";
	setAttr ".i2" 0.51;
createNode multDL -n "StockEmbossedPaperShortFibre1";
	rename -uid "775E26CC-5848-86AC-395E-8B977E09082C";
	setAttr ".i2" 0.32;
createNode multDL -n "StockEmbossedPaperShortFibre2";
	rename -uid "E71BE523-A74A-C25C-D863-F3991176AC97";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockEmbossedPaperArchSpacing";
	rename -uid "641558C9-DC43-2E8B-0C93-81AE78B34B90";
	setAttr ".re" -type "float2" 3 1 ;
createNode ramp -n "StockEmbossedPaperArch";
	rename -uid "37042C69-864A-38EB-6DA3-90A801D7094F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockEmbossedPaperCrossingSpacing";
	rename -uid "AA19225F-FC42-FD9D-F57A-A2ADC58217FA";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockEmbossedPaperCrossing";
	rename -uid "34B2DDCF-9B44-6604-5C0B-A3AC7AA7CD4D";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockEmbossedPaperLattice";
	rename -uid "48A7F46A-3E40-242D-9E09-348D647D64E2";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedPaperLattice0";
	rename -uid "6DEC2C7E-5E49-A85F-D4E4-3C81808FFAB5";
	setAttr ".i2" 0.5;
createNode multDL -n "StockEmbossedPaperLattice1";
	rename -uid "68D7B6B1-7440-847C-54F5-88B50AF1E224";
	setAttr ".i2" 0.5;
createNode ramp -n "StockEmbossedPaperOgee";
	rename -uid "CB870BF0-F54A-E7B1-01F3-31B7A91260F9";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockEmbossedPaperRosetteSpacing";
	rename -uid "1FDB8082-7E4A-22B0-607A-D181720464CA";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "StockEmbossedPaperRosette";
	rename -uid "AE379494-4347-683C-D913-039C6809C6FB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[2].ep" 0.17000000178813934;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.23000000417232513;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.28999999165534973;
	setAttr ".cel[5].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[6].ep" 0.38999998569488525;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.47999998927116394;
	setAttr ".cel[7].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[8].ep" 0.50999999046325684;
	setAttr ".cel[8].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[9].ep" 0.55000001192092896;
	setAttr ".cel[9].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[10].ep" 0.69999998807907104;
	setAttr ".cel[10].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[11].ep" 0.73500001430511475;
	setAttr ".cel[11].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[12].ep" 0.99000000953674316;
	setAttr ".cel[12].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
createNode place2dTexture -n "StockEmbossedPaperHalfMoonSpacing";
	rename -uid "18E6C437-A24E-F430-FB4B-BCAB70549B27";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockEmbossedPaperHalfMoon";
	rename -uid "78C1B67C-A849-4D8E-A7CD-48A6695E7344";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockEmbossedPaperBeadSpacing";
	rename -uid "543A2E7D-B34C-1005-9F43-978476F20225";
	setAttr ".re" -type "float2" 12 16 ;
createNode ramp -n "StockEmbossedPaperBead";
	rename -uid "CC7478B8-4342-DC3D-D5AF-A4A25BF64C16";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode blendColors -n "StockEmbossedPaperBeadedBand";
	rename -uid "C07D0389-3248-EF16-E864-65B55DAED633";
createNode condition -n "StockEmbossedPaperBosses";
	rename -uid "4298B851-D841-CB37-63C7-98954C401F05";
	setAttr ".op" 2;
createNode condition -n "StockEmbossedPaperRibs";
	rename -uid "FD21D430-AD49-EEAF-0AC2-499A8EBC2CD6";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockEmbossedPaperDie";
	rename -uid "F5E7A8F6-B440-B370-0108-41983DCF2DD0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedPaperDie0";
	rename -uid "94E379EE-9D43-7D46-D39B-B1BED980B093";
	setAttr ".i2" 0.79;
createNode multDL -n "StockEmbossedPaperDie1";
	rename -uid "A5DDA9F3-A044-62A9-2164-A4A8D3A81C29";
	setAttr ".i2" 0.21;
createNode plusMinusAverage -n "StockEmbossedPaperBeads";
	rename -uid "FB5954E8-524D-0518-CEE3-DFAD86EB36BB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedPaperBeads0";
	rename -uid "97BA3E06-994E-8188-92A2-CD9884ADEABA";
	setAttr ".i2" 0.54;
createNode multDL -n "StockEmbossedPaperBeads1";
	rename -uid "01CF0F38-CB45-E093-E6A2-22AAD272F6C0";
	setAttr ".i2" 0.46;
createNode plusMinusAverage -n "StockEmbossedPaperImpression";
	rename -uid "3BA0999D-344D-3CC0-842E-86B251E60E2F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperImpression0";
	rename -uid "DB037284-9B43-A5C3-7D1A-D59F9BC55AB5";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEmbossedPaperImpression1";
	rename -uid "724AF4D1-6F4B-ED6B-7831-C5BC493ABD8A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedPaperImpression2";
	rename -uid "A18CB46D-014C-82A8-8C7C-ACBD5CF6375B";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEmbossedPaperImpression3";
	rename -uid "C750AADD-804A-033F-CC60-C3A1D1F3C5F6";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmbossedPaperContact";
	rename -uid "85AEB03E-6A44-75D8-300D-868F1C6EC6EE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperContact0";
	rename -uid "F3D5D30F-6048-B0E0-9AD1-5499387FD602";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEmbossedPaperContact1";
	rename -uid "57A1FA63-9C4D-9310-BA06-13B9D5D1401C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedPaperContact2";
	rename -uid "F3EDAA0A-754D-3407-D27E-E1B41BD4C2B9";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEmbossedPaperContact3";
	rename -uid "E2624C14-3140-E5E4-A41C-CFB741F6A732";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEmbossedPaperSizing";
	rename -uid "18B67BF4-4E4D-61AA-5F86-0A879B0741BE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperSizing0";
	rename -uid "9B402C3E-9B47-5E87-8E1D-87A4CD59355B";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEmbossedPaperSizing1";
	rename -uid "316C98F0-0049-BE01-DDA9-50863E186C6C";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEmbossedPaperSizing2";
	rename -uid "B257DE3B-DC43-2BF4-65C2-F998D974C49D";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEmbossedPaperSizing3";
	rename -uid "1592FDCA-8C4B-2E1B-7A56-F9B0D73A2FC8";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEmbossedPaperPigment";
	rename -uid "7C7A80EB-DA46-C156-DA18-D38C43B6E151";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.051269457 0.031896032 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.28314874 0.17788842 0.08021982 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.49102086 0.3712377 0.19120169 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.76052451 0.62396038 0.31854677 ;
createNode ramp -n "StockEmbossedPaperScatter";
	rename -uid "CAA916A4-5640-5B39-69A0-5BB4249ECF7A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode ramp -n "StockEmbossedPaperSection";
	rename -uid "C628C86C-6249-C27F-58EC-CA8E8F098E77";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockEmbossedPaperStrike";
	rename -uid "ADE8F687-A942-9C57-9DC4-8F882B2662AE";
	setAttr ".bd" 0.094999998807907104;
createNode aiStandardSurface -n "StockEmbossedPaper";
	rename -uid "9F6EB3AA-E044-5F9A-1AC0-9F909F0F8DAE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.090000003576278687;
	setAttr ".sheen_roughness" 0.4595000147819519;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.10000000149011612;
	setAttr ".coat_roughness" 0.51999998092651367;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag pulp, ground colour\", \"family\": \"wall covering\", \"finish\": \"moulded face\", \"key\": \"EmbossedPaper\", \"name\": \"Embossed paper\", \"profile\": {\"chartCm\": [12.0, 18.0, 0.095], \"coat\": 0.1, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [3, 4, 0], \"palette\": [\"514032\", \"917550\", \"baa479\", \"e2cf99\"], \"repeat\": \"paired placements\", \"roughRange\": [0.52, 0.81], \"section\": \"panel\", \"sheen\": 0.09, \"technique\": \"boss\"}, \"source\": \"Embossed paper\", \"structure\": \"pressed oval bosses with doubled roundels\"}";
createNode shadingEngine -n "StockEmbossedPaperSG";
	rename -uid "280940A6-4949-1FA2-8E72-3AB979FDADE3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "8A8E17B8-D345-9BBB-DB5E-919BC8FFB364";
createNode polyPlane -n "polyPlane3";
	rename -uid "2C4C9295-DF4C-5650-A576-51B27FCB632E";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex9";
	rename -uid "431F1850-BE4A-410D-F1AF-04B7F481050B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.39599999999999996 0 ;
	setAttr ".rs" 948431908;
createNode polyMoveVertex -n "polyMoveVertex10";
	rename -uid "90CAC62F-F845-5003-4825-9C9E94744A46";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.16199999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.396 9 ;
	setAttr ".rs" 1114952859;
createNode polyMoveVertex -n "polyMoveVertex11";
	rename -uid "DF8B9EFF-A242-5C6F-193D-C0AAFD674D12";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.036000000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 -0.162 7.5 ;
	setAttr ".rs" 1657771539;
createNode polyMoveVertex -n "polyMoveVertex12";
	rename -uid "D11F0F56-2942-5E0E-695E-0BAC29647813";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.09 0 ;
	setAttr ".pvt" -type "float3" 0 0.035999998 -7.5 ;
	setAttr ".rs" 140320494;
createNode multiplyDivide -n "StockEmbossedPaperReading";
	rename -uid "EBE3E1D5-C040-6769-0144-7898DC5B0546";
	setAttr ".i1" -type "float3" 0.20298682 0.77810276 1 ;
createNode fractal -n "StockLincrustaFormation";
	rename -uid "846F4320-4C48-BE30-528B-379D6816D33E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLincrustaFormationChart";
	rename -uid "F334F17B-CC4D-C3B8-A230-2580FD5CBE25";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.9599297 1.9958936 ;
createNode fractal -n "StockLincrustaStriation";
	rename -uid "694933EE-8F4A-5CC9-49D7-E7B6DB8F52FE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaStriationChart";
	rename -uid "78AC777F-FA48-9C51-8127-33A10A1DE240";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 3.4065707 2.2970657 ;
createNode fractal -n "StockLincrustaFibreTips";
	rename -uid "1AD94423-4046-93BF-3E1B-769414B09AD6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaFibreTipsChart";
	rename -uid "4ABE9022-4B45-92E7-56ED-F4B403144C0C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 3.8532116 2.5982378 ;
createNode fractal -n "StockLincrustaCrushedDust";
	rename -uid "CF5C5301-E042-085F-FA22-1C896EF75766";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaCrushedDustChart";
	rename -uid "C316C594-614F-49D9-8528-15BC855801F8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 4.2998528 2.8994095 ;
createNode ramp -n "StockLincrustaMineralEdges";
	rename -uid "B6A09322-6B49-E672-B0C9-71A3FBDABD43";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockLincrustaFines";
	rename -uid "28EFD0E2-C144-1207-1D47-3E86F8544BA8";
createNode place2dTexture -n "StockLincrustaArchSpacing";
	rename -uid "48A9BF77-8146-606D-D323-8DADDEDC9637";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockLincrustaArch";
	rename -uid "CBD8A469-8743-1D97-2B79-46B5592A4668";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockLincrustaCrossingSpacing";
	rename -uid "0983E2F7-4747-03ED-CB06-0BB00BB6E4AD";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockLincrustaCrossing";
	rename -uid "7CB236BB-4F48-A080-235C-3182EA0F592E";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockLincrustaLattice";
	rename -uid "D02050A7-274D-7F07-EBF6-F3B1CF6E8BB9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockLincrustaLattice0";
	rename -uid "CC1537E2-0F49-892E-4805-79AE75223461";
	setAttr ".i2" 0.5;
createNode multDL -n "StockLincrustaLattice1";
	rename -uid "507845E4-4044-8831-B4D5-BFAEDB98A737";
	setAttr ".i2" 0.5;
createNode ramp -n "StockLincrustaOgee";
	rename -uid "D6469A10-3D44-D992-D202-CEBCF9E61A0B";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockLincrustaCrownLSpacing";
	rename -uid "2CDEAD06-6F4A-A393-E95E-B79694449274";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.145 -0.127 ;
createNode ramp -n "StockLincrustaCrownL";
	rename -uid "8E13CB8F-B24F-8253-C468-3EB0D1F3F1F4";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockLincrustaCrownRSpacing";
	rename -uid "27F90741-3A4F-CFD3-54C4-02958ECDF457";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.145 -0.127 ;
createNode ramp -n "StockLincrustaCrownR";
	rename -uid "1621A4F7-B54C-1D13-DD0A-E6844C78BD42";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockLincrustaCrownOverlap";
	rename -uid "4AB343F5-254F-3FC0-1CCE-50A431E0089D";
	setAttr ".op" 4;
createNode ramp -n "StockLincrustaCrownEdge";
	rename -uid "D3E93146-2947-9F5B-B5C4-BAA2BCE16213";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockLincrustaLeftLSpacing";
	rename -uid "BBED0516-2243-9D5B-A58A-929422FA9060";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.192 0.082000002 ;
createNode ramp -n "StockLincrustaLeftL";
	rename -uid "70368BBF-A646-26B1-2B1C-6FB24DBD4E68";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockLincrustaLeftRSpacing";
	rename -uid "DDA32475-3F46-CAAC-5A1F-AF9B4A19CEEB";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.012 -0.108 ;
createNode ramp -n "StockLincrustaLeftR";
	rename -uid "00DB4CCF-EA42-8B68-3516-918AD7180096";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockLincrustaLeftOverlap";
	rename -uid "17D92A5E-9845-717A-B074-4593220CD9D1";
	setAttr ".op" 4;
createNode ramp -n "StockLincrustaLeftEdge";
	rename -uid "F3131168-3848-B5C8-68EB-D4AD79B15E8D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockLincrustaRightLSpacing";
	rename -uid "CA41A880-F14E-5B06-2660-5AA4DEE40DC8";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.192 0.082000002 ;
createNode ramp -n "StockLincrustaRightL";
	rename -uid "1961AB35-7146-8CF8-9476-F0B40CEDB2A6";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockLincrustaRightRSpacing";
	rename -uid "AE36D797-1E47-5224-796C-77821DF03067";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.012 -0.108 ;
createNode ramp -n "StockLincrustaRightR";
	rename -uid "8A0CC3F3-8A4A-0CE5-55B8-D58392C8A368";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockLincrustaRightOverlap";
	rename -uid "1134D8B6-FB49-46ED-D9B1-00B21059E071";
	setAttr ".op" 4;
createNode ramp -n "StockLincrustaRightEdge";
	rename -uid "361AAAC1-1B4F-3E4F-0371-D5882D92AB63";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode condition -n "StockLincrustaLeafPair";
	rename -uid "FCACA6FD-7A47-275A-62B8-188160FCC96F";
	setAttr ".op" 2;
createNode condition -n "StockLincrustaFleur";
	rename -uid "1ED12732-3443-224E-995E-FE88844941B9";
	setAttr ".op" 2;
createNode place2dTexture -n "StockLincrustaBudSpacing";
	rename -uid "FDECA18A-9440-F859-F342-2F96A8D71585";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0 0.19 ;
createNode ramp -n "StockLincrustaBud";
	rename -uid "43D86658-DE45-7C1C-8ACA-CCAEB7186F33";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode condition -n "StockLincrustaTrefoil";
	rename -uid "19687C9C-4549-0997-AA36-639C5E37BE0C";
	setAttr ".op" 2;
createNode place2dTexture -n "StockLincrustaHalfDropSpacing";
	rename -uid "09D77A0B-2C41-0776-9FF1-01838B57B46C";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockLincrustaHalfDrop";
	rename -uid "C1535CE3-FA41-69E7-FBDC-0B98BF03EAF0";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode condition -n "StockLincrustaFrame";
	rename -uid "C7FD336A-194A-6D96-F342-C6872ABEEA74";
	setAttr ".op" 2;
createNode condition -n "StockLincrustaRelief";
	rename -uid "2DBBD4AD-AA4F-CFE2-975D-61AC41F9E8A7";
	setAttr ".op" 2;
createNode place2dTexture -n "StockLincrustaStampSpacing";
	rename -uid "13A1A746-0A4D-2250-A735-C5806224E04F";
	setAttr ".re" -type "float2" 6 6 ;
createNode ramp -n "StockLincrustaStamp";
	rename -uid "2CD59819-344F-082B-5F56-B8B5CB980E07";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode blendColors -n "StockLincrustaTooling";
	rename -uid "4CBB1B07-824F-9B8C-B2C4-448779C686D5";
createNode plusMinusAverage -n "StockLincrustaGlazed";
	rename -uid "582FFA91-094B-A5C9-D3E5-2A82F1FF2215";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockLincrustaGlazed0";
	rename -uid "AC64B103-EB4E-9929-A520-98BAAB7337EE";
	setAttr ".i2" 0.48;
createNode multDL -n "StockLincrustaGlazed1";
	rename -uid "E0AA4456-634B-5D1E-61D4-B381FAA68B9D";
	setAttr ".i2" 0.31;
createNode multDL -n "StockLincrustaGlazed2";
	rename -uid "AF358EA3-7243-2669-04EF-3CB9F572A125";
	setAttr ".i2" 0.21;
createNode plusMinusAverage -n "StockLincrustaImpression";
	rename -uid "92C68065-9741-1831-0C98-609EF2F5EAF9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaImpression0";
	rename -uid "39337518-A846-229A-28B8-EC80D9F1793E";
	setAttr ".i2" 0.7;
createNode multDL -n "StockLincrustaImpression1";
	rename -uid "2E9E2A0C-A841-25F8-9829-D5A9EFA122DB";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLincrustaImpression2";
	rename -uid "D0DEC24F-5741-9399-18DE-0AA84FDD8D0C";
	setAttr ".i2" 0.1;
createNode multDL -n "StockLincrustaImpression3";
	rename -uid "ACC9496E-9949-41F7-CBF3-72B151470A44";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockLincrustaContact";
	rename -uid "DE777BAB-8442-E90A-499D-4EAAC977AB74";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaContact0";
	rename -uid "0242BCA9-6F4E-06CA-8AAF-D3A7E2A50C33";
	setAttr ".i2" 0.66;
createNode multDL -n "StockLincrustaContact1";
	rename -uid "042AD0CF-B143-DF06-2CD2-9D82F3D3B029";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLincrustaContact2";
	rename -uid "8ABB8159-1E45-CB0B-6077-339852FD1FBD";
	setAttr ".i2" 0.17;
createNode multDL -n "StockLincrustaContact3";
	rename -uid "6157AD4A-F940-02CF-D0A2-F4B9308D01C0";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockLincrustaSizing";
	rename -uid "71D22134-A747-599F-6108-CDBBAE1BF941";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaSizing0";
	rename -uid "0CDEA261-5140-B041-308F-0EA1AB03A573";
	setAttr ".i2" 0.56;
createNode multDL -n "StockLincrustaSizing1";
	rename -uid "56394DA8-7B4E-DAAC-2247-30A393FC0987";
	setAttr ".i2" 0.23;
createNode multDL -n "StockLincrustaSizing2";
	rename -uid "4B0608FD-E042-CF6D-C11D-D1B5CBA9E616";
	setAttr ".i2" 0.13;
createNode multDL -n "StockLincrustaSizing3";
	rename -uid "A7D60394-FA41-0F64-94D5-0F921F1A9622";
	setAttr ".i2" 0.08;
createNode ramp -n "StockLincrustaPigment";
	rename -uid "EA5E98A0-7D4D-51C8-1639-0FAFD714A5AA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.023153367 0.029556835 0.024157632 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.076185383 0.10461649 0.070360094 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.19806932 0.25015828 0.11443537 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.41254261 0.41254261 0.20155625 ;
createNode ramp -n "StockLincrustaScatter";
	rename -uid "7E91424A-FA40-7AE7-A82D-62B5CA3908EB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode ramp -n "StockLincrustaSection";
	rename -uid "D0BC4938-5B40-17F1-AC10-A59973F25FF3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockLincrustaStrike";
	rename -uid "14D08FCD-484C-E189-039E-0DB5C6D89357";
	setAttr ".bd" 0.31000000238418579;
createNode aiStandardSurface -n "StockLincrusta";
	rename -uid "97A10403-8C44-8793-9F7D-E7B0625BE6C9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.37000000476837158;
	setAttr ".coat_roughness" 0.33000001311302185;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"oxidised linseed binder, wood flour, backing\", \"family\": \"wall covering\", \"finish\": \"painted and glazed\", \"key\": \"Lincrusta\", \"name\": \"Lincrusta\", \"profile\": {\"chartCm\": [22.0, 22.0, 0.31], \"coat\": 0.37, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [2, 2, 0], \"palette\": [\"2a302b\", \"4e5b4b\", \"7b895f\", \"acac7c\"], \"repeat\": \"paired placements\", \"roughRange\": [0.33, 0.65], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"tudor\"}, \"source\": \"Lincrusta\", \"structure\": \"rolled relief of cruciform bosses with four leaves\"}";
createNode shadingEngine -n "StockLincrustaSG";
	rename -uid "688FBEEB-104A-5957-118C-899E73C7D64C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "3B25443C-1945-ED2B-9C9F-C8987AA87A76";
createNode polyPlane -n "polyPlane4";
	rename -uid "CDC8B53C-5E4F-1431-4516-989E8866CA21";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex13";
	rename -uid "59466E21-3844-D458-16E0-6CAA56BA9603";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.484 0 ;
	setAttr ".rs" 950918269;
createNode polyMoveVertex -n "polyMoveVertex14";
	rename -uid "12647FB2-0245-D5D1-95F9-81910E420ECD";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.19799999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.484 11 ;
	setAttr ".rs" 2098510663;
createNode polyMoveVertex -n "polyMoveVertex15";
	rename -uid "B1CF1D40-364C-DD09-455E-3686D9B4AC3B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.044 0 ;
	setAttr ".pvt" -type "float3" 0 -0.198 9.166667 ;
	setAttr ".rs" 1004434457;
createNode polyMoveVertex -n "polyMoveVertex16";
	rename -uid "87826F89-0845-949E-C8B3-F98543A97C51";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11 0 ;
	setAttr ".pvt" -type "float3" 0 0.044 -9.1666679 ;
	setAttr ".rs" 706610271;
createNode multiplyDivide -n "StockLincrustaReading";
	rename -uid "3925CBB2-8B4A-6C1A-ECF1-44B506928B14";
	setAttr ".i1" -type "float3" 0.030939225 0.64807707 1 ;
createNode fractal -n "StockPaintedFloorclothFormation";
	rename -uid "00D0CC85-284D-BC22-512A-6E914CDFDBA9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPaintedFloorclothFormationChart";
	rename -uid "2C434360-8047-8409-CDB8-32A1EE2ABFEB";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.1899194 0.80236787 ;
createNode fractal -n "StockPaintedFloorclothStriation";
	rename -uid "9DA84FF6-9446-DA9E-133C-F8A6FB761C10";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPaintedFloorclothStriationChart";
	rename -uid "124B1085-CC41-A3D5-05A1-93A3123E3185";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 1.6365603 1.1035398 ;
createNode fractal -n "StockPaintedFloorclothFibreTips";
	rename -uid "BAB02464-5840-0422-2F84-EDA03DA8FA8F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPaintedFloorclothFibreTipsChart";
	rename -uid "6EBB7555-5F40-29E2-82E2-5181A361D180";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 2.0832014 1.4047118 ;
createNode place2dTexture -n "StockPaintedFloorclothLoomEndSpacing";
	rename -uid "61C47224-C444-6E17-941A-AAA60E7FEBD4";
	setAttr ".re" -type "float2" 318 1 ;
createNode ramp -n "StockPaintedFloorclothLoomEnd";
	rename -uid "B2BD8452-D74D-CC37-62CC-F4BDD54BE276";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPaintedFloorclothLoomPickSpacing";
	rename -uid "9082515C-5749-2FA5-3502-54A9E8B50621";
	setAttr ".re" -type "float2" 1 318 ;
createNode ramp -n "StockPaintedFloorclothLoomPick";
	rename -uid "16C7204F-DB47-6710-52DC-DD8AF995A21E";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift0Spacing";
	rename -uid "06E3F6B5-F147-C32B-F855-529567ACF25C";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift0";
	rename -uid "15BEA53E-0C4A-C6E8-C28D-9A9886B51DE5";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift1Spacing";
	rename -uid "6B560BC6-1E4B-63B6-5E2E-3BB3AF4FF36D";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift1";
	rename -uid "AA4B1820-464C-9A62-A739-189FFB0A940F";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift2Spacing";
	rename -uid "62604766-E74D-2703-6B51-43AAC8453BC9";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift2";
	rename -uid "A3CA939C-0F45-6773-BF15-498C0E401B05";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift3Spacing";
	rename -uid "76B5F659-9C46-83DA-3DE1-348F4921F133";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift3";
	rename -uid "AC72AC7D-6A49-FCF4-65D8-01BE966F9FD7";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillShuttleSpacing";
	rename -uid "74C3F0F3-024D-61EA-17A4-F5A202DAFAE3";
	setAttr ".re" -type "float2" 1 80 ;
createNode ramp -n "StockPaintedFloorclothTwillShuttle";
	rename -uid "8D116509-9945-AAA6-203B-9AA311AAACC2";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockPaintedFloorclothFloat";
	rename -uid "40939054-274B-A16A-2CE8-FD9341EF4F65";
createNode plusMinusAverage -n "StockPaintedFloorclothThread";
	rename -uid "D3456050-BF43-7E6E-7259-3F956D3341B1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothThread0";
	rename -uid "7BC7FBF7-0D44-4A3D-B6A1-53A920679195";
	setAttr ".i2" 0.65;
createNode multDL -n "StockPaintedFloorclothThread1";
	rename -uid "0B4D612D-9444-0F36-7321-3CACD0840BFD";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockPaintedFloorclothEastSpacing";
	rename -uid "A5F4E994-A946-3CA0-1D8B-C495E0D38408";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockPaintedFloorclothEast";
	rename -uid "8ECD7396-9946-2C20-D796-E2945ED0F52B";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.125;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[3].ep" 0.375;
	setAttr ".cel[3].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[5].ep" 0.625;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[6].ep" 0.75;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[7].ep" 0.875;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.94 0.94 0.94 ;
createNode place2dTexture -n "StockPaintedFloorclothSouthSpacing";
	rename -uid "E6022532-5547-2F59-FE2C-D5A67587C2D5";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockPaintedFloorclothSouth";
	rename -uid "DCBA1C00-EA4E-ABD5-9FED-E7B1A7DA6B10";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.125;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[3].ep" 0.375;
	setAttr ".cel[3].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[5].ep" 0.625;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[6].ep" 0.75;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[7].ep" 0.875;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.94 0.94 0.94 ;
createNode plusMinusAverage -n "StockPaintedFloorclothDiagonal";
	rename -uid "30CAA3E2-174F-E922-A3A6-FCA4ADB931AB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothDiagonal0";
	rename -uid "60733E3E-7C45-A049-B33C-43839089FCDC";
	setAttr ".i2" 0.694;
createNode multDL -n "StockPaintedFloorclothDiagonal1";
	rename -uid "638AA9E0-784D-1C6C-4929-C28FBD27CC4B";
	setAttr ".i2" 0.694;
createNode condition -n "StockPaintedFloorclothSquare";
	rename -uid "8E8021F7-0C45-197A-0B8B-85A13F936C91";
	setAttr ".op" 2;
createNode condition -n "StockPaintedFloorclothPolygon";
	rename -uid "8F335A4C-8640-7016-3AEA-DAAB3C578E8E";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockPaintedFloorclothRadius";
	rename -uid "B95C0CE6-3B4C-5C28-6746-76BA14C7CF5E";
createNode multDL -n "StockPaintedFloorclothRadius0";
	rename -uid "DF796277-0941-41B3-63D1-4D95173D9E2E";
	setAttr ".i2" 0.742;
createNode ramp -n "StockPaintedFloorclothBorder";
	rename -uid "3B5EEFFC-8A43-EF15-0F81-E3A395364538";
	setAttr ".in" 2;
	setAttr -s 17 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[1].ep" 0.13500000536441803;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.18199999630451202;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.36500000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.39800000190734863;
	setAttr ".cel[5].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[6].ep" 0.42100000381469727;
	setAttr ".cel[6].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[7].ep" 0.46500000357627869;
	setAttr ".cel[7].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[8].ep" 0.53100001811981201;
	setAttr ".cel[8].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[9].ep" 0.56000000238418579;
	setAttr ".cel[9].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[10].ep" 0.60600000619888306;
	setAttr ".cel[10].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[11].ep" 0.62300002574920654;
	setAttr ".cel[11].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[12].ep" 0.67000001668930054;
	setAttr ".cel[12].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[13].ep" 0.69800001382827759;
	setAttr ".cel[13].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[14].ep" 0.77100002765655518;
	setAttr ".cel[14].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[15].ep" 0.80000001192092896;
	setAttr ".cel[15].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[16].ep" 0.99000000953674316;
	setAttr ".cel[16].ec" -type "float3" 0.22 0.22 0.22 ;
createNode place2dTexture -n "StockPaintedFloorclothCornerPinSpacing";
	rename -uid "CC6A7285-6249-8B70-08E3-049B954C8F5D";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockPaintedFloorclothCornerPin";
	rename -uid "DFD42061-1549-3C0E-A6D0-B7827F9B05F1";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockPaintedFloorclothPaint";
	rename -uid "214A2C2D-2C4F-69C5-799B-C5BA9A4F142B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothPaint0";
	rename -uid "0B62E6C7-3348-A5BE-8DA7-E297E3DC3DDB";
	setAttr ".i2" 0.82;
createNode multDL -n "StockPaintedFloorclothPaint1";
	rename -uid "F3F77692-3A4A-07D9-A746-539344CA1AB2";
	setAttr ".i2" 0.18;
createNode plusMinusAverage -n "StockPaintedFloorclothCanvas";
	rename -uid "3D948A02-3843-F0C7-8525-E2A80A190B0C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothCanvas0";
	rename -uid "88A37F50-2549-DCF7-DD96-5B930697F117";
	setAttr ".i2" 0.71;
createNode multDL -n "StockPaintedFloorclothCanvas1";
	rename -uid "35C12696-B240-AAEF-4E49-B1AB8BB46A3B";
	setAttr ".i2" 0.29;
createNode plusMinusAverage -n "StockPaintedFloorclothImpression";
	rename -uid "EFF85AAE-7740-845C-EC48-699997338564";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothImpression0";
	rename -uid "100DAADB-7B4C-E305-09B9-C4B50C5FF1A6";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPaintedFloorclothImpression1";
	rename -uid "7CE21F8C-CC4F-1805-7029-FF86EAC012C6";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPaintedFloorclothImpression2";
	rename -uid "C8F6F2C6-D541-5EFB-F2CF-55B789895E51";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPaintedFloorclothImpression3";
	rename -uid "8F6ED11E-F740-4019-9E01-E19EF4658AF4";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPaintedFloorclothContact";
	rename -uid "D0BDE2CF-3D46-05E9-8EB4-118E0BFDF5CC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothContact0";
	rename -uid "3E33E321-3847-C6C4-6538-D3869732AD6E";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPaintedFloorclothContact1";
	rename -uid "C28D179A-984A-335E-C1C1-B4BB6DE641C1";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPaintedFloorclothContact2";
	rename -uid "E0C72D05-F741-78F9-CF2F-0F918BD837A3";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPaintedFloorclothContact3";
	rename -uid "5EC6E228-6D4C-3880-4F9D-60BA2B4F5337";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPaintedFloorclothSizing";
	rename -uid "AB4D4104-3D4A-850E-17E5-DEA5BC6B08CF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothSizing0";
	rename -uid "FD8759DD-EC45-2C96-4027-BE97EFC52998";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPaintedFloorclothSizing1";
	rename -uid "BF36B4BB-C142-9407-2903-7899ADDC0F6B";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPaintedFloorclothSizing2";
	rename -uid "75AE6A3E-2E4A-B5A0-7B4E-4C868877FE6F";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPaintedFloorclothSizing3";
	rename -uid "FD41EB87-FF46-12FC-2D43-8A981CF81668";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPaintedFloorclothPigment";
	rename -uid "1C4A104E-034F-C206-8D52-48B85C363D68";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.012983033 0.010329823 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.042311411 0.020288562 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.43415365 0.18447499 0.08021982 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65140563 0.47932017 0.22696587 ;
createNode ramp -n "StockPaintedFloorclothScatter";
	rename -uid "E874B690-3446-B023-4533-C8A83017E5E9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
createNode ramp -n "StockPaintedFloorclothSection";
	rename -uid "F5227DE1-AD4C-1E23-2A31-9D9345F017A9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPaintedFloorclothStrike";
	rename -uid "061BB20C-A449-A11E-2C36-EBA3D5CC05EC";
	setAttr ".bd" 0.032999999821186066;
createNode aiStandardSurface -n "StockPaintedFloorcloth";
	rename -uid "140E7C1D-A844-B8C0-ED99-28BC05CB43F7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 24 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.43999999761581421;
	setAttr ".coat_roughness" 0.25999999046325684;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"hemp canvas, oil ground, coloured blocks\", \"family\": \"floor covering\", \"finish\": \"burnished oil colour\", \"key\": \"PaintedFloorcloth\", \"name\": \"Painted floorcloth\", \"profile\": {\"chartCm\": [24.0, 24.0, 0.033], \"coat\": 0.44, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [2, 2, 0], \"palette\": [\"231e1a\", \"623a27\", \"b07750\", \"d3b883\"], \"repeat\": \"paired placements\", \"roughRange\": [0.26, 0.59], \"section\": \"floor\", \"sheen\": 0.04, \"technique\": \"octagon\"}, \"source\": \"Painted floorcloth\", \"structure\": \"printed octagon over flattened warp and filling\"}";
createNode shadingEngine -n "StockPaintedFloorclothSG";
	rename -uid "58468581-9745-EDA0-85A0-B8A15509BA85";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "A1E8128D-794C-93C9-96C6-E58D1450EC1D";
createNode polyPlane -n "polyPlane5";
	rename -uid "72892C41-3E49-FB1E-FE62-77B89228574A";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex17";
	rename -uid "5C9F6151-6742-6D32-3E58-7F8C63CEC21E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.048 0 ;
	setAttr ".rs" 957660206;
createNode polyMoveVertex -n "polyMoveVertex18";
	rename -uid "03E64FEB-EF43-E9C4-2922-87BD9E63CE81";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.048 0 ;
	setAttr ".pvt" -type "float3" 0 -0.048 12 ;
	setAttr ".rs" 1596137261;
createNode multiplyDivide -n "StockPaintedFloorclothReading";
	rename -uid "B4EF854C-5847-538F-A3D7-08A07F6315FB";
	setAttr ".i1" -type "float3" 0.052869961 0.55651927 1 ;
createNode fractal -n "StockKamptuliconFormation";
	rename -uid "2484D6B0-724B-DABC-EFC6-2CA31AB4A64E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockKamptuliconFormationChart";
	rename -uid "D716D7F0-E645-7B2E-45B5-6FAB5BF1945E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.5804554 1.065708 ;
createNode fractal -n "StockKamptuliconStriation";
	rename -uid "DA468AB6-CB4A-07E9-355C-9787AA534318";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconStriationChart";
	rename -uid "0CE8D59A-974C-60B2-D246-F990903FEE3B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 16 ;
	setAttr ".of" -type "float2" 2.0270965 1.3668801 ;
createNode fractal -n "StockKamptuliconFibreTips";
	rename -uid "6A7F7D15-6946-337C-8131-EF8811EC5BCC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconFibreTipsChart";
	rename -uid "DB9F559B-584D-A4F9-C241-5194E9DAE276";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 136 176 ;
	setAttr ".of" -type "float2" 2.4737375 1.6680521 ;
createNode fractal -n "StockKamptuliconCrushedDust";
	rename -uid "AC31F51A-FB45-637D-63CE-8FABD6A96B6F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconCrushedDustChart";
	rename -uid "53986EFF-044B-9129-54D4-5089D2E4032A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 44 72 ;
	setAttr ".of" -type "float2" 2.9203784 1.9692241 ;
createNode ramp -n "StockKamptuliconMineralEdges";
	rename -uid "48F3A8BF-CD4D-157B-6185-1195578B77BC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockKamptuliconFines";
	rename -uid "0CC02BAF-B049-919B-539D-37AECD40D069";
createNode ramp -n "StockKamptuliconRubber";
	rename -uid "193578EE-014D-5121-EBED-2EBE4898948D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[3].ep" 0.55000001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
createNode fractal -n "StockKamptuliconPressedCork";
	rename -uid "04798186-C142-BE69-F762-55BF4E4F173B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconPressedCorkChart";
	rename -uid "9745462E-FF43-F7AC-C2E0-0ABA2041C681";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 8 ;
	setAttr ".of" -type "float2" 3.3670194 2.270396 ;
createNode ramp -n "StockKamptuliconCorkCut";
	rename -uid "54A8D8D5-7147-C5B8-5379-51930E85F328";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockKamptuliconBlend";
	rename -uid "A4374934-544D-7115-3A94-FCB72467018F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockKamptuliconBlend0";
	rename -uid "E5E790DE-7244-200F-E7BA-6A9484E62F92";
	setAttr ".i2" 0.47;
createNode multDL -n "StockKamptuliconBlend1";
	rename -uid "6292769A-594F-3441-557F-B091B81B981B";
	setAttr ".i2" 0.53;
createNode blendColors -n "StockKamptuliconRolledMix";
	rename -uid "35E1C9CF-864B-804B-C5D8-C4A9F0AD131C";
createNode plusMinusAverage -n "StockKamptuliconImpression";
	rename -uid "6780170F-254E-67CB-30B6-7081E6766966";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconImpression0";
	rename -uid "FCF3A4AC-6D42-42CC-D61B-B6BD7BF7D509";
	setAttr ".i2" 0.7;
createNode multDL -n "StockKamptuliconImpression1";
	rename -uid "06C660AE-F74F-FAAE-DC18-378899BC0C11";
	setAttr ".i2" 0.14;
createNode multDL -n "StockKamptuliconImpression2";
	rename -uid "D8843205-B843-E733-64A4-8C8F7FC60490";
	setAttr ".i2" 0.1;
createNode multDL -n "StockKamptuliconImpression3";
	rename -uid "EC3EE5EA-CA45-2707-C9CC-05A3B8B77E07";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockKamptuliconContact";
	rename -uid "69E6ECD2-1B44-4856-97C2-A582B500F5ED";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconContact0";
	rename -uid "4A667EC8-3646-67C3-7254-20B960485348";
	setAttr ".i2" 0.66;
createNode multDL -n "StockKamptuliconContact1";
	rename -uid "AF522160-B345-DB7A-CEB1-40B589E339F2";
	setAttr ".i2" 0.14;
createNode multDL -n "StockKamptuliconContact2";
	rename -uid "CFB6EE52-C249-806E-1AB3-D79579E7F104";
	setAttr ".i2" 0.17;
createNode multDL -n "StockKamptuliconContact3";
	rename -uid "9C9ACE31-0F40-B265-D089-C08ABAB243AD";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockKamptuliconSizing";
	rename -uid "5F46F785-9644-58A9-98A6-72804F3103E2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconSizing0";
	rename -uid "FD457E35-3F4F-B469-0182-418650513BA7";
	setAttr ".i2" 0.56;
createNode multDL -n "StockKamptuliconSizing1";
	rename -uid "40DB2DA3-1247-2B97-0BC4-44B3D80A0719";
	setAttr ".i2" 0.23;
createNode multDL -n "StockKamptuliconSizing2";
	rename -uid "0DB3EC6A-5E48-6263-F4DD-558F64F39C76";
	setAttr ".i2" 0.13;
createNode multDL -n "StockKamptuliconSizing3";
	rename -uid "73454F76-4849-B2AA-9B8C-9587E695F9A0";
	setAttr ".i2" 0.08;
createNode ramp -n "StockKamptuliconPigment";
	rename -uid "1728246D-0E41-F98E-FE5D-F382A0ADAD0F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.011612245 0.0080231931 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.08021982 0.048171826 0.029556835 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.23455058 0.13843161 0.064803265 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.43965718 0.27889428 0.14412847 ;
createNode ramp -n "StockKamptuliconScatter";
	rename -uid "A2A0A0A0-AD43-EF29-AC9F-39BAE845A253";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
createNode ramp -n "StockKamptuliconSection";
	rename -uid "0A80DE46-364E-FAC6-1E48-5BBBF1A4AB69";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockKamptuliconStrike";
	rename -uid "D90A3D69-A040-FE5D-3FCE-42AB95965947";
	setAttr ".bd" 0.056000001728534698;
createNode aiStandardSurface -n "StockKamptulicon";
	rename -uid "C12A4D4C-9E49-539C-0B27-BAA92364CBFD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.4699999988079071;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"crumb cork and caoutchouc\", \"family\": \"floor covering\", \"finish\": \"rolled and cut\", \"key\": \"Kamptulicon\", \"name\": \"Kamptulicon\", \"profile\": {\"chartCm\": [8.0, 8.0, 0.056], \"coat\": 0.08, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [7, 10, 0], \"palette\": [\"211c16\", \"503e30\", \"856848\", \"b1906a\"], \"repeat\": \"paired placements\", \"roughRange\": [0.47, 0.79], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"crumb\"}, \"source\": \"Kamptulicon\", \"structure\": \"irregular cut cork islands compressed in resilient binder\"}";
createNode shadingEngine -n "StockKamptuliconSG";
	rename -uid "0EAE5145-964F-044C-9744-66AE8A509471";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "5515318B-3643-365B-5AAF-179F45AEA34B";
createNode polyPlane -n "polyPlane6";
	rename -uid "57DCC88A-6944-22B5-1AE3-00A5C0F9C8AE";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex19";
	rename -uid "512E133A-F242-7C0C-2F01-74A719734B2D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.016 0 ;
	setAttr ".rs" 440932678;
createNode polyMoveVertex -n "polyMoveVertex20";
	rename -uid "E7D511F0-7C42-C50A-055C-5BA10717BACD";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.016 0 ;
	setAttr ".pvt" -type "float3" 0 -0.016000001 4 ;
	setAttr ".rs" 368002286;
createNode multiplyDivide -n "StockKamptuliconReading";
	rename -uid "D96F21E1-5149-6DB4-79E2-13BD2E780BC4";
	setAttr ".i1" -type "float3" 0.62898338 0.79000002 1 ;
createNode fractal -n "StockLinoleumFormation";
	rename -uid "D3907E2B-1E43-D6A6-1361-27BC901713FE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLinoleumFormationChart";
	rename -uid "C1465638-7944-FF2D-8730-13BABE153288";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.1080327 0.74715137 ;
createNode fractal -n "StockLinoleumStriation";
	rename -uid "87E59EB6-1745-2946-77FE-4F93F2AAF9A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumStriationChart";
	rename -uid "0E0D16BC-734A-89F3-1E23-DDBF88DC5DC7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 20 ;
	setAttr ".of" -type "float2" 1.5546738 1.0483234 ;
createNode fractal -n "StockLinoleumFibreTips";
	rename -uid "AE9F5554-244D-CFEE-6513-D0AC2C31F348";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumFibreTipsChart";
	rename -uid "60199EE4-0F41-0BCF-0DBD-18B2B621527C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 188 198 ;
	setAttr ".of" -type "float2" 2.0013146 1.3494954 ;
createNode fractal -n "StockLinoleumCrushedDust";
	rename -uid "786CDE2B-344C-9BA9-5145-5185F56F8BA5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumCrushedDustChart";
	rename -uid "75E15A56-3441-560E-A65D-84BE52D0D94A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 62 82 ;
	setAttr ".of" -type "float2" 2.4479558 1.6506674 ;
createNode ramp -n "StockLinoleumMineralEdges";
	rename -uid "5C756552-AD43-F5D5-3C53-EB98BCA909CA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockLinoleumFines";
	rename -uid "253A6519-F047-4F44-3930-0EAC049CA614";
createNode fractal -n "StockLinoleumCalender";
	rename -uid "B3FFB220-5742-AC82-6756-75BB270B9E17";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLinoleumCalenderChart";
	rename -uid "A52E5B71-754E-507E-629B-70808791CABB";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 34 ;
	setAttr ".of" -type "float2" 2.8945968 1.9518393 ;
createNode ramp -n "StockLinoleumGranulate";
	rename -uid "62AC281B-544F-00E4-500F-DFB41A50B274";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
createNode blendColors -n "StockLinoleumMarbling";
	rename -uid "FCFAAFDC-A240-50AC-FD87-69A8749C1822";
createNode plusMinusAverage -n "StockLinoleumDrawn";
	rename -uid "E0BA61C9-9944-A48A-4541-0595AB8C0F7E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockLinoleumDrawn0";
	rename -uid "8C52122B-D746-573E-21F8-D1A27ACDDE93";
	setAttr ".i2" 0.42;
createNode multDL -n "StockLinoleumDrawn1";
	rename -uid "27314252-EE4E-AA59-7264-81A95B48BCED";
	setAttr ".i2" 0.58;
createNode plusMinusAverage -n "StockLinoleumImpression";
	rename -uid "18FAC20C-3946-84BF-1E59-08BB108966F3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumImpression0";
	rename -uid "9D956CB1-CF49-2C69-33BB-2F9B7CA30581";
	setAttr ".i2" 0.7;
createNode multDL -n "StockLinoleumImpression1";
	rename -uid "B78C7B17-444D-342A-D560-CE8FCAD2EE7D";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLinoleumImpression2";
	rename -uid "F6F521ED-3245-09E4-DEDF-DD99111B33D5";
	setAttr ".i2" 0.1;
createNode multDL -n "StockLinoleumImpression3";
	rename -uid "24330F23-BA46-9046-D77E-F4A757A8B050";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockLinoleumContact";
	rename -uid "7642C3F8-944C-34B3-C49B-8F8073F7C8BB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumContact0";
	rename -uid "C79F6AD3-9846-E309-D95A-1DA06195044D";
	setAttr ".i2" 0.66;
createNode multDL -n "StockLinoleumContact1";
	rename -uid "DE4F7515-4B4F-4DD9-B4DC-36962C4CD995";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLinoleumContact2";
	rename -uid "09CE23E8-3A4C-46F9-722B-45BD6843FF3B";
	setAttr ".i2" 0.17;
createNode multDL -n "StockLinoleumContact3";
	rename -uid "45E88318-B54E-030F-35B0-C29DBC9E0232";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockLinoleumSizing";
	rename -uid "99BB2F7D-5947-2A9D-0693-DCAEAE017469";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumSizing0";
	rename -uid "5D232579-3042-CD00-AFC9-41AFF02C086C";
	setAttr ".i2" 0.56;
createNode multDL -n "StockLinoleumSizing1";
	rename -uid "23C57EF2-E84E-F7DA-C993-9CAE7B81BB8C";
	setAttr ".i2" 0.23;
createNode multDL -n "StockLinoleumSizing2";
	rename -uid "F649350E-0240-6471-859C-109DE877015B";
	setAttr ".i2" 0.13;
createNode multDL -n "StockLinoleumSizing3";
	rename -uid "1FE1BDC7-5040-2741-4282-57BD48969DF4";
	setAttr ".i2" 0.08;
createNode ramp -n "StockLinoleumPigment";
	rename -uid "8DCDD8F9-F849-EE5B-7CA3-7A9F98D38E90";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.045186203 0.015208514 0.0097212177 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.16513219 0.042311411 0.026241222 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.31854677 0.070360094 0.031896032 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.56471151 0.24620132 0.082282707 ;
createNode ramp -n "StockLinoleumScatter";
	rename -uid "CC1650F5-CD40-B6F4-AF64-C99D9AFEE0F0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
createNode ramp -n "StockLinoleumSection";
	rename -uid "21782645-F64C-60F7-B553-A2BE7E7CB98D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockLinoleumStrike";
	rename -uid "55678E08-4F48-CFDC-BCE4-96906AA4CB65";
	setAttr ".bd" 0.028999999165534973;
createNode aiStandardSurface -n "StockLinoleum";
	rename -uid "6AA85108-2A43-574D-EEB9-18B310925ACD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.25999999046325684;
	setAttr ".coat_roughness" 0.31000000238418579;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"oxidised linseed cement, cork dust, hessian\", \"family\": \"floor covering\", \"finish\": \"calendered face\", \"key\": \"Linoleum\", \"name\": \"Linoleum\", \"profile\": {\"chartCm\": [11.0, 9.0, 0.029], \"coat\": 0.26, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [4, 13, 0], \"palette\": [\"3c2119\", \"713a2d\", \"994b32\", \"c68851\"], \"repeat\": \"paired placements\", \"roughRange\": [0.31, 0.61], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"streak\"}, \"source\": \"Linoleum\", \"structure\": \"layered and drawn cork granules with press lines\"}";
createNode shadingEngine -n "StockLinoleumSG";
	rename -uid "58542537-524F-25C4-F667-4F85671543A1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "6AF0195D-094D-0CDB-5514-55BC81CA8ABA";
createNode polyPlane -n "polyPlane7";
	rename -uid "873AF4FB-4940-BD02-E0FA-20ACFBEA2550";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex21";
	rename -uid "1A839EE9-D247-1A95-55CD-29ABA9B4DD39";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.018000000000000002 0 ;
	setAttr ".rs" 799947959;
createNode polyMoveVertex -n "polyMoveVertex22";
	rename -uid "D49DABC3-AA4B-5733-6BA2-F588C3A4B85D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.018000000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 -0.017999999 4.5 ;
	setAttr ".rs" 2018011892;
createNode multiplyDivide -n "StockLinoleumReading";
	rename -uid "E991E4C9-8C46-A05C-F01F-0FAD0E935C94";
	setAttr ".i1" -type "float3" 0.27696675 0.45838216 1 ;
createNode fractal -n "StockPulpReliefCeilingPaperFormation";
	rename -uid "F6FF7CAD-344D-81D7-AF0C-858188347FB4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFormationChart";
	rename -uid "81926586-D641-A1C1-CBEF-378274FD2DC1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 5.945641 4.009172 ;
createNode fractal -n "StockPulpReliefCeilingPaperStriation";
	rename -uid "292373E1-1644-2F7B-D0E4-D68790D8490B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPulpReliefCeilingPaperStriationChart";
	rename -uid "DE9B244B-AE4D-56BA-1A7B-6380A9BEAFD6";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 6.392282 4.3103442 ;
createNode fractal -n "StockPulpReliefCeilingPaperFibreTips";
	rename -uid "E9901626-2745-FACF-3C3A-8089C3665660";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFibreTipsChart";
	rename -uid "C4E51BB9-B545-8C64-B176-97A310BC35A0";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 6.838923 4.611516 ;
createNode fractal -n "StockPulpReliefCeilingPaperFeltSide";
	rename -uid "F541C253-164A-4779-6B5D-53B63B6E78A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFeltSideChart";
	rename -uid "2EA93356-664E-E992-599C-8DA10E18C4FC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 7.2855639 4.9126878 ;
createNode ramp -n "StockPulpReliefCeilingPaperFibreEnds";
	rename -uid "D22F60C3-D243-D1B0-F2B2-BFAB9348F5A6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperShortFibre";
	rename -uid "4DA94E72-9346-690F-2B23-0C831D3B8F85";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre0";
	rename -uid "F8F42B24-AD40-AE17-B2DE-1F943E911A16";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre1";
	rename -uid "666749E3-7F4C-ECE7-8405-EAB92298249F";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre2";
	rename -uid "8296715B-9E4C-7229-546F-57B7EACA6B79";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPulpReliefCeilingPaperArchSpacing";
	rename -uid "D30B3CD7-9140-4224-3252-AC8AC9DC7450";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockPulpReliefCeilingPaperArch";
	rename -uid "7621971B-7D43-9148-50DE-938631C595D4";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperCrossingSpacing";
	rename -uid "C402D4DB-2748-4DBB-2A98-CAA887F82371";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperCrossing";
	rename -uid "6F9C3032-9042-CE8F-EACB-3393E6DE6EA5";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperLattice";
	rename -uid "D525B543-7447-D594-48BC-D5BD22A977A3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperLattice0";
	rename -uid "38DD2E7B-5145-E848-E2C2-A7A2E1D21B02";
	setAttr ".i2" 0.5;
createNode multDL -n "StockPulpReliefCeilingPaperLattice1";
	rename -uid "98183FD2-E444-8EB0-C522-97825EF3A378";
	setAttr ".i2" 0.5;
createNode ramp -n "StockPulpReliefCeilingPaperOgee";
	rename -uid "CFCDE60D-1846-6351-291D-6086A6CD535D";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperRosetteSpacing";
	rename -uid "8E65A300-FC44-9EA6-9B1D-4693FDE0254A";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperRosette";
	rename -uid "CD9BEE0D-8A42-8629-471C-BFB274E4B3B0";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[2].ep" 0.17000000178813934;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[3].ep" 0.20000000298023224;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.23000000417232513;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.28999999165534973;
	setAttr ".cel[5].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[6].ep" 0.38999998569488525;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.47999998927116394;
	setAttr ".cel[7].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[8].ep" 0.50999999046325684;
	setAttr ".cel[8].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[9].ep" 0.55000001192092896;
	setAttr ".cel[9].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[10].ep" 0.69999998807907104;
	setAttr ".cel[10].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[11].ep" 0.73500001430511475;
	setAttr ".cel[11].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[12].ep" 0.99000000953674316;
	setAttr ".cel[12].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperHalfMoonSpacing";
	rename -uid "4DE8E116-F847-BC7F-9A91-5F80208C098A";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockPulpReliefCeilingPaperHalfMoon";
	rename -uid "303F1BA5-684A-4549-3235-0D91F81BAC4E";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperBeadSpacing";
	rename -uid "D2946DDE-A74E-68A3-62E8-ADB42334239E";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockPulpReliefCeilingPaperBead";
	rename -uid "BE40DA83-A243-C95D-86E3-47905C3DB819";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode blendColors -n "StockPulpReliefCeilingPaperBeadedBand";
	rename -uid "008B7895-4E44-E01F-1AD4-B7B1C478AF70";
createNode condition -n "StockPulpReliefCeilingPaperBosses";
	rename -uid "EDB86268-8448-5E6C-9D0A-7E9D31DF09B8";
	setAttr ".op" 2;
createNode condition -n "StockPulpReliefCeilingPaperRibs";
	rename -uid "03C126CA-274A-6185-D4F5-23B918A888B5";
	setAttr ".op" 2;
createNode place2dTexture -n "StockPulpReliefCeilingPaperTabletSpacing";
	rename -uid "5EFE2461-AF4B-707C-953E-EEBB508282BF";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperTablet";
	rename -uid "E4E7D830-BE4A-A63B-4020-219DE2E160F5";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.63999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode blendColors -n "StockPulpReliefCeilingPaperCoffering";
	rename -uid "EF0B81F2-0B49-3692-9685-209805627807";
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperWhitewash";
	rename -uid "BA7F250B-5640-5046-F805-2285260BF091";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperWhitewash0";
	rename -uid "14D028A4-3E42-A55A-A723-9985A95A4A1A";
	setAttr ".i2" 0.48;
createNode multDL -n "StockPulpReliefCeilingPaperWhitewash1";
	rename -uid "8015B171-9E4A-FA17-E66B-48B536D91236";
	setAttr ".i2" 0.52;
createNode condition -n "StockPulpReliefCeilingPaperCrown";
	rename -uid "F47D6E50-844A-79D2-EC64-DAA5D6DC7D0E";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperImpression";
	rename -uid "41CF1681-674B-00BA-3EF0-5EA468293C81";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperImpression0";
	rename -uid "5F76A1E4-1848-124F-E96F-3BB9D6E83069";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPulpReliefCeilingPaperImpression1";
	rename -uid "96FE543E-B348-F2F8-FE10-0998D69BEF77";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPulpReliefCeilingPaperImpression2";
	rename -uid "66014EF9-FD47-CC8D-2546-359625EE15DB";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPulpReliefCeilingPaperImpression3";
	rename -uid "62DCEE0A-7340-2103-CFED-53AA1EC50524";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperContact";
	rename -uid "8775DEBC-1945-33A8-FDF6-8A8CF066246E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperContact0";
	rename -uid "62CFCA09-8346-5165-0D3E-29B6A48A5142";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPulpReliefCeilingPaperContact1";
	rename -uid "694DE4FA-084E-CFBE-155C-89B69F9AE021";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPulpReliefCeilingPaperContact2";
	rename -uid "79012AFE-AE46-103E-875A-958174E9A36F";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPulpReliefCeilingPaperContact3";
	rename -uid "E3794E47-2446-BD84-88ED-B0802EE14752";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperSizing";
	rename -uid "9BEF2040-C64F-0C87-5822-39B88A4138DF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperSizing0";
	rename -uid "933ECE55-CE41-11A1-3CE3-E1B29A7B7A4E";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPulpReliefCeilingPaperSizing1";
	rename -uid "7963D052-2F4C-1658-175C-8CAEA556189F";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPulpReliefCeilingPaperSizing2";
	rename -uid "A6526BE1-6E45-2B86-5E82-678B80C2ED78";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPulpReliefCeilingPaperSizing3";
	rename -uid "DB1DCEB5-0A48-F3EE-AC6C-BC962E09AC0D";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPulpReliefCeilingPaperPigment";
	rename -uid "E4FE0964-4E41-B219-5907-94BB21EE4284";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.17144111 0.13843161 0.093058966 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.38642943 0.33716363 0.25015828 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.65837485 0.59061885 0.47353148 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.838799 0.78353781 0.63759685 ;
createNode ramp -n "StockPulpReliefCeilingPaperScatter";
	rename -uid "B96AE12B-0143-7C79-13F2-0C91BA2CE649";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
createNode ramp -n "StockPulpReliefCeilingPaperSection";
	rename -uid "E66E735B-8241-C11E-9171-7485E2E842D8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPulpReliefCeilingPaperStrike";
	rename -uid "EDED4EE1-6D42-C3EA-3242-4D9277331575";
	setAttr ".bd" 0.14499999582767487;
createNode aiStandardSurface -n "StockPulpReliefCeilingPaper";
	rename -uid "93E64498-6946-0AEB-19D1-82A1669D15C7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.67000001668930054;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton pulp, chalk and size\", \"family\": \"wall covering\", \"finish\": \"distemper white\", \"key\": \"PulpReliefCeilingPaper\", \"name\": \"Pulp relief ceiling paper\", \"profile\": {\"chartCm\": [16.0, 16.0, 0.145], \"coat\": 0.02, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [2, 2, 0], \"palette\": [\"736856\", \"a79d89\", \"d4cab7\", \"ece5d1\"], \"repeat\": \"paired placements\", \"roughRange\": [0.67, 0.93], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"star\"}, \"source\": \"\", \"structure\": \"recessed star and fluted button in pressed pulp\"}";
createNode shadingEngine -n "StockPulpReliefCeilingPaperSG";
	rename -uid "13F1C4C7-444D-8FC1-9404-9A87A2474AD7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "CE7BB6B1-E04D-E315-93C9-04BD984B896A";
createNode polyPlane -n "polyPlane8";
	rename -uid "60114B81-C345-D299-4D95-38855FC17941";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex23";
	rename -uid "D7FB6DB4-114C-4EAC-9758-09ACF61F29EE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.352 0 ;
	setAttr ".rs" 2072033300;
createNode polyMoveVertex -n "polyMoveVertex24";
	rename -uid "29747282-7A45-B82C-BDD1-5B97DCA81663";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.144 0 ;
	setAttr ".pvt" -type "float3" 0 -0.352 8 ;
	setAttr ".rs" 547550377;
createNode polyMoveVertex -n "polyMoveVertex25";
	rename -uid "1585879E-6A4F-7548-A51A-3DBCF93F1262";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.032 0 ;
	setAttr ".pvt" -type "float3" 0 -0.14399999 6.6666665 ;
	setAttr ".rs" 151009409;
createNode polyMoveVertex -n "polyMoveVertex26";
	rename -uid "E859162D-8B44-DCB6-A50C-F7B78506FBAE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.08 0 ;
	setAttr ".pvt" -type "float3" 0 0.032000002 -6.666667 ;
	setAttr ".rs" 265994704;
createNode multiplyDivide -n "StockPulpReliefCeilingPaperReading";
	rename -uid "5CE71A87-7046-0678-0C8E-C1A25BA6228E";
	setAttr ".i1" -type "float3" 0.1882486 0.92542994 1 ;
createNode fractal -n "StockImitationGiltLeatherHangingFormation";
	rename -uid "E757FD69-6549-D341-23EC-49ACFCCE2D83";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockImitationGiltLeatherHangingFormationChart";
	rename -uid "ACC2E782-7D4C-634D-7FFE-EFA449845916";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 5.5110121 3.7160997 ;
createNode fractal -n "StockImitationGiltLeatherHangingStriation";
	rename -uid "A1DE0D3E-DD4D-8214-7820-138B3B749899";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingStriationChart";
	rename -uid "F3E74CDB-1049-5B20-C455-7BA9D7A92C26";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 5.957653 4.017272 ;
createNode fractal -n "StockImitationGiltLeatherHangingFibreTips";
	rename -uid "F7DCDE77-2F4E-0376-1C58-BD94344C10C7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingFibreTipsChart";
	rename -uid "114F233A-DA45-586A-84E6-4CA68BD06BF3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 6.404294 4.3184438 ;
createNode fractal -n "StockImitationGiltLeatherHangingCrushedDust";
	rename -uid "14666204-2046-5499-4667-AEB096496855";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingCrushedDustChart";
	rename -uid "43FC1776-F943-2BDB-0DCF-FBA3C8FABF9B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 6.850935 4.619616 ;
createNode ramp -n "StockImitationGiltLeatherHangingMineralEdges";
	rename -uid "0BD5C530-634B-0DD9-4273-BD88BD2FEDA0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockImitationGiltLeatherHangingFines";
	rename -uid "9320EA99-7B47-1EC0-F924-B2936BB1D164";
createNode place2dTexture -n "StockImitationGiltLeatherHangingArchSpacing";
	rename -uid "2109A8C4-5249-03A6-281D-C4A1DC9D66B5";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockImitationGiltLeatherHangingArch";
	rename -uid "CD4CFAAB-F947-EAA3-5F11-50BED8A52A0E";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingCrossingSpacing";
	rename -uid "250717DF-034A-25BE-1231-1380602FE4AB";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockImitationGiltLeatherHangingCrossing";
	rename -uid "4C993305-B142-8F21-DF2E-8292BCD25CA6";
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.081000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[4].ep" 0.31999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[5].ep" 0.41899999976158142;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[7].ep" 0.58099997043609619;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.68000000715255737;
	setAttr ".cel[8].ec" -type "float3" 0.289 0.289 0.289 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[10].ep" 0.81999999284744263;
	setAttr ".cel[10].ec" -type "float3" 0.71100003 0.71100003 0.71100003 ;
	setAttr ".cel[11].ep" 0.91900002956390381;
	setAttr ".cel[11].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[12].ep" 1;
	setAttr ".cel[12].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingLattice";
	rename -uid "BC0815D2-F64E-9BBC-B06E-C894A2BBA84F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingLattice0";
	rename -uid "98868E2A-AE45-8395-01D4-8FA1F296318C";
	setAttr ".i2" 0.5;
createNode multDL -n "StockImitationGiltLeatherHangingLattice1";
	rename -uid "94CEB550-8746-9D33-D420-D782BBE0CF49";
	setAttr ".i2" 0.5;
createNode ramp -n "StockImitationGiltLeatherHangingOgee";
	rename -uid "F34F3238-8342-C556-1667-75B5D09BC670";
	setAttr ".in" 2;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.41699999570846558;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[5].ep" 0.49300000071525574;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.50700002908706665;
	setAttr ".cel[6].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[7].ep" 0.52999997138977051;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.55199998617172241;
	setAttr ".cel[8].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[9].ep" 0.58300000429153442;
	setAttr ".cel[9].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[10].ep" 0.61000001430511475;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[11].ep" 0.98000001907348633;
	setAttr ".cel[11].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingCrownLSpacing";
	rename -uid "B337BCBF-C847-C8B9-B6D7-41A00D134E1C";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.145 -0.127 ;
createNode ramp -n "StockImitationGiltLeatherHangingCrownL";
	rename -uid "9AA4D97D-CE4A-E491-85A7-1FAB6E6276D9";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingCrownRSpacing";
	rename -uid "E155B23B-3A45-3652-7F29-2CB11A8673E6";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.145 -0.127 ;
createNode ramp -n "StockImitationGiltLeatherHangingCrownR";
	rename -uid "09C1A151-FD45-6782-0F8E-1CAA66150BA5";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockImitationGiltLeatherHangingCrownOverlap";
	rename -uid "3F022FB0-2344-458C-52F4-E593013F9430";
	setAttr ".op" 4;
createNode ramp -n "StockImitationGiltLeatherHangingCrownEdge";
	rename -uid "092CD984-F745-0F78-1670-CEAEF351FBAC";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingLeftLSpacing";
	rename -uid "B85F2EA5-2543-9926-2940-A68A67AC4411";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.192 0.082000002 ;
createNode ramp -n "StockImitationGiltLeatherHangingLeftL";
	rename -uid "6D3BC38D-7E40-5ACE-6E12-838F07EA8443";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingLeftRSpacing";
	rename -uid "8A43791D-0A40-7628-49F4-9BB2B51645E0";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.012 -0.108 ;
createNode ramp -n "StockImitationGiltLeatherHangingLeftR";
	rename -uid "54160C14-F043-C66A-4333-8BB9301EBE41";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockImitationGiltLeatherHangingLeftOverlap";
	rename -uid "1D9E62F6-8F45-7B9E-A068-838FF10A7EEC";
	setAttr ".op" 4;
createNode ramp -n "StockImitationGiltLeatherHangingLeftEdge";
	rename -uid "94588B3B-264C-39EB-7F08-889354F3C760";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingRightLSpacing";
	rename -uid "21BCDE9A-174B-45E5-7D8B-DF81A103A107";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.192 0.082000002 ;
createNode ramp -n "StockImitationGiltLeatherHangingRightL";
	rename -uid "297783F8-7545-8449-F599-BCAEE982E538";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingRightRSpacing";
	rename -uid "53C4EE58-FC45-6623-07FC-599002DE81F0";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.012 -0.108 ;
createNode ramp -n "StockImitationGiltLeatherHangingRightR";
	rename -uid "AE30C37D-BC42-9248-A353-AEA1AC304086";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
createNode condition -n "StockImitationGiltLeatherHangingRightOverlap";
	rename -uid "CDFC937C-7840-F3E8-BA81-C1B888B5B4E2";
	setAttr ".op" 4;
createNode ramp -n "StockImitationGiltLeatherHangingRightEdge";
	rename -uid "7ECAABE7-4442-3DDB-434D-2C81FFF26525";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
createNode condition -n "StockImitationGiltLeatherHangingLeafPair";
	rename -uid "18B3EB9F-3248-5C41-2B60-80B3D6839E8C";
	setAttr ".op" 2;
createNode condition -n "StockImitationGiltLeatherHangingFleur";
	rename -uid "D260D8F0-974B-16E0-A776-F2908EF2A7D0";
	setAttr ".op" 2;
createNode place2dTexture -n "StockImitationGiltLeatherHangingBudSpacing";
	rename -uid "4D3B2AE3-9C43-3181-EFD9-D2B8A9C26AD2";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0 0.19 ;
createNode ramp -n "StockImitationGiltLeatherHangingBud";
	rename -uid "3992BCFE-AA4D-7484-A2DB-00A603D3B7A6";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode condition -n "StockImitationGiltLeatherHangingTrefoil";
	rename -uid "90FEA100-084D-EECA-A8D0-8991EB5ADCDF";
	setAttr ".op" 2;
createNode place2dTexture -n "StockImitationGiltLeatherHangingHalfDropSpacing";
	rename -uid "E0102EEE-B74E-6C50-996C-9689BD8F01AC";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockImitationGiltLeatherHangingHalfDrop";
	rename -uid "5F565F2D-B54F-4BCF-5195-D8AC4B980E3B";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.10499999672174454;
	setAttr ".cel[1].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[2].ep" 0.14000000059604645;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[4].ep" 0.34000000357627869;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[5].ep" 0.37400001287460327;
	setAttr ".cel[5].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[6].ep" 0.42500001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 0.49000000953674316;
	setAttr ".cel[7].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[8].ep" 0.99000000953674316;
	setAttr ".cel[8].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode condition -n "StockImitationGiltLeatherHangingFrame";
	rename -uid "D4E55D31-B54A-FF1B-DC30-C59F3E305775";
	setAttr ".op" 2;
createNode condition -n "StockImitationGiltLeatherHangingRelief";
	rename -uid "D6BC9543-154A-72C7-5645-BF8AB827A00C";
	setAttr ".op" 2;
createNode ramp -n "StockImitationGiltLeatherHangingGiltSize";
	rename -uid "F908BF92-664B-3499-1BC5-1F81FC853FA6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.029999999329447746;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[3].ep" 0.62000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[4].ep" 0.75999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode blendColors -n "StockImitationGiltLeatherHangingFoil";
	rename -uid "4DB797F5-2543-03F7-3AA5-97B5000ADCFC";
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingImpression";
	rename -uid "BB95B342-2C49-74FD-A609-1BBD315C7130";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingImpression0";
	rename -uid "14D0B714-6146-D56C-1F4C-2B997EF3BE36";
	setAttr ".i2" 0.7;
createNode multDL -n "StockImitationGiltLeatherHangingImpression1";
	rename -uid "1CE6D26F-8542-383D-3D80-2D8CBF6B6124";
	setAttr ".i2" 0.14;
createNode multDL -n "StockImitationGiltLeatherHangingImpression2";
	rename -uid "82F80682-A74D-53CC-B867-96B6CD379B3D";
	setAttr ".i2" 0.1;
createNode multDL -n "StockImitationGiltLeatherHangingImpression3";
	rename -uid "56D648A3-7048-FACD-68E4-DB9BDFE05F3F";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingContact";
	rename -uid "73BD18F9-0449-E06B-4CF4-F4B1CABE773E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingContact0";
	rename -uid "9DB5A515-8D46-F5B8-1BC6-B5A40BD94324";
	setAttr ".i2" 0.66;
createNode multDL -n "StockImitationGiltLeatherHangingContact1";
	rename -uid "DB8110FF-E246-59A2-837F-7188B9DE89EE";
	setAttr ".i2" 0.14;
createNode multDL -n "StockImitationGiltLeatherHangingContact2";
	rename -uid "4A17D73D-AF46-EFDB-B55B-CC8D6EB6EF69";
	setAttr ".i2" 0.17;
createNode multDL -n "StockImitationGiltLeatherHangingContact3";
	rename -uid "2078AE40-5F43-9FCF-F03B-EEBC02ACF9C7";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingSizing";
	rename -uid "F261BEF3-0147-30B4-75C9-469F941A025E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingSizing0";
	rename -uid "5D13B9B1-B042-E14E-F36F-BDA14A2489F1";
	setAttr ".i2" 0.56;
createNode multDL -n "StockImitationGiltLeatherHangingSizing1";
	rename -uid "8B0D18B3-AB43-3C27-3AA1-4BAC503FF3B2";
	setAttr ".i2" 0.23;
createNode multDL -n "StockImitationGiltLeatherHangingSizing2";
	rename -uid "A493CD63-A846-1007-B257-399D0707B78A";
	setAttr ".i2" 0.13;
createNode multDL -n "StockImitationGiltLeatherHangingSizing3";
	rename -uid "DDCDF204-8447-6D39-FEC1-9B833B8EF0DC";
	setAttr ".i2" 0.08;
createNode ramp -n "StockImitationGiltLeatherHangingPigment";
	rename -uid "7E93F652-AC49-FE24-280B-1991A0F9C7B7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.038204372 0.016807375 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.13843161 0.056128491 0.023153367 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.45078579 0.22696587 0.059511237 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.41788507 0.14126329 ;
createNode ramp -n "StockImitationGiltLeatherHangingScatter";
	rename -uid "2F27205B-A643-7981-6A9B-938475C13A42";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
createNode ramp -n "StockImitationGiltLeatherHangingSection";
	rename -uid "F2CABFF4-CD40-6C30-EC7E-A69D43966DE5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockImitationGiltLeatherHangingStrike";
	rename -uid "CBCF59ED-1E43-9CD4-187C-FD8AE6D227BF";
	setAttr ".bd" 0.11500000208616257;
createNode aiStandardSurface -n "StockImitationGiltLeatherHanging";
	rename -uid "E2DDDDE3-4E43-3C41-AE9F-DF8D203B6408";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 25 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.50999999046325684;
	setAttr ".coat_roughness" 0.25;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"embossed paper, varnish and bronze powder\", \"family\": \"wall covering\", \"finish\": \"bronze varnish\", \"key\": \"ImitationGiltLeatherHanging\", \"name\": \"Imitation gilt leather hanging\", \"profile\": {\"chartCm\": [18.0, 25.0, 0.115], \"coat\": 0.51, \"coverage\": 1.0, \"detail\": \"foil\", \"formation\": [2, 2, 0], \"palette\": [\"372318\", \"68432a\", \"b38345\", \"d8ad69\"], \"repeat\": \"paired placements\", \"roughRange\": [0.25, 0.6], \"section\": \"panel\", \"sheen\": 0.04, \"technique\": \"ogee\"}, \"source\": \"\", \"structure\": \"linked ogee ribs and beaded intersection\"}";
createNode shadingEngine -n "StockImitationGiltLeatherHangingSG";
	rename -uid "8CC44B16-9241-05F5-547A-47B3BAA486CC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "4C940949-2B4F-EC09-29E1-4D920E0DDF7F";
createNode polyPlane -n "polyPlane9";
	rename -uid "EF08CAD8-6B4F-66AC-46AB-9580FB7EC1D7";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex27";
	rename -uid "0C32420E-4642-00ED-3055-0E86EAB21379";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.54999999999999993 0 ;
	setAttr ".rs" 1130335952;
createNode polyMoveVertex -n "polyMoveVertex28";
	rename -uid "E8E08A3B-A14C-22E2-7384-6C83C656EBC6";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.22499999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.55000001 12.5 ;
	setAttr ".rs" 343743975;
createNode polyMoveVertex -n "polyMoveVertex29";
	rename -uid "DD162732-F34E-1736-211D-17B26399B456";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.05 0 ;
	setAttr ".pvt" -type "float3" 0 -0.22499999 10.416667 ;
	setAttr ".rs" 1111801318;
createNode polyMoveVertex -n "polyMoveVertex30";
	rename -uid "37D932BE-F647-8937-90C7-C5B500DE4174";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.125 0 ;
	setAttr ".pvt" -type "float3" 0 0.050000001 -10.416666 ;
	setAttr ".rs" 225850724;
createNode multiplyDivide -n "StockImitationGiltLeatherHangingReading";
	rename -uid "063CB74E-3549-B74C-CEA1-CA8BD7BB2376";
	setAttr ".i1" -type "float3" 0.71027726 0.3803767 1 ;
createNode fractal -n "StockWoodgrainPaperHangingFormation";
	rename -uid "F2D8827C-D344-5DEA-92F2-5F81CE7FF6C5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockWoodgrainPaperHangingFormationChart";
	rename -uid "95814237-4640-BA4F-5BAA-E4847105C68F";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 4.3457026 2.9303267 ;
createNode fractal -n "StockWoodgrainPaperHangingStriation";
	rename -uid "A7A5649A-2745-B49A-F05C-DEA79B205BD3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingStriationChart";
	rename -uid "D5CCAB84-CC4F-9300-FD8E-1DA725A24AFE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 20 6 ;
	setAttr ".of" -type "float2" 4.7923441 3.2314987 ;
createNode fractal -n "StockWoodgrainPaperHangingFibreTips";
	rename -uid "A89608F5-834F-DF82-BA89-BD9937F9887A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingFibreTipsChart";
	rename -uid "09F68FA8-6743-7CC6-D4D4-14AEA6E14C6A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 5.2389851 3.5326707 ;
createNode fractal -n "StockWoodgrainPaperHangingFeltSide";
	rename -uid "DA41309D-214A-FC7F-8A94-168A50BF3598";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockWoodgrainPaperHangingFeltSideChart";
	rename -uid "1196675F-7B45-1BCB-FABB-AB8542A27637";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 5.685626 3.8338428 ;
createNode ramp -n "StockWoodgrainPaperHangingFibreEnds";
	rename -uid "DCA01407-DF49-BA74-C7DA-BDBBB7EF2BB2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingShortFibre";
	rename -uid "54EB4791-9140-990E-E9B5-8EB9CD3BBD54";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingShortFibre0";
	rename -uid "D3353854-8748-CA83-1F59-E68019E33308";
	setAttr ".i2" 0.51;
createNode multDL -n "StockWoodgrainPaperHangingShortFibre1";
	rename -uid "448F2FCC-314D-A061-6237-06ACDC9346E6";
	setAttr ".i2" 0.32;
createNode multDL -n "StockWoodgrainPaperHangingShortFibre2";
	rename -uid "17CBE202-084A-58D7-03AD-3183EB88439A";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockWoodgrainPaperHangingGroundSpacing";
	rename -uid "7E85AE16-EC45-C0E9-B0FB-EE86AAD37A64";
	setAttr ".re" -type "float2" 14 1 ;
createNode ramp -n "StockWoodgrainPaperHangingGround";
	rename -uid "26762006-E149-9919-B322-4188A8F924EC";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.76999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.97699999809265137;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
createNode fractal -n "StockWoodgrainPaperHangingRays";
	rename -uid "D93FD85E-B94B-C58D-F75C-D0900E48D457";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingRaysChart";
	rename -uid "967A9AA9-D24E-5ED1-2026-6388384BCE45";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 28 4 ;
	setAttr ".of" -type "float2" 6.132267 4.1350145 ;
createNode ramp -n "StockWoodgrainPaperHangingPrintedRay";
	rename -uid "F171660A-DA4A-92BB-7810-5BA651F802E5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[3].ep" 0.34000000357627869;
	setAttr ".cel[3].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[4].ep" 0.57999998331069946;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
createNode blendColors -n "StockWoodgrainPaperHangingComb";
	rename -uid "3BD6FB83-F948-942D-E559-33BE26CF2DCA";
createNode plusMinusAverage -n "StockWoodgrainPaperHangingRoller";
	rename -uid "D966B33A-2148-0350-713B-02B3D3256727";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingRoller0";
	rename -uid "DEED87E7-3C45-441D-11AA-928EFE6E3FEB";
	setAttr ".i2" 0.7;
createNode multDL -n "StockWoodgrainPaperHangingRoller1";
	rename -uid "9F1C3B16-1F4B-E6F7-BF5B-0BB0CFDE42D8";
	setAttr ".i2" 0.3;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingImpression";
	rename -uid "C545D4E0-9F43-DE2B-1070-1B8E28DF7FB8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingImpression0";
	rename -uid "412A11F7-3B4E-BD10-C7B6-3E91D46564DB";
	setAttr ".i2" 0.7;
createNode multDL -n "StockWoodgrainPaperHangingImpression1";
	rename -uid "CD8448D9-3041-2F75-753E-A5BCB83F854E";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWoodgrainPaperHangingImpression2";
	rename -uid "0B41B9D1-D947-E7F9-6F6E-4A9AFA87CFFA";
	setAttr ".i2" 0.1;
createNode multDL -n "StockWoodgrainPaperHangingImpression3";
	rename -uid "5425959A-6C48-7FC4-418F-52B6CF1DD55B";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingContact";
	rename -uid "AE1CB92F-384B-6BC2-B4D3-45B0F5C7AA7A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingContact0";
	rename -uid "B0C38E16-E048-5D02-ED6B-54AAEEC19744";
	setAttr ".i2" 0.66;
createNode multDL -n "StockWoodgrainPaperHangingContact1";
	rename -uid "E4AEB539-D949-AF79-9593-339FE24BC5EC";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWoodgrainPaperHangingContact2";
	rename -uid "E18F2CA1-8748-19C7-3C4C-E0BA329ED48F";
	setAttr ".i2" 0.17;
createNode multDL -n "StockWoodgrainPaperHangingContact3";
	rename -uid "42E2E6AD-AE44-88A0-FE92-0292EB7D5634";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingSizing";
	rename -uid "19160BD3-854B-C39E-AEFD-F686DF2381E3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingSizing0";
	rename -uid "B34A2113-1E48-45F6-1E85-DD80AD69B9F7";
	setAttr ".i2" 0.56;
createNode multDL -n "StockWoodgrainPaperHangingSizing1";
	rename -uid "C151129A-1B44-7CCE-84EB-27AA13402590";
	setAttr ".i2" 0.23;
createNode multDL -n "StockWoodgrainPaperHangingSizing2";
	rename -uid "C26BBB85-574E-26B3-2BA8-EEA23B671065";
	setAttr ".i2" 0.13;
createNode multDL -n "StockWoodgrainPaperHangingSizing3";
	rename -uid "1508011E-8747-1BBF-DBE1-5DA47E5FBBE8";
	setAttr ".i2" 0.08;
createNode ramp -n "StockWoodgrainPaperHangingPigment";
	rename -uid "1DA745DE-BD42-C9B6-538B-A1BC1A6E7829";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.031896032 0.013702083 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.18447499 0.072271854 0.024157632 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.35640013 0.16513219 0.072271854 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.61049557 0.31398872 0.10702311 ;
createNode ramp -n "StockWoodgrainPaperHangingScatter";
	rename -uid "FC5A1F7D-AA4C-90BC-F6B1-FDB4D86B2404";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
createNode ramp -n "StockWoodgrainPaperHangingSection";
	rename -uid "16BD97CB-B84C-3531-D8E3-6BA68A3D8965";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockWoodgrainPaperHangingStrike";
	rename -uid "0056F015-5242-A8D9-DE96-17AB3D7BEC86";
	setAttr ".bd" 0.008999999612569809;
createNode aiStandardSurface -n "StockWoodgrainPaperHanging";
	rename -uid "52E328F5-0A42-3F0D-C078-6093A322A409";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 25 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 32 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.14000000059604645;
	setAttr ".coat_roughness" 0.41999998688697815;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"wood pulp, distemper and printed glaze\", \"family\": \"wall covering\", \"finish\": \"roller colour\", \"key\": \"WoodgrainPaperHanging\", \"name\": \"Woodgrain paper hanging\", \"profile\": {\"chartCm\": [25.0, 32.0, 0.009], \"coat\": 0.14, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [14, 4, 0], \"palette\": [\"321f14\", \"774c2b\", \"a1714c\", \"cd985c\"], \"repeat\": \"paired placements\", \"roughRange\": [0.42, 0.68], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"comb\"}, \"source\": \"\", \"structure\": \"combed imitation quartered oak in vertical bands\"}";
createNode shadingEngine -n "StockWoodgrainPaperHangingSG";
	rename -uid "F06A256F-7C43-11DC-181C-63B29DCC207B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "08C5915A-A74A-A973-2A9C-6DB057528EB9";
createNode polyPlane -n "polyPlane10";
	rename -uid "5961DDAF-A444-C80C-E5FC-ECB36759DB33";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex31";
	rename -uid "13E94029-0B47-860A-4A02-EC88E5F69B84";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.704 0 ;
	setAttr ".rs" 1807238274;
createNode polyMoveVertex -n "polyMoveVertex32";
	rename -uid "B85D3638-AA48-8E4B-1C66-5AB3CC1BA3B9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.288 0 ;
	setAttr ".pvt" -type "float3" 0 -0.704 16 ;
	setAttr ".rs" 791514199;
createNode polyMoveVertex -n "polyMoveVertex33";
	rename -uid "8B18242A-FB4E-C314-4D89-62A96C9754DC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.064 0 ;
	setAttr ".pvt" -type "float3" 0 -0.28799999 13.333333 ;
	setAttr ".rs" 910330894;
createNode polyMoveVertex -n "polyMoveVertex34";
	rename -uid "08E1C502-4E4F-51B4-8233-70807CC92EA5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.16 0 ;
	setAttr ".pvt" -type "float3" 0 0.064000003 -13.333334 ;
	setAttr ".rs" 702681275;
createNode multiplyDivide -n "StockWoodgrainPaperHangingReading";
	rename -uid "B2BC8852-5748-6B2B-4DCE-D5BB8CFCEC59";
	setAttr ".i1" -type "float3" 0.50129837 0.66500831 1 ;
createNode fractal -n "StockInlaidCorkFloorCoveringFormation";
	rename -uid "7343295F-0348-855B-67EA-318D19E8448D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringFormationChart";
	rename -uid "CC69B4D5-EA45-DB05-35B0-EBB6AD391C15";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.0087852 1.3545328 ;
createNode fractal -n "StockInlaidCorkFloorCoveringStriation";
	rename -uid "9CB5C23A-EA4C-A833-B581-B791D13D8FDB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringStriationChart";
	rename -uid "E70110DF-0349-8D16-AFC6-F8860D20E42C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 2.4554262 1.6557049 ;
createNode fractal -n "StockInlaidCorkFloorCoveringFibreTips";
	rename -uid "9EE6845B-3949-EF47-3854-F98AA74EF96A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringFibreTipsChart";
	rename -uid "911241E4-A249-ECEA-EFBB-8C9ACB726979";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 2.9020674 1.9568769 ;
createNode fractal -n "StockInlaidCorkFloorCoveringCrushedDust";
	rename -uid "A2810B19-3E4C-9174-1778-37BC9E13EE28";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringCrushedDustChart";
	rename -uid "92C99C43-BA4E-8203-24BE-D88B1684D1E7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 3.3487084 2.2580488 ;
createNode ramp -n "StockInlaidCorkFloorCoveringMineralEdges";
	rename -uid "AB5B5F22-3449-5179-5E93-AB98E90D5596";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockInlaidCorkFloorCoveringFines";
	rename -uid "D9954306-E04C-9BC4-60A2-66B4AF104C69";
createNode place2dTexture -n "StockInlaidCorkFloorCoveringEastSpacing";
	rename -uid "A6405922-FF42-BACC-2B83-27A3A0C8BA03";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockInlaidCorkFloorCoveringEast";
	rename -uid "95C3DB1C-5A40-77BE-F960-23B354AB0509";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.125;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[3].ep" 0.375;
	setAttr ".cel[3].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[5].ep" 0.625;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[6].ep" 0.75;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[7].ep" 0.875;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.94 0.94 0.94 ;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringSouthSpacing";
	rename -uid "30824394-1449-9EA2-6FBA-7CA132614492";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockInlaidCorkFloorCoveringSouth";
	rename -uid "5CBEE724-BA4D-63D6-785C-CE8A3C4B4CB7";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.125;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[3].ep" 0.375;
	setAttr ".cel[3].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[5].ep" 0.625;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[6].ep" 0.75;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[7].ep" 0.875;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.94 0.94 0.94 ;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringDiagonal";
	rename -uid "45EAC17A-0244-029A-0F6C-D481E4E0A799";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringDiagonal0";
	rename -uid "5019942A-BD45-CC45-DD74-BB984F049A5B";
	setAttr ".i2" 0.694;
createNode multDL -n "StockInlaidCorkFloorCoveringDiagonal1";
	rename -uid "B6F65D6E-C44D-EBC3-3976-37898701746C";
	setAttr ".i2" 0.694;
createNode condition -n "StockInlaidCorkFloorCoveringSquare";
	rename -uid "D08A44F9-1C4C-9C02-EE13-9E82B3F1C1E3";
	setAttr ".op" 2;
createNode condition -n "StockInlaidCorkFloorCoveringPolygon";
	rename -uid "1410F8A1-EC43-80C1-A912-4FAAD2F1E016";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringRadius";
	rename -uid "F597C689-C640-02B0-B8E8-B39EAA308C7D";
createNode multDL -n "StockInlaidCorkFloorCoveringRadius0";
	rename -uid "15404512-AB49-0712-C55E-FE97A9A815F7";
	setAttr ".i2" 0.742;
createNode ramp -n "StockInlaidCorkFloorCoveringBorder";
	rename -uid "27FC8217-FA4B-A536-58F8-2CA7BEBD1D6D";
	setAttr ".in" 2;
	setAttr -s 17 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[1].ep" 0.13500000536441803;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.18199999630451202;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.36500000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.39800000190734863;
	setAttr ".cel[5].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[6].ep" 0.42100000381469727;
	setAttr ".cel[6].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[7].ep" 0.46500000357627869;
	setAttr ".cel[7].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[8].ep" 0.53100001811981201;
	setAttr ".cel[8].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[9].ep" 0.56000000238418579;
	setAttr ".cel[9].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[10].ep" 0.60600000619888306;
	setAttr ".cel[10].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[11].ep" 0.62300002574920654;
	setAttr ".cel[11].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[12].ep" 0.67000001668930054;
	setAttr ".cel[12].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[13].ep" 0.69800001382827759;
	setAttr ".cel[13].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[14].ep" 0.77100002765655518;
	setAttr ".cel[14].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[15].ep" 0.80000001192092896;
	setAttr ".cel[15].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[16].ep" 0.99000000953674316;
	setAttr ".cel[16].ec" -type "float3" 0.22 0.22 0.22 ;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringCornerPinSpacing";
	rename -uid "2816DF04-0241-A8DE-7E9C-0984B4360862";
	setAttr ".re" -type "float2" 4 4 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockInlaidCorkFloorCoveringCornerPin";
	rename -uid "F70038ED-F148-2DDB-0C38-538BAA60EAB9";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringPaint";
	rename -uid "5EBF0555-3442-5E31-1102-A182AAED019E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringPaint0";
	rename -uid "BC76F7C6-764F-9957-EF26-158AEBC6F53C";
	setAttr ".i2" 0.82;
createNode multDL -n "StockInlaidCorkFloorCoveringPaint1";
	rename -uid "55052B3D-564B-1BD3-CEBB-54B52A8B6D16";
	setAttr ".i2" 0.18;
createNode ramp -n "StockInlaidCorkFloorCoveringInlay";
	rename -uid "4AEBF008-244A-3F88-03E0-FD841E18C687";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0.079999998211860657;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.67000001668930054;
	setAttr ".cel[4].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[5].ep" 0.76999998092651367;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[6].ep" 0.9100000262260437;
	setAttr ".cel[6].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode blendColors -n "StockInlaidCorkFloorCoveringChipColour";
	rename -uid "989BD984-AA4B-8906-6B2E-A1BDCAB63AB4";
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringRolled";
	rename -uid "A4822903-C34C-C0AC-109D-A1A47F28CC0A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringRolled0";
	rename -uid "D7EF673B-9A4C-943E-D75B-62B0A493A7D2";
	setAttr ".i2" 0.62;
createNode multDL -n "StockInlaidCorkFloorCoveringRolled1";
	rename -uid "CA252069-AB4A-46A6-EA28-0CAD3691F8C1";
	setAttr ".i2" 0.38;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringImpression";
	rename -uid "0042142A-504D-9D32-A4C9-B5ACEE03AD64";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringImpression0";
	rename -uid "302D9E54-AF41-A407-0202-3E8EC801ED46";
	setAttr ".i2" 0.7;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression1";
	rename -uid "EACF33D7-2C49-AF0A-0DDF-3F9E3E057AE0";
	setAttr ".i2" 0.14;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression2";
	rename -uid "52F12E15-0E4B-E2BA-8E7A-50B7C2BA839C";
	setAttr ".i2" 0.1;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression3";
	rename -uid "96A56EF0-CE44-8945-F9CE-FA817835CA75";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringContact";
	rename -uid "A00C5AB1-BE43-F913-55A4-4F901197F049";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringContact0";
	rename -uid "D7753169-4D47-6F23-BAA7-6D9BB87405BA";
	setAttr ".i2" 0.66;
createNode multDL -n "StockInlaidCorkFloorCoveringContact1";
	rename -uid "86E7AD0C-EB41-7003-8067-E19CB5303905";
	setAttr ".i2" 0.14;
createNode multDL -n "StockInlaidCorkFloorCoveringContact2";
	rename -uid "B792983F-D444-BAFE-E511-AD8232E09A5F";
	setAttr ".i2" 0.17;
createNode multDL -n "StockInlaidCorkFloorCoveringContact3";
	rename -uid "566501CB-9545-026D-37C0-A4853C809470";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringSizing";
	rename -uid "EED81A1A-BE45-ADA6-FE4D-37A2C97D5E86";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringSizing0";
	rename -uid "63D80258-6741-0B3B-7546-3CB0D50EDC64";
	setAttr ".i2" 0.56;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing1";
	rename -uid "F95B66CC-9046-5790-DFA3-C3937C458019";
	setAttr ".i2" 0.23;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing2";
	rename -uid "CEA3275E-4E42-90E8-589F-26B96F4E0E11";
	setAttr ".i2" 0.13;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing3";
	rename -uid "FF13E0D1-F84E-A165-F7CB-8DA5ACE1704C";
	setAttr ".i2" 0.08;
createNode ramp -n "StockInlaidCorkFloorCoveringPigment";
	rename -uid "93A55796-7D45-5062-BD4A-2EA518DE929D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.014443844 0.011612245 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.066625938 0.049706567 0.036889449 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.46778381 0.18116425 0.056128491 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65837485 0.41788507 0.17788842 ;
createNode ramp -n "StockInlaidCorkFloorCoveringScatter";
	rename -uid "AA5098DE-0541-466A-9A3E-23B6A3B168A1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.48500001 0.48500001 0.48500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34 0.34 0.34 ;
createNode ramp -n "StockInlaidCorkFloorCoveringSection";
	rename -uid "D9EF62F0-ED42-7E59-230E-21A2CA3A1B08";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockInlaidCorkFloorCoveringStrike";
	rename -uid "AFB37156-EF41-E808-B116-628EA760A20D";
	setAttr ".bd" 0.034000001847743988;
createNode aiStandardSurface -n "StockInlaidCorkFloorCovering";
	rename -uid "5082C47E-B041-ACA4-EEB6-219A647ED24C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.2199999988079071;
	setAttr ".coat_roughness" 0.34000000357627869;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"pigmented cork granulate, linseed cement and jute\", \"family\": \"floor covering\", \"finish\": \"pressure polished\", \"key\": \"InlaidCorkFloorCovering\", \"name\": \"Inlaid cork floor covering\", \"profile\": {\"chartCm\": [19.0, 19.0, 0.034], \"coat\": 0.22, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [4, 4, 0], \"palette\": [\"24201c\", \"493f36\", \"b67643\", \"d4ad75\"], \"repeat\": \"paired placements\", \"roughRange\": [0.34, 0.63], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"inlay\"}, \"source\": \"\", \"structure\": \"lozenge inlays pressed into the body of the goods\"}";
createNode shadingEngine -n "StockInlaidCorkFloorCoveringSG";
	rename -uid "9CFE3D84-094C-1CCF-91F1-6BB7CE9C77E2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "1EB91822-C248-705A-4AFC-098B57377EA2";
createNode polyPlane -n "polyPlane11";
	rename -uid "4CE2EB44-1340-F077-B0E1-1FB55378241B";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex35";
	rename -uid "1E737FE8-FC4D-02FC-B3A0-3496A6326752";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038 0 ;
	setAttr ".rs" 1532361033;
createNode polyMoveVertex -n "polyMoveVertex36";
	rename -uid "85B58990-1541-440E-4355-1D9D8D9C1492";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038 0 ;
	setAttr ".pvt" -type "float3" 0 -0.037999999 9.5 ;
	setAttr ".rs" 1238584722;
createNode multiplyDivide -n "StockInlaidCorkFloorCoveringReading";
	rename -uid "EFE5A4D3-A84E-DA96-E400-08AF484380A1";
	setAttr ".i1" -type "float3" 0.13736387 0.56846178 1 ;
createNode fractal -n "StockEmbossedBookbindersClothFormation";
	rename -uid "2FBE81B1-6F45-8B3E-F6DD-4C852A403CAD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedBookbindersClothFormationChart";
	rename -uid "A91D2EBA-1947-9F8D-F075-EDA04CFE8763";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 6.6574244 4.489131 ;
createNode fractal -n "StockEmbossedBookbindersClothStriation";
	rename -uid "1D287C41-344D-C56E-F0FC-57A3CC9E96BC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedBookbindersClothStriationChart";
	rename -uid "A04C4011-9645-EE0E-77ED-FBBDA7630A6F";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 7.1040654 4.7903028 ;
createNode fractal -n "StockEmbossedBookbindersClothFibreTips";
	rename -uid "2F5E8EFE-E149-DE80-109E-6798BED6CB70";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedBookbindersClothFibreTipsChart";
	rename -uid "B20CF25D-E94F-E266-3A56-EC9B96BB01A2";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 92 120 ;
	setAttr ".of" -type "float2" 7.5507064 5.0914745 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothLoomEndSpacing";
	rename -uid "BCC7BC62-D44B-80BF-194E-DD97DC401EF5";
	setAttr ".re" -type "float2" 92 1 ;
createNode ramp -n "StockEmbossedBookbindersClothLoomEnd";
	rename -uid "8F334517-3643-3070-313B-5BA1EB44F242";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothLoomPickSpacing";
	rename -uid "D070807A-4E4C-953E-9B63-E0ADF674AB4E";
	setAttr ".re" -type "float2" 1 119 ;
createNode ramp -n "StockEmbossedBookbindersClothLoomPick";
	rename -uid "E70E3E4E-BB44-5A56-B950-6ABF635C74EB";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift0Spacing";
	rename -uid "C24F2E26-844A-D65E-AADC-FC9DC626C2C4";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift0";
	rename -uid "9B2026B0-0247-AE9B-5CBE-B59E62432689";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift1Spacing";
	rename -uid "4116B2B8-5644-7204-D8BE-E8B9A8C6A6A9";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift1";
	rename -uid "1A65F978-5241-F85A-7B09-7C84732FCFD6";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift2Spacing";
	rename -uid "D75144AE-1147-33A3-54C7-4EA67C4732D8";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift2";
	rename -uid "04906C2F-2045-04AF-CDDE-67A73F1A847C";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift3Spacing";
	rename -uid "B9ED45DA-194D-C4F9-5A31-4193BE150C2E";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift3";
	rename -uid "296662B7-CE40-5D36-DA92-D88B6519102D";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillShuttleSpacing";
	rename -uid "393C6515-1D4E-CBFF-F490-73ADF55903F2";
	setAttr ".re" -type "float2" 1 30 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillShuttle";
	rename -uid "A7BE83CD-F04A-F2B5-637E-8A95FE45B4D8";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockEmbossedBookbindersClothFloat";
	rename -uid "888B3DAC-2B49-D2C7-8143-AFABA58BBA5E";
createNode plusMinusAverage -n "StockEmbossedBookbindersClothThread";
	rename -uid "F9574046-2944-CB92-20D6-76938404D3A7";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothThread0";
	rename -uid "AF3F1F5E-0A4F-2CFE-1806-449D0ECA57C2";
	setAttr ".i2" 0.65;
createNode multDL -n "StockEmbossedBookbindersClothThread1";
	rename -uid "19F61ADA-9C42-A757-0E43-4EB877D413C9";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockEmbossedBookbindersClothWarpSpacing";
	rename -uid "5A86323C-AE4B-427B-133D-278720F11DDA";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockEmbossedBookbindersClothWarp";
	rename -uid "2DB7D908-EF40-DE65-0CEC-D7874E0A53D2";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothFillSpacing";
	rename -uid "F0032823-EE4C-A32A-B0B6-12A783B54AA7";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockEmbossedBookbindersClothFill";
	rename -uid "3740C43B-4248-7412-EB69-01930DC30E83";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternLift0Spacing";
	rename -uid "547C6938-834C-D985-48E0-8295A9C320B8";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternLift0";
	rename -uid "456528DD-144C-AA42-52EF-0C84A3C88202";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternLift1Spacing";
	rename -uid "9E7CF3A9-514F-3F1A-A188-B9A282545DF7";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternLift1";
	rename -uid "9AAE1CE8-694D-41AF-8AA8-1990F0740476";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternShuttleSpacing";
	rename -uid "243680BC-3843-B4CE-2B45-CCBA110606E5";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternShuttle";
	rename -uid "156199F0-0742-7D73-FA6E-F7B87C74DDBE";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockEmbossedBookbindersClothFloatRow";
	rename -uid "4B2CE2E3-2F4E-BC3E-D807-E1A62AE8B39A";
createNode place2dTexture -n "StockEmbossedBookbindersClothEmbossSpacing";
	rename -uid "8B0CCC8C-0C4E-9062-98A0-A1BB841DB601";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockEmbossedBookbindersClothEmboss";
	rename -uid "4D67E841-6A44-B25D-5CC2-7B92485F3BEC";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothCloth";
	rename -uid "1A845FBF-364C-AD2F-F530-5EB7CAF751CB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothCloth0";
	rename -uid "D04DDF73-864A-B11D-FB4D-9D90679EF627";
	setAttr ".i2" 0.29;
createNode multDL -n "StockEmbossedBookbindersClothCloth1";
	rename -uid "18A53853-4845-C3AD-F000-9081FCEC005F";
	setAttr ".i2" 0.71;
createNode blendColors -n "StockEmbossedBookbindersClothStamp";
	rename -uid "9D3D3F6D-5F4F-A2DE-93C7-BE8BDBFC5FE1";
createNode plusMinusAverage -n "StockEmbossedBookbindersClothImpression";
	rename -uid "1E6B298B-3447-44DD-54FD-C79F1346F288";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothImpression0";
	rename -uid "1DF7E6DD-4D46-8E21-7784-27AC98B0D69A";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEmbossedBookbindersClothImpression1";
	rename -uid "A5F505A6-7C4B-B58B-DF12-DE9F994D8F61";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedBookbindersClothImpression2";
	rename -uid "3F191A42-AB4C-7485-9AE2-A4A701F475BA";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEmbossedBookbindersClothImpression3";
	rename -uid "D8D4D31C-9C49-E2C9-3D1C-899842FA72D5";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothContact";
	rename -uid "AFE950EF-4D4B-8BC3-FF55-29A524225ED3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothContact0";
	rename -uid "003B61D6-B943-CDF8-A266-4B875BA0DE6D";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEmbossedBookbindersClothContact1";
	rename -uid "79EA7ED1-6B49-C23C-F3EF-16ACA3B04D53";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedBookbindersClothContact2";
	rename -uid "C29AC850-D34F-FDE8-4EF0-229E35939187";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEmbossedBookbindersClothContact3";
	rename -uid "A156C307-C14A-70D5-9CB7-9AA5287943F4";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothSizing";
	rename -uid "D27D2FF0-F047-1827-2432-C89FD2CA377F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothSizing0";
	rename -uid "0F0494C9-A846-8655-7757-93A7ECC04287";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEmbossedBookbindersClothSizing1";
	rename -uid "1B57A5A0-944F-74D3-CFBD-998F5BE7341A";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEmbossedBookbindersClothSizing2";
	rename -uid "7997AE81-AF48-3862-6838-C685F6E4E5A7";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEmbossedBookbindersClothSizing3";
	rename -uid "0B13C02F-CE41-41A4-19D8-6B8928865B0E";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEmbossedBookbindersClothPigment";
	rename -uid "26089D5D-2F4F-C39B-5871-FE815E8A60A4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0080231931 0.0091340588 0.016807375 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.023153367 0.031896032 0.059511237 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.052860647 0.066625938 0.12213878 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.13843161 0.16513219 0.28314874 ;
createNode ramp -n "StockEmbossedBookbindersClothScatter";
	rename -uid "8C4809B6-4F40-2D47-19B7-768F0FF8D2BC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.505 0.505 0.505 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
createNode ramp -n "StockEmbossedBookbindersClothSection";
	rename -uid "D1CA849A-1144-A60E-1897-C890701DDDFA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockEmbossedBookbindersClothStrike";
	rename -uid "32355261-444C-1FF5-D3EA-7F9FB2080192";
	setAttr ".bd" 0.037000000476837158;
createNode aiStandardSurface -n "StockEmbossedBookbindersCloth";
	rename -uid "43CB590A-7B48-1FCE-72B4-A2BA41205BBA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.4 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.10999999940395355;
	setAttr ".sheen_roughness" 0.47049999237060547;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.34999999403953552;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton plain cloth, starch, pigment\", \"family\": \"binding cloth\", \"finish\": \"steam embossing\", \"key\": \"EmbossedBookbindersCloth\", \"name\": \"Embossed bookbinders cloth\", \"profile\": {\"chartCm\": [3.4, 3.4, 0.037], \"coat\": 0.17, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [8, 8, 0], \"palette\": [\"161823\", \"2a3245\", \"414962\", \"687191\"], \"repeat\": \"paired placements\", \"roughRange\": [0.35, 0.66], \"section\": \"wrap\", \"sheen\": 0.11, \"technique\": \"bookgrain\"}, \"source\": \"\", \"structure\": \"loose diagonal grain stamped over filled cotton\"}";
createNode shadingEngine -n "StockEmbossedBookbindersClothSG";
	rename -uid "B3EE362B-1D4C-C94F-D07A-57BA7F343314";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "151C4D3D-D54F-951D-964E-1D8D87D7839E";
createNode polyPlane -n "polyPlane12";
	rename -uid "6078C2C8-F942-4C3F-6ED3-FDA6FC6C1A33";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex37";
	rename -uid "D840337F-454C-2FDF-A53B-F1BFAC1A201D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.272 0 ;
	setAttr ".rs" 1872322574;
createNode polyMoveVertex -n "polyMoveVertex38";
	rename -uid "CF9BCB58-F242-0D9A-74C4-1B80EE40B68F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.12239999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.27200001 1.7 ;
	setAttr ".rs" 1628353932;
createNode polyMoveVertex -n "polyMoveVertex39";
	rename -uid "F72B626A-A042-0567-CD8B-95B617DF62E5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0408 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1224 1.4166667 ;
	setAttr ".rs" 1796547658;
createNode polyMoveVertex -n "polyMoveVertex40";
	rename -uid "24B9AFE6-6C4F-4232-668A-76A388CA1451";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0204 0 ;
	setAttr ".pvt" -type "float3" 0 -0.040800001 1.1333334 ;
	setAttr ".rs" 1502758451;
createNode polyMoveVertex -n "polyMoveVertex41";
	rename -uid "7E20E086-8F4F-D8CA-6DA3-5CA9A4A2DAD4";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.061199999999999991 0 ;
	setAttr ".pvt" -type "float3" 0 0.020400001 -1.1333332 ;
	setAttr ".rs" 835468979;
createNode polyMoveVertex -n "polyMoveVertex42";
	rename -uid "7AFC7CD1-6445-98B7-B83A-B1B834A6F0F9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11900000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 0.0612 -1.4166665 ;
	setAttr ".rs" 2008381502;
createNode multiplyDivide -n "StockEmbossedBookbindersClothReading";
	rename -uid "6D6FD7CA-3943-71AA-0A72-1AA6EE684F31";
	setAttr ".i1" -type "float3" 0.030304058 0.65887254 1 ;
createNode fractal -n "StockNeedlepointCanvasFormation";
	rename -uid "22520471-8C41-2F6B-9D19-9D9CFEC0E671";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockNeedlepointCanvasFormationChart";
	rename -uid "5E6AE002-534B-0B34-AEC8-FD998C4A7DAC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.8465483 1.91944 ;
createNode fractal -n "StockNeedlepointCanvasStriation";
	rename -uid "C48A579D-014C-7775-5D64-CEB457914356";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockNeedlepointCanvasStriationChart";
	rename -uid "EBF1AC20-1441-BF0B-2777-E6A52FC05B85";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 3.2931893 2.220612 ;
createNode fractal -n "StockNeedlepointCanvasFibreTips";
	rename -uid "ECD0EA3B-AB4C-1771-BB31-47B37E79AE28";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockNeedlepointCanvasFibreTipsChart";
	rename -uid "87893334-574E-14CE-DF4A-EF89207156E3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 70 80 ;
	setAttr ".of" -type "float2" 3.7398303 2.5217841 ;
createNode place2dTexture -n "StockNeedlepointCanvasLoomEndSpacing";
	rename -uid "A55B0625-CD4F-78AC-D5E6-C6B9EEE6FBAF";
	setAttr ".re" -type "float2" 70 1 ;
createNode ramp -n "StockNeedlepointCanvasLoomEnd";
	rename -uid "EC19AED9-FB44-B64F-1CCC-BD8BEC87C1FB";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasLoomPickSpacing";
	rename -uid "98F8CBC1-884C-EE74-D126-A9A7DA11796F";
	setAttr ".re" -type "float2" 1 80 ;
createNode ramp -n "StockNeedlepointCanvasLoomPick";
	rename -uid "1490F334-044B-6AEF-1D34-819A072FD567";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift0Spacing";
	rename -uid "EB8B099D-F84E-0C4C-44E1-909141C9FBAD";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift0";
	rename -uid "21C7EE24-9644-A368-88D0-DD9E3E5F6ACB";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift1Spacing";
	rename -uid "960F9D34-3E44-E8B5-9E27-3EBF18F31247";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift1";
	rename -uid "84A82AE9-B146-6A2D-FAB0-B2A38582B6A9";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift2Spacing";
	rename -uid "28810751-0B4D-2EAC-2764-ABA8E007C54C";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift2";
	rename -uid "972985A9-6746-B68A-31CA-34B5CA818749";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift3Spacing";
	rename -uid "20FA78D1-1C46-DE10-3926-80B5175D72CE";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift3";
	rename -uid "CEFD3102-D643-6BCA-7988-E0A6B81E9818";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillShuttleSpacing";
	rename -uid "9EB90D08-CC4F-4826-1B66-7080D438976C";
	setAttr ".re" -type "float2" 1 20 ;
createNode ramp -n "StockNeedlepointCanvasTwillShuttle";
	rename -uid "A9443AA4-7C41-0E6A-3B71-5F9189794735";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockNeedlepointCanvasFloat";
	rename -uid "524F72AC-2E43-37C3-CE43-008A0CDBE3DF";
createNode plusMinusAverage -n "StockNeedlepointCanvasThread";
	rename -uid "630F8ADC-0648-48EB-991C-719DE4762569";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasThread0";
	rename -uid "6AA21AE8-E04A-A008-9336-7EB56B3BBE97";
	setAttr ".i2" 0.65;
createNode multDL -n "StockNeedlepointCanvasThread1";
	rename -uid "7A598BB0-C642-EBA5-C69D-B19CCD676E9A";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockNeedlepointCanvasWarpSpacing";
	rename -uid "A2168B43-D547-E0A2-6595-D6BFD6F863DB";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockNeedlepointCanvasWarp";
	rename -uid "24B46B65-A145-F5FD-9CEA-C0B289A4601B";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasFillSpacing";
	rename -uid "3B92C20C-3448-BDEC-2CA8-FEAF31C1B252";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockNeedlepointCanvasFill";
	rename -uid "D0E8BBA1-B841-9682-7100-46AC43E8312D";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternLift0Spacing";
	rename -uid "609D9151-F74C-3F0A-47B9-7793774F0194";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockNeedlepointCanvasPatternLift0";
	rename -uid "BC2A2D40-8347-5859-65B5-67837028CB57";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternLift1Spacing";
	rename -uid "0AEE59EA-6B4F-09BB-2BBC-D289BBEBBEB0";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockNeedlepointCanvasPatternLift1";
	rename -uid "73B93FCD-9443-058E-2D71-2EB3AFA4F9AC";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternShuttleSpacing";
	rename -uid "95EB50F1-D743-29E8-8AD8-D593A20B09C3";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockNeedlepointCanvasPatternShuttle";
	rename -uid "1BCE8E99-0D4E-ACB3-2FA5-17B97EE4CB1F";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockNeedlepointCanvasFloatRow";
	rename -uid "934A3596-E246-0BF2-746D-808447AC4049";
createNode place2dTexture -n "StockNeedlepointCanvasEmbossSpacing";
	rename -uid "53E8DF67-3B4A-B28A-3B1E-ACB9031FD120";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockNeedlepointCanvasEmboss";
	rename -uid "549F135A-6F42-394D-4880-D9BDC5164B01";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode plusMinusAverage -n "StockNeedlepointCanvasCrossed";
	rename -uid "43C04AF6-EA4A-E2F6-99B3-8D9AEE400817";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasCrossed0";
	rename -uid "C1E57B25-1C4A-EADA-7262-E3B8AEEBF575";
	setAttr ".i2" 0.5;
createNode multDL -n "StockNeedlepointCanvasCrossed1";
	rename -uid "6E121A03-9A4E-2AB0-D1DC-55803E34310F";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "StockNeedlepointCanvasPaired";
	rename -uid "64853E5B-C045-571C-013E-8A90EBD8470D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasPaired0";
	rename -uid "CC6F873E-6344-313A-1DB6-91ACEB54CC27";
	setAttr ".i2" 0.61;
createNode multDL -n "StockNeedlepointCanvasPaired1";
	rename -uid "6AD20893-794F-7F97-C5E3-F582985A483B";
	setAttr ".i2" 0.39;
createNode plusMinusAverage -n "StockNeedlepointCanvasImpression";
	rename -uid "54EC965B-404E-B19B-EED2-60964E78F4A0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasImpression0";
	rename -uid "F0552410-184A-7AB9-D6DD-D69DF09B3962";
	setAttr ".i2" 0.7;
createNode multDL -n "StockNeedlepointCanvasImpression1";
	rename -uid "C5D40CA3-2D4D-4832-3EEB-DEA4965C93C8";
	setAttr ".i2" 0.14;
createNode multDL -n "StockNeedlepointCanvasImpression2";
	rename -uid "4E9DF4AD-7F47-0D06-52A3-F1B34CCB4F6C";
	setAttr ".i2" 0.1;
createNode multDL -n "StockNeedlepointCanvasImpression3";
	rename -uid "D5B5F349-BE46-6BD7-A5A5-F9A9F44EEB2E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockNeedlepointCanvasContact";
	rename -uid "040F8990-2A4C-D28F-8F97-1D8DFF9AF1C0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasContact0";
	rename -uid "D29A83D2-D94B-6EF2-AFB8-11A1B7CA9A51";
	setAttr ".i2" 0.66;
createNode multDL -n "StockNeedlepointCanvasContact1";
	rename -uid "F38DF680-624D-1A00-DF66-BEB1D199531A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockNeedlepointCanvasContact2";
	rename -uid "1042389E-D044-2551-E7BC-DD90A9B0C845";
	setAttr ".i2" 0.17;
createNode multDL -n "StockNeedlepointCanvasContact3";
	rename -uid "6D3C5CBB-BD4A-234D-FAB2-EB8C7EA5AAF6";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockNeedlepointCanvasSizing";
	rename -uid "61D75FA7-5749-AD78-CDFC-7CA0ADE3B61C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasSizing0";
	rename -uid "5C296697-444C-F635-1243-5BBC669C6554";
	setAttr ".i2" 0.56;
createNode multDL -n "StockNeedlepointCanvasSizing1";
	rename -uid "CE2F1576-934F-2311-6DE1-02AC1EF7C1E7";
	setAttr ".i2" 0.23;
createNode multDL -n "StockNeedlepointCanvasSizing2";
	rename -uid "D69CFFF8-7242-FA7D-0987-9D83E9306678";
	setAttr ".i2" 0.13;
createNode multDL -n "StockNeedlepointCanvasSizing3";
	rename -uid "FCB2D3E1-D149-6900-48B2-9597BB7F45DE";
	setAttr ".i2" 0.08;
createNode ramp -n "StockNeedlepointCanvasPigment";
	rename -uid "D969CB81-F64C-7A9E-96C8-E5B4401BAC65";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.08021982 0.043735031 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.29177064 0.22322796 0.13563333 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.47932017 0.40197778 0.2704978 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.7011019 0.60382736 0.41788507 ;
createNode ramp -n "StockNeedlepointCanvasScatter";
	rename -uid "C2414870-9C4B-440F-7D6B-80AC97EE33CA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
createNode ramp -n "StockNeedlepointCanvasSection";
	rename -uid "AAE233EC-7D45-357E-1FBC-1A80345E040A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode ramp -n "StockNeedlepointCanvasOpacity";
	rename -uid "6083E0ED-3A4A-4469-1478-71881EA1FBB1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.0060000001 0.0060000001 0.0060000001 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.54000002145767212;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode bump2d -n "StockNeedlepointCanvasStrike";
	rename -uid "51B5AD63-7C44-42F3-3AA0-5FA01CC6B204";
	setAttr ".bd" 0.064000003039836884;
createNode aiStandardSurface -n "StockNeedlepointCanvas";
	rename -uid "4E8B6734-0045-6C40-7FEA-D588FD59983C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.3 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.14000000059604645;
	setAttr ".sheen_roughness" 0.4869999885559082;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".coat_roughness" 0.61000001430511475;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"paired flax warp and weft\", \"family\": \"embroidery ground\", \"finish\": \"starched\", \"key\": \"NeedlepointCanvas\", \"name\": \"Needlepoint canvas\", \"profile\": {\"chartCm\": [2.6, 2.3, 0.064], \"coat\": 0.01, \"coverage\": 0.66, \"detail\": \"woven\", \"formation\": [8, 8, 0], \"palette\": [\"64503b\", \"938267\", \"b8aa8e\", \"daccad\"], \"repeat\": \"paired placements\", \"roughRange\": [0.61, 0.87], \"section\": \"wrap\", \"sheen\": 0.14, \"technique\": \"duo\"}, \"source\": \"\", \"structure\": \"paired open mesh with crossing selvage ribs\"}";
createNode shadingEngine -n "StockNeedlepointCanvasSG";
	rename -uid "0912BD81-4740-3406-0C52-C9A7AE3B8D91";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "997F3E78-E340-26AE-DE5F-148F6BD93392";
createNode polyPlane -n "polyPlane13";
	rename -uid "972AE521-2F41-46E2-60E2-608D3E518EA3";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex43";
	rename -uid "D78B6F54-A04F-219A-2453-7E88CC00B3F2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.184 0 ;
	setAttr ".rs" 1300555129;
createNode polyMoveVertex -n "polyMoveVertex44";
	rename -uid "3870F0BF-FE47-BAC2-D56D-B3B880C427CB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.082799999999999985 0 ;
	setAttr ".pvt" -type "float3" 0 -0.184 1.15 ;
	setAttr ".rs" 777537160;
createNode polyMoveVertex -n "polyMoveVertex45";
	rename -uid "3A3EEACB-B148-870E-AF4B-E4A3CA42AD65";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0276 0 ;
	setAttr ".pvt" -type "float3" 0 -0.082800001 0.95833331 ;
	setAttr ".rs" 1158609448;
createNode polyMoveVertex -n "polyMoveVertex46";
	rename -uid "697B4F21-974C-52A8-C4D2-6D982E37D185";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0138 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0276 0.76666665 ;
	setAttr ".rs" 977225980;
createNode polyMoveVertex -n "polyMoveVertex47";
	rename -uid "58FA5B56-1149-3F6A-B232-BD914B4F4EC5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.041399999999999992 0 ;
	setAttr ".pvt" -type "float3" 0 0.0138 -0.76666665 ;
	setAttr ".rs" 862593325;
createNode polyMoveVertex -n "polyMoveVertex48";
	rename -uid "6FCB9C09-884B-2ACC-ADBE-B28DCA38AA2B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0805 0 ;
	setAttr ".pvt" -type "float3" 0 0.0414 -0.95833337 ;
	setAttr ".rs" 516311025;
createNode multiplyDivide -n "StockNeedlepointCanvasReading";
	rename -uid "E50F4EF2-2E48-44E5-3F07-3F9CAE54E22D";
createNode fractal -n "StockBerlinWoolWorkFormation";
	rename -uid "09B84AAA-1D48-B2AC-13C2-E4B79BE97E18";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockBerlinWoolWorkFormationChart";
	rename -uid "7EE5CF2E-2F49-0D8C-AEB8-27A91B0163D9";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.3741255 1.6008834 ;
createNode fractal -n "StockBerlinWoolWorkStriation";
	rename -uid "81444ECE-4240-13B9-983E-BCAAEBEC6967";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBerlinWoolWorkStriationChart";
	rename -uid "953C4014-1A47-B6F9-177C-63833BDB1379";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 2.8207664 1.9020554 ;
createNode fractal -n "StockBerlinWoolWorkFibreTips";
	rename -uid "9440BA3C-2B40-8DF4-2FDC-BBB18753859B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBerlinWoolWorkFibreTipsChart";
	rename -uid "D172E643-8542-6B3C-0D2F-23BC973C3D5D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 108 28 ;
	setAttr ".of" -type "float2" 3.2674074 2.2032273 ;
createNode place2dTexture -n "StockBerlinWoolWorkGuardHairSpacing";
	rename -uid "C8F06425-7D4D-A66D-4BDB-91B3D289CD71";
	setAttr ".re" -type "float2" 108 1 ;
createNode ramp -n "StockBerlinWoolWorkGuardHair";
	rename -uid "811FF0DF-7340-98ED-30EE-66B516E3BFD7";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode fractal -n "StockBerlinWoolWorkUndercoat";
	rename -uid "EAD94D5E-E445-849E-7B36-FCA2C520D7BF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockBerlinWoolWorkUndercoatChart";
	rename -uid "3F81004B-BD49-D31E-BB73-82810D3A4F35";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 78 46 ;
	setAttr ".of" -type "float2" 3.7140486 2.5043993 ;
createNode plusMinusAverage -n "StockBerlinWoolWorkPoints";
	rename -uid "87CBB535-C446-78DA-E9B7-2896D622D7F9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBerlinWoolWorkPoints0";
	rename -uid "E9E27CE0-334D-4F8D-9F20-41A5AA54CD72";
	setAttr ".i2" 0.57;
createNode multDL -n "StockBerlinWoolWorkPoints1";
	rename -uid "6C793B2B-7D48-D264-1744-C9BCD57FD655";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockBerlinWoolWorkCombDirection";
	rename -uid "5869B8FF-5347-56BE-BF31-81A2B6E0C4C3";
createNode place2dTexture -n "StockBerlinWoolWorkWarpSpacing";
	rename -uid "ABAC1DF2-5748-E495-4E41-7F8259852738";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockBerlinWoolWorkWarp";
	rename -uid "5C7C9981-7E4A-7538-ACDF-17983C9771DF";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkFillSpacing";
	rename -uid "C2D4BF90-FD43-BE12-621F-0A9EC8759654";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockBerlinWoolWorkFill";
	rename -uid "AAD4BB84-AB40-2254-D695-8DA9B98FD27E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift0Spacing";
	rename -uid "2DB1A03B-6847-1855-E536-D1990B0E87ED";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift0";
	rename -uid "05B2F08E-5141-5FC6-E90B-B4AED86448A2";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift1Spacing";
	rename -uid "00F67050-BB4C-96D0-FB5F-478A03FE8CA5";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift1";
	rename -uid "30089E8F-6D4C-F601-5FB4-ACB319E90729";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift2Spacing";
	rename -uid "0C91E083-5E47-BBCD-D965-F5A0B6383C4F";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift2";
	rename -uid "D14844A2-0248-DCE8-41AA-C5823A3F9ADF";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift3Spacing";
	rename -uid "1F23B147-FB41-0A09-B521-4992B505C93B";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift3";
	rename -uid "A8D12A1A-9D4A-EFAF-F86F-AB9EA64C7755";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternShuttleSpacing";
	rename -uid "C27B0911-E34F-841E-3D97-86861A3BA136";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockBerlinWoolWorkPatternShuttle";
	rename -uid "58B54B42-5B40-19D5-4E67-279D3E2EC458";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockBerlinWoolWorkFloatRow";
	rename -uid "8A45809F-904C-A4C2-C632-BEA137193B9B";
createNode place2dTexture -n "StockBerlinWoolWorkEmbossSpacing";
	rename -uid "F1E4ECE4-8342-D5F6-FB30-838674E559EB";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockBerlinWoolWorkEmboss";
	rename -uid "6AB13024-2048-47D5-CDF7-C0B77B9BA4E2";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkTentLoopSpacing";
	rename -uid "32150776-1D45-9E31-BF5E-5BAD9D25F469";
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockBerlinWoolWorkTentLoop";
	rename -uid "706D62D0-C942-3593-C9D9-EDBFF08AF9C2";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode plusMinusAverage -n "StockBerlinWoolWorkNeedle";
	rename -uid "4B55AF35-B941-3514-5385-E0B591AC4141";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBerlinWoolWorkNeedle0";
	rename -uid "B071A67F-744F-4297-78C8-FABB5BF8C401";
	setAttr ".i2" 0.69;
createNode multDL -n "StockBerlinWoolWorkNeedle1";
	rename -uid "80B0BDB1-3448-5853-E9AA-309F571CEBC6";
	setAttr ".i2" 0.31;
createNode blendColors -n "StockBerlinWoolWorkWoolColour";
	rename -uid "D8701572-B746-3D2C-67F4-1FBDE1D9671F";
createNode blendColors -n "StockBerlinWoolWorkSloping";
	rename -uid "FC9662FF-6C49-1013-6B47-28954B414BE6";
createNode plusMinusAverage -n "StockBerlinWoolWorkImpression";
	rename -uid "16B92FCD-9F47-216A-E160-DABAD931C4E1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkImpression0";
	rename -uid "D0DC664C-624E-0A2B-CF9B-5C8EE7BA3AAB";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBerlinWoolWorkImpression1";
	rename -uid "C68B59B4-4148-ADFB-4F96-EBBC34B98FBD";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBerlinWoolWorkImpression2";
	rename -uid "C60A8196-D84E-9C18-95CF-0284AE642D34";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBerlinWoolWorkImpression3";
	rename -uid "EF2A05EC-2B4A-CDD2-D83B-E6A7B7131A5B";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBerlinWoolWorkContact";
	rename -uid "7B568248-6246-076F-1905-8BAB4B8D2F38";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkContact0";
	rename -uid "3EB4C53D-0541-E508-591B-838425F68778";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBerlinWoolWorkContact1";
	rename -uid "8BEFCC1C-8448-F4E8-FFC0-189CACC5AEA1";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBerlinWoolWorkContact2";
	rename -uid "28E207F9-E44C-D143-CCF5-F7A78AED6A14";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBerlinWoolWorkContact3";
	rename -uid "81E614C1-8A42-26A0-CA43-3DA3DD41EE31";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBerlinWoolWorkSizing";
	rename -uid "8FE60129-2444-F0AD-3210-1896896DA6A9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkSizing0";
	rename -uid "52A5CE01-6244-E31F-91A4-589A7D6090EE";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBerlinWoolWorkSizing1";
	rename -uid "E2024A20-B941-21D3-E16C-488663697ED7";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBerlinWoolWorkSizing2";
	rename -uid "A1504895-634B-6A7D-CA46-A8BF7F0A3196";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBerlinWoolWorkSizing3";
	rename -uid "5E40EBC8-C641-8127-F7EF-56B6EADCFC6A";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBerlinWoolWorkPigment";
	rename -uid "8D81057F-3244-5481-1163-D5A0FCB7182A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.025186859 0.014443844 0.022173885 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.11697067 0.036889449 0.054480277 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.39675522 0.13013647 0.11697067 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.57112485 0.3277781 0.15592647 ;
createNode ramp -n "StockBerlinWoolWorkScatter";
	rename -uid "6BC6E97E-6842-69C2-A2A4-4AA2F58B2CFC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.78500003 0.78500003 0.78500003 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.63 0.63 0.63 ;
createNode ramp -n "StockBerlinWoolWorkSection";
	rename -uid "E373D91B-4B4C-18A1-352E-C2BA502A59B7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockBerlinWoolWorkStrike";
	rename -uid "8F08741F-104B-2969-3975-25914F64D11D";
	setAttr ".bd" 0.12300000339746475;
createNode aiStandardSurface -n "StockBerlinWoolWork";
	rename -uid "79D2647E-4A49-47C8-1616-169C1FFD308D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.5 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.5 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.69999998807907104;
	setAttr ".sheen_roughness" 0.79500001668930054;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.62999999523162842;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"dyed wool, linen mesh\", \"family\": \"embroidery\", \"finish\": \"unclipped wool surface\", \"key\": \"BerlinWoolWork\", \"name\": \"Berlin wool work\", \"profile\": {\"chartCm\": [3.5, 3.5, 0.123], \"coat\": 0.02, \"coverage\": 1.0, \"detail\": \"tufts\", \"formation\": [8, 8, 0], \"palette\": [\"2c2029\", \"603642\", \"a96560\", \"c79b6e\"], \"repeat\": \"paired placements\", \"roughRange\": [0.63, 0.94], \"section\": \"wrap\", \"sheen\": 0.7, \"technique\": \"tent\"}, \"source\": \"\", \"structure\": \"alternating sloped tent stitches over doubled square ground\"}";
createNode shadingEngine -n "StockBerlinWoolWorkSG";
	rename -uid "A40903E3-D840-51DD-3CBC-419364434860";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "7B28AF9B-7E49-94C1-2DBB-858146A119D1";
createNode polyPlane -n "polyPlane14";
	rename -uid "9DCAD27C-1547-DB31-145B-6F9C7519318A";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex49";
	rename -uid "4E0EE8DA-0141-AF2B-BAB2-6BBB374E7598";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.28 0 ;
	setAttr ".rs" 178391661;
createNode polyMoveVertex -n "polyMoveVertex50";
	rename -uid "2D2730FF-8243-84B4-D5C7-2E86BB8E7F71";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.126 0 ;
	setAttr ".pvt" -type "float3" 0 -0.28 1.75 ;
	setAttr ".rs" 905366802;
createNode polyMoveVertex -n "polyMoveVertex51";
	rename -uid "34C7608C-3347-9D27-89C1-0882D3CE3E8E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.042 0 ;
	setAttr ".pvt" -type "float3" 0 -0.126 1.4583334 ;
	setAttr ".rs" 1014396202;
createNode polyMoveVertex -n "polyMoveVertex52";
	rename -uid "3BDC24DB-CF47-E5E4-0A78-51866A1E6BF1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.021 0 ;
	setAttr ".pvt" -type "float3" 0 -0.041999999 1.1666667 ;
	setAttr ".rs" 622302802;
createNode polyMoveVertex -n "polyMoveVertex53";
	rename -uid "F897DF63-B846-7C6C-1F40-F9BAC7167467";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.063 0 ;
	setAttr ".pvt" -type "float3" 0 0.021 -1.1666665 ;
	setAttr ".rs" 225388517;
createNode polyMoveVertex -n "polyMoveVertex54";
	rename -uid "73F3CF08-AA42-00F9-1256-5E9AE5F59FCB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.12250000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 0.063000001 -1.4583333 ;
	setAttr ".rs" 464653706;
createNode multiplyDivide -n "StockBerlinWoolWorkReading";
	rename -uid "58FF76CA-694D-61B1-CCF1-A6A3D568A412";
	setAttr ".i1" -type "float3" 0.058727633 0.92380369 1 ;
createNode fractal -n "StockGuipureInsertionFormation";
	rename -uid "690FEA4F-D74E-68D6-33EE-2FA8130E9A86";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockGuipureInsertionFormationChart";
	rename -uid "E5DD3C14-5041-DA74-5E6A-FCBB2FB6AF9D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.292239 1.5456668 ;
createNode fractal -n "StockGuipureInsertionStriation";
	rename -uid "5BCA31D7-1949-5CCB-E232-C98B5C648514";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGuipureInsertionStriationChart";
	rename -uid "B86AC252-BE4E-A611-5A61-88AEE9BBDA74";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 2.7388799 1.8468388 ;
createNode fractal -n "StockGuipureInsertionFibreTips";
	rename -uid "484B1F13-F64B-9F8E-CACA-BAB5FB7B197A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGuipureInsertionFibreTipsChart";
	rename -uid "5B424C68-3A49-BABF-431D-F2B8C9B33484";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 260 70 ;
	setAttr ".of" -type "float2" 3.1855209 2.1480107 ;
createNode place2dTexture -n "StockGuipureInsertionLoomEndSpacing";
	rename -uid "59ACF116-BE49-9C09-0A79-04B23B9D2BF2";
	setAttr ".re" -type "float2" 261 1 ;
createNode ramp -n "StockGuipureInsertionLoomEnd";
	rename -uid "BE6632A3-144E-ACC0-58E9-A4861FF57262";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionLoomPickSpacing";
	rename -uid "F2F16264-E04F-85E9-A2B4-D59CE2D7E94A";
	setAttr ".re" -type "float2" 1 70 ;
createNode ramp -n "StockGuipureInsertionLoomPick";
	rename -uid "767A0313-9E46-317E-E896-0CB0D0FB6BAC";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift0Spacing";
	rename -uid "731D9EF8-6749-1723-E66C-9AA9DE5E1EE2";
	setAttr ".re" -type "float2" 65 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift0";
	rename -uid "C43F4E91-FB4A-E993-9AF5-C69E401A8946";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift1Spacing";
	rename -uid "94906009-BF48-FA41-416C-41BE286666F1";
	setAttr ".re" -type "float2" 65 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift1";
	rename -uid "D0A79355-5941-B649-850B-ADBE598720CC";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift2Spacing";
	rename -uid "F40F978F-3C4C-D2F3-000A-C2BE195E3512";
	setAttr ".re" -type "float2" 65 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift2";
	rename -uid "035A3B87-1242-4744-DA6D-B09724D5E7F2";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift3Spacing";
	rename -uid "F7627E24-5B4F-2A65-C65E-A2A5CA29FB94";
	setAttr ".re" -type "float2" 65 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift3";
	rename -uid "46DE65AB-3743-824B-A199-359DEFC137CA";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockGuipureInsertionTwillShuttleSpacing";
	rename -uid "F793EACF-B848-1EA3-DFB0-E2AF2BC2FD39";
	setAttr ".re" -type "float2" 1 18 ;
createNode ramp -n "StockGuipureInsertionTwillShuttle";
	rename -uid "AD5A4755-C648-7BF4-0CB4-6AB853440E7D";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockGuipureInsertionFloat";
	rename -uid "C1C66F67-9C45-C8FA-FBEA-8DB019E8B4CB";
createNode plusMinusAverage -n "StockGuipureInsertionThread";
	rename -uid "1AFADAA9-2642-2C72-9B43-CE91F5EE28EE";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGuipureInsertionThread0";
	rename -uid "6EED6253-6C4E-F97B-127F-258C7F2AC1E1";
	setAttr ".i2" 0.65;
createNode multDL -n "StockGuipureInsertionThread1";
	rename -uid "14B0A9CD-494E-7E67-27AD-F3A48814E3FF";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockGuipureInsertionLinksSpacing";
	rename -uid "E1CC4455-F542-AA4A-DFDA-2399A5B3AED3";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "StockGuipureInsertionLinks";
	rename -uid "442D7733-5643-26AD-8532-E9B715F7CBD5";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.61000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[5].ep" 0.7850000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[6].ep" 0.8399999737739563;
	setAttr ".cel[6].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[7].ep" 0.95999997854232788;
	setAttr ".cel[7].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockGuipureInsertionLoopsSpacing";
	rename -uid "B55A3CF1-2B4F-AB03-7C01-3D8C546593FF";
	setAttr ".re" -type "float2" 12 6 ;
createNode ramp -n "StockGuipureInsertionLoops";
	rename -uid "3D838E73-D142-72B6-DA05-8CB92D600896";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionRailsSpacing";
	rename -uid "95376C24-FD4D-BBF9-8C74-64AC5E1FAECA";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockGuipureInsertionRails";
	rename -uid "8D1DB333-004B-87DF-AFE0-D3877B2BED85";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionJoinSpacing";
	rename -uid "8AD92066-0E40-19A9-8E8F-329D1B2B2602";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".of" -type "float2" 0.5 0 ;
createNode ramp -n "StockGuipureInsertionJoin";
	rename -uid "8B36757D-ED46-9C52-4F00-A098FF7973F0";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[3].ep" 0.49000000953674316;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[5].ep" 0.5899999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode ramp -n "StockGuipureInsertionBobbins";
	rename -uid "F7EC3202-7343-E290-11F1-108272EC5FBF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.070000000298023224;
	setAttr ".cel[0].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[2].ep" 0.6600000262260437;
	setAttr ".cel[2].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
createNode plusMinusAverage -n "StockGuipureInsertionTwists";
	rename -uid "DAC61C90-0741-8B68-2A4C-0EA0C2435AF0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGuipureInsertionTwists0";
	rename -uid "18837340-1240-5ED4-90E4-18A3A60C70BC";
	setAttr ".i2" 0.57;
createNode multDL -n "StockGuipureInsertionTwists1";
	rename -uid "879850DD-F343-3C24-A705-B9A396DACD46";
	setAttr ".i2" 0.43;
createNode condition -n "StockGuipureInsertionPair";
	rename -uid "9CA67962-E243-E1CF-F630-308B34574ED3";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockGuipureInsertionGarnish";
	rename -uid "7015DFD5-7645-9812-5C8F-538DC6F2702A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGuipureInsertionGarnish0";
	rename -uid "C0CD5660-0942-070C-D68D-7CAD07F82818";
	setAttr ".i2" 0.6;
createNode multDL -n "StockGuipureInsertionGarnish1";
	rename -uid "4EA232A7-194F-AB0F-D54F-769B03803C30";
	setAttr ".i2" 0.4;
createNode condition -n "StockGuipureInsertionLattice";
	rename -uid "D282B089-394B-7596-A96E-EE862BD12952";
	setAttr ".op" 2;
createNode blendColors -n "StockGuipureInsertionButtonhole";
	rename -uid "D410BC95-1A47-7D50-0860-689BA0513528";
createNode plusMinusAverage -n "StockGuipureInsertionImpression";
	rename -uid "58BBBC44-B74E-CEEC-F1B0-618E940713D2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionImpression0";
	rename -uid "654AE8EE-9C40-42EA-613B-FCAB85F34DB3";
	setAttr ".i2" 0.7;
createNode multDL -n "StockGuipureInsertionImpression1";
	rename -uid "17B951BE-E845-9A97-1744-078FFE4281B4";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGuipureInsertionImpression2";
	rename -uid "53A92A46-F04A-71C2-C63D-5C806644F367";
	setAttr ".i2" 0.1;
createNode multDL -n "StockGuipureInsertionImpression3";
	rename -uid "33BC916F-184E-8382-799C-70A2E85215B2";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockGuipureInsertionContact";
	rename -uid "55F98C76-F249-B7F6-5DD7-30BB28B6720C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionContact0";
	rename -uid "6F4EE40E-9547-0BBC-86BE-36B89789983D";
	setAttr ".i2" 0.66;
createNode multDL -n "StockGuipureInsertionContact1";
	rename -uid "151B01E6-5F47-48F9-8694-D4B6444DA5EE";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGuipureInsertionContact2";
	rename -uid "338D8B1A-084E-403D-2209-E1A55E6529BC";
	setAttr ".i2" 0.17;
createNode multDL -n "StockGuipureInsertionContact3";
	rename -uid "31FFBC8E-6D44-DAF6-C914-17B509A05FB8";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockGuipureInsertionSizing";
	rename -uid "3191816A-264F-83E6-E385-0A90C630B580";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionSizing0";
	rename -uid "F8476BAF-1644-F53F-760E-CDA7854BE773";
	setAttr ".i2" 0.56;
createNode multDL -n "StockGuipureInsertionSizing1";
	rename -uid "7BDC2667-FF4D-2B07-523E-8BB61F7D0433";
	setAttr ".i2" 0.23;
createNode multDL -n "StockGuipureInsertionSizing2";
	rename -uid "B55B022C-FB43-48D8-468F-2D905AC662C4";
	setAttr ".i2" 0.13;
createNode multDL -n "StockGuipureInsertionSizing3";
	rename -uid "B4BD9072-7A46-F4FB-FB2A-E8BF838C5D67";
	setAttr ".i2" 0.08;
createNode ramp -n "StockGuipureInsertionPigment";
	rename -uid "F51B43F8-E44A-950E-3D93-B6A96D597EFA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.14412847 0.10461649 0.068478167 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.36130679 0.32314321 0.25015828 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.64447969 0.52099556 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.88792312 0.838799 0.72305512 ;
createNode ramp -n "StockGuipureInsertionScatter";
	rename -uid "0977C4A5-A847-9E2E-39D5-11B5F0C7A747";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.745 0.745 0.745 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
createNode ramp -n "StockGuipureInsertionSection";
	rename -uid "7291BF19-0F4F-E97A-FD26-FF8637798549";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode ramp -n "StockGuipureInsertionOpacity";
	rename -uid "2F6FCCE2-354B-50DC-2499-0FBFD5CE56A5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.0060000001 0.0060000001 0.0060000001 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.54000002145767212;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode bump2d -n "StockGuipureInsertionStrike";
	rename -uid "BEF5EA64-EB40-F1EE-BCC9-3698AD5905AE";
	setAttr ".bd" 0.089000001549720764;
createNode aiStandardSurface -n "StockGuipureInsertion";
	rename -uid "C4D0DC98-5748-FAAE-FF77-72A4E5A59D18";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.36000001430511475;
	setAttr ".sheen_roughness" 0.60799998044967651;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.60000002384185791;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton cord, buttonhole stitching\", \"family\": \"trimming\", \"finish\": \"corded\", \"key\": \"GuipureInsertion\", \"name\": \"Guipure insertion\", \"profile\": {\"chartCm\": [5.8, 2.9, 0.089], \"coat\": 0.0, \"coverage\": 0.55, \"detail\": \"braid\", \"formation\": [4, 2, 0], \"palette\": [\"6a5b4a\", \"a29a89\", \"d9d2bf\", \"f2ecdd\"], \"repeat\": \"paired placements\", \"roughRange\": [0.6, 0.89], \"section\": \"wrap\", \"sheen\": 0.36, \"technique\": \"picot\"}, \"source\": \"\", \"structure\": \"linked raised coils joined by paired bars over openwork\"}";
createNode shadingEngine -n "StockGuipureInsertionSG";
	rename -uid "591A9B06-AD4A-4B8D-442C-D39E5CBC4C5B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "C651BC3E-684A-426F-D1C9-C7BAB8D1A1AF";
createNode polyPlane -n "polyPlane15";
	rename -uid "7FA6CBDF-DA44-D3A9-CD33-088573BF41DB";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex55";
	rename -uid "AA3ED78F-5A45-2098-0A79-9E87679819A8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.23199999999999998 0 ;
	setAttr ".rs" 1722288915;
createNode polyMoveVertex -n "polyMoveVertex56";
	rename -uid "0CAC4D12-1245-39C1-0748-2C935D46F121";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.10439999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 -0.23199999 1.45 ;
	setAttr ".rs" 1132697815;
createNode polyMoveVertex -n "polyMoveVertex57";
	rename -uid "FB4C75F7-434C-08E1-33AD-CE8CEA33A398";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0348 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1044 1.2083334 ;
	setAttr ".rs" 1436246176;
createNode polyMoveVertex -n "polyMoveVertex58";
	rename -uid "8C9A77B2-BA46-9DE0-960A-87B23C34E2BE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0174 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0348 0.9666667 ;
	setAttr ".rs" 1854627745;
createNode polyMoveVertex -n "polyMoveVertex59";
	rename -uid "2A16AE7F-B847-0C60-CAD7-82B25271AB64";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.052199999999999996 0 ;
	setAttr ".pvt" -type "float3" 0 0.0174 -0.9666667 ;
	setAttr ".rs" 523481851;
createNode polyMoveVertex -n "polyMoveVertex60";
	rename -uid "3FA491FB-6D42-95A2-42E1-59BA54D58DC6";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.1015 0 ;
	setAttr ".pvt" -type "float3" 0 0.052200001 -1.2083333 ;
	setAttr ".rs" 1528040468;
createNode multiplyDivide -n "StockGuipureInsertionReading";
	rename -uid "2BED39FC-5A43-DB14-E527-EDAE0091F610";
createNode fractal -n "StockElasticBootGussetFormation";
	rename -uid "F18543C8-274A-402C-01EB-15A86D60CB78";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockElasticBootGussetFormationChart";
	rename -uid "A4447BE4-C84D-D847-E65A-C89A1AA4020A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 3.7787957 2.5480585 ;
createNode fractal -n "StockElasticBootGussetStriation";
	rename -uid "EF2A1E73-8641-DC01-ADD2-3B8D91C5AE7E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElasticBootGussetStriationChart";
	rename -uid "FBDE859F-4744-CF91-74F6-C9B912BAE88C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 16 22 ;
	setAttr ".of" -type "float2" 4.2254367 2.8492305 ;
createNode fractal -n "StockElasticBootGussetFibreTips";
	rename -uid "94C9F61A-2B43-29CA-02C1-77ACEBCD66C2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElasticBootGussetFibreTipsChart";
	rename -uid "4484B06C-0744-ECEA-5FA0-FBA9D0AEA35A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 76 112 ;
	setAttr ".of" -type "float2" 4.6720777 3.1504025 ;
createNode place2dTexture -n "StockElasticBootGussetLoomEndSpacing";
	rename -uid "262C9290-ED46-F133-5392-2AA4391265EB";
	setAttr ".re" -type "float2" 76 1 ;
createNode ramp -n "StockElasticBootGussetLoomEnd";
	rename -uid "C0454314-3445-8299-A4A7-3399169DE029";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockElasticBootGussetLoomPickSpacing";
	rename -uid "39CF8483-1542-5A94-A4D4-3A82A8A428B0";
	setAttr ".re" -type "float2" 1 112 ;
createNode ramp -n "StockElasticBootGussetLoomPick";
	rename -uid "942370B9-B148-E55E-F1CC-48B6699DF930";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift0Spacing";
	rename -uid "E5D2F3EF-E84C-6563-E73D-E3A6EC76EDC2";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift0";
	rename -uid "AE609C3D-9E4C-5229-3579-26A4FBB1858D";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift1Spacing";
	rename -uid "49DB84D6-8D45-538F-2C02-C5913CAEDA20";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift1";
	rename -uid "00FF63D9-3B44-7941-9B4D-C98CD8AC4D4A";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift2Spacing";
	rename -uid "128FE3E9-DF4B-5F00-0DC5-33A5E6708A35";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift2";
	rename -uid "DED9D242-7F42-85BD-852F-4F8322C51E02";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift3Spacing";
	rename -uid "7683298F-6447-AD72-255E-79B9D372D3F8";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift3";
	rename -uid "C4E5D9A3-7A46-C85A-4DC2-7498EB70EC0D";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetTwillShuttleSpacing";
	rename -uid "AC964664-DF49-BF1E-BB94-0589AD5E8F88";
	setAttr ".re" -type "float2" 1 28 ;
createNode ramp -n "StockElasticBootGussetTwillShuttle";
	rename -uid "C2E3E2FA-EA40-B373-CA00-9290B7C65BA5";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockElasticBootGussetFloat";
	rename -uid "D37CE217-8148-48A4-CDD7-258236C8693B";
createNode plusMinusAverage -n "StockElasticBootGussetThread";
	rename -uid "13784E0C-F248-C842-B264-AF8E9D11A7C0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockElasticBootGussetThread0";
	rename -uid "DBAF7074-3441-5693-559B-7686A1FBF49F";
	setAttr ".i2" 0.65;
createNode multDL -n "StockElasticBootGussetThread1";
	rename -uid "DD3DED81-FA41-096F-D2C9-02AC73418906";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockElasticBootGussetWarpSpacing";
	rename -uid "1920AF0E-BA4A-96AA-E40D-65916E17ED1F";
	setAttr ".re" -type "float2" 12 1 ;
createNode ramp -n "StockElasticBootGussetWarp";
	rename -uid "753DF29F-3D43-BAFF-C4B5-078D32036668";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockElasticBootGussetFillSpacing";
	rename -uid "F26A2CD6-4B4F-9C92-5004-6CACD3EE6F3F";
	setAttr ".re" -type "float2" 1 14 ;
createNode ramp -n "StockElasticBootGussetFill";
	rename -uid "A6CFC8AB-B74C-5D44-4957-F992A1799AEB";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockElasticBootGussetPatternLift0Spacing";
	rename -uid "E5D1E20B-FF4C-6C74-93B4-5894768D6D3F";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetPatternLift0";
	rename -uid "BA4AED80-284A-D855-CB5A-09ACF43E773C";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetPatternLift1Spacing";
	rename -uid "495F1CC5-1246-DA38-6154-AA908A470DC5";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetPatternLift1";
	rename -uid "F2394944-7C46-7450-1596-7783ED4D66AE";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetPatternShuttleSpacing";
	rename -uid "2FBB94B3-F64F-88AC-EF7E-D38871AD78D9";
	setAttr ".re" -type "float2" 1 7 ;
createNode ramp -n "StockElasticBootGussetPatternShuttle";
	rename -uid "05CDE249-974C-9B1C-A8D2-E2A5654A2B26";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockElasticBootGussetFloatRow";
	rename -uid "13EC9E79-5446-D311-606B-8BADF3FB4D0F";
createNode place2dTexture -n "StockElasticBootGussetEmbossSpacing";
	rename -uid "581789AF-E944-E9B4-4A27-28B44D849EA3";
	setAttr ".re" -type "float2" 12 14 ;
createNode ramp -n "StockElasticBootGussetEmboss";
	rename -uid "4E7A6A1F-EF40-B172-0201-3E8D967F6EDD";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockElasticBootGussetElasticCoreSpacing";
	rename -uid "7FA53575-7E47-E018-E503-F8B4FCF2A899";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetElasticCore";
	rename -uid "FB5D0324-DF42-CFCC-DFEF-0F8DD0984658";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode blendColors -n "StockElasticBootGussetRubber";
	rename -uid "069A2594-AD42-EF3E-5FCD-46BA02363CF5";
createNode plusMinusAverage -n "StockElasticBootGussetGather";
	rename -uid "7017EBF1-3443-1B32-A426-1398983902BD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockElasticBootGussetGather0";
	rename -uid "534A8A65-604C-50FE-D3F1-CEA3558D270A";
	setAttr ".i2" 0.53;
createNode multDL -n "StockElasticBootGussetGather1";
	rename -uid "6648A074-6649-C64E-E611-6D9798CBDCB5";
	setAttr ".i2" 0.47;
createNode plusMinusAverage -n "StockElasticBootGussetImpression";
	rename -uid "8E3A4535-6648-146F-B389-EC90674ADB02";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetImpression0";
	rename -uid "E582D1D7-364F-7BBA-15B1-7291C84F0CC9";
	setAttr ".i2" 0.7;
createNode multDL -n "StockElasticBootGussetImpression1";
	rename -uid "0789A9D7-C040-06BC-CEC0-918F01D39872";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElasticBootGussetImpression2";
	rename -uid "ECE33500-0E4B-53D7-5880-A1A811449CB8";
	setAttr ".i2" 0.1;
createNode multDL -n "StockElasticBootGussetImpression3";
	rename -uid "64D8F2C5-4F45-8563-E145-74BE0511EE72";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockElasticBootGussetContact";
	rename -uid "288E0CE9-C746-086F-4EEC-DA929A9592EA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetContact0";
	rename -uid "F09CD11E-8340-AF99-5B99-99940D57E436";
	setAttr ".i2" 0.66;
createNode multDL -n "StockElasticBootGussetContact1";
	rename -uid "31FA1DF5-F641-D040-6B35-A296AB83C3FE";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElasticBootGussetContact2";
	rename -uid "898D2B16-6E49-3219-9220-A782FDB092CD";
	setAttr ".i2" 0.17;
createNode multDL -n "StockElasticBootGussetContact3";
	rename -uid "9D36D7A5-D444-5D94-3015-FCA3DC248045";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockElasticBootGussetSizing";
	rename -uid "5AD9706B-5740-1FB1-A09A-3E988B8A0404";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetSizing0";
	rename -uid "3F02EEF7-CE48-0DDE-1EF6-8590ABBE0557";
	setAttr ".i2" 0.56;
createNode multDL -n "StockElasticBootGussetSizing1";
	rename -uid "58FC012A-0E4B-2D8E-5B81-588AC30C6803";
	setAttr ".i2" 0.23;
createNode multDL -n "StockElasticBootGussetSizing2";
	rename -uid "632CCD19-294E-A9BF-158F-FE846F3DCD64";
	setAttr ".i2" 0.13;
createNode multDL -n "StockElasticBootGussetSizing3";
	rename -uid "922BFDCD-284B-6EB2-E354-8FB172D38CE8";
	setAttr ".i2" 0.08;
createNode ramp -n "StockElasticBootGussetPigment";
	rename -uid "A878A331-A248-745A-25EC-9F9341560D84";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0069954102 0.0065120906 0.0097212177 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.020288562 0.015208514 0.020288562 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.043735031 0.029556835 0.025186859 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.093058966 0.064803265 0.046665087 ;
createNode ramp -n "StockElasticBootGussetScatter";
	rename -uid "38D4602D-E048-7178-5DFE-3FA703DD19F5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode ramp -n "StockElasticBootGussetSection";
	rename -uid "9A0024EC-9643-867D-CE88-7A99011884BF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockElasticBootGussetStrike";
	rename -uid "5233BE5B-8240-1F9D-70CC-FAAB658E22CD";
	setAttr ".bd" 0.064999997615814209;
createNode aiStandardSurface -n "StockElasticBootGusset";
	rename -uid "B8644834-5545-E977-D032-879FE60DF9C5";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.2 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.15999999642372131;
	setAttr ".sheen_roughness" 0.49799999594688416;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.49000000953674316;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"covered rubber threads, cotton web\", \"family\": \"boot cloth\", \"finish\": \"steam settled\", \"key\": \"ElasticBootGusset\", \"name\": \"Elastic boot gusset\", \"profile\": {\"chartCm\": [2.8, 3.2, 0.065], \"coat\": 0.04, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [12, 14, 0], \"palette\": [\"141319\", \"272127\", \"3b302c\", \"56483d\"], \"repeat\": \"paired placements\", \"roughRange\": [0.49, 0.84], \"section\": \"wrap\", \"sheen\": 0.16, \"technique\": \"gusset\"}, \"source\": \"\", \"structure\": \"closely bound longitudinal elastic ribs with exposed picks\"}";
createNode shadingEngine -n "StockElasticBootGussetSG";
	rename -uid "CD7A4F42-8D4F-8FE2-B698-FF82D3F59547";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "57774D4F-F644-B74B-79D2-A9B10F95646A";
createNode polyPlane -n "polyPlane16";
	rename -uid "7A934DE8-6843-A516-A4DA-63B926E4280F";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex61";
	rename -uid "F9ACDD27-1344-482D-5581-A29FF087253D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.256 0 ;
	setAttr ".rs" 566178770;
createNode polyMoveVertex -n "polyMoveVertex62";
	rename -uid "2D89A88E-FE4C-6C0F-84F5-DFBAAA4AC84C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.1152 0 ;
	setAttr ".pvt" -type "float3" 0 -0.25600001 1.6 ;
	setAttr ".rs" 822135970;
createNode polyMoveVertex -n "polyMoveVertex63";
	rename -uid "DF682822-1B4B-7E86-72CE-86A60A51C3FD";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038400000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1152 1.3333334 ;
	setAttr ".rs" 173991081;
createNode polyMoveVertex -n "polyMoveVertex64";
	rename -uid "C4C3BE01-C744-8057-2F05-DD858D03F02A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.019200000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 -0.038400002 1.0666666 ;
	setAttr ".rs" 987301507;
createNode polyMoveVertex -n "polyMoveVertex65";
	rename -uid "30F547B2-BA45-54B7-CFDE-5193A271B913";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0576 0 ;
	setAttr ".pvt" -type "float3" 0 0.019200001 -1.0666667 ;
	setAttr ".rs" 500044533;
createNode polyMoveVertex -n "polyMoveVertex66";
	rename -uid "A521A0F2-0740-E398-4DE4-8B883C625436";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11200000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 0.057599999 -1.3333334 ;
	setAttr ".rs" 1708038767;
createNode multiplyDivide -n "StockElasticBootGussetReading";
	rename -uid "4A8F22FC-6A48-501E-C366-818CF9E80857";
	setAttr ".i1" -type "float3" 0.030063577 0.83999181 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "8AC21FE2-C34D-A516-0A30-C8BDC500120C";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "FB81B312-3D46-C3C3-3660-74B84F284D6C";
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
	setAttr -s 18 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 22 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 663 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 279 ".tx";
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
connectAttr "polyMoveVertex4.out" "StockFlockWallpaperBenchShape.i";
connectAttr "polyMoveVertex8.out" "StockPrintedWallpaperBenchShape.i";
connectAttr "polyMoveVertex12.out" "StockEmbossedPaperBenchShape.i";
connectAttr "polyMoveVertex16.out" "StockLincrustaBenchShape.i";
connectAttr "polyMoveVertex18.out" "StockPaintedFloorclothBenchShape.i";
connectAttr "polyMoveVertex20.out" "StockKamptuliconBenchShape.i";
connectAttr "polyMoveVertex22.out" "StockLinoleumBenchShape.i";
connectAttr "polyMoveVertex26.out" "StockPulpReliefCeilingPaperBenchShape.i";
connectAttr "polyMoveVertex30.out" "StockImitationGiltLeatherHangingBenchShape.i"
		;
connectAttr "polyMoveVertex34.out" "StockWoodgrainPaperHangingBenchShape.i";
connectAttr "polyMoveVertex36.out" "StockInlaidCorkFloorCoveringBenchShape.i";
connectAttr "polyMoveVertex42.out" "StockEmbossedBookbindersClothBenchShape.i";
connectAttr "polyMoveVertex48.out" "StockNeedlepointCanvasBenchShape.i";
connectAttr "polyMoveVertex54.out" "StockBerlinWoolWorkBenchShape.i";
connectAttr "polyMoveVertex60.out" "StockGuipureInsertionBenchShape.i";
connectAttr "polyMoveVertex66.out" "StockElasticBootGussetBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockFlockWallpaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPrintedWallpaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEmbossedPaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockLincrustaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPaintedFloorclothSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockKamptuliconSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockLinoleumSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPulpReliefCeilingPaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockImitationGiltLeatherHangingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockWoodgrainPaperHangingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockInlaidCorkFloorCoveringSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEmbossedBookbindersClothSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockNeedlepointCanvasSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBerlinWoolWorkSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockGuipureInsertionSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockElasticBootGussetSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockFlockWallpaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPrintedWallpaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEmbossedPaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockLincrustaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPaintedFloorclothSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockKamptuliconSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockLinoleumSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPulpReliefCeilingPaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockImitationGiltLeatherHangingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockWoodgrainPaperHangingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockInlaidCorkFloorCoveringSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEmbossedBookbindersClothSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockNeedlepointCanvasSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBerlinWoolWorkSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockGuipureInsertionSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockElasticBootGussetSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "StockFlockWallpaperFormationChart.o" "StockFlockWallpaperFormation.uv"
		;
connectAttr "StockFlockWallpaperFormationChart.ofs" "StockFlockWallpaperFormation.fs"
		;
connectAttr "StockFlockWallpaperStriationChart.o" "StockFlockWallpaperStriation.uv"
		;
connectAttr "StockFlockWallpaperStriationChart.ofs" "StockFlockWallpaperStriation.fs"
		;
connectAttr "StockFlockWallpaperFibreTipsChart.o" "StockFlockWallpaperFibreTips.uv"
		;
connectAttr "StockFlockWallpaperFibreTipsChart.ofs" "StockFlockWallpaperFibreTips.fs"
		;
connectAttr "StockFlockWallpaperGuardHairSpacing.o" "StockFlockWallpaperGuardHair.uv"
		;
connectAttr "StockFlockWallpaperGuardHairSpacing.ofs" "StockFlockWallpaperGuardHair.fs"
		;
connectAttr "StockFlockWallpaperUndercoatChart.o" "StockFlockWallpaperUndercoat.uv"
		;
connectAttr "StockFlockWallpaperUndercoatChart.ofs" "StockFlockWallpaperUndercoat.fs"
		;
connectAttr "StockFlockWallpaperPoints0.o" "StockFlockWallpaperPoints.i1[0]";
connectAttr "StockFlockWallpaperPoints1.o" "StockFlockWallpaperPoints.i1[1]";
connectAttr "StockFlockWallpaperGuardHair.ocr" "StockFlockWallpaperPoints0.i1";
connectAttr "StockFlockWallpaperFibreTips.ocr" "StockFlockWallpaperPoints1.i1";
connectAttr "StockFlockWallpaperPoints.o1" "StockFlockWallpaperCombDirection.c1r"
		;
connectAttr "StockFlockWallpaperUndercoat.ocr" "StockFlockWallpaperCombDirection.c2r"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperCombDirection.b"
		;
connectAttr "StockFlockWallpaperArchSpacing.o" "StockFlockWallpaperArch.uv";
connectAttr "StockFlockWallpaperArchSpacing.ofs" "StockFlockWallpaperArch.fs";
connectAttr "StockFlockWallpaperCrossingSpacing.o" "StockFlockWallpaperCrossing.uv"
		;
connectAttr "StockFlockWallpaperCrossingSpacing.ofs" "StockFlockWallpaperCrossing.fs"
		;
connectAttr "StockFlockWallpaperLattice0.o" "StockFlockWallpaperLattice.i1[0]";
connectAttr "StockFlockWallpaperLattice1.o" "StockFlockWallpaperLattice.i1[1]";
connectAttr "StockFlockWallpaperArch.ocr" "StockFlockWallpaperLattice0.i1";
connectAttr "StockFlockWallpaperCrossing.ocr" "StockFlockWallpaperLattice1.i1";
connectAttr "StockFlockWallpaperLattice.o1" "StockFlockWallpaperOgee.v";
connectAttr "StockFlockWallpaperCrownLSpacing.o" "StockFlockWallpaperCrownL.uv";
connectAttr "StockFlockWallpaperCrownLSpacing.ofs" "StockFlockWallpaperCrownL.fs"
		;
connectAttr "StockFlockWallpaperCrownRSpacing.o" "StockFlockWallpaperCrownR.uv";
connectAttr "StockFlockWallpaperCrownRSpacing.ofs" "StockFlockWallpaperCrownR.fs"
		;
connectAttr "StockFlockWallpaperCrownL.ocr" "StockFlockWallpaperCrownOverlap.ft"
		;
connectAttr "StockFlockWallpaperCrownR.ocr" "StockFlockWallpaperCrownOverlap.st"
		;
connectAttr "StockFlockWallpaperCrownL.ocr" "StockFlockWallpaperCrownOverlap.ctr"
		;
connectAttr "StockFlockWallpaperCrownR.ocr" "StockFlockWallpaperCrownOverlap.cfr"
		;
connectAttr "StockFlockWallpaperCrownOverlap.ocr" "StockFlockWallpaperCrownEdge.v"
		;
connectAttr "StockFlockWallpaperLeftLSpacing.o" "StockFlockWallpaperLeftL.uv";
connectAttr "StockFlockWallpaperLeftLSpacing.ofs" "StockFlockWallpaperLeftL.fs";
connectAttr "StockFlockWallpaperLeftRSpacing.o" "StockFlockWallpaperLeftR.uv";
connectAttr "StockFlockWallpaperLeftRSpacing.ofs" "StockFlockWallpaperLeftR.fs";
connectAttr "StockFlockWallpaperLeftL.ocr" "StockFlockWallpaperLeftOverlap.ft";
connectAttr "StockFlockWallpaperLeftR.ocr" "StockFlockWallpaperLeftOverlap.st";
connectAttr "StockFlockWallpaperLeftL.ocr" "StockFlockWallpaperLeftOverlap.ctr";
connectAttr "StockFlockWallpaperLeftR.ocr" "StockFlockWallpaperLeftOverlap.cfr";
connectAttr "StockFlockWallpaperLeftOverlap.ocr" "StockFlockWallpaperLeftEdge.v"
		;
connectAttr "StockFlockWallpaperRightLSpacing.o" "StockFlockWallpaperRightL.uv";
connectAttr "StockFlockWallpaperRightLSpacing.ofs" "StockFlockWallpaperRightL.fs"
		;
connectAttr "StockFlockWallpaperRightRSpacing.o" "StockFlockWallpaperRightR.uv";
connectAttr "StockFlockWallpaperRightRSpacing.ofs" "StockFlockWallpaperRightR.fs"
		;
connectAttr "StockFlockWallpaperRightL.ocr" "StockFlockWallpaperRightOverlap.ft"
		;
connectAttr "StockFlockWallpaperRightR.ocr" "StockFlockWallpaperRightOverlap.st"
		;
connectAttr "StockFlockWallpaperRightL.ocr" "StockFlockWallpaperRightOverlap.ctr"
		;
connectAttr "StockFlockWallpaperRightR.ocr" "StockFlockWallpaperRightOverlap.cfr"
		;
connectAttr "StockFlockWallpaperRightOverlap.ocr" "StockFlockWallpaperRightEdge.v"
		;
connectAttr "StockFlockWallpaperLeftEdge.ocr" "StockFlockWallpaperLeafPair.ft";
connectAttr "StockFlockWallpaperRightEdge.ocr" "StockFlockWallpaperLeafPair.st";
connectAttr "StockFlockWallpaperLeftEdge.ocr" "StockFlockWallpaperLeafPair.ctr";
connectAttr "StockFlockWallpaperRightEdge.ocr" "StockFlockWallpaperLeafPair.cfr"
		;
connectAttr "StockFlockWallpaperCrownEdge.ocr" "StockFlockWallpaperFleur.ft";
connectAttr "StockFlockWallpaperLeafPair.ocr" "StockFlockWallpaperFleur.st";
connectAttr "StockFlockWallpaperCrownEdge.ocr" "StockFlockWallpaperFleur.ctr";
connectAttr "StockFlockWallpaperLeafPair.ocr" "StockFlockWallpaperFleur.cfr";
connectAttr "StockFlockWallpaperBudSpacing.o" "StockFlockWallpaperBud.uv";
connectAttr "StockFlockWallpaperBudSpacing.ofs" "StockFlockWallpaperBud.fs";
connectAttr "StockFlockWallpaperFleur.ocr" "StockFlockWallpaperTrefoil.ft";
connectAttr "StockFlockWallpaperBud.ocr" "StockFlockWallpaperTrefoil.st";
connectAttr "StockFlockWallpaperFleur.ocr" "StockFlockWallpaperTrefoil.ctr";
connectAttr "StockFlockWallpaperBud.ocr" "StockFlockWallpaperTrefoil.cfr";
connectAttr "StockFlockWallpaperHalfDropSpacing.o" "StockFlockWallpaperHalfDrop.uv"
		;
connectAttr "StockFlockWallpaperHalfDropSpacing.ofs" "StockFlockWallpaperHalfDrop.fs"
		;
connectAttr "StockFlockWallpaperOgee.ocr" "StockFlockWallpaperFrame.ft";
connectAttr "StockFlockWallpaperHalfDrop.ocr" "StockFlockWallpaperFrame.st";
connectAttr "StockFlockWallpaperOgee.ocr" "StockFlockWallpaperFrame.ctr";
connectAttr "StockFlockWallpaperHalfDrop.ocr" "StockFlockWallpaperFrame.cfr";
connectAttr "StockFlockWallpaperFrame.ocr" "StockFlockWallpaperRelief.ft";
connectAttr "StockFlockWallpaperTrefoil.ocr" "StockFlockWallpaperRelief.st";
connectAttr "StockFlockWallpaperFrame.ocr" "StockFlockWallpaperRelief.ctr";
connectAttr "StockFlockWallpaperTrefoil.ocr" "StockFlockWallpaperRelief.cfr";
connectAttr "StockFlockWallpaperRelief.ocr" "StockFlockWallpaperGlueBed.v";
connectAttr "StockFlockWallpaperVelvet0.o" "StockFlockWallpaperVelvet.i1[0]";
connectAttr "StockFlockWallpaperVelvet1.o" "StockFlockWallpaperVelvet.i1[1]";
connectAttr "StockFlockWallpaperGlueBed.ocr" "StockFlockWallpaperVelvet0.i1";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperVelvet1.i1"
		;
connectAttr "StockFlockWallpaperVelvet.o1" "StockFlockWallpaperCutNap.c1r";
connectAttr "StockFlockWallpaperGlueBed.ocr" "StockFlockWallpaperCutNap.c2r";
connectAttr "StockFlockWallpaperTrefoil.ocr" "StockFlockWallpaperCutNap.b";
connectAttr "StockFlockWallpaperImpression0.o" "StockFlockWallpaperImpression.i1[0]"
		;
connectAttr "StockFlockWallpaperImpression1.o" "StockFlockWallpaperImpression.i1[1]"
		;
connectAttr "StockFlockWallpaperImpression2.o" "StockFlockWallpaperImpression.i1[2]"
		;
connectAttr "StockFlockWallpaperImpression3.o" "StockFlockWallpaperImpression.i1[3]"
		;
connectAttr "StockFlockWallpaperVelvet.o1" "StockFlockWallpaperImpression0.i1";
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperImpression1.i1"
		;
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperImpression2.i1"
		;
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperImpression3.i1"
		;
connectAttr "StockFlockWallpaperContact0.o" "StockFlockWallpaperContact.i1[0]";
connectAttr "StockFlockWallpaperContact1.o" "StockFlockWallpaperContact.i1[1]";
connectAttr "StockFlockWallpaperContact2.o" "StockFlockWallpaperContact.i1[2]";
connectAttr "StockFlockWallpaperContact3.o" "StockFlockWallpaperContact.i1[3]";
connectAttr "StockFlockWallpaperCutNap.opr" "StockFlockWallpaperContact0.i1";
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperContact1.i1";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperContact2.i1"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperContact3.i1";
connectAttr "StockFlockWallpaperSizing0.o" "StockFlockWallpaperSizing.i1[0]";
connectAttr "StockFlockWallpaperSizing1.o" "StockFlockWallpaperSizing.i1[1]";
connectAttr "StockFlockWallpaperSizing2.o" "StockFlockWallpaperSizing.i1[2]";
connectAttr "StockFlockWallpaperSizing3.o" "StockFlockWallpaperSizing.i1[3]";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperSizing0.i1"
		;
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperSizing1.i1"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperSizing2.i1";
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperSizing3.i1";
connectAttr "StockFlockWallpaperImpression.o1" "StockFlockWallpaperPigment.v";
connectAttr "StockFlockWallpaperSizing.o1" "StockFlockWallpaperScatter.v";
connectAttr "StockFlockWallpaperContact.o1" "StockFlockWallpaperSection.v";
connectAttr "StockFlockWallpaperSection.ocr" "StockFlockWallpaperStrike.bv";
connectAttr "StockFlockWallpaperPigment.oc" "StockFlockWallpaper.base_color";
connectAttr "StockFlockWallpaperScatter.ocr" "StockFlockWallpaper.specular_roughness"
		;
connectAttr "StockFlockWallpaperStrike.o" "StockFlockWallpaper.n";
connectAttr "StockFlockWallpaper.out" "StockFlockWallpaperSG.ss";
connectAttr "StockFlockWallpaperBenchShape.iog" "StockFlockWallpaperSG.dsm" -na;
connectAttr "StockFlockWallpaperSG.msg" "materialInfo1.sg";
connectAttr "StockFlockWallpaper.widthCm" "polyPlane1.w";
connectAttr "StockFlockWallpaper.heightCm" "polyPlane1.h";
connectAttr "polyPlane1.out" "polyMoveVertex1.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex1.mp";
connectAttr "polyMoveVertex1.out" "polyMoveVertex2.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex2.mp";
connectAttr "polyMoveVertex2.out" "polyMoveVertex3.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex3.mp";
connectAttr "polyMoveVertex3.out" "polyMoveVertex4.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex4.mp";
connectAttr "StockFlockWallpaperSection.ocr" "StockFlockWallpaperReading.i1x";
connectAttr "StockFlockWallpaperScatter.ocr" "StockFlockWallpaperReading.i1y";
connectAttr "StockPrintedWallpaperFormationChart.o" "StockPrintedWallpaperFormation.uv"
		;
connectAttr "StockPrintedWallpaperFormationChart.ofs" "StockPrintedWallpaperFormation.fs"
		;
connectAttr "StockPrintedWallpaperStriationChart.o" "StockPrintedWallpaperStriation.uv"
		;
connectAttr "StockPrintedWallpaperStriationChart.ofs" "StockPrintedWallpaperStriation.fs"
		;
connectAttr "StockPrintedWallpaperFibreTipsChart.o" "StockPrintedWallpaperFibreTips.uv"
		;
connectAttr "StockPrintedWallpaperFibreTipsChart.ofs" "StockPrintedWallpaperFibreTips.fs"
		;
connectAttr "StockPrintedWallpaperFeltSideChart.o" "StockPrintedWallpaperFeltSide.uv"
		;
connectAttr "StockPrintedWallpaperFeltSideChart.ofs" "StockPrintedWallpaperFeltSide.fs"
		;
connectAttr "StockPrintedWallpaperFeltSide.ocr" "StockPrintedWallpaperFibreEnds.v"
		;
connectAttr "StockPrintedWallpaperShortFibre0.o" "StockPrintedWallpaperShortFibre.i1[0]"
		;
connectAttr "StockPrintedWallpaperShortFibre1.o" "StockPrintedWallpaperShortFibre.i1[1]"
		;
connectAttr "StockPrintedWallpaperShortFibre2.o" "StockPrintedWallpaperShortFibre.i1[2]"
		;
connectAttr "StockPrintedWallpaperFibreTips.ocr" "StockPrintedWallpaperShortFibre0.i1"
		;
connectAttr "StockPrintedWallpaperFibreEnds.ocr" "StockPrintedWallpaperShortFibre1.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperShortFibre2.i1"
		;
connectAttr "StockPrintedWallpaperArchSpacing.o" "StockPrintedWallpaperArch.uv";
connectAttr "StockPrintedWallpaperArchSpacing.ofs" "StockPrintedWallpaperArch.fs"
		;
connectAttr "StockPrintedWallpaperCrossingSpacing.o" "StockPrintedWallpaperCrossing.uv"
		;
connectAttr "StockPrintedWallpaperCrossingSpacing.ofs" "StockPrintedWallpaperCrossing.fs"
		;
connectAttr "StockPrintedWallpaperLattice0.o" "StockPrintedWallpaperLattice.i1[0]"
		;
connectAttr "StockPrintedWallpaperLattice1.o" "StockPrintedWallpaperLattice.i1[1]"
		;
connectAttr "StockPrintedWallpaperArch.ocr" "StockPrintedWallpaperLattice0.i1";
connectAttr "StockPrintedWallpaperCrossing.ocr" "StockPrintedWallpaperLattice1.i1"
		;
connectAttr "StockPrintedWallpaperLattice.o1" "StockPrintedWallpaperOgee.v";
connectAttr "StockPrintedWallpaperCrownLSpacing.o" "StockPrintedWallpaperCrownL.uv"
		;
connectAttr "StockPrintedWallpaperCrownLSpacing.ofs" "StockPrintedWallpaperCrownL.fs"
		;
connectAttr "StockPrintedWallpaperCrownRSpacing.o" "StockPrintedWallpaperCrownR.uv"
		;
connectAttr "StockPrintedWallpaperCrownRSpacing.ofs" "StockPrintedWallpaperCrownR.fs"
		;
connectAttr "StockPrintedWallpaperCrownL.ocr" "StockPrintedWallpaperCrownOverlap.ft"
		;
connectAttr "StockPrintedWallpaperCrownR.ocr" "StockPrintedWallpaperCrownOverlap.st"
		;
connectAttr "StockPrintedWallpaperCrownL.ocr" "StockPrintedWallpaperCrownOverlap.ctr"
		;
connectAttr "StockPrintedWallpaperCrownR.ocr" "StockPrintedWallpaperCrownOverlap.cfr"
		;
connectAttr "StockPrintedWallpaperCrownOverlap.ocr" "StockPrintedWallpaperCrownEdge.v"
		;
connectAttr "StockPrintedWallpaperLeftLSpacing.o" "StockPrintedWallpaperLeftL.uv"
		;
connectAttr "StockPrintedWallpaperLeftLSpacing.ofs" "StockPrintedWallpaperLeftL.fs"
		;
connectAttr "StockPrintedWallpaperLeftRSpacing.o" "StockPrintedWallpaperLeftR.uv"
		;
connectAttr "StockPrintedWallpaperLeftRSpacing.ofs" "StockPrintedWallpaperLeftR.fs"
		;
connectAttr "StockPrintedWallpaperLeftL.ocr" "StockPrintedWallpaperLeftOverlap.ft"
		;
connectAttr "StockPrintedWallpaperLeftR.ocr" "StockPrintedWallpaperLeftOverlap.st"
		;
connectAttr "StockPrintedWallpaperLeftL.ocr" "StockPrintedWallpaperLeftOverlap.ctr"
		;
connectAttr "StockPrintedWallpaperLeftR.ocr" "StockPrintedWallpaperLeftOverlap.cfr"
		;
connectAttr "StockPrintedWallpaperLeftOverlap.ocr" "StockPrintedWallpaperLeftEdge.v"
		;
connectAttr "StockPrintedWallpaperRightLSpacing.o" "StockPrintedWallpaperRightL.uv"
		;
connectAttr "StockPrintedWallpaperRightLSpacing.ofs" "StockPrintedWallpaperRightL.fs"
		;
connectAttr "StockPrintedWallpaperRightRSpacing.o" "StockPrintedWallpaperRightR.uv"
		;
connectAttr "StockPrintedWallpaperRightRSpacing.ofs" "StockPrintedWallpaperRightR.fs"
		;
connectAttr "StockPrintedWallpaperRightL.ocr" "StockPrintedWallpaperRightOverlap.ft"
		;
connectAttr "StockPrintedWallpaperRightR.ocr" "StockPrintedWallpaperRightOverlap.st"
		;
connectAttr "StockPrintedWallpaperRightL.ocr" "StockPrintedWallpaperRightOverlap.ctr"
		;
connectAttr "StockPrintedWallpaperRightR.ocr" "StockPrintedWallpaperRightOverlap.cfr"
		;
connectAttr "StockPrintedWallpaperRightOverlap.ocr" "StockPrintedWallpaperRightEdge.v"
		;
connectAttr "StockPrintedWallpaperLeftEdge.ocr" "StockPrintedWallpaperLeafPair.ft"
		;
connectAttr "StockPrintedWallpaperRightEdge.ocr" "StockPrintedWallpaperLeafPair.st"
		;
connectAttr "StockPrintedWallpaperLeftEdge.ocr" "StockPrintedWallpaperLeafPair.ctr"
		;
connectAttr "StockPrintedWallpaperRightEdge.ocr" "StockPrintedWallpaperLeafPair.cfr"
		;
connectAttr "StockPrintedWallpaperCrownEdge.ocr" "StockPrintedWallpaperFleur.ft"
		;
connectAttr "StockPrintedWallpaperLeafPair.ocr" "StockPrintedWallpaperFleur.st";
connectAttr "StockPrintedWallpaperCrownEdge.ocr" "StockPrintedWallpaperFleur.ctr"
		;
connectAttr "StockPrintedWallpaperLeafPair.ocr" "StockPrintedWallpaperFleur.cfr"
		;
connectAttr "StockPrintedWallpaperBudSpacing.o" "StockPrintedWallpaperBud.uv";
connectAttr "StockPrintedWallpaperBudSpacing.ofs" "StockPrintedWallpaperBud.fs";
connectAttr "StockPrintedWallpaperFleur.ocr" "StockPrintedWallpaperTrefoil.ft";
connectAttr "StockPrintedWallpaperBud.ocr" "StockPrintedWallpaperTrefoil.st";
connectAttr "StockPrintedWallpaperFleur.ocr" "StockPrintedWallpaperTrefoil.ctr";
connectAttr "StockPrintedWallpaperBud.ocr" "StockPrintedWallpaperTrefoil.cfr";
connectAttr "StockPrintedWallpaperHalfDropSpacing.o" "StockPrintedWallpaperHalfDrop.uv"
		;
connectAttr "StockPrintedWallpaperHalfDropSpacing.ofs" "StockPrintedWallpaperHalfDrop.fs"
		;
connectAttr "StockPrintedWallpaperOgee.ocr" "StockPrintedWallpaperFrame.ft";
connectAttr "StockPrintedWallpaperHalfDrop.ocr" "StockPrintedWallpaperFrame.st";
connectAttr "StockPrintedWallpaperOgee.ocr" "StockPrintedWallpaperFrame.ctr";
connectAttr "StockPrintedWallpaperHalfDrop.ocr" "StockPrintedWallpaperFrame.cfr"
		;
connectAttr "StockPrintedWallpaperFrame.ocr" "StockPrintedWallpaperRelief.ft";
connectAttr "StockPrintedWallpaperTrefoil.ocr" "StockPrintedWallpaperRelief.st";
connectAttr "StockPrintedWallpaperFrame.ocr" "StockPrintedWallpaperRelief.ctr";
connectAttr "StockPrintedWallpaperTrefoil.ocr" "StockPrintedWallpaperRelief.cfr"
		;
connectAttr "StockPrintedWallpaperFrame.ocr" "StockPrintedWallpaperFirstBlock.v"
		;
connectAttr "StockPrintedWallpaperTrefoil.ocr" "StockPrintedWallpaperOverprint.v"
		;
connectAttr "StockPrintedWallpaperOverprint.ocr" "StockPrintedWallpaperImpressionColour.c1r"
		;
connectAttr "StockPrintedWallpaperFirstBlock.ocr" "StockPrintedWallpaperImpressionColour.c2r"
		;
connectAttr "StockPrintedWallpaperTrefoil.ocr" "StockPrintedWallpaperImpressionColour.b"
		;
connectAttr "StockPrintedWallpaperBlockPrint0.o" "StockPrintedWallpaperBlockPrint.i1[0]"
		;
connectAttr "StockPrintedWallpaperBlockPrint1.o" "StockPrintedWallpaperBlockPrint.i1[1]"
		;
connectAttr "StockPrintedWallpaperRelief.ocr" "StockPrintedWallpaperBlockPrint0.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperBlockPrint1.i1"
		;
connectAttr "StockPrintedWallpaperImpression0.o" "StockPrintedWallpaperImpression.i1[0]"
		;
connectAttr "StockPrintedWallpaperImpression1.o" "StockPrintedWallpaperImpression.i1[1]"
		;
connectAttr "StockPrintedWallpaperImpression2.o" "StockPrintedWallpaperImpression.i1[2]"
		;
connectAttr "StockPrintedWallpaperImpression3.o" "StockPrintedWallpaperImpression.i1[3]"
		;
connectAttr "StockPrintedWallpaperImpressionColour.opr" "StockPrintedWallpaperImpression0.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperImpression1.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperImpression2.i1"
		;
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperImpression3.i1"
		;
connectAttr "StockPrintedWallpaperContact0.o" "StockPrintedWallpaperContact.i1[0]"
		;
connectAttr "StockPrintedWallpaperContact1.o" "StockPrintedWallpaperContact.i1[1]"
		;
connectAttr "StockPrintedWallpaperContact2.o" "StockPrintedWallpaperContact.i1[2]"
		;
connectAttr "StockPrintedWallpaperContact3.o" "StockPrintedWallpaperContact.i1[3]"
		;
connectAttr "StockPrintedWallpaperBlockPrint.o1" "StockPrintedWallpaperContact0.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperContact1.i1"
		;
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperContact2.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperContact3.i1"
		;
connectAttr "StockPrintedWallpaperSizing0.o" "StockPrintedWallpaperSizing.i1[0]"
		;
connectAttr "StockPrintedWallpaperSizing1.o" "StockPrintedWallpaperSizing.i1[1]"
		;
connectAttr "StockPrintedWallpaperSizing2.o" "StockPrintedWallpaperSizing.i1[2]"
		;
connectAttr "StockPrintedWallpaperSizing3.o" "StockPrintedWallpaperSizing.i1[3]"
		;
connectAttr "StockPrintedWallpaperFrame.ocr" "StockPrintedWallpaperSizing0.i1";
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperSizing1.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperSizing2.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperSizing3.i1"
		;
connectAttr "StockPrintedWallpaperImpression.o1" "StockPrintedWallpaperPigment.v"
		;
connectAttr "StockPrintedWallpaperSizing.o1" "StockPrintedWallpaperScatter.v";
connectAttr "StockPrintedWallpaperContact.o1" "StockPrintedWallpaperSection.v";
connectAttr "StockPrintedWallpaperSection.ocr" "StockPrintedWallpaperStrike.bv";
connectAttr "StockPrintedWallpaperPigment.oc" "StockPrintedWallpaper.base_color"
		;
connectAttr "StockPrintedWallpaperScatter.ocr" "StockPrintedWallpaper.specular_roughness"
		;
connectAttr "StockPrintedWallpaperStrike.o" "StockPrintedWallpaper.n";
connectAttr "StockPrintedWallpaper.out" "StockPrintedWallpaperSG.ss";
connectAttr "StockPrintedWallpaperBenchShape.iog" "StockPrintedWallpaperSG.dsm" 
		-na;
connectAttr "StockPrintedWallpaperSG.msg" "materialInfo2.sg";
connectAttr "StockPrintedWallpaper.widthCm" "polyPlane2.w";
connectAttr "StockPrintedWallpaper.heightCm" "polyPlane2.h";
connectAttr "polyPlane2.out" "polyMoveVertex5.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex5.mp";
connectAttr "polyMoveVertex5.out" "polyMoveVertex6.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex6.mp";
connectAttr "polyMoveVertex6.out" "polyMoveVertex7.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex7.mp";
connectAttr "polyMoveVertex7.out" "polyMoveVertex8.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex8.mp";
connectAttr "StockPrintedWallpaperSection.ocr" "StockPrintedWallpaperReading.i1x"
		;
connectAttr "StockPrintedWallpaperScatter.ocr" "StockPrintedWallpaperReading.i1y"
		;
connectAttr "StockEmbossedPaperFormationChart.o" "StockEmbossedPaperFormation.uv"
		;
connectAttr "StockEmbossedPaperFormationChart.ofs" "StockEmbossedPaperFormation.fs"
		;
connectAttr "StockEmbossedPaperStriationChart.o" "StockEmbossedPaperStriation.uv"
		;
connectAttr "StockEmbossedPaperStriationChart.ofs" "StockEmbossedPaperStriation.fs"
		;
connectAttr "StockEmbossedPaperFibreTipsChart.o" "StockEmbossedPaperFibreTips.uv"
		;
connectAttr "StockEmbossedPaperFibreTipsChart.ofs" "StockEmbossedPaperFibreTips.fs"
		;
connectAttr "StockEmbossedPaperFeltSideChart.o" "StockEmbossedPaperFeltSide.uv";
connectAttr "StockEmbossedPaperFeltSideChart.ofs" "StockEmbossedPaperFeltSide.fs"
		;
connectAttr "StockEmbossedPaperFeltSide.ocr" "StockEmbossedPaperFibreEnds.v";
connectAttr "StockEmbossedPaperShortFibre0.o" "StockEmbossedPaperShortFibre.i1[0]"
		;
connectAttr "StockEmbossedPaperShortFibre1.o" "StockEmbossedPaperShortFibre.i1[1]"
		;
connectAttr "StockEmbossedPaperShortFibre2.o" "StockEmbossedPaperShortFibre.i1[2]"
		;
connectAttr "StockEmbossedPaperFibreTips.ocr" "StockEmbossedPaperShortFibre0.i1"
		;
connectAttr "StockEmbossedPaperFibreEnds.ocr" "StockEmbossedPaperShortFibre1.i1"
		;
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperShortFibre2.i1"
		;
connectAttr "StockEmbossedPaperArchSpacing.o" "StockEmbossedPaperArch.uv";
connectAttr "StockEmbossedPaperArchSpacing.ofs" "StockEmbossedPaperArch.fs";
connectAttr "StockEmbossedPaperCrossingSpacing.o" "StockEmbossedPaperCrossing.uv"
		;
connectAttr "StockEmbossedPaperCrossingSpacing.ofs" "StockEmbossedPaperCrossing.fs"
		;
connectAttr "StockEmbossedPaperLattice0.o" "StockEmbossedPaperLattice.i1[0]";
connectAttr "StockEmbossedPaperLattice1.o" "StockEmbossedPaperLattice.i1[1]";
connectAttr "StockEmbossedPaperArch.ocr" "StockEmbossedPaperLattice0.i1";
connectAttr "StockEmbossedPaperCrossing.ocr" "StockEmbossedPaperLattice1.i1";
connectAttr "StockEmbossedPaperLattice.o1" "StockEmbossedPaperOgee.v";
connectAttr "StockEmbossedPaperRosetteSpacing.o" "StockEmbossedPaperRosette.uv";
connectAttr "StockEmbossedPaperRosetteSpacing.ofs" "StockEmbossedPaperRosette.fs"
		;
connectAttr "StockEmbossedPaperHalfMoonSpacing.o" "StockEmbossedPaperHalfMoon.uv"
		;
connectAttr "StockEmbossedPaperHalfMoonSpacing.ofs" "StockEmbossedPaperHalfMoon.fs"
		;
connectAttr "StockEmbossedPaperBeadSpacing.o" "StockEmbossedPaperBead.uv";
connectAttr "StockEmbossedPaperBeadSpacing.ofs" "StockEmbossedPaperBead.fs";
connectAttr "StockEmbossedPaperBead.ocr" "StockEmbossedPaperBeadedBand.c1r";
connectAttr "StockEmbossedPaperOgee.ocr" "StockEmbossedPaperBeadedBand.c2r";
connectAttr "StockEmbossedPaperOgee.ocr" "StockEmbossedPaperBeadedBand.b";
connectAttr "StockEmbossedPaperRosette.ocr" "StockEmbossedPaperBosses.ft";
connectAttr "StockEmbossedPaperHalfMoon.ocr" "StockEmbossedPaperBosses.st";
connectAttr "StockEmbossedPaperRosette.ocr" "StockEmbossedPaperBosses.ctr";
connectAttr "StockEmbossedPaperHalfMoon.ocr" "StockEmbossedPaperBosses.cfr";
connectAttr "StockEmbossedPaperOgee.ocr" "StockEmbossedPaperRibs.ft";
connectAttr "StockEmbossedPaperBosses.ocr" "StockEmbossedPaperRibs.st";
connectAttr "StockEmbossedPaperOgee.ocr" "StockEmbossedPaperRibs.ctr";
connectAttr "StockEmbossedPaperBosses.ocr" "StockEmbossedPaperRibs.cfr";
connectAttr "StockEmbossedPaperDie0.o" "StockEmbossedPaperDie.i1[0]";
connectAttr "StockEmbossedPaperDie1.o" "StockEmbossedPaperDie.i1[1]";
connectAttr "StockEmbossedPaperRibs.ocr" "StockEmbossedPaperDie0.i1";
connectAttr "StockEmbossedPaperBeadedBand.opr" "StockEmbossedPaperDie1.i1";
connectAttr "StockEmbossedPaperBeads0.o" "StockEmbossedPaperBeads.i1[0]";
connectAttr "StockEmbossedPaperBeads1.o" "StockEmbossedPaperBeads.i1[1]";
connectAttr "StockEmbossedPaperBosses.ocr" "StockEmbossedPaperBeads0.i1";
connectAttr "StockEmbossedPaperDie.o1" "StockEmbossedPaperBeads1.i1";
connectAttr "StockEmbossedPaperImpression0.o" "StockEmbossedPaperImpression.i1[0]"
		;
connectAttr "StockEmbossedPaperImpression1.o" "StockEmbossedPaperImpression.i1[1]"
		;
connectAttr "StockEmbossedPaperImpression2.o" "StockEmbossedPaperImpression.i1[2]"
		;
connectAttr "StockEmbossedPaperImpression3.o" "StockEmbossedPaperImpression.i1[3]"
		;
connectAttr "StockEmbossedPaperBeads.o1" "StockEmbossedPaperImpression0.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperImpression1.i1"
		;
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperImpression2.i1"
		;
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperImpression3.i1"
		;
connectAttr "StockEmbossedPaperContact0.o" "StockEmbossedPaperContact.i1[0]";
connectAttr "StockEmbossedPaperContact1.o" "StockEmbossedPaperContact.i1[1]";
connectAttr "StockEmbossedPaperContact2.o" "StockEmbossedPaperContact.i1[2]";
connectAttr "StockEmbossedPaperContact3.o" "StockEmbossedPaperContact.i1[3]";
connectAttr "StockEmbossedPaperDie.o1" "StockEmbossedPaperContact0.i1";
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperContact1.i1";
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperContact2.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperContact3.i1";
connectAttr "StockEmbossedPaperSizing0.o" "StockEmbossedPaperSizing.i1[0]";
connectAttr "StockEmbossedPaperSizing1.o" "StockEmbossedPaperSizing.i1[1]";
connectAttr "StockEmbossedPaperSizing2.o" "StockEmbossedPaperSizing.i1[2]";
connectAttr "StockEmbossedPaperSizing3.o" "StockEmbossedPaperSizing.i1[3]";
connectAttr "StockEmbossedPaperRosette.ocr" "StockEmbossedPaperSizing0.i1";
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperSizing1.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperSizing2.i1";
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperSizing3.i1";
connectAttr "StockEmbossedPaperImpression.o1" "StockEmbossedPaperPigment.v";
connectAttr "StockEmbossedPaperSizing.o1" "StockEmbossedPaperScatter.v";
connectAttr "StockEmbossedPaperContact.o1" "StockEmbossedPaperSection.v";
connectAttr "StockEmbossedPaperSection.ocr" "StockEmbossedPaperStrike.bv";
connectAttr "StockEmbossedPaperPigment.oc" "StockEmbossedPaper.base_color";
connectAttr "StockEmbossedPaperScatter.ocr" "StockEmbossedPaper.specular_roughness"
		;
connectAttr "StockEmbossedPaperStrike.o" "StockEmbossedPaper.n";
connectAttr "StockEmbossedPaper.out" "StockEmbossedPaperSG.ss";
connectAttr "StockEmbossedPaperBenchShape.iog" "StockEmbossedPaperSG.dsm" -na;
connectAttr "StockEmbossedPaperSG.msg" "materialInfo3.sg";
connectAttr "StockEmbossedPaper.widthCm" "polyPlane3.w";
connectAttr "StockEmbossedPaper.heightCm" "polyPlane3.h";
connectAttr "polyPlane3.out" "polyMoveVertex9.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex9.mp";
connectAttr "polyMoveVertex9.out" "polyMoveVertex10.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex10.mp";
connectAttr "polyMoveVertex10.out" "polyMoveVertex11.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex11.mp";
connectAttr "polyMoveVertex11.out" "polyMoveVertex12.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex12.mp";
connectAttr "StockEmbossedPaperSection.ocr" "StockEmbossedPaperReading.i1x";
connectAttr "StockEmbossedPaperScatter.ocr" "StockEmbossedPaperReading.i1y";
connectAttr "StockLincrustaFormationChart.o" "StockLincrustaFormation.uv";
connectAttr "StockLincrustaFormationChart.ofs" "StockLincrustaFormation.fs";
connectAttr "StockLincrustaStriationChart.o" "StockLincrustaStriation.uv";
connectAttr "StockLincrustaStriationChart.ofs" "StockLincrustaStriation.fs";
connectAttr "StockLincrustaFibreTipsChart.o" "StockLincrustaFibreTips.uv";
connectAttr "StockLincrustaFibreTipsChart.ofs" "StockLincrustaFibreTips.fs";
connectAttr "StockLincrustaCrushedDustChart.o" "StockLincrustaCrushedDust.uv";
connectAttr "StockLincrustaCrushedDustChart.ofs" "StockLincrustaCrushedDust.fs";
connectAttr "StockLincrustaCrushedDust.ocr" "StockLincrustaMineralEdges.v";
connectAttr "StockLincrustaMineralEdges.ocr" "StockLincrustaFines.c1r";
connectAttr "StockLincrustaFibreTips.ocr" "StockLincrustaFines.c2r";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaFines.b";
connectAttr "StockLincrustaArchSpacing.o" "StockLincrustaArch.uv";
connectAttr "StockLincrustaArchSpacing.ofs" "StockLincrustaArch.fs";
connectAttr "StockLincrustaCrossingSpacing.o" "StockLincrustaCrossing.uv";
connectAttr "StockLincrustaCrossingSpacing.ofs" "StockLincrustaCrossing.fs";
connectAttr "StockLincrustaLattice0.o" "StockLincrustaLattice.i1[0]";
connectAttr "StockLincrustaLattice1.o" "StockLincrustaLattice.i1[1]";
connectAttr "StockLincrustaArch.ocr" "StockLincrustaLattice0.i1";
connectAttr "StockLincrustaCrossing.ocr" "StockLincrustaLattice1.i1";
connectAttr "StockLincrustaLattice.o1" "StockLincrustaOgee.v";
connectAttr "StockLincrustaCrownLSpacing.o" "StockLincrustaCrownL.uv";
connectAttr "StockLincrustaCrownLSpacing.ofs" "StockLincrustaCrownL.fs";
connectAttr "StockLincrustaCrownRSpacing.o" "StockLincrustaCrownR.uv";
connectAttr "StockLincrustaCrownRSpacing.ofs" "StockLincrustaCrownR.fs";
connectAttr "StockLincrustaCrownL.ocr" "StockLincrustaCrownOverlap.ft";
connectAttr "StockLincrustaCrownR.ocr" "StockLincrustaCrownOverlap.st";
connectAttr "StockLincrustaCrownL.ocr" "StockLincrustaCrownOverlap.ctr";
connectAttr "StockLincrustaCrownR.ocr" "StockLincrustaCrownOverlap.cfr";
connectAttr "StockLincrustaCrownOverlap.ocr" "StockLincrustaCrownEdge.v";
connectAttr "StockLincrustaLeftLSpacing.o" "StockLincrustaLeftL.uv";
connectAttr "StockLincrustaLeftLSpacing.ofs" "StockLincrustaLeftL.fs";
connectAttr "StockLincrustaLeftRSpacing.o" "StockLincrustaLeftR.uv";
connectAttr "StockLincrustaLeftRSpacing.ofs" "StockLincrustaLeftR.fs";
connectAttr "StockLincrustaLeftL.ocr" "StockLincrustaLeftOverlap.ft";
connectAttr "StockLincrustaLeftR.ocr" "StockLincrustaLeftOverlap.st";
connectAttr "StockLincrustaLeftL.ocr" "StockLincrustaLeftOverlap.ctr";
connectAttr "StockLincrustaLeftR.ocr" "StockLincrustaLeftOverlap.cfr";
connectAttr "StockLincrustaLeftOverlap.ocr" "StockLincrustaLeftEdge.v";
connectAttr "StockLincrustaRightLSpacing.o" "StockLincrustaRightL.uv";
connectAttr "StockLincrustaRightLSpacing.ofs" "StockLincrustaRightL.fs";
connectAttr "StockLincrustaRightRSpacing.o" "StockLincrustaRightR.uv";
connectAttr "StockLincrustaRightRSpacing.ofs" "StockLincrustaRightR.fs";
connectAttr "StockLincrustaRightL.ocr" "StockLincrustaRightOverlap.ft";
connectAttr "StockLincrustaRightR.ocr" "StockLincrustaRightOverlap.st";
connectAttr "StockLincrustaRightL.ocr" "StockLincrustaRightOverlap.ctr";
connectAttr "StockLincrustaRightR.ocr" "StockLincrustaRightOverlap.cfr";
connectAttr "StockLincrustaRightOverlap.ocr" "StockLincrustaRightEdge.v";
connectAttr "StockLincrustaLeftEdge.ocr" "StockLincrustaLeafPair.ft";
connectAttr "StockLincrustaRightEdge.ocr" "StockLincrustaLeafPair.st";
connectAttr "StockLincrustaLeftEdge.ocr" "StockLincrustaLeafPair.ctr";
connectAttr "StockLincrustaRightEdge.ocr" "StockLincrustaLeafPair.cfr";
connectAttr "StockLincrustaCrownEdge.ocr" "StockLincrustaFleur.ft";
connectAttr "StockLincrustaLeafPair.ocr" "StockLincrustaFleur.st";
connectAttr "StockLincrustaCrownEdge.ocr" "StockLincrustaFleur.ctr";
connectAttr "StockLincrustaLeafPair.ocr" "StockLincrustaFleur.cfr";
connectAttr "StockLincrustaBudSpacing.o" "StockLincrustaBud.uv";
connectAttr "StockLincrustaBudSpacing.ofs" "StockLincrustaBud.fs";
connectAttr "StockLincrustaFleur.ocr" "StockLincrustaTrefoil.ft";
connectAttr "StockLincrustaBud.ocr" "StockLincrustaTrefoil.st";
connectAttr "StockLincrustaFleur.ocr" "StockLincrustaTrefoil.ctr";
connectAttr "StockLincrustaBud.ocr" "StockLincrustaTrefoil.cfr";
connectAttr "StockLincrustaHalfDropSpacing.o" "StockLincrustaHalfDrop.uv";
connectAttr "StockLincrustaHalfDropSpacing.ofs" "StockLincrustaHalfDrop.fs";
connectAttr "StockLincrustaOgee.ocr" "StockLincrustaFrame.ft";
connectAttr "StockLincrustaHalfDrop.ocr" "StockLincrustaFrame.st";
connectAttr "StockLincrustaOgee.ocr" "StockLincrustaFrame.ctr";
connectAttr "StockLincrustaHalfDrop.ocr" "StockLincrustaFrame.cfr";
connectAttr "StockLincrustaFrame.ocr" "StockLincrustaRelief.ft";
connectAttr "StockLincrustaTrefoil.ocr" "StockLincrustaRelief.st";
connectAttr "StockLincrustaFrame.ocr" "StockLincrustaRelief.ctr";
connectAttr "StockLincrustaTrefoil.ocr" "StockLincrustaRelief.cfr";
connectAttr "StockLincrustaStampSpacing.o" "StockLincrustaStamp.uv";
connectAttr "StockLincrustaStampSpacing.ofs" "StockLincrustaStamp.fs";
connectAttr "StockLincrustaRelief.ocr" "StockLincrustaTooling.c1r";
connectAttr "StockLincrustaStamp.ocr" "StockLincrustaTooling.c2r";
connectAttr "StockLincrustaHalfDrop.ocr" "StockLincrustaTooling.b";
connectAttr "StockLincrustaGlazed0.o" "StockLincrustaGlazed.i1[0]";
connectAttr "StockLincrustaGlazed1.o" "StockLincrustaGlazed.i1[1]";
connectAttr "StockLincrustaGlazed2.o" "StockLincrustaGlazed.i1[2]";
connectAttr "StockLincrustaRelief.ocr" "StockLincrustaGlazed0.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaGlazed1.i1";
connectAttr "StockLincrustaTrefoil.ocr" "StockLincrustaGlazed2.i1";
connectAttr "StockLincrustaImpression0.o" "StockLincrustaImpression.i1[0]";
connectAttr "StockLincrustaImpression1.o" "StockLincrustaImpression.i1[1]";
connectAttr "StockLincrustaImpression2.o" "StockLincrustaImpression.i1[2]";
connectAttr "StockLincrustaImpression3.o" "StockLincrustaImpression.i1[3]";
connectAttr "StockLincrustaGlazed.o1" "StockLincrustaImpression0.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaImpression1.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaImpression2.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaImpression3.i1";
connectAttr "StockLincrustaContact0.o" "StockLincrustaContact.i1[0]";
connectAttr "StockLincrustaContact1.o" "StockLincrustaContact.i1[1]";
connectAttr "StockLincrustaContact2.o" "StockLincrustaContact.i1[2]";
connectAttr "StockLincrustaContact3.o" "StockLincrustaContact.i1[3]";
connectAttr "StockLincrustaTooling.opr" "StockLincrustaContact0.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaContact1.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaContact2.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaContact3.i1";
connectAttr "StockLincrustaSizing0.o" "StockLincrustaSizing.i1[0]";
connectAttr "StockLincrustaSizing1.o" "StockLincrustaSizing.i1[1]";
connectAttr "StockLincrustaSizing2.o" "StockLincrustaSizing.i1[2]";
connectAttr "StockLincrustaSizing3.o" "StockLincrustaSizing.i1[3]";
connectAttr "StockLincrustaTrefoil.ocr" "StockLincrustaSizing0.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaSizing1.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaSizing2.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaSizing3.i1";
connectAttr "StockLincrustaImpression.o1" "StockLincrustaPigment.v";
connectAttr "StockLincrustaSizing.o1" "StockLincrustaScatter.v";
connectAttr "StockLincrustaContact.o1" "StockLincrustaSection.v";
connectAttr "StockLincrustaSection.ocr" "StockLincrustaStrike.bv";
connectAttr "StockLincrustaPigment.oc" "StockLincrusta.base_color";
connectAttr "StockLincrustaScatter.ocr" "StockLincrusta.specular_roughness";
connectAttr "StockLincrustaStrike.o" "StockLincrusta.n";
connectAttr "StockLincrusta.out" "StockLincrustaSG.ss";
connectAttr "StockLincrustaBenchShape.iog" "StockLincrustaSG.dsm" -na;
connectAttr "StockLincrustaSG.msg" "materialInfo4.sg";
connectAttr "StockLincrusta.widthCm" "polyPlane4.w";
connectAttr "StockLincrusta.heightCm" "polyPlane4.h";
connectAttr "polyPlane4.out" "polyMoveVertex13.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex13.mp";
connectAttr "polyMoveVertex13.out" "polyMoveVertex14.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex14.mp";
connectAttr "polyMoveVertex14.out" "polyMoveVertex15.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex15.mp";
connectAttr "polyMoveVertex15.out" "polyMoveVertex16.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex16.mp";
connectAttr "StockLincrustaSection.ocr" "StockLincrustaReading.i1x";
connectAttr "StockLincrustaScatter.ocr" "StockLincrustaReading.i1y";
connectAttr "StockPaintedFloorclothFormationChart.o" "StockPaintedFloorclothFormation.uv"
		;
connectAttr "StockPaintedFloorclothFormationChart.ofs" "StockPaintedFloorclothFormation.fs"
		;
connectAttr "StockPaintedFloorclothStriationChart.o" "StockPaintedFloorclothStriation.uv"
		;
connectAttr "StockPaintedFloorclothStriationChart.ofs" "StockPaintedFloorclothStriation.fs"
		;
connectAttr "StockPaintedFloorclothFibreTipsChart.o" "StockPaintedFloorclothFibreTips.uv"
		;
connectAttr "StockPaintedFloorclothFibreTipsChart.ofs" "StockPaintedFloorclothFibreTips.fs"
		;
connectAttr "StockPaintedFloorclothLoomEndSpacing.o" "StockPaintedFloorclothLoomEnd.uv"
		;
connectAttr "StockPaintedFloorclothLoomEndSpacing.ofs" "StockPaintedFloorclothLoomEnd.fs"
		;
connectAttr "StockPaintedFloorclothLoomPickSpacing.o" "StockPaintedFloorclothLoomPick.uv"
		;
connectAttr "StockPaintedFloorclothLoomPickSpacing.ofs" "StockPaintedFloorclothLoomPick.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.o" "StockPaintedFloorclothTwillLift0.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.ofs" "StockPaintedFloorclothTwillLift0.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.o" "StockPaintedFloorclothTwillLift1.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.ofs" "StockPaintedFloorclothTwillLift1.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.o" "StockPaintedFloorclothTwillLift2.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.ofs" "StockPaintedFloorclothTwillLift2.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.o" "StockPaintedFloorclothTwillLift3.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.ofs" "StockPaintedFloorclothTwillLift3.fs"
		;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.o" "StockPaintedFloorclothTwillShuttle.uv"
		;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.ofs" "StockPaintedFloorclothTwillShuttle.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift0.oc" "StockPaintedFloorclothTwillShuttle.cel[0].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift1.oc" "StockPaintedFloorclothTwillShuttle.cel[1].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift2.oc" "StockPaintedFloorclothTwillShuttle.cel[2].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift3.oc" "StockPaintedFloorclothTwillShuttle.cel[3].ec"
		;
connectAttr "StockPaintedFloorclothLoomEnd.ocr" "StockPaintedFloorclothFloat.c1r"
		;
connectAttr "StockPaintedFloorclothLoomPick.ocr" "StockPaintedFloorclothFloat.c2r"
		;
connectAttr "StockPaintedFloorclothTwillShuttle.ocr" "StockPaintedFloorclothFloat.b"
		;
connectAttr "StockPaintedFloorclothThread0.o" "StockPaintedFloorclothThread.i1[0]"
		;
connectAttr "StockPaintedFloorclothThread1.o" "StockPaintedFloorclothThread.i1[1]"
		;
connectAttr "StockPaintedFloorclothFloat.opr" "StockPaintedFloorclothThread0.i1"
		;
connectAttr "StockPaintedFloorclothFibreTips.ocr" "StockPaintedFloorclothThread1.i1"
		;
connectAttr "StockPaintedFloorclothEastSpacing.o" "StockPaintedFloorclothEast.uv"
		;
connectAttr "StockPaintedFloorclothEastSpacing.ofs" "StockPaintedFloorclothEast.fs"
		;
connectAttr "StockPaintedFloorclothSouthSpacing.o" "StockPaintedFloorclothSouth.uv"
		;
connectAttr "StockPaintedFloorclothSouthSpacing.ofs" "StockPaintedFloorclothSouth.fs"
		;
connectAttr "StockPaintedFloorclothDiagonal0.o" "StockPaintedFloorclothDiagonal.i1[0]"
		;
connectAttr "StockPaintedFloorclothDiagonal1.o" "StockPaintedFloorclothDiagonal.i1[1]"
		;
connectAttr "StockPaintedFloorclothEast.ocr" "StockPaintedFloorclothDiagonal0.i1"
		;
connectAttr "StockPaintedFloorclothSouth.ocr" "StockPaintedFloorclothDiagonal1.i1"
		;
connectAttr "StockPaintedFloorclothEast.ocr" "StockPaintedFloorclothSquare.ft";
connectAttr "StockPaintedFloorclothSouth.ocr" "StockPaintedFloorclothSquare.st";
connectAttr "StockPaintedFloorclothEast.ocr" "StockPaintedFloorclothSquare.ctr";
connectAttr "StockPaintedFloorclothSouth.ocr" "StockPaintedFloorclothSquare.cfr"
		;
connectAttr "StockPaintedFloorclothSquare.ocr" "StockPaintedFloorclothPolygon.ft"
		;
connectAttr "StockPaintedFloorclothDiagonal.o1" "StockPaintedFloorclothPolygon.st"
		;
connectAttr "StockPaintedFloorclothSquare.ocr" "StockPaintedFloorclothPolygon.ctr"
		;
connectAttr "StockPaintedFloorclothDiagonal.o1" "StockPaintedFloorclothPolygon.cfr"
		;
connectAttr "StockPaintedFloorclothRadius0.o" "StockPaintedFloorclothRadius.i1[0]"
		;
connectAttr "StockPaintedFloorclothPolygon.ocr" "StockPaintedFloorclothRadius0.i1"
		;
connectAttr "StockPaintedFloorclothRadius.o1" "StockPaintedFloorclothBorder.v";
connectAttr "StockPaintedFloorclothCornerPinSpacing.o" "StockPaintedFloorclothCornerPin.uv"
		;
connectAttr "StockPaintedFloorclothCornerPinSpacing.ofs" "StockPaintedFloorclothCornerPin.fs"
		;
connectAttr "StockPaintedFloorclothPaint0.o" "StockPaintedFloorclothPaint.i1[0]"
		;
connectAttr "StockPaintedFloorclothPaint1.o" "StockPaintedFloorclothPaint.i1[1]"
		;
connectAttr "StockPaintedFloorclothBorder.ocr" "StockPaintedFloorclothPaint0.i1"
		;
connectAttr "StockPaintedFloorclothCornerPin.ocr" "StockPaintedFloorclothPaint1.i1"
		;
connectAttr "StockPaintedFloorclothCanvas0.o" "StockPaintedFloorclothCanvas.i1[0]"
		;
connectAttr "StockPaintedFloorclothCanvas1.o" "StockPaintedFloorclothCanvas.i1[1]"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothCanvas0.i1"
		;
connectAttr "StockPaintedFloorclothBorder.ocr" "StockPaintedFloorclothCanvas1.i1"
		;
connectAttr "StockPaintedFloorclothImpression0.o" "StockPaintedFloorclothImpression.i1[0]"
		;
connectAttr "StockPaintedFloorclothImpression1.o" "StockPaintedFloorclothImpression.i1[1]"
		;
connectAttr "StockPaintedFloorclothImpression2.o" "StockPaintedFloorclothImpression.i1[2]"
		;
connectAttr "StockPaintedFloorclothImpression3.o" "StockPaintedFloorclothImpression.i1[3]"
		;
connectAttr "StockPaintedFloorclothPaint.o1" "StockPaintedFloorclothImpression0.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothImpression1.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothImpression2.i1"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothImpression3.i1"
		;
connectAttr "StockPaintedFloorclothContact0.o" "StockPaintedFloorclothContact.i1[0]"
		;
connectAttr "StockPaintedFloorclothContact1.o" "StockPaintedFloorclothContact.i1[1]"
		;
connectAttr "StockPaintedFloorclothContact2.o" "StockPaintedFloorclothContact.i1[2]"
		;
connectAttr "StockPaintedFloorclothContact3.o" "StockPaintedFloorclothContact.i1[3]"
		;
connectAttr "StockPaintedFloorclothCanvas.o1" "StockPaintedFloorclothContact0.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothContact1.i1"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothContact2.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothContact3.i1"
		;
connectAttr "StockPaintedFloorclothSizing0.o" "StockPaintedFloorclothSizing.i1[0]"
		;
connectAttr "StockPaintedFloorclothSizing1.o" "StockPaintedFloorclothSizing.i1[1]"
		;
connectAttr "StockPaintedFloorclothSizing2.o" "StockPaintedFloorclothSizing.i1[2]"
		;
connectAttr "StockPaintedFloorclothSizing3.o" "StockPaintedFloorclothSizing.i1[3]"
		;
connectAttr "StockPaintedFloorclothCornerPin.ocr" "StockPaintedFloorclothSizing0.i1"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothSizing1.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothSizing2.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothSizing3.i1"
		;
connectAttr "StockPaintedFloorclothImpression.o1" "StockPaintedFloorclothPigment.v"
		;
connectAttr "StockPaintedFloorclothSizing.o1" "StockPaintedFloorclothScatter.v";
connectAttr "StockPaintedFloorclothContact.o1" "StockPaintedFloorclothSection.v"
		;
connectAttr "StockPaintedFloorclothSection.ocr" "StockPaintedFloorclothStrike.bv"
		;
connectAttr "StockPaintedFloorclothPigment.oc" "StockPaintedFloorcloth.base_color"
		;
connectAttr "StockPaintedFloorclothScatter.ocr" "StockPaintedFloorcloth.specular_roughness"
		;
connectAttr "StockPaintedFloorclothStrike.o" "StockPaintedFloorcloth.n";
connectAttr "StockPaintedFloorcloth.out" "StockPaintedFloorclothSG.ss";
connectAttr "StockPaintedFloorclothBenchShape.iog" "StockPaintedFloorclothSG.dsm"
		 -na;
connectAttr "StockPaintedFloorclothSG.msg" "materialInfo5.sg";
connectAttr "StockPaintedFloorcloth.widthCm" "polyPlane5.w";
connectAttr "StockPaintedFloorcloth.heightCm" "polyPlane5.h";
connectAttr "polyPlane5.out" "polyMoveVertex17.ip";
connectAttr "StockPaintedFloorclothBenchShape.wm" "polyMoveVertex17.mp";
connectAttr "polyMoveVertex17.out" "polyMoveVertex18.ip";
connectAttr "StockPaintedFloorclothBenchShape.wm" "polyMoveVertex18.mp";
connectAttr "StockPaintedFloorclothSection.ocr" "StockPaintedFloorclothReading.i1x"
		;
connectAttr "StockPaintedFloorclothScatter.ocr" "StockPaintedFloorclothReading.i1y"
		;
connectAttr "StockKamptuliconFormationChart.o" "StockKamptuliconFormation.uv";
connectAttr "StockKamptuliconFormationChart.ofs" "StockKamptuliconFormation.fs";
connectAttr "StockKamptuliconStriationChart.o" "StockKamptuliconStriation.uv";
connectAttr "StockKamptuliconStriationChart.ofs" "StockKamptuliconStriation.fs";
connectAttr "StockKamptuliconFibreTipsChart.o" "StockKamptuliconFibreTips.uv";
connectAttr "StockKamptuliconFibreTipsChart.ofs" "StockKamptuliconFibreTips.fs";
connectAttr "StockKamptuliconCrushedDustChart.o" "StockKamptuliconCrushedDust.uv"
		;
connectAttr "StockKamptuliconCrushedDustChart.ofs" "StockKamptuliconCrushedDust.fs"
		;
connectAttr "StockKamptuliconCrushedDust.ocr" "StockKamptuliconMineralEdges.v";
connectAttr "StockKamptuliconMineralEdges.ocr" "StockKamptuliconFines.c1r";
connectAttr "StockKamptuliconFibreTips.ocr" "StockKamptuliconFines.c2r";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconFines.b";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconRubber.v";
connectAttr "StockKamptuliconPressedCorkChart.o" "StockKamptuliconPressedCork.uv"
		;
connectAttr "StockKamptuliconPressedCorkChart.ofs" "StockKamptuliconPressedCork.fs"
		;
connectAttr "StockKamptuliconPressedCork.ocr" "StockKamptuliconCorkCut.v";
connectAttr "StockKamptuliconBlend0.o" "StockKamptuliconBlend.i1[0]";
connectAttr "StockKamptuliconBlend1.o" "StockKamptuliconBlend.i1[1]";
connectAttr "StockKamptuliconRubber.ocr" "StockKamptuliconBlend0.i1";
connectAttr "StockKamptuliconCorkCut.ocr" "StockKamptuliconBlend1.i1";
connectAttr "StockKamptuliconRubber.ocr" "StockKamptuliconRolledMix.c1r";
connectAttr "StockKamptuliconCorkCut.ocr" "StockKamptuliconRolledMix.c2r";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconRolledMix.b";
connectAttr "StockKamptuliconImpression0.o" "StockKamptuliconImpression.i1[0]";
connectAttr "StockKamptuliconImpression1.o" "StockKamptuliconImpression.i1[1]";
connectAttr "StockKamptuliconImpression2.o" "StockKamptuliconImpression.i1[2]";
connectAttr "StockKamptuliconImpression3.o" "StockKamptuliconImpression.i1[3]";
connectAttr "StockKamptuliconBlend.o1" "StockKamptuliconImpression0.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconImpression1.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconImpression2.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconImpression3.i1";
connectAttr "StockKamptuliconContact0.o" "StockKamptuliconContact.i1[0]";
connectAttr "StockKamptuliconContact1.o" "StockKamptuliconContact.i1[1]";
connectAttr "StockKamptuliconContact2.o" "StockKamptuliconContact.i1[2]";
connectAttr "StockKamptuliconContact3.o" "StockKamptuliconContact.i1[3]";
connectAttr "StockKamptuliconRolledMix.opr" "StockKamptuliconContact0.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconContact1.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconContact2.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconContact3.i1";
connectAttr "StockKamptuliconSizing0.o" "StockKamptuliconSizing.i1[0]";
connectAttr "StockKamptuliconSizing1.o" "StockKamptuliconSizing.i1[1]";
connectAttr "StockKamptuliconSizing2.o" "StockKamptuliconSizing.i1[2]";
connectAttr "StockKamptuliconSizing3.o" "StockKamptuliconSizing.i1[3]";
connectAttr "StockKamptuliconPressedCork.ocr" "StockKamptuliconSizing0.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconSizing1.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconSizing2.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconSizing3.i1";
connectAttr "StockKamptuliconImpression.o1" "StockKamptuliconPigment.v";
connectAttr "StockKamptuliconSizing.o1" "StockKamptuliconScatter.v";
connectAttr "StockKamptuliconContact.o1" "StockKamptuliconSection.v";
connectAttr "StockKamptuliconSection.ocr" "StockKamptuliconStrike.bv";
connectAttr "StockKamptuliconPigment.oc" "StockKamptulicon.base_color";
connectAttr "StockKamptuliconScatter.ocr" "StockKamptulicon.specular_roughness";
connectAttr "StockKamptuliconStrike.o" "StockKamptulicon.n";
connectAttr "StockKamptulicon.out" "StockKamptuliconSG.ss";
connectAttr "StockKamptuliconBenchShape.iog" "StockKamptuliconSG.dsm" -na;
connectAttr "StockKamptuliconSG.msg" "materialInfo6.sg";
connectAttr "StockKamptulicon.widthCm" "polyPlane6.w";
connectAttr "StockKamptulicon.heightCm" "polyPlane6.h";
connectAttr "polyPlane6.out" "polyMoveVertex19.ip";
connectAttr "StockKamptuliconBenchShape.wm" "polyMoveVertex19.mp";
connectAttr "polyMoveVertex19.out" "polyMoveVertex20.ip";
connectAttr "StockKamptuliconBenchShape.wm" "polyMoveVertex20.mp";
connectAttr "StockKamptuliconSection.ocr" "StockKamptuliconReading.i1x";
connectAttr "StockKamptuliconScatter.ocr" "StockKamptuliconReading.i1y";
connectAttr "StockLinoleumFormationChart.o" "StockLinoleumFormation.uv";
connectAttr "StockLinoleumFormationChart.ofs" "StockLinoleumFormation.fs";
connectAttr "StockLinoleumStriationChart.o" "StockLinoleumStriation.uv";
connectAttr "StockLinoleumStriationChart.ofs" "StockLinoleumStriation.fs";
connectAttr "StockLinoleumFibreTipsChart.o" "StockLinoleumFibreTips.uv";
connectAttr "StockLinoleumFibreTipsChart.ofs" "StockLinoleumFibreTips.fs";
connectAttr "StockLinoleumCrushedDustChart.o" "StockLinoleumCrushedDust.uv";
connectAttr "StockLinoleumCrushedDustChart.ofs" "StockLinoleumCrushedDust.fs";
connectAttr "StockLinoleumCrushedDust.ocr" "StockLinoleumMineralEdges.v";
connectAttr "StockLinoleumMineralEdges.ocr" "StockLinoleumFines.c1r";
connectAttr "StockLinoleumFibreTips.ocr" "StockLinoleumFines.c2r";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumFines.b";
connectAttr "StockLinoleumCalenderChart.o" "StockLinoleumCalender.uv";
connectAttr "StockLinoleumCalenderChart.ofs" "StockLinoleumCalender.fs";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumGranulate.v";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumMarbling.c1r";
connectAttr "StockLinoleumGranulate.ocr" "StockLinoleumMarbling.c2r";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumMarbling.b";
connectAttr "StockLinoleumDrawn0.o" "StockLinoleumDrawn.i1[0]";
connectAttr "StockLinoleumDrawn1.o" "StockLinoleumDrawn.i1[1]";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumDrawn0.i1";
connectAttr "StockLinoleumGranulate.ocr" "StockLinoleumDrawn1.i1";
connectAttr "StockLinoleumImpression0.o" "StockLinoleumImpression.i1[0]";
connectAttr "StockLinoleumImpression1.o" "StockLinoleumImpression.i1[1]";
connectAttr "StockLinoleumImpression2.o" "StockLinoleumImpression.i1[2]";
connectAttr "StockLinoleumImpression3.o" "StockLinoleumImpression.i1[3]";
connectAttr "StockLinoleumMarbling.opr" "StockLinoleumImpression0.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumImpression1.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumImpression2.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumImpression3.i1";
connectAttr "StockLinoleumContact0.o" "StockLinoleumContact.i1[0]";
connectAttr "StockLinoleumContact1.o" "StockLinoleumContact.i1[1]";
connectAttr "StockLinoleumContact2.o" "StockLinoleumContact.i1[2]";
connectAttr "StockLinoleumContact3.o" "StockLinoleumContact.i1[3]";
connectAttr "StockLinoleumDrawn.o1" "StockLinoleumContact0.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumContact1.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumContact2.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumContact3.i1";
connectAttr "StockLinoleumSizing0.o" "StockLinoleumSizing.i1[0]";
connectAttr "StockLinoleumSizing1.o" "StockLinoleumSizing.i1[1]";
connectAttr "StockLinoleumSizing2.o" "StockLinoleumSizing.i1[2]";
connectAttr "StockLinoleumSizing3.o" "StockLinoleumSizing.i1[3]";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumSizing0.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumSizing1.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumSizing2.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumSizing3.i1";
connectAttr "StockLinoleumImpression.o1" "StockLinoleumPigment.v";
connectAttr "StockLinoleumSizing.o1" "StockLinoleumScatter.v";
connectAttr "StockLinoleumContact.o1" "StockLinoleumSection.v";
connectAttr "StockLinoleumSection.ocr" "StockLinoleumStrike.bv";
connectAttr "StockLinoleumPigment.oc" "StockLinoleum.base_color";
connectAttr "StockLinoleumScatter.ocr" "StockLinoleum.specular_roughness";
connectAttr "StockLinoleumStrike.o" "StockLinoleum.n";
connectAttr "StockLinoleum.out" "StockLinoleumSG.ss";
connectAttr "StockLinoleumBenchShape.iog" "StockLinoleumSG.dsm" -na;
connectAttr "StockLinoleumSG.msg" "materialInfo7.sg";
connectAttr "StockLinoleum.widthCm" "polyPlane7.w";
connectAttr "StockLinoleum.heightCm" "polyPlane7.h";
connectAttr "polyPlane7.out" "polyMoveVertex21.ip";
connectAttr "StockLinoleumBenchShape.wm" "polyMoveVertex21.mp";
connectAttr "polyMoveVertex21.out" "polyMoveVertex22.ip";
connectAttr "StockLinoleumBenchShape.wm" "polyMoveVertex22.mp";
connectAttr "StockLinoleumSection.ocr" "StockLinoleumReading.i1x";
connectAttr "StockLinoleumScatter.ocr" "StockLinoleumReading.i1y";
connectAttr "StockPulpReliefCeilingPaperFormationChart.o" "StockPulpReliefCeilingPaperFormation.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFormationChart.ofs" "StockPulpReliefCeilingPaperFormation.fs"
		;
connectAttr "StockPulpReliefCeilingPaperStriationChart.o" "StockPulpReliefCeilingPaperStriation.uv"
		;
connectAttr "StockPulpReliefCeilingPaperStriationChart.ofs" "StockPulpReliefCeilingPaperStriation.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.o" "StockPulpReliefCeilingPaperFibreTips.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.ofs" "StockPulpReliefCeilingPaperFibreTips.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.o" "StockPulpReliefCeilingPaperFeltSide.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.ofs" "StockPulpReliefCeilingPaperFeltSide.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSide.ocr" "StockPulpReliefCeilingPaperFibreEnds.v"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre0.o" "StockPulpReliefCeilingPaperShortFibre.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre1.o" "StockPulpReliefCeilingPaperShortFibre.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre2.o" "StockPulpReliefCeilingPaperShortFibre.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTips.ocr" "StockPulpReliefCeilingPaperShortFibre0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFibreEnds.ocr" "StockPulpReliefCeilingPaperShortFibre1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperShortFibre2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperArchSpacing.o" "StockPulpReliefCeilingPaperArch.uv"
		;
connectAttr "StockPulpReliefCeilingPaperArchSpacing.ofs" "StockPulpReliefCeilingPaperArch.fs"
		;
connectAttr "StockPulpReliefCeilingPaperCrossingSpacing.o" "StockPulpReliefCeilingPaperCrossing.uv"
		;
connectAttr "StockPulpReliefCeilingPaperCrossingSpacing.ofs" "StockPulpReliefCeilingPaperCrossing.fs"
		;
connectAttr "StockPulpReliefCeilingPaperLattice0.o" "StockPulpReliefCeilingPaperLattice.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperLattice1.o" "StockPulpReliefCeilingPaperLattice.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperArch.ocr" "StockPulpReliefCeilingPaperLattice0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperCrossing.ocr" "StockPulpReliefCeilingPaperLattice1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperLattice.o1" "StockPulpReliefCeilingPaperOgee.v"
		;
connectAttr "StockPulpReliefCeilingPaperRosetteSpacing.o" "StockPulpReliefCeilingPaperRosette.uv"
		;
connectAttr "StockPulpReliefCeilingPaperRosetteSpacing.ofs" "StockPulpReliefCeilingPaperRosette.fs"
		;
connectAttr "StockPulpReliefCeilingPaperHalfMoonSpacing.o" "StockPulpReliefCeilingPaperHalfMoon.uv"
		;
connectAttr "StockPulpReliefCeilingPaperHalfMoonSpacing.ofs" "StockPulpReliefCeilingPaperHalfMoon.fs"
		;
connectAttr "StockPulpReliefCeilingPaperBeadSpacing.o" "StockPulpReliefCeilingPaperBead.uv"
		;
connectAttr "StockPulpReliefCeilingPaperBeadSpacing.ofs" "StockPulpReliefCeilingPaperBead.fs"
		;
connectAttr "StockPulpReliefCeilingPaperBead.ocr" "StockPulpReliefCeilingPaperBeadedBand.c1r"
		;
connectAttr "StockPulpReliefCeilingPaperOgee.ocr" "StockPulpReliefCeilingPaperBeadedBand.c2r"
		;
connectAttr "StockPulpReliefCeilingPaperOgee.ocr" "StockPulpReliefCeilingPaperBeadedBand.b"
		;
connectAttr "StockPulpReliefCeilingPaperRosette.ocr" "StockPulpReliefCeilingPaperBosses.ft"
		;
connectAttr "StockPulpReliefCeilingPaperHalfMoon.ocr" "StockPulpReliefCeilingPaperBosses.st"
		;
connectAttr "StockPulpReliefCeilingPaperRosette.ocr" "StockPulpReliefCeilingPaperBosses.ctr"
		;
connectAttr "StockPulpReliefCeilingPaperHalfMoon.ocr" "StockPulpReliefCeilingPaperBosses.cfr"
		;
connectAttr "StockPulpReliefCeilingPaperOgee.ocr" "StockPulpReliefCeilingPaperRibs.ft"
		;
connectAttr "StockPulpReliefCeilingPaperBosses.ocr" "StockPulpReliefCeilingPaperRibs.st"
		;
connectAttr "StockPulpReliefCeilingPaperOgee.ocr" "StockPulpReliefCeilingPaperRibs.ctr"
		;
connectAttr "StockPulpReliefCeilingPaperBosses.ocr" "StockPulpReliefCeilingPaperRibs.cfr"
		;
connectAttr "StockPulpReliefCeilingPaperTabletSpacing.o" "StockPulpReliefCeilingPaperTablet.uv"
		;
connectAttr "StockPulpReliefCeilingPaperTabletSpacing.ofs" "StockPulpReliefCeilingPaperTablet.fs"
		;
connectAttr "StockPulpReliefCeilingPaperTablet.ocr" "StockPulpReliefCeilingPaperCoffering.c1r"
		;
connectAttr "StockPulpReliefCeilingPaperRosette.ocr" "StockPulpReliefCeilingPaperCoffering.c2r"
		;
connectAttr "StockPulpReliefCeilingPaperBeadedBand.opr" "StockPulpReliefCeilingPaperCoffering.b"
		;
connectAttr "StockPulpReliefCeilingPaperWhitewash0.o" "StockPulpReliefCeilingPaperWhitewash.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperWhitewash1.o" "StockPulpReliefCeilingPaperWhitewash.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperRibs.ocr" "StockPulpReliefCeilingPaperWhitewash0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperCoffering.opr" "StockPulpReliefCeilingPaperWhitewash1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperRibs.ocr" "StockPulpReliefCeilingPaperCrown.ft"
		;
connectAttr "StockPulpReliefCeilingPaperCoffering.opr" "StockPulpReliefCeilingPaperCrown.st"
		;
connectAttr "StockPulpReliefCeilingPaperRibs.ocr" "StockPulpReliefCeilingPaperCrown.ctr"
		;
connectAttr "StockPulpReliefCeilingPaperCoffering.opr" "StockPulpReliefCeilingPaperCrown.cfr"
		;
connectAttr "StockPulpReliefCeilingPaperImpression0.o" "StockPulpReliefCeilingPaperImpression.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression1.o" "StockPulpReliefCeilingPaperImpression.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression2.o" "StockPulpReliefCeilingPaperImpression.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression3.o" "StockPulpReliefCeilingPaperImpression.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperWhitewash.o1" "StockPulpReliefCeilingPaperImpression0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperImpression1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperImpression2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperImpression3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperContact0.o" "StockPulpReliefCeilingPaperContact.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperContact1.o" "StockPulpReliefCeilingPaperContact.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperContact2.o" "StockPulpReliefCeilingPaperContact.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperContact3.o" "StockPulpReliefCeilingPaperContact.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperCrown.ocr" "StockPulpReliefCeilingPaperContact0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperContact1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperContact2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperContact3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperSizing0.o" "StockPulpReliefCeilingPaperSizing.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing1.o" "StockPulpReliefCeilingPaperSizing.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing2.o" "StockPulpReliefCeilingPaperSizing.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing3.o" "StockPulpReliefCeilingPaperSizing.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperTablet.ocr" "StockPulpReliefCeilingPaperSizing0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperSizing1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperSizing2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperSizing3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperImpression.o1" "StockPulpReliefCeilingPaperPigment.v"
		;
connectAttr "StockPulpReliefCeilingPaperSizing.o1" "StockPulpReliefCeilingPaperScatter.v"
		;
connectAttr "StockPulpReliefCeilingPaperContact.o1" "StockPulpReliefCeilingPaperSection.v"
		;
connectAttr "StockPulpReliefCeilingPaperSection.ocr" "StockPulpReliefCeilingPaperStrike.bv"
		;
connectAttr "StockPulpReliefCeilingPaperPigment.oc" "StockPulpReliefCeilingPaper.base_color"
		;
connectAttr "StockPulpReliefCeilingPaperScatter.ocr" "StockPulpReliefCeilingPaper.specular_roughness"
		;
connectAttr "StockPulpReliefCeilingPaperStrike.o" "StockPulpReliefCeilingPaper.n"
		;
connectAttr "StockPulpReliefCeilingPaper.out" "StockPulpReliefCeilingPaperSG.ss"
		;
connectAttr "StockPulpReliefCeilingPaperBenchShape.iog" "StockPulpReliefCeilingPaperSG.dsm"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSG.msg" "materialInfo8.sg";
connectAttr "StockPulpReliefCeilingPaper.widthCm" "polyPlane8.w";
connectAttr "StockPulpReliefCeilingPaper.heightCm" "polyPlane8.h";
connectAttr "polyPlane8.out" "polyMoveVertex23.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex23.mp";
connectAttr "polyMoveVertex23.out" "polyMoveVertex24.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex24.mp";
connectAttr "polyMoveVertex24.out" "polyMoveVertex25.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex25.mp";
connectAttr "polyMoveVertex25.out" "polyMoveVertex26.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex26.mp";
connectAttr "StockPulpReliefCeilingPaperSection.ocr" "StockPulpReliefCeilingPaperReading.i1x"
		;
connectAttr "StockPulpReliefCeilingPaperScatter.ocr" "StockPulpReliefCeilingPaperReading.i1y"
		;
connectAttr "StockImitationGiltLeatherHangingFormationChart.o" "StockImitationGiltLeatherHangingFormation.uv"
		;
connectAttr "StockImitationGiltLeatherHangingFormationChart.ofs" "StockImitationGiltLeatherHangingFormation.fs"
		;
connectAttr "StockImitationGiltLeatherHangingStriationChart.o" "StockImitationGiltLeatherHangingStriation.uv"
		;
connectAttr "StockImitationGiltLeatherHangingStriationChart.ofs" "StockImitationGiltLeatherHangingStriation.fs"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.o" "StockImitationGiltLeatherHangingFibreTips.uv"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.ofs" "StockImitationGiltLeatherHangingFibreTips.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.o" "StockImitationGiltLeatherHangingCrushedDust.uv"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.ofs" "StockImitationGiltLeatherHangingCrushedDust.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDust.ocr" "StockImitationGiltLeatherHangingMineralEdges.v"
		;
connectAttr "StockImitationGiltLeatherHangingMineralEdges.ocr" "StockImitationGiltLeatherHangingFines.c1r"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTips.ocr" "StockImitationGiltLeatherHangingFines.c2r"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingFines.b"
		;
connectAttr "StockImitationGiltLeatherHangingArchSpacing.o" "StockImitationGiltLeatherHangingArch.uv"
		;
connectAttr "StockImitationGiltLeatherHangingArchSpacing.ofs" "StockImitationGiltLeatherHangingArch.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrossingSpacing.o" "StockImitationGiltLeatherHangingCrossing.uv"
		;
connectAttr "StockImitationGiltLeatherHangingCrossingSpacing.ofs" "StockImitationGiltLeatherHangingCrossing.fs"
		;
connectAttr "StockImitationGiltLeatherHangingLattice0.o" "StockImitationGiltLeatherHangingLattice.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingLattice1.o" "StockImitationGiltLeatherHangingLattice.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingArch.ocr" "StockImitationGiltLeatherHangingLattice0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingCrossing.ocr" "StockImitationGiltLeatherHangingLattice1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingLattice.o1" "StockImitationGiltLeatherHangingOgee.v"
		;
connectAttr "StockImitationGiltLeatherHangingCrownLSpacing.o" "StockImitationGiltLeatherHangingCrownL.uv"
		;
connectAttr "StockImitationGiltLeatherHangingCrownLSpacing.ofs" "StockImitationGiltLeatherHangingCrownL.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrownRSpacing.o" "StockImitationGiltLeatherHangingCrownR.uv"
		;
connectAttr "StockImitationGiltLeatherHangingCrownRSpacing.ofs" "StockImitationGiltLeatherHangingCrownR.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrownL.ocr" "StockImitationGiltLeatherHangingCrownOverlap.ft"
		;
connectAttr "StockImitationGiltLeatherHangingCrownR.ocr" "StockImitationGiltLeatherHangingCrownOverlap.st"
		;
connectAttr "StockImitationGiltLeatherHangingCrownL.ocr" "StockImitationGiltLeatherHangingCrownOverlap.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingCrownR.ocr" "StockImitationGiltLeatherHangingCrownOverlap.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingCrownOverlap.ocr" "StockImitationGiltLeatherHangingCrownEdge.v"
		;
connectAttr "StockImitationGiltLeatherHangingLeftLSpacing.o" "StockImitationGiltLeatherHangingLeftL.uv"
		;
connectAttr "StockImitationGiltLeatherHangingLeftLSpacing.ofs" "StockImitationGiltLeatherHangingLeftL.fs"
		;
connectAttr "StockImitationGiltLeatherHangingLeftRSpacing.o" "StockImitationGiltLeatherHangingLeftR.uv"
		;
connectAttr "StockImitationGiltLeatherHangingLeftRSpacing.ofs" "StockImitationGiltLeatherHangingLeftR.fs"
		;
connectAttr "StockImitationGiltLeatherHangingLeftL.ocr" "StockImitationGiltLeatherHangingLeftOverlap.ft"
		;
connectAttr "StockImitationGiltLeatherHangingLeftR.ocr" "StockImitationGiltLeatherHangingLeftOverlap.st"
		;
connectAttr "StockImitationGiltLeatherHangingLeftL.ocr" "StockImitationGiltLeatherHangingLeftOverlap.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingLeftR.ocr" "StockImitationGiltLeatherHangingLeftOverlap.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingLeftOverlap.ocr" "StockImitationGiltLeatherHangingLeftEdge.v"
		;
connectAttr "StockImitationGiltLeatherHangingRightLSpacing.o" "StockImitationGiltLeatherHangingRightL.uv"
		;
connectAttr "StockImitationGiltLeatherHangingRightLSpacing.ofs" "StockImitationGiltLeatherHangingRightL.fs"
		;
connectAttr "StockImitationGiltLeatherHangingRightRSpacing.o" "StockImitationGiltLeatherHangingRightR.uv"
		;
connectAttr "StockImitationGiltLeatherHangingRightRSpacing.ofs" "StockImitationGiltLeatherHangingRightR.fs"
		;
connectAttr "StockImitationGiltLeatherHangingRightL.ocr" "StockImitationGiltLeatherHangingRightOverlap.ft"
		;
connectAttr "StockImitationGiltLeatherHangingRightR.ocr" "StockImitationGiltLeatherHangingRightOverlap.st"
		;
connectAttr "StockImitationGiltLeatherHangingRightL.ocr" "StockImitationGiltLeatherHangingRightOverlap.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingRightR.ocr" "StockImitationGiltLeatherHangingRightOverlap.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingRightOverlap.ocr" "StockImitationGiltLeatherHangingRightEdge.v"
		;
connectAttr "StockImitationGiltLeatherHangingLeftEdge.ocr" "StockImitationGiltLeatherHangingLeafPair.ft"
		;
connectAttr "StockImitationGiltLeatherHangingRightEdge.ocr" "StockImitationGiltLeatherHangingLeafPair.st"
		;
connectAttr "StockImitationGiltLeatherHangingLeftEdge.ocr" "StockImitationGiltLeatherHangingLeafPair.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingRightEdge.ocr" "StockImitationGiltLeatherHangingLeafPair.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingCrownEdge.ocr" "StockImitationGiltLeatherHangingFleur.ft"
		;
connectAttr "StockImitationGiltLeatherHangingLeafPair.ocr" "StockImitationGiltLeatherHangingFleur.st"
		;
connectAttr "StockImitationGiltLeatherHangingCrownEdge.ocr" "StockImitationGiltLeatherHangingFleur.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingLeafPair.ocr" "StockImitationGiltLeatherHangingFleur.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.o" "StockImitationGiltLeatherHangingBud.uv"
		;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.ofs" "StockImitationGiltLeatherHangingBud.fs"
		;
connectAttr "StockImitationGiltLeatherHangingFleur.ocr" "StockImitationGiltLeatherHangingTrefoil.ft"
		;
connectAttr "StockImitationGiltLeatherHangingBud.ocr" "StockImitationGiltLeatherHangingTrefoil.st"
		;
connectAttr "StockImitationGiltLeatherHangingFleur.ocr" "StockImitationGiltLeatherHangingTrefoil.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingBud.ocr" "StockImitationGiltLeatherHangingTrefoil.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingHalfDropSpacing.o" "StockImitationGiltLeatherHangingHalfDrop.uv"
		;
connectAttr "StockImitationGiltLeatherHangingHalfDropSpacing.ofs" "StockImitationGiltLeatherHangingHalfDrop.fs"
		;
connectAttr "StockImitationGiltLeatherHangingOgee.ocr" "StockImitationGiltLeatherHangingFrame.ft"
		;
connectAttr "StockImitationGiltLeatherHangingHalfDrop.ocr" "StockImitationGiltLeatherHangingFrame.st"
		;
connectAttr "StockImitationGiltLeatherHangingOgee.ocr" "StockImitationGiltLeatherHangingFrame.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingHalfDrop.ocr" "StockImitationGiltLeatherHangingFrame.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingFrame.ocr" "StockImitationGiltLeatherHangingRelief.ft"
		;
connectAttr "StockImitationGiltLeatherHangingTrefoil.ocr" "StockImitationGiltLeatherHangingRelief.st"
		;
connectAttr "StockImitationGiltLeatherHangingFrame.ocr" "StockImitationGiltLeatherHangingRelief.ctr"
		;
connectAttr "StockImitationGiltLeatherHangingTrefoil.ocr" "StockImitationGiltLeatherHangingRelief.cfr"
		;
connectAttr "StockImitationGiltLeatherHangingRelief.ocr" "StockImitationGiltLeatherHangingGiltSize.v"
		;
connectAttr "StockImitationGiltLeatherHangingGiltSize.ocr" "StockImitationGiltLeatherHangingFoil.c1r"
		;
connectAttr "StockImitationGiltLeatherHangingFrame.ocr" "StockImitationGiltLeatherHangingFoil.c2r"
		;
connectAttr "StockImitationGiltLeatherHangingTrefoil.ocr" "StockImitationGiltLeatherHangingFoil.b"
		;
connectAttr "StockImitationGiltLeatherHangingImpression0.o" "StockImitationGiltLeatherHangingImpression.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression1.o" "StockImitationGiltLeatherHangingImpression.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression2.o" "StockImitationGiltLeatherHangingImpression.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression3.o" "StockImitationGiltLeatherHangingImpression.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingFoil.opr" "StockImitationGiltLeatherHangingImpression0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingImpression1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingImpression2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingImpression3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingContact0.o" "StockImitationGiltLeatherHangingContact.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingContact1.o" "StockImitationGiltLeatherHangingContact.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingContact2.o" "StockImitationGiltLeatherHangingContact.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingContact3.o" "StockImitationGiltLeatherHangingContact.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingRelief.ocr" "StockImitationGiltLeatherHangingContact0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingContact1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingContact2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingContact3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingSizing0.o" "StockImitationGiltLeatherHangingSizing.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing1.o" "StockImitationGiltLeatherHangingSizing.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing2.o" "StockImitationGiltLeatherHangingSizing.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing3.o" "StockImitationGiltLeatherHangingSizing.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingGiltSize.ocr" "StockImitationGiltLeatherHangingSizing0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingSizing1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingSizing2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingSizing3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingImpression.o1" "StockImitationGiltLeatherHangingPigment.v"
		;
connectAttr "StockImitationGiltLeatherHangingSizing.o1" "StockImitationGiltLeatherHangingScatter.v"
		;
connectAttr "StockImitationGiltLeatherHangingContact.o1" "StockImitationGiltLeatherHangingSection.v"
		;
connectAttr "StockImitationGiltLeatherHangingSection.ocr" "StockImitationGiltLeatherHangingStrike.bv"
		;
connectAttr "StockImitationGiltLeatherHangingPigment.oc" "StockImitationGiltLeatherHanging.base_color"
		;
connectAttr "StockImitationGiltLeatherHangingScatter.ocr" "StockImitationGiltLeatherHanging.specular_roughness"
		;
connectAttr "StockImitationGiltLeatherHangingStrike.o" "StockImitationGiltLeatherHanging.n"
		;
connectAttr "StockImitationGiltLeatherHanging.out" "StockImitationGiltLeatherHangingSG.ss"
		;
connectAttr "StockImitationGiltLeatherHangingBenchShape.iog" "StockImitationGiltLeatherHangingSG.dsm"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSG.msg" "materialInfo9.sg";
connectAttr "StockImitationGiltLeatherHanging.widthCm" "polyPlane9.w";
connectAttr "StockImitationGiltLeatherHanging.heightCm" "polyPlane9.h";
connectAttr "polyPlane9.out" "polyMoveVertex27.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex27.mp"
		;
connectAttr "polyMoveVertex27.out" "polyMoveVertex28.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex28.mp"
		;
connectAttr "polyMoveVertex28.out" "polyMoveVertex29.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex29.mp"
		;
connectAttr "polyMoveVertex29.out" "polyMoveVertex30.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex30.mp"
		;
connectAttr "StockImitationGiltLeatherHangingSection.ocr" "StockImitationGiltLeatherHangingReading.i1x"
		;
connectAttr "StockImitationGiltLeatherHangingScatter.ocr" "StockImitationGiltLeatherHangingReading.i1y"
		;
connectAttr "StockWoodgrainPaperHangingFormationChart.o" "StockWoodgrainPaperHangingFormation.uv"
		;
connectAttr "StockWoodgrainPaperHangingFormationChart.ofs" "StockWoodgrainPaperHangingFormation.fs"
		;
connectAttr "StockWoodgrainPaperHangingStriationChart.o" "StockWoodgrainPaperHangingStriation.uv"
		;
connectAttr "StockWoodgrainPaperHangingStriationChart.ofs" "StockWoodgrainPaperHangingStriation.fs"
		;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.o" "StockWoodgrainPaperHangingFibreTips.uv"
		;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.ofs" "StockWoodgrainPaperHangingFibreTips.fs"
		;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.o" "StockWoodgrainPaperHangingFeltSide.uv"
		;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.ofs" "StockWoodgrainPaperHangingFeltSide.fs"
		;
connectAttr "StockWoodgrainPaperHangingFeltSide.ocr" "StockWoodgrainPaperHangingFibreEnds.v"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre0.o" "StockWoodgrainPaperHangingShortFibre.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre1.o" "StockWoodgrainPaperHangingShortFibre.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre2.o" "StockWoodgrainPaperHangingShortFibre.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingFibreTips.ocr" "StockWoodgrainPaperHangingShortFibre0.i1"
		;
connectAttr "StockWoodgrainPaperHangingFibreEnds.ocr" "StockWoodgrainPaperHangingShortFibre1.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingShortFibre2.i1"
		;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.o" "StockWoodgrainPaperHangingGround.uv"
		;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.ofs" "StockWoodgrainPaperHangingGround.fs"
		;
connectAttr "StockWoodgrainPaperHangingRaysChart.o" "StockWoodgrainPaperHangingRays.uv"
		;
connectAttr "StockWoodgrainPaperHangingRaysChart.ofs" "StockWoodgrainPaperHangingRays.fs"
		;
connectAttr "StockWoodgrainPaperHangingRays.ocr" "StockWoodgrainPaperHangingPrintedRay.v"
		;
connectAttr "StockWoodgrainPaperHangingGround.ocr" "StockWoodgrainPaperHangingComb.c1r"
		;
connectAttr "StockWoodgrainPaperHangingPrintedRay.ocr" "StockWoodgrainPaperHangingComb.c2r"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingComb.b"
		;
connectAttr "StockWoodgrainPaperHangingRoller0.o" "StockWoodgrainPaperHangingRoller.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingRoller1.o" "StockWoodgrainPaperHangingRoller.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingRoller0.i1"
		;
connectAttr "StockWoodgrainPaperHangingPrintedRay.ocr" "StockWoodgrainPaperHangingRoller1.i1"
		;
connectAttr "StockWoodgrainPaperHangingImpression0.o" "StockWoodgrainPaperHangingImpression.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingImpression1.o" "StockWoodgrainPaperHangingImpression.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingImpression2.o" "StockWoodgrainPaperHangingImpression.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingImpression3.o" "StockWoodgrainPaperHangingImpression.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingComb.opr" "StockWoodgrainPaperHangingImpression0.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingImpression1.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingImpression2.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingImpression3.i1"
		;
connectAttr "StockWoodgrainPaperHangingContact0.o" "StockWoodgrainPaperHangingContact.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingContact1.o" "StockWoodgrainPaperHangingContact.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingContact2.o" "StockWoodgrainPaperHangingContact.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingContact3.o" "StockWoodgrainPaperHangingContact.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingRoller.o1" "StockWoodgrainPaperHangingContact0.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingContact1.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingContact2.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingContact3.i1"
		;
connectAttr "StockWoodgrainPaperHangingSizing0.o" "StockWoodgrainPaperHangingSizing.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingSizing1.o" "StockWoodgrainPaperHangingSizing.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingSizing2.o" "StockWoodgrainPaperHangingSizing.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingSizing3.o" "StockWoodgrainPaperHangingSizing.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingGround.ocr" "StockWoodgrainPaperHangingSizing0.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingSizing1.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingSizing2.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingSizing3.i1"
		;
connectAttr "StockWoodgrainPaperHangingImpression.o1" "StockWoodgrainPaperHangingPigment.v"
		;
connectAttr "StockWoodgrainPaperHangingSizing.o1" "StockWoodgrainPaperHangingScatter.v"
		;
connectAttr "StockWoodgrainPaperHangingContact.o1" "StockWoodgrainPaperHangingSection.v"
		;
connectAttr "StockWoodgrainPaperHangingSection.ocr" "StockWoodgrainPaperHangingStrike.bv"
		;
connectAttr "StockWoodgrainPaperHangingPigment.oc" "StockWoodgrainPaperHanging.base_color"
		;
connectAttr "StockWoodgrainPaperHangingScatter.ocr" "StockWoodgrainPaperHanging.specular_roughness"
		;
connectAttr "StockWoodgrainPaperHangingStrike.o" "StockWoodgrainPaperHanging.n";
connectAttr "StockWoodgrainPaperHanging.out" "StockWoodgrainPaperHangingSG.ss";
connectAttr "StockWoodgrainPaperHangingBenchShape.iog" "StockWoodgrainPaperHangingSG.dsm"
		 -na;
connectAttr "StockWoodgrainPaperHangingSG.msg" "materialInfo10.sg";
connectAttr "StockWoodgrainPaperHanging.widthCm" "polyPlane10.w";
connectAttr "StockWoodgrainPaperHanging.heightCm" "polyPlane10.h";
connectAttr "polyPlane10.out" "polyMoveVertex31.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex31.mp";
connectAttr "polyMoveVertex31.out" "polyMoveVertex32.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex32.mp";
connectAttr "polyMoveVertex32.out" "polyMoveVertex33.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex33.mp";
connectAttr "polyMoveVertex33.out" "polyMoveVertex34.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex34.mp";
connectAttr "StockWoodgrainPaperHangingSection.ocr" "StockWoodgrainPaperHangingReading.i1x"
		;
connectAttr "StockWoodgrainPaperHangingScatter.ocr" "StockWoodgrainPaperHangingReading.i1y"
		;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.o" "StockInlaidCorkFloorCoveringFormation.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.ofs" "StockInlaidCorkFloorCoveringFormation.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.o" "StockInlaidCorkFloorCoveringStriation.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.ofs" "StockInlaidCorkFloorCoveringStriation.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.o" "StockInlaidCorkFloorCoveringFibreTips.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.ofs" "StockInlaidCorkFloorCoveringFibreTips.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.o" "StockInlaidCorkFloorCoveringCrushedDust.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.ofs" "StockInlaidCorkFloorCoveringCrushedDust.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDust.ocr" "StockInlaidCorkFloorCoveringMineralEdges.v"
		;
connectAttr "StockInlaidCorkFloorCoveringMineralEdges.ocr" "StockInlaidCorkFloorCoveringFines.c1r"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTips.ocr" "StockInlaidCorkFloorCoveringFines.c2r"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringFines.b"
		;
connectAttr "StockInlaidCorkFloorCoveringEastSpacing.o" "StockInlaidCorkFloorCoveringEast.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringEastSpacing.ofs" "StockInlaidCorkFloorCoveringEast.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringSouthSpacing.o" "StockInlaidCorkFloorCoveringSouth.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringSouthSpacing.ofs" "StockInlaidCorkFloorCoveringSouth.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringDiagonal0.o" "StockInlaidCorkFloorCoveringDiagonal.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringDiagonal1.o" "StockInlaidCorkFloorCoveringDiagonal.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringEast.ocr" "StockInlaidCorkFloorCoveringDiagonal0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringSouth.ocr" "StockInlaidCorkFloorCoveringDiagonal1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringEast.ocr" "StockInlaidCorkFloorCoveringSquare.ft"
		;
connectAttr "StockInlaidCorkFloorCoveringSouth.ocr" "StockInlaidCorkFloorCoveringSquare.st"
		;
connectAttr "StockInlaidCorkFloorCoveringEast.ocr" "StockInlaidCorkFloorCoveringSquare.ctr"
		;
connectAttr "StockInlaidCorkFloorCoveringSouth.ocr" "StockInlaidCorkFloorCoveringSquare.cfr"
		;
connectAttr "StockInlaidCorkFloorCoveringSquare.ocr" "StockInlaidCorkFloorCoveringPolygon.ft"
		;
connectAttr "StockInlaidCorkFloorCoveringDiagonal.o1" "StockInlaidCorkFloorCoveringPolygon.st"
		;
connectAttr "StockInlaidCorkFloorCoveringSquare.ocr" "StockInlaidCorkFloorCoveringPolygon.ctr"
		;
connectAttr "StockInlaidCorkFloorCoveringDiagonal.o1" "StockInlaidCorkFloorCoveringPolygon.cfr"
		;
connectAttr "StockInlaidCorkFloorCoveringRadius0.o" "StockInlaidCorkFloorCoveringRadius.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringPolygon.ocr" "StockInlaidCorkFloorCoveringRadius0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringRadius.o1" "StockInlaidCorkFloorCoveringBorder.v"
		;
connectAttr "StockInlaidCorkFloorCoveringCornerPinSpacing.o" "StockInlaidCorkFloorCoveringCornerPin.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringCornerPinSpacing.ofs" "StockInlaidCorkFloorCoveringCornerPin.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringPaint0.o" "StockInlaidCorkFloorCoveringPaint.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringPaint1.o" "StockInlaidCorkFloorCoveringPaint.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringBorder.ocr" "StockInlaidCorkFloorCoveringPaint0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringCornerPin.ocr" "StockInlaidCorkFloorCoveringPaint1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringRadius.o1" "StockInlaidCorkFloorCoveringInlay.v"
		;
connectAttr "StockInlaidCorkFloorCoveringInlay.ocr" "StockInlaidCorkFloorCoveringChipColour.c1r"
		;
connectAttr "StockInlaidCorkFloorCoveringPaint.o1" "StockInlaidCorkFloorCoveringChipColour.c2r"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringChipColour.b"
		;
connectAttr "StockInlaidCorkFloorCoveringRolled0.o" "StockInlaidCorkFloorCoveringRolled.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringRolled1.o" "StockInlaidCorkFloorCoveringRolled.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringRolled0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringBorder.ocr" "StockInlaidCorkFloorCoveringRolled1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression0.o" "StockInlaidCorkFloorCoveringImpression.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression1.o" "StockInlaidCorkFloorCoveringImpression.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression2.o" "StockInlaidCorkFloorCoveringImpression.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression3.o" "StockInlaidCorkFloorCoveringImpression.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringChipColour.opr" "StockInlaidCorkFloorCoveringImpression0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringImpression1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringImpression2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringImpression3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringContact0.o" "StockInlaidCorkFloorCoveringContact.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact1.o" "StockInlaidCorkFloorCoveringContact.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact2.o" "StockInlaidCorkFloorCoveringContact.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact3.o" "StockInlaidCorkFloorCoveringContact.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringRolled.o1" "StockInlaidCorkFloorCoveringContact0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringContact1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringContact2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringContact3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing0.o" "StockInlaidCorkFloorCoveringSizing.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing1.o" "StockInlaidCorkFloorCoveringSizing.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing2.o" "StockInlaidCorkFloorCoveringSizing.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing3.o" "StockInlaidCorkFloorCoveringSizing.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringPaint.o1" "StockInlaidCorkFloorCoveringSizing0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringSizing1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringSizing2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringSizing3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression.o1" "StockInlaidCorkFloorCoveringPigment.v"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing.o1" "StockInlaidCorkFloorCoveringScatter.v"
		;
connectAttr "StockInlaidCorkFloorCoveringContact.o1" "StockInlaidCorkFloorCoveringSection.v"
		;
connectAttr "StockInlaidCorkFloorCoveringSection.ocr" "StockInlaidCorkFloorCoveringStrike.bv"
		;
connectAttr "StockInlaidCorkFloorCoveringPigment.oc" "StockInlaidCorkFloorCovering.base_color"
		;
connectAttr "StockInlaidCorkFloorCoveringScatter.ocr" "StockInlaidCorkFloorCovering.specular_roughness"
		;
connectAttr "StockInlaidCorkFloorCoveringStrike.o" "StockInlaidCorkFloorCovering.n"
		;
connectAttr "StockInlaidCorkFloorCovering.out" "StockInlaidCorkFloorCoveringSG.ss"
		;
connectAttr "StockInlaidCorkFloorCoveringBenchShape.iog" "StockInlaidCorkFloorCoveringSG.dsm"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSG.msg" "materialInfo11.sg";
connectAttr "StockInlaidCorkFloorCovering.widthCm" "polyPlane11.w";
connectAttr "StockInlaidCorkFloorCovering.heightCm" "polyPlane11.h";
connectAttr "polyPlane11.out" "polyMoveVertex35.ip";
connectAttr "StockInlaidCorkFloorCoveringBenchShape.wm" "polyMoveVertex35.mp";
connectAttr "polyMoveVertex35.out" "polyMoveVertex36.ip";
connectAttr "StockInlaidCorkFloorCoveringBenchShape.wm" "polyMoveVertex36.mp";
connectAttr "StockInlaidCorkFloorCoveringSection.ocr" "StockInlaidCorkFloorCoveringReading.i1x"
		;
connectAttr "StockInlaidCorkFloorCoveringScatter.ocr" "StockInlaidCorkFloorCoveringReading.i1y"
		;
connectAttr "StockEmbossedBookbindersClothFormationChart.o" "StockEmbossedBookbindersClothFormation.uv"
		;
connectAttr "StockEmbossedBookbindersClothFormationChart.ofs" "StockEmbossedBookbindersClothFormation.fs"
		;
connectAttr "StockEmbossedBookbindersClothStriationChart.o" "StockEmbossedBookbindersClothStriation.uv"
		;
connectAttr "StockEmbossedBookbindersClothStriationChart.ofs" "StockEmbossedBookbindersClothStriation.fs"
		;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.o" "StockEmbossedBookbindersClothFibreTips.uv"
		;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.ofs" "StockEmbossedBookbindersClothFibreTips.fs"
		;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.o" "StockEmbossedBookbindersClothLoomEnd.uv"
		;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.ofs" "StockEmbossedBookbindersClothLoomEnd.fs"
		;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.o" "StockEmbossedBookbindersClothLoomPick.uv"
		;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.ofs" "StockEmbossedBookbindersClothLoomPick.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.o" "StockEmbossedBookbindersClothTwillLift0.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.ofs" "StockEmbossedBookbindersClothTwillLift0.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.o" "StockEmbossedBookbindersClothTwillLift1.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.ofs" "StockEmbossedBookbindersClothTwillLift1.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.o" "StockEmbossedBookbindersClothTwillLift2.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.ofs" "StockEmbossedBookbindersClothTwillLift2.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.o" "StockEmbossedBookbindersClothTwillLift3.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.ofs" "StockEmbossedBookbindersClothTwillLift3.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.o" "StockEmbossedBookbindersClothTwillShuttle.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.ofs" "StockEmbossedBookbindersClothTwillShuttle.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[0].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[1].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[2].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[3].ec"
		;
connectAttr "StockEmbossedBookbindersClothLoomEnd.ocr" "StockEmbossedBookbindersClothFloat.c1r"
		;
connectAttr "StockEmbossedBookbindersClothLoomPick.ocr" "StockEmbossedBookbindersClothFloat.c2r"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttle.ocr" "StockEmbossedBookbindersClothFloat.b"
		;
connectAttr "StockEmbossedBookbindersClothThread0.o" "StockEmbossedBookbindersClothThread.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothThread1.o" "StockEmbossedBookbindersClothThread.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothFloat.opr" "StockEmbossedBookbindersClothThread0.i1"
		;
connectAttr "StockEmbossedBookbindersClothFibreTips.ocr" "StockEmbossedBookbindersClothThread1.i1"
		;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.o" "StockEmbossedBookbindersClothWarp.uv"
		;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.ofs" "StockEmbossedBookbindersClothWarp.fs"
		;
connectAttr "StockEmbossedBookbindersClothFillSpacing.o" "StockEmbossedBookbindersClothFill.uv"
		;
connectAttr "StockEmbossedBookbindersClothFillSpacing.ofs" "StockEmbossedBookbindersClothFill.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.o" "StockEmbossedBookbindersClothPatternLift0.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.ofs" "StockEmbossedBookbindersClothPatternLift0.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.o" "StockEmbossedBookbindersClothPatternLift1.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.ofs" "StockEmbossedBookbindersClothPatternLift1.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.o" "StockEmbossedBookbindersClothPatternShuttle.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.ofs" "StockEmbossedBookbindersClothPatternShuttle.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0.oc" "StockEmbossedBookbindersClothPatternShuttle.cel[0].ec"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1.oc" "StockEmbossedBookbindersClothPatternShuttle.cel[1].ec"
		;
connectAttr "StockEmbossedBookbindersClothWarp.ocr" "StockEmbossedBookbindersClothFloatRow.c1r"
		;
connectAttr "StockEmbossedBookbindersClothFill.ocr" "StockEmbossedBookbindersClothFloatRow.c2r"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttle.ocr" "StockEmbossedBookbindersClothFloatRow.b"
		;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.o" "StockEmbossedBookbindersClothEmboss.uv"
		;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.ofs" "StockEmbossedBookbindersClothEmboss.fs"
		;
connectAttr "StockEmbossedBookbindersClothCloth0.o" "StockEmbossedBookbindersClothCloth.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothCloth1.o" "StockEmbossedBookbindersClothCloth.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothFloatRow.opr" "StockEmbossedBookbindersClothCloth0.i1"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothCloth1.i1"
		;
connectAttr "StockEmbossedBookbindersClothFloatRow.opr" "StockEmbossedBookbindersClothStamp.c1r"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothStamp.c2r"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothStamp.b"
		;
connectAttr "StockEmbossedBookbindersClothImpression0.o" "StockEmbossedBookbindersClothImpression.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothImpression1.o" "StockEmbossedBookbindersClothImpression.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothImpression2.o" "StockEmbossedBookbindersClothImpression.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothImpression3.o" "StockEmbossedBookbindersClothImpression.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothStamp.opr" "StockEmbossedBookbindersClothImpression0.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothImpression1.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothImpression2.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothImpression3.i1"
		;
connectAttr "StockEmbossedBookbindersClothContact0.o" "StockEmbossedBookbindersClothContact.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothContact1.o" "StockEmbossedBookbindersClothContact.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothContact2.o" "StockEmbossedBookbindersClothContact.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothContact3.o" "StockEmbossedBookbindersClothContact.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothCloth.o1" "StockEmbossedBookbindersClothContact0.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothContact1.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothContact2.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothContact3.i1"
		;
connectAttr "StockEmbossedBookbindersClothSizing0.o" "StockEmbossedBookbindersClothSizing.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothSizing1.o" "StockEmbossedBookbindersClothSizing.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothSizing2.o" "StockEmbossedBookbindersClothSizing.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothSizing3.o" "StockEmbossedBookbindersClothSizing.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothSizing0.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothSizing1.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothSizing2.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothSizing3.i1"
		;
connectAttr "StockEmbossedBookbindersClothImpression.o1" "StockEmbossedBookbindersClothPigment.v"
		;
connectAttr "StockEmbossedBookbindersClothSizing.o1" "StockEmbossedBookbindersClothScatter.v"
		;
connectAttr "StockEmbossedBookbindersClothContact.o1" "StockEmbossedBookbindersClothSection.v"
		;
connectAttr "StockEmbossedBookbindersClothSection.ocr" "StockEmbossedBookbindersClothStrike.bv"
		;
connectAttr "StockEmbossedBookbindersClothPigment.oc" "StockEmbossedBookbindersCloth.base_color"
		;
connectAttr "StockEmbossedBookbindersClothScatter.ocr" "StockEmbossedBookbindersCloth.specular_roughness"
		;
connectAttr "StockEmbossedBookbindersClothStrike.o" "StockEmbossedBookbindersCloth.n"
		;
connectAttr "StockEmbossedBookbindersCloth.out" "StockEmbossedBookbindersClothSG.ss"
		;
connectAttr "StockEmbossedBookbindersClothBenchShape.iog" "StockEmbossedBookbindersClothSG.dsm"
		 -na;
connectAttr "StockEmbossedBookbindersClothSG.msg" "materialInfo12.sg";
connectAttr "StockEmbossedBookbindersCloth.widthCm" "polyPlane12.w";
connectAttr "StockEmbossedBookbindersCloth.heightCm" "polyPlane12.h";
connectAttr "polyPlane12.out" "polyMoveVertex37.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex37.mp";
connectAttr "polyMoveVertex37.out" "polyMoveVertex38.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex38.mp";
connectAttr "polyMoveVertex38.out" "polyMoveVertex39.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex39.mp";
connectAttr "polyMoveVertex39.out" "polyMoveVertex40.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex40.mp";
connectAttr "polyMoveVertex40.out" "polyMoveVertex41.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex41.mp";
connectAttr "polyMoveVertex41.out" "polyMoveVertex42.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex42.mp";
connectAttr "StockEmbossedBookbindersClothSection.ocr" "StockEmbossedBookbindersClothReading.i1x"
		;
connectAttr "StockEmbossedBookbindersClothScatter.ocr" "StockEmbossedBookbindersClothReading.i1y"
		;
connectAttr "StockNeedlepointCanvasFormationChart.o" "StockNeedlepointCanvasFormation.uv"
		;
connectAttr "StockNeedlepointCanvasFormationChart.ofs" "StockNeedlepointCanvasFormation.fs"
		;
connectAttr "StockNeedlepointCanvasStriationChart.o" "StockNeedlepointCanvasStriation.uv"
		;
connectAttr "StockNeedlepointCanvasStriationChart.ofs" "StockNeedlepointCanvasStriation.fs"
		;
connectAttr "StockNeedlepointCanvasFibreTipsChart.o" "StockNeedlepointCanvasFibreTips.uv"
		;
connectAttr "StockNeedlepointCanvasFibreTipsChart.ofs" "StockNeedlepointCanvasFibreTips.fs"
		;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.o" "StockNeedlepointCanvasLoomEnd.uv"
		;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.ofs" "StockNeedlepointCanvasLoomEnd.fs"
		;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.o" "StockNeedlepointCanvasLoomPick.uv"
		;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.ofs" "StockNeedlepointCanvasLoomPick.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.o" "StockNeedlepointCanvasTwillLift0.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.ofs" "StockNeedlepointCanvasTwillLift0.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.o" "StockNeedlepointCanvasTwillLift1.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.ofs" "StockNeedlepointCanvasTwillLift1.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.o" "StockNeedlepointCanvasTwillLift2.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.ofs" "StockNeedlepointCanvasTwillLift2.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.o" "StockNeedlepointCanvasTwillLift3.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.ofs" "StockNeedlepointCanvasTwillLift3.fs"
		;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.o" "StockNeedlepointCanvasTwillShuttle.uv"
		;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.ofs" "StockNeedlepointCanvasTwillShuttle.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift0.oc" "StockNeedlepointCanvasTwillShuttle.cel[0].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift1.oc" "StockNeedlepointCanvasTwillShuttle.cel[1].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift2.oc" "StockNeedlepointCanvasTwillShuttle.cel[2].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift3.oc" "StockNeedlepointCanvasTwillShuttle.cel[3].ec"
		;
connectAttr "StockNeedlepointCanvasLoomEnd.ocr" "StockNeedlepointCanvasFloat.c1r"
		;
connectAttr "StockNeedlepointCanvasLoomPick.ocr" "StockNeedlepointCanvasFloat.c2r"
		;
connectAttr "StockNeedlepointCanvasTwillShuttle.ocr" "StockNeedlepointCanvasFloat.b"
		;
connectAttr "StockNeedlepointCanvasThread0.o" "StockNeedlepointCanvasThread.i1[0]"
		;
connectAttr "StockNeedlepointCanvasThread1.o" "StockNeedlepointCanvasThread.i1[1]"
		;
connectAttr "StockNeedlepointCanvasFloat.opr" "StockNeedlepointCanvasThread0.i1"
		;
connectAttr "StockNeedlepointCanvasFibreTips.ocr" "StockNeedlepointCanvasThread1.i1"
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.o" "StockNeedlepointCanvasWarp.uv"
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.ofs" "StockNeedlepointCanvasWarp.fs"
		;
connectAttr "StockNeedlepointCanvasFillSpacing.o" "StockNeedlepointCanvasFill.uv"
		;
connectAttr "StockNeedlepointCanvasFillSpacing.ofs" "StockNeedlepointCanvasFill.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.o" "StockNeedlepointCanvasPatternLift0.uv"
		;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.ofs" "StockNeedlepointCanvasPatternLift0.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.o" "StockNeedlepointCanvasPatternLift1.uv"
		;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.ofs" "StockNeedlepointCanvasPatternLift1.fs"
		;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.o" "StockNeedlepointCanvasPatternShuttle.uv"
		;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.ofs" "StockNeedlepointCanvasPatternShuttle.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift0.oc" "StockNeedlepointCanvasPatternShuttle.cel[0].ec"
		;
connectAttr "StockNeedlepointCanvasPatternLift1.oc" "StockNeedlepointCanvasPatternShuttle.cel[1].ec"
		;
connectAttr "StockNeedlepointCanvasWarp.ocr" "StockNeedlepointCanvasFloatRow.c1r"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasFloatRow.c2r"
		;
connectAttr "StockNeedlepointCanvasPatternShuttle.ocr" "StockNeedlepointCanvasFloatRow.b"
		;
connectAttr "StockNeedlepointCanvasEmbossSpacing.o" "StockNeedlepointCanvasEmboss.uv"
		;
connectAttr "StockNeedlepointCanvasEmbossSpacing.ofs" "StockNeedlepointCanvasEmboss.fs"
		;
connectAttr "StockNeedlepointCanvasCrossed0.o" "StockNeedlepointCanvasCrossed.i1[0]"
		;
connectAttr "StockNeedlepointCanvasCrossed1.o" "StockNeedlepointCanvasCrossed.i1[1]"
		;
connectAttr "StockNeedlepointCanvasWarp.ocr" "StockNeedlepointCanvasCrossed0.i1"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasCrossed1.i1"
		;
connectAttr "StockNeedlepointCanvasPaired0.o" "StockNeedlepointCanvasPaired.i1[0]"
		;
connectAttr "StockNeedlepointCanvasPaired1.o" "StockNeedlepointCanvasPaired.i1[1]"
		;
connectAttr "StockNeedlepointCanvasFloatRow.opr" "StockNeedlepointCanvasPaired0.i1"
		;
connectAttr "StockNeedlepointCanvasCrossed.o1" "StockNeedlepointCanvasPaired1.i1"
		;
connectAttr "StockNeedlepointCanvasImpression0.o" "StockNeedlepointCanvasImpression.i1[0]"
		;
connectAttr "StockNeedlepointCanvasImpression1.o" "StockNeedlepointCanvasImpression.i1[1]"
		;
connectAttr "StockNeedlepointCanvasImpression2.o" "StockNeedlepointCanvasImpression.i1[2]"
		;
connectAttr "StockNeedlepointCanvasImpression3.o" "StockNeedlepointCanvasImpression.i1[3]"
		;
connectAttr "StockNeedlepointCanvasFloatRow.opr" "StockNeedlepointCanvasImpression0.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasImpression1.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasImpression2.i1"
		;
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasImpression3.i1"
		;
connectAttr "StockNeedlepointCanvasContact0.o" "StockNeedlepointCanvasContact.i1[0]"
		;
connectAttr "StockNeedlepointCanvasContact1.o" "StockNeedlepointCanvasContact.i1[1]"
		;
connectAttr "StockNeedlepointCanvasContact2.o" "StockNeedlepointCanvasContact.i1[2]"
		;
connectAttr "StockNeedlepointCanvasContact3.o" "StockNeedlepointCanvasContact.i1[3]"
		;
connectAttr "StockNeedlepointCanvasPaired.o1" "StockNeedlepointCanvasContact0.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasContact1.i1"
		;
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasContact2.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasContact3.i1"
		;
connectAttr "StockNeedlepointCanvasSizing0.o" "StockNeedlepointCanvasSizing.i1[0]"
		;
connectAttr "StockNeedlepointCanvasSizing1.o" "StockNeedlepointCanvasSizing.i1[1]"
		;
connectAttr "StockNeedlepointCanvasSizing2.o" "StockNeedlepointCanvasSizing.i1[2]"
		;
connectAttr "StockNeedlepointCanvasSizing3.o" "StockNeedlepointCanvasSizing.i1[3]"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasSizing0.i1";
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasSizing1.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasSizing2.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasSizing3.i1"
		;
connectAttr "StockNeedlepointCanvasImpression.o1" "StockNeedlepointCanvasPigment.v"
		;
connectAttr "StockNeedlepointCanvasSizing.o1" "StockNeedlepointCanvasScatter.v";
connectAttr "StockNeedlepointCanvasContact.o1" "StockNeedlepointCanvasSection.v"
		;
connectAttr "StockNeedlepointCanvasCrossed.o1" "StockNeedlepointCanvasOpacity.v"
		;
connectAttr "StockNeedlepointCanvasSection.ocr" "StockNeedlepointCanvasStrike.bv"
		;
connectAttr "StockNeedlepointCanvasPigment.oc" "StockNeedlepointCanvas.base_color"
		;
connectAttr "StockNeedlepointCanvasScatter.ocr" "StockNeedlepointCanvas.specular_roughness"
		;
connectAttr "StockNeedlepointCanvasStrike.o" "StockNeedlepointCanvas.n";
connectAttr "StockNeedlepointCanvasOpacity.oc" "StockNeedlepointCanvas.opacity";
connectAttr "StockNeedlepointCanvas.out" "StockNeedlepointCanvasSG.ss";
connectAttr "StockNeedlepointCanvasBenchShape.iog" "StockNeedlepointCanvasSG.dsm"
		 -na;
connectAttr "StockNeedlepointCanvasSG.msg" "materialInfo13.sg";
connectAttr "StockNeedlepointCanvas.widthCm" "polyPlane13.w";
connectAttr "StockNeedlepointCanvas.heightCm" "polyPlane13.h";
connectAttr "polyPlane13.out" "polyMoveVertex43.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex43.mp";
connectAttr "polyMoveVertex43.out" "polyMoveVertex44.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex44.mp";
connectAttr "polyMoveVertex44.out" "polyMoveVertex45.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex45.mp";
connectAttr "polyMoveVertex45.out" "polyMoveVertex46.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex46.mp";
connectAttr "polyMoveVertex46.out" "polyMoveVertex47.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex47.mp";
connectAttr "polyMoveVertex47.out" "polyMoveVertex48.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex48.mp";
connectAttr "StockNeedlepointCanvasSection.ocr" "StockNeedlepointCanvasReading.i1x"
		;
connectAttr "StockNeedlepointCanvasScatter.ocr" "StockNeedlepointCanvasReading.i1y"
		;
connectAttr "StockNeedlepointCanvasOpacity.ocr" "StockNeedlepointCanvasReading.i1z"
		;
connectAttr "StockBerlinWoolWorkFormationChart.o" "StockBerlinWoolWorkFormation.uv"
		;
connectAttr "StockBerlinWoolWorkFormationChart.ofs" "StockBerlinWoolWorkFormation.fs"
		;
connectAttr "StockBerlinWoolWorkStriationChart.o" "StockBerlinWoolWorkStriation.uv"
		;
connectAttr "StockBerlinWoolWorkStriationChart.ofs" "StockBerlinWoolWorkStriation.fs"
		;
connectAttr "StockBerlinWoolWorkFibreTipsChart.o" "StockBerlinWoolWorkFibreTips.uv"
		;
connectAttr "StockBerlinWoolWorkFibreTipsChart.ofs" "StockBerlinWoolWorkFibreTips.fs"
		;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.o" "StockBerlinWoolWorkGuardHair.uv"
		;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.ofs" "StockBerlinWoolWorkGuardHair.fs"
		;
connectAttr "StockBerlinWoolWorkUndercoatChart.o" "StockBerlinWoolWorkUndercoat.uv"
		;
connectAttr "StockBerlinWoolWorkUndercoatChart.ofs" "StockBerlinWoolWorkUndercoat.fs"
		;
connectAttr "StockBerlinWoolWorkPoints0.o" "StockBerlinWoolWorkPoints.i1[0]";
connectAttr "StockBerlinWoolWorkPoints1.o" "StockBerlinWoolWorkPoints.i1[1]";
connectAttr "StockBerlinWoolWorkGuardHair.ocr" "StockBerlinWoolWorkPoints0.i1";
connectAttr "StockBerlinWoolWorkFibreTips.ocr" "StockBerlinWoolWorkPoints1.i1";
connectAttr "StockBerlinWoolWorkPoints.o1" "StockBerlinWoolWorkCombDirection.c1r"
		;
connectAttr "StockBerlinWoolWorkUndercoat.ocr" "StockBerlinWoolWorkCombDirection.c2r"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkCombDirection.b"
		;
connectAttr "StockBerlinWoolWorkWarpSpacing.o" "StockBerlinWoolWorkWarp.uv";
connectAttr "StockBerlinWoolWorkWarpSpacing.ofs" "StockBerlinWoolWorkWarp.fs";
connectAttr "StockBerlinWoolWorkFillSpacing.o" "StockBerlinWoolWorkFill.uv";
connectAttr "StockBerlinWoolWorkFillSpacing.ofs" "StockBerlinWoolWorkFill.fs";
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.o" "StockBerlinWoolWorkPatternLift0.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.ofs" "StockBerlinWoolWorkPatternLift0.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.o" "StockBerlinWoolWorkPatternLift1.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.ofs" "StockBerlinWoolWorkPatternLift1.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.o" "StockBerlinWoolWorkPatternLift2.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.ofs" "StockBerlinWoolWorkPatternLift2.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.o" "StockBerlinWoolWorkPatternLift3.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.ofs" "StockBerlinWoolWorkPatternLift3.fs"
		;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.o" "StockBerlinWoolWorkPatternShuttle.uv"
		;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.ofs" "StockBerlinWoolWorkPatternShuttle.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift0.oc" "StockBerlinWoolWorkPatternShuttle.cel[0].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift1.oc" "StockBerlinWoolWorkPatternShuttle.cel[1].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift2.oc" "StockBerlinWoolWorkPatternShuttle.cel[2].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift3.oc" "StockBerlinWoolWorkPatternShuttle.cel[3].ec"
		;
connectAttr "StockBerlinWoolWorkWarp.ocr" "StockBerlinWoolWorkFloatRow.c1r";
connectAttr "StockBerlinWoolWorkFill.ocr" "StockBerlinWoolWorkFloatRow.c2r";
connectAttr "StockBerlinWoolWorkPatternShuttle.ocr" "StockBerlinWoolWorkFloatRow.b"
		;
connectAttr "StockBerlinWoolWorkEmbossSpacing.o" "StockBerlinWoolWorkEmboss.uv";
connectAttr "StockBerlinWoolWorkEmbossSpacing.ofs" "StockBerlinWoolWorkEmboss.fs"
		;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.o" "StockBerlinWoolWorkTentLoop.uv"
		;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.ofs" "StockBerlinWoolWorkTentLoop.fs"
		;
connectAttr "StockBerlinWoolWorkNeedle0.o" "StockBerlinWoolWorkNeedle.i1[0]";
connectAttr "StockBerlinWoolWorkNeedle1.o" "StockBerlinWoolWorkNeedle.i1[1]";
connectAttr "StockBerlinWoolWorkEmboss.ocr" "StockBerlinWoolWorkNeedle0.i1";
connectAttr "StockBerlinWoolWorkTentLoop.ocr" "StockBerlinWoolWorkNeedle1.i1";
connectAttr "StockBerlinWoolWorkFloatRow.opr" "StockBerlinWoolWorkWoolColour.c1r"
		;
connectAttr "StockBerlinWoolWorkTentLoop.ocr" "StockBerlinWoolWorkWoolColour.c2r"
		;
connectAttr "StockBerlinWoolWorkPatternShuttle.ocr" "StockBerlinWoolWorkWoolColour.b"
		;
connectAttr "StockBerlinWoolWorkNeedle.o1" "StockBerlinWoolWorkSloping.c1r";
connectAttr "StockBerlinWoolWorkFloatRow.opr" "StockBerlinWoolWorkSloping.c2r";
connectAttr "StockBerlinWoolWorkWarp.ocr" "StockBerlinWoolWorkSloping.b";
connectAttr "StockBerlinWoolWorkImpression0.o" "StockBerlinWoolWorkImpression.i1[0]"
		;
connectAttr "StockBerlinWoolWorkImpression1.o" "StockBerlinWoolWorkImpression.i1[1]"
		;
connectAttr "StockBerlinWoolWorkImpression2.o" "StockBerlinWoolWorkImpression.i1[2]"
		;
connectAttr "StockBerlinWoolWorkImpression3.o" "StockBerlinWoolWorkImpression.i1[3]"
		;
connectAttr "StockBerlinWoolWorkWoolColour.opr" "StockBerlinWoolWorkImpression0.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkImpression1.i1"
		;
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkImpression2.i1"
		;
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkImpression3.i1"
		;
connectAttr "StockBerlinWoolWorkContact0.o" "StockBerlinWoolWorkContact.i1[0]";
connectAttr "StockBerlinWoolWorkContact1.o" "StockBerlinWoolWorkContact.i1[1]";
connectAttr "StockBerlinWoolWorkContact2.o" "StockBerlinWoolWorkContact.i1[2]";
connectAttr "StockBerlinWoolWorkContact3.o" "StockBerlinWoolWorkContact.i1[3]";
connectAttr "StockBerlinWoolWorkSloping.opr" "StockBerlinWoolWorkContact0.i1";
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkContact1.i1";
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkContact2.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkContact3.i1";
connectAttr "StockBerlinWoolWorkSizing0.o" "StockBerlinWoolWorkSizing.i1[0]";
connectAttr "StockBerlinWoolWorkSizing1.o" "StockBerlinWoolWorkSizing.i1[1]";
connectAttr "StockBerlinWoolWorkSizing2.o" "StockBerlinWoolWorkSizing.i1[2]";
connectAttr "StockBerlinWoolWorkSizing3.o" "StockBerlinWoolWorkSizing.i1[3]";
connectAttr "StockBerlinWoolWorkEmboss.ocr" "StockBerlinWoolWorkSizing0.i1";
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkSizing1.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkSizing2.i1";
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkSizing3.i1";
connectAttr "StockBerlinWoolWorkImpression.o1" "StockBerlinWoolWorkPigment.v";
connectAttr "StockBerlinWoolWorkSizing.o1" "StockBerlinWoolWorkScatter.v";
connectAttr "StockBerlinWoolWorkContact.o1" "StockBerlinWoolWorkSection.v";
connectAttr "StockBerlinWoolWorkSection.ocr" "StockBerlinWoolWorkStrike.bv";
connectAttr "StockBerlinWoolWorkPigment.oc" "StockBerlinWoolWork.base_color";
connectAttr "StockBerlinWoolWorkScatter.ocr" "StockBerlinWoolWork.specular_roughness"
		;
connectAttr "StockBerlinWoolWorkStrike.o" "StockBerlinWoolWork.n";
connectAttr "StockBerlinWoolWork.out" "StockBerlinWoolWorkSG.ss";
connectAttr "StockBerlinWoolWorkBenchShape.iog" "StockBerlinWoolWorkSG.dsm" -na;
connectAttr "StockBerlinWoolWorkSG.msg" "materialInfo14.sg";
connectAttr "StockBerlinWoolWork.widthCm" "polyPlane14.w";
connectAttr "StockBerlinWoolWork.heightCm" "polyPlane14.h";
connectAttr "polyPlane14.out" "polyMoveVertex49.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex49.mp";
connectAttr "polyMoveVertex49.out" "polyMoveVertex50.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex50.mp";
connectAttr "polyMoveVertex50.out" "polyMoveVertex51.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex51.mp";
connectAttr "polyMoveVertex51.out" "polyMoveVertex52.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex52.mp";
connectAttr "polyMoveVertex52.out" "polyMoveVertex53.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex53.mp";
connectAttr "polyMoveVertex53.out" "polyMoveVertex54.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex54.mp";
connectAttr "StockBerlinWoolWorkSection.ocr" "StockBerlinWoolWorkReading.i1x";
connectAttr "StockBerlinWoolWorkScatter.ocr" "StockBerlinWoolWorkReading.i1y";
connectAttr "StockGuipureInsertionFormationChart.o" "StockGuipureInsertionFormation.uv"
		;
connectAttr "StockGuipureInsertionFormationChart.ofs" "StockGuipureInsertionFormation.fs"
		;
connectAttr "StockGuipureInsertionStriationChart.o" "StockGuipureInsertionStriation.uv"
		;
connectAttr "StockGuipureInsertionStriationChart.ofs" "StockGuipureInsertionStriation.fs"
		;
connectAttr "StockGuipureInsertionFibreTipsChart.o" "StockGuipureInsertionFibreTips.uv"
		;
connectAttr "StockGuipureInsertionFibreTipsChart.ofs" "StockGuipureInsertionFibreTips.fs"
		;
connectAttr "StockGuipureInsertionLoomEndSpacing.o" "StockGuipureInsertionLoomEnd.uv"
		;
connectAttr "StockGuipureInsertionLoomEndSpacing.ofs" "StockGuipureInsertionLoomEnd.fs"
		;
connectAttr "StockGuipureInsertionLoomPickSpacing.o" "StockGuipureInsertionLoomPick.uv"
		;
connectAttr "StockGuipureInsertionLoomPickSpacing.ofs" "StockGuipureInsertionLoomPick.fs"
		;
connectAttr "StockGuipureInsertionTwillLift0Spacing.o" "StockGuipureInsertionTwillLift0.uv"
		;
connectAttr "StockGuipureInsertionTwillLift0Spacing.ofs" "StockGuipureInsertionTwillLift0.fs"
		;
connectAttr "StockGuipureInsertionTwillLift1Spacing.o" "StockGuipureInsertionTwillLift1.uv"
		;
connectAttr "StockGuipureInsertionTwillLift1Spacing.ofs" "StockGuipureInsertionTwillLift1.fs"
		;
connectAttr "StockGuipureInsertionTwillLift2Spacing.o" "StockGuipureInsertionTwillLift2.uv"
		;
connectAttr "StockGuipureInsertionTwillLift2Spacing.ofs" "StockGuipureInsertionTwillLift2.fs"
		;
connectAttr "StockGuipureInsertionTwillLift3Spacing.o" "StockGuipureInsertionTwillLift3.uv"
		;
connectAttr "StockGuipureInsertionTwillLift3Spacing.ofs" "StockGuipureInsertionTwillLift3.fs"
		;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.o" "StockGuipureInsertionTwillShuttle.uv"
		;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.ofs" "StockGuipureInsertionTwillShuttle.fs"
		;
connectAttr "StockGuipureInsertionTwillLift0.oc" "StockGuipureInsertionTwillShuttle.cel[0].ec"
		;
connectAttr "StockGuipureInsertionTwillLift1.oc" "StockGuipureInsertionTwillShuttle.cel[1].ec"
		;
connectAttr "StockGuipureInsertionTwillLift2.oc" "StockGuipureInsertionTwillShuttle.cel[2].ec"
		;
connectAttr "StockGuipureInsertionTwillLift3.oc" "StockGuipureInsertionTwillShuttle.cel[3].ec"
		;
connectAttr "StockGuipureInsertionLoomEnd.ocr" "StockGuipureInsertionFloat.c1r";
connectAttr "StockGuipureInsertionLoomPick.ocr" "StockGuipureInsertionFloat.c2r"
		;
connectAttr "StockGuipureInsertionTwillShuttle.ocr" "StockGuipureInsertionFloat.b"
		;
connectAttr "StockGuipureInsertionThread0.o" "StockGuipureInsertionThread.i1[0]"
		;
connectAttr "StockGuipureInsertionThread1.o" "StockGuipureInsertionThread.i1[1]"
		;
connectAttr "StockGuipureInsertionFloat.opr" "StockGuipureInsertionThread0.i1";
connectAttr "StockGuipureInsertionFibreTips.ocr" "StockGuipureInsertionThread1.i1"
		;
connectAttr "StockGuipureInsertionLinksSpacing.o" "StockGuipureInsertionLinks.uv"
		;
connectAttr "StockGuipureInsertionLinksSpacing.ofs" "StockGuipureInsertionLinks.fs"
		;
connectAttr "StockGuipureInsertionLoopsSpacing.o" "StockGuipureInsertionLoops.uv"
		;
connectAttr "StockGuipureInsertionLoopsSpacing.ofs" "StockGuipureInsertionLoops.fs"
		;
connectAttr "StockGuipureInsertionRailsSpacing.o" "StockGuipureInsertionRails.uv"
		;
connectAttr "StockGuipureInsertionRailsSpacing.ofs" "StockGuipureInsertionRails.fs"
		;
connectAttr "StockGuipureInsertionJoinSpacing.o" "StockGuipureInsertionJoin.uv";
connectAttr "StockGuipureInsertionJoinSpacing.ofs" "StockGuipureInsertionJoin.fs"
		;
connectAttr "StockGuipureInsertionRails.ocr" "StockGuipureInsertionBobbins.v";
connectAttr "StockGuipureInsertionTwists0.o" "StockGuipureInsertionTwists.i1[0]"
		;
connectAttr "StockGuipureInsertionTwists1.o" "StockGuipureInsertionTwists.i1[1]"
		;
connectAttr "StockGuipureInsertionBobbins.ocr" "StockGuipureInsertionTwists0.i1"
		;
connectAttr "StockGuipureInsertionLoops.ocr" "StockGuipureInsertionTwists1.i1";
connectAttr "StockGuipureInsertionLinks.ocr" "StockGuipureInsertionPair.ft";
connectAttr "StockGuipureInsertionTwists.o1" "StockGuipureInsertionPair.st";
connectAttr "StockGuipureInsertionLinks.ocr" "StockGuipureInsertionPair.ctr";
connectAttr "StockGuipureInsertionTwists.o1" "StockGuipureInsertionPair.cfr";
connectAttr "StockGuipureInsertionGarnish0.o" "StockGuipureInsertionGarnish.i1[0]"
		;
connectAttr "StockGuipureInsertionGarnish1.o" "StockGuipureInsertionGarnish.i1[1]"
		;
connectAttr "StockGuipureInsertionJoin.ocr" "StockGuipureInsertionGarnish0.i1";
connectAttr "StockGuipureInsertionLoops.ocr" "StockGuipureInsertionGarnish1.i1";
connectAttr "StockGuipureInsertionPair.ocr" "StockGuipureInsertionLattice.ft";
connectAttr "StockGuipureInsertionGarnish.o1" "StockGuipureInsertionLattice.st";
connectAttr "StockGuipureInsertionPair.ocr" "StockGuipureInsertionLattice.ctr";
connectAttr "StockGuipureInsertionGarnish.o1" "StockGuipureInsertionLattice.cfr"
		;
connectAttr "StockGuipureInsertionLoops.ocr" "StockGuipureInsertionButtonhole.c1r"
		;
connectAttr "StockGuipureInsertionLattice.ocr" "StockGuipureInsertionButtonhole.c2r"
		;
connectAttr "StockGuipureInsertionTwists.o1" "StockGuipureInsertionButtonhole.b"
		;
connectAttr "StockGuipureInsertionImpression0.o" "StockGuipureInsertionImpression.i1[0]"
		;
connectAttr "StockGuipureInsertionImpression1.o" "StockGuipureInsertionImpression.i1[1]"
		;
connectAttr "StockGuipureInsertionImpression2.o" "StockGuipureInsertionImpression.i1[2]"
		;
connectAttr "StockGuipureInsertionImpression3.o" "StockGuipureInsertionImpression.i1[3]"
		;
connectAttr "StockGuipureInsertionLattice.ocr" "StockGuipureInsertionImpression0.i1"
		;
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionImpression1.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionImpression2.i1"
		;
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionImpression3.i1"
		;
connectAttr "StockGuipureInsertionContact0.o" "StockGuipureInsertionContact.i1[0]"
		;
connectAttr "StockGuipureInsertionContact1.o" "StockGuipureInsertionContact.i1[1]"
		;
connectAttr "StockGuipureInsertionContact2.o" "StockGuipureInsertionContact.i1[2]"
		;
connectAttr "StockGuipureInsertionContact3.o" "StockGuipureInsertionContact.i1[3]"
		;
connectAttr "StockGuipureInsertionButtonhole.opr" "StockGuipureInsertionContact0.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionContact1.i1"
		;
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionContact2.i1";
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionContact3.i1"
		;
connectAttr "StockGuipureInsertionSizing0.o" "StockGuipureInsertionSizing.i1[0]"
		;
connectAttr "StockGuipureInsertionSizing1.o" "StockGuipureInsertionSizing.i1[1]"
		;
connectAttr "StockGuipureInsertionSizing2.o" "StockGuipureInsertionSizing.i1[2]"
		;
connectAttr "StockGuipureInsertionSizing3.o" "StockGuipureInsertionSizing.i1[3]"
		;
connectAttr "StockGuipureInsertionRails.ocr" "StockGuipureInsertionSizing0.i1";
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionSizing1.i1";
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionSizing2.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionSizing3.i1"
		;
connectAttr "StockGuipureInsertionImpression.o1" "StockGuipureInsertionPigment.v"
		;
connectAttr "StockGuipureInsertionSizing.o1" "StockGuipureInsertionScatter.v";
connectAttr "StockGuipureInsertionContact.o1" "StockGuipureInsertionSection.v";
connectAttr "StockGuipureInsertionLattice.ocr" "StockGuipureInsertionOpacity.v";
connectAttr "StockGuipureInsertionSection.ocr" "StockGuipureInsertionStrike.bv";
connectAttr "StockGuipureInsertionPigment.oc" "StockGuipureInsertion.base_color"
		;
connectAttr "StockGuipureInsertionScatter.ocr" "StockGuipureInsertion.specular_roughness"
		;
connectAttr "StockGuipureInsertionStrike.o" "StockGuipureInsertion.n";
connectAttr "StockGuipureInsertionOpacity.oc" "StockGuipureInsertion.opacity";
connectAttr "StockGuipureInsertion.out" "StockGuipureInsertionSG.ss";
connectAttr "StockGuipureInsertionBenchShape.iog" "StockGuipureInsertionSG.dsm" 
		-na;
connectAttr "StockGuipureInsertionSG.msg" "materialInfo15.sg";
connectAttr "StockGuipureInsertion.widthCm" "polyPlane15.w";
connectAttr "StockGuipureInsertion.heightCm" "polyPlane15.h";
connectAttr "polyPlane15.out" "polyMoveVertex55.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex55.mp";
connectAttr "polyMoveVertex55.out" "polyMoveVertex56.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex56.mp";
connectAttr "polyMoveVertex56.out" "polyMoveVertex57.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex57.mp";
connectAttr "polyMoveVertex57.out" "polyMoveVertex58.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex58.mp";
connectAttr "polyMoveVertex58.out" "polyMoveVertex59.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex59.mp";
connectAttr "polyMoveVertex59.out" "polyMoveVertex60.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex60.mp";
connectAttr "StockGuipureInsertionSection.ocr" "StockGuipureInsertionReading.i1x"
		;
connectAttr "StockGuipureInsertionScatter.ocr" "StockGuipureInsertionReading.i1y"
		;
connectAttr "StockGuipureInsertionOpacity.ocr" "StockGuipureInsertionReading.i1z"
		;
connectAttr "StockElasticBootGussetFormationChart.o" "StockElasticBootGussetFormation.uv"
		;
connectAttr "StockElasticBootGussetFormationChart.ofs" "StockElasticBootGussetFormation.fs"
		;
connectAttr "StockElasticBootGussetStriationChart.o" "StockElasticBootGussetStriation.uv"
		;
connectAttr "StockElasticBootGussetStriationChart.ofs" "StockElasticBootGussetStriation.fs"
		;
connectAttr "StockElasticBootGussetFibreTipsChart.o" "StockElasticBootGussetFibreTips.uv"
		;
connectAttr "StockElasticBootGussetFibreTipsChart.ofs" "StockElasticBootGussetFibreTips.fs"
		;
connectAttr "StockElasticBootGussetLoomEndSpacing.o" "StockElasticBootGussetLoomEnd.uv"
		;
connectAttr "StockElasticBootGussetLoomEndSpacing.ofs" "StockElasticBootGussetLoomEnd.fs"
		;
connectAttr "StockElasticBootGussetLoomPickSpacing.o" "StockElasticBootGussetLoomPick.uv"
		;
connectAttr "StockElasticBootGussetLoomPickSpacing.ofs" "StockElasticBootGussetLoomPick.fs"
		;
connectAttr "StockElasticBootGussetTwillLift0Spacing.o" "StockElasticBootGussetTwillLift0.uv"
		;
connectAttr "StockElasticBootGussetTwillLift0Spacing.ofs" "StockElasticBootGussetTwillLift0.fs"
		;
connectAttr "StockElasticBootGussetTwillLift1Spacing.o" "StockElasticBootGussetTwillLift1.uv"
		;
connectAttr "StockElasticBootGussetTwillLift1Spacing.ofs" "StockElasticBootGussetTwillLift1.fs"
		;
connectAttr "StockElasticBootGussetTwillLift2Spacing.o" "StockElasticBootGussetTwillLift2.uv"
		;
connectAttr "StockElasticBootGussetTwillLift2Spacing.ofs" "StockElasticBootGussetTwillLift2.fs"
		;
connectAttr "StockElasticBootGussetTwillLift3Spacing.o" "StockElasticBootGussetTwillLift3.uv"
		;
connectAttr "StockElasticBootGussetTwillLift3Spacing.ofs" "StockElasticBootGussetTwillLift3.fs"
		;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.o" "StockElasticBootGussetTwillShuttle.uv"
		;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.ofs" "StockElasticBootGussetTwillShuttle.fs"
		;
connectAttr "StockElasticBootGussetTwillLift0.oc" "StockElasticBootGussetTwillShuttle.cel[0].ec"
		;
connectAttr "StockElasticBootGussetTwillLift1.oc" "StockElasticBootGussetTwillShuttle.cel[1].ec"
		;
connectAttr "StockElasticBootGussetTwillLift2.oc" "StockElasticBootGussetTwillShuttle.cel[2].ec"
		;
connectAttr "StockElasticBootGussetTwillLift3.oc" "StockElasticBootGussetTwillShuttle.cel[3].ec"
		;
connectAttr "StockElasticBootGussetLoomEnd.ocr" "StockElasticBootGussetFloat.c1r"
		;
connectAttr "StockElasticBootGussetLoomPick.ocr" "StockElasticBootGussetFloat.c2r"
		;
connectAttr "StockElasticBootGussetTwillShuttle.ocr" "StockElasticBootGussetFloat.b"
		;
connectAttr "StockElasticBootGussetThread0.o" "StockElasticBootGussetThread.i1[0]"
		;
connectAttr "StockElasticBootGussetThread1.o" "StockElasticBootGussetThread.i1[1]"
		;
connectAttr "StockElasticBootGussetFloat.opr" "StockElasticBootGussetThread0.i1"
		;
connectAttr "StockElasticBootGussetFibreTips.ocr" "StockElasticBootGussetThread1.i1"
		;
connectAttr "StockElasticBootGussetWarpSpacing.o" "StockElasticBootGussetWarp.uv"
		;
connectAttr "StockElasticBootGussetWarpSpacing.ofs" "StockElasticBootGussetWarp.fs"
		;
connectAttr "StockElasticBootGussetFillSpacing.o" "StockElasticBootGussetFill.uv"
		;
connectAttr "StockElasticBootGussetFillSpacing.ofs" "StockElasticBootGussetFill.fs"
		;
connectAttr "StockElasticBootGussetPatternLift0Spacing.o" "StockElasticBootGussetPatternLift0.uv"
		;
connectAttr "StockElasticBootGussetPatternLift0Spacing.ofs" "StockElasticBootGussetPatternLift0.fs"
		;
connectAttr "StockElasticBootGussetPatternLift1Spacing.o" "StockElasticBootGussetPatternLift1.uv"
		;
connectAttr "StockElasticBootGussetPatternLift1Spacing.ofs" "StockElasticBootGussetPatternLift1.fs"
		;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.o" "StockElasticBootGussetPatternShuttle.uv"
		;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.ofs" "StockElasticBootGussetPatternShuttle.fs"
		;
connectAttr "StockElasticBootGussetPatternLift0.oc" "StockElasticBootGussetPatternShuttle.cel[0].ec"
		;
connectAttr "StockElasticBootGussetPatternLift1.oc" "StockElasticBootGussetPatternShuttle.cel[1].ec"
		;
connectAttr "StockElasticBootGussetWarp.ocr" "StockElasticBootGussetFloatRow.c1r"
		;
connectAttr "StockElasticBootGussetFill.ocr" "StockElasticBootGussetFloatRow.c2r"
		;
connectAttr "StockElasticBootGussetPatternShuttle.ocr" "StockElasticBootGussetFloatRow.b"
		;
connectAttr "StockElasticBootGussetEmbossSpacing.o" "StockElasticBootGussetEmboss.uv"
		;
connectAttr "StockElasticBootGussetEmbossSpacing.ofs" "StockElasticBootGussetEmboss.fs"
		;
connectAttr "StockElasticBootGussetElasticCoreSpacing.o" "StockElasticBootGussetElasticCore.uv"
		;
connectAttr "StockElasticBootGussetElasticCoreSpacing.ofs" "StockElasticBootGussetElasticCore.fs"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetRubber.c1r"
		;
connectAttr "StockElasticBootGussetWarp.ocr" "StockElasticBootGussetRubber.c2r";
connectAttr "StockElasticBootGussetFill.ocr" "StockElasticBootGussetRubber.b";
connectAttr "StockElasticBootGussetGather0.o" "StockElasticBootGussetGather.i1[0]"
		;
connectAttr "StockElasticBootGussetGather1.o" "StockElasticBootGussetGather.i1[1]"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetGather0.i1"
		;
connectAttr "StockElasticBootGussetFloatRow.opr" "StockElasticBootGussetGather1.i1"
		;
connectAttr "StockElasticBootGussetImpression0.o" "StockElasticBootGussetImpression.i1[0]"
		;
connectAttr "StockElasticBootGussetImpression1.o" "StockElasticBootGussetImpression.i1[1]"
		;
connectAttr "StockElasticBootGussetImpression2.o" "StockElasticBootGussetImpression.i1[2]"
		;
connectAttr "StockElasticBootGussetImpression3.o" "StockElasticBootGussetImpression.i1[3]"
		;
connectAttr "StockElasticBootGussetRubber.opr" "StockElasticBootGussetImpression0.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetImpression1.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetImpression2.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetImpression3.i1"
		;
connectAttr "StockElasticBootGussetContact0.o" "StockElasticBootGussetContact.i1[0]"
		;
connectAttr "StockElasticBootGussetContact1.o" "StockElasticBootGussetContact.i1[1]"
		;
connectAttr "StockElasticBootGussetContact2.o" "StockElasticBootGussetContact.i1[2]"
		;
connectAttr "StockElasticBootGussetContact3.o" "StockElasticBootGussetContact.i1[3]"
		;
connectAttr "StockElasticBootGussetGather.o1" "StockElasticBootGussetContact0.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetContact1.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetContact2.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetContact3.i1"
		;
connectAttr "StockElasticBootGussetSizing0.o" "StockElasticBootGussetSizing.i1[0]"
		;
connectAttr "StockElasticBootGussetSizing1.o" "StockElasticBootGussetSizing.i1[1]"
		;
connectAttr "StockElasticBootGussetSizing2.o" "StockElasticBootGussetSizing.i1[2]"
		;
connectAttr "StockElasticBootGussetSizing3.o" "StockElasticBootGussetSizing.i1[3]"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetSizing0.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetSizing1.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetSizing2.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetSizing3.i1"
		;
connectAttr "StockElasticBootGussetImpression.o1" "StockElasticBootGussetPigment.v"
		;
connectAttr "StockElasticBootGussetSizing.o1" "StockElasticBootGussetScatter.v";
connectAttr "StockElasticBootGussetContact.o1" "StockElasticBootGussetSection.v"
		;
connectAttr "StockElasticBootGussetSection.ocr" "StockElasticBootGussetStrike.bv"
		;
connectAttr "StockElasticBootGussetPigment.oc" "StockElasticBootGusset.base_color"
		;
connectAttr "StockElasticBootGussetScatter.ocr" "StockElasticBootGusset.specular_roughness"
		;
connectAttr "StockElasticBootGussetStrike.o" "StockElasticBootGusset.n";
connectAttr "StockElasticBootGusset.out" "StockElasticBootGussetSG.ss";
connectAttr "StockElasticBootGussetBenchShape.iog" "StockElasticBootGussetSG.dsm"
		 -na;
connectAttr "StockElasticBootGussetSG.msg" "materialInfo16.sg";
connectAttr "StockElasticBootGusset.widthCm" "polyPlane16.w";
connectAttr "StockElasticBootGusset.heightCm" "polyPlane16.h";
connectAttr "polyPlane16.out" "polyMoveVertex61.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex61.mp";
connectAttr "polyMoveVertex61.out" "polyMoveVertex62.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex62.mp";
connectAttr "polyMoveVertex62.out" "polyMoveVertex63.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex63.mp";
connectAttr "polyMoveVertex63.out" "polyMoveVertex64.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex64.mp";
connectAttr "polyMoveVertex64.out" "polyMoveVertex65.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex65.mp";
connectAttr "polyMoveVertex65.out" "polyMoveVertex66.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex66.mp";
connectAttr "StockElasticBootGussetSection.ocr" "StockElasticBootGussetReading.i1x"
		;
connectAttr "StockElasticBootGussetScatter.ocr" "StockElasticBootGussetReading.i1y"
		;
connectAttr "StockFlockWallpaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockPrintedWallpaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockEmbossedPaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockLincrustaSG.pa" ":renderPartition.st" -na;
connectAttr "StockPaintedFloorclothSG.pa" ":renderPartition.st" -na;
connectAttr "StockKamptuliconSG.pa" ":renderPartition.st" -na;
connectAttr "StockLinoleumSG.pa" ":renderPartition.st" -na;
connectAttr "StockPulpReliefCeilingPaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockImitationGiltLeatherHangingSG.pa" ":renderPartition.st" -na;
connectAttr "StockWoodgrainPaperHangingSG.pa" ":renderPartition.st" -na;
connectAttr "StockInlaidCorkFloorCoveringSG.pa" ":renderPartition.st" -na;
connectAttr "StockEmbossedBookbindersClothSG.pa" ":renderPartition.st" -na;
connectAttr "StockNeedlepointCanvasSG.pa" ":renderPartition.st" -na;
connectAttr "StockBerlinWoolWorkSG.pa" ":renderPartition.st" -na;
connectAttr "StockGuipureInsertionSG.pa" ":renderPartition.st" -na;
connectAttr "StockElasticBootGussetSG.pa" ":renderPartition.st" -na;
connectAttr "StockFlockWallpaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPrintedWallpaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockEmbossedPaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockLincrusta.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPaintedFloorcloth.msg" ":defaultShaderList1.s" -na;
connectAttr "StockKamptulicon.msg" ":defaultShaderList1.s" -na;
connectAttr "StockLinoleum.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPulpReliefCeilingPaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockImitationGiltLeatherHanging.msg" ":defaultShaderList1.s" -na;
connectAttr "StockWoodgrainPaperHanging.msg" ":defaultShaderList1.s" -na;
connectAttr "StockInlaidCorkFloorCovering.msg" ":defaultShaderList1.s" -na;
connectAttr "StockEmbossedBookbindersCloth.msg" ":defaultShaderList1.s" -na;
connectAttr "StockNeedlepointCanvas.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBerlinWoolWork.msg" ":defaultShaderList1.s" -na;
connectAttr "StockGuipureInsertion.msg" ":defaultShaderList1.s" -na;
connectAttr "StockElasticBootGusset.msg" ":defaultShaderList1.s" -na;
connectAttr "StockFlockWallpaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperPoints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperPoints0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperPoints1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperArchSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperCrossingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperLattice.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperLattice0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperLattice1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperCrownLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperCrownRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperCrownOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperLeftLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperLeftRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperLeftOverlap.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperRightLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperRightRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperRightOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperLeafPair.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperFleur.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperBudSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperTrefoil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperHalfDropSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperVelvet.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperVelvet0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperVelvet1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperCutNap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPrintedWallpaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperArchSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperCrossingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLattice.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperLattice0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperLattice1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperCrownLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperCrownRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperCrownOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLeftLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLeftRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLeftOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperRightLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperRightRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperRightOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLeafPair.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperFleur.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPrintedWallpaperBudSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperTrefoil.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperHalfDropSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPrintedWallpaperRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperImpressionColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperBlockPrint.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperBlockPrint0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperBlockPrint1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperShortFibre.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperArchSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperCrossingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperLattice.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperLattice0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperLattice1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperRosetteSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperHalfMoonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperBeadSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperBeadedBand.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperBosses.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperRibs.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperDie.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperDie0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperDie1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperBeads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperBeads0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperBeads1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaCrushedDustChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockLincrustaFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaArchSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaCrossingSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaLattice.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLattice0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLattice1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaCrownLSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaCrownRSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaCrownOverlap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeftLSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeftRSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeftOverlap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRightLSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaRightRSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaRightOverlap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeafPair.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaFleur.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaBudSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaTrefoil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaHalfDropSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaStampSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaTooling.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlazed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlazed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlazed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlazed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPaintedFloorclothFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothEastSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothSouthSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothDiagonal.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothDiagonal0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothDiagonal1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothSquare.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothPolygon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothRadius.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothRadius0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCornerPinSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothPaint.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothPaint0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothPaint1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconFormationChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconStriationChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconFibreTipsChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockKamptuliconFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconPressedCorkChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockKamptuliconBlend.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconBlend0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconBlend1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconRolledMix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconImpression0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumCrushedDustChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumCalenderChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumMarbling.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPulpReliefCeilingPaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperArchSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCrossingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLattice.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLattice0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLattice1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperRosetteSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperHalfMoonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperBeadSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperBeadedBand.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperBosses.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperRibs.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperTabletSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCoffering.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperWhitewash.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperWhitewash0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperWhitewash1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCrown.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingArchSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrossingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLattice.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLattice0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLattice1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightLSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightRSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightOverlap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeafPair.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFleur.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingTrefoil.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingHalfDropSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFoil.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRaysChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingComb.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockWoodgrainPaperHangingRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRoller0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRoller1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringEastSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSouthSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringDiagonal.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringDiagonal0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringDiagonal1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSquare.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPolygon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCornerPinSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPaint.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPaint0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPaint1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringChipColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringRolled.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringRolled0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringRolled1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFloat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFloatRow.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStamp.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFloatRow.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasCrossed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasCrossed0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasCrossed1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasPaired.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasPaired0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasPaired1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPoints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkPoints0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkPoints1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkWarpSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkFillSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkFloatRow.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkNeedle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkNeedle0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkNeedle1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkWoolColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkSloping.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGuipureInsertionFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionFloat.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGuipureInsertionThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionLinksSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoopsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionRailsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionJoinSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwists.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionTwists0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionTwists1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionPair.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGuipureInsertionGarnish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionGarnish0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionGarnish1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionLattice.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionButtonhole.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFloatRow.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetElasticCoreSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetRubber.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "StockFlockWallpaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperArch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperCrossing.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperOgee.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperCrownL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperCrownR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperCrownEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperLeftL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperLeftR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperLeftEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperRightL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperRightR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperRightEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperHalfDrop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperGlueBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperArch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperCrossing.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperOgee.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperCrownL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperCrownR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperCrownEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperLeftL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperLeftR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperLeftEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperRightL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperRightR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperRightEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperHalfDrop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFirstBlock.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperOverprint.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperArch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperCrossing.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperOgee.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperRosette.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperHalfMoon.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperBead.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaArch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrossing.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaOgee.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrownL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrownR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrownEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaLeftL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaLeftR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaLeftEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaRightL.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaRightR.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaRightEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaHalfDrop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaStamp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothEast.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothSouth.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothBorder.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothCornerPin.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconRubber.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconPressedCork.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconCorkCut.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumCalender.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumGranulate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFeltSide.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPulpReliefCeilingPaperFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperArch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperCrossing.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPulpReliefCeilingPaperOgee.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperRosette.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperHalfMoon.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPulpReliefCeilingPaperBead.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperTablet.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockImitationGiltLeatherHangingFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingArch.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrossing.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingOgee.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownL.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownR.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrownEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftL.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftR.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeftEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightL.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightR.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingRightEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingBud.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockImitationGiltLeatherHangingHalfDrop.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltSize.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWoodgrainPaperHangingFormation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingStriation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingFibreTips.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingFeltSide.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingFibreEnds.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingGround.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingRays.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockWoodgrainPaperHangingPrintedRay.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWoodgrainPaperHangingPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringEast.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringSouth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringBorder.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringCornerPin.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringInlay.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockInlaidCorkFloorCoveringScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockInlaidCorkFloorCoveringSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockEmbossedBookbindersClothFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomEnd.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomPick.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift2.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift3.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothWarp.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEmbossedBookbindersClothFill.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothEmboss.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockEmbossedBookbindersClothPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockNeedlepointCanvasFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasPatternLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasPatternLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockNeedlepointCanvasEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift2.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift3.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBerlinWoolWorkEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkTentLoop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift2.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift3.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGuipureInsertionLinks.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoops.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionRails.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionBobbins.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetPatternLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPatternLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElasticBootGussetEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetElasticCore.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetSection.msg" ":defaultTextureList1.tx" -na;
// End of Haberdashery.ma
