//Maya ASCII 2027ff03 scene
//Name: Quarry.ma
//Last modified: Tue, Dec 15, 2026 06:06:27 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "C00533E9-7440-90C4-1D21-5EA4E4BF904B";
createNode transform -s -n "persp";
	rename -uid "EDE1BF22-434F-EE7C-DEF2-5AB402ABD5BB";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "0B0357A3-154C-FE1C-7C97-868A62B9355A";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "8234962F-344C-AB55-62DC-B382EF477131";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "961C09C8-EF43-1F71-7356-A59D24310BF2";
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
	rename -uid "76DC600B-644F-438F-FE07-B196697FB369";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "50CA606B-2840-45E4-5130-D5AECB6250C8";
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
	rename -uid "0D6DC463-254A-9AE3-DF2A-BDB8E2B1C1F5";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "A13C7AFD-8F4A-0272-DFD8-23A032B837AF";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "StonePortlandRoachBench";
	rename -uid "2C8727CF-974C-7D6A-2A0F-1DB34019A9D2";
createNode mesh -n "StonePortlandRoachBenchShape" -p "StonePortlandRoachBench";
	rename -uid "66474201-6845-3311-EB1E-9090EF87CECC";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneWelshPurpleSlateBench";
	rename -uid "366CFD1C-7D4B-3685-E30A-E59B490E13D6";
	setAttr ".t" -type "double3" 84 0 0 ;
createNode mesh -n "StoneWelshPurpleSlateBenchShape" -p "StoneWelshPurpleSlateBench";
	rename -uid "6DA55E10-1D44-0B5A-11D1-2EA825F69849";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePortlandBaseBedBench";
	rename -uid "E646D563-F54A-FC0F-12F4-01A9484C9C7D";
	setAttr ".t" -type "double3" 168 0 0 ;
createNode mesh -n "StonePortlandBaseBedBenchShape" -p "StonePortlandBaseBedBench";
	rename -uid "4C83065D-F842-6CAC-06A5-239FCA98C7FF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneBathFreestoneBench";
	rename -uid "FECA6367-1243-0407-ABBF-AEB2DF4C7EA3";
	setAttr ".t" -type "double3" 252 0 0 ;
createNode mesh -n "StoneBathFreestoneBenchShape" -p "StoneBathFreestoneBench";
	rename -uid "09E06B2A-0D45-31B7-E820-7FA9321F87AC";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePurbeckLimestoneBench";
	rename -uid "F19F7E16-4747-5C25-0AFB-8AB4CBDC1FE0";
	setAttr ".t" -type "double3" 336 0 0 ;
createNode mesh -n "StonePurbeckLimestoneBenchShape" -p "StonePurbeckLimestoneBench";
	rename -uid "C73BBB49-C546-8DC5-EDE8-F6A76B931C0A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneCaenStoneBench";
	rename -uid "CDD364DE-1E4C-A8F4-2EEF-6FB43A06A28A";
	setAttr ".t" -type "double3" 420 0 0 ;
createNode mesh -n "StoneCaenStoneBenchShape" -p "StoneCaenStoneBench";
	rename -uid "A7171826-B742-63EA-13C4-03A7132B1FD0";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneClipshamLimestoneBench";
	rename -uid "4D756A1E-0543-D713-E724-7ABBBADAEAAE";
	setAttr ".t" -type "double3" 0 0 84 ;
createNode mesh -n "StoneClipshamLimestoneBenchShape" -p "StoneClipshamLimestoneBench";
	rename -uid "185D261B-AD49-57FB-CAD1-949214D20AC9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneCarraraMarbleBench";
	rename -uid "EF47AF1E-3F48-810C-57EA-3FAE63C27F2D";
	setAttr ".t" -type "double3" 84 0 84 ;
createNode mesh -n "StoneCarraraMarbleBenchShape" -p "StoneCarraraMarbleBench";
	rename -uid "6B854E61-564E-C82E-3082-48BCD6B73302";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneKilkennyBlackLimestoneBench";
	rename -uid "BFB44477-D047-FF88-0BB8-6390B432AA8F";
	setAttr ".t" -type "double3" 168 0 84 ;
createNode mesh -n "StoneKilkennyBlackLimestoneBenchShape" -p "StoneKilkennyBlackLimestoneBench";
	rename -uid "A38A5E52-EB4C-C559-7941-C6833F2774B9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneSerpentineBench";
	rename -uid "57C98F7F-F844-C22D-F2C6-FB9BDEAB3639";
	setAttr ".t" -type "double3" 252 0 84 ;
createNode mesh -n "StoneSerpentineBenchShape" -p "StoneSerpentineBench";
	rename -uid "ACE70A28-344B-FEA2-4C34-C5810442184C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneAberdeenGraniteBench";
	rename -uid "48B7F02B-AF49-1F8A-7486-938913503DFD";
	setAttr ".t" -type "double3" 336 0 84 ;
createNode mesh -n "StoneAberdeenGraniteBenchShape" -p "StoneAberdeenGraniteBench";
	rename -uid "6AE2C48B-5043-D1ED-FDB1-2F88B9CE933B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneSandstoneGrindstoneBench";
	rename -uid "95C880EC-B244-E883-DF05-57AFAF041B62";
	setAttr ".t" -type "double3" 420 0 84 ;
createNode mesh -n "StoneSandstoneGrindstoneBenchShape" -p "StoneSandstoneGrindstoneBench";
	rename -uid "386D25A5-4E49-AC8E-FB20-56AA06D00214";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneAlabasterBench";
	rename -uid "CB7A46DE-424C-BE01-9CCD-F18BD0AEAEA9";
	setAttr ".t" -type "double3" 0 0 168 ;
createNode mesh -n "StoneAlabasterBenchShape" -p "StoneAlabasterBench";
	rename -uid "46D49889-A146-AD34-2D6B-D8BA741119BB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneYorkshireGritstoneBench";
	rename -uid "B59E9D9A-2D4F-B030-5BB3-B5AC5550DE27";
	setAttr ".t" -type "double3" 84 0 168 ;
createNode mesh -n "StoneYorkshireGritstoneBenchShape" -p "StoneYorkshireGritstoneBench";
	rename -uid "5BBA5039-7744-7C8E-4B9E-C5A7857B4BF3";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneMillstoneGritBench";
	rename -uid "D967A5E9-AB49-6D53-7CDB-0A8642ABB1E4";
	setAttr ".t" -type "double3" 168 0 168 ;
createNode mesh -n "StoneMillstoneGritBenchShape" -p "StoneMillstoneGritBench";
	rename -uid "AAB5976E-214A-840A-E795-3188FE7FDEC0";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePumiceBench";
	rename -uid "708A3678-4D4B-F429-8668-D0A9A26ED812";
	setAttr ".t" -type "double3" 252 0 168 ;
createNode mesh -n "StonePumiceBenchShape" -p "StonePumiceBench";
	rename -uid "3B943B3A-9240-1CA9-7B92-659F26CA9270";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneChalkBench";
	rename -uid "9C9C3400-D348-FA11-A37B-98AEB7C7ED7C";
	setAttr ".t" -type "double3" 336 0 168 ;
createNode mesh -n "StoneChalkBenchShape" -p "StoneChalkBench";
	rename -uid "87E6FBF2-0542-3DF2-69E0-E5A18660031E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneShingleBench";
	rename -uid "0798DD1E-8049-2BFE-9AD5-EA98896DFD75";
	setAttr ".t" -type "double3" 420 0 168 ;
createNode mesh -n "StoneShingleBenchShape" -p "StoneShingleBench";
	rename -uid "BCEFAB4E-224C-D6CD-1473-648FEE021F9B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneBallastBench";
	rename -uid "50356898-4446-B17A-2B37-1B85C1B399C8";
	setAttr ".t" -type "double3" 0 0 252 ;
createNode mesh -n "StoneBallastBenchShape" -p "StoneBallastBench";
	rename -uid "341D0AB6-B144-23B7-0FBF-519E68BAFEDB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneCrushedLimestoneBench";
	rename -uid "ECCA3115-C643-C733-AC10-47A6A1C3507C";
	setAttr ".t" -type "double3" 84 0 252 ;
createNode mesh -n "StoneCrushedLimestoneBenchShape" -p "StoneCrushedLimestoneBench";
	rename -uid "BB6797BC-0A46-6F9D-1AEA-7C84B482168C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneKnappedFlintPanelBench";
	rename -uid "E9BE98C2-084C-9430-C2FC-4292AA2CB672";
	setAttr ".t" -type "double3" 168 0 252 ;
createNode mesh -n "StoneKnappedFlintPanelBenchShape" -p "StoneKnappedFlintPanelBench";
	rename -uid "CDE9BED8-994B-2A14-8A8D-8AB2B19C4067";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneDraftedMarginAshlarBench";
	rename -uid "B911E613-DB43-13CE-FB57-359A6E427CCF";
	setAttr ".t" -type "double3" 252 0 252 ;
createNode mesh -n "StoneDraftedMarginAshlarBenchShape" -p "StoneDraftedMarginAshlarBench";
	rename -uid "0872BD18-CC46-3EF4-93BA-9A9F911F1455";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneChannelledBasementBlockBench";
	rename -uid "2B58F127-2C42-7771-15AE-C6BA98E64536";
	setAttr ".t" -type "double3" 336 0 252 ;
createNode mesh -n "StoneChannelledBasementBlockBenchShape" -p "StoneChannelledBasementBlockBench";
	rename -uid "F661ED14-0C47-D1C7-0E66-08B01B121BB8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StoneAxedRedSandstoneBench";
	rename -uid "B6E0F9A5-2048-6632-F7A7-C7A0A94A5C39";
	setAttr ".t" -type "double3" 420 0 252 ;
createNode mesh -n "StoneAxedRedSandstoneBenchShape" -p "StoneAxedRedSandstoneBench";
	rename -uid "45EE9C42-644C-2D18-A9BF-0483B5D752CB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StonePurbeckFlagstoneBench";
	rename -uid "2AC03AF2-5445-860E-09D8-44BF1FA6C14B";
	setAttr ".t" -type "double3" 0 0 336 ;
createNode mesh -n "StonePurbeckFlagstoneBenchShape" -p "StonePurbeckFlagstoneBench";
	rename -uid "D89668DD-0849-5575-5DC3-F7B439F66FDB";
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
	rename -uid "0BEE6139-0F44-2D69-1A72-2ABA3D0A24B3";
	setAttr -s 27 ".lnk";
	setAttr -s 27 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "88966CC3-B642-0386-B5C1-43864193D249";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "4FED1AB3-0941-7B7E-DB80-638D44FAFF5D";
createNode displayLayerManager -n "layerManager";
	rename -uid "A4476770-9E40-648D-06D3-CC950C888454";
createNode displayLayer -n "defaultLayer";
	rename -uid "8D7B800B-084C-4BE6-EFCC-E9BC291335DC";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "435AC5A8-9F45-3144-5DE5-FCB8F79FACF8";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "7C85FE99-DD4B-DB78-268D-C6BB9EED1F65";
	setAttr ".g" yes;
createNode noise -n "StonePortlandRoachSediment";
	rename -uid "401E482D-7748-0D6D-A363-05B7B807FD44";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandRoachSedimentScale";
	rename -uid "C99FCC05-9047-DF49-B133-758BD128FB5E";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.99971008 0.28611755 ;
createNode noise -n "StonePortlandRoachGroundmass";
	rename -uid "A8DB10F3-D64D-40D3-CC25-2993496EE586";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandRoachGroundmassScale";
	rename -uid "6AF1B392-7947-D2A5-00E2-BDB59EB2BD69";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.26150513 0.88392639 ;
createNode noise -n "StonePortlandRoachShellCast";
	rename -uid "B5429126-0944-706F-2BDB-D2B6CDE416AD";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 3;
	setAttr ".d" 0.63999998569488525;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandRoachShellCastScale";
	rename -uid "DCF154DF-9F48-F234-CC31-F5BD6E8D6D9B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.48797607 0.78910828 ;
createNode clamp -n "StonePortlandRoachGastropodRange";
	rename -uid "857766F8-8943-C595-3FED-5D94BC8A48A2";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandRoachGastropod";
	rename -uid "89ADB3F7-1E42-2529-703D-47828107937C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[2].ep" 0.17000000178813934;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.28999999165534973;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.97000002861022949;
	setAttr ".cel[4].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "StonePortlandRoachLipRange";
	rename -uid "225B7697-F246-9E92-0A56-85B1D54B9269";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandRoachLip";
	rename -uid "D69AE1A6-C340-EFE1-52F7-AB857E1611A2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[2].ep" 0.13500000536441803;
	setAttr ".cel[2].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode noise -n "StonePortlandRoachOoids";
	rename -uid "B6D64C48-6842-AED3-1BE5-E49B819C22F4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 77;
	setAttr ".d" 0.88999998569488525;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandRoachOoidsScale";
	rename -uid "D9038662-BD48-EAB9-6638-45A60B1FECE3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.91134644 0.43132019 ;
createNode plusMinusAverage -n "StonePortlandRoachCream";
	rename -uid "114BF02C-4746-3ABA-3445-B9A8CD06CD9A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePortlandRoachCream0";
	rename -uid "4BD7B928-524D-6714-BAD4-CB8B3AA933BD";
	setAttr ".i2" 0.38;
createNode multDL -n "StonePortlandRoachCream1";
	rename -uid "1608A6C8-124A-3427-EF74-C5A72419D8E2";
	setAttr ".i2" 0.2;
createNode multDL -n "StonePortlandRoachCream2";
	rename -uid "FC374879-B441-5392-88B5-BAAD9F2CFB1A";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePortlandRoachCream3";
	rename -uid "E1E660B0-D54C-6712-DD19-2F979D763238";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "StonePortlandRoachMould";
	rename -uid "0A9F06D0-5044-8B52-1BE2-B59C8307CF67";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePortlandRoachMould0";
	rename -uid "1EAF548F-6B48-6AC7-CCBA-E48B995E1782";
	setAttr ".i2" 0.7;
createNode multDL -n "StonePortlandRoachMould1";
	rename -uid "62B3768E-B948-0389-19F1-2D93395FB7C0";
	setAttr ".i2" 0.08;
createNode multDL -n "StonePortlandRoachMould2";
	rename -uid "D2377063-F34F-5100-AC63-D5A1DA188339";
	setAttr ".i2" 0.14;
createNode multDL -n "StonePortlandRoachMould3";
	rename -uid "AA146DEE-E74E-4F4E-CA71-30B824EB7A79";
	setAttr ".i2" 0.08;
createNode noise -n "StonePortlandRoachCrystallite";
	rename -uid "AB874717-E048-68F1-2B85-0A81A5272064";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandRoachCrystalliteScale";
	rename -uid "0D22DF01-8142-26F9-A57B-FD97B83B7800";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 0.9488678 0.091766357 ;
createNode noise -n "StonePortlandRoachDress";
	rename -uid "4C9C9980-6043-5440-D4FA-3683C14EA25A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 82;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandRoachDressScale";
	rename -uid "38EADCA0-4D40-C52E-FD4E-F597CB95C7C6";
	setAttr ".re" -type "float2" 1 4 ;
	setAttr ".of" -type "float2" 0.16770935 0.71607971 ;
createNode blendColors -n "StonePortlandRoachExposure";
	rename -uid "E713EA24-0F4A-BE08-89CC-28B1D8607BC2";
createNode plusMinusAverage -n "StonePortlandRoachBody";
	rename -uid "EAEBBDCB-BB40-CD9F-61F4-8997C686675E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePortlandRoachBody0";
	rename -uid "0D201246-F546-CC56-72B2-11853DA78A84";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePortlandRoachBody1";
	rename -uid "59F816AD-154B-AE89-439F-25BF85A4B92B";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePortlandRoachBody2";
	rename -uid "B8BE6537-A248-F233-A3E6-648468994ADC";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePortlandRoachRelief";
	rename -uid "3DDC34FD-2A48-1F85-A6E0-D5B13C2E433A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePortlandRoachRelief0";
	rename -uid "FAD409DF-AA47-1A92-D655-B7A9219E763D";
	setAttr ".i2" 0.975;
createNode multDL -n "StonePortlandRoachRelief1";
	rename -uid "9933D961-5D44-124D-6C8D-D4B63FE41606";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StonePortlandRoachContact";
	rename -uid "B2AA2725-7142-C2EC-87AB-1E94C8BF8B69";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePortlandRoachContact0";
	rename -uid "ACE54C5E-9D4A-C73B-AE88-D99B9F643FA1";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePortlandRoachContact1";
	rename -uid "81928E58-4E45-162E-BEA3-E9BB7FF44C20";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePortlandRoachContact2";
	rename -uid "F7EC847F-0747-A265-CA20-969EE1B7049A";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePortlandRoachContact3";
	rename -uid "269D5413-A846-9F32-DDDB-0A808FB6BC3F";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePortlandRoachScatterRange";
	rename -uid "B307F33C-8B48-D0B4-8067-42BDF7217525";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandRoachScatter";
	rename -uid "8DC2106F-FA4C-BFCB-0FA5-BA8B84507760";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.74180001 0.74180001 0.74180001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
createNode clamp -n "StonePortlandRoachLinearRange";
	rename -uid "AB769447-F449-648B-5603-7BAD6D0F21E5";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandRoachPigment";
	rename -uid "3FC5234F-734C-C7B0-7649-079F9E8FA030";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.05780543 0.042311411 0.030713445 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.30498731 0.24228112 0.17788842 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.46778381 0.34191442 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.74540418 0.69387174 0.59061885 ;
createNode bump2d -n "StonePortlandRoachStrike";
	rename -uid "31BDFB95-B74C-421F-1F2D-29AF50530320";
	setAttr ".bd" 0.80000001192092896;
createNode aiStandardSurface -n "StonePortlandRoach";
	rename -uid "7B906140-2549-A936-C3E8-C4945CCF1568";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 25 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 18 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 8 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.16 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.32 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.51 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.89 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Ooids and shell moulds in pale limestone\", \"family\": \"Quarry\", \"finish\": \"sawn\", \"key\": \"PortlandRoach\", \"method\": \"mould\", \"name\": \"Portland roach\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"443a31 968775 c3b69e e0d9ca\", \"profile\": {\"heightCm\": 18.0, \"inclusionMm\": 1.16, \"reliefMm\": 8.0, \"roughMax\": 0.89, \"roughMin\": 0.51, \"spacingMm\": 23.0, \"toothMm\": 0.32, \"widthCm\": 25.0}, \"source\": \"Portland roach\", \"structure\": \"Long empty shell casts in a field of small rounded grains\", \"substrate\": \"mineral\", \"technique\": \"Saw across the shelly cap\", \"trade\": \"Quarries and masons\", \"uid\": \"f77c7c2f-3e5d-5891-8092-a8e13f581d99\", \"variant\": \"mould/sawn\"}";
createNode shadingEngine -n "StonePortlandRoachSG";
	rename -uid "ABA6B147-CF4D-71AA-EA76-D3AE455AC117";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "6BDA5275-684E-0480-FB85-149F836C1426";
createNode multiplyDivide -n "StonePortlandRoachReading";
	rename -uid "8268465E-B644-AC55-0A08-8E899CCD59D9";
	setAttr ".i1" -type "float3" 0.73868066 0.78692001 1 ;
createNode polyPlane -n "polyPlane1";
	rename -uid "06AF4A6C-E74A-B7E9-D197-90BEC9B426F5";
	setAttr ".w" 25;
	setAttr ".h" 18;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneWelshPurpleSlateSediment";
	rename -uid "2B5EA9C8-6C44-9182-7F2F-F3BDA8270172";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneWelshPurpleSlateSedimentScale";
	rename -uid "9014A295-C447-39FD-0C21-2D91BCD1C48F";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.70602417 0.35768127 ;
createNode noise -n "StoneWelshPurpleSlateGroundmass";
	rename -uid "2F06FA49-D44C-E60D-2632-83A0DB428F62";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneWelshPurpleSlateGroundmassScale";
	rename -uid "87B40DBE-6743-8FFB-49AD-EFB3466B0250";
	setAttr ".of" -type "float2" 0.7766571 0.57350159 ;
createNode ramp -n "StoneWelshPurpleSlateSplit";
	rename -uid "1644EB21-9E44-0C54-B6BF-349AF81FA2DE";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.70999997854232788;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.31 0.31 0.31 ;
createNode place2dTexture -n "StoneWelshPurpleSlateSplitScale";
	rename -uid "1C07B572-A44D-AF7E-E9DB-F191595ACC6A";
	setAttr ".re" -type "float2" 1 8 ;
createNode multDL -n "StoneWelshPurpleSlateSplitSwell";
	rename -uid "CA46A35E-4F4D-43F6-2F54-72B2A2541BEC";
	setAttr ".i2" 1.18;
createNode noise -n "StoneWelshPurpleSlateLamina";
	rename -uid "8C488A2C-8140-6BE9-234E-D9AD15C14D79";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 14;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneWelshPurpleSlateLaminaScale";
	rename -uid "D4B520B6-1745-40B5-1C74-7E89AFA78680";
	setAttr ".re" -type "float2" 1 5 ;
	setAttr ".of" -type "float2" 0.20892334 0.9647522 ;
createNode noise -n "StoneWelshPurpleSlateFlakes";
	rename -uid "5C5B410B-A240-25C1-AE21-2EBE014BCDC6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 46;
	setAttr ".d" 0.49000000953674316;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneWelshPurpleSlateFlakesScale";
	rename -uid "A295D81B-414D-BA77-8D8F-1C9B17347B66";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.070281982 0.96456909 ;
createNode plusMinusAverage -n "StoneWelshPurpleSlatePurple";
	rename -uid "E1B3FD8A-814E-3D51-9BC6-1B832D9B0A9A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneWelshPurpleSlatePurple0";
	rename -uid "0EDBCA6B-2B46-8DD2-4092-43BD377C60A9";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneWelshPurpleSlatePurple1";
	rename -uid "27FA6886-6E44-E209-49F5-EB977E7AF7FA";
	setAttr ".i2" 0.15;
createNode multDL -n "StoneWelshPurpleSlatePurple2";
	rename -uid "4DB53649-644B-7053-4F85-D780E299F435";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneWelshPurpleSlatePurple3";
	rename -uid "2EFA911C-C84B-BCA8-E512-DC9C1A05966F";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "StoneWelshPurpleSlateShale";
	rename -uid "4B00B1BE-B84F-F9E2-EF60-EE97B94B7BB5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneWelshPurpleSlateShale0";
	rename -uid "5C2690E2-B542-9712-F42B-3CA4E79AAFAF";
	setAttr ".i2" 0.54;
createNode multDL -n "StoneWelshPurpleSlateShale1";
	rename -uid "1856C8E5-4246-A4A5-FB1C-73B4D7786CE0";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneWelshPurpleSlateShale2";
	rename -uid "67E704A7-F74B-CE94-8D73-559054DA6180";
	setAttr ".i2" 0.15;
createNode noise -n "StoneWelshPurpleSlateCrystallite";
	rename -uid "B91F3DE9-1D42-5970-B28E-229B27A352A4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneWelshPurpleSlateCrystalliteScale";
	rename -uid "E225D045-1447-24B6-80E7-B49CF10FBF93";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 6 ;
	setAttr ".of" -type "float2" 0.4773407 0.35704041 ;
createNode noise -n "StoneWelshPurpleSlateDress";
	rename -uid "F901D598-BF44-34D7-E835-59954E881A4D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneWelshPurpleSlateDressScale";
	rename -uid "154B6343-D94B-616A-7597-179086342CE9";
	setAttr ".re" -type "float2" 4 4 ;
	setAttr ".of" -type "float2" 0.13903809 0.88911438 ;
createNode blendColors -n "StoneWelshPurpleSlateExposure";
	rename -uid "7C1E5602-554B-4DC3-3D8E-8BB61955BB97";
createNode plusMinusAverage -n "StoneWelshPurpleSlateBody";
	rename -uid "15CC97EB-A342-F213-9260-F6B10C1FF66A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneWelshPurpleSlateBody0";
	rename -uid "FE57D726-1143-4483-4643-73951CEB7CC5";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneWelshPurpleSlateBody1";
	rename -uid "DB739715-8F43-9B33-1247-FA81471E3371";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneWelshPurpleSlateBody2";
	rename -uid "81083A52-AD4A-CE71-30B8-309DCF86514C";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneWelshPurpleSlateRelief";
	rename -uid "51A90FC2-AF49-4925-B573-13B3A50C0373";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneWelshPurpleSlateRelief0";
	rename -uid "BCBC7D36-704F-2F45-08AC-B8B1A108C73C";
	setAttr ".i2" 0.939625;
createNode multDL -n "StoneWelshPurpleSlateRelief1";
	rename -uid "96F1923C-6D43-8CBD-CB95-D7AB171CF8DE";
	setAttr ".i2" 0.060375;
createNode plusMinusAverage -n "StoneWelshPurpleSlateContact";
	rename -uid "52C1C1C1-4E44-402E-873E-698845C3B25F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneWelshPurpleSlateContact0";
	rename -uid "9ADCB296-DB47-A933-129F-E7BFF96D6884";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneWelshPurpleSlateContact1";
	rename -uid "E52EBA5C-CE4F-2431-5156-5CA09D6DA9D0";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneWelshPurpleSlateContact2";
	rename -uid "3CDF0967-BD4F-F6B9-7079-F8A5FD11DE3F";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneWelshPurpleSlateContact3";
	rename -uid "991A7DE6-AE4D-76C8-4444-5786A140879D";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneWelshPurpleSlateScatterRange";
	rename -uid "FF2033DC-E34F-DCDB-D307-198951F202C1";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneWelshPurpleSlateScatter";
	rename -uid "75DAE485-3A44-45C5-88CF-C8A328432F47";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.53350002 0.53350002 0.53350002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
createNode clamp -n "StoneWelshPurpleSlateLinearRange";
	rename -uid "4373D77B-CB40-A223-9CC1-AB8B76DD3B91";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneWelshPurpleSlatePigment";
	rename -uid "63D1EB1F-6B40-6058-8864-44B7D95C4ACE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.013702083 0.026241222 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.046665087 0.035601314 0.068478167 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.11953843 0.088655584 0.13563333 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.22696587 0.17788842 0.24228112 ;
createNode bump2d -n "StoneWelshPurpleSlateStrike";
	rename -uid "7DEAE6B7-F44E-4637-ACFB-E2A3595A699A";
	setAttr ".bd" 0.15999999642372131;
createNode aiStandardSurface -n "StoneWelshPurpleSlate";
	rename -uid "29B523BC-1B41-8366-8FFD-3D88AB3823E2";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 25 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 16 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 19 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.28 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.21 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.32 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.67 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Purple fissile slate with pale laminae\", \"family\": \"Quarry\", \"finish\": \"riven\", \"key\": \"WelshPurpleSlate\", \"method\": \"cleave\", \"name\": \"Welsh purple slate\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"211f2d 3d354a 615467 837587\", \"profile\": {\"heightCm\": 16.0, \"inclusionMm\": 1.28, \"reliefMm\": 1.6, \"roughMax\": 0.67, \"roughMin\": 0.32, \"spacingMm\": 19.0, \"toothMm\": 0.21, \"widthCm\": 25.0}, \"source\": \"Welsh purple slate\", \"structure\": \"Stepped cleavage with a fine aligned mineral sheen\", \"substrate\": \"mineral\", \"technique\": \"Split to a roofing face\", \"trade\": \"Quarries and masons\", \"uid\": \"fc5d6bc2-d61a-5a22-944e-2f6be6052011\", \"variant\": \"cleave/riven\"}";
createNode shadingEngine -n "StoneWelshPurpleSlateSG";
	rename -uid "00C70CEE-2840-F16E-A1BB-BBB67149FCD8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "4038780B-584B-429F-E5C9-F884D666BF44";
createNode multiplyDivide -n "StoneWelshPurpleSlateReading";
	rename -uid "1FE38B2C-DB4D-7E64-58E2-FCBD411B2D90";
	setAttr ".i1" -type "float3" 0.29770336 0.54820734 1 ;
createNode polyPlane -n "polyPlane2";
	rename -uid "31893BD9-4D4D-CB34-9C04-8EA5E095BCE3";
	setAttr ".w" 25;
	setAttr ".h" 16;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePortlandBaseBedSediment";
	rename -uid "28549FF8-9246-B41E-34D2-E0BEE489AD55";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandBaseBedSedimentScale";
	rename -uid "0DE4846C-7440-CA8F-E600-E48C9A561B85";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.21234131 0.98608398 ;
createNode noise -n "StonePortlandBaseBedGroundmass";
	rename -uid "34A4A174-6D4D-E657-1C7C-3289B80EB467";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandBaseBedGroundmassScale";
	rename -uid "4489FEA4-8649-373B-62C1-18AA6B65B7B2";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.071533203 0.98899841 ;
createNode noise -n "StonePortlandBaseBedCalcareousGrain";
	rename -uid "C4384E17-A844-006F-A33B-7582A77EDC0D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 113;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandBaseBedCalcareousGrainScale";
	rename -uid "88EA8BA4-FF43-CA73-EB1D-5594DBC2CBC3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.18933105 0.31416321 ;
createNode ramp -n "StonePortlandBaseBedBoaster";
	rename -uid "A8E03D1D-F348-6491-5685-7E8913F01575";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.064659997820854187;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.10599999874830246;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.20139999687671661;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.79860001802444458;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.89399999380111694;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.93533998727798462;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StonePortlandBaseBedBoasterScale";
	rename -uid "671F16EC-BE4B-8A17-DB64-D98C16D8E6FB";
	setAttr ".re" -type "float2" 1 57 ;
createNode multDL -n "StonePortlandBaseBedBoasterSwell";
	rename -uid "7BBFF5C3-E14D-D5AC-8FD8-F8A479678658";
	setAttr ".i2" 0.25;
createNode noise -n "StonePortlandBaseBedShellLens";
	rename -uid "EBD0CB55-E147-071B-0DE1-24BEBCADE1D7";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 5;
	setAttr ".d" 0.31999999284744263;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandBaseBedShellLensScale";
	rename -uid "DC06C197-5140-84DE-09B1-D4BA3B3D8F05";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.94155884 0.28396606 ;
createNode plusMinusAverage -n "StonePortlandBaseBedBrokenShell";
	rename -uid "AA75868D-2B45-2583-0670-DB9CE0DBA78F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePortlandBaseBedBrokenShell0";
	rename -uid "867A4C94-9543-4C23-11DF-B2B45599263A";
	setAttr ".i2" 0.46;
createNode multDL -n "StonePortlandBaseBedBrokenShell1";
	rename -uid "6014F9FF-B443-015B-C82B-D48897F67EFC";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StonePortlandBaseBedSawCut";
	rename -uid "2266DEFC-324C-5980-EC21-F08008939192";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePortlandBaseBedSawCut0";
	rename -uid "363103EF-CD46-5F90-5014-E99B61A71112";
	setAttr ".i2" 0.45520000000000005;
createNode multDL -n "StonePortlandBaseBedSawCut1";
	rename -uid "0FFDFC2A-2942-B4B0-D36E-F2BA9F88531B";
	setAttr ".i2" 0.12;
createNode multDL -n "StonePortlandBaseBedSawCut2";
	rename -uid "ECED4C73-3542-2DD9-B3C4-8AAACDA02683";
	setAttr ".i2" 0.42479999999999996;
createNode plusMinusAverage -n "StonePortlandBaseBedLimeBody";
	rename -uid "60FBF1CF-3F46-D74D-0BEA-968547FF5EEE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePortlandBaseBedLimeBody0";
	rename -uid "1F21CF10-8E49-83FC-F769-45BBAEFF040F";
	setAttr ".i2" 0.52;
createNode multDL -n "StonePortlandBaseBedLimeBody1";
	rename -uid "22DB9A83-0245-218B-570B-2A8556D24119";
	setAttr ".i2" 0.22;
createNode multDL -n "StonePortlandBaseBedLimeBody2";
	rename -uid "0B4F07B6-A744-8A87-00C0-409B57CEF476";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePortlandBaseBedLimeBody3";
	rename -uid "43DC9066-134F-1F53-4BE3-86A7849C39B5";
	setAttr ".i2" 0.08;
createNode noise -n "StonePortlandBaseBedCrystallite";
	rename -uid "07A1564C-1346-71C2-CE93-1497A2A0D229";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePortlandBaseBedCrystalliteScale";
	rename -uid "93BA62B0-2A41-4D8F-02EE-DF9A990C1C41";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.33784485 0.18641663 ;
createNode noise -n "StonePortlandBaseBedDress";
	rename -uid "B0CE74E4-4C49-BD7B-3B38-07B7FFDF506C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePortlandBaseBedDressScale";
	rename -uid "34B2CE91-E84B-CEE0-9377-CD9B76FBBED6";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.39686584 0.70942688 ;
createNode blendColors -n "StonePortlandBaseBedExposure";
	rename -uid "72167F3C-E64E-3DE9-0256-E99F92212EF5";
createNode plusMinusAverage -n "StonePortlandBaseBedBody";
	rename -uid "8D58178D-D348-956B-220C-7A8E89ACF864";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePortlandBaseBedBody0";
	rename -uid "A5946EEF-4642-2E8C-D539-D98097FCD049";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePortlandBaseBedBody1";
	rename -uid "71144BC3-D649-497F-4DA0-E9ABC85F1500";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePortlandBaseBedBody2";
	rename -uid "6F80E52D-A541-8091-404C-F7A2B2A29933";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePortlandBaseBedRelief";
	rename -uid "A9EB7506-3444-A025-782E-CB83272AD493";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePortlandBaseBedRelief0";
	rename -uid "B089CB4C-124E-AC73-22BC-8E97B369B554";
	setAttr ".i2" 0.90054054054054056;
createNode multDL -n "StonePortlandBaseBedRelief1";
	rename -uid "03019820-C24F-486D-4C65-E590A18DA4A4";
	setAttr ".i2" 0.099459459459459457;
createNode plusMinusAverage -n "StonePortlandBaseBedContact";
	rename -uid "57FADC31-8D42-B213-CEDF-5F8105B55FB9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePortlandBaseBedContact0";
	rename -uid "75736E42-7A43-88CF-79A2-A695C8AB8C8A";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePortlandBaseBedContact1";
	rename -uid "FEAB72D4-9849-C9A1-B38C-019EB1E56916";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePortlandBaseBedContact2";
	rename -uid "8D89BC3C-5F4D-03EE-FF6E-47B54FF9E230";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePortlandBaseBedContact3";
	rename -uid "44346156-C643-6A02-12A9-9CA363CE5F29";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePortlandBaseBedScatterRange";
	rename -uid "14EDC9F9-6244-4CC5-28B0-39B76A200D5D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandBaseBedScatter";
	rename -uid "830A8E29-0540-DC88-B3F5-278293B9A82A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.60909998 0.60909998 0.60909998 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
createNode clamp -n "StonePortlandBaseBedLinearRange";
	rename -uid "D771B4DC-074F-757D-DD4D-0182DA3BACDC";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePortlandBaseBedPigment";
	rename -uid "DE96A8F2-764C-2F4D-4C6E-8B8F3146A6C3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.15592647 0.11953843 0.084376208 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.39675522 0.3277781 0.2195262 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.62396038 0.55201143 0.41788507 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.8307699 0.77582222 0.65140563 ;
createNode bump2d -n "StonePortlandBaseBedStrike";
	rename -uid "68EC7255-AE49-2A1B-29EB-BC888AA14CA8";
	setAttr ".bd" 0.074000000953674316;
createNode aiStandardSurface -n "StonePortlandBaseBed";
	rename -uid "98BDA6E3-1A41-EC62-014A-B386FBC6B6CA";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 14 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.74 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 21 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.61 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.42 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.73 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Fine limestone with close-packed ooids\", \"family\": \"Quarry\", \"finish\": \"rubbed\", \"key\": \"PortlandBaseBed\", \"method\": \"freestone\", \"name\": \"Portland base bed\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"6e6152 a99b81 cfc4ad ebe4d3\", \"profile\": {\"heightCm\": 14.0, \"inclusionMm\": 0.61, \"reliefMm\": 0.74, \"roughMax\": 0.73, \"roughMin\": 0.42, \"spacingMm\": 21.0, \"toothMm\": 0.16, \"widthCm\": 17.0}, \"source\": \"Portland base bed\", \"structure\": \"Subtle ooid dimples over sparse shelly wisps\", \"substrate\": \"mineral\", \"technique\": \"Rub the sawn ashlar with fine sand\", \"trade\": \"Quarries and masons\", \"uid\": \"01da8f03-8f38-5a68-a8ab-a6d8a90ed039\", \"variant\": \"freestone/rubbed\"}";
createNode shadingEngine -n "StonePortlandBaseBedSG";
	rename -uid "BF34AB7B-3448-7443-23DF-858904AE3046";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "4F0D50AF-6747-89F7-4979-D3A709B73D68";
createNode multiplyDivide -n "StonePortlandBaseBedReading";
	rename -uid "0390373F-9D48-7529-50E8-8A844C040F39";
	setAttr ".i1" -type "float3" 0.24292675 0.70777321 1 ;
createNode polyPlane -n "polyPlane3";
	rename -uid "07B8C300-5B40-CA7A-93BB-438D3A1CE999";
	setAttr ".w" 17;
	setAttr ".h" 14;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneBathFreestoneSediment";
	rename -uid "96F2ADF3-F146-F4E8-7069-93B5B9767337";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBathFreestoneSedimentScale";
	rename -uid "35FBC360-FE49-65C2-BC3A-F4B06810736F";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.047317505 0.34014893 ;
createNode noise -n "StoneBathFreestoneGroundmass";
	rename -uid "23C0D549-1D45-AAFB-FD31-2FAB318C59CE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBathFreestoneGroundmassScale";
	rename -uid "C81D29B8-C047-1AE5-A1E4-9297415410FA";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.12014771 0.82130432 ;
createNode noise -n "StoneBathFreestoneCalcareousGrain";
	rename -uid "5B4F0E8F-324B-4C2C-37D8-528FB91AE37D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 90;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBathFreestoneCalcareousGrainScale";
	rename -uid "DA9AD783-DE4A-19FD-BB2B-96AC9B559618";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.14830017 0.8795166 ;
createNode ramp -n "StoneBathFreestoneBoaster";
	rename -uid "FE48C08C-FD41-EC4D-1618-C8A3E6AC0D77";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.064659997820854187;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.10599999874830246;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.20139999687671661;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.79860001802444458;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.89399999380111694;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.93533998727798462;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneBathFreestoneBoasterScale";
	rename -uid "57667440-E44F-286B-1C68-149C339C8FC9";
	setAttr ".re" -type "float2" 1 45 ;
createNode multDL -n "StoneBathFreestoneBoasterSwell";
	rename -uid "B4F031BD-8243-8453-25F7-AD94B4BBE7CA";
	setAttr ".i2" 0.25;
createNode noise -n "StoneBathFreestoneShellLens";
	rename -uid "B89D62F2-9746-19AE-AEBE-3CB2AF32FE22";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 9;
	setAttr ".d" 0.31999999284744263;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBathFreestoneShellLensScale";
	rename -uid "88BA494C-7849-9BD3-4E7E-FCB5C9AACE4D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.89144897 0.28811646 ;
createNode plusMinusAverage -n "StoneBathFreestoneBrokenShell";
	rename -uid "2A227DE9-A44D-5484-49F4-65AFD32C6803";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBathFreestoneBrokenShell0";
	rename -uid "F3E4804E-FF4B-041A-D776-BC8304900F9D";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneBathFreestoneBrokenShell1";
	rename -uid "351E189F-5243-D759-9912-739BF1DEE858";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StoneBathFreestoneSawCut";
	rename -uid "7F825D63-484A-6702-9B1A-20B4F4361C72";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBathFreestoneSawCut0";
	rename -uid "0E656AD0-114B-F4DF-CA0B-789D7BF33111";
	setAttr ".i2" 0.3256;
createNode multDL -n "StoneBathFreestoneSawCut1";
	rename -uid "E2C5983C-9741-913D-A0DD-A08B13CA8DB2";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBathFreestoneSawCut2";
	rename -uid "EE9280EB-2A4B-2EEE-36D7-D08EA6D85278";
	setAttr ".i2" 0.3144;
createNode plusMinusAverage -n "StoneBathFreestoneLimeBody";
	rename -uid "6C9D67AD-6A44-175A-4591-BBA858583FA2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBathFreestoneLimeBody0";
	rename -uid "B3ECAFF7-2E46-B40A-57A4-EF8006B8F107";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneBathFreestoneLimeBody1";
	rename -uid "7E0E8ABF-B54B-6FB5-E42F-AB8B9B7D1FFE";
	setAttr ".i2" 0.22;
createNode multDL -n "StoneBathFreestoneLimeBody2";
	rename -uid "6726B8EC-DD41-071A-325C-7DBA5C1D5DA7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBathFreestoneLimeBody3";
	rename -uid "C6ED24EB-BC43-8518-5BF7-858DBED5F360";
	setAttr ".i2" 0.08;
createNode noise -n "StoneBathFreestoneCrystallite";
	rename -uid "3B09317E-9C4D-58CD-03F2-B5A2A297A042";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBathFreestoneCrystalliteScale";
	rename -uid "6BD3E6A9-4A4E-539A-7052-2EA6112CE214";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.78944397 0.19371033 ;
createNode noise -n "StoneBathFreestoneDress";
	rename -uid "3207105A-8746-DC24-C889-EEBEAB708CD5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 105;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBathFreestoneDressScale";
	rename -uid "9A3C3C4E-434B-FCA4-C30C-D28988BE89D7";
	setAttr ".re" -type "float2" 1 5 ;
	setAttr ".of" -type "float2" 0.21276855 0.43482971 ;
createNode blendColors -n "StoneBathFreestoneExposure";
	rename -uid "B048E7CD-3E48-9808-C0DC-AC96ED125C61";
createNode plusMinusAverage -n "StoneBathFreestoneBody";
	rename -uid "FED0E779-A34D-F140-7391-0A83D60EBBD8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBathFreestoneBody0";
	rename -uid "F0BDBBC6-564F-1DCC-B2AB-ABB48AFF61B6";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneBathFreestoneBody1";
	rename -uid "456600FA-8342-B26D-3212-1EAF9EE75D7C";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneBathFreestoneBody2";
	rename -uid "394DA656-D941-7917-D317-68B4BE41B158";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneBathFreestoneRelief";
	rename -uid "79E203D6-BB41-5C9E-A702-D59CB09A3612";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBathFreestoneRelief0";
	rename -uid "D68E33EA-B74D-6458-6DD4-139BE95BEA5D";
	setAttr ".i2" 0.94439560439560444;
createNode multDL -n "StoneBathFreestoneRelief1";
	rename -uid "313D911A-7D4B-AE70-E624-639E570138DC";
	setAttr ".i2" 0.055604395604395604;
createNode plusMinusAverage -n "StoneBathFreestoneContact";
	rename -uid "EF38174E-B244-EA0B-AD4A-359C32DF078A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBathFreestoneContact0";
	rename -uid "B4EA2388-504D-0F34-5D0D-439C813B856C";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBathFreestoneContact1";
	rename -uid "01414BD3-E142-CBBC-9CBD-0DB5A8DCBC14";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneBathFreestoneContact2";
	rename -uid "14A29826-4843-2A60-A61D-E9BA23666AB7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBathFreestoneContact3";
	rename -uid "D41BC1A7-0248-C4BB-93D4-30954BD96D3D";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneBathFreestoneScatterRange";
	rename -uid "E44C17C7-3342-1AA3-02F2-B7BB95C2335E";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBathFreestoneScatter";
	rename -uid "DBBD718D-2E4B-B9BF-FF6E-929F250556AF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.73519999 0.73519999 0.73519999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode clamp -n "StoneBathFreestoneLinearRange";
	rename -uid "261A3FAE-0A49-B7DD-683B-E682665B6FED";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBathFreestonePigment";
	rename -uid "05D1A3F8-B644-2430-4BC9-EEB18A13CB57";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.15896083 0.078187421 0.031896032 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.40197778 0.23074006 0.099898726 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.65140563 0.45641103 0.23455058 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.77582222 0.61720657 0.36130679 ;
createNode bump2d -n "StoneBathFreestoneStrike";
	rename -uid "14B24C8F-EE41-5B60-2248-31BB21AA7F69";
	setAttr ".bd" 0.18199999630451202;
createNode aiStandardSurface -n "StoneBathFreestone";
	rename -uid "2BB6AB28-3E45-2634-B53E-B394766C9E32";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 22 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 16 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.82 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 14 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.89 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.54 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.86 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Honey coloured oolitic limestone\", \"family\": \"Quarry\", \"finish\": \"tooled\", \"key\": \"BathFreestone\", \"method\": \"oolite\", \"name\": \"Bath freestone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"6f4f32 aa8459 d3b485 e4cea2\", \"profile\": {\"heightCm\": 16.0, \"inclusionMm\": 0.89, \"reliefMm\": 1.82, \"roughMax\": 0.86, \"roughMin\": 0.54, \"spacingMm\": 14.0, \"toothMm\": 0.22, \"widthCm\": 22.0}, \"source\": \"Bath freestone\", \"structure\": \"Rounded grains in faintly combed beds\", \"substrate\": \"mineral\", \"technique\": \"Cut shallow parallel boaster tracks\", \"trade\": \"Quarries and masons\", \"uid\": \"b7afc2bb-e1b5-5a0c-8465-62c4f751db0a\", \"variant\": \"oolite/tooled\"}";
createNode shadingEngine -n "StoneBathFreestoneSG";
	rename -uid "72B15531-3B43-2EBE-FDA7-95BEC50EB242";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "39E43C5C-5948-ADDE-C4C1-5AA126ADB601";
createNode multiplyDivide -n "StoneBathFreestoneReading";
	rename -uid "BDD2DFD2-5B4A-350E-6FE5-BDA55EA1CA5D";
	setAttr ".i1" -type "float3" 0.47553936 0.81567264 1 ;
createNode polyPlane -n "polyPlane4";
	rename -uid "E3824AB6-7541-2B71-56BD-7AB0743DB88F";
	setAttr ".w" 22;
	setAttr ".h" 16;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePurbeckLimestoneSediment";
	rename -uid "F8DC2F6F-C84F-76F1-B598-A4A15A3C2AB5";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckLimestoneSedimentScale";
	rename -uid "CF6AB86F-7E4D-504E-E275-5285AFE19749";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.36231995 0.42308044 ;
createNode noise -n "StonePurbeckLimestoneGroundmass";
	rename -uid "A0D9F5C4-954E-B07E-DACB-3BA40E8B5A08";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 44;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckLimestoneGroundmassScale";
	rename -uid "31F138F0-0F45-A201-C4FB-9EB843D59859";
	setAttr ".of" -type "float2" 0.99411011 0.58067322 ;
createNode noise -n "StonePurbeckLimestoneShells";
	rename -uid "09945243-CD4F-42ED-787A-A2BEC1CC2FF4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 6;
	setAttr ".d" 0.95999997854232788;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePurbeckLimestoneShellsScale";
	rename -uid "62258491-A64B-C995-2B52-42A739537ACE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.91711426 0.43212891 ;
createNode clamp -n "StonePurbeckLimestoneShellWallRange";
	rename -uid "E0044A96-594F-5941-C04E-5FADC4EE3985";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckLimestoneShellWall";
	rename -uid "ABDB8187-9547-9ECF-F8E5-39BC14757F8A";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.082000002264976501;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.13500000536441803;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.19200000166893005;
	setAttr ".cel[3].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[4].ep" 0.2370000034570694;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.44999998807907104;
	setAttr ".cel[5].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[6].ep" 0.51999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[7].ep" 0.62000000476837158;
	setAttr ".cel[7].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[8].ep" 0.94999998807907104;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
createNode reverse -n "StonePurbeckLimestoneNegative";
	rename -uid "066CA27F-6C4C-7157-6707-F7AFA17578E6";
createNode noise -n "StonePurbeckLimestoneCement";
	rename -uid "05D90381-2D49-B07C-339C-A2B0B00238D2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 22;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePurbeckLimestoneCementScale";
	rename -uid "D609D504-1A4C-26BB-B2F3-9DAE3DFC4135";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.78373718 0.95240784 ;
createNode plusMinusAverage -n "StonePurbeckLimestoneSmallShells";
	rename -uid "F2A17BC5-5A4F-FB4F-C114-0AA0D2B03DA1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePurbeckLimestoneSmallShells0";
	rename -uid "F1106D2D-5E4E-AF5B-8B67-AFB9461B9805";
	setAttr ".i2" 0.54;
createNode multDL -n "StonePurbeckLimestoneSmallShells1";
	rename -uid "5AF3A5B8-DA4F-CB6A-F46C-C18032FD103D";
	setAttr ".i2" 0.22;
createNode multDL -n "StonePurbeckLimestoneSmallShells2";
	rename -uid "6F7160C6-E544-521F-10C4-F8B0A6C93FFD";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "StonePurbeckLimestoneFossilBed";
	rename -uid "778F9F00-FB46-6C66-7F3E-69B6B40B8E79";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePurbeckLimestoneFossilBed0";
	rename -uid "3D065B22-7A48-1ACC-D187-A3B0C1EFBC86";
	setAttr ".i2" 0.72;
createNode multDL -n "StonePurbeckLimestoneFossilBed1";
	rename -uid "2A1C81FD-F14F-C714-A3CF-79A5403957F6";
	setAttr ".i2" 0.28;
createNode plusMinusAverage -n "StonePurbeckLimestoneBuffed";
	rename -uid "CDBD4C7B-2142-6BC3-7BE1-A9A6D3B4479E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePurbeckLimestoneBuffed0";
	rename -uid "F62EA0AD-FB45-9BB0-A416-73AC53C5B50D";
	setAttr ".i2" 0.49;
createNode multDL -n "StonePurbeckLimestoneBuffed1";
	rename -uid "99C55DB3-3F44-0367-4203-F1B65DB9CAD6";
	setAttr ".i2" 0.24;
createNode multDL -n "StonePurbeckLimestoneBuffed2";
	rename -uid "1FB0834D-3247-0BFE-E525-53B583EE3B22";
	setAttr ".i2" 0.27;
createNode noise -n "StonePurbeckLimestoneCrystallite";
	rename -uid "D31F7F60-AB44-1731-22D1-299A6369E04D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePurbeckLimestoneCrystalliteScale";
	rename -uid "79451B69-B440-FAFB-B73C-B78488E3753B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.82565308 0.9493103 ;
createNode noise -n "StonePurbeckLimestoneDress";
	rename -uid "5380CE8C-EF45-2A83-0DC9-D09731A2C078";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckLimestoneDressScale";
	rename -uid "D4CC9EA2-FC47-3935-B05D-2DB1E09C3D9C";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.62792969 0.4128418 ;
createNode blendColors -n "StonePurbeckLimestoneExposure";
	rename -uid "C226FB3C-8A46-9DCB-AF9A-95A4315AED0F";
createNode plusMinusAverage -n "StonePurbeckLimestoneBody";
	rename -uid "247FD3D4-144E-045B-8497-6AA63B66AA54";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePurbeckLimestoneBody0";
	rename -uid "0E8AE8DF-2A46-42FC-D51B-F5B25E6D87B0";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePurbeckLimestoneBody1";
	rename -uid "C63A62FC-E44B-6BAC-9B99-3F87BE984495";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePurbeckLimestoneBody2";
	rename -uid "030E5D7F-E94D-E685-36E0-A39F9C9D178B";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePurbeckLimestoneRelief";
	rename -uid "48A95740-364D-0B80-108C-0AB0B84A598E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePurbeckLimestoneRelief0";
	rename -uid "68FF369F-BC46-B41F-43F0-718FC697A386";
	setAttr ".i2" 0.90242424242424235;
createNode multDL -n "StonePurbeckLimestoneRelief1";
	rename -uid "0F4F2806-6A48-EDF3-D7B0-79BF9177FF4E";
	setAttr ".i2" 0.097575757575757593;
createNode plusMinusAverage -n "StonePurbeckLimestoneContact";
	rename -uid "C236D464-A04F-5511-F5AA-23AB3031EC9C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePurbeckLimestoneContact0";
	rename -uid "B1246D1C-0842-8F12-46BA-AFA723791E14";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePurbeckLimestoneContact1";
	rename -uid "CC2302AB-5F40-CB5E-6A74-59B4C3C7F747";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePurbeckLimestoneContact2";
	rename -uid "E515E0F4-3741-3C89-87C7-9DBF16D8ABCD";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePurbeckLimestoneContact3";
	rename -uid "6E4A9899-9048-AA4D-349A-B2B1928B4F90";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePurbeckLimestoneScatterRange";
	rename -uid "49EBDF21-7C45-8E68-FB49-CDA6CFDC8F9F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckLimestoneScatter";
	rename -uid "0304F8B9-8844-21CC-68E7-A592BDFDBF0F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.44080001 0.44080001 0.44080001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode clamp -n "StonePurbeckLimestoneLinearRange";
	rename -uid "9AA7CFEA-184A-1D64-87C3-E4852E44846B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckLimestonePigment";
	rename -uid "B509577C-A84A-E267-05C9-BBB6C26E994C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.01850022 0.020288562 0.02121901 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.082282707 0.078187421 0.056128491 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.2663556 0.25015828 0.17788842 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.62396038 0.52711511 0.35153261 ;
createNode bump2d -n "StonePurbeckLimestoneStrike";
	rename -uid "0681A885-6242-FA66-5296-34AE883E2E82";
	setAttr ".bd" 0.065999999642372131;
createNode aiStandardSurface -n "StonePurbeckLimestone";
	rename -uid "4351BF0C-2248-E74E-DBC5-33A3A37C98F4";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.66 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 8.1 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.42 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.27 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.55 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Snail-rich dark limestone\", \"family\": \"Quarry\", \"finish\": \"honed\", \"key\": \"PurbeckLimestone\", \"method\": \"snail\", \"name\": \"Purbeck limestone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"252728 514f43 8d8975 cfc0a0\", \"profile\": {\"heightCm\": 12.0, \"inclusionMm\": 2.42, \"reliefMm\": 0.66, \"roughMax\": 0.55, \"roughMin\": 0.27, \"spacingMm\": 8.1, \"toothMm\": 0.14, \"widthCm\": 13.0}, \"source\": \"Purbeck limestone\", \"structure\": \"Tight arcs of exposed shell sections in a dense matrix\", \"substrate\": \"mineral\", \"technique\": \"Lap a fossil-rich bed\", \"trade\": \"Quarries and masons\", \"uid\": \"b7adc05e-afda-5c00-9a1b-bd48fa83cbda\", \"variant\": \"snail/honed\"}";
createNode shadingEngine -n "StonePurbeckLimestoneSG";
	rename -uid "2295B991-474B-0E81-0324-D0B4D1B59AE3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "37398913-484D-DD68-34B6-9E829EE1C149";
createNode multiplyDivide -n "StonePurbeckLimestoneReading";
	rename -uid "AD4F306E-5B45-33BF-4BC9-CA9353329CD8";
	setAttr ".i1" -type "float3" 0.49602559 0.44677654 1 ;
createNode polyPlane -n "polyPlane5";
	rename -uid "713DE4A4-D947-2868-DD27-05BF9425869F";
	setAttr ".w" 13;
	setAttr ".h" 12;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneCaenStoneSediment";
	rename -uid "AD0F7A19-9B40-DDB9-5B52-77B9BC9596BC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 15;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCaenStoneSedimentScale";
	rename -uid "7487AA7C-0D49-5181-B8AA-E0983AB4EBFD";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.11773682 0.72549438 ;
createNode noise -n "StoneCaenStoneGroundmass";
	rename -uid "FB305787-6348-A196-2CEE-18958C6A9751";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCaenStoneGroundmassScale";
	rename -uid "0E38498F-754F-D774-B6B6-7D9F3C724501";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.049285889 0.18548584 ;
createNode noise -n "StoneCaenStoneCalcareousGrain";
	rename -uid "513208CB-F34E-599E-15BB-1D950B76FD6F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 113;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCaenStoneCalcareousGrainScale";
	rename -uid "1E6CE319-BB4F-D43A-EDDE-EE91DDCC9A92";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.44180298 0.41983032 ;
createNode ramp -n "StoneCaenStoneBoaster";
	rename -uid "E369C372-DB41-59ED-F48C-0B8793B546D3";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.064659997820854187;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.10599999874830246;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.20139999687671661;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.79860001802444458;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.89399999380111694;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.93533998727798462;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneCaenStoneBoasterScale";
	rename -uid "5532AD3C-2448-4639-03EF-09A5371A47FB";
	setAttr ".re" -type "float2" 1 30 ;
createNode multDL -n "StoneCaenStoneBoasterSwell";
	rename -uid "E25DF59F-214D-7822-7378-9EA3028434D2";
	setAttr ".i2" 0.25;
createNode noise -n "StoneCaenStoneShellLens";
	rename -uid "162D924A-7346-4124-9E30-81A3D0D4EF15";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 31;
	setAttr ".d" 0.31999999284744263;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCaenStoneShellLensScale";
	rename -uid "04319939-0248-9F84-C98A-4191586F4402";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.75848389 0.08656311 ;
createNode plusMinusAverage -n "StoneCaenStoneBrokenShell";
	rename -uid "15A8EFDD-B243-A32D-7BD7-D8BDC3DA49B8";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCaenStoneBrokenShell0";
	rename -uid "AA796D89-A04E-0EC0-337E-5488272D4079";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneCaenStoneBrokenShell1";
	rename -uid "5264C10D-EF4C-4ED4-E629-68899EB02116";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StoneCaenStoneSawCut";
	rename -uid "E6797E66-FE4E-40F4-D249-19AA3D0655B8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCaenStoneSawCut0";
	rename -uid "8E622254-1B41-F38B-39F5-CDAE4D815EA9";
	setAttr ".i2" 0.2662;
createNode multDL -n "StoneCaenStoneSawCut1";
	rename -uid "434A0B31-5549-F904-F746-72ADED5FE544";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneCaenStoneSawCut2";
	rename -uid "11EFB20F-F949-E202-04E8-50BA5C29BCE2";
	setAttr ".i2" 0.2638;
createNode plusMinusAverage -n "StoneCaenStoneLimeBody";
	rename -uid "91C6E7D4-514E-CED3-8F77-DF9453FD1D3C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCaenStoneLimeBody0";
	rename -uid "1BBDA547-3148-C38E-1B2E-85B5089F8412";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneCaenStoneLimeBody1";
	rename -uid "D451CB1A-3D42-6121-C03F-7DB391713BD5";
	setAttr ".i2" 0.22;
createNode multDL -n "StoneCaenStoneLimeBody2";
	rename -uid "9D696B03-E146-8F42-FE0A-ED8A7027355D";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCaenStoneLimeBody3";
	rename -uid "A66CBF90-1847-5696-F796-95937082D05A";
	setAttr ".i2" 0.08;
createNode noise -n "StoneCaenStoneCrystallite";
	rename -uid "390AD44A-2F44-4582-FB58-43A9C96E3F7E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCaenStoneCrystalliteScale";
	rename -uid "58B1D146-4E42-2FA2-C9EA-DC965BDAECD1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.91729736 0.32701111 ;
createNode noise -n "StoneCaenStoneDress";
	rename -uid "BDCDDC48-7148-07A8-42EB-98BD261D5091";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCaenStoneDressScale";
	rename -uid "C10922D2-2E4D-9443-71C8-5887DEA659DC";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.44703674 0.26786804 ;
createNode blendColors -n "StoneCaenStoneExposure";
	rename -uid "52A7A6EF-F947-69B9-CFBD-0FB61A407EBB";
createNode plusMinusAverage -n "StoneCaenStoneBody";
	rename -uid "56F32D52-AF43-FABC-39B1-88B765F1CD23";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCaenStoneBody0";
	rename -uid "4AAC2B5C-C348-8CA4-7E55-16AF3EBD921C";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneCaenStoneBody1";
	rename -uid "6697AC91-EF47-972A-2CA2-7897E1E28C52";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneCaenStoneBody2";
	rename -uid "16647AB8-F244-A78F-206F-C38C9D4585A6";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneCaenStoneRelief";
	rename -uid "994FF82C-D946-6363-76CC-6D8A1A4A3C9D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCaenStoneRelief0";
	rename -uid "B7089F0F-3C47-59C8-24AE-209D3EF1297F";
	setAttr ".i2" 0.89287671232876709;
createNode multDL -n "StoneCaenStoneRelief1";
	rename -uid "DF6BDC68-774D-0C56-8856-5F873C62E5A2";
	setAttr ".i2" 0.10712328767123289;
createNode plusMinusAverage -n "StoneCaenStoneContact";
	rename -uid "7C69A618-4C42-D139-BF00-5F8670AB6317";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCaenStoneContact0";
	rename -uid "76E80F17-1A40-4016-B12D-C08EB44DE2E6";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneCaenStoneContact1";
	rename -uid "EF6D7F6D-3843-19D6-A00B-70AB177DE703";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneCaenStoneContact2";
	rename -uid "63C1E889-7A41-62CA-62B2-A4BE69893F6D";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCaenStoneContact3";
	rename -uid "8683A0ED-3A43-DE97-EC98-52A5FC182C83";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneCaenStoneScatterRange";
	rename -uid "840E02E2-BC46-7F19-6CE0-0F8E8D3C1E7F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCaenStoneScatter";
	rename -uid "F9FAE4CB-0644-21A6-9FE5-D5A11B6AF4C1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.69080001 0.69080001 0.69080001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode clamp -n "StoneCaenStoneLinearRange";
	rename -uid "084804DB-164F-BA54-2429-3B9E3B28AA8F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCaenStonePigment";
	rename -uid "86DAF664-304D-D6EE-815E-E981F58E261A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.22322796 0.14995979 0.084376208 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.45641103 0.35640013 0.20507874 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.55834037 0.33245152 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.82278574 0.7529422 0.55834037 ;
createNode bump2d -n "StoneCaenStoneStrike";
	rename -uid "A5C2FCF4-A147-5D1B-B8E9-A68E7AF03888";
	setAttr ".bd" 0.072999998927116394;
createNode aiStandardSurface -n "StoneCaenStone";
	rename -uid "93A86D73-DC49-32EF-2BA6-F283682731A3";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 18 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 11 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.73 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 3.61 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.44 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.17 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.52 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.8 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Fine pale calcarenite\", \"family\": \"Quarry\", \"finish\": \"dragged\", \"key\": \"CaenStone\", \"method\": \"micrite\", \"name\": \"Caen stone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"826c52 b4a17d d9c59c eae1c5\", \"profile\": {\"heightCm\": 11.0, \"inclusionMm\": 0.44, \"reliefMm\": 0.73, \"roughMax\": 0.8, \"roughMin\": 0.52, \"spacingMm\": 3.61, \"toothMm\": 0.17, \"widthCm\": 18.0}, \"source\": \"Caen stone\", \"structure\": \"Even fine grains with long narrow tool passes\", \"substrate\": \"mineral\", \"technique\": \"Drag to a fine carved return\", \"trade\": \"Quarries and masons\", \"uid\": \"a0501361-0cf4-52bf-8c51-f708011a1fa7\", \"variant\": \"micrite/dragged\"}";
createNode shadingEngine -n "StoneCaenStoneSG";
	rename -uid "8197F9DB-0446-1CC8-25F0-25B849C7619A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "E18955B6-B24E-9F50-6E2E-08971AD85CA6";
createNode multiplyDivide -n "StoneCaenStoneReading";
	rename -uid "ACC2189E-BE47-8002-F465-E68260FC16DA";
	setAttr ".i1" -type "float3" 0.41332251 0.74627221 1 ;
createNode polyPlane -n "polyPlane6";
	rename -uid "3CA3E23D-884C-888E-3DC1-61B911221B88";
	setAttr ".w" 18;
	setAttr ".h" 11;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneClipshamLimestoneSediment";
	rename -uid "ABBDE6A1-174D-A2D2-D20D-369B254C63A6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneClipshamLimestoneSedimentScale";
	rename -uid "AC8726F1-3D42-6802-3A6B-E3A11FB2835C";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.63670349 0.67558289 ;
createNode noise -n "StoneClipshamLimestoneGroundmass";
	rename -uid "4889FFC7-3747-09BB-081B-4A82CFA9C672";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 61;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneClipshamLimestoneGroundmassScale";
	rename -uid "6A4B7467-8E49-21FA-A9DD-B7BD49615A8D";
	setAttr ".of" -type "float2" 0.97906494 0.56016541 ;
createNode noise -n "StoneClipshamLimestoneCalcareousGrain";
	rename -uid "1601FDF3-9345-E185-94D4-61B4A5F35F0F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 30;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneClipshamLimestoneCalcareousGrainScale";
	rename -uid "E99029E5-A949-1558-99FE-F582000EA596";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.40719604 0.61550903 ;
createNode ramp -n "StoneClipshamLimestoneBoaster";
	rename -uid "7C805EA4-4443-AF56-029C-F5B48CE97381";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.064659997820854187;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.10599999874830246;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.20139999687671661;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.79860001802444458;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.89399999380111694;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.93533998727798462;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneClipshamLimestoneBoasterScale";
	rename -uid "03E8C10A-A04F-7D99-490C-2B8FD052243B";
	setAttr ".re" -type "float2" 1 15 ;
createNode multDL -n "StoneClipshamLimestoneBoasterSwell";
	rename -uid "B4F67DF5-334F-24ED-F439-15B05CE7AB6B";
	setAttr ".i2" 0.25;
createNode noise -n "StoneClipshamLimestoneShellLens";
	rename -uid "4319237F-A245-F700-0010-818F658808DC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 7;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneClipshamLimestoneShellLensScale";
	rename -uid "DCB9712B-5E43-F685-4FD8-188B3C60584D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.50311279 0.028274536 ;
createNode plusMinusAverage -n "StoneClipshamLimestoneBrokenShell";
	rename -uid "0184B5FA-164A-D1AE-1E1F-218D6F759EA0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneClipshamLimestoneBrokenShell0";
	rename -uid "DE951861-C346-EC8E-5FFD-B0B6A907DD05";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneClipshamLimestoneBrokenShell1";
	rename -uid "C5720C33-624B-1FED-B793-3B9BF9B44AE5";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StoneClipshamLimestoneSawCut";
	rename -uid "AFBE79CB-1B41-4868-066D-11BDB066F913";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneClipshamLimestoneSawCut0";
	rename -uid "A261474C-3B4F-8F87-E108-4A9300948FEB";
	setAttr ".i2" 0.4444;
createNode multDL -n "StoneClipshamLimestoneSawCut1";
	rename -uid "3E9317DC-C148-5888-ED7E-CBA9823D24EB";
	setAttr ".i2" 0.14;
createNode multDL -n "StoneClipshamLimestoneSawCut2";
	rename -uid "DF9F508D-AB43-CDFB-2467-399FF36DF495";
	setAttr ".i2" 0.41559999999999997;
createNode plusMinusAverage -n "StoneClipshamLimestoneLimeBody";
	rename -uid "B11E16C2-A44F-2FBC-329F-B1B38C3F21B2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneClipshamLimestoneLimeBody0";
	rename -uid "5AA8E0C2-9443-62FA-E69D-149DB00E8B63";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneClipshamLimestoneLimeBody1";
	rename -uid "87B31322-FF41-8C3F-93AB-2AB65C2F5DC9";
	setAttr ".i2" 0.22;
createNode multDL -n "StoneClipshamLimestoneLimeBody2";
	rename -uid "8803032D-6444-D8EF-000A-9A8D00F151A5";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneClipshamLimestoneLimeBody3";
	rename -uid "4D1A657B-C042-D671-0092-03877E0AF1A1";
	setAttr ".i2" 0.08;
createNode noise -n "StoneClipshamLimestoneCrystallite";
	rename -uid "BEFD324D-AE4F-BC58-AD3B-0097329517D2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneClipshamLimestoneCrystalliteScale";
	rename -uid "DD5CA26E-F448-D5BA-DEBF-C5A9ED166D93";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.15844727 0.58244324 ;
createNode noise -n "StoneClipshamLimestoneDress";
	rename -uid "7B370989-D749-1C95-4E76-C39D6C037565";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneClipshamLimestoneDressScale";
	rename -uid "A14A2F91-B646-A1B7-D10F-B49BD0D77700";
	setAttr ".re" -type "float2" 3 3 ;
	setAttr ".of" -type "float2" 0.26249695 0.98222351 ;
createNode blendColors -n "StoneClipshamLimestoneExposure";
	rename -uid "C50672A7-094C-D111-A514-518781465ACD";
createNode plusMinusAverage -n "StoneClipshamLimestoneBody";
	rename -uid "3C2A93A3-C446-0C75-846F-4795AF0599F5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneClipshamLimestoneBody0";
	rename -uid "F1EBC295-1A49-A442-94CC-FA9B5C1D9E76";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneClipshamLimestoneBody1";
	rename -uid "7893EB1B-154C-CB06-DA59-ECAB3112B030";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneClipshamLimestoneBody2";
	rename -uid "35D757C4-5D4C-55D2-64D8-898A0D55C446";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneClipshamLimestoneRelief";
	rename -uid "88ACE16A-A04D-C1B7-6006-26896E6FD054";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneClipshamLimestoneRelief0";
	rename -uid "D0B0E128-A147-2B6A-9BC2-51BE6DEA86A5";
	setAttr ".i2" 0.93675;
createNode multDL -n "StoneClipshamLimestoneRelief1";
	rename -uid "D2522205-1840-17EC-85B9-1783A55EEBFD";
	setAttr ".i2" 0.063250000000000015;
createNode plusMinusAverage -n "StoneClipshamLimestoneContact";
	rename -uid "4ED10AB6-5C4C-9F2A-42E8-8580EC9200FB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneClipshamLimestoneContact0";
	rename -uid "9F0A0AE6-3B42-6F26-390E-3E92BC65B137";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneClipshamLimestoneContact1";
	rename -uid "2FA83D9D-6345-468A-C8D6-C18A18C56F12";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneClipshamLimestoneContact2";
	rename -uid "206B6E9F-3548-6B71-DB2C-37A1170BD803";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneClipshamLimestoneContact3";
	rename -uid "B984D9F7-0B46-DD73-2D37-15BCB0647273";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneClipshamLimestoneScatterRange";
	rename -uid "294D0918-DC46-8585-F5E3-4BB9767340A4";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneClipshamLimestoneScatter";
	rename -uid "87169410-204C-4CAF-78DB-CB8A551CAA9C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.6857 0.6857 0.6857 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
createNode clamp -n "StoneClipshamLimestoneLinearRange";
	rename -uid "B27DAA45-664D-33F4-0AE2-14BF6D0F2DF7";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneClipshamLimestonePigment";
	rename -uid "538CA832-BD4F-FF51-FC7A-07AFCB796EE4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.095307469 0.061246052 0.038204372 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.34191442 0.2158605 0.10702311 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.41254261 0.22696587 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.74540418 0.66538727 0.44520119 ;
createNode bump2d -n "StoneClipshamLimestoneStrike";
	rename -uid "585E6A20-A043-6B0C-4BBE-08AC39EDE1CC";
	setAttr ".bd" 0.23999999463558197;
createNode aiStandardSurface -n "StoneClipshamLimestone";
	rename -uid "CECB1777-A644-49B2-1629-84B2B751CFD6";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 19 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 3.1 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.33 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.46 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.83 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Pale shelly oolitic limestone\", \"family\": \"Quarry\", \"finish\": \"scabbled\", \"key\": \"ClipshamLimestone\", \"method\": \"bioclast\", \"name\": \"Clipsham limestone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"574637 9e805c c3ac83 e0d5b2\", \"profile\": {\"heightCm\": 19.0, \"inclusionMm\": 3.1, \"reliefMm\": 2.4, \"roughMax\": 0.83, \"roughMin\": 0.46, \"spacingMm\": 28.0, \"toothMm\": 0.33, \"widthCm\": 32.0}, \"source\": \"Clipsham limestone\", \"structure\": \"Broken shell lenses interrupt a coarse buff bed\", \"substrate\": \"mineral\", \"technique\": \"Dress a wall block across the bed\", \"trade\": \"Quarries and masons\", \"uid\": \"c6eb0f30-3cdf-5469-afaa-8059e2e280d0\", \"variant\": \"bioclast/scabbled\"}";
createNode shadingEngine -n "StoneClipshamLimestoneSG";
	rename -uid "4869788B-A040-8F32-0E54-028912A4EA58";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "67368E6C-314F-EF5F-4135-B29DC6EC0549";
createNode multiplyDivide -n "StoneClipshamLimestoneReading";
	rename -uid "8E8A6657-1644-EAA5-7A87-97B002D1C017";
	setAttr ".i1" -type "float3" 0.50762486 0.72146624 1 ;
createNode polyPlane -n "polyPlane7";
	rename -uid "A75A9F59-5B46-9F82-A49C-F4817A2CEE7D";
	setAttr ".w" 32;
	setAttr ".h" 19;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneCarraraMarbleSediment";
	rename -uid "9464A44C-344F-BFC1-A417-BB89DE706ABC";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCarraraMarbleSedimentScale";
	rename -uid "A16D8A86-3A4C-328E-083B-D5A92E566B47";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.99957275 0.71533203 ;
createNode noise -n "StoneCarraraMarbleGroundmass";
	rename -uid "A6DF9F49-AD46-37FD-9A2C-968F5BFC6C42";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCarraraMarbleGroundmassScale";
	rename -uid "ED7E9707-064B-7B6E-9169-3FB9950B5831";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.029846191 0.20133972 ;
createNode noise -n "StoneCarraraMarbleFault";
	rename -uid "625A4350-8E47-4A2B-B8EA-549B78A3289E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCarraraMarbleFaultScale";
	rename -uid "CF9DE2AA-C946-0893-31AF-D0BF58B0F7D4";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.62976074 0.40007019 ;
createNode clamp -n "StoneCarraraMarbleSparLineRange";
	rename -uid "A98BEB7C-2844-81DA-3765-37ABE2B86532";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCarraraMarbleSparLine";
	rename -uid "2166D4BF-584B-38AF-8F3E-5D923B138577";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.027000000700354576;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.078000001609325409;
	setAttr ".cel[2].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
createNode reverse -n "StoneCarraraMarbleGraphite";
	rename -uid "59D844CE-C246-E601-EC13-D69EC4689EA9";
createNode plusMinusAverage -n "StoneCarraraMarbleMineral";
	rename -uid "9CBF7818-9F4D-080A-E233-6088F1331B23";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCarraraMarbleMineral0";
	rename -uid "E4B32C40-334F-AD7C-FFFB-D89FE1E42293";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneCarraraMarbleMineral1";
	rename -uid "190A27C3-9D4B-BF88-DD6B-69B0DA3C9A62";
	setAttr ".i2" 0.39;
createNode multDL -n "StoneCarraraMarbleMineral2";
	rename -uid "FF0630EA-1145-3337-750C-208C5C779027";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "StoneCarraraMarbleHighPolish";
	rename -uid "14189218-A645-81D4-3EED-949907067621";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCarraraMarbleHighPolish0";
	rename -uid "F6FBFCB1-904D-7EE5-4E48-388610795A63";
	setAttr ".i2" 0.37;
createNode multDL -n "StoneCarraraMarbleHighPolish1";
	rename -uid "2A4DFE29-1F46-9DE7-41EE-5ABDD04738DD";
	setAttr ".i2" 0.51;
createNode multDL -n "StoneCarraraMarbleHighPolish2";
	rename -uid "5954F57F-334C-8CED-B5C1-CD8CD6CE3181";
	setAttr ".i2" 0.12;
createNode noise -n "StoneCarraraMarbleCrystallite";
	rename -uid "48DACD1C-9F43-BC2C-714E-29AB4A13F368";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCarraraMarbleCrystalliteScale";
	rename -uid "F58AA8D2-644E-0C13-06AB-1497FF469CF3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 12 10 ;
	setAttr ".of" -type "float2" 0.76728821 0.58457947 ;
createNode noise -n "StoneCarraraMarbleDress";
	rename -uid "7572BBB9-C542-FB5E-73AD-7D8FF6557157";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCarraraMarbleDressScale";
	rename -uid "DA244043-6443-627E-73AF-E1AB26FF424B";
	setAttr ".re" -type "float2" 5 7 ;
	setAttr ".of" -type "float2" 0.19683838 0.066879272 ;
createNode blendColors -n "StoneCarraraMarbleExposure";
	rename -uid "89098F6A-7E4C-D816-0F33-BDB0856F7CC1";
createNode plusMinusAverage -n "StoneCarraraMarbleBody";
	rename -uid "13D6584E-5C45-7B68-37D7-9B8E95C7B2FD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCarraraMarbleBody0";
	rename -uid "DED8C94A-AE45-3707-346F-3A890F060228";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneCarraraMarbleBody1";
	rename -uid "FF619916-DF45-12AA-6AEE-159245D71A81";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneCarraraMarbleBody2";
	rename -uid "82D0417B-2D49-006F-A5B2-6F9B5830F43A";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneCarraraMarbleRelief";
	rename -uid "E92FEBD5-8546-DAF2-DBA6-6DAB07A2FDC3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCarraraMarbleRelief0";
	rename -uid "926E2D1D-FE4F-113B-B4F6-F7ADD5F00CF1";
	setAttr ".i2" 0.78;
createNode multDL -n "StoneCarraraMarbleRelief1";
	rename -uid "FA3CE8C0-B341-DCAC-D99F-0EAF92F91918";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "StoneCarraraMarbleContact";
	rename -uid "B410BBF2-B24C-278E-BA20-AE9F5A38C582";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCarraraMarbleContact0";
	rename -uid "A15992B1-0946-DDB3-8E70-BFAA46D98E16";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneCarraraMarbleContact1";
	rename -uid "D7947968-9A4E-DAD8-CA6B-65A0518A6728";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneCarraraMarbleContact2";
	rename -uid "F5FBB9D2-C745-29B7-68A3-DD9E3B729A67";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCarraraMarbleContact3";
	rename -uid "4EF9160E-BD40-A90D-5777-708A6C9306D8";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneCarraraMarbleScatterRange";
	rename -uid "5544718C-E948-FFE4-AB91-699EE5274251";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCarraraMarbleScatter";
	rename -uid "6099E176-8E42-387F-D293-4584E81748C2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.27419999 0.27419999 0.27419999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
createNode clamp -n "StoneCarraraMarbleLinearRange";
	rename -uid "91B3B670-FF41-50C1-34C9-CBA678EFC93E";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCarraraMarblePigment";
	rename -uid "3B2649A1-E04D-323A-73D5-24A1479112F4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.14702727 0.18116425 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.47353148 0.48514995 0.49102086 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.71569347 0.73046076 0.7011019 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92158186 0.88792312 0.81484658 ;
createNode bump2d -n "StoneCarraraMarbleStrike";
	rename -uid "52160CF0-424B-2381-8D74-3E80E91B3472";
	setAttr ".bd" 0.035000000149011612;
createNode aiStandardSurface -n "StoneCarraraMarble";
	rename -uid "E4AEFADD-894D-F705-83C1-7D8629067A3A";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 36 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.35 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 92 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.2 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.36 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Calcitic marble with grey seams\", \"family\": \"Quarry\", \"finish\": \"polish\", \"key\": \"CarraraMarble\", \"method\": \"vein\", \"name\": \"Carrara marble\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"646b76 b7b9ba dcdeda f6f2e9\", \"profile\": {\"heightCm\": 28.0, \"inclusionMm\": 1.2, \"reliefMm\": 0.35, \"roughMax\": 0.36, \"roughMin\": 0.14, \"spacingMm\": 92.0, \"toothMm\": 0.24, \"widthCm\": 36.0}, \"source\": \"Carrara marble\", \"structure\": \"Feathered cool veins in granular white calcite\", \"substrate\": \"mineral\", \"technique\": \"Wet grind and polish\", \"trade\": \"Quarries and masons\", \"uid\": \"a041af05-511e-5987-812d-51d90ed68d03\", \"variant\": \"vein/polish\"}";
createNode shadingEngine -n "StoneCarraraMarbleSG";
	rename -uid "7ED4477C-EB48-543A-9209-FD8C116D9130";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "C8F294C5-0346-5C75-31CE-CE9759DC8127";
createNode multiplyDivide -n "StoneCarraraMarbleReading";
	rename -uid "39AC6B55-F94F-221C-234C-948E92FA44B5";
	setAttr ".i1" -type "float3" 0.43092456 0.25553086 1 ;
createNode polyPlane -n "polyPlane8";
	rename -uid "97C23389-A448-EC44-DB45-5AAF0356742E";
	setAttr ".w" 36;
	setAttr ".h" 28;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneKilkennyBlackLimestoneSediment";
	rename -uid "3292EB6E-504F-93C2-5F7D-BA8EBF2B31A4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneSedimentScale";
	rename -uid "3243AFE2-B449-AF06-B01B-2E96F930311E";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.2517395 0.25656128 ;
createNode noise -n "StoneKilkennyBlackLimestoneGroundmass";
	rename -uid "D510E67D-3545-6A67-D7D8-D6AFCFD4DDD1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 46;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneGroundmassScale";
	rename -uid "06DD755A-D94A-DB82-60DE-9FBB107F732D";
	setAttr ".of" -type "float2" 0.44792175 0.30978394 ;
createNode noise -n "StoneKilkennyBlackLimestoneShells";
	rename -uid "5D5160CB-8543-140A-1CD1-4585D75EF22B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 7;
	setAttr ".d" 0.46000000834465027;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneShellsScale";
	rename -uid "56B7FE96-7848-5C51-2976-76886215FE8B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.028320312 0.99446106 ;
createNode clamp -n "StoneKilkennyBlackLimestoneShellWallRange";
	rename -uid "364D5A16-5847-CECF-3B2E-1181494E9CE8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKilkennyBlackLimestoneShellWall";
	rename -uid "74E981C3-D646-B9C9-9DA1-C88C32670095";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.082000002264976501;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.13500000536441803;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.19200000166893005;
	setAttr ".cel[3].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[4].ep" 0.2370000034570694;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.44999998807907104;
	setAttr ".cel[5].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[6].ep" 0.51999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[7].ep" 0.62000000476837158;
	setAttr ".cel[7].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[8].ep" 0.94999998807907104;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
createNode reverse -n "StoneKilkennyBlackLimestoneNegative";
	rename -uid "32266F03-6848-2EB8-D7E6-C68876CD52AC";
createNode noise -n "StoneKilkennyBlackLimestoneCement";
	rename -uid "FD0DF505-A845-24AC-E507-AA88E824860E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 23;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneCementScale";
	rename -uid "098B5428-3847-0D4D-73AB-0E820F04FECC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.14518738 0.39019775 ;
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneSmallShells";
	rename -uid "30D2794E-6C4C-6125-0E95-4E8A4356EF14";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneSmallShells0";
	rename -uid "38D5BB5F-6347-0A1A-3A2B-C38B3BF90A2B";
	setAttr ".i2" 0.54;
createNode multDL -n "StoneKilkennyBlackLimestoneSmallShells1";
	rename -uid "5D33EFB5-704D-645A-0B99-B1A679435B5B";
	setAttr ".i2" 0.22;
createNode multDL -n "StoneKilkennyBlackLimestoneSmallShells2";
	rename -uid "64D5D043-6546-199A-ED3B-9FA9D6D617CA";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneStem";
	rename -uid "8486A768-FF49-CC38-EE61-158F7FDCF8A0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneStem0";
	rename -uid "88A78AF5-104C-28D4-03AA-B2A8E4BBB495";
	setAttr ".i2" 0.58;
createNode multDL -n "StoneKilkennyBlackLimestoneStem1";
	rename -uid "A404337B-7742-8236-D7AC-4AB31768E3A4";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneKilkennyBlackLimestoneStem2";
	rename -uid "A3D87052-0342-AAF2-7F22-1EA840EB2704";
	setAttr ".i2" 0.18;
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneBuffed";
	rename -uid "BB636BD2-9C4E-EB99-13EF-EEB02D700CB0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneBuffed0";
	rename -uid "0F98DB51-6440-0826-1BF3-D1A858BF6264";
	setAttr ".i2" 0.49;
createNode multDL -n "StoneKilkennyBlackLimestoneBuffed1";
	rename -uid "F05D5383-4748-A503-6A6D-00BCDAC4580B";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneKilkennyBlackLimestoneBuffed2";
	rename -uid "9691AEB7-1C48-6D76-480C-C1AE1D2D63DF";
	setAttr ".i2" 0.27;
createNode noise -n "StoneKilkennyBlackLimestoneCrystallite";
	rename -uid "9703001C-C44E-511A-A127-0D9CBB85FF3A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneCrystalliteScale";
	rename -uid "528E112B-2744-4D46-2777-B4A4EE38EFB1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.11146545 0.021057129 ;
createNode noise -n "StoneKilkennyBlackLimestoneDress";
	rename -uid "6FFD21E4-5948-C24D-37A8-D28934C07264";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKilkennyBlackLimestoneDressScale";
	rename -uid "CF8F0366-BE42-B217-219B-81B63C44A6DD";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.72581482 0.88769531 ;
createNode blendColors -n "StoneKilkennyBlackLimestoneExposure";
	rename -uid "F74E03EE-4E4B-23D1-946F-0E86558C69DC";
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneBody";
	rename -uid "9BA46D98-2842-476F-45ED-F38F68FF9BC3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneBody0";
	rename -uid "B1DABA0B-AA4C-1E19-3FE6-BBB5FAFBC347";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneKilkennyBlackLimestoneBody1";
	rename -uid "B24EBAA1-3248-1BAF-4B29-DCA019AD4433";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneKilkennyBlackLimestoneBody2";
	rename -uid "EEEE7D48-FB44-0051-31E0-E7B9EB1D1B06";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneRelief";
	rename -uid "7319B5F4-A845-DC8C-18FD-52A4F1F1BA0C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneRelief0";
	rename -uid "C4D2B061-2E4A-06EF-26B3-EF869534ACC8";
	setAttr ".i2" 0.78;
createNode multDL -n "StoneKilkennyBlackLimestoneRelief1";
	rename -uid "6898BDB4-2442-3EAB-8402-21BD840E117C";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "StoneKilkennyBlackLimestoneContact";
	rename -uid "615F65BE-CD49-8902-1349-3FA8DC1838B6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneKilkennyBlackLimestoneContact0";
	rename -uid "69116B95-7143-3112-6EC0-CDAE6355D1DC";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneKilkennyBlackLimestoneContact1";
	rename -uid "D8E25713-AA45-61B6-FD53-F891DE7968A2";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneKilkennyBlackLimestoneContact2";
	rename -uid "2C86AC26-3F4D-CA6A-D1AA-3788A0959D22";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneKilkennyBlackLimestoneContact3";
	rename -uid "2CA32CCD-E140-B151-8137-818C1AD6E597";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneKilkennyBlackLimestoneScatterRange";
	rename -uid "D89DFAB8-8D49-1DD3-E231-7F9EB97F282B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKilkennyBlackLimestoneScatter";
	rename -uid "5B65A625-BD41-225E-6AB5-CBA9BCB6DE5D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.32030001 0.32030001 0.32030001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode clamp -n "StoneKilkennyBlackLimestoneLinearRange";
	rename -uid "CD3CCB9B-3349-DEBC-D3C5-3DAF0690E47B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKilkennyBlackLimestonePigment";
	rename -uid "FC968D98-BA42-67FC-864A-2C80D44B5A7F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0043914421 0.0047769533 0.0069954102 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.014443844 0.015208514 0.02121901 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.099898726 0.099898726 0.097587347 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.61720657 0.56471151 0.42326766 ;
createNode bump2d -n "StoneKilkennyBlackLimestoneStrike";
	rename -uid "A563047F-B04B-C2C7-5668-5F849F5C7A96";
	setAttr ".bd" 0.028999999165534973;
createNode aiStandardSurface -n "StoneKilkennyBlackLimestone";
	rename -uid "2BA1A687-9F4C-A71A-840D-2799F2E17C6B";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.29 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 9.3 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.8 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.18 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.41 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Dark limestone with contrasting pale fossil specks\", \"family\": \"Quarry\", \"finish\": \"polish\", \"key\": \"KilkennyBlackLimestone\", \"method\": \"crinoid\", \"name\": \"Kilkenny black limestone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"0e0f14 202128 595958 cec6ae\", \"profile\": {\"heightCm\": 13.0, \"inclusionMm\": 2.8, \"reliefMm\": 0.29, \"roughMax\": 0.41, \"roughMin\": 0.18, \"spacingMm\": 9.3, \"toothMm\": 0.16, \"widthCm\": 17.0}, \"source\": \"Kilkenny black limestone\", \"structure\": \"Pale broken discs and thin spar within a dark ground\", \"substrate\": \"mineral\", \"technique\": \"Expose shell and stem sections\", \"trade\": \"Quarries and masons\", \"uid\": \"0cae24e7-2871-53c8-904e-053417fbf571\", \"variant\": \"crinoid/polish\"}";
createNode shadingEngine -n "StoneKilkennyBlackLimestoneSG";
	rename -uid "AE66597B-6F4E-3B07-6222-7A966CBE1BF8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "F00CAC88-4147-7FEA-EAB3-309C6097C956";
createNode multiplyDivide -n "StoneKilkennyBlackLimestoneReading";
	rename -uid "0AAEAFD4-0D41-BD93-4F94-DEA004318D06";
	setAttr ".i1" -type "float3" 0.44950572 0.37202618 1 ;
createNode polyPlane -n "polyPlane9";
	rename -uid "39CC46D6-784E-7BF8-CE96-90B6F37C86A8";
	setAttr ".w" 17;
	setAttr ".h" 13;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneSerpentineSediment";
	rename -uid "9C7679D0-9546-94F9-F71A-428A1AF60E9C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSerpentineSedimentScale";
	rename -uid "EF1FBD20-CB4E-AEE7-2555-78B4EDA1B209";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".of" -type "float2" 0.49336243 0.90374756 ;
createNode noise -n "StoneSerpentineGroundmass";
	rename -uid "6F3E2A1E-8E46-ACC9-941A-DAAEA68FBA00";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 41;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSerpentineGroundmassScale";
	rename -uid "3270DC2F-B946-F7D9-05F5-0A98CBADE926";
	setAttr ".of" -type "float2" 0.88986206 0.83961487 ;
createNode noise -n "StoneSerpentineFault";
	rename -uid "B5B89976-7E43-924E-C94E-AE8024EC8857";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSerpentineFaultScale";
	rename -uid "72E38892-3546-C0A6-0E45-858A054C0E76";
	setAttr ".of" -type "float2" 0.13876343 0.57081604 ;
createNode clamp -n "StoneSerpentineSparLineRange";
	rename -uid "91B86779-A947-BCC3-3351-3F8978508B8D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSerpentineSparLine";
	rename -uid "127B7E2D-4942-9D14-D313-F18E16AFC216";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.027000000700354576;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.078000001609325409;
	setAttr ".cel[2].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
createNode noise -n "StoneSerpentineSuture";
	rename -uid "E1F51FBF-0449-4E6A-A308-FEA291B03E59";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 3;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSerpentineSutureScale";
	rename -uid "63B982A5-EC4F-7103-F100-2D9DBBD9F34B";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".of" -type "float2" 0.52774048 0.81629944 ;
createNode clamp -n "StoneSerpentineStringersRange";
	rename -uid "904F9BF8-6D4E-8DF0-088A-A29CB3AE74F8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSerpentineStringers";
	rename -uid "12CD684F-4D40-435E-389D-CD9B0E033DF6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[1].ep" 0.046000000089406967;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.092000000178813934;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
createNode blendColors -n "StoneSerpentineInterlock";
	rename -uid "3A562B06-BB40-8F9D-0002-E1A9B9B31C38";
	setAttr ".c1" -type "float3" 0.93000001 0 0 ;
createNode plusMinusAverage -n "StoneSerpentineMineral";
	rename -uid "9C41EC80-E24B-2EED-D957-46B406A184C4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSerpentineMineral0";
	rename -uid "CA65BFD8-474A-9FDE-9F1F-F7AB6D54D461";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneSerpentineMineral1";
	rename -uid "0B1A7FA4-544A-D320-E189-C18BFA1CA924";
	setAttr ".i2" 0.39;
createNode multDL -n "StoneSerpentineMineral2";
	rename -uid "EC5898AF-AF40-1BC6-C57C-6FB75657ED1A";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "StoneSerpentineHighPolish";
	rename -uid "3929A21F-2144-C6CB-C6B2-859CD632C8A0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSerpentineHighPolish0";
	rename -uid "D4CEA5DA-7042-0B7F-3909-2496E49DEBCB";
	setAttr ".i2" 0.37;
createNode multDL -n "StoneSerpentineHighPolish1";
	rename -uid "2A0D24F1-4C42-6A2C-334C-049AFAD391DF";
	setAttr ".i2" 0.51;
createNode multDL -n "StoneSerpentineHighPolish2";
	rename -uid "7D016916-0448-BF3E-0CE5-9487525EE052";
	setAttr ".i2" 0.12;
createNode noise -n "StoneSerpentineCrystallite";
	rename -uid "D7396989-B647-05F7-F191-C19B5698C4FE";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSerpentineCrystalliteScale";
	rename -uid "BBAC1970-474D-EB02-70C6-4FB14DFB728D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.21409607 0.21931458 ;
createNode noise -n "StoneSerpentineDress";
	rename -uid "69374DC2-0F43-0615-8E46-3A80AA5D0691";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSerpentineDressScale";
	rename -uid "7475117D-284D-D123-9042-B2972243E6BC";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.69082642 0.89582825 ;
createNode blendColors -n "StoneSerpentineExposure";
	rename -uid "70E8A115-7D4E-1C85-5158-56B38154EB00";
createNode plusMinusAverage -n "StoneSerpentineBody";
	rename -uid "1C0CEC80-884A-5068-42D0-97BD4E981B78";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSerpentineBody0";
	rename -uid "2FB41DC0-3449-7A07-4DC8-1EBE8EBD0F72";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneSerpentineBody1";
	rename -uid "E334B704-F649-4722-C12C-08918C42C5F1";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneSerpentineBody2";
	rename -uid "5ABF7EC3-A74E-5BF0-8A68-668259032DEF";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneSerpentineRelief";
	rename -uid "AEC93B03-DC4A-79C0-B3B6-48AE2AEEB278";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSerpentineRelief0";
	rename -uid "3B2FAC4D-9143-4BDB-9EA8-298B69FBBC62";
	setAttr ".i2" 0.79169811320754713;
createNode multDL -n "StoneSerpentineRelief1";
	rename -uid "9F08EAFC-434E-2CB9-8ACA-CCB10DA84A1B";
	setAttr ".i2" 0.20830188679245282;
createNode plusMinusAverage -n "StoneSerpentineContact";
	rename -uid "96DC6156-2C4A-AB73-06D8-7B9D3537BBA7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSerpentineContact0";
	rename -uid "D01FD648-1B49-4CCC-81F1-F78CFFAC0E7A";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneSerpentineContact1";
	rename -uid "8B48B5F9-1D41-F969-4A33-17A0EA1A4055";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneSerpentineContact2";
	rename -uid "D63D7D3F-664E-CBFD-5E1D-49AD0ACE8471";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSerpentineContact3";
	rename -uid "AE252308-E94B-18CF-CF5F-4AB1B11E1644";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneSerpentineScatterRange";
	rename -uid "6CE6DD2D-7E44-21DC-F0ED-E3B791F2EAE9";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSerpentineScatter";
	rename -uid "17E4FFA5-5949-4789-E3DE-BAA5795D3854";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.3369 0.3369 0.3369 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
createNode clamp -n "StoneSerpentineLinearRange";
	rename -uid "0FF45E49-0948-996E-BC41-94803BC6B239";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSerpentinePigment";
	rename -uid "A35D1DBB-A643-8778-C317-638025B9542C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.004024717 0.0091340588 0.010960094 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.012286488 0.036889449 0.029556835 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.10461649 0.17788842 0.086500458 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.63759685 0.3662526 ;
createNode bump2d -n "StoneSerpentineStrike";
	rename -uid "929A7215-6443-7A2B-DACD-B4835DEE4E4A";
	setAttr ".bd" 0.05299999937415123;
createNode aiStandardSurface -n "StoneSerpentine";
	rename -uid "51954E30-7B4B-79DB-F062-ECBDA2523472";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 20 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.53 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 57 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 4.8 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.45 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Dark green serpentinite with pale veins\", \"family\": \"Quarry\", \"finish\": \"polish\", \"key\": \"Serpentine\", \"method\": \"mesh\", \"name\": \"Serpentine\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"0d181b 1d3630 5b7553 d8d1a3\", \"profile\": {\"heightCm\": 20.0, \"inclusionMm\": 4.8, \"reliefMm\": 0.53, \"roughMax\": 0.45, \"roughMin\": 0.16, \"spacingMm\": 57.0, \"toothMm\": 0.24, \"widthCm\": 24.0}, \"source\": \"Serpentine\", \"structure\": \"Interlocking pale seams crossing waxy green lenticles\", \"substrate\": \"mineral\", \"technique\": \"Lap a green decorative panel\", \"trade\": \"Quarries and masons\", \"uid\": \"0556d0b1-3b41-5088-9a5d-72931916ac8b\", \"variant\": \"mesh/polish\"}";
createNode shadingEngine -n "StoneSerpentineSG";
	rename -uid "AFC5B576-CE48-DF07-717B-72BA261C2D81";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "BE111886-3B46-0556-D2ED-DD93A1F036E8";
createNode multiplyDivide -n "StoneSerpentineReading";
	rename -uid "BC0C391B-7F4A-5318-1A9D-5A888449DE77";
	setAttr ".i1" -type "float3" 0.46463117 0.388567 1 ;
createNode polyPlane -n "polyPlane10";
	rename -uid "DCF56FBE-E943-F26E-7FFB-B6A53D1A613A";
	setAttr ".w" 24;
	setAttr ".h" 20;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneAberdeenGraniteSediment";
	rename -uid "0D77C7EA-6C43-76C1-27FD-CEA675FE2F48";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAberdeenGraniteSedimentScale";
	rename -uid "434A5ADF-9E49-4FA8-03FE-40903EA7162B";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.34284973 0.4046936 ;
createNode noise -n "StoneAberdeenGraniteGroundmass";
	rename -uid "02A934AA-8C43-1664-0F09-49A4BB0C9562";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 39;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAberdeenGraniteGroundmassScale";
	rename -uid "E101A3A1-F847-CE77-F357-0E92F514707D";
	setAttr ".of" -type "float2" 0.91075134 0.40272522 ;
createNode noise -n "StoneAberdeenGraniteAggregate";
	rename -uid "69A09FED-8640-76DC-2409-F9BFC5C79C54";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 45;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAberdeenGraniteAggregateScale";
	rename -uid "DE5DA505-F443-5802-FE29-91880C39FED8";
	setAttr ".of" -type "float2" 0.58999634 0.05267334 ;
createNode clamp -n "StoneAberdeenGraniteFacetRange";
	rename -uid "3D8F0918-A041-B745-B2CF-BD984694DAE7";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAberdeenGraniteFacet";
	rename -uid "3D2F2D17-D647-7836-6AE8-79B3299AD9A2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[3].ep" 0.62000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[4].ep" 0.72000002861022949;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
createNode noise -n "StoneAberdeenGraniteMica";
	rename -uid "84C2B9E0-A841-8AAF-1A2A-87B916F864BF";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 23;
	setAttr ".d" 0.54000002145767212;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneAberdeenGraniteMicaScale";
	rename -uid "2698AB49-6B4A-C93B-A39D-EE9BA2929F9C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.57997131 0.070861816 ;
createNode clamp -n "StoneAberdeenGraniteDarkFleckRange";
	rename -uid "ECB5FFFF-7443-1CEF-2A8B-1AA13E9A605B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAberdeenGraniteDarkFleck";
	rename -uid "8C1E1C46-CB46-FC41-73A7-E5B5BE383139";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode plusMinusAverage -n "StoneAberdeenGraniteMinerals";
	rename -uid "B5663B08-134F-3003-B5D8-8B840D258A28";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneAberdeenGraniteMinerals0";
	rename -uid "42189068-E748-279F-DB7D-919691FDD2D0";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneAberdeenGraniteMinerals1";
	rename -uid "B7818550-DE4A-5B46-1236-30BB6E7863FC";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneAberdeenGraniteMinerals2";
	rename -uid "F6DB7011-D64F-8CA1-5706-4AA3D1AF3825";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneAberdeenGraniteMinerals3";
	rename -uid "6416710C-574B-8B8E-515F-B8A0C849D818";
	setAttr ".i2" 0.23;
createNode plusMinusAverage -n "StoneAberdeenGraniteCrush";
	rename -uid "55171230-9F42-2FB6-63A7-76BDF771A206";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAberdeenGraniteCrush0";
	rename -uid "8E9B5ED2-CD42-B12C-9AC9-6F98729166EF";
	setAttr ".i2" 0.62;
createNode multDL -n "StoneAberdeenGraniteCrush1";
	rename -uid "3EDC6D80-CC40-785A-7849-B19746BF1CDB";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneAberdeenGraniteCrush2";
	rename -uid "ECF1E423-8C41-6FFD-71FC-28AF05043255";
	setAttr ".i2" 0.1;
createNode noise -n "StoneAberdeenGraniteCrystallite";
	rename -uid "05B233DE-B942-5C39-B882-36B0EC44F9F6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneAberdeenGraniteCrystalliteScale";
	rename -uid "B978971F-114B-957C-177D-B6B88B4E8B0B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.51600647 0.87991333 ;
createNode noise -n "StoneAberdeenGraniteDress";
	rename -uid "C3AC6794-1F45-B19A-975A-909CE71B4FED";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAberdeenGraniteDressScale";
	rename -uid "3A68C4BE-B641-AD3E-2858-D9808E430AF8";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.61146545 0.76837158 ;
createNode blendColors -n "StoneAberdeenGraniteExposure";
	rename -uid "52AB8BFD-FD40-871F-0C82-70A9F9670334";
createNode plusMinusAverage -n "StoneAberdeenGraniteBody";
	rename -uid "8B2EB533-B540-0F1D-D693-049999928A4F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAberdeenGraniteBody0";
	rename -uid "9E082D4A-0546-DD47-860B-6096ECE11A90";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneAberdeenGraniteBody1";
	rename -uid "5392272E-0C4B-B542-2DA5-EFB4235FCD0A";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneAberdeenGraniteBody2";
	rename -uid "EC0C4E21-B54B-49E7-2CB0-0FAF1C3BC108";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneAberdeenGraniteRelief";
	rename -uid "B42B5A2C-AA4C-BEBE-EB93-0EA6C8F97864";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneAberdeenGraniteRelief0";
	rename -uid "C897C795-764F-252A-1763-35AFF5A2FE5A";
	setAttr ".i2" 0.93209523809523809;
createNode multDL -n "StoneAberdeenGraniteRelief1";
	rename -uid "8A6DCBB1-5244-9C43-5ECB-27A49D0F1FB9";
	setAttr ".i2" 0.067904761904761898;
createNode plusMinusAverage -n "StoneAberdeenGraniteContact";
	rename -uid "EA163A09-6244-76CB-8947-68ACD44533EB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneAberdeenGraniteContact0";
	rename -uid "AC03DB01-684C-0A69-B112-65B65E8E2811";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneAberdeenGraniteContact1";
	rename -uid "A89A2CA7-1044-5118-9778-7B8930731EA3";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneAberdeenGraniteContact2";
	rename -uid "A85E6C9B-CE4B-7F14-AB2C-B79BC18556EF";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneAberdeenGraniteContact3";
	rename -uid "716D8F22-4C43-EFF8-8E7B-40836E1BE7C9";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneAberdeenGraniteScatterRange";
	rename -uid "1FDAD782-FD48-EECA-59F0-8BB57FAA1CC6";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAberdeenGraniteScatter";
	rename -uid "B4F5D1FD-B84F-4830-3FA6-498B69766C26";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.58569998 0.58569998 0.58569998 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
createNode clamp -n "StoneAberdeenGraniteLinearRange";
	rename -uid "BADF67ED-F849-4882-ADA1-BE9D16500174";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAberdeenGranitePigment";
	rename -uid "16AE8ACA-5342-DEA2-EBE4-E6AD65AF5EEE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.012286488 0.014443844 0.017641954 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.086500458 0.088655584 0.10224173 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.32314321 0.30498731 0.27889428 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.77582222 0.76052451 0.68668532 ;
createNode bump2d -n "StoneAberdeenGraniteStrike";
	rename -uid "B9AB71E5-FE4C-E450-312E-B4B019327BEC";
	setAttr ".bd" 0.20999999344348907;
createNode aiStandardSurface -n "StoneAberdeenGranite";
	rename -uid "5F7008CF-D440-640D-C96B-F691A3E99DEE";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 20 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 19 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 2.1 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 4.2 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.31 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.36 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.73 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Grey granite with quartz, feldspar and dark mica\", \"family\": \"Quarry\", \"finish\": \"pecked\", \"key\": \"AberdeenGranite\", \"method\": \"spar\", \"name\": \"Aberdeen granite\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"1d2024 53545a 9a9690 e4e2d8\", \"profile\": {\"heightCm\": 19.0, \"inclusionMm\": 4.2, \"reliefMm\": 2.1, \"roughMax\": 0.73, \"roughMin\": 0.36, \"spacingMm\": 32.0, \"toothMm\": 0.31, \"widthCm\": 20.0}, \"source\": \"Aberdeen granite\", \"structure\": \"Dark mica flecks between hard pale crystal facets\", \"substrate\": \"mineral\", \"technique\": \"Point to a close pecked face\", \"trade\": \"Quarries and masons\", \"uid\": \"20518b78-bc3b-5b32-a13d-e45472ddb433\", \"variant\": \"spar/pecked\"}";
createNode shadingEngine -n "StoneAberdeenGraniteSG";
	rename -uid "2B9E1806-4F41-F421-C407-51A5ECBD6ED5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "3BDA8064-9A4F-D458-0239-B1A7ACD7BE72";
createNode multiplyDivide -n "StoneAberdeenGraniteReading";
	rename -uid "017E343D-C54C-7E55-D59E-D9BBE262240B";
	setAttr ".i1" -type "float3" 0.57266849 0.62640238 1 ;
createNode polyPlane -n "polyPlane11";
	rename -uid "9994967F-F44E-3C88-CC83-E1A88E6367D8";
	setAttr ".w" 20;
	setAttr ".h" 19;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneSandstoneGrindstoneSediment";
	rename -uid "ACE4B2FD-A84F-3EF0-BD98-738DBE8FBB4F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 9;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSandstoneGrindstoneSedimentScale";
	rename -uid "D553B6F9-8247-563A-470A-668F90BC9DCE";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.42971802 0.72903442 ;
createNode noise -n "StoneSandstoneGrindstoneGroundmass";
	rename -uid "24E29EB0-1B47-B602-9A98-12930055A037";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 104;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSandstoneGrindstoneGroundmassScale";
	rename -uid "777AF394-4D44-FC5B-3324-509CCDC463BA";
	setAttr ".of" -type "float2" 0.99069214 0.73692322 ;
createNode ramp -n "StoneSandstoneGrindstoneChisel";
	rename -uid "236730C6-7F48-E0DF-1622-41BED34CA35E";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.079300001263618469;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.12999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.24699999392032623;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.75300002098083496;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.87000000476837158;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.92070001363754272;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneSandstoneGrindstoneChiselScale";
	rename -uid "5D81D770-FA47-3090-7057-6081CCCEEB70";
	setAttr ".re" -type "float2" 1 20 ;
createNode multDL -n "StoneSandstoneGrindstoneChiselSwell";
	rename -uid "E5142310-8B45-E94D-AC67-50837C9E5C17";
	setAttr ".i2" 0.08;
createNode noise -n "StoneSandstoneGrindstonePoint";
	rename -uid "F6A5E1D6-5D45-6246-031F-728BF4FFB90D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 52;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSandstoneGrindstonePointScale";
	rename -uid "32FF4A09-444B-BE16-765A-73881F344BD8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.30764771 0.19804382 ;
createNode plusMinusAverage -n "StoneSandstoneGrindstoneRedBed";
	rename -uid "7C69DA63-5843-526F-780E-3A8CE141C19C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSandstoneGrindstoneRedBed0";
	rename -uid "CF741CA0-C942-7906-0B86-F2ABDD91F454";
	setAttr ".i2" 0.45;
createNode multDL -n "StoneSandstoneGrindstoneRedBed1";
	rename -uid "E32DEB76-E845-D741-3EDB-459DC4781193";
	setAttr ".i2" 0.29;
createNode multDL -n "StoneSandstoneGrindstoneRedBed2";
	rename -uid "4109AC38-2744-5982-8042-16B696303562";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSandstoneGrindstoneRedBed3";
	rename -uid "FE4354E4-AF47-A659-63CD-0895F04171E4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneSandstoneGrindstoneDressing";
	rename -uid "D7493BC4-314B-EA08-0B3F-FDAD733C4C89";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSandstoneGrindstoneDressing0";
	rename -uid "0CFF978F-9647-FC94-8A95-55ABEC599107";
	setAttr ".i2" 0.63;
createNode multDL -n "StoneSandstoneGrindstoneDressing1";
	rename -uid "9F89E935-A944-A7B7-9D1F-CEA562F84AC2";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneSandstoneGrindstoneDressing2";
	rename -uid "EA1ED825-D240-3638-AB34-56A2927CA999";
	setAttr ".i2" 0.16;
createNode noise -n "StoneSandstoneGrindstoneCrystallite";
	rename -uid "E1133CBF-3145-44B0-B686-338C7CFFAA87";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneSandstoneGrindstoneCrystalliteScale";
	rename -uid "A2E2C78C-E54F-0DA7-8E57-F981E1F0C9C0";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 4 ;
	setAttr ".of" -type "float2" 0.19197083 0.32476807 ;
createNode noise -n "StoneSandstoneGrindstoneDress";
	rename -uid "9CE6F7D1-4E4A-E5C2-D6F3-1D8836A39823";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneSandstoneGrindstoneDressScale";
	rename -uid "1292A0B2-E14B-90C8-0209-368F754046C9";
	setAttr ".re" -type "float2" 3 3 ;
	setAttr ".of" -type "float2" 0.93788147 0.42849731 ;
createNode blendColors -n "StoneSandstoneGrindstoneExposure";
	rename -uid "1AD3F456-D543-E6CB-8C86-74A72253B711";
createNode plusMinusAverage -n "StoneSandstoneGrindstoneBody";
	rename -uid "D5DB9DAD-F640-32D7-8EDC-529DD66216DA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneSandstoneGrindstoneBody0";
	rename -uid "FFED218C-0044-ED0C-7250-799CBA247405";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneSandstoneGrindstoneBody1";
	rename -uid "8AFBD5CE-2341-C818-4301-01A1B73DCB3B";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneSandstoneGrindstoneBody2";
	rename -uid "E7CA0573-8345-3CB6-0C33-4FBDC5803F9F";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneSandstoneGrindstoneRelief";
	rename -uid "F4074693-5F43-074E-7BF5-D89F9F5B72A3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneSandstoneGrindstoneRelief0";
	rename -uid "60D52623-E945-BD24-F2C0-9187C43A71EE";
	setAttr ".i2" 0.91183333333333327;
createNode multDL -n "StoneSandstoneGrindstoneRelief1";
	rename -uid "9F82660E-7D46-6A0C-D47D-7B861185D849";
	setAttr ".i2" 0.088166666666666671;
createNode plusMinusAverage -n "StoneSandstoneGrindstoneContact";
	rename -uid "BEDE415C-3942-06B6-37C1-3089F31D4E31";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneSandstoneGrindstoneContact0";
	rename -uid "A20F2E1A-DA44-EAE7-2347-99B6874CAD42";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneSandstoneGrindstoneContact1";
	rename -uid "75BDFDCD-964E-5C2A-7F28-8995D7942D28";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneSandstoneGrindstoneContact2";
	rename -uid "EDFBE4BE-3940-513C-1E4B-3596EAB06D42";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneSandstoneGrindstoneContact3";
	rename -uid "5EE85B29-D74E-EB37-382E-A7A44F1194F6";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneSandstoneGrindstoneScatterRange";
	rename -uid "7DA8BDA2-B248-CE20-966B-709E065CF212";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSandstoneGrindstoneScatter";
	rename -uid "81AB997A-BD49-9EBE-B9BF-62AC6A9C13D9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.75300002 0.75300002 0.75300002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
createNode clamp -n "StoneSandstoneGrindstoneLinearRange";
	rename -uid "0DEAEC24-134C-72E0-C34E-67B38F41C8E8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneSandstoneGrindstonePigment";
	rename -uid "26C41B7E-294E-718A-744C-94AD8BB708F0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.086500458 0.052860647 0.038204372 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.28744084 0.20155625 0.13013647 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.49693298 0.3662526 0.23074006 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.73791039 0.65140563 0.44520119 ;
createNode bump2d -n "StoneSandstoneGrindstoneStrike";
	rename -uid "80908C1B-FA45-30F0-095B-D5B9175BEB36";
	setAttr ".bd" 0.11999999731779099;
createNode aiStandardSurface -n "StoneSandstoneGrindstone";
	rename -uid "F95BC99A-2B4B-F374-EC6D-82898311F333";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 20 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 1.2 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 6.4 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.25 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.23 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.57 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.87 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Abrasive quartz grains in sandstone\", \"family\": \"Quarry\", \"finish\": \"trued\", \"key\": \"SandstoneGrindstone\", \"method\": \"grind\", \"name\": \"Sandstone grindstone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"534137 927c65 bba384 dfd3b2\", \"profile\": {\"heightCm\": 13.0, \"inclusionMm\": 1.25, \"reliefMm\": 1.2, \"roughMax\": 0.87, \"roughMin\": 0.57, \"spacingMm\": 6.4, \"toothMm\": 0.23, \"widthCm\": 20.0}, \"source\": \"Sandstone grindstone\", \"structure\": \"Closely spaced wheel tracks over angular quartz teeth\", \"substrate\": \"mineral\", \"technique\": \"Unroll the working tread along U\", \"trade\": \"Quarries and masons\", \"uid\": \"4d3d523b-3fa0-51e4-bed2-2ea755ff2569\", \"variant\": \"grind/trued\"}";
createNode shadingEngine -n "StoneSandstoneGrindstoneSG";
	rename -uid "C7136E78-2542-864D-10FD-00AE122E8F83";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "CA61DA51-F441-2ED3-A34F-609E6D361850";
createNode multiplyDivide -n "StoneSandstoneGrindstoneReading";
	rename -uid "8A0F79A7-1048-A51D-0E84-E6A3644EF0BF";
	setAttr ".i1" -type "float3" 0.27193525 0.78143293 1 ;
createNode polyPlane -n "polyPlane12";
	rename -uid "759F6A0D-9D4B-3D59-E6D6-77B0B80CC5E8";
	setAttr ".w" 20;
	setAttr ".h" 13;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneAlabasterSediment";
	rename -uid "D2E8C590-0E46-4481-D326-CA933F2DD284";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAlabasterSedimentScale";
	rename -uid "A30A568E-AD4C-E1A0-4832-C2A9F3D8D9FA";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.28814697 0.24067688 ;
createNode noise -n "StoneAlabasterGroundmass";
	rename -uid "BD73296F-B240-30EC-3C1E-1BBB94887025";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 74;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAlabasterGroundmassScale";
	rename -uid "6970B658-2E4E-D1D0-1EC5-979AD3894473";
	setAttr ".of" -type "float2" 0.74612427 0.51582336 ;
createNode noise -n "StoneAlabasterFault";
	rename -uid "5B7EB5D6-1546-FBA7-8E2C-499BDCCFF797";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAlabasterFaultScale";
	rename -uid "EB5D09F5-E147-54A5-3B60-1FBF32A0BAD1";
	setAttr ".of" -type "float2" 0.55075073 0.52656555 ;
createNode clamp -n "StoneAlabasterSparLineRange";
	rename -uid "FA11B750-6C4C-1D0E-A9D7-FF8B2B531BF4";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAlabasterSparLine";
	rename -uid "2A72FC3B-064C-6A6C-F56D-21BB03ECC775";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.027000000700354576;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.078000001609325409;
	setAttr ".cel[2].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
createNode ramp -n "StoneAlabasterGypsum";
	rename -uid "46AF9BC3-914E-5325-F3EE-A8AAD849E16D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[3].ep" 0.77999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.85000002384185791;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
createNode place2dTexture -n "StoneAlabasterGypsumScale";
	rename -uid "CFEF7713-2443-1A9F-FC2B-C4BFA2080DA6";
	setAttr ".re" -type "float2" 1 4 ;
createNode multDL -n "StoneAlabasterGypsumSwell";
	rename -uid "E277C3BB-E444-CE16-64B3-54BB1632B887";
	setAttr ".i2" 0.83;
createNode plusMinusAverage -n "StoneAlabasterHoney";
	rename -uid "B31E97BD-8C4E-1451-9D60-03B8BEB8D891";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneAlabasterHoney0";
	rename -uid "A42F44D1-B043-A332-237D-DEBC063341A2";
	setAttr ".i2" 0.66;
createNode multDL -n "StoneAlabasterHoney1";
	rename -uid "298B0532-294C-C329-CA3F-6487215A7509";
	setAttr ".i2" 0.34;
createNode plusMinusAverage -n "StoneAlabasterMineral";
	rename -uid "52833088-BD4F-DFBD-8F22-2EBB78A90F66";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAlabasterMineral0";
	rename -uid "776A5749-CE41-2C76-507B-14BF1BB84012";
	setAttr ".i2" 0.47;
createNode multDL -n "StoneAlabasterMineral1";
	rename -uid "2856591E-5747-CD31-C352-2181A7F24A8A";
	setAttr ".i2" 0.39;
createNode multDL -n "StoneAlabasterMineral2";
	rename -uid "3B5B3D2B-6445-CBF3-30D3-F8A14EFCEE33";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "StoneAlabasterHighPolish";
	rename -uid "BAF72756-3949-D7D2-4353-2BA1ED3E1BE6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAlabasterHighPolish0";
	rename -uid "B6BC1A78-EF46-D538-8B5F-8E99D2610406";
	setAttr ".i2" 0.37;
createNode multDL -n "StoneAlabasterHighPolish1";
	rename -uid "81D14149-8045-CE36-61A1-2296727178DC";
	setAttr ".i2" 0.51;
createNode multDL -n "StoneAlabasterHighPolish2";
	rename -uid "5DBDD959-7049-829D-B9A1-0B9B7877CE1A";
	setAttr ".i2" 0.12;
createNode noise -n "StoneAlabasterCrystallite";
	rename -uid "5391F913-F440-A7A4-3F5B-448C0E7ACD33";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneAlabasterCrystalliteScale";
	rename -uid "4072450C-4A43-3350-534B-BF995D74321A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.26574707 0.6665802 ;
createNode noise -n "StoneAlabasterDress";
	rename -uid "4A5F4783-4946-9523-BC5E-798F551067FF";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAlabasterDressScale";
	rename -uid "F2A74879-5D46-A4B6-68E6-0EA6C7266B8B";
	setAttr ".re" -type "float2" 4 4 ;
	setAttr ".of" -type "float2" 0.12356567 0.94422913 ;
createNode blendColors -n "StoneAlabasterExposure";
	rename -uid "030D7622-BB47-8DAE-B892-CBA8FC959A50";
createNode plusMinusAverage -n "StoneAlabasterBody";
	rename -uid "D4A4726E-6E40-8A7F-89EE-3A882007BAF0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAlabasterBody0";
	rename -uid "43F30C85-E142-568D-517C-E597F3CF0802";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneAlabasterBody1";
	rename -uid "0797FAD6-704A-9AD3-FEC8-AC80B96E754B";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneAlabasterBody2";
	rename -uid "67C11E69-114F-AFA8-07D1-0AA345709BF1";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneAlabasterRelief";
	rename -uid "18467F25-CD47-8B91-73FA-F0AD95718326";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneAlabasterRelief0";
	rename -uid "94016C51-1146-8AC9-C10E-79867DB45405";
	setAttr ".i2" 0.78;
createNode multDL -n "StoneAlabasterRelief1";
	rename -uid "1D38B715-9345-4836-4523-3EB5551F81DE";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "StoneAlabasterContact";
	rename -uid "89264DD5-1C4B-9DF5-1E16-A48DF73378E9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneAlabasterContact0";
	rename -uid "6F45C42D-234F-139A-8D89-31B3C997C4E7";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneAlabasterContact1";
	rename -uid "CEEA2A1E-FD43-4C00-0FB2-1B8B3F405DC1";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneAlabasterContact2";
	rename -uid "BCDE18DD-7943-8B33-54D8-2D923F219C18";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneAlabasterContact3";
	rename -uid "65C0E117-9440-BF1A-71EF-75A2CE8E6F25";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneAlabasterScatterRange";
	rename -uid "DB2F874E-7C47-3212-5727-1C935D441D08";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAlabasterScatter";
	rename -uid "703D1590-9649-D05B-C43B-BCA055A4D520";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.37029999 0.37029999 0.37029999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.23 0.23 0.23 ;
createNode clamp -n "StoneAlabasterLinearRange";
	rename -uid "4207903E-B449-343B-2705-989BA52849B4";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAlabasterPigment";
	rename -uid "814C7BE6-6745-9DA9-14F0-0198C5F49361";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.28744084 0.12743768 0.039546236 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.58407843 0.34191442 0.16202937 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.76052451 0.61049557 0.40197778 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.93868572 0.8713671 0.73791039 ;
createNode bump2d -n "StoneAlabasterStrike";
	rename -uid "5C630524-2F43-4256-EEAF-93BFD8606DC4";
	setAttr ".bd" 0.030999999493360519;
createNode aiStandardSurface -n "StoneAlabaster";
	rename -uid "1BD191E6-8E43-7626-A164-1CB30B388013";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 24 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 17 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.31 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 39 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.3 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.23 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.46 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Fine gypsum with translucent warm bands\", \"family\": \"Quarry\", \"finish\": \"honed\", \"key\": \"Alabaster\", \"method\": \"cloud\", \"name\": \"Alabaster\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"926438 c99e70 e2cdaa f8f0df\", \"profile\": {\"heightCm\": 17.0, \"inclusionMm\": 2.3, \"reliefMm\": 0.31, \"roughMax\": 0.46, \"roughMin\": 0.23, \"spacingMm\": 39.0, \"toothMm\": 0.22, \"widthCm\": 24.0}, \"source\": \"Alabaster\", \"structure\": \"Clouded streaks in folded white and honey layers\", \"substrate\": \"mineral\", \"technique\": \"Burnish carved gypsum\", \"trade\": \"Quarries and masons\", \"uid\": \"c5d6b6e0-1034-5604-bac1-62f194d03c7e\", \"variant\": \"cloud/honed\"}";
createNode shadingEngine -n "StoneAlabasterSG";
	rename -uid "0DCE1B23-9F4A-135A-73B5-3AB12581F794";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "43C53053-6D40-C567-BEE7-F69B83DCC9B6";
createNode multiplyDivide -n "StoneAlabasterReading";
	rename -uid "10B7635D-1A46-C7FC-A84E-29B6CA458E8A";
	setAttr ".i1" -type "float3" 0.40921289 0.36963493 1 ;
createNode polyPlane -n "polyPlane13";
	rename -uid "B5929AF2-F240-8AEE-184E-A99D7C700CA6";
	setAttr ".w" 24;
	setAttr ".h" 17;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneYorkshireGritstoneSediment";
	rename -uid "4F33020A-4D45-62FD-332D-928CF46E0F59";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneYorkshireGritstoneSedimentScale";
	rename -uid "3D3016B9-8448-2FEA-208A-F08748265638";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.81394958 0.84988403 ;
createNode noise -n "StoneYorkshireGritstoneGroundmass";
	rename -uid "F97C58E6-6948-B4FE-1473-488E2C4BC566";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneYorkshireGritstoneGroundmassScale";
	rename -uid "12BC3686-8E4F-EC1A-6939-6DAA04BDFFF0";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.13763428 0.62272644 ;
createNode noise -n "StoneYorkshireGritstoneSilicate";
	rename -uid "C8F242DA-1B43-C81B-DB03-C2BD5436BDC2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 7;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneYorkshireGritstoneSilicateScale";
	rename -uid "B78C9279-2948-A152-7243-A7996E98CA33";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.24023438 0.80923462 ;
createNode clamp -n "StoneYorkshireGritstoneBeddingRange";
	rename -uid "93C99F63-3142-49E5-C5FD-A2A0C115E88C";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneYorkshireGritstoneBedding";
	rename -uid "FD4C7331-824E-7A5B-7CFD-489C5D780416";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.079999998211860657;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode noise -n "StoneYorkshireGritstoneClast";
	rename -uid "037F58D9-CD4E-98B0-C571-8596F02316CB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 85;
	setAttr ".d" 0.43999999761581421;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneYorkshireGritstoneClastScale";
	rename -uid "00329C32-0A48-D064-9E5B-A18DEF1AE8FA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.41598511 0.51448059 ;
createNode plusMinusAverage -n "StoneYorkshireGritstoneRustBed";
	rename -uid "B2613750-4444-36A2-8CF8-35B1CB24411E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneYorkshireGritstoneRustBed0";
	rename -uid "B2C4C1D7-EC42-A311-178D-178E5D0F5BA0";
	setAttr ".i2" 0.35;
createNode multDL -n "StoneYorkshireGritstoneRustBed1";
	rename -uid "B2FEF7F7-FF42-C575-99AF-1A8C08309691";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneYorkshireGritstoneRustBed2";
	rename -uid "514697C3-B946-8A6F-FDBB-40AF1E88BFDB";
	setAttr ".i2" 0.23;
createNode multDL -n "StoneYorkshireGritstoneRustBed3";
	rename -uid "7927C1BE-4E4B-8D2D-8F14-F081361853BC";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "StoneYorkshireGritstoneSplitFace";
	rename -uid "9C396B6C-F140-EF1C-0A30-57B7E3D6AAE3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneYorkshireGritstoneSplitFace0";
	rename -uid "3A42E664-9942-79E6-A4B2-F7876336C2C0";
	setAttr ".i2" 0.53999999999999992;
createNode multDL -n "StoneYorkshireGritstoneSplitFace1";
	rename -uid "6E846176-6D4B-F9F7-F8D1-39A1781659BC";
	setAttr ".i2" 0.16;
createNode multDL -n "StoneYorkshireGritstoneSplitFace2";
	rename -uid "7342AEC1-534B-F74B-2D2F-E0B8B125C876";
	setAttr ".i2" 0.3;
createNode noise -n "StoneYorkshireGritstoneCrystallite";
	rename -uid "5A547E37-7B44-3470-A297-46803C22FB9F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneYorkshireGritstoneCrystalliteScale";
	rename -uid "EA19A572-F549-EEC9-0AB0-95818C8B04A4";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.24705505 0.42137146 ;
createNode noise -n "StoneYorkshireGritstoneDress";
	rename -uid "966A9177-C049-2E40-FCCA-0986DA974FA0";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneYorkshireGritstoneDressScale";
	rename -uid "3B52C117-9749-FA18-EBA4-2598A7904083";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.67085266 0.094696045 ;
createNode blendColors -n "StoneYorkshireGritstoneExposure";
	rename -uid "98A9379F-E047-8EB5-27EA-02A1C43A8314";
createNode plusMinusAverage -n "StoneYorkshireGritstoneBody";
	rename -uid "82E2E40F-BD4D-598E-DE5D-2AB456D73E2E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneYorkshireGritstoneBody0";
	rename -uid "9AAA9D5D-4240-4A1A-7D19-15A5418BE043";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneYorkshireGritstoneBody1";
	rename -uid "D7ECF53D-C849-E53B-538C-BEA7B6956419";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneYorkshireGritstoneBody2";
	rename -uid "07CF17E6-CC42-6F06-3B5E-DA94FBCDADD0";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneYorkshireGritstoneRelief";
	rename -uid "6BF5E811-A647-C3D8-9237-87BA0CFF9662";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneYorkshireGritstoneRelief0";
	rename -uid "D41B1775-184D-DA11-0BD5-56A3C2EEAF43";
	setAttr ".i2" 0.95736585365853655;
createNode multDL -n "StoneYorkshireGritstoneRelief1";
	rename -uid "13E19CDC-0843-B27C-B3A6-4AADDE15A1C7";
	setAttr ".i2" 0.042634146341463418;
createNode plusMinusAverage -n "StoneYorkshireGritstoneContact";
	rename -uid "0736A401-914C-FCCC-37DC-48A4D8A261E4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneYorkshireGritstoneContact0";
	rename -uid "DE6200D0-114F-07BE-07DD-A8B6BFD1405E";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneYorkshireGritstoneContact1";
	rename -uid "12E99244-8546-2E17-BD9E-6681D31F34EC";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneYorkshireGritstoneContact2";
	rename -uid "05993E82-534E-0169-D288-9DB66F5E58D7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneYorkshireGritstoneContact3";
	rename -uid "F22FB19D-544F-3384-997F-A0B196D5762F";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneYorkshireGritstoneScatterRange";
	rename -uid "AE309CDC-064F-E503-997C-0FA030718C05";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneYorkshireGritstoneScatter";
	rename -uid "A7CB7666-8C4F-3407-2A3F-3BA67FE8BC63";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.70520002 0.70520002 0.70520002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
createNode clamp -n "StoneYorkshireGritstoneLinearRange";
	rename -uid "53FB3964-454D-37F4-A700-BD94B3F634CE";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneYorkshireGritstonePigment";
	rename -uid "392FE97D-6945-6CE6-5215-93BEF94C72FB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.059511237 0.045186203 0.031896032 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.20507874 0.15292615 0.095307469 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.38132602 0.30946892 0.21223076 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.53327638 0.46778381 0.29613826 ;
createNode bump2d -n "StoneYorkshireGritstoneStrike";
	rename -uid "E9859AEE-EE4C-21EC-5D74-E0A117254F66";
	setAttr ".bd" 0.40999999642372131;
createNode aiStandardSurface -n "StoneYorkshireGritstone";
	rename -uid "A5846247-474C-78FB-998A-A28B934A0CEF";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 39 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 29 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 44 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.7 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.38 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.51 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.83 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Quartz-rich sandstone with iron-rich laminae\", \"family\": \"Quarry\", \"finish\": \"riven\", \"key\": \"YorkshireGritstone\", \"method\": \"bed\", \"name\": \"Yorkshire gritstone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"453c32 7d6d57 a6977f c1b694\", \"profile\": {\"heightCm\": 29.0, \"inclusionMm\": 1.7, \"reliefMm\": 4.1, \"roughMax\": 0.83, \"roughMin\": 0.51, \"spacingMm\": 44.0, \"toothMm\": 0.38, \"widthCm\": 39.0}, \"source\": \"Yorkshire gritstone\", \"structure\": \"Planar grain drifts along stepped sandstone beds\", \"substrate\": \"mineral\", \"technique\": \"Split and pitch the paving face\", \"trade\": \"Quarries and masons\", \"uid\": \"c0448bdf-3055-5af1-ab74-a1fc2f6bfac8\", \"variant\": \"bed/riven\"}";
createNode shadingEngine -n "StoneYorkshireGritstoneSG";
	rename -uid "151C81E7-5449-D798-AD24-F083B16C1516";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "5D325DB5-D04B-F7BF-023F-15AE5D3DC332";
createNode multiplyDivide -n "StoneYorkshireGritstoneReading";
	rename -uid "7036D473-464B-A4E1-DE4F-1A95AA2D4240";
	setAttr ".i1" -type "float3" 0.59052044 0.70211297 1 ;
createNode polyPlane -n "polyPlane14";
	rename -uid "19C5564E-1444-167A-DFB3-99B3CCA86753";
	setAttr ".w" 39;
	setAttr ".h" 29;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneMillstoneGritSediment";
	rename -uid "274442FF-2E44-7CBA-59A6-B6AEC536D2AD";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMillstoneGritSedimentScale";
	rename -uid "1AEB24FD-A24C-6BBD-56D0-F3A883E23E74";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.6146698 0.98318481 ;
createNode noise -n "StoneMillstoneGritGroundmass";
	rename -uid "8A19075C-1545-0484-1635-B4AD8D667CA2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 39;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMillstoneGritGroundmassScale";
	rename -uid "399B5F9D-B844-C2B9-6A99-2E95A5E46A9B";
	setAttr ".of" -type "float2" 0.97346497 0.95083618 ;
createNode noise -n "StoneMillstoneGritSilicate";
	rename -uid "09DD796C-2743-523D-A86F-EE81F90CD909";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMillstoneGritSilicateScale";
	rename -uid "AF2365C4-4248-2D8C-EEBE-5AB2E504A8F6";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.43951416 0.92593384 ;
createNode clamp -n "StoneMillstoneGritBeddingRange";
	rename -uid "800B5BDF-EE43-F468-9BA6-EBBFA8E1E20B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMillstoneGritBedding";
	rename -uid "1B4334DB-8849-5D47-CA44-D9A3F2C76384";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.079999998211860657;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode noise -n "StoneMillstoneGritClast";
	rename -uid "9B6F4C26-134E-A6CE-9EA8-53A700E95C6F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 19;
	setAttr ".d" 0.85000002384185791;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMillstoneGritClastScale";
	rename -uid "D0A34F46-0E48-D166-81E5-128F362F52A8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.79299927 0.60752869 ;
createNode plusMinusAverage -n "StoneMillstoneGritRustBed";
	rename -uid "F9D383BF-8442-8DD7-9BCA-02A4EA745963";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneMillstoneGritRustBed0";
	rename -uid "A3B2EBDC-9F41-B849-515F-689E2FE16B5D";
	setAttr ".i2" 0.35;
createNode multDL -n "StoneMillstoneGritRustBed1";
	rename -uid "CA9778D2-EA46-394C-B944-28803830B40A";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneMillstoneGritRustBed2";
	rename -uid "9F97EEAA-AE41-CAA3-D79F-70B15071D789";
	setAttr ".i2" 0.23;
createNode multDL -n "StoneMillstoneGritRustBed3";
	rename -uid "85FF9C88-A048-A1AE-DC3F-FDBF315A0299";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "StoneMillstoneGritSplitFace";
	rename -uid "5CBC830F-414F-C9BE-3970-C6BAB7FFCA3C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMillstoneGritSplitFace0";
	rename -uid "95E97825-5147-E6A1-3E25-5E9455874AD2";
	setAttr ".i2" 0.33999999999999997;
createNode multDL -n "StoneMillstoneGritSplitFace1";
	rename -uid "6C8506B5-DE44-0272-F4EA-E2AD14B23BF3";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneMillstoneGritSplitFace2";
	rename -uid "0C395345-554C-CDC8-2DF4-4EBACA9EF46E";
	setAttr ".i2" 0.3;
createNode noise -n "StoneMillstoneGritCrystallite";
	rename -uid "E1772FF6-F14B-2CD0-E3C5-5DAF7871A752";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneMillstoneGritCrystalliteScale";
	rename -uid "45E84DDA-7941-D52A-2613-55A8F0448373";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 0.52442932 0.072006226 ;
createNode noise -n "StoneMillstoneGritDress";
	rename -uid "030F1E97-1343-9E26-11F0-37868799C31A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneMillstoneGritDressScale";
	rename -uid "7065EF17-924C-0467-2B43-E3A6B554A9CA";
	setAttr ".re" -type "float2" 3 3 ;
	setAttr ".of" -type "float2" 0.042007446 0.00018310547 ;
createNode blendColors -n "StoneMillstoneGritExposure";
	rename -uid "8677D66B-2D42-1B96-0276-D7BDC2ECA2F3";
createNode plusMinusAverage -n "StoneMillstoneGritBody";
	rename -uid "3FD70693-EA4C-41E9-AD83-E7A05355734B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneMillstoneGritBody0";
	rename -uid "E3A302AA-DF4F-F379-FFED-CF9275D6D672";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneMillstoneGritBody1";
	rename -uid "6DA07424-1041-BEAC-B2B7-E7B84E848332";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneMillstoneGritBody2";
	rename -uid "3F6E3732-384B-9EF0-925B-D8BF33CA90BC";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneMillstoneGritRelief";
	rename -uid "2688D1DA-6249-1896-9829-D2B851398157";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneMillstoneGritRelief0";
	rename -uid "FBF6338A-5748-6E62-6C73-84A24F9C2A5B";
	setAttr ".i2" 0.95975;
createNode multDL -n "StoneMillstoneGritRelief1";
	rename -uid "8ED7EE02-BF48-8AB9-6DD8-BBB81F4576F4";
	setAttr ".i2" 0.04025;
createNode plusMinusAverage -n "StoneMillstoneGritContact";
	rename -uid "B1213D9F-1A46-7DCD-CE59-FB9F435ACE31";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneMillstoneGritContact0";
	rename -uid "8AC1E0E3-3E47-0623-F914-1581922B8620";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneMillstoneGritContact1";
	rename -uid "EBE976B2-1F47-8A27-C8B4-F7A358648197";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneMillstoneGritContact2";
	rename -uid "044DD065-AA4E-8D12-A0EA-1596E5CFDF4E";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneMillstoneGritContact3";
	rename -uid "C94DEC0A-A040-4FBC-B2D5-93886D46CD9D";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneMillstoneGritScatterRange";
	rename -uid "BFE2AB57-DB4B-8F5B-C65B-48871E758FDA";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMillstoneGritScatter";
	rename -uid "031EBC75-6E43-DE46-16F0-EA973AEC539B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.74349999 0.74349999 0.74349999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.52999997 0.52999997 0.52999997 ;
createNode clamp -n "StoneMillstoneGritLinearRange";
	rename -uid "FA319750-8C4C-B471-18AB-E2A6668E4F25";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneMillstoneGritPigment";
	rename -uid "181EE1C3-274A-B9AE-BB28-2180BB74F6FD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.05780543 0.040915199 0.033104766 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.20863687 0.11697067 0.063010015 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.43415365 0.31854677 0.19120169 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.69387174 0.55834037 0.38132602 ;
createNode bump2d -n "StoneMillstoneGritStrike";
	rename -uid "E654202E-6A47-5356-2F27-2798E353483D";
	setAttr ".bd" 0.47999998927116394;
createNode aiStandardSurface -n "StoneMillstoneGrit";
	rename -uid "E3428077-0D42-1D1C-D2A2-C4982431CD89";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 35 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.8 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 51 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 5.9 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.42 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.53 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.88 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Coarse sandstone with scattered quartz pebbles\", \"family\": \"Quarry\", \"finish\": \"picked\", \"key\": \"MillstoneGrit\", \"method\": \"cobble\", \"name\": \"Millstone grit\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"443933 7e6047 b09979 d9c5a6\", \"profile\": {\"heightCm\": 23.0, \"inclusionMm\": 5.9, \"reliefMm\": 4.8, \"roughMax\": 0.88, \"roughMin\": 0.53, \"spacingMm\": 51.0, \"toothMm\": 0.42, \"widthCm\": 35.0}, \"source\": \"Millstone grit\", \"structure\": \"Coarse bright granules interrupt the cross bedding\", \"substrate\": \"mineral\", \"technique\": \"Pick a working stone\", \"trade\": \"Quarries and masons\", \"uid\": \"1f102689-0058-5ee2-a315-be7a3dc2f347\", \"variant\": \"cobble/picked\"}";
createNode shadingEngine -n "StoneMillstoneGritSG";
	rename -uid "40FF5696-A64B-D4C4-4620-D395D3EEE85E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "E78271B9-4A4D-53DF-12E3-9EA60C4DFD34";
createNode multiplyDivide -n "StoneMillstoneGritReading";
	rename -uid "9CEE0739-5B46-74E4-C75A-8A80ABA17EAA";
	setAttr ".i1" -type "float3" 0.62831837 0.70175606 1 ;
createNode polyPlane -n "polyPlane15";
	rename -uid "5C272379-794D-CEEE-8F6A-E7B31F6A7D10";
	setAttr ".w" 35;
	setAttr ".h" 23;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePumiceSediment";
	rename -uid "1C719FDF-E549-EED7-4E4B-3F8EC587E743";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePumiceSedimentScale";
	rename -uid "3B5A9878-6B46-93EA-A764-DBA05D90C9C9";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.30975342 0.72750854 ;
createNode noise -n "StonePumiceGroundmass";
	rename -uid "413A532C-A343-109B-C399-17A5BA1CB2ED";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 90;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePumiceGroundmassScale";
	rename -uid "43970B0D-F94D-FAC0-A910-2CBC85953C44";
	setAttr ".of" -type "float2" 0.56187439 0.61798096 ;
createNode noise -n "StonePumiceShells";
	rename -uid "DCB3DEB1-F242-3428-25FD-449D1EF7D85E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 9;
	setAttr ".d" 0.95999997854232788;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePumiceShellsScale";
	rename -uid "BA6E342B-A040-4B9E-16FA-9399EC544C52";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.16864014 0.72612 ;
createNode clamp -n "StonePumiceShellWallRange";
	rename -uid "ABFCAABA-DF46-B222-6611-B5A7D3D05862";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePumiceShellWall";
	rename -uid "076A1B96-BD41-B3C2-FC3B-559DAA13620F";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.082000002264976501;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.13500000536441803;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.19200000166893005;
	setAttr ".cel[3].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[4].ep" 0.2370000034570694;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.44999998807907104;
	setAttr ".cel[5].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[6].ep" 0.51999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[7].ep" 0.62000000476837158;
	setAttr ".cel[7].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[8].ep" 0.94999998807907104;
	setAttr ".cel[8].ec" -type "float3" 0.16 0.16 0.16 ;
createNode reverse -n "StonePumiceNegative";
	rename -uid "73EA81C9-084F-497A-763A-A588AD92CBF5";
createNode noise -n "StonePumiceCement";
	rename -uid "1332BC09-E84A-9C42-07B4-0B9D24D8EBAF";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 45;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePumiceCementScale";
	rename -uid "9F3FF869-A146-AEEC-A5FD-B88564F2975E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.036239624 0.14285278 ;
createNode clamp -n "StonePumiceHollowRange";
	rename -uid "D1E9F4E2-4849-7FB1-620D-05ABF4D917EF";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePumiceHollow";
	rename -uid "5B54A507-324B-EA90-1516-D285634748C1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.20999999344348907;
	setAttr ".cel[2].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "StonePumiceHoneycomb";
	rename -uid "6609C3CA-BF46-962C-95AB-83829B6D30A2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePumiceHoneycomb0";
	rename -uid "B1FE7A95-C341-9FE0-2209-C9B88FE0B15D";
	setAttr ".i2" 0.53;
createNode multDL -n "StonePumiceHoneycomb1";
	rename -uid "EEB095FA-9145-7072-1C7B-B6A4DF0EBFF4";
	setAttr ".i2" 0.27;
createNode multDL -n "StonePumiceHoneycomb2";
	rename -uid "A4446E86-1F4A-CF49-3C95-6387576FD4F7";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "StonePumiceTorn";
	rename -uid "850C3EAF-594E-B0FE-A883-C8B7C3123C94";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePumiceTorn0";
	rename -uid "C4CEA486-C349-4C40-09A5-13B93F155D18";
	setAttr ".i2" 0.73;
createNode multDL -n "StonePumiceTorn1";
	rename -uid "1EB91AC0-8D4B-D0FC-C267-7785E6F99061";
	setAttr ".i2" 0.11;
createNode multDL -n "StonePumiceTorn2";
	rename -uid "1D1D2924-934A-1DD6-2664-3EAA2A1C699A";
	setAttr ".i2" 0.16;
createNode noise -n "StonePumiceCrystallite";
	rename -uid "5307B6CA-4E48-DA24-A8D4-AB967F0F5818";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePumiceCrystalliteScale";
	rename -uid "2155D70C-9347-001C-C282-179E3C8F07D2";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 0.35697937 0.35946655 ;
createNode noise -n "StonePumiceDress";
	rename -uid "CE0F886A-2240-208C-934E-F5851D6045F1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePumiceDressScale";
	rename -uid "92794779-FB4B-78E3-5B86-AD8417C5028B";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.66456604 0.15483093 ;
createNode blendColors -n "StonePumiceExposure";
	rename -uid "3BF1B64C-654D-2CC7-CF26-D8AB30459829";
createNode plusMinusAverage -n "StonePumiceBody";
	rename -uid "F08D8FA1-1E4B-23CE-714A-5B803AA2FCFC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePumiceBody0";
	rename -uid "3607AE31-9E42-E2AE-C0E4-85944FB35C9B";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePumiceBody1";
	rename -uid "E5A68509-4649-0913-A9A4-4298F721D4EA";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePumiceBody2";
	rename -uid "FF4469AE-614D-3A31-869E-7E8784EBB681";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePumiceRelief";
	rename -uid "416B3F4B-C14C-89B1-9D2F-C199D53B4795";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePumiceRelief0";
	rename -uid "24D8B64A-CF4B-44B2-FCD8-25B58841CF12";
	setAttr ".i2" 0.975;
createNode multDL -n "StonePumiceRelief1";
	rename -uid "97153A36-B64E-F657-2F01-A58A0D0DA3FF";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StonePumiceContact";
	rename -uid "C971B4E9-204E-29EC-79F9-81B46BF96150";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePumiceContact0";
	rename -uid "58892192-594A-DE86-3547-02BE66C4269D";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePumiceContact1";
	rename -uid "EBDA74C9-7946-8E7E-32EA-1CB3E3BC697A";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePumiceContact2";
	rename -uid "88030431-0C4B-2DC6-1167-78BD0631058E";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePumiceContact3";
	rename -uid "752D158F-AD41-D8DC-8582-1DA7F847E072";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePumiceScatterRange";
	rename -uid "7B5276CF-1241-1D72-54DF-10870EC70655";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePumiceScatter";
	rename -uid "140721CF-D344-7A1E-198A-8B987FA5E4FF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.80860001 0.80860001 0.80860001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
createNode clamp -n "StonePumiceLinearRange";
	rename -uid "BBDD6A39-4945-1B8B-E125-0B8A2118AF33";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePumicePigment";
	rename -uid "7E90497F-564B-DB07-EF31-9A95ECB047C3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.076185383 0.068478167 0.061246052 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.2663556 0.22322796 0.16513219 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.43965718 0.41254261 0.31854677 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.79129791 0.74540418 0.61720657 ;
createNode bump2d -n "StonePumiceStrike";
	rename -uid "292650DD-1F4A-8A31-F08E-86A049E182CC";
	setAttr ".bd" 0.34000000357627869;
createNode aiStandardSurface -n "StonePumice";
	rename -uid "3A00F94F-AC49-F612-FFB0-3DB1667958E2";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 9 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 8 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 3.4 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 4.2 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.82 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.12 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.65 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.91 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Vesicular volcanic glass\", \"family\": \"Quarry\", \"finish\": \"broken\", \"key\": \"Pumice\", \"method\": \"vesicle\", \"name\": \"Pumice\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"4e4a46 8d8271 b1ac99 e6e0ce\", \"profile\": {\"heightCm\": 8.0, \"inclusionMm\": 0.82, \"reliefMm\": 3.4, \"roughMax\": 0.91, \"roughMin\": 0.65, \"spacingMm\": 4.2, \"toothMm\": 0.12, \"widthCm\": 9.0}, \"source\": \"Pumice\", \"structure\": \"Torn rounded bubbles separated by fine glass walls\", \"substrate\": \"mineral\", \"technique\": \"Split an abrasive lump across the cells\", \"trade\": \"Quarries and masons\", \"uid\": \"77e3c3b8-590f-5ec7-b716-9b57de7f6057\", \"variant\": \"vesicle/broken\"}";
createNode shadingEngine -n "StonePumiceSG";
	rename -uid "27A740F2-694F-4437-64DA-C8BCDF2B282F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "DEAE92B1-5B4C-9645-3165-4CA6E0ADCA3D";
createNode multiplyDivide -n "StonePumiceReading";
	rename -uid "C80395BD-9E49-4B97-C078-7991D62D5B8C";
	setAttr ".i1" -type "float3" 0.085006997 0.80685806 1 ;
createNode polyPlane -n "polyPlane16";
	rename -uid "654A2B35-9E4C-2EED-32BD-7494D30F233D";
	setAttr ".w" 9;
	setAttr ".h" 8;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneChalkSediment";
	rename -uid "81F9D801-8F41-6E64-8A4C-E7838CF8AA09";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChalkSedimentScale";
	rename -uid "46EA3656-4B49-5CFE-AF99-B29FB367B8B2";
	setAttr ".of" -type "float2" 0.4085083 0.46524048 ;
createNode noise -n "StoneChalkGroundmass";
	rename -uid "9E3500C6-8842-CA04-3E8E-AD86F544F0B4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChalkGroundmassScale";
	rename -uid "852350DA-5148-2EE4-B1C3-8AA824F01559";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.72093201 0.44871521 ;
createNode noise -n "StoneChalkCalcareousGrain";
	rename -uid "71728F37-0D41-902F-C74B-2F895F93B88F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 75;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChalkCalcareousGrainScale";
	rename -uid "7E09366F-AC49-B1C7-B8DC-88AF4BC1759C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.83894348 0.44044495 ;
createNode ramp -n "StoneChalkBoaster";
	rename -uid "A77C52DC-B94A-3A34-FDAF-BE8EFCE0F6B7";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.064659997820854187;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.10599999874830246;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.20139999687671661;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.79860001802444458;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.89399999380111694;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.93533998727798462;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneChalkBoasterScale";
	rename -uid "0AE3DC65-8C4E-709D-1FFE-A78DA09A1E98";
	setAttr ".re" -type "float2" 1 38 ;
createNode multDL -n "StoneChalkBoasterSwell";
	rename -uid "F1EC661C-894E-5FEF-6B0D-B0B11FD8A17E";
	setAttr ".i2" 0.25;
createNode noise -n "StoneChalkShellLens";
	rename -uid "6172C413-8F43-3641-DF7F-0E90E60DCB06";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 5;
	setAttr ".d" 0.31999999284744263;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChalkShellLensScale";
	rename -uid "2D5C1818-F64A-F436-DDA0-8AAA59C61F85";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.81967163 0.86532593 ;
createNode plusMinusAverage -n "StoneChalkBrokenShell";
	rename -uid "0E62D631-0F4C-E29F-44E3-9CAFC0C78378";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChalkBrokenShell0";
	rename -uid "5469EDBD-D947-3A1D-E382-39BDB9CAF8BD";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneChalkBrokenShell1";
	rename -uid "A2ABD6FF-D642-E928-092B-0C9D98473917";
	setAttr ".i2" 0.54;
createNode blendColors -n "StoneChalkChalkDust";
	rename -uid "769B18EE-154A-0D40-D558-34917868441C";
	setAttr ".c1" -type "float3" 0.51999998 0 0 ;
createNode plusMinusAverage -n "StoneChalkSawCut";
	rename -uid "0662498C-514E-486E-6BB5-91895B04406A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChalkSawCut0";
	rename -uid "7F3742EA-0C4C-50C9-B9AB-6EAFC9E4DFBA";
	setAttr ".i2" 0.4768;
createNode multDL -n "StoneChalkSawCut1";
	rename -uid "60EA06FE-4E48-97B9-547E-31B79088D689";
	setAttr ".i2" 0.08;
createNode multDL -n "StoneChalkSawCut2";
	rename -uid "F423712F-294D-9138-D74D-BE8E2192C5F1";
	setAttr ".i2" 0.4432;
createNode plusMinusAverage -n "StoneChalkLimeBody";
	rename -uid "8874299A-5249-875C-4FB4-07A48198F718";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChalkLimeBody0";
	rename -uid "9A94209A-6242-701E-473E-75A8656E1CCB";
	setAttr ".i2" 0.52;
createNode multDL -n "StoneChalkLimeBody1";
	rename -uid "CADC401F-F84F-67FD-1E3E-3FB9C711E3F2";
	setAttr ".i2" 0.22;
createNode multDL -n "StoneChalkLimeBody2";
	rename -uid "D2E2BEDD-E748-A08B-3D86-66AE6D4B6B89";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChalkLimeBody3";
	rename -uid "F0F5D4B9-F245-44D9-5F52-809E312287B9";
	setAttr ".i2" 0.08;
createNode noise -n "StoneChalkCrystallite";
	rename -uid "789318FC-A040-B6E9-B02E-DCBA3AB418D2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChalkCrystalliteScale";
	rename -uid "AB67A60C-C148-1F4F-0A99-8098786DFA0C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.41238403 0.22402954 ;
createNode noise -n "StoneChalkDress";
	rename -uid "A6C34116-904D-6D8F-5841-4AA030F646E0";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChalkDressScale";
	rename -uid "0366C58A-E64D-4C36-036F-56ABD1BD7711";
	setAttr ".re" -type "float2" 3 3 ;
	setAttr ".of" -type "float2" 0.01713562 0.80953979 ;
createNode blendColors -n "StoneChalkExposure";
	rename -uid "D10CF2C4-8342-6172-60A9-E4A313612428";
createNode plusMinusAverage -n "StoneChalkBody";
	rename -uid "F42838D8-1249-69EB-397D-2E9EF7F99634";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChalkBody0";
	rename -uid "D267C1E0-064B-0CB5-862B-AD885738EBF0";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneChalkBody1";
	rename -uid "70AB1086-8B47-6D71-238A-2ABE1ABE8B07";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneChalkBody2";
	rename -uid "762149BB-A84F-F128-6693-3689AAE52662";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneChalkRelief";
	rename -uid "142C57E7-4847-EAB8-EE81-3AA3AC715F0C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChalkRelief0";
	rename -uid "2215F32D-684D-F648-D65B-B5828721E5D8";
	setAttr ".i2" 0.92597701149425282;
createNode multDL -n "StoneChalkRelief1";
	rename -uid "3C93AD8A-934C-83C3-3DB9-1FAE3CFFB331";
	setAttr ".i2" 0.074022988505747137;
createNode plusMinusAverage -n "StoneChalkContact";
	rename -uid "5E93309E-644E-355E-9386-7586DFDA8583";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChalkContact0";
	rename -uid "800AEDFB-3541-8A66-D4CF-ECA1358A3D85";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneChalkContact1";
	rename -uid "EFEDDC00-7F40-9504-467D-E08B874A3FD6";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneChalkContact2";
	rename -uid "23D44AF3-0148-9EEA-C8E4-4E9A7782C045";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChalkContact3";
	rename -uid "E8E0A483-2948-A3FB-4493-41939AD03995";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneChalkScatterRange";
	rename -uid "B7141BEE-1F42-BF48-2FAB-06B3440A9ECE";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChalkScatter";
	rename -uid "9DAF7C53-3041-3040-1BF3-BDBF84DD82C1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.85420001 0.85420001 0.85420001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode clamp -n "StoneChalkLinearRange";
	rename -uid "47478526-464C-20AA-E865-2890C1E15F42";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChalkPigment";
	rename -uid "87839498-9F4F-5599-F610-3FBBD13E08A5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.29177064 0.23455058 0.16202937 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.51491767 0.46778381 0.3277781 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.76815116 0.70837575 0.55201143 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.93011087 0.89626938 0.73046076 ;
createNode bump2d -n "StoneChalkStrike";
	rename -uid "BAA710BE-264B-03D3-8CBD-CC9A1868FBE1";
	setAttr ".bd" 0.086999997496604919;
createNode aiStandardSurface -n "StoneChalk";
	rename -uid "9096E218-0747-24AA-2206-40AEC45A3A8F";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 8 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 0.87 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 15 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 0.53 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.72 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.94 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Fine soft white limestone\", \"family\": \"Quarry\", \"finish\": \"scraped\", \"key\": \"Chalk\", \"method\": \"powder\", \"name\": \"Chalk\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"938570 beb69b e3dbc4 f7f3de\", \"profile\": {\"heightCm\": 8.0, \"inclusionMm\": 0.53, \"reliefMm\": 0.87, \"roughMax\": 0.94, \"roughMin\": 0.72, \"spacingMm\": 15.0, \"toothMm\": 0.14, \"widthCm\": 13.0}, \"source\": \"Chalk\", \"structure\": \"Cloudy powder and faint scrape lines over compact fines\", \"substrate\": \"mineral\", \"technique\": \"Draw a sharp blade across the face\", \"trade\": \"Quarries and masons\", \"uid\": \"08182c53-a2b6-5ece-837b-d3fb88322e06\", \"variant\": \"powder/scraped\"}";
createNode shadingEngine -n "StoneChalkSG";
	rename -uid "4552DB34-B344-2221-FB67-4F9D6646FE80";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "0E2FD88C-0747-7D81-8B6D-6CA12B3C58D6";
createNode multiplyDivide -n "StoneChalkReading";
	rename -uid "B6AFF9AF-FA40-1C65-F471-66ABEDC9AC68";
	setAttr ".i1" -type "float3" 0.47347862 0.86193967 1 ;
createNode polyPlane -n "polyPlane17";
	rename -uid "AE130416-A049-EAF9-E8DD-14B47CFE632D";
	setAttr ".w" 13;
	setAttr ".h" 8;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneShingleSediment";
	rename -uid "9CD64CE3-724E-46D3-426D-0BBB9551B835";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneShingleSedimentScale";
	rename -uid "0821E349-4F46-AE47-43F8-43947B8A1963";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.2074585 0.18743896 ;
createNode noise -n "StoneShingleGroundmass";
	rename -uid "E68E26C2-CB42-63E4-CCE3-B68A37394FBB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 63;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneShingleGroundmassScale";
	rename -uid "AFC53875-5848-1975-15C3-F7B54383A6FF";
	setAttr ".of" -type "float2" 0.87260437 0.57957458 ;
createNode noise -n "StoneShingleAggregate";
	rename -uid "42C485AF-6D46-9658-95C0-FCA25E559B78";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 5;
	setAttr ".d" 0.9100000262260437;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneShingleAggregateScale";
	rename -uid "0D9049C8-AB4F-A736-296E-8EB06C4FDE4E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.60583496 0.94621277 ;
createNode clamp -n "StoneShingleCobbleRange";
	rename -uid "BBC6218E-E744-D69E-C1E4-81BCDEB7E1FE";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneShingleCobble";
	rename -uid "BDB5C89B-6C4C-7925-D474-A4923E90A460";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode noise -n "StoneShingleMica";
	rename -uid "87D666C7-2548-284B-2B08-90A63CCF5560";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 41;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneShingleMicaScale";
	rename -uid "A54E157B-7347-31DC-972B-8EBAC5635B82";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.2557373 0.25141907 ;
createNode clamp -n "StoneShingleDarkFleckRange";
	rename -uid "AF3F92AC-4B47-FB16-E2E1-29BB38F42803";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneShingleDarkFleck";
	rename -uid "FCEB8E5F-CF41-E1F8-D2EA-CBAA17955A12";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode plusMinusAverage -n "StoneShingleMinerals";
	rename -uid "218CBDD6-554C-9D00-F28F-3193F5B55D24";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneShingleMinerals0";
	rename -uid "69A8F924-4348-B245-57FD-A5AC76E726DA";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneShingleMinerals1";
	rename -uid "94F1D9B9-9440-9D2D-C403-16B4CCFAB879";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneShingleMinerals2";
	rename -uid "4335BA48-7B4F-E272-1F60-86A2A8A24983";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneShingleMinerals3";
	rename -uid "20BAA9AD-3746-B07B-69D3-ACA032463CC8";
	setAttr ".i2" 0.23;
createNode plusMinusAverage -n "StoneShingleCrush";
	rename -uid "9D3130C3-FC46-F1EE-0BDD-17A1B4DA6169";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneShingleCrush0";
	rename -uid "F7F24C7F-D44C-AA18-6DAD-ECB1A01E19CC";
	setAttr ".i2" 0.62;
createNode multDL -n "StoneShingleCrush1";
	rename -uid "8BFD9541-8443-5984-BA7F-7BA7607F7A9F";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneShingleCrush2";
	rename -uid "11996AC0-4045-2265-53AD-33B9B51326ED";
	setAttr ".i2" 0.1;
createNode noise -n "StoneShingleCrystallite";
	rename -uid "A3E96DF8-E642-DF40-8A65-32A85B9AF333";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneShingleCrystalliteScale";
	rename -uid "8BBB4B86-5F46-0947-E868-629EC85C1E71";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.27987671 0.5625 ;
createNode noise -n "StoneShingleDress";
	rename -uid "922A6A18-D844-A85A-84D7-16B70F2218DF";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneShingleDressScale";
	rename -uid "DDA32EAA-CD42-ADE7-56DA-CAA6C8B6F21C";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.83511353 0.70265198 ;
createNode blendColors -n "StoneShingleExposure";
	rename -uid "A9E5504D-614C-93C9-B50C-13B390EEC1C0";
createNode plusMinusAverage -n "StoneShingleBody";
	rename -uid "F46DD73E-A744-D990-090A-1DAB3075FAF6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneShingleBody0";
	rename -uid "7E2C405D-224D-E4DE-0D6C-6D922C75F4BB";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneShingleBody1";
	rename -uid "BF77F6B4-B44C-C285-9414-44BF309EA435";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneShingleBody2";
	rename -uid "4C16551B-A542-F655-E71D-8B947163B2C3";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneShingleRelief";
	rename -uid "A84AEFF4-984C-0B27-FC0F-D0B24C3256B9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneShingleRelief0";
	rename -uid "DCBDD290-974B-A3FE-3D63-D7A5D568ED3C";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneShingleRelief1";
	rename -uid "427449E2-3342-7668-5A2C-719915A1AEEC";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneShingleContact";
	rename -uid "C0E9ECDA-FA44-3537-1CB9-2EB566E25FED";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneShingleContact0";
	rename -uid "DF01415B-3A4F-970D-DEF6-7796F159D5A1";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneShingleContact1";
	rename -uid "8958654B-DD47-CC01-171F-28833D9A7C23";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneShingleContact2";
	rename -uid "C0D8BC55-5B4E-D04D-56BC-E6B73BDED418";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneShingleContact3";
	rename -uid "A14C3B09-6B48-9D21-F381-4B821B82E374";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneShingleScatterRange";
	rename -uid "D2163AAC-3544-91A3-EC9B-C4AD5C27C2FB";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneShingleScatter";
	rename -uid "B7EFDEA2-5B4A-3E86-1971-19935AABCE63";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.55790001 0.55790001 0.55790001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
createNode clamp -n "StoneShingleLinearRange";
	rename -uid "C9E675EE-8342-B5A0-35EF-0A833595E8DF";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneShinglePigment";
	rename -uid "D1FC485A-7046-2D98-EF34-60A03BE1FD6D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.012983033 0.012983033 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.12743768 0.097587347 0.076185383 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.35153261 0.30946892 0.23455058 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.67244315 0.59720176 0.49693298 ;
createNode bump2d -n "StoneShingleStrike";
	rename -uid "16AEF21D-3748-C9AB-97AC-0B9A58925490";
	setAttr ".bd" 1.2000000476837158;
createNode aiStandardSurface -n "StoneShingle";
	rename -uid "B9F99457-4A4F-22F2-21F6-278B9DB0998F";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 44 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 12 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 33 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 5.1 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.45 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.32 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.71 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Rounded flint and chalk pebbles\", \"family\": \"Quarry\", \"finish\": \"graded\", \"key\": \"Shingle\", \"method\": \"rounded\", \"name\": \"Shingle\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"211e1e 64584e a09785 d6cbbb\", \"profile\": {\"heightCm\": 32.0, \"inclusionMm\": 5.1, \"reliefMm\": 12.0, \"roughMax\": 0.71, \"roughMin\": 0.32, \"spacingMm\": 33.0, \"toothMm\": 0.45, \"widthCm\": 44.0}, \"source\": \"Shingle\", \"structure\": \"Large low pebbles with weathered pale cortices\", \"substrate\": \"mineral\", \"technique\": \"Riddle and tip a coarse bed\", \"trade\": \"Quarries and masons\", \"uid\": \"5801acad-8e68-5436-8dc3-d7ba9a437aa2\", \"variant\": \"rounded/graded\"}";
createNode shadingEngine -n "StoneShingleSG";
	rename -uid "8B90228C-3240-C681-66B2-A3AE9541B6AE";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "CCF659FB-4A40-C6BC-8DF3-588A0B3E6789";
createNode multiplyDivide -n "StoneShingleReading";
	rename -uid "A18A019C-A04E-7A69-0702-F8A5B641F2EC";
	setAttr ".i1" -type "float3" 0.74691796 0.557832 1 ;
createNode polyPlane -n "polyPlane18";
	rename -uid "5E8EDF68-3E41-6132-40AB-17AE37994E66";
	setAttr ".w" 44;
	setAttr ".h" 32;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneBallastSediment";
	rename -uid "C164FBFB-0A44-EC3F-F8C4-10AF2D90C2F9";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBallastSedimentScale";
	rename -uid "71B89F10-9C41-0BC6-9168-17971DF543E9";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.30641174 0.69448853 ;
createNode noise -n "StoneBallastGroundmass";
	rename -uid "87707440-474A-94AF-FCB8-88B84F84C3E2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 45;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBallastGroundmassScale";
	rename -uid "A88B97B1-394D-A6F5-8E3E-EFB5BE37859B";
	setAttr ".of" -type "float2" 0.98454285 0.51506042 ;
createNode noise -n "StoneBallastAggregate";
	rename -uid "02F757E0-A040-56F2-27DB-D9AE6F50A5CD";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 9;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBallastAggregateScale";
	rename -uid "C56AD8AB-814F-2071-1E06-A6A9E727FF53";
	setAttr ".of" -type "float2" 0.68954468 0.75643921 ;
createNode clamp -n "StoneBallastFacetRange";
	rename -uid "7D008F0C-3040-DB69-4EA9-8994B0AD050A";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBallastFacet";
	rename -uid "5D85BC39-3349-9B36-9BF9-A29F2353EB09";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[3].ep" 0.62000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[4].ep" 0.72000002861022949;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
createNode noise -n "StoneBallastMica";
	rename -uid "7C3A5B79-3446-A518-9AF5-EBBF3A85BF5B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 26;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBallastMicaScale";
	rename -uid "E24AE345-7D46-F8D7-A5E0-75A88CBD6BED";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.88136292 0.6730957 ;
createNode clamp -n "StoneBallastDarkFleckRange";
	rename -uid "FFEF4C6C-EC4E-F559-F036-63B79B8FF29F";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBallastDarkFleck";
	rename -uid "C82CB2B1-F947-0DEC-C5F3-4E83DA48E274";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode plusMinusAverage -n "StoneBallastMinerals";
	rename -uid "2A862549-0C4B-EDAE-7003-0B8B9726E844";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBallastMinerals0";
	rename -uid "611D9A8F-1C41-98FF-101B-BF93126269E9";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneBallastMinerals1";
	rename -uid "6B277E18-014E-6B33-7E46-5698E358C122";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneBallastMinerals2";
	rename -uid "BAE8AC1B-0546-9778-46F1-659F0C080D25";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneBallastMinerals3";
	rename -uid "D09677CE-D14B-8381-4BBD-05A0F65AE7D1";
	setAttr ".i2" 0.23;
createNode plusMinusAverage -n "StoneBallastCrush";
	rename -uid "6BBA34B3-CE47-54CE-0E23-97A7CC32E15A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBallastCrush0";
	rename -uid "6674DA42-7C4D-19D4-3765-7AA0AAFADBA5";
	setAttr ".i2" 0.62;
createNode multDL -n "StoneBallastCrush1";
	rename -uid "AB5F34EE-E641-B160-BDCE-588D2001764F";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneBallastCrush2";
	rename -uid "CF61024A-3449-124E-3BB9-459A4A7AAF36";
	setAttr ".i2" 0.1;
createNode noise -n "StoneBallastCrystallite";
	rename -uid "77FCFB53-2840-8A7A-BE59-C7A772316558";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneBallastCrystalliteScale";
	rename -uid "C1A8E6C5-F44B-0553-6751-1CBCD0CED430";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.16770935 0.82614136 ;
createNode noise -n "StoneBallastDress";
	rename -uid "56D7BA2C-8C4E-5857-4327-5A8E3879454D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneBallastDressScale";
	rename -uid "724E2F5E-9C48-E510-1E19-828234796EE9";
	setAttr ".re" -type "float2" 3 6 ;
	setAttr ".of" -type "float2" 0.69570923 0.29690552 ;
createNode blendColors -n "StoneBallastExposure";
	rename -uid "916A980A-BF49-EF77-DA5A-B58FBEB9117C";
createNode plusMinusAverage -n "StoneBallastBody";
	rename -uid "64CC9383-2643-3B32-86E8-0FBA34F77778";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneBallastBody0";
	rename -uid "06D70719-CC47-50D9-FC19-A28B7FBC0FD5";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneBallastBody1";
	rename -uid "EE1AC602-AB40-3327-0F6E-189B6A3A7854";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneBallastBody2";
	rename -uid "AB332BE7-464B-FBF9-1C08-11B26741EF2D";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneBallastRelief";
	rename -uid "F1FC3F25-E244-29B7-4854-70B6EC60BB44";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneBallastRelief0";
	rename -uid "99F40E32-3440-EDF5-1B66-BD9466EC7D29";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneBallastRelief1";
	rename -uid "8E5EF8D8-DC40-28F3-907D-0E8441F35924";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneBallastContact";
	rename -uid "A7F4AD54-764C-9997-3290-D6BF66430835";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneBallastContact0";
	rename -uid "5D5BCF09-FC42-44E2-1B9A-C2830534BEDC";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneBallastContact1";
	rename -uid "67580038-774C-B2A4-DC4B-12B8E9960028";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneBallastContact2";
	rename -uid "FB0115B9-D946-3972-8E53-219FD4FF7583";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneBallastContact3";
	rename -uid "C3582AE3-5B4C-0D7E-4257-3BB670B7FFA2";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneBallastScatterRange";
	rename -uid "D9C7A6B3-8840-B1DC-7A03-03BABB9B9C61";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBallastScatter";
	rename -uid "A8DC19C5-7642-605C-3D1A-459FC7E1CDBE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.70349997 0.70349997 0.70349997 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode clamp -n "StoneBallastLinearRange";
	rename -uid "D75A5CC9-3F44-44F9-53BB-A99534D5043D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneBallastPigment";
	rename -uid "D5C47D5A-6A45-8575-8A83-98828BFEB294";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0097212177 0.0097212177 0.015208514 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.045186203 0.039546236 0.036889449 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.18116425 0.13013647 0.10224173 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.44520119 0.3712377 0.31398872 ;
createNode bump2d -n "StoneBallastStrike";
	rename -uid "A73DE8B1-0340-B39C-F878-72812F4CCB9E";
	setAttr ".bd" 1.7999999523162842;
createNode aiStandardSurface -n "StoneBallast";
	rename -uid "17DAACF9-364A-9573-360E-24B06352C9F8";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 50 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 50 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 18 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 54 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 9.1 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.52 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.49 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.84 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Mixed broken stone and cinders\", \"family\": \"Quarry\", \"finish\": \"packed\", \"key\": \"Ballast\", \"method\": \"break\", \"name\": \"Ballast\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"191921 3c3836 76655a b2a498\", \"profile\": {\"heightCm\": 50.0, \"inclusionMm\": 9.1, \"reliefMm\": 18.0, \"roughMax\": 0.84, \"roughMin\": 0.49, \"spacingMm\": 54.0, \"toothMm\": 0.52, \"widthCm\": 50.0}, \"source\": \"Ballast\", \"structure\": \"Mixed sharp crushed faces interlocked with fines\", \"substrate\": \"mineral\", \"technique\": \"Pack a rough railway formation\", \"trade\": \"Quarries and masons\", \"uid\": \"61878ff7-785a-5228-92fe-1d95cc0a77e5\", \"variant\": \"break/packed\"}";
createNode shadingEngine -n "StoneBallastSG";
	rename -uid "4F135662-A249-AC89-BD67-C39C3E53A671";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "D7C0157C-A543-3EE5-54D8-ECA16DFC246A";
createNode multiplyDivide -n "StoneBallastReading";
	rename -uid "66CA5E34-C542-177F-E793-7FA3E9D0EF71";
	setAttr ".i1" -type "float3" 0.59108126 0.76749647 1 ;
createNode polyPlane -n "polyPlane19";
	rename -uid "B6BC400D-194F-1542-E121-9D84AB5AFCC8";
	setAttr ".w" 50;
	setAttr ".h" 50;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneCrushedLimestoneSediment";
	rename -uid "9BAB6A04-3740-747D-7AC5-54A27AE1D0D9";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCrushedLimestoneSedimentScale";
	rename -uid "BAFB0111-5342-BBF5-C721-4AB572F7E980";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".of" -type "float2" 0.36500549 0.98181152 ;
createNode noise -n "StoneCrushedLimestoneGroundmass";
	rename -uid "0976C540-D346-1655-B785-B8A845A69E15";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 76;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCrushedLimestoneGroundmassScale";
	rename -uid "38D8C9FC-E344-132E-6435-18BED5553BBC";
	setAttr ".of" -type "float2" 0.96592712 0.028884888 ;
createNode noise -n "StoneCrushedLimestoneAggregate";
	rename -uid "4758C129-EF45-7C7E-594D-EF8DB1ECD00F";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 17;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCrushedLimestoneAggregateScale";
	rename -uid "F81887FD-D34A-B791-F7AA-BE800740BFC7";
	setAttr ".of" -type "float2" 0.13508606 0.75750732 ;
createNode clamp -n "StoneCrushedLimestoneFacetRange";
	rename -uid "B2E3C64A-A448-BF3A-642F-49BF92E9EADE";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCrushedLimestoneFacet";
	rename -uid "02B80BCC-094F-178C-21F4-F78F497152B2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[3].ep" 0.62000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[4].ep" 0.72000002861022949;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
createNode noise -n "StoneCrushedLimestoneMica";
	rename -uid "7DA6A3C5-D341-B16B-91F5-0BB473D56E1D";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 44;
	setAttr ".d" 0.81000000238418579;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCrushedLimestoneMicaScale";
	rename -uid "F256A286-CD40-24D8-EFC8-C4BEA17DC021";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.011688232 0.38441467 ;
createNode clamp -n "StoneCrushedLimestoneDarkFleckRange";
	rename -uid "35DA92B1-0746-F8B8-8D88-DB9881E2C45D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCrushedLimestoneDarkFleck";
	rename -uid "A8E359A6-4046-4254-D332-5490952AD178";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode plusMinusAverage -n "StoneCrushedLimestoneMinerals";
	rename -uid "1F14274F-3B44-D9D8-FA7D-168630FF34F3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCrushedLimestoneMinerals0";
	rename -uid "81EEE429-D048-E76C-C964-34934A3F2CDA";
	setAttr ".i2" 0.24;
createNode multDL -n "StoneCrushedLimestoneMinerals1";
	rename -uid "87B59DFA-944F-D1F0-AC8D-89A9F89E60BF";
	setAttr ".i2" 0.19;
createNode multDL -n "StoneCrushedLimestoneMinerals2";
	rename -uid "29D6F9D7-F14E-0A5C-959A-8781247F5D4A";
	setAttr ".i2" 0.34;
createNode multDL -n "StoneCrushedLimestoneMinerals3";
	rename -uid "8ED5F06A-D947-DA67-F0FA-67B1AE79D539";
	setAttr ".i2" 0.23;
createNode plusMinusAverage -n "StoneCrushedLimestoneCrush";
	rename -uid "0DC4C593-EF43-59C6-0BF7-D7AEE66C1059";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCrushedLimestoneCrush0";
	rename -uid "52756227-CE42-8BD5-AEF7-CD96A307A899";
	setAttr ".i2" 0.62;
createNode multDL -n "StoneCrushedLimestoneCrush1";
	rename -uid "DBA7F40B-FF4B-0517-9F1C-54841554889F";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneCrushedLimestoneCrush2";
	rename -uid "2112D1E7-8B4C-A6EF-4846-00BB708685F8";
	setAttr ".i2" 0.1;
createNode noise -n "StoneCrushedLimestoneCrystallite";
	rename -uid "325D4963-A141-5D4C-9DAE-5AB82780F57C";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneCrushedLimestoneCrystalliteScale";
	rename -uid "794FE2CE-6441-198F-6313-6C922CB749CE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".of" -type "float2" 0.59910583 0.67407227 ;
createNode noise -n "StoneCrushedLimestoneDress";
	rename -uid "69748740-0A43-B39C-BE92-2C9FB84FE784";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneCrushedLimestoneDressScale";
	rename -uid "43D50070-C147-C98C-BC5D-92923838B867";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.77972412 0.71520996 ;
createNode blendColors -n "StoneCrushedLimestoneExposure";
	rename -uid "65984B54-BA41-E365-B6A3-929037A9EF6A";
createNode plusMinusAverage -n "StoneCrushedLimestoneBody";
	rename -uid "B775518A-E74E-A781-4A88-929255CEC6E5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneCrushedLimestoneBody0";
	rename -uid "14E43919-A949-3709-2135-358ACC7BEFB8";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneCrushedLimestoneBody1";
	rename -uid "E10C0F69-0948-205D-C132-718C5F77DC62";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneCrushedLimestoneBody2";
	rename -uid "2F275A79-D54B-FA1E-EC14-EC8514B24E17";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneCrushedLimestoneRelief";
	rename -uid "787EA059-B949-E3D9-9562-7D9DD0248314";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneCrushedLimestoneRelief0";
	rename -uid "A7560707-CC40-8BDA-11E2-CFB678BB02A9";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneCrushedLimestoneRelief1";
	rename -uid "1CA53792-D740-FE33-BA42-5EB388AE46DF";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneCrushedLimestoneContact";
	rename -uid "38CF2CB1-6343-5BBD-C3E3-148F67926958";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneCrushedLimestoneContact0";
	rename -uid "E5E5B793-6140-9833-866B-F19B662AFF85";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneCrushedLimestoneContact1";
	rename -uid "B739212C-A044-4706-AAEF-2BA308DCA54C";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneCrushedLimestoneContact2";
	rename -uid "7B62FC5A-064E-1976-B596-A88683F59ED7";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneCrushedLimestoneContact3";
	rename -uid "0BA48E09-E245-2F35-D302-A3908D6CB63F";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneCrushedLimestoneScatterRange";
	rename -uid "D1D5BE5B-3340-AF1E-17D1-DA9FB3B2D0C4";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCrushedLimestoneScatter";
	rename -uid "585BF192-2748-22AB-B966-ADB9A45CC263";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.74080002 0.74080002 0.74080002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
createNode clamp -n "StoneCrushedLimestoneLinearRange";
	rename -uid "29F88048-CA43-C1B5-7F70-FAAC17C012CF";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneCrushedLimestonePigment";
	rename -uid "3874C5F5-D145-A7F4-3326-F9A0B55B5C32";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.095307469 0.08021982 0.05780543 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.26225066 0.2158605 0.15896083 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.47932017 0.41254261 0.32314321 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.7529422 0.71569347 0.56471151 ;
createNode bump2d -n "StoneCrushedLimestoneStrike";
	rename -uid "F8BC7D66-A249-5878-D20A-C794ABB22AC1";
	setAttr ".bd" 0.80000001192092896;
createNode aiStandardSurface -n "StoneCrushedLimestone";
	rename -uid "AE1B8B60-2A44-2ADC-DF8D-FDA07A3FF929";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 8 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 19 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 3.46 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.37 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.57 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.85 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Pale angular road chippings\", \"family\": \"Quarry\", \"finish\": \"screened\", \"key\": \"CrushedLimestone\", \"method\": \"spall\", \"name\": \"Crushed limestone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"575044 8c806f b8ac9a e1dcc6\", \"profile\": {\"heightCm\": 32.0, \"inclusionMm\": 3.46, \"reliefMm\": 8.0, \"roughMax\": 0.85, \"roughMin\": 0.57, \"spacingMm\": 19.0, \"toothMm\": 0.37, \"widthCm\": 32.0}, \"source\": \"Crushed limestone\", \"structure\": \"Fresh fine fragments and powder trapped between high points\", \"substrate\": \"mineral\", \"technique\": \"Break and grade limestone metal\", \"trade\": \"Quarries and masons\", \"uid\": \"a3b165fd-b5d0-51a4-89ce-bef8039c0265\", \"variant\": \"spall/screened\"}";
createNode shadingEngine -n "StoneCrushedLimestoneSG";
	rename -uid "B0543283-944F-D2AC-77D5-E889554419D1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "6F271C0F-A148-C525-41E7-9FB282B99193";
createNode multiplyDivide -n "StoneCrushedLimestoneReading";
	rename -uid "4A222DFD-2E4C-DDFD-1292-E4B8878F83E2";
	setAttr ".i1" -type "float3" 0.62113386 0.70506108 1 ;
createNode polyPlane -n "polyPlane20";
	rename -uid "CA407453-2240-F423-E9FF-E5A2BF2D3835";
	setAttr ".w" 32;
	setAttr ".h" 32;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneKnappedFlintPanelSediment";
	rename -uid "5EAF4B59-D247-D2B7-DCC2-929A8D6910BB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKnappedFlintPanelSedimentScale";
	rename -uid "39EE66CB-3D44-73AC-B04E-3085CE9A8796";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.45429993 0.55722046 ;
createNode noise -n "StoneKnappedFlintPanelGroundmass";
	rename -uid "52D8014D-B242-CFFE-435B-B8954B71E6D1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 39;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKnappedFlintPanelGroundmassScale";
	rename -uid "1332ABDE-2A44-A9AA-4012-64A2B027CFFE";
	setAttr ".of" -type "float2" 0.38735962 0.21148682 ;
createNode noise -n "StoneKnappedFlintPanelFault";
	rename -uid "3C6F0A1C-4A4D-377E-FD40-FDA60CAFBA12";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKnappedFlintPanelFaultScale";
	rename -uid "A6D40099-2946-BE1C-6AD0-E8B52ED62003";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.94436646 0.33317566 ;
createNode clamp -n "StoneKnappedFlintPanelSparLineRange";
	rename -uid "C828CAFC-F144-0CA1-1908-4F89452CA979";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKnappedFlintPanelSparLine";
	rename -uid "8545A34A-C948-B831-548F-4CA461737166";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.027000000700354576;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.078000001609325409;
	setAttr ".cel[2].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
createNode ramp -n "StoneKnappedFlintPanelConchoid";
	rename -uid "15E28A13-0243-42B5-0AC5-219674CE2A7F";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.10999999940395355;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[3].ep" 0.40999999642372131;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[5].ep" 0.73000001907348633;
	setAttr ".cel[5].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
createNode place2dTexture -n "StoneKnappedFlintPanelConchoidScale";
	rename -uid "8262465E-CD47-2A48-EEE3-BAB7DABC00D1";
createNode multDL -n "StoneKnappedFlintPanelConchoidSwell";
	rename -uid "B29F36CC-9B48-B1D2-037E-00BA31FA00A3";
	setAttr ".i2" 0.29;
createNode plusMinusAverage -n "StoneKnappedFlintPanelCortex";
	rename -uid "81970823-2D4C-EB81-CCD3-B6B162A3C2B9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneKnappedFlintPanelCortex0";
	rename -uid "3C5BCE7A-9A49-62D8-2D60-8083300C0717";
	setAttr ".i2" 0.23;
createNode multDL -n "StoneKnappedFlintPanelCortex1";
	rename -uid "C3ED8ECE-2545-0D1A-48AD-C8AA44F3B512";
	setAttr ".i2" 0.32;
createNode multDL -n "StoneKnappedFlintPanelCortex2";
	rename -uid "1E5A5F33-BD49-FB8F-B573-259E18D3EC43";
	setAttr ".i2" 0.29;
createNode multDL -n "StoneKnappedFlintPanelCortex3";
	rename -uid "9BD3F294-2A47-B1F3-FC15-8589015A9972";
	setAttr ".i2" 0.16;
createNode plusMinusAverage -n "StoneKnappedFlintPanelShock";
	rename -uid "C900A3F6-4E4B-BFB4-6EA1-46B91CE3425B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKnappedFlintPanelShock0";
	rename -uid "1B78C8BF-AE4B-9CC0-2D63-449393F05502";
	setAttr ".i2" 0.58;
createNode multDL -n "StoneKnappedFlintPanelShock1";
	rename -uid "81FA73FD-E240-82E3-69E6-D9900F99B0E9";
	setAttr ".i2" 0.28;
createNode multDL -n "StoneKnappedFlintPanelShock2";
	rename -uid "D54D2CC2-FB4E-868F-F69D-A39B71A112B6";
	setAttr ".i2" 0.14;
createNode noise -n "StoneKnappedFlintPanelCrystallite";
	rename -uid "2DEA6874-5547-C4D4-4B39-68944591A831";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneKnappedFlintPanelCrystalliteScale";
	rename -uid "104CFBF6-3940-DD92-9BA0-9C93F9289584";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.77023315 0.62356567 ;
createNode noise -n "StoneKnappedFlintPanelDress";
	rename -uid "F47D9D67-B041-2C42-0F63-F9A793F8387E";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneKnappedFlintPanelDressScale";
	rename -uid "94E85E09-5C42-740A-C203-858E37730C48";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.38522339 0.1337738 ;
createNode blendColors -n "StoneKnappedFlintPanelExposure";
	rename -uid "069F9739-5445-1909-E36E-4DAA8CDCEC95";
createNode plusMinusAverage -n "StoneKnappedFlintPanelBody";
	rename -uid "96352CA5-CB45-6098-9564-2E8FBCD17780";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneKnappedFlintPanelBody0";
	rename -uid "706FE1DE-5542-A5C0-0B8C-62919464EE27";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneKnappedFlintPanelBody1";
	rename -uid "EB75EAF4-984C-50A4-B007-89A5124F9FEE";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneKnappedFlintPanelBody2";
	rename -uid "DB157313-E24D-AD72-3EDD-09A4101688A3";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneKnappedFlintPanelRelief";
	rename -uid "788C2534-B548-55E8-C83D-1BBC840096C0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneKnappedFlintPanelRelief0";
	rename -uid "4F48634E-4146-4AAD-B975-F8A98FC0A7AE";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneKnappedFlintPanelRelief1";
	rename -uid "3F2D0C59-E74F-0415-3120-B5873219322B";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneKnappedFlintPanelContact";
	rename -uid "2F257AE6-AC43-D127-0948-C19D17A4B276";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneKnappedFlintPanelContact0";
	rename -uid "6649FB00-2145-2B3A-7111-75BF1A610403";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneKnappedFlintPanelContact1";
	rename -uid "19F2AB24-A44F-ACE2-F043-CBAA17910A66";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneKnappedFlintPanelContact2";
	rename -uid "E69A02A4-3641-E410-20DD-908CD7A3C181";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneKnappedFlintPanelContact3";
	rename -uid "A98ED452-5745-ED1C-B249-16999C4E3073";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneKnappedFlintPanelScatterRange";
	rename -uid "906ECCB9-014D-D278-3F18-9C9F2FA81C5B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKnappedFlintPanelScatter";
	rename -uid "5C644706-0C44-18CD-F7B4-27BECEDD0980";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.46450001 0.46450001 0.46450001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
createNode clamp -n "StoneKnappedFlintPanelLinearRange";
	rename -uid "9F43D22F-9647-2691-93F7-F5B1ECA4B5E7";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneKnappedFlintPanelPigment";
	rename -uid "7510CB7C-E341-2E36-C4DE-EFB0E37A7835";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.0051815165 0.0056053917 0.0080231931 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.029556835 0.033104766 0.054480277 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.11953843 0.14412847 0.17464741 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.63075715 0.59720176 0.48514995 ;
createNode bump2d -n "StoneKnappedFlintPanelStrike";
	rename -uid "BE8B9E8A-124E-2C0C-F839-16A3A149D97D";
	setAttr ".bd" 0.36000001430511475;
createNode aiStandardSurface -n "StoneKnappedFlintPanel";
	rename -uid "D26634BC-1B47-41E0-2ABE-CEB514C52D72";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 11 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 3.6 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 54 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.7 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.15 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.19 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.64 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Dark flint with chalk cortex\", \"family\": \"Quarry\", \"finish\": \"struck\", \"key\": \"KnappedFlintPanel\", \"method\": \"knap\", \"name\": \"Knapped flint panel\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"101116 303342 616a74 d0cbb9\", \"profile\": {\"heightCm\": 11.0, \"inclusionMm\": 2.7, \"reliefMm\": 3.6, \"roughMax\": 0.64, \"roughMin\": 0.19, \"spacingMm\": 54.0, \"toothMm\": 0.15, \"widthCm\": 13.0}, \"source\": \"\", \"structure\": \"Conchoidal light bands on a struck black heart\", \"substrate\": \"mineral\", \"technique\": \"Split a facing flint\", \"trade\": \"Quarries and masons\", \"uid\": \"f1e62c41-d739-55db-8731-339a280c6897\", \"variant\": \"knap/struck\"}";
createNode shadingEngine -n "StoneKnappedFlintPanelSG";
	rename -uid "513C56EC-E34D-F06E-E320-65BED9BAE223";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "889F7747-884F-6731-438F-7E9A51FDA8EB";
createNode multiplyDivide -n "StoneKnappedFlintPanelReading";
	rename -uid "62ADECB8-1247-A83E-E512-2B901448CFC2";
	setAttr ".i1" -type "float3" 0.45210057 0.43411753 1 ;
createNode polyPlane -n "polyPlane21";
	rename -uid "F559F797-2946-5511-A777-6A888E28833D";
	setAttr ".w" 13;
	setAttr ".h" 11;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneDraftedMarginAshlarSediment";
	rename -uid "4AD7CF00-E748-093F-FA86-B1B89F142FD6";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneDraftedMarginAshlarSedimentScale";
	rename -uid "EEE6BF3A-9B42-40FA-DEAD-52AC6F67B863";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.075256348 0.80575562 ;
createNode noise -n "StoneDraftedMarginAshlarGroundmass";
	rename -uid "619BBADC-274F-DB8E-9B1F-5ABE3397DA62";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 67;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneDraftedMarginAshlarGroundmassScale";
	rename -uid "E9A8B6D9-A640-DCF9-56FB-9289DC997E86";
	setAttr ".of" -type "float2" 0.42370605 0.20385742 ;
createNode ramp -n "StoneDraftedMarginAshlarChisel";
	rename -uid "BCAA0DC8-D04A-ED50-2C62-74A721519EF7";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.079300001263618469;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.12999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.24699999392032623;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.75300002098083496;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.87000000476837158;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.92070001363754272;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneDraftedMarginAshlarChiselScale";
	rename -uid "8EB4BC2A-694E-5422-AED3-E5A40DAC05DF";
	setAttr ".re" -type "float2" 1 67 ;
createNode multDL -n "StoneDraftedMarginAshlarChiselSwell";
	rename -uid "79C65CE9-554F-8035-A594-F3A631E815DE";
	setAttr ".i2" 0.08;
createNode noise -n "StoneDraftedMarginAshlarPoint";
	rename -uid "39BC01BA-434B-95A4-1855-1CB6188E0487";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 33;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneDraftedMarginAshlarPointScale";
	rename -uid "E3E3553F-4045-F402-230B-9B8C90F36CB4";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.65106201 0.75907898 ;
createNode ramp -n "StoneDraftedMarginAshlarDraft";
	rename -uid "B128920B-E946-B4A7-7D4B-8BB2F104DAFF";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.85890001058578491;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.91699999570846558;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.96929001808166504;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneDraftedMarginAshlarDraftScale";
	rename -uid "485B9CB7-924A-DF59-AE34-FF979F4E6422";
createNode blendColors -n "StoneDraftedMarginAshlarOffset";
	rename -uid "B89C820A-634F-BB34-1105-E2867D353564";
createNode plusMinusAverage -n "StoneDraftedMarginAshlarChannel";
	rename -uid "9DEAD34A-834D-4A84-9E40-C6B188D459B1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarChannel0";
	rename -uid "48D1C77A-2C48-E68A-1179-5E81930F16D4";
	setAttr ".i2" 0.46;
createNode multDL -n "StoneDraftedMarginAshlarChannel1";
	rename -uid "97FBE522-0947-B3CC-685D-C296E5F3B00B";
	setAttr ".i2" 0.54;
createNode plusMinusAverage -n "StoneDraftedMarginAshlarRedBed";
	rename -uid "03AE4799-774E-E35C-8099-1FA63FCCAEFD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarRedBed0";
	rename -uid "BB1C6A0F-2C41-7251-9926-74836EC3064F";
	setAttr ".i2" 0.45;
createNode multDL -n "StoneDraftedMarginAshlarRedBed1";
	rename -uid "DCB4E289-D44B-2C53-15FF-869509E57505";
	setAttr ".i2" 0.29;
createNode multDL -n "StoneDraftedMarginAshlarRedBed2";
	rename -uid "67FAC5C7-0247-3F6C-0C16-7DAE9A5FA27F";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneDraftedMarginAshlarRedBed3";
	rename -uid "A8155851-2F41-DD9E-2021-7E8907399AF0";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneDraftedMarginAshlarDressing";
	rename -uid "AA5892EE-B548-091D-23B3-BBA99D3390E7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarDressing0";
	rename -uid "0FB4F0D7-3E4D-0615-6EC9-79A5939DD671";
	setAttr ".i2" 0.63;
createNode multDL -n "StoneDraftedMarginAshlarDressing1";
	rename -uid "2F3C6EDE-4341-21A6-A9D5-83B517CCE737";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneDraftedMarginAshlarDressing2";
	rename -uid "F68BD587-C047-D530-A670-D4A08975EACC";
	setAttr ".i2" 0.16;
createNode noise -n "StoneDraftedMarginAshlarCrystallite";
	rename -uid "BE87DCA7-A249-90DF-F0F1-08870076B1C1";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneDraftedMarginAshlarCrystalliteScale";
	rename -uid "C4296FA0-144E-F371-F0C2-C8B6B217BC62";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.88270569 0.10456848 ;
createNode noise -n "StoneDraftedMarginAshlarDress";
	rename -uid "E03762B9-C344-8E36-BD4A-CFB7025BC2FA";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 112;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneDraftedMarginAshlarDressScale";
	rename -uid "FBB3AE02-E24B-A125-17AA-3FA792243579";
	setAttr ".re" -type "float2" 1 4 ;
	setAttr ".of" -type "float2" 0.095565796 0.61453247 ;
createNode blendColors -n "StoneDraftedMarginAshlarExposure";
	rename -uid "21B54689-EC46-5FD1-65F6-15BA0AFCE903";
createNode plusMinusAverage -n "StoneDraftedMarginAshlarBody";
	rename -uid "AFE7E591-1740-AAE4-2504-90A3E1FE2DEE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarBody0";
	rename -uid "F2B55553-334C-C6B1-FB2C-CFAE45011BC8";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneDraftedMarginAshlarBody1";
	rename -uid "235D7994-644A-9369-150B-3291B4A1801C";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneDraftedMarginAshlarBody2";
	rename -uid "353BD56D-6B42-DFEF-0506-3EA111FE3E0F";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneDraftedMarginAshlarRelief";
	rename -uid "1DD31D57-AD4C-59A0-1400-9FA841EDBF67";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarRelief0";
	rename -uid "931E77E3-774B-1F85-1067-B0A8A84A3B74";
	setAttr ".i2" 0.96841791044776115;
createNode multDL -n "StoneDraftedMarginAshlarRelief1";
	rename -uid "79B6F1A6-D649-32B0-AA20-4188880BC811";
	setAttr ".i2" 0.031582089552238804;
createNode plusMinusAverage -n "StoneDraftedMarginAshlarContact";
	rename -uid "4B259B86-1949-525D-0EED-8DB09A222CCF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneDraftedMarginAshlarContact0";
	rename -uid "DBB071DD-9449-D61D-CF38-A3AB358CC295";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneDraftedMarginAshlarContact1";
	rename -uid "5B8DC674-E347-D34D-D6FF-EBAE5E23CB9F";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneDraftedMarginAshlarContact2";
	rename -uid "B0EDC2A6-E341-3FC0-19C0-A8A09C3065C3";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneDraftedMarginAshlarContact3";
	rename -uid "5600F42F-204B-93CE-5047-50A495324444";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneDraftedMarginAshlarScatterRange";
	rename -uid "D121C50F-A143-212C-54FC-8CAC9B22ADFC";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneDraftedMarginAshlarScatter";
	rename -uid "4D74A60F-1446-08C1-7D55-569DA3ED132E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.67180002 0.67180002 0.67180002 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.44 0.44 0.44 ;
createNode clamp -n "StoneDraftedMarginAshlarLinearRange";
	rename -uid "7A6EAFF0-E148-144C-4F28-25BDFBA0878D";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneDraftedMarginAshlarPigment";
	rename -uid "6B25CB8E-A043-D116-FFE6-43914241239B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.061246052 0.048171826 0.038204372 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.24620132 0.17788842 0.11953843 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.46778381 0.3662526 0.25015828 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.59720176 0.45641103 ;
createNode bump2d -n "StoneDraftedMarginAshlarStrike";
	rename -uid "8821F573-DC49-5B75-447B-C7BC3C20C615";
	setAttr ".bd" 0.67000001668930054;
createNode aiStandardSurface -n "StoneDraftedMarginAshlar";
	rename -uid "FD993EEF-0346-064F-0A84-E4A315BF46DD";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 49 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 28 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 6.7 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 23 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 4.2 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.46 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.44 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.82 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Grey freestone with dressed border\", \"family\": \"Quarry\", \"finish\": \"tooled\", \"key\": \"DraftedMarginAshlar\", \"method\": \"margin\", \"name\": \"Drafted margin ashlar\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"463e37 887561 b6a389 d8cbb4\", \"profile\": {\"heightCm\": 28.0, \"inclusionMm\": 4.2, \"reliefMm\": 6.7, \"roughMax\": 0.82, \"roughMin\": 0.44, \"spacingMm\": 23.0, \"toothMm\": 0.46, \"widthCm\": 49.0}, \"source\": \"\", \"structure\": \"Fine parallel edge tooling surrounding a picked central boss\", \"substrate\": \"mineral\", \"technique\": \"Sink a drafted margin before punching the face\", \"trade\": \"Quarries and masons\", \"uid\": \"69edc0c9-9df4-5203-84ff-1c85c67aeb8b\", \"variant\": \"margin/tooled\"}";
createNode shadingEngine -n "StoneDraftedMarginAshlarSG";
	rename -uid "BF6DDE37-1D47-3AC2-6C82-D5A00DD06C0B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "55D4D94B-8549-6A49-CF17-E69DC85CEB87";
createNode multiplyDivide -n "StoneDraftedMarginAshlarReading";
	rename -uid "798EE129-B843-690D-0AC5-AD81663ECC52";
	setAttr ".i1" -type "float3" 0.20609826 0.70362121 1 ;
createNode polyPlane -n "polyPlane22";
	rename -uid "3351C518-924E-DAAA-498C-0B9877F1FC3E";
	setAttr ".w" 49;
	setAttr ".h" 28;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneChannelledBasementBlockSediment";
	rename -uid "BC790A45-5540-D53C-BB61-A4AF41F6F571";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChannelledBasementBlockSedimentScale";
	rename -uid "A3B9D7C7-7642-34A8-46D9-2AB8773E45F2";
	setAttr ".of" -type "float2" 0.59771729 0.95025635 ;
createNode noise -n "StoneChannelledBasementBlockGroundmass";
	rename -uid "1A015B1A-C440-D288-3A65-0A85B9671C76";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChannelledBasementBlockGroundmassScale";
	rename -uid "9F77A9D6-D045-6E95-C1D7-EDBA472C9B46";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.45411682 0.78570557 ;
createNode ramp -n "StoneChannelledBasementBlockChisel";
	rename -uid "49F618D5-1345-0EC0-4A28-07B17A24C388";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.079300001263618469;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.12999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.24699999392032623;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.75300002098083496;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.87000000476837158;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.92070001363754272;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneChannelledBasementBlockChiselScale";
	rename -uid "7CE8DA33-474D-B59D-F12D-F5BAD1AAA0D0";
	setAttr ".re" -type "float2" 1 119 ;
createNode multDL -n "StoneChannelledBasementBlockChiselSwell";
	rename -uid "BA550FC1-A94F-C5FA-4C91-C49AC599FA95";
	setAttr ".i2" 0.08;
createNode noise -n "StoneChannelledBasementBlockPoint";
	rename -uid "64044A80-E445-AC8C-29FE-13A308407FDB";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 59;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChannelledBasementBlockPointScale";
	rename -uid "D1337DAE-D54C-37D6-80DD-30B0FC61051B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 2 ;
	setAttr ".of" -type "float2" 0.46435547 0.53092957 ;
createNode ramp -n "StoneChannelledBasementBlockDraft";
	rename -uid "557CA647-D246-5A78-BBE2-38B9C882E2C6";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.89800000190734863;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.93999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 0.97780001163482666;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StoneChannelledBasementBlockDraftScale";
	rename -uid "FD31DBA0-C345-D527-1D73-77A41A683A73";
createNode blendColors -n "StoneChannelledBasementBlockOffset";
	rename -uid "E695945E-8E4C-AAC0-2F9A-65849F2EE19A";
createNode plusMinusAverage -n "StoneChannelledBasementBlockChannel";
	rename -uid "4AE5A6B4-C547-106B-F408-7AB7BC864099";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChannelledBasementBlockChannel0";
	rename -uid "CBAB12E7-9341-D002-F6E7-F1B7A6FB0F64";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneChannelledBasementBlockChannel1";
	rename -uid "CB282836-8844-6BA4-CC15-FFBCA3F7ECCC";
	setAttr ".i2" 0.79;
createNode plusMinusAverage -n "StoneChannelledBasementBlockRedBed";
	rename -uid "133DE84A-8A46-38E4-6919-13AE285EDB97";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChannelledBasementBlockRedBed0";
	rename -uid "1E10B8B4-364F-498B-3E3D-3F9711F374CB";
	setAttr ".i2" 0.45;
createNode multDL -n "StoneChannelledBasementBlockRedBed1";
	rename -uid "7A801F85-4242-03C9-D38B-72817B237692";
	setAttr ".i2" 0.29;
createNode multDL -n "StoneChannelledBasementBlockRedBed2";
	rename -uid "94FDC24C-6449-6934-C93D-D5BB734AF343";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChannelledBasementBlockRedBed3";
	rename -uid "1304B660-C241-B3F5-E0CE-6499FB0F512D";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneChannelledBasementBlockDressing";
	rename -uid "A8850452-4C40-D2B6-FA3D-6C83B72D1EC0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChannelledBasementBlockDressing0";
	rename -uid "3D1AE1B0-2041-BEB7-D31A-5BA7997E267F";
	setAttr ".i2" 0.63;
createNode multDL -n "StoneChannelledBasementBlockDressing1";
	rename -uid "E3BF94F1-3A4B-7DA7-0F1B-5EBE1D33169D";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneChannelledBasementBlockDressing2";
	rename -uid "D3BAB7C1-CC4C-22E5-DF5C-6E88EBA86220";
	setAttr ".i2" 0.16;
createNode noise -n "StoneChannelledBasementBlockCrystallite";
	rename -uid "594B5031-F345-EE7F-5672-0584C9A02E3A";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneChannelledBasementBlockCrystalliteScale";
	rename -uid "54DFD353-5248-4C7B-D615-BB86C4AAAF6E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 12 6 ;
	setAttr ".of" -type "float2" 0.49183655 0.27046204 ;
createNode noise -n "StoneChannelledBasementBlockDress";
	rename -uid "015AE68D-0844-B1C1-F24C-CB88800A9EE0";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneChannelledBasementBlockDressScale";
	rename -uid "C458863A-0E4A-81C1-5923-84B8472B9B02";
	setAttr ".re" -type "float2" 4 4 ;
	setAttr ".of" -type "float2" 0.78215027 0.84732056 ;
createNode blendColors -n "StoneChannelledBasementBlockExposure";
	rename -uid "131AE4D9-D044-212D-145C-BA86C4555F71";
createNode plusMinusAverage -n "StoneChannelledBasementBlockBody";
	rename -uid "336F9D34-2146-1C61-3615-729D5167D9BB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneChannelledBasementBlockBody0";
	rename -uid "32FF48E0-CA41-8ED9-4523-3AAAB7CF37BA";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneChannelledBasementBlockBody1";
	rename -uid "736F5DE3-054D-E536-8013-0CB3ACA74EEB";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneChannelledBasementBlockBody2";
	rename -uid "D23A90B9-DE42-E376-F6CB-A686396B98AA";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneChannelledBasementBlockRelief";
	rename -uid "51A4A9A8-FC44-29D3-4C82-8D86CE810F0C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneChannelledBasementBlockRelief0";
	rename -uid "76716F42-6F43-DE03-E780-7887A988C5D5";
	setAttr ".i2" 0.975;
createNode multDL -n "StoneChannelledBasementBlockRelief1";
	rename -uid "30C3F507-924A-CC9D-C1D8-B7AC39EB459D";
	setAttr ".i2" 0.025;
createNode plusMinusAverage -n "StoneChannelledBasementBlockContact";
	rename -uid "B17132AC-C040-324F-1F8E-AF8C07B8CF6F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneChannelledBasementBlockContact0";
	rename -uid "CEB75815-9540-9FBF-5544-BC8A4782D3ED";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneChannelledBasementBlockContact1";
	rename -uid "7781266B-244D-A600-ED17-5B81BCBABE04";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneChannelledBasementBlockContact2";
	rename -uid "B98FA0EE-F345-6D62-A416-978D0459225B";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneChannelledBasementBlockContact3";
	rename -uid "520B5E9E-9D49-2C93-5F78-039294FD86B1";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneChannelledBasementBlockScatterRange";
	rename -uid "667E1F25-494B-74C1-2785-7180D4351414";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChannelledBasementBlockScatter";
	rename -uid "C2ADB730-D940-A802-E4C7-1595E74A3B49";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.653 0.653 0.653 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
createNode clamp -n "StoneChannelledBasementBlockLinearRange";
	rename -uid "D9C55972-BD46-9EA8-1534-0DBCAF7E56A8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneChannelledBasementBlockPigment";
	rename -uid "F2A7F36C-834D-DF11-972A-9EBBBBD62BCD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.049706567 0.026241222 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.27889428 0.19120169 0.11193243 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.49693298 0.37626213 0.23074006 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.7011019 0.57112485 0.38132602 ;
createNode bump2d -n "StoneChannelledBasementBlockStrike";
	rename -uid "CC934864-D941-1A9C-3249-BBAE8BA3DD6F";
	setAttr ".bd" 1.1000000238418579;
createNode aiStandardSurface -n "StoneChannelledBasementBlock";
	rename -uid "0683B933-CA41-8AB7-D140-0182A5159158";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 62 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 32 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 11 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 29 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 2.7 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.45 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.47 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.77 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Warm limestone ashlar with channelled joints\", \"family\": \"Quarry\", \"finish\": \"chamfered\", \"key\": \"ChannelledBasementBlock\", \"method\": \"rustic\", \"name\": \"Channelled basement block\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"513f2d 90795e bba584 dac7a6\", \"profile\": {\"heightCm\": 32.0, \"inclusionMm\": 2.7, \"reliefMm\": 11.0, \"roughMax\": 0.77, \"roughMin\": 0.47, \"spacingMm\": 29.0, \"toothMm\": 0.45, \"widthCm\": 62.0}, \"source\": \"\", \"structure\": \"Continuous chamfer around a smooth bedded block\", \"substrate\": \"mineral\", \"technique\": \"Chisel a broad V return to the bed\", \"trade\": \"Quarries and masons\", \"uid\": \"716c28a7-c4e0-5753-9940-9c37dfea39e2\", \"variant\": \"rustic/chamfered\"}";
createNode shadingEngine -n "StoneChannelledBasementBlockSG";
	rename -uid "DFE87A19-A941-6085-6EC1-F18746B1049A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "29B049EB-E943-9868-6484-C8BB8AAF0E6D";
createNode multiplyDivide -n "StoneChannelledBasementBlockReading";
	rename -uid "0497FAF9-7D43-1BA6-DDDB-05A687E8B37D";
	setAttr ".i1" -type "float3" 0.20562389 0.75359595 1 ;
createNode polyPlane -n "polyPlane23";
	rename -uid "711287A3-FC40-B5F1-1EBD-4BA664A32D35";
	setAttr ".w" 62;
	setAttr ".h" 32;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StoneAxedRedSandstoneSediment";
	rename -uid "91BE3854-3B44-B483-B7A7-F99A2CBB6281";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 11;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAxedRedSandstoneSedimentScale";
	rename -uid "1A56393B-AA4D-F6B2-1754-7487C740C64D";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.59104919 0.41421509 ;
createNode noise -n "StoneAxedRedSandstoneGroundmass";
	rename -uid "FF8CBFB0-3540-8890-549E-F88C7BBCACB8";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 113;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAxedRedSandstoneGroundmassScale";
	rename -uid "8F6845B2-E84F-2994-66AC-ED8D2EA22606";
	setAttr ".of" -type "float2" 0.33895874 0.23854065 ;
createNode ramp -n "StoneAxedRedSandstoneChisel";
	rename -uid "40561BA0-B44F-2AAB-6E41-A5BF06878C08";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.079300001263618469;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.12999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.24699999392032623;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.75300002098083496;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.87000000476837158;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[6].ep" 0.92070001363754272;
	setAttr ".cel[6].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StoneAxedRedSandstoneChiselScale";
	rename -uid "720A95EC-104E-84F4-7FB6-F8A5420D151C";
	setAttr ".re" -type "float2" 1 25 ;
createNode multDL -n "StoneAxedRedSandstoneChiselSwell";
	rename -uid "663F04FF-8643-81DA-44A3-53B3731DEA00";
	setAttr ".i2" 0.33;
createNode noise -n "StoneAxedRedSandstonePoint";
	rename -uid "5C10FE98-2548-469E-F11C-BE98A1A29F34";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 66;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneAxedRedSandstonePointScale";
	rename -uid "CF5B4F06-0B48-6C63-8985-078CA3561F15";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.72021484 0.0042114258 ;
createNode plusMinusAverage -n "StoneAxedRedSandstoneRedBed";
	rename -uid "8BB9C0E4-C642-4C30-C2DA-45B6715823DF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneAxedRedSandstoneRedBed0";
	rename -uid "998095D5-E845-1A0A-FE20-AE85C764B845";
	setAttr ".i2" 0.45;
createNode multDL -n "StoneAxedRedSandstoneRedBed1";
	rename -uid "3004F556-BD41-6CA5-BAA2-76B531DBCF95";
	setAttr ".i2" 0.29;
createNode multDL -n "StoneAxedRedSandstoneRedBed2";
	rename -uid "0EEA4DB1-7849-488C-98B7-5EBA4E9AF4FD";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneAxedRedSandstoneRedBed3";
	rename -uid "EC2EDD67-2F41-9D5F-0FA2-49A36C96C946";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "StoneAxedRedSandstoneDressing";
	rename -uid "E5C95C4D-6F4F-6A62-4018-5B8355F73DE7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAxedRedSandstoneDressing0";
	rename -uid "237EB085-9040-F58C-7B92-4CA95E5D5E6C";
	setAttr ".i2" 0.63;
createNode multDL -n "StoneAxedRedSandstoneDressing1";
	rename -uid "72CE22DD-D84F-A3AA-2897-828E88CB4D92";
	setAttr ".i2" 0.21;
createNode multDL -n "StoneAxedRedSandstoneDressing2";
	rename -uid "A9E06F4E-EB46-3BC3-50C8-1F96E6628C7D";
	setAttr ".i2" 0.16;
createNode noise -n "StoneAxedRedSandstoneCrystallite";
	rename -uid "F5BC50AB-0C4A-93C0-3698-5FBCFE88A5C4";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StoneAxedRedSandstoneCrystalliteScale";
	rename -uid "30DE7CD5-AF45-44DC-332B-EFA9BB4177CC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 8 6 ;
	setAttr ".of" -type "float2" 0.36828613 0.21125793 ;
createNode noise -n "StoneAxedRedSandstoneDress";
	rename -uid "18FF9859-E846-9E82-DA9B-AE9DEB163069";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StoneAxedRedSandstoneDressScale";
	rename -uid "F4A1834D-9841-A742-6F4D-B8950DA6EBDB";
	setAttr ".re" -type "float2" 1 4 ;
	setAttr ".of" -type "float2" 0.026290894 0.36750793 ;
createNode blendColors -n "StoneAxedRedSandstoneExposure";
	rename -uid "7BBCADCA-8E44-B12B-8A6F-CB92E329DD1D";
createNode plusMinusAverage -n "StoneAxedRedSandstoneBody";
	rename -uid "EE6ACFAF-CE43-216C-D648-DF9A6F6A1FA9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StoneAxedRedSandstoneBody0";
	rename -uid "2FFC9CF8-CC45-7A8E-84F9-E7A78B358A6A";
	setAttr ".i2" 0.87;
createNode multDL -n "StoneAxedRedSandstoneBody1";
	rename -uid "DF7280EA-F543-1A44-2CC8-838B1B9C1415";
	setAttr ".i2" 0.085;
createNode multDL -n "StoneAxedRedSandstoneBody2";
	rename -uid "00302886-1345-EF88-B611-18815E2E0359";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StoneAxedRedSandstoneRelief";
	rename -uid "A82B4E58-2F44-6E7A-0113-0A87B12E954E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StoneAxedRedSandstoneRelief0";
	rename -uid "C6B97A0F-1447-914B-B439-898134E767D3";
	setAttr ".i2" 0.96236363636363631;
createNode multDL -n "StoneAxedRedSandstoneRelief1";
	rename -uid "BC300FAF-634F-5932-9F2F-E28BB156764A";
	setAttr ".i2" 0.037636363636363641;
createNode plusMinusAverage -n "StoneAxedRedSandstoneContact";
	rename -uid "07FC0BC1-BB43-EFF4-3CB5-5AB0949F5387";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StoneAxedRedSandstoneContact0";
	rename -uid "678834DE-754A-7312-D463-968FFF99B87D";
	setAttr ".i2" 0.36;
createNode multDL -n "StoneAxedRedSandstoneContact1";
	rename -uid "2DC34A72-1C44-6EE1-6EFC-33BAEE06E425";
	setAttr ".i2" 0.31;
createNode multDL -n "StoneAxedRedSandstoneContact2";
	rename -uid "ADE56747-9E4C-2FA0-9B3A-6B8F8D9954B4";
	setAttr ".i2" 0.18;
createNode multDL -n "StoneAxedRedSandstoneContact3";
	rename -uid "98BB9C2D-4B4F-5F30-73BC-0F9A642907A9";
	setAttr ".i2" 0.15;
createNode clamp -n "StoneAxedRedSandstoneScatterRange";
	rename -uid "F2850E68-7745-1B2C-4456-749D6878180C";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAxedRedSandstoneScatter";
	rename -uid "073C1027-3543-C18F-898C-C78EFD7B1052";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.67519999 0.67519999 0.67519999 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
createNode clamp -n "StoneAxedRedSandstoneLinearRange";
	rename -uid "C42BD282-F841-B586-D852-93A7B6140F48";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StoneAxedRedSandstonePigment";
	rename -uid "F8285B11-7748-49B0-A0CD-CBBE54C9E4FD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.046665087 0.017641954 0.012983033 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.19461784 0.054480277 0.031896032 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.38642943 0.12213878 0.066625938 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.65837485 0.35640013 0.2195262 ;
createNode bump2d -n "StoneAxedRedSandstoneStrike";
	rename -uid "6FECAE2B-C847-A23E-4C27-D0BCA77370B7";
	setAttr ".bd" 0.33000001311302185;
createNode aiStandardSurface -n "StoneAxedRedSandstone";
	rename -uid "7466D540-254B-B493-3FC5-69906B3927C7";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 29 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 19 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 3.3 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 7.5 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 1.43 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.27 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.48 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.8 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Iron-rich sandstone with pale partings\", \"family\": \"Quarry\", \"finish\": \"tooled\", \"key\": \"AxedRedSandstone\", \"method\": \"axe\", \"name\": \"Axed red sandstone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"3d241e 7a4232 a76249 d4a181\", \"profile\": {\"heightCm\": 19.0, \"inclusionMm\": 1.43, \"reliefMm\": 3.3, \"roughMax\": 0.8, \"roughMin\": 0.48, \"spacingMm\": 7.5, \"toothMm\": 0.27, \"widthCm\": 29.0}, \"source\": \"\", \"structure\": \"Close hand-axe grooves offset across the sediment\", \"substrate\": \"mineral\", \"technique\": \"Dress in short axed passes\", \"trade\": \"Quarries and masons\", \"uid\": \"f9c54eb6-ae54-5334-b4d2-b6ec654db441\", \"variant\": \"axe/tooled\"}";
createNode shadingEngine -n "StoneAxedRedSandstoneSG";
	rename -uid "0B2610C3-B54D-1C4F-93A8-35AA4A9EA449";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "46191CCF-EB46-B966-5E6F-E4BA7DFAAC27";
createNode multiplyDivide -n "StoneAxedRedSandstoneReading";
	rename -uid "4157B4F2-1746-C584-0A83-959597456551";
	setAttr ".i1" -type "float3" 0.66766465 0.66767937 1 ;
createNode polyPlane -n "polyPlane24";
	rename -uid "E66AFA4E-DC48-7BAA-E139-84810CF61B34";
	setAttr ".w" 29;
	setAttr ".h" 19;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode noise -n "StonePurbeckFlagstoneSediment";
	rename -uid "B23F44BA-024B-CA19-9192-DDADCEA6156B";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckFlagstoneSedimentScale";
	rename -uid "BC40F524-684F-42B6-D058-119E685470DB";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.93641663 0.51138306 ;
createNode noise -n "StonePurbeckFlagstoneGroundmass";
	rename -uid "10E32132-8141-4626-24C3-D2BFF1F8BB38";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".fq" 61;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckFlagstoneGroundmassScale";
	rename -uid "C5998940-5D47-EB66-F9DB-0595133AC71C";
	setAttr ".of" -type "float2" 0.004196167 0.12953186 ;
createNode noise -n "StonePurbeckFlagstoneSilicate";
	rename -uid "421B5FE5-8F42-2A39-71F0-9F985AB0A490";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckFlagstoneSilicateScale";
	rename -uid "A704B911-2C4C-4809-F422-53B9D9C7A19C";
	setAttr ".re" -type "float2" 1 4 ;
	setAttr ".of" -type "float2" 0.0093688965 0.57937622 ;
createNode clamp -n "StonePurbeckFlagstoneBeddingRange";
	rename -uid "1DCEE40E-2A45-44E8-2059-8DA5B6C5448B";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckFlagstoneBedding";
	rename -uid "01D81DCD-5C43-06FD-A2AC-04BDEC79992F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.079999998211860657;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode noise -n "StonePurbeckFlagstoneClast";
	rename -uid "DCAC6668-434A-9804-9423-16A183170662";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 1;
	setAttr ".fq" 14;
	setAttr ".d" 0.43999999761581421;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePurbeckFlagstoneClastScale";
	rename -uid "35C212F6-6543-3ACC-E451-4C8BD66771E1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.25978088 0.17776489 ;
createNode plusMinusAverage -n "StonePurbeckFlagstoneRustBed";
	rename -uid "1D64CA09-134B-F141-41D8-1584346A6690";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePurbeckFlagstoneRustBed0";
	rename -uid "3E012AA7-FA4F-A5E2-1CFB-D7AEE0214DA1";
	setAttr ".i2" 0.35;
createNode multDL -n "StonePurbeckFlagstoneRustBed1";
	rename -uid "A0CC5CA5-F74F-D0D7-F0AF-2996B91D6FF7";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePurbeckFlagstoneRustBed2";
	rename -uid "412060B0-0043-06F1-A0D8-728C102AC0F2";
	setAttr ".i2" 0.23;
createNode multDL -n "StonePurbeckFlagstoneRustBed3";
	rename -uid "E1F14906-3443-7EB5-42C5-39A5AA2E030E";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "StonePurbeckFlagstoneSplitFace";
	rename -uid "B5393F16-5748-0052-62D4-62A69EFD1D79";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePurbeckFlagstoneSplitFace0";
	rename -uid "03816517-D947-F732-320B-5AA7C3D45F0D";
	setAttr ".i2" 0.53999999999999992;
createNode multDL -n "StonePurbeckFlagstoneSplitFace1";
	rename -uid "17DDAEE2-C54D-4600-57E6-A1A65EBDB0F5";
	setAttr ".i2" 0.16;
createNode multDL -n "StonePurbeckFlagstoneSplitFace2";
	rename -uid "4A9ED48F-864F-7185-C98C-1CA346495DF0";
	setAttr ".i2" 0.3;
createNode noise -n "StonePurbeckFlagstoneCrystallite";
	rename -uid "074D280B-9541-CBE1-123E-A493ABD50DD2";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".d" 0.82999998331069946;
	setAttr ".sp" 0.2800000011920929;
	setAttr ".sr" 0.57999998331069946;
	setAttr ".rn" 0.9100000262260437;
	setAttr ".fof" 1;
createNode place2dTexture -n "StonePurbeckFlagstoneCrystalliteScale";
	rename -uid "A9D15092-9C46-2396-DDF5-30BA6724B1FC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 8 ;
	setAttr ".of" -type "float2" 0.2510376 0.75268555 ;
createNode noise -n "StonePurbeckFlagstoneDress";
	rename -uid "07809E07-FA41-06CB-FC60-559179D70297";
	setAttr ".ra" 0.4699999988079071;
	setAttr ".dm" 2;
	setAttr ".fq" 113;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "StonePurbeckFlagstoneDressScale";
	rename -uid "1C1E5218-4E48-9514-CC79-8581D80F7D1B";
	setAttr ".re" -type "float2" 4 5 ;
	setAttr ".of" -type "float2" 0.51272583 0.71107483 ;
createNode blendColors -n "StonePurbeckFlagstoneExposure";
	rename -uid "7A9F2585-6645-1986-92B2-E49AC3B5DACD";
createNode plusMinusAverage -n "StonePurbeckFlagstoneBody";
	rename -uid "91C17E0D-474C-2739-2D41-20B53290ECE2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StonePurbeckFlagstoneBody0";
	rename -uid "3A7DF7D9-4D40-79A4-F99E-5EA39D0FE56C";
	setAttr ".i2" 0.87;
createNode multDL -n "StonePurbeckFlagstoneBody1";
	rename -uid "2C5E747C-2945-5738-1426-1291D59F01FA";
	setAttr ".i2" 0.085;
createNode multDL -n "StonePurbeckFlagstoneBody2";
	rename -uid "6B685C5A-3F48-74DB-D1CF-5BB3F99CBBF9";
	setAttr ".i2" 0.045;
createNode plusMinusAverage -n "StonePurbeckFlagstoneRelief";
	rename -uid "B4785EB1-6645-C620-A342-15A4461CB1F3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StonePurbeckFlagstoneRelief0";
	rename -uid "3B0F65E6-4E45-2715-3F48-D0BF572F95AA";
	setAttr ".i2" 0.95509523809523811;
createNode multDL -n "StonePurbeckFlagstoneRelief1";
	rename -uid "9FAC28DE-BA43-AE2D-2FE1-0CA4C9B17FDA";
	setAttr ".i2" 0.044904761904761899;
createNode plusMinusAverage -n "StonePurbeckFlagstoneContact";
	rename -uid "BEF63595-1441-DDA8-DB7C-B1A2DAC4F7EF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StonePurbeckFlagstoneContact0";
	rename -uid "0E1FCFD7-374D-2B1C-C93F-04933E2BC131";
	setAttr ".i2" 0.36;
createNode multDL -n "StonePurbeckFlagstoneContact1";
	rename -uid "AA807098-914F-0D1E-3A42-20974427C7C4";
	setAttr ".i2" 0.31;
createNode multDL -n "StonePurbeckFlagstoneContact2";
	rename -uid "46CA4327-C44D-7D37-3651-39A3F6207ECC";
	setAttr ".i2" 0.18;
createNode multDL -n "StonePurbeckFlagstoneContact3";
	rename -uid "7F02D2CE-9040-E242-F423-ED825416E9A2";
	setAttr ".i2" 0.15;
createNode clamp -n "StonePurbeckFlagstoneScatterRange";
	rename -uid "B6CBE044-C34F-8F71-3536-0485E47439E8";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckFlagstoneScatter";
	rename -uid "DD14F70E-2F4D-F6AE-876A-F4A1074FAFFC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.63080001 0.63080001 0.63080001 ;
	setAttr ".cel[2].ep" 0.79000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
createNode clamp -n "StonePurbeckFlagstoneLinearRange";
	rename -uid "57937FF5-9E49-F820-6A38-B6A88600D9A9";
	setAttr ".mn" -type "float3" 9.9999997e-05 0 0 ;
	setAttr ".mx" -type "float3" 0.99989998 0 0 ;
createNode ramp -n "StonePurbeckFlagstonePigment";
	rename -uid "8CB674C1-594D-EB89-986E-B89900E72717";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.048000000417232513;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.064803265 0.046665087 ;
	setAttr ".cel[1].ep" 0.28200000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.18782078 0.14995979 0.10702311 ;
	setAttr ".cel[2].ep" 0.53100001811981201;
	setAttr ".cel[2].ec" -type "float3" 0.39157248 0.31854677 0.2158605 ;
	setAttr ".cel[3].ep" 0.81000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.64447969 0.51491767 0.32314321 ;
createNode bump2d -n "StonePurbeckFlagstoneStrike";
	rename -uid "24BF7A9E-234A-0B6F-49B2-1FB168BD0887";
	setAttr ".bd" 0.41999998688697815;
createNode aiStandardSurface -n "StonePurbeckFlagstone";
	rename -uid "7173D7EC-EC41-EECD-AFEA-41A5E8DC1FF1";
	addAttr -ci true -sn "widthCm" -ln "widthCm" -dv 47 -min 0 -at "double";
	addAttr -ci true -sn "heightCm" -ln "heightCm" -dv 34 -min 0 -at "double";
	addAttr -ci true -sn "reliefMm" -ln "reliefMm" -dv 4.2 -min 0 -at "double";
	addAttr -ci true -sn "spacingMm" -ln "spacingMm" -dv 53 -min 0 -at "double";
	addAttr -ci true -sn "inclusionMm" -ln "inclusionMm" -dv 5.6 -min 0 -at "double";
	addAttr -ci true -sn "toothMm" -ln "toothMm" -dv 0.41 -min 0 -at "double";
	addAttr -ci true -sn "roughMin" -ln "roughMin" -dv 0.46 -min 0 -at "double";
	addAttr -ci true -sn "roughMax" -ln "roughMax" -dv 0.74 -min 0 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".maker" -type "string" "{\"calibration\": \"Authored dimensions and responses, no measured BRDF\", \"composition\": \"Shelly fissile paving limestone\", \"family\": \"Quarry\", \"finish\": \"riven\", \"key\": \"PurbeckFlagstone\", \"method\": \"flag\", \"name\": \"Purbeck flagstone\", \"orientation\": \"natural bed, U along strike\", \"palette\": \"51483d 786c5c a89980 d2be9a\", \"profile\": {\"heightCm\": 34.0, \"inclusionMm\": 5.6, \"reliefMm\": 4.2, \"roughMax\": 0.74, \"roughMin\": 0.46, \"spacingMm\": 53.0, \"toothMm\": 0.41, \"widthCm\": 47.0}, \"source\": \"\", \"structure\": \"Elongated shell debris and broad flat sediment shelves\", \"substrate\": \"mineral\", \"technique\": \"Split bedding to paving thickness\", \"trade\": \"Quarries and masons\", \"uid\": \"fea04fe7-1c1f-56d6-8cb7-caadcea306bb\", \"variant\": \"flag/riven\"}";
createNode shadingEngine -n "StonePurbeckFlagstoneSG";
	rename -uid "32BCB071-184E-4ED8-E808-9A8898C065B6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "BC0FA63C-7149-B2D3-D55C-52B5E6911A16";
createNode multiplyDivide -n "StonePurbeckFlagstoneReading";
	rename -uid "65246C74-8D45-83A7-F526-F8AA9E17DF45";
	setAttr ".i1" -type "float3" 0.34236228 0.70031619 1 ;
createNode polyPlane -n "polyPlane25";
	rename -uid "F253D327-D940-B95E-7555-11AD2B6864F3";
	setAttr ".w" 47;
	setAttr ".h" 34;
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "59D553BE-C140-CCB9-49A8-8081804FBAF1";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "9104AAAC-6940-7CAC-1463-06BCD9782127";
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
	setAttr -s 27 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 31 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 875 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 229 ".tx";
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
connectAttr "polyPlane1.out" "StonePortlandRoachBenchShape.i";
connectAttr "polyPlane2.out" "StoneWelshPurpleSlateBenchShape.i";
connectAttr "polyPlane3.out" "StonePortlandBaseBedBenchShape.i";
connectAttr "polyPlane4.out" "StoneBathFreestoneBenchShape.i";
connectAttr "polyPlane5.out" "StonePurbeckLimestoneBenchShape.i";
connectAttr "polyPlane6.out" "StoneCaenStoneBenchShape.i";
connectAttr "polyPlane7.out" "StoneClipshamLimestoneBenchShape.i";
connectAttr "polyPlane8.out" "StoneCarraraMarbleBenchShape.i";
connectAttr "polyPlane9.out" "StoneKilkennyBlackLimestoneBenchShape.i";
connectAttr "polyPlane10.out" "StoneSerpentineBenchShape.i";
connectAttr "polyPlane11.out" "StoneAberdeenGraniteBenchShape.i";
connectAttr "polyPlane12.out" "StoneSandstoneGrindstoneBenchShape.i";
connectAttr "polyPlane13.out" "StoneAlabasterBenchShape.i";
connectAttr "polyPlane14.out" "StoneYorkshireGritstoneBenchShape.i";
connectAttr "polyPlane15.out" "StoneMillstoneGritBenchShape.i";
connectAttr "polyPlane16.out" "StonePumiceBenchShape.i";
connectAttr "polyPlane17.out" "StoneChalkBenchShape.i";
connectAttr "polyPlane18.out" "StoneShingleBenchShape.i";
connectAttr "polyPlane19.out" "StoneBallastBenchShape.i";
connectAttr "polyPlane20.out" "StoneCrushedLimestoneBenchShape.i";
connectAttr "polyPlane21.out" "StoneKnappedFlintPanelBenchShape.i";
connectAttr "polyPlane22.out" "StoneDraftedMarginAshlarBenchShape.i";
connectAttr "polyPlane23.out" "StoneChannelledBasementBlockBenchShape.i";
connectAttr "polyPlane24.out" "StoneAxedRedSandstoneBenchShape.i";
connectAttr "polyPlane25.out" "StonePurbeckFlagstoneBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePortlandRoachSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneWelshPurpleSlateSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePortlandBaseBedSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneBathFreestoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePurbeckLimestoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneCaenStoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneClipshamLimestoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneCarraraMarbleSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneKilkennyBlackLimestoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneSerpentineSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneAberdeenGraniteSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneSandstoneGrindstoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneAlabasterSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneYorkshireGritstoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneMillstoneGritSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePumiceSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneChalkSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneShingleSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneBallastSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneCrushedLimestoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneKnappedFlintPanelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneDraftedMarginAshlarSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneChannelledBasementBlockSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StoneAxedRedSandstoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StonePurbeckFlagstoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePortlandRoachSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneWelshPurpleSlateSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePortlandBaseBedSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneBathFreestoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePurbeckLimestoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneCaenStoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneClipshamLimestoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneCarraraMarbleSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneKilkennyBlackLimestoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneSerpentineSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneAberdeenGraniteSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneSandstoneGrindstoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneAlabasterSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneYorkshireGritstoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneMillstoneGritSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePumiceSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneChalkSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneShingleSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneBallastSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneCrushedLimestoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneKnappedFlintPanelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneDraftedMarginAshlarSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneChannelledBasementBlockSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StoneAxedRedSandstoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StonePurbeckFlagstoneSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "StonePortlandRoachSedimentScale.o" "StonePortlandRoachSediment.uv";
connectAttr "StonePortlandRoachSedimentScale.ofs" "StonePortlandRoachSediment.fs"
		;
connectAttr "StonePortlandRoachGroundmassScale.o" "StonePortlandRoachGroundmass.uv"
		;
connectAttr "StonePortlandRoachGroundmassScale.ofs" "StonePortlandRoachGroundmass.fs"
		;
connectAttr "StonePortlandRoachShellCastScale.o" "StonePortlandRoachShellCast.uv"
		;
connectAttr "StonePortlandRoachShellCastScale.ofs" "StonePortlandRoachShellCast.fs"
		;
connectAttr "StonePortlandRoachShellCast.ocr" "StonePortlandRoachGastropodRange.ipr"
		;
connectAttr "StonePortlandRoachGastropodRange.opr" "StonePortlandRoachGastropod.v"
		;
connectAttr "StonePortlandRoachShellCast.ocr" "StonePortlandRoachLipRange.ipr";
connectAttr "StonePortlandRoachLipRange.opr" "StonePortlandRoachLip.v";
connectAttr "StonePortlandRoachOoidsScale.o" "StonePortlandRoachOoids.uv";
connectAttr "StonePortlandRoachOoidsScale.ofs" "StonePortlandRoachOoids.fs";
connectAttr "StonePortlandRoachCream0.o" "StonePortlandRoachCream.i1[0]";
connectAttr "StonePortlandRoachCream1.o" "StonePortlandRoachCream.i1[1]";
connectAttr "StonePortlandRoachCream2.o" "StonePortlandRoachCream.i1[2]";
connectAttr "StonePortlandRoachCream3.o" "StonePortlandRoachCream.i1[3]";
connectAttr "StonePortlandRoachSediment.ocr" "StonePortlandRoachCream0.i1";
connectAttr "StonePortlandRoachGroundmass.ocr" "StonePortlandRoachCream1.i1";
connectAttr "StonePortlandRoachGastropod.ocr" "StonePortlandRoachCream2.i1";
connectAttr "StonePortlandRoachLip.ocr" "StonePortlandRoachCream3.i1";
connectAttr "StonePortlandRoachMould0.o" "StonePortlandRoachMould.i1[0]";
connectAttr "StonePortlandRoachMould1.o" "StonePortlandRoachMould.i1[1]";
connectAttr "StonePortlandRoachMould2.o" "StonePortlandRoachMould.i1[2]";
connectAttr "StonePortlandRoachMould3.o" "StonePortlandRoachMould.i1[3]";
connectAttr "StonePortlandRoachGastropod.ocr" "StonePortlandRoachMould0.i1";
connectAttr "StonePortlandRoachLip.ocr" "StonePortlandRoachMould1.i1";
connectAttr "StonePortlandRoachOoids.ocr" "StonePortlandRoachMould2.i1";
connectAttr "StonePortlandRoachGroundmass.ocr" "StonePortlandRoachMould3.i1";
connectAttr "StonePortlandRoachCrystalliteScale.o" "StonePortlandRoachCrystallite.uv"
		;
connectAttr "StonePortlandRoachCrystalliteScale.ofs" "StonePortlandRoachCrystallite.fs"
		;
connectAttr "StonePortlandRoachDressScale.o" "StonePortlandRoachDress.uv";
connectAttr "StonePortlandRoachDressScale.ofs" "StonePortlandRoachDress.fs";
connectAttr "StonePortlandRoachDress.ocr" "StonePortlandRoachExposure.c1r";
connectAttr "StonePortlandRoachCrystallite.ocr" "StonePortlandRoachExposure.c2r"
		;
connectAttr "StonePortlandRoachOoids.ocr" "StonePortlandRoachExposure.b";
connectAttr "StonePortlandRoachBody0.o" "StonePortlandRoachBody.i1[0]";
connectAttr "StonePortlandRoachBody1.o" "StonePortlandRoachBody.i1[1]";
connectAttr "StonePortlandRoachBody2.o" "StonePortlandRoachBody.i1[2]";
connectAttr "StonePortlandRoachCream.o1" "StonePortlandRoachBody0.i1";
connectAttr "StonePortlandRoachExposure.opr" "StonePortlandRoachBody1.i1";
connectAttr "StonePortlandRoachDress.ocr" "StonePortlandRoachBody2.i1";
connectAttr "StonePortlandRoachRelief0.o" "StonePortlandRoachRelief.i1[0]";
connectAttr "StonePortlandRoachRelief1.o" "StonePortlandRoachRelief.i1[1]";
connectAttr "StonePortlandRoachMould.o1" "StonePortlandRoachRelief0.i1";
connectAttr "StonePortlandRoachExposure.opr" "StonePortlandRoachRelief1.i1";
connectAttr "StonePortlandRoachContact0.o" "StonePortlandRoachContact.i1[0]";
connectAttr "StonePortlandRoachContact1.o" "StonePortlandRoachContact.i1[1]";
connectAttr "StonePortlandRoachContact2.o" "StonePortlandRoachContact.i1[2]";
connectAttr "StonePortlandRoachContact3.o" "StonePortlandRoachContact.i1[3]";
connectAttr "StonePortlandRoachOoids.ocr" "StonePortlandRoachContact0.i1";
connectAttr "StonePortlandRoachMould.o1" "StonePortlandRoachContact1.i1";
connectAttr "StonePortlandRoachCrystallite.ocr" "StonePortlandRoachContact2.i1";
connectAttr "StonePortlandRoachDress.ocr" "StonePortlandRoachContact3.i1";
connectAttr "StonePortlandRoachContact.o1" "StonePortlandRoachScatterRange.ipr";
connectAttr "StonePortlandRoachScatterRange.opr" "StonePortlandRoachScatter.v";
connectAttr "StonePortlandRoachBody.o1" "StonePortlandRoachLinearRange.ipr";
connectAttr "StonePortlandRoachLinearRange.opr" "StonePortlandRoachPigment.v";
connectAttr "StonePortlandRoachRelief.o1" "StonePortlandRoachStrike.bv";
connectAttr "StonePortlandRoachPigment.oc" "StonePortlandRoach.base_color";
connectAttr "StonePortlandRoachScatter.ocr" "StonePortlandRoach.specular_roughness"
		;
connectAttr "StonePortlandRoachStrike.o" "StonePortlandRoach.n";
connectAttr "StonePortlandRoach.out" "StonePortlandRoachSG.ss";
connectAttr "StonePortlandRoachBenchShape.iog" "StonePortlandRoachSG.dsm" -na;
connectAttr "StonePortlandRoachSG.msg" "materialInfo1.sg";
connectAttr "StonePortlandRoachRelief.o1" "StonePortlandRoachReading.i1x";
connectAttr "StonePortlandRoachScatter.ocr" "StonePortlandRoachReading.i1y";
connectAttr "StoneWelshPurpleSlateSedimentScale.o" "StoneWelshPurpleSlateSediment.uv"
		;
connectAttr "StoneWelshPurpleSlateSedimentScale.ofs" "StoneWelshPurpleSlateSediment.fs"
		;
connectAttr "StoneWelshPurpleSlateGroundmassScale.o" "StoneWelshPurpleSlateGroundmass.uv"
		;
connectAttr "StoneWelshPurpleSlateGroundmassScale.ofs" "StoneWelshPurpleSlateGroundmass.fs"
		;
connectAttr "StoneWelshPurpleSlateSplitScale.o" "StoneWelshPurpleSlateSplit.uv";
connectAttr "StoneWelshPurpleSlateSplitScale.ofs" "StoneWelshPurpleSlateSplit.fs"
		;
connectAttr "StoneWelshPurpleSlateSplitSwell.o" "StoneWelshPurpleSlateSplitScale.ofv"
		;
connectAttr "StoneWelshPurpleSlateSediment.ocr" "StoneWelshPurpleSlateSplitSwell.i1"
		;
connectAttr "StoneWelshPurpleSlateLaminaScale.o" "StoneWelshPurpleSlateLamina.uv"
		;
connectAttr "StoneWelshPurpleSlateLaminaScale.ofs" "StoneWelshPurpleSlateLamina.fs"
		;
connectAttr "StoneWelshPurpleSlateFlakesScale.o" "StoneWelshPurpleSlateFlakes.uv"
		;
connectAttr "StoneWelshPurpleSlateFlakesScale.ofs" "StoneWelshPurpleSlateFlakes.fs"
		;
connectAttr "StoneWelshPurpleSlatePurple0.o" "StoneWelshPurpleSlatePurple.i1[0]"
		;
connectAttr "StoneWelshPurpleSlatePurple1.o" "StoneWelshPurpleSlatePurple.i1[1]"
		;
connectAttr "StoneWelshPurpleSlatePurple2.o" "StoneWelshPurpleSlatePurple.i1[2]"
		;
connectAttr "StoneWelshPurpleSlatePurple3.o" "StoneWelshPurpleSlatePurple.i1[3]"
		;
connectAttr "StoneWelshPurpleSlateSediment.ocr" "StoneWelshPurpleSlatePurple0.i1"
		;
connectAttr "StoneWelshPurpleSlateFlakes.ocr" "StoneWelshPurpleSlatePurple1.i1";
connectAttr "StoneWelshPurpleSlateGroundmass.ocr" "StoneWelshPurpleSlatePurple2.i1"
		;
connectAttr "StoneWelshPurpleSlateSplit.ocr" "StoneWelshPurpleSlatePurple3.i1";
connectAttr "StoneWelshPurpleSlateShale0.o" "StoneWelshPurpleSlateShale.i1[0]";
connectAttr "StoneWelshPurpleSlateShale1.o" "StoneWelshPurpleSlateShale.i1[1]";
connectAttr "StoneWelshPurpleSlateShale2.o" "StoneWelshPurpleSlateShale.i1[2]";
connectAttr "StoneWelshPurpleSlateSplit.ocr" "StoneWelshPurpleSlateShale0.i1";
connectAttr "StoneWelshPurpleSlateLamina.ocr" "StoneWelshPurpleSlateShale1.i1";
connectAttr "StoneWelshPurpleSlateFlakes.ocr" "StoneWelshPurpleSlateShale2.i1";
connectAttr "StoneWelshPurpleSlateCrystalliteScale.o" "StoneWelshPurpleSlateCrystallite.uv"
		;
connectAttr "StoneWelshPurpleSlateCrystalliteScale.ofs" "StoneWelshPurpleSlateCrystallite.fs"
		;
connectAttr "StoneWelshPurpleSlateDressScale.o" "StoneWelshPurpleSlateDress.uv";
connectAttr "StoneWelshPurpleSlateDressScale.ofs" "StoneWelshPurpleSlateDress.fs"
		;
connectAttr "StoneWelshPurpleSlateDress.ocr" "StoneWelshPurpleSlateExposure.c1r"
		;
connectAttr "StoneWelshPurpleSlateCrystallite.ocr" "StoneWelshPurpleSlateExposure.c2r"
		;
connectAttr "StoneWelshPurpleSlateLamina.ocr" "StoneWelshPurpleSlateExposure.b";
connectAttr "StoneWelshPurpleSlateBody0.o" "StoneWelshPurpleSlateBody.i1[0]";
connectAttr "StoneWelshPurpleSlateBody1.o" "StoneWelshPurpleSlateBody.i1[1]";
connectAttr "StoneWelshPurpleSlateBody2.o" "StoneWelshPurpleSlateBody.i1[2]";
connectAttr "StoneWelshPurpleSlatePurple.o1" "StoneWelshPurpleSlateBody0.i1";
connectAttr "StoneWelshPurpleSlateExposure.opr" "StoneWelshPurpleSlateBody1.i1";
connectAttr "StoneWelshPurpleSlateDress.ocr" "StoneWelshPurpleSlateBody2.i1";
connectAttr "StoneWelshPurpleSlateRelief0.o" "StoneWelshPurpleSlateRelief.i1[0]"
		;
connectAttr "StoneWelshPurpleSlateRelief1.o" "StoneWelshPurpleSlateRelief.i1[1]"
		;
connectAttr "StoneWelshPurpleSlateShale.o1" "StoneWelshPurpleSlateRelief0.i1";
connectAttr "StoneWelshPurpleSlateExposure.opr" "StoneWelshPurpleSlateRelief1.i1"
		;
connectAttr "StoneWelshPurpleSlateContact0.o" "StoneWelshPurpleSlateContact.i1[0]"
		;
connectAttr "StoneWelshPurpleSlateContact1.o" "StoneWelshPurpleSlateContact.i1[1]"
		;
connectAttr "StoneWelshPurpleSlateContact2.o" "StoneWelshPurpleSlateContact.i1[2]"
		;
connectAttr "StoneWelshPurpleSlateContact3.o" "StoneWelshPurpleSlateContact.i1[3]"
		;
connectAttr "StoneWelshPurpleSlateLamina.ocr" "StoneWelshPurpleSlateContact0.i1"
		;
connectAttr "StoneWelshPurpleSlateShale.o1" "StoneWelshPurpleSlateContact1.i1";
connectAttr "StoneWelshPurpleSlateCrystallite.ocr" "StoneWelshPurpleSlateContact2.i1"
		;
connectAttr "StoneWelshPurpleSlateDress.ocr" "StoneWelshPurpleSlateContact3.i1";
connectAttr "StoneWelshPurpleSlateContact.o1" "StoneWelshPurpleSlateScatterRange.ipr"
		;
connectAttr "StoneWelshPurpleSlateScatterRange.opr" "StoneWelshPurpleSlateScatter.v"
		;
connectAttr "StoneWelshPurpleSlateBody.o1" "StoneWelshPurpleSlateLinearRange.ipr"
		;
connectAttr "StoneWelshPurpleSlateLinearRange.opr" "StoneWelshPurpleSlatePigment.v"
		;
connectAttr "StoneWelshPurpleSlateRelief.o1" "StoneWelshPurpleSlateStrike.bv";
connectAttr "StoneWelshPurpleSlatePigment.oc" "StoneWelshPurpleSlate.base_color"
		;
connectAttr "StoneWelshPurpleSlateScatter.ocr" "StoneWelshPurpleSlate.specular_roughness"
		;
connectAttr "StoneWelshPurpleSlateStrike.o" "StoneWelshPurpleSlate.n";
connectAttr "StoneWelshPurpleSlate.out" "StoneWelshPurpleSlateSG.ss";
connectAttr "StoneWelshPurpleSlateBenchShape.iog" "StoneWelshPurpleSlateSG.dsm" 
		-na;
connectAttr "StoneWelshPurpleSlateSG.msg" "materialInfo2.sg";
connectAttr "StoneWelshPurpleSlateRelief.o1" "StoneWelshPurpleSlateReading.i1x";
connectAttr "StoneWelshPurpleSlateScatter.ocr" "StoneWelshPurpleSlateReading.i1y"
		;
connectAttr "StonePortlandBaseBedSedimentScale.o" "StonePortlandBaseBedSediment.uv"
		;
connectAttr "StonePortlandBaseBedSedimentScale.ofs" "StonePortlandBaseBedSediment.fs"
		;
connectAttr "StonePortlandBaseBedGroundmassScale.o" "StonePortlandBaseBedGroundmass.uv"
		;
connectAttr "StonePortlandBaseBedGroundmassScale.ofs" "StonePortlandBaseBedGroundmass.fs"
		;
connectAttr "StonePortlandBaseBedCalcareousGrainScale.o" "StonePortlandBaseBedCalcareousGrain.uv"
		;
connectAttr "StonePortlandBaseBedCalcareousGrainScale.ofs" "StonePortlandBaseBedCalcareousGrain.fs"
		;
connectAttr "StonePortlandBaseBedBoasterScale.o" "StonePortlandBaseBedBoaster.uv"
		;
connectAttr "StonePortlandBaseBedBoasterScale.ofs" "StonePortlandBaseBedBoaster.fs"
		;
connectAttr "StonePortlandBaseBedBoasterSwell.o" "StonePortlandBaseBedBoasterScale.ofv"
		;
connectAttr "StonePortlandBaseBedSediment.ocr" "StonePortlandBaseBedBoasterSwell.i1"
		;
connectAttr "StonePortlandBaseBedShellLensScale.o" "StonePortlandBaseBedShellLens.uv"
		;
connectAttr "StonePortlandBaseBedShellLensScale.ofs" "StonePortlandBaseBedShellLens.fs"
		;
connectAttr "StonePortlandBaseBedBrokenShell0.o" "StonePortlandBaseBedBrokenShell.i1[0]"
		;
connectAttr "StonePortlandBaseBedBrokenShell1.o" "StonePortlandBaseBedBrokenShell.i1[1]"
		;
connectAttr "StonePortlandBaseBedCalcareousGrain.ocr" "StonePortlandBaseBedBrokenShell0.i1"
		;
connectAttr "StonePortlandBaseBedShellLens.ocr" "StonePortlandBaseBedBrokenShell1.i1"
		;
connectAttr "StonePortlandBaseBedSawCut0.o" "StonePortlandBaseBedSawCut.i1[0]";
connectAttr "StonePortlandBaseBedSawCut1.o" "StonePortlandBaseBedSawCut.i1[1]";
connectAttr "StonePortlandBaseBedSawCut2.o" "StonePortlandBaseBedSawCut.i1[2]";
connectAttr "StonePortlandBaseBedGroundmass.ocr" "StonePortlandBaseBedSawCut0.i1"
		;
connectAttr "StonePortlandBaseBedBoaster.ocr" "StonePortlandBaseBedSawCut1.i1";
connectAttr "StonePortlandBaseBedBrokenShell.o1" "StonePortlandBaseBedSawCut2.i1"
		;
connectAttr "StonePortlandBaseBedLimeBody0.o" "StonePortlandBaseBedLimeBody.i1[0]"
		;
connectAttr "StonePortlandBaseBedLimeBody1.o" "StonePortlandBaseBedLimeBody.i1[1]"
		;
connectAttr "StonePortlandBaseBedLimeBody2.o" "StonePortlandBaseBedLimeBody.i1[2]"
		;
connectAttr "StonePortlandBaseBedLimeBody3.o" "StonePortlandBaseBedLimeBody.i1[3]"
		;
connectAttr "StonePortlandBaseBedSediment.ocr" "StonePortlandBaseBedLimeBody0.i1"
		;
connectAttr "StonePortlandBaseBedGroundmass.ocr" "StonePortlandBaseBedLimeBody1.i1"
		;
connectAttr "StonePortlandBaseBedBrokenShell.o1" "StonePortlandBaseBedLimeBody2.i1"
		;
connectAttr "StonePortlandBaseBedSawCut.o1" "StonePortlandBaseBedLimeBody3.i1";
connectAttr "StonePortlandBaseBedCrystalliteScale.o" "StonePortlandBaseBedCrystallite.uv"
		;
connectAttr "StonePortlandBaseBedCrystalliteScale.ofs" "StonePortlandBaseBedCrystallite.fs"
		;
connectAttr "StonePortlandBaseBedDressScale.o" "StonePortlandBaseBedDress.uv";
connectAttr "StonePortlandBaseBedDressScale.ofs" "StonePortlandBaseBedDress.fs";
connectAttr "StonePortlandBaseBedDress.ocr" "StonePortlandBaseBedExposure.c1r";
connectAttr "StonePortlandBaseBedCrystallite.ocr" "StonePortlandBaseBedExposure.c2r"
		;
connectAttr "StonePortlandBaseBedCalcareousGrain.ocr" "StonePortlandBaseBedExposure.b"
		;
connectAttr "StonePortlandBaseBedBody0.o" "StonePortlandBaseBedBody.i1[0]";
connectAttr "StonePortlandBaseBedBody1.o" "StonePortlandBaseBedBody.i1[1]";
connectAttr "StonePortlandBaseBedBody2.o" "StonePortlandBaseBedBody.i1[2]";
connectAttr "StonePortlandBaseBedLimeBody.o1" "StonePortlandBaseBedBody0.i1";
connectAttr "StonePortlandBaseBedExposure.opr" "StonePortlandBaseBedBody1.i1";
connectAttr "StonePortlandBaseBedDress.ocr" "StonePortlandBaseBedBody2.i1";
connectAttr "StonePortlandBaseBedRelief0.o" "StonePortlandBaseBedRelief.i1[0]";
connectAttr "StonePortlandBaseBedRelief1.o" "StonePortlandBaseBedRelief.i1[1]";
connectAttr "StonePortlandBaseBedSawCut.o1" "StonePortlandBaseBedRelief0.i1";
connectAttr "StonePortlandBaseBedExposure.opr" "StonePortlandBaseBedRelief1.i1";
connectAttr "StonePortlandBaseBedContact0.o" "StonePortlandBaseBedContact.i1[0]"
		;
connectAttr "StonePortlandBaseBedContact1.o" "StonePortlandBaseBedContact.i1[1]"
		;
connectAttr "StonePortlandBaseBedContact2.o" "StonePortlandBaseBedContact.i1[2]"
		;
connectAttr "StonePortlandBaseBedContact3.o" "StonePortlandBaseBedContact.i1[3]"
		;
connectAttr "StonePortlandBaseBedCalcareousGrain.ocr" "StonePortlandBaseBedContact0.i1"
		;
connectAttr "StonePortlandBaseBedSawCut.o1" "StonePortlandBaseBedContact1.i1";
connectAttr "StonePortlandBaseBedCrystallite.ocr" "StonePortlandBaseBedContact2.i1"
		;
connectAttr "StonePortlandBaseBedDress.ocr" "StonePortlandBaseBedContact3.i1";
connectAttr "StonePortlandBaseBedContact.o1" "StonePortlandBaseBedScatterRange.ipr"
		;
connectAttr "StonePortlandBaseBedScatterRange.opr" "StonePortlandBaseBedScatter.v"
		;
connectAttr "StonePortlandBaseBedBody.o1" "StonePortlandBaseBedLinearRange.ipr";
connectAttr "StonePortlandBaseBedLinearRange.opr" "StonePortlandBaseBedPigment.v"
		;
connectAttr "StonePortlandBaseBedRelief.o1" "StonePortlandBaseBedStrike.bv";
connectAttr "StonePortlandBaseBedPigment.oc" "StonePortlandBaseBed.base_color";
connectAttr "StonePortlandBaseBedScatter.ocr" "StonePortlandBaseBed.specular_roughness"
		;
connectAttr "StonePortlandBaseBedStrike.o" "StonePortlandBaseBed.n";
connectAttr "StonePortlandBaseBed.out" "StonePortlandBaseBedSG.ss";
connectAttr "StonePortlandBaseBedBenchShape.iog" "StonePortlandBaseBedSG.dsm" -na
		;
connectAttr "StonePortlandBaseBedSG.msg" "materialInfo3.sg";
connectAttr "StonePortlandBaseBedRelief.o1" "StonePortlandBaseBedReading.i1x";
connectAttr "StonePortlandBaseBedScatter.ocr" "StonePortlandBaseBedReading.i1y";
connectAttr "StoneBathFreestoneSedimentScale.o" "StoneBathFreestoneSediment.uv";
connectAttr "StoneBathFreestoneSedimentScale.ofs" "StoneBathFreestoneSediment.fs"
		;
connectAttr "StoneBathFreestoneGroundmassScale.o" "StoneBathFreestoneGroundmass.uv"
		;
connectAttr "StoneBathFreestoneGroundmassScale.ofs" "StoneBathFreestoneGroundmass.fs"
		;
connectAttr "StoneBathFreestoneCalcareousGrainScale.o" "StoneBathFreestoneCalcareousGrain.uv"
		;
connectAttr "StoneBathFreestoneCalcareousGrainScale.ofs" "StoneBathFreestoneCalcareousGrain.fs"
		;
connectAttr "StoneBathFreestoneBoasterScale.o" "StoneBathFreestoneBoaster.uv";
connectAttr "StoneBathFreestoneBoasterScale.ofs" "StoneBathFreestoneBoaster.fs";
connectAttr "StoneBathFreestoneBoasterSwell.o" "StoneBathFreestoneBoasterScale.ofv"
		;
connectAttr "StoneBathFreestoneSediment.ocr" "StoneBathFreestoneBoasterSwell.i1"
		;
connectAttr "StoneBathFreestoneShellLensScale.o" "StoneBathFreestoneShellLens.uv"
		;
connectAttr "StoneBathFreestoneShellLensScale.ofs" "StoneBathFreestoneShellLens.fs"
		;
connectAttr "StoneBathFreestoneBrokenShell0.o" "StoneBathFreestoneBrokenShell.i1[0]"
		;
connectAttr "StoneBathFreestoneBrokenShell1.o" "StoneBathFreestoneBrokenShell.i1[1]"
		;
connectAttr "StoneBathFreestoneCalcareousGrain.ocr" "StoneBathFreestoneBrokenShell0.i1"
		;
connectAttr "StoneBathFreestoneShellLens.ocr" "StoneBathFreestoneBrokenShell1.i1"
		;
connectAttr "StoneBathFreestoneSawCut0.o" "StoneBathFreestoneSawCut.i1[0]";
connectAttr "StoneBathFreestoneSawCut1.o" "StoneBathFreestoneSawCut.i1[1]";
connectAttr "StoneBathFreestoneSawCut2.o" "StoneBathFreestoneSawCut.i1[2]";
connectAttr "StoneBathFreestoneGroundmass.ocr" "StoneBathFreestoneSawCut0.i1";
connectAttr "StoneBathFreestoneBoaster.ocr" "StoneBathFreestoneSawCut1.i1";
connectAttr "StoneBathFreestoneBrokenShell.o1" "StoneBathFreestoneSawCut2.i1";
connectAttr "StoneBathFreestoneLimeBody0.o" "StoneBathFreestoneLimeBody.i1[0]";
connectAttr "StoneBathFreestoneLimeBody1.o" "StoneBathFreestoneLimeBody.i1[1]";
connectAttr "StoneBathFreestoneLimeBody2.o" "StoneBathFreestoneLimeBody.i1[2]";
connectAttr "StoneBathFreestoneLimeBody3.o" "StoneBathFreestoneLimeBody.i1[3]";
connectAttr "StoneBathFreestoneSediment.ocr" "StoneBathFreestoneLimeBody0.i1";
connectAttr "StoneBathFreestoneGroundmass.ocr" "StoneBathFreestoneLimeBody1.i1";
connectAttr "StoneBathFreestoneBrokenShell.o1" "StoneBathFreestoneLimeBody2.i1";
connectAttr "StoneBathFreestoneSawCut.o1" "StoneBathFreestoneLimeBody3.i1";
connectAttr "StoneBathFreestoneCrystalliteScale.o" "StoneBathFreestoneCrystallite.uv"
		;
connectAttr "StoneBathFreestoneCrystalliteScale.ofs" "StoneBathFreestoneCrystallite.fs"
		;
connectAttr "StoneBathFreestoneDressScale.o" "StoneBathFreestoneDress.uv";
connectAttr "StoneBathFreestoneDressScale.ofs" "StoneBathFreestoneDress.fs";
connectAttr "StoneBathFreestoneDress.ocr" "StoneBathFreestoneExposure.c1r";
connectAttr "StoneBathFreestoneCrystallite.ocr" "StoneBathFreestoneExposure.c2r"
		;
connectAttr "StoneBathFreestoneCalcareousGrain.ocr" "StoneBathFreestoneExposure.b"
		;
connectAttr "StoneBathFreestoneBody0.o" "StoneBathFreestoneBody.i1[0]";
connectAttr "StoneBathFreestoneBody1.o" "StoneBathFreestoneBody.i1[1]";
connectAttr "StoneBathFreestoneBody2.o" "StoneBathFreestoneBody.i1[2]";
connectAttr "StoneBathFreestoneLimeBody.o1" "StoneBathFreestoneBody0.i1";
connectAttr "StoneBathFreestoneExposure.opr" "StoneBathFreestoneBody1.i1";
connectAttr "StoneBathFreestoneDress.ocr" "StoneBathFreestoneBody2.i1";
connectAttr "StoneBathFreestoneRelief0.o" "StoneBathFreestoneRelief.i1[0]";
connectAttr "StoneBathFreestoneRelief1.o" "StoneBathFreestoneRelief.i1[1]";
connectAttr "StoneBathFreestoneSawCut.o1" "StoneBathFreestoneRelief0.i1";
connectAttr "StoneBathFreestoneExposure.opr" "StoneBathFreestoneRelief1.i1";
connectAttr "StoneBathFreestoneContact0.o" "StoneBathFreestoneContact.i1[0]";
connectAttr "StoneBathFreestoneContact1.o" "StoneBathFreestoneContact.i1[1]";
connectAttr "StoneBathFreestoneContact2.o" "StoneBathFreestoneContact.i1[2]";
connectAttr "StoneBathFreestoneContact3.o" "StoneBathFreestoneContact.i1[3]";
connectAttr "StoneBathFreestoneCalcareousGrain.ocr" "StoneBathFreestoneContact0.i1"
		;
connectAttr "StoneBathFreestoneSawCut.o1" "StoneBathFreestoneContact1.i1";
connectAttr "StoneBathFreestoneCrystallite.ocr" "StoneBathFreestoneContact2.i1";
connectAttr "StoneBathFreestoneDress.ocr" "StoneBathFreestoneContact3.i1";
connectAttr "StoneBathFreestoneContact.o1" "StoneBathFreestoneScatterRange.ipr";
connectAttr "StoneBathFreestoneScatterRange.opr" "StoneBathFreestoneScatter.v";
connectAttr "StoneBathFreestoneBody.o1" "StoneBathFreestoneLinearRange.ipr";
connectAttr "StoneBathFreestoneLinearRange.opr" "StoneBathFreestonePigment.v";
connectAttr "StoneBathFreestoneRelief.o1" "StoneBathFreestoneStrike.bv";
connectAttr "StoneBathFreestonePigment.oc" "StoneBathFreestone.base_color";
connectAttr "StoneBathFreestoneScatter.ocr" "StoneBathFreestone.specular_roughness"
		;
connectAttr "StoneBathFreestoneStrike.o" "StoneBathFreestone.n";
connectAttr "StoneBathFreestone.out" "StoneBathFreestoneSG.ss";
connectAttr "StoneBathFreestoneBenchShape.iog" "StoneBathFreestoneSG.dsm" -na;
connectAttr "StoneBathFreestoneSG.msg" "materialInfo4.sg";
connectAttr "StoneBathFreestoneRelief.o1" "StoneBathFreestoneReading.i1x";
connectAttr "StoneBathFreestoneScatter.ocr" "StoneBathFreestoneReading.i1y";
connectAttr "StonePurbeckLimestoneSedimentScale.o" "StonePurbeckLimestoneSediment.uv"
		;
connectAttr "StonePurbeckLimestoneSedimentScale.ofs" "StonePurbeckLimestoneSediment.fs"
		;
connectAttr "StonePurbeckLimestoneGroundmassScale.o" "StonePurbeckLimestoneGroundmass.uv"
		;
connectAttr "StonePurbeckLimestoneGroundmassScale.ofs" "StonePurbeckLimestoneGroundmass.fs"
		;
connectAttr "StonePurbeckLimestoneShellsScale.o" "StonePurbeckLimestoneShells.uv"
		;
connectAttr "StonePurbeckLimestoneShellsScale.ofs" "StonePurbeckLimestoneShells.fs"
		;
connectAttr "StonePurbeckLimestoneShells.ocr" "StonePurbeckLimestoneShellWallRange.ipr"
		;
connectAttr "StonePurbeckLimestoneShellWallRange.opr" "StonePurbeckLimestoneShellWall.v"
		;
connectAttr "StonePurbeckLimestoneShells.ocr" "StonePurbeckLimestoneNegative.ix"
		;
connectAttr "StonePurbeckLimestoneCementScale.o" "StonePurbeckLimestoneCement.uv"
		;
connectAttr "StonePurbeckLimestoneCementScale.ofs" "StonePurbeckLimestoneCement.fs"
		;
connectAttr "StonePurbeckLimestoneSmallShells0.o" "StonePurbeckLimestoneSmallShells.i1[0]"
		;
connectAttr "StonePurbeckLimestoneSmallShells1.o" "StonePurbeckLimestoneSmallShells.i1[1]"
		;
connectAttr "StonePurbeckLimestoneSmallShells2.o" "StonePurbeckLimestoneSmallShells.i1[2]"
		;
connectAttr "StonePurbeckLimestoneShellWall.ocr" "StonePurbeckLimestoneSmallShells0.i1"
		;
connectAttr "StonePurbeckLimestoneCement.ocr" "StonePurbeckLimestoneSmallShells1.i1"
		;
connectAttr "StonePurbeckLimestoneGroundmass.ocr" "StonePurbeckLimestoneSmallShells2.i1"
		;
connectAttr "StonePurbeckLimestoneFossilBed0.o" "StonePurbeckLimestoneFossilBed.i1[0]"
		;
connectAttr "StonePurbeckLimestoneFossilBed1.o" "StonePurbeckLimestoneFossilBed.i1[1]"
		;
connectAttr "StonePurbeckLimestoneSmallShells.o1" "StonePurbeckLimestoneFossilBed0.i1"
		;
connectAttr "StonePurbeckLimestoneSediment.ocr" "StonePurbeckLimestoneFossilBed1.i1"
		;
connectAttr "StonePurbeckLimestoneBuffed0.o" "StonePurbeckLimestoneBuffed.i1[0]"
		;
connectAttr "StonePurbeckLimestoneBuffed1.o" "StonePurbeckLimestoneBuffed.i1[1]"
		;
connectAttr "StonePurbeckLimestoneBuffed2.o" "StonePurbeckLimestoneBuffed.i1[2]"
		;
connectAttr "StonePurbeckLimestoneGroundmass.ocr" "StonePurbeckLimestoneBuffed0.i1"
		;
connectAttr "StonePurbeckLimestoneNegative.ox" "StonePurbeckLimestoneBuffed1.i1"
		;
connectAttr "StonePurbeckLimestoneSmallShells.o1" "StonePurbeckLimestoneBuffed2.i1"
		;
connectAttr "StonePurbeckLimestoneCrystalliteScale.o" "StonePurbeckLimestoneCrystallite.uv"
		;
connectAttr "StonePurbeckLimestoneCrystalliteScale.ofs" "StonePurbeckLimestoneCrystallite.fs"
		;
connectAttr "StonePurbeckLimestoneDressScale.o" "StonePurbeckLimestoneDress.uv";
connectAttr "StonePurbeckLimestoneDressScale.ofs" "StonePurbeckLimestoneDress.fs"
		;
connectAttr "StonePurbeckLimestoneDress.ocr" "StonePurbeckLimestoneExposure.c1r"
		;
connectAttr "StonePurbeckLimestoneCrystallite.ocr" "StonePurbeckLimestoneExposure.c2r"
		;
connectAttr "StonePurbeckLimestoneShellWall.ocr" "StonePurbeckLimestoneExposure.b"
		;
connectAttr "StonePurbeckLimestoneBody0.o" "StonePurbeckLimestoneBody.i1[0]";
connectAttr "StonePurbeckLimestoneBody1.o" "StonePurbeckLimestoneBody.i1[1]";
connectAttr "StonePurbeckLimestoneBody2.o" "StonePurbeckLimestoneBody.i1[2]";
connectAttr "StonePurbeckLimestoneFossilBed.o1" "StonePurbeckLimestoneBody0.i1";
connectAttr "StonePurbeckLimestoneExposure.opr" "StonePurbeckLimestoneBody1.i1";
connectAttr "StonePurbeckLimestoneDress.ocr" "StonePurbeckLimestoneBody2.i1";
connectAttr "StonePurbeckLimestoneRelief0.o" "StonePurbeckLimestoneRelief.i1[0]"
		;
connectAttr "StonePurbeckLimestoneRelief1.o" "StonePurbeckLimestoneRelief.i1[1]"
		;
connectAttr "StonePurbeckLimestoneBuffed.o1" "StonePurbeckLimestoneRelief0.i1";
connectAttr "StonePurbeckLimestoneExposure.opr" "StonePurbeckLimestoneRelief1.i1"
		;
connectAttr "StonePurbeckLimestoneContact0.o" "StonePurbeckLimestoneContact.i1[0]"
		;
connectAttr "StonePurbeckLimestoneContact1.o" "StonePurbeckLimestoneContact.i1[1]"
		;
connectAttr "StonePurbeckLimestoneContact2.o" "StonePurbeckLimestoneContact.i1[2]"
		;
connectAttr "StonePurbeckLimestoneContact3.o" "StonePurbeckLimestoneContact.i1[3]"
		;
connectAttr "StonePurbeckLimestoneShellWall.ocr" "StonePurbeckLimestoneContact0.i1"
		;
connectAttr "StonePurbeckLimestoneBuffed.o1" "StonePurbeckLimestoneContact1.i1";
connectAttr "StonePurbeckLimestoneCrystallite.ocr" "StonePurbeckLimestoneContact2.i1"
		;
connectAttr "StonePurbeckLimestoneDress.ocr" "StonePurbeckLimestoneContact3.i1";
connectAttr "StonePurbeckLimestoneContact.o1" "StonePurbeckLimestoneScatterRange.ipr"
		;
connectAttr "StonePurbeckLimestoneScatterRange.opr" "StonePurbeckLimestoneScatter.v"
		;
connectAttr "StonePurbeckLimestoneBody.o1" "StonePurbeckLimestoneLinearRange.ipr"
		;
connectAttr "StonePurbeckLimestoneLinearRange.opr" "StonePurbeckLimestonePigment.v"
		;
connectAttr "StonePurbeckLimestoneRelief.o1" "StonePurbeckLimestoneStrike.bv";
connectAttr "StonePurbeckLimestoneScatter.ocr" "StonePurbeckLimestone.coat_roughness"
		;
connectAttr "StonePurbeckLimestonePigment.oc" "StonePurbeckLimestone.base_color"
		;
connectAttr "StonePurbeckLimestoneScatter.ocr" "StonePurbeckLimestone.specular_roughness"
		;
connectAttr "StonePurbeckLimestoneStrike.o" "StonePurbeckLimestone.n";
connectAttr "StonePurbeckLimestone.out" "StonePurbeckLimestoneSG.ss";
connectAttr "StonePurbeckLimestoneBenchShape.iog" "StonePurbeckLimestoneSG.dsm" 
		-na;
connectAttr "StonePurbeckLimestoneSG.msg" "materialInfo5.sg";
connectAttr "StonePurbeckLimestoneRelief.o1" "StonePurbeckLimestoneReading.i1x";
connectAttr "StonePurbeckLimestoneScatter.ocr" "StonePurbeckLimestoneReading.i1y"
		;
connectAttr "StoneCaenStoneSedimentScale.o" "StoneCaenStoneSediment.uv";
connectAttr "StoneCaenStoneSedimentScale.ofs" "StoneCaenStoneSediment.fs";
connectAttr "StoneCaenStoneGroundmassScale.o" "StoneCaenStoneGroundmass.uv";
connectAttr "StoneCaenStoneGroundmassScale.ofs" "StoneCaenStoneGroundmass.fs";
connectAttr "StoneCaenStoneCalcareousGrainScale.o" "StoneCaenStoneCalcareousGrain.uv"
		;
connectAttr "StoneCaenStoneCalcareousGrainScale.ofs" "StoneCaenStoneCalcareousGrain.fs"
		;
connectAttr "StoneCaenStoneBoasterScale.o" "StoneCaenStoneBoaster.uv";
connectAttr "StoneCaenStoneBoasterScale.ofs" "StoneCaenStoneBoaster.fs";
connectAttr "StoneCaenStoneBoasterSwell.o" "StoneCaenStoneBoasterScale.ofv";
connectAttr "StoneCaenStoneSediment.ocr" "StoneCaenStoneBoasterSwell.i1";
connectAttr "StoneCaenStoneShellLensScale.o" "StoneCaenStoneShellLens.uv";
connectAttr "StoneCaenStoneShellLensScale.ofs" "StoneCaenStoneShellLens.fs";
connectAttr "StoneCaenStoneBrokenShell0.o" "StoneCaenStoneBrokenShell.i1[0]";
connectAttr "StoneCaenStoneBrokenShell1.o" "StoneCaenStoneBrokenShell.i1[1]";
connectAttr "StoneCaenStoneCalcareousGrain.ocr" "StoneCaenStoneBrokenShell0.i1";
connectAttr "StoneCaenStoneShellLens.ocr" "StoneCaenStoneBrokenShell1.i1";
connectAttr "StoneCaenStoneSawCut0.o" "StoneCaenStoneSawCut.i1[0]";
connectAttr "StoneCaenStoneSawCut1.o" "StoneCaenStoneSawCut.i1[1]";
connectAttr "StoneCaenStoneSawCut2.o" "StoneCaenStoneSawCut.i1[2]";
connectAttr "StoneCaenStoneGroundmass.ocr" "StoneCaenStoneSawCut0.i1";
connectAttr "StoneCaenStoneBoaster.ocr" "StoneCaenStoneSawCut1.i1";
connectAttr "StoneCaenStoneBrokenShell.o1" "StoneCaenStoneSawCut2.i1";
connectAttr "StoneCaenStoneLimeBody0.o" "StoneCaenStoneLimeBody.i1[0]";
connectAttr "StoneCaenStoneLimeBody1.o" "StoneCaenStoneLimeBody.i1[1]";
connectAttr "StoneCaenStoneLimeBody2.o" "StoneCaenStoneLimeBody.i1[2]";
connectAttr "StoneCaenStoneLimeBody3.o" "StoneCaenStoneLimeBody.i1[3]";
connectAttr "StoneCaenStoneSediment.ocr" "StoneCaenStoneLimeBody0.i1";
connectAttr "StoneCaenStoneGroundmass.ocr" "StoneCaenStoneLimeBody1.i1";
connectAttr "StoneCaenStoneBrokenShell.o1" "StoneCaenStoneLimeBody2.i1";
connectAttr "StoneCaenStoneSawCut.o1" "StoneCaenStoneLimeBody3.i1";
connectAttr "StoneCaenStoneCrystalliteScale.o" "StoneCaenStoneCrystallite.uv";
connectAttr "StoneCaenStoneCrystalliteScale.ofs" "StoneCaenStoneCrystallite.fs";
connectAttr "StoneCaenStoneDressScale.o" "StoneCaenStoneDress.uv";
connectAttr "StoneCaenStoneDressScale.ofs" "StoneCaenStoneDress.fs";
connectAttr "StoneCaenStoneDress.ocr" "StoneCaenStoneExposure.c1r";
connectAttr "StoneCaenStoneCrystallite.ocr" "StoneCaenStoneExposure.c2r";
connectAttr "StoneCaenStoneCalcareousGrain.ocr" "StoneCaenStoneExposure.b";
connectAttr "StoneCaenStoneBody0.o" "StoneCaenStoneBody.i1[0]";
connectAttr "StoneCaenStoneBody1.o" "StoneCaenStoneBody.i1[1]";
connectAttr "StoneCaenStoneBody2.o" "StoneCaenStoneBody.i1[2]";
connectAttr "StoneCaenStoneLimeBody.o1" "StoneCaenStoneBody0.i1";
connectAttr "StoneCaenStoneExposure.opr" "StoneCaenStoneBody1.i1";
connectAttr "StoneCaenStoneDress.ocr" "StoneCaenStoneBody2.i1";
connectAttr "StoneCaenStoneRelief0.o" "StoneCaenStoneRelief.i1[0]";
connectAttr "StoneCaenStoneRelief1.o" "StoneCaenStoneRelief.i1[1]";
connectAttr "StoneCaenStoneSawCut.o1" "StoneCaenStoneRelief0.i1";
connectAttr "StoneCaenStoneExposure.opr" "StoneCaenStoneRelief1.i1";
connectAttr "StoneCaenStoneContact0.o" "StoneCaenStoneContact.i1[0]";
connectAttr "StoneCaenStoneContact1.o" "StoneCaenStoneContact.i1[1]";
connectAttr "StoneCaenStoneContact2.o" "StoneCaenStoneContact.i1[2]";
connectAttr "StoneCaenStoneContact3.o" "StoneCaenStoneContact.i1[3]";
connectAttr "StoneCaenStoneCalcareousGrain.ocr" "StoneCaenStoneContact0.i1";
connectAttr "StoneCaenStoneSawCut.o1" "StoneCaenStoneContact1.i1";
connectAttr "StoneCaenStoneCrystallite.ocr" "StoneCaenStoneContact2.i1";
connectAttr "StoneCaenStoneDress.ocr" "StoneCaenStoneContact3.i1";
connectAttr "StoneCaenStoneContact.o1" "StoneCaenStoneScatterRange.ipr";
connectAttr "StoneCaenStoneScatterRange.opr" "StoneCaenStoneScatter.v";
connectAttr "StoneCaenStoneBody.o1" "StoneCaenStoneLinearRange.ipr";
connectAttr "StoneCaenStoneLinearRange.opr" "StoneCaenStonePigment.v";
connectAttr "StoneCaenStoneRelief.o1" "StoneCaenStoneStrike.bv";
connectAttr "StoneCaenStonePigment.oc" "StoneCaenStone.base_color";
connectAttr "StoneCaenStoneScatter.ocr" "StoneCaenStone.specular_roughness";
connectAttr "StoneCaenStoneStrike.o" "StoneCaenStone.n";
connectAttr "StoneCaenStone.out" "StoneCaenStoneSG.ss";
connectAttr "StoneCaenStoneBenchShape.iog" "StoneCaenStoneSG.dsm" -na;
connectAttr "StoneCaenStoneSG.msg" "materialInfo6.sg";
connectAttr "StoneCaenStoneRelief.o1" "StoneCaenStoneReading.i1x";
connectAttr "StoneCaenStoneScatter.ocr" "StoneCaenStoneReading.i1y";
connectAttr "StoneClipshamLimestoneSedimentScale.o" "StoneClipshamLimestoneSediment.uv"
		;
connectAttr "StoneClipshamLimestoneSedimentScale.ofs" "StoneClipshamLimestoneSediment.fs"
		;
connectAttr "StoneClipshamLimestoneGroundmassScale.o" "StoneClipshamLimestoneGroundmass.uv"
		;
connectAttr "StoneClipshamLimestoneGroundmassScale.ofs" "StoneClipshamLimestoneGroundmass.fs"
		;
connectAttr "StoneClipshamLimestoneCalcareousGrainScale.o" "StoneClipshamLimestoneCalcareousGrain.uv"
		;
connectAttr "StoneClipshamLimestoneCalcareousGrainScale.ofs" "StoneClipshamLimestoneCalcareousGrain.fs"
		;
connectAttr "StoneClipshamLimestoneBoasterScale.o" "StoneClipshamLimestoneBoaster.uv"
		;
connectAttr "StoneClipshamLimestoneBoasterScale.ofs" "StoneClipshamLimestoneBoaster.fs"
		;
connectAttr "StoneClipshamLimestoneBoasterSwell.o" "StoneClipshamLimestoneBoasterScale.ofv"
		;
connectAttr "StoneClipshamLimestoneSediment.ocr" "StoneClipshamLimestoneBoasterSwell.i1"
		;
connectAttr "StoneClipshamLimestoneShellLensScale.o" "StoneClipshamLimestoneShellLens.uv"
		;
connectAttr "StoneClipshamLimestoneShellLensScale.ofs" "StoneClipshamLimestoneShellLens.fs"
		;
connectAttr "StoneClipshamLimestoneBrokenShell0.o" "StoneClipshamLimestoneBrokenShell.i1[0]"
		;
connectAttr "StoneClipshamLimestoneBrokenShell1.o" "StoneClipshamLimestoneBrokenShell.i1[1]"
		;
connectAttr "StoneClipshamLimestoneCalcareousGrain.ocr" "StoneClipshamLimestoneBrokenShell0.i1"
		;
connectAttr "StoneClipshamLimestoneShellLens.ocr" "StoneClipshamLimestoneBrokenShell1.i1"
		;
connectAttr "StoneClipshamLimestoneSawCut0.o" "StoneClipshamLimestoneSawCut.i1[0]"
		;
connectAttr "StoneClipshamLimestoneSawCut1.o" "StoneClipshamLimestoneSawCut.i1[1]"
		;
connectAttr "StoneClipshamLimestoneSawCut2.o" "StoneClipshamLimestoneSawCut.i1[2]"
		;
connectAttr "StoneClipshamLimestoneGroundmass.ocr" "StoneClipshamLimestoneSawCut0.i1"
		;
connectAttr "StoneClipshamLimestoneBoaster.ocr" "StoneClipshamLimestoneSawCut1.i1"
		;
connectAttr "StoneClipshamLimestoneBrokenShell.o1" "StoneClipshamLimestoneSawCut2.i1"
		;
connectAttr "StoneClipshamLimestoneLimeBody0.o" "StoneClipshamLimestoneLimeBody.i1[0]"
		;
connectAttr "StoneClipshamLimestoneLimeBody1.o" "StoneClipshamLimestoneLimeBody.i1[1]"
		;
connectAttr "StoneClipshamLimestoneLimeBody2.o" "StoneClipshamLimestoneLimeBody.i1[2]"
		;
connectAttr "StoneClipshamLimestoneLimeBody3.o" "StoneClipshamLimestoneLimeBody.i1[3]"
		;
connectAttr "StoneClipshamLimestoneSediment.ocr" "StoneClipshamLimestoneLimeBody0.i1"
		;
connectAttr "StoneClipshamLimestoneGroundmass.ocr" "StoneClipshamLimestoneLimeBody1.i1"
		;
connectAttr "StoneClipshamLimestoneBrokenShell.o1" "StoneClipshamLimestoneLimeBody2.i1"
		;
connectAttr "StoneClipshamLimestoneSawCut.o1" "StoneClipshamLimestoneLimeBody3.i1"
		;
connectAttr "StoneClipshamLimestoneCrystalliteScale.o" "StoneClipshamLimestoneCrystallite.uv"
		;
connectAttr "StoneClipshamLimestoneCrystalliteScale.ofs" "StoneClipshamLimestoneCrystallite.fs"
		;
connectAttr "StoneClipshamLimestoneDressScale.o" "StoneClipshamLimestoneDress.uv"
		;
connectAttr "StoneClipshamLimestoneDressScale.ofs" "StoneClipshamLimestoneDress.fs"
		;
connectAttr "StoneClipshamLimestoneDress.ocr" "StoneClipshamLimestoneExposure.c1r"
		;
connectAttr "StoneClipshamLimestoneCrystallite.ocr" "StoneClipshamLimestoneExposure.c2r"
		;
connectAttr "StoneClipshamLimestoneCalcareousGrain.ocr" "StoneClipshamLimestoneExposure.b"
		;
connectAttr "StoneClipshamLimestoneBody0.o" "StoneClipshamLimestoneBody.i1[0]";
connectAttr "StoneClipshamLimestoneBody1.o" "StoneClipshamLimestoneBody.i1[1]";
connectAttr "StoneClipshamLimestoneBody2.o" "StoneClipshamLimestoneBody.i1[2]";
connectAttr "StoneClipshamLimestoneLimeBody.o1" "StoneClipshamLimestoneBody0.i1"
		;
connectAttr "StoneClipshamLimestoneExposure.opr" "StoneClipshamLimestoneBody1.i1"
		;
connectAttr "StoneClipshamLimestoneDress.ocr" "StoneClipshamLimestoneBody2.i1";
connectAttr "StoneClipshamLimestoneRelief0.o" "StoneClipshamLimestoneRelief.i1[0]"
		;
connectAttr "StoneClipshamLimestoneRelief1.o" "StoneClipshamLimestoneRelief.i1[1]"
		;
connectAttr "StoneClipshamLimestoneSawCut.o1" "StoneClipshamLimestoneRelief0.i1"
		;
connectAttr "StoneClipshamLimestoneExposure.opr" "StoneClipshamLimestoneRelief1.i1"
		;
connectAttr "StoneClipshamLimestoneContact0.o" "StoneClipshamLimestoneContact.i1[0]"
		;
connectAttr "StoneClipshamLimestoneContact1.o" "StoneClipshamLimestoneContact.i1[1]"
		;
connectAttr "StoneClipshamLimestoneContact2.o" "StoneClipshamLimestoneContact.i1[2]"
		;
connectAttr "StoneClipshamLimestoneContact3.o" "StoneClipshamLimestoneContact.i1[3]"
		;
connectAttr "StoneClipshamLimestoneCalcareousGrain.ocr" "StoneClipshamLimestoneContact0.i1"
		;
connectAttr "StoneClipshamLimestoneSawCut.o1" "StoneClipshamLimestoneContact1.i1"
		;
connectAttr "StoneClipshamLimestoneCrystallite.ocr" "StoneClipshamLimestoneContact2.i1"
		;
connectAttr "StoneClipshamLimestoneDress.ocr" "StoneClipshamLimestoneContact3.i1"
		;
connectAttr "StoneClipshamLimestoneContact.o1" "StoneClipshamLimestoneScatterRange.ipr"
		;
connectAttr "StoneClipshamLimestoneScatterRange.opr" "StoneClipshamLimestoneScatter.v"
		;
connectAttr "StoneClipshamLimestoneBody.o1" "StoneClipshamLimestoneLinearRange.ipr"
		;
connectAttr "StoneClipshamLimestoneLinearRange.opr" "StoneClipshamLimestonePigment.v"
		;
connectAttr "StoneClipshamLimestoneRelief.o1" "StoneClipshamLimestoneStrike.bv";
connectAttr "StoneClipshamLimestonePigment.oc" "StoneClipshamLimestone.base_color"
		;
connectAttr "StoneClipshamLimestoneScatter.ocr" "StoneClipshamLimestone.specular_roughness"
		;
connectAttr "StoneClipshamLimestoneStrike.o" "StoneClipshamLimestone.n";
connectAttr "StoneClipshamLimestone.out" "StoneClipshamLimestoneSG.ss";
connectAttr "StoneClipshamLimestoneBenchShape.iog" "StoneClipshamLimestoneSG.dsm"
		 -na;
connectAttr "StoneClipshamLimestoneSG.msg" "materialInfo7.sg";
connectAttr "StoneClipshamLimestoneRelief.o1" "StoneClipshamLimestoneReading.i1x"
		;
connectAttr "StoneClipshamLimestoneScatter.ocr" "StoneClipshamLimestoneReading.i1y"
		;
connectAttr "StoneCarraraMarbleSedimentScale.o" "StoneCarraraMarbleSediment.uv";
connectAttr "StoneCarraraMarbleSedimentScale.ofs" "StoneCarraraMarbleSediment.fs"
		;
connectAttr "StoneCarraraMarbleGroundmassScale.o" "StoneCarraraMarbleGroundmass.uv"
		;
connectAttr "StoneCarraraMarbleGroundmassScale.ofs" "StoneCarraraMarbleGroundmass.fs"
		;
connectAttr "StoneCarraraMarbleFaultScale.o" "StoneCarraraMarbleFault.uv";
connectAttr "StoneCarraraMarbleFaultScale.ofs" "StoneCarraraMarbleFault.fs";
connectAttr "StoneCarraraMarbleFault.ocr" "StoneCarraraMarbleSparLineRange.ipr";
connectAttr "StoneCarraraMarbleSparLineRange.opr" "StoneCarraraMarbleSparLine.v"
		;
connectAttr "StoneCarraraMarbleSparLine.ocr" "StoneCarraraMarbleGraphite.ix";
connectAttr "StoneCarraraMarbleMineral0.o" "StoneCarraraMarbleMineral.i1[0]";
connectAttr "StoneCarraraMarbleMineral1.o" "StoneCarraraMarbleMineral.i1[1]";
connectAttr "StoneCarraraMarbleMineral2.o" "StoneCarraraMarbleMineral.i1[2]";
connectAttr "StoneCarraraMarbleSediment.ocr" "StoneCarraraMarbleMineral0.i1";
connectAttr "StoneCarraraMarbleGraphite.ox" "StoneCarraraMarbleMineral1.i1";
connectAttr "StoneCarraraMarbleGroundmass.ocr" "StoneCarraraMarbleMineral2.i1";
connectAttr "StoneCarraraMarbleHighPolish0.o" "StoneCarraraMarbleHighPolish.i1[0]"
		;
connectAttr "StoneCarraraMarbleHighPolish1.o" "StoneCarraraMarbleHighPolish.i1[1]"
		;
connectAttr "StoneCarraraMarbleHighPolish2.o" "StoneCarraraMarbleHighPolish.i1[2]"
		;
connectAttr "StoneCarraraMarbleSediment.ocr" "StoneCarraraMarbleHighPolish0.i1";
connectAttr "StoneCarraraMarbleGroundmass.ocr" "StoneCarraraMarbleHighPolish1.i1"
		;
connectAttr "StoneCarraraMarbleGraphite.ox" "StoneCarraraMarbleHighPolish2.i1";
connectAttr "StoneCarraraMarbleCrystalliteScale.o" "StoneCarraraMarbleCrystallite.uv"
		;
connectAttr "StoneCarraraMarbleCrystalliteScale.ofs" "StoneCarraraMarbleCrystallite.fs"
		;
connectAttr "StoneCarraraMarbleDressScale.o" "StoneCarraraMarbleDress.uv";
connectAttr "StoneCarraraMarbleDressScale.ofs" "StoneCarraraMarbleDress.fs";
connectAttr "StoneCarraraMarbleDress.ocr" "StoneCarraraMarbleExposure.c1r";
connectAttr "StoneCarraraMarbleCrystallite.ocr" "StoneCarraraMarbleExposure.c2r"
		;
connectAttr "StoneCarraraMarbleGraphite.ox" "StoneCarraraMarbleExposure.b";
connectAttr "StoneCarraraMarbleBody0.o" "StoneCarraraMarbleBody.i1[0]";
connectAttr "StoneCarraraMarbleBody1.o" "StoneCarraraMarbleBody.i1[1]";
connectAttr "StoneCarraraMarbleBody2.o" "StoneCarraraMarbleBody.i1[2]";
connectAttr "StoneCarraraMarbleMineral.o1" "StoneCarraraMarbleBody0.i1";
connectAttr "StoneCarraraMarbleExposure.opr" "StoneCarraraMarbleBody1.i1";
connectAttr "StoneCarraraMarbleDress.ocr" "StoneCarraraMarbleBody2.i1";
connectAttr "StoneCarraraMarbleRelief0.o" "StoneCarraraMarbleRelief.i1[0]";
connectAttr "StoneCarraraMarbleRelief1.o" "StoneCarraraMarbleRelief.i1[1]";
connectAttr "StoneCarraraMarbleHighPolish.o1" "StoneCarraraMarbleRelief0.i1";
connectAttr "StoneCarraraMarbleExposure.opr" "StoneCarraraMarbleRelief1.i1";
connectAttr "StoneCarraraMarbleContact0.o" "StoneCarraraMarbleContact.i1[0]";
connectAttr "StoneCarraraMarbleContact1.o" "StoneCarraraMarbleContact.i1[1]";
connectAttr "StoneCarraraMarbleContact2.o" "StoneCarraraMarbleContact.i1[2]";
connectAttr "StoneCarraraMarbleContact3.o" "StoneCarraraMarbleContact.i1[3]";
connectAttr "StoneCarraraMarbleGraphite.ox" "StoneCarraraMarbleContact0.i1";
connectAttr "StoneCarraraMarbleHighPolish.o1" "StoneCarraraMarbleContact1.i1";
connectAttr "StoneCarraraMarbleCrystallite.ocr" "StoneCarraraMarbleContact2.i1";
connectAttr "StoneCarraraMarbleDress.ocr" "StoneCarraraMarbleContact3.i1";
connectAttr "StoneCarraraMarbleContact.o1" "StoneCarraraMarbleScatterRange.ipr";
connectAttr "StoneCarraraMarbleScatterRange.opr" "StoneCarraraMarbleScatter.v";
connectAttr "StoneCarraraMarbleBody.o1" "StoneCarraraMarbleLinearRange.ipr";
connectAttr "StoneCarraraMarbleLinearRange.opr" "StoneCarraraMarblePigment.v";
connectAttr "StoneCarraraMarbleRelief.o1" "StoneCarraraMarbleStrike.bv";
connectAttr "StoneCarraraMarbleScatter.ocr" "StoneCarraraMarble.coat_roughness";
connectAttr "StoneCarraraMarblePigment.oc" "StoneCarraraMarble.base_color";
connectAttr "StoneCarraraMarbleScatter.ocr" "StoneCarraraMarble.specular_roughness"
		;
connectAttr "StoneCarraraMarbleStrike.o" "StoneCarraraMarble.n";
connectAttr "StoneCarraraMarble.out" "StoneCarraraMarbleSG.ss";
connectAttr "StoneCarraraMarbleBenchShape.iog" "StoneCarraraMarbleSG.dsm" -na;
connectAttr "StoneCarraraMarbleSG.msg" "materialInfo8.sg";
connectAttr "StoneCarraraMarbleRelief.o1" "StoneCarraraMarbleReading.i1x";
connectAttr "StoneCarraraMarbleScatter.ocr" "StoneCarraraMarbleReading.i1y";
connectAttr "StoneKilkennyBlackLimestoneSedimentScale.o" "StoneKilkennyBlackLimestoneSediment.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneSedimentScale.ofs" "StoneKilkennyBlackLimestoneSediment.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneGroundmassScale.o" "StoneKilkennyBlackLimestoneGroundmass.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneGroundmassScale.ofs" "StoneKilkennyBlackLimestoneGroundmass.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneShellsScale.o" "StoneKilkennyBlackLimestoneShells.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneShellsScale.ofs" "StoneKilkennyBlackLimestoneShells.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneShells.ocr" "StoneKilkennyBlackLimestoneShellWallRange.ipr"
		;
connectAttr "StoneKilkennyBlackLimestoneShellWallRange.opr" "StoneKilkennyBlackLimestoneShellWall.v"
		;
connectAttr "StoneKilkennyBlackLimestoneShells.ocr" "StoneKilkennyBlackLimestoneNegative.ix"
		;
connectAttr "StoneKilkennyBlackLimestoneCementScale.o" "StoneKilkennyBlackLimestoneCement.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneCementScale.ofs" "StoneKilkennyBlackLimestoneCement.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneSmallShells0.o" "StoneKilkennyBlackLimestoneSmallShells.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneSmallShells1.o" "StoneKilkennyBlackLimestoneSmallShells.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneSmallShells2.o" "StoneKilkennyBlackLimestoneSmallShells.i1[2]"
		;
connectAttr "StoneKilkennyBlackLimestoneShellWall.ocr" "StoneKilkennyBlackLimestoneSmallShells0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneCement.ocr" "StoneKilkennyBlackLimestoneSmallShells1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneGroundmass.ocr" "StoneKilkennyBlackLimestoneSmallShells2.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneStem0.o" "StoneKilkennyBlackLimestoneStem.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneStem1.o" "StoneKilkennyBlackLimestoneStem.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneStem2.o" "StoneKilkennyBlackLimestoneStem.i1[2]"
		;
connectAttr "StoneKilkennyBlackLimestoneShellWall.ocr" "StoneKilkennyBlackLimestoneStem0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneSediment.ocr" "StoneKilkennyBlackLimestoneStem1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneCement.ocr" "StoneKilkennyBlackLimestoneStem2.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneBuffed0.o" "StoneKilkennyBlackLimestoneBuffed.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneBuffed1.o" "StoneKilkennyBlackLimestoneBuffed.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneBuffed2.o" "StoneKilkennyBlackLimestoneBuffed.i1[2]"
		;
connectAttr "StoneKilkennyBlackLimestoneGroundmass.ocr" "StoneKilkennyBlackLimestoneBuffed0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneNegative.ox" "StoneKilkennyBlackLimestoneBuffed1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneSmallShells.o1" "StoneKilkennyBlackLimestoneBuffed2.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneCrystalliteScale.o" "StoneKilkennyBlackLimestoneCrystallite.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneCrystalliteScale.ofs" "StoneKilkennyBlackLimestoneCrystallite.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneDressScale.o" "StoneKilkennyBlackLimestoneDress.uv"
		;
connectAttr "StoneKilkennyBlackLimestoneDressScale.ofs" "StoneKilkennyBlackLimestoneDress.fs"
		;
connectAttr "StoneKilkennyBlackLimestoneDress.ocr" "StoneKilkennyBlackLimestoneExposure.c1r"
		;
connectAttr "StoneKilkennyBlackLimestoneCrystallite.ocr" "StoneKilkennyBlackLimestoneExposure.c2r"
		;
connectAttr "StoneKilkennyBlackLimestoneShellWall.ocr" "StoneKilkennyBlackLimestoneExposure.b"
		;
connectAttr "StoneKilkennyBlackLimestoneBody0.o" "StoneKilkennyBlackLimestoneBody.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneBody1.o" "StoneKilkennyBlackLimestoneBody.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneBody2.o" "StoneKilkennyBlackLimestoneBody.i1[2]"
		;
connectAttr "StoneKilkennyBlackLimestoneStem.o1" "StoneKilkennyBlackLimestoneBody0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneExposure.opr" "StoneKilkennyBlackLimestoneBody1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneDress.ocr" "StoneKilkennyBlackLimestoneBody2.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneRelief0.o" "StoneKilkennyBlackLimestoneRelief.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneRelief1.o" "StoneKilkennyBlackLimestoneRelief.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneBuffed.o1" "StoneKilkennyBlackLimestoneRelief0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneExposure.opr" "StoneKilkennyBlackLimestoneRelief1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneContact0.o" "StoneKilkennyBlackLimestoneContact.i1[0]"
		;
connectAttr "StoneKilkennyBlackLimestoneContact1.o" "StoneKilkennyBlackLimestoneContact.i1[1]"
		;
connectAttr "StoneKilkennyBlackLimestoneContact2.o" "StoneKilkennyBlackLimestoneContact.i1[2]"
		;
connectAttr "StoneKilkennyBlackLimestoneContact3.o" "StoneKilkennyBlackLimestoneContact.i1[3]"
		;
connectAttr "StoneKilkennyBlackLimestoneShellWall.ocr" "StoneKilkennyBlackLimestoneContact0.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneBuffed.o1" "StoneKilkennyBlackLimestoneContact1.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneCrystallite.ocr" "StoneKilkennyBlackLimestoneContact2.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneDress.ocr" "StoneKilkennyBlackLimestoneContact3.i1"
		;
connectAttr "StoneKilkennyBlackLimestoneContact.o1" "StoneKilkennyBlackLimestoneScatterRange.ipr"
		;
connectAttr "StoneKilkennyBlackLimestoneScatterRange.opr" "StoneKilkennyBlackLimestoneScatter.v"
		;
connectAttr "StoneKilkennyBlackLimestoneBody.o1" "StoneKilkennyBlackLimestoneLinearRange.ipr"
		;
connectAttr "StoneKilkennyBlackLimestoneLinearRange.opr" "StoneKilkennyBlackLimestonePigment.v"
		;
connectAttr "StoneKilkennyBlackLimestoneRelief.o1" "StoneKilkennyBlackLimestoneStrike.bv"
		;
connectAttr "StoneKilkennyBlackLimestoneScatter.ocr" "StoneKilkennyBlackLimestone.coat_roughness"
		;
connectAttr "StoneKilkennyBlackLimestonePigment.oc" "StoneKilkennyBlackLimestone.base_color"
		;
connectAttr "StoneKilkennyBlackLimestoneScatter.ocr" "StoneKilkennyBlackLimestone.specular_roughness"
		;
connectAttr "StoneKilkennyBlackLimestoneStrike.o" "StoneKilkennyBlackLimestone.n"
		;
connectAttr "StoneKilkennyBlackLimestone.out" "StoneKilkennyBlackLimestoneSG.ss"
		;
connectAttr "StoneKilkennyBlackLimestoneBenchShape.iog" "StoneKilkennyBlackLimestoneSG.dsm"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneSG.msg" "materialInfo9.sg";
connectAttr "StoneKilkennyBlackLimestoneRelief.o1" "StoneKilkennyBlackLimestoneReading.i1x"
		;
connectAttr "StoneKilkennyBlackLimestoneScatter.ocr" "StoneKilkennyBlackLimestoneReading.i1y"
		;
connectAttr "StoneSerpentineSedimentScale.o" "StoneSerpentineSediment.uv";
connectAttr "StoneSerpentineSedimentScale.ofs" "StoneSerpentineSediment.fs";
connectAttr "StoneSerpentineGroundmassScale.o" "StoneSerpentineGroundmass.uv";
connectAttr "StoneSerpentineGroundmassScale.ofs" "StoneSerpentineGroundmass.fs";
connectAttr "StoneSerpentineFaultScale.o" "StoneSerpentineFault.uv";
connectAttr "StoneSerpentineFaultScale.ofs" "StoneSerpentineFault.fs";
connectAttr "StoneSerpentineFault.ocr" "StoneSerpentineSparLineRange.ipr";
connectAttr "StoneSerpentineSparLineRange.opr" "StoneSerpentineSparLine.v";
connectAttr "StoneSerpentineSutureScale.o" "StoneSerpentineSuture.uv";
connectAttr "StoneSerpentineSutureScale.ofs" "StoneSerpentineSuture.fs";
connectAttr "StoneSerpentineSuture.ocr" "StoneSerpentineStringersRange.ipr";
connectAttr "StoneSerpentineStringersRange.opr" "StoneSerpentineStringers.v";
connectAttr "StoneSerpentineSparLine.ocr" "StoneSerpentineInterlock.c2r";
connectAttr "StoneSerpentineStringers.ocr" "StoneSerpentineInterlock.b";
connectAttr "StoneSerpentineMineral0.o" "StoneSerpentineMineral.i1[0]";
connectAttr "StoneSerpentineMineral1.o" "StoneSerpentineMineral.i1[1]";
connectAttr "StoneSerpentineMineral2.o" "StoneSerpentineMineral.i1[2]";
connectAttr "StoneSerpentineSediment.ocr" "StoneSerpentineMineral0.i1";
connectAttr "StoneSerpentineInterlock.opr" "StoneSerpentineMineral1.i1";
connectAttr "StoneSerpentineGroundmass.ocr" "StoneSerpentineMineral2.i1";
connectAttr "StoneSerpentineHighPolish0.o" "StoneSerpentineHighPolish.i1[0]";
connectAttr "StoneSerpentineHighPolish1.o" "StoneSerpentineHighPolish.i1[1]";
connectAttr "StoneSerpentineHighPolish2.o" "StoneSerpentineHighPolish.i1[2]";
connectAttr "StoneSerpentineSediment.ocr" "StoneSerpentineHighPolish0.i1";
connectAttr "StoneSerpentineGroundmass.ocr" "StoneSerpentineHighPolish1.i1";
connectAttr "StoneSerpentineInterlock.opr" "StoneSerpentineHighPolish2.i1";
connectAttr "StoneSerpentineCrystalliteScale.o" "StoneSerpentineCrystallite.uv";
connectAttr "StoneSerpentineCrystalliteScale.ofs" "StoneSerpentineCrystallite.fs"
		;
connectAttr "StoneSerpentineDressScale.o" "StoneSerpentineDress.uv";
connectAttr "StoneSerpentineDressScale.ofs" "StoneSerpentineDress.fs";
connectAttr "StoneSerpentineDress.ocr" "StoneSerpentineExposure.c1r";
connectAttr "StoneSerpentineCrystallite.ocr" "StoneSerpentineExposure.c2r";
connectAttr "StoneSerpentineInterlock.opr" "StoneSerpentineExposure.b";
connectAttr "StoneSerpentineBody0.o" "StoneSerpentineBody.i1[0]";
connectAttr "StoneSerpentineBody1.o" "StoneSerpentineBody.i1[1]";
connectAttr "StoneSerpentineBody2.o" "StoneSerpentineBody.i1[2]";
connectAttr "StoneSerpentineMineral.o1" "StoneSerpentineBody0.i1";
connectAttr "StoneSerpentineExposure.opr" "StoneSerpentineBody1.i1";
connectAttr "StoneSerpentineDress.ocr" "StoneSerpentineBody2.i1";
connectAttr "StoneSerpentineRelief0.o" "StoneSerpentineRelief.i1[0]";
connectAttr "StoneSerpentineRelief1.o" "StoneSerpentineRelief.i1[1]";
connectAttr "StoneSerpentineHighPolish.o1" "StoneSerpentineRelief0.i1";
connectAttr "StoneSerpentineExposure.opr" "StoneSerpentineRelief1.i1";
connectAttr "StoneSerpentineContact0.o" "StoneSerpentineContact.i1[0]";
connectAttr "StoneSerpentineContact1.o" "StoneSerpentineContact.i1[1]";
connectAttr "StoneSerpentineContact2.o" "StoneSerpentineContact.i1[2]";
connectAttr "StoneSerpentineContact3.o" "StoneSerpentineContact.i1[3]";
connectAttr "StoneSerpentineInterlock.opr" "StoneSerpentineContact0.i1";
connectAttr "StoneSerpentineHighPolish.o1" "StoneSerpentineContact1.i1";
connectAttr "StoneSerpentineCrystallite.ocr" "StoneSerpentineContact2.i1";
connectAttr "StoneSerpentineDress.ocr" "StoneSerpentineContact3.i1";
connectAttr "StoneSerpentineContact.o1" "StoneSerpentineScatterRange.ipr";
connectAttr "StoneSerpentineScatterRange.opr" "StoneSerpentineScatter.v";
connectAttr "StoneSerpentineBody.o1" "StoneSerpentineLinearRange.ipr";
connectAttr "StoneSerpentineLinearRange.opr" "StoneSerpentinePigment.v";
connectAttr "StoneSerpentineRelief.o1" "StoneSerpentineStrike.bv";
connectAttr "StoneSerpentineScatter.ocr" "StoneSerpentine.coat_roughness";
connectAttr "StoneSerpentinePigment.oc" "StoneSerpentine.base_color";
connectAttr "StoneSerpentineScatter.ocr" "StoneSerpentine.specular_roughness";
connectAttr "StoneSerpentineStrike.o" "StoneSerpentine.n";
connectAttr "StoneSerpentine.out" "StoneSerpentineSG.ss";
connectAttr "StoneSerpentineBenchShape.iog" "StoneSerpentineSG.dsm" -na;
connectAttr "StoneSerpentineSG.msg" "materialInfo10.sg";
connectAttr "StoneSerpentineRelief.o1" "StoneSerpentineReading.i1x";
connectAttr "StoneSerpentineScatter.ocr" "StoneSerpentineReading.i1y";
connectAttr "StoneAberdeenGraniteSedimentScale.o" "StoneAberdeenGraniteSediment.uv"
		;
connectAttr "StoneAberdeenGraniteSedimentScale.ofs" "StoneAberdeenGraniteSediment.fs"
		;
connectAttr "StoneAberdeenGraniteGroundmassScale.o" "StoneAberdeenGraniteGroundmass.uv"
		;
connectAttr "StoneAberdeenGraniteGroundmassScale.ofs" "StoneAberdeenGraniteGroundmass.fs"
		;
connectAttr "StoneAberdeenGraniteAggregateScale.o" "StoneAberdeenGraniteAggregate.uv"
		;
connectAttr "StoneAberdeenGraniteAggregateScale.ofs" "StoneAberdeenGraniteAggregate.fs"
		;
connectAttr "StoneAberdeenGraniteAggregate.ocr" "StoneAberdeenGraniteFacetRange.ipr"
		;
connectAttr "StoneAberdeenGraniteFacetRange.opr" "StoneAberdeenGraniteFacet.v";
connectAttr "StoneAberdeenGraniteMicaScale.o" "StoneAberdeenGraniteMica.uv";
connectAttr "StoneAberdeenGraniteMicaScale.ofs" "StoneAberdeenGraniteMica.fs";
connectAttr "StoneAberdeenGraniteMica.ocr" "StoneAberdeenGraniteDarkFleckRange.ipr"
		;
connectAttr "StoneAberdeenGraniteDarkFleckRange.opr" "StoneAberdeenGraniteDarkFleck.v"
		;
connectAttr "StoneAberdeenGraniteMinerals0.o" "StoneAberdeenGraniteMinerals.i1[0]"
		;
connectAttr "StoneAberdeenGraniteMinerals1.o" "StoneAberdeenGraniteMinerals.i1[1]"
		;
connectAttr "StoneAberdeenGraniteMinerals2.o" "StoneAberdeenGraniteMinerals.i1[2]"
		;
connectAttr "StoneAberdeenGraniteMinerals3.o" "StoneAberdeenGraniteMinerals.i1[3]"
		;
connectAttr "StoneAberdeenGraniteSediment.ocr" "StoneAberdeenGraniteMinerals0.i1"
		;
connectAttr "StoneAberdeenGraniteGroundmass.ocr" "StoneAberdeenGraniteMinerals1.i1"
		;
connectAttr "StoneAberdeenGraniteFacet.ocr" "StoneAberdeenGraniteMinerals2.i1";
connectAttr "StoneAberdeenGraniteDarkFleck.ocr" "StoneAberdeenGraniteMinerals3.i1"
		;
connectAttr "StoneAberdeenGraniteCrush0.o" "StoneAberdeenGraniteCrush.i1[0]";
connectAttr "StoneAberdeenGraniteCrush1.o" "StoneAberdeenGraniteCrush.i1[1]";
connectAttr "StoneAberdeenGraniteCrush2.o" "StoneAberdeenGraniteCrush.i1[2]";
connectAttr "StoneAberdeenGraniteFacet.ocr" "StoneAberdeenGraniteCrush0.i1";
connectAttr "StoneAberdeenGraniteGroundmass.ocr" "StoneAberdeenGraniteCrush1.i1"
		;
connectAttr "StoneAberdeenGraniteMica.ocr" "StoneAberdeenGraniteCrush2.i1";
connectAttr "StoneAberdeenGraniteCrystalliteScale.o" "StoneAberdeenGraniteCrystallite.uv"
		;
connectAttr "StoneAberdeenGraniteCrystalliteScale.ofs" "StoneAberdeenGraniteCrystallite.fs"
		;
connectAttr "StoneAberdeenGraniteDressScale.o" "StoneAberdeenGraniteDress.uv";
connectAttr "StoneAberdeenGraniteDressScale.ofs" "StoneAberdeenGraniteDress.fs";
connectAttr "StoneAberdeenGraniteDress.ocr" "StoneAberdeenGraniteExposure.c1r";
connectAttr "StoneAberdeenGraniteCrystallite.ocr" "StoneAberdeenGraniteExposure.c2r"
		;
connectAttr "StoneAberdeenGraniteDarkFleck.ocr" "StoneAberdeenGraniteExposure.b"
		;
connectAttr "StoneAberdeenGraniteBody0.o" "StoneAberdeenGraniteBody.i1[0]";
connectAttr "StoneAberdeenGraniteBody1.o" "StoneAberdeenGraniteBody.i1[1]";
connectAttr "StoneAberdeenGraniteBody2.o" "StoneAberdeenGraniteBody.i1[2]";
connectAttr "StoneAberdeenGraniteMinerals.o1" "StoneAberdeenGraniteBody0.i1";
connectAttr "StoneAberdeenGraniteExposure.opr" "StoneAberdeenGraniteBody1.i1";
connectAttr "StoneAberdeenGraniteDress.ocr" "StoneAberdeenGraniteBody2.i1";
connectAttr "StoneAberdeenGraniteRelief0.o" "StoneAberdeenGraniteRelief.i1[0]";
connectAttr "StoneAberdeenGraniteRelief1.o" "StoneAberdeenGraniteRelief.i1[1]";
connectAttr "StoneAberdeenGraniteCrush.o1" "StoneAberdeenGraniteRelief0.i1";
connectAttr "StoneAberdeenGraniteExposure.opr" "StoneAberdeenGraniteRelief1.i1";
connectAttr "StoneAberdeenGraniteContact0.o" "StoneAberdeenGraniteContact.i1[0]"
		;
connectAttr "StoneAberdeenGraniteContact1.o" "StoneAberdeenGraniteContact.i1[1]"
		;
connectAttr "StoneAberdeenGraniteContact2.o" "StoneAberdeenGraniteContact.i1[2]"
		;
connectAttr "StoneAberdeenGraniteContact3.o" "StoneAberdeenGraniteContact.i1[3]"
		;
connectAttr "StoneAberdeenGraniteDarkFleck.ocr" "StoneAberdeenGraniteContact0.i1"
		;
connectAttr "StoneAberdeenGraniteCrush.o1" "StoneAberdeenGraniteContact1.i1";
connectAttr "StoneAberdeenGraniteCrystallite.ocr" "StoneAberdeenGraniteContact2.i1"
		;
connectAttr "StoneAberdeenGraniteDress.ocr" "StoneAberdeenGraniteContact3.i1";
connectAttr "StoneAberdeenGraniteContact.o1" "StoneAberdeenGraniteScatterRange.ipr"
		;
connectAttr "StoneAberdeenGraniteScatterRange.opr" "StoneAberdeenGraniteScatter.v"
		;
connectAttr "StoneAberdeenGraniteBody.o1" "StoneAberdeenGraniteLinearRange.ipr";
connectAttr "StoneAberdeenGraniteLinearRange.opr" "StoneAberdeenGranitePigment.v"
		;
connectAttr "StoneAberdeenGraniteRelief.o1" "StoneAberdeenGraniteStrike.bv";
connectAttr "StoneAberdeenGranitePigment.oc" "StoneAberdeenGranite.base_color";
connectAttr "StoneAberdeenGraniteScatter.ocr" "StoneAberdeenGranite.specular_roughness"
		;
connectAttr "StoneAberdeenGraniteStrike.o" "StoneAberdeenGranite.n";
connectAttr "StoneAberdeenGranite.out" "StoneAberdeenGraniteSG.ss";
connectAttr "StoneAberdeenGraniteBenchShape.iog" "StoneAberdeenGraniteSG.dsm" -na
		;
connectAttr "StoneAberdeenGraniteSG.msg" "materialInfo11.sg";
connectAttr "StoneAberdeenGraniteRelief.o1" "StoneAberdeenGraniteReading.i1x";
connectAttr "StoneAberdeenGraniteScatter.ocr" "StoneAberdeenGraniteReading.i1y";
connectAttr "StoneSandstoneGrindstoneSedimentScale.o" "StoneSandstoneGrindstoneSediment.uv"
		;
connectAttr "StoneSandstoneGrindstoneSedimentScale.ofs" "StoneSandstoneGrindstoneSediment.fs"
		;
connectAttr "StoneSandstoneGrindstoneGroundmassScale.o" "StoneSandstoneGrindstoneGroundmass.uv"
		;
connectAttr "StoneSandstoneGrindstoneGroundmassScale.ofs" "StoneSandstoneGrindstoneGroundmass.fs"
		;
connectAttr "StoneSandstoneGrindstoneChiselScale.o" "StoneSandstoneGrindstoneChisel.uv"
		;
connectAttr "StoneSandstoneGrindstoneChiselScale.ofs" "StoneSandstoneGrindstoneChisel.fs"
		;
connectAttr "StoneSandstoneGrindstoneChiselSwell.o" "StoneSandstoneGrindstoneChiselScale.ofv"
		;
connectAttr "StoneSandstoneGrindstoneSediment.ocr" "StoneSandstoneGrindstoneChiselSwell.i1"
		;
connectAttr "StoneSandstoneGrindstonePointScale.o" "StoneSandstoneGrindstonePoint.uv"
		;
connectAttr "StoneSandstoneGrindstonePointScale.ofs" "StoneSandstoneGrindstonePoint.fs"
		;
connectAttr "StoneSandstoneGrindstoneRedBed0.o" "StoneSandstoneGrindstoneRedBed.i1[0]"
		;
connectAttr "StoneSandstoneGrindstoneRedBed1.o" "StoneSandstoneGrindstoneRedBed.i1[1]"
		;
connectAttr "StoneSandstoneGrindstoneRedBed2.o" "StoneSandstoneGrindstoneRedBed.i1[2]"
		;
connectAttr "StoneSandstoneGrindstoneRedBed3.o" "StoneSandstoneGrindstoneRedBed.i1[3]"
		;
connectAttr "StoneSandstoneGrindstoneSediment.ocr" "StoneSandstoneGrindstoneRedBed0.i1"
		;
connectAttr "StoneSandstoneGrindstoneGroundmass.ocr" "StoneSandstoneGrindstoneRedBed1.i1"
		;
connectAttr "StoneSandstoneGrindstoneChisel.ocr" "StoneSandstoneGrindstoneRedBed2.i1"
		;
connectAttr "StoneSandstoneGrindstonePoint.ocr" "StoneSandstoneGrindstoneRedBed3.i1"
		;
connectAttr "StoneSandstoneGrindstoneDressing0.o" "StoneSandstoneGrindstoneDressing.i1[0]"
		;
connectAttr "StoneSandstoneGrindstoneDressing1.o" "StoneSandstoneGrindstoneDressing.i1[1]"
		;
connectAttr "StoneSandstoneGrindstoneDressing2.o" "StoneSandstoneGrindstoneDressing.i1[2]"
		;
connectAttr "StoneSandstoneGrindstoneChisel.ocr" "StoneSandstoneGrindstoneDressing0.i1"
		;
connectAttr "StoneSandstoneGrindstoneGroundmass.ocr" "StoneSandstoneGrindstoneDressing1.i1"
		;
connectAttr "StoneSandstoneGrindstoneSediment.ocr" "StoneSandstoneGrindstoneDressing2.i1"
		;
connectAttr "StoneSandstoneGrindstoneCrystalliteScale.o" "StoneSandstoneGrindstoneCrystallite.uv"
		;
connectAttr "StoneSandstoneGrindstoneCrystalliteScale.ofs" "StoneSandstoneGrindstoneCrystallite.fs"
		;
connectAttr "StoneSandstoneGrindstoneDressScale.o" "StoneSandstoneGrindstoneDress.uv"
		;
connectAttr "StoneSandstoneGrindstoneDressScale.ofs" "StoneSandstoneGrindstoneDress.fs"
		;
connectAttr "StoneSandstoneGrindstoneDress.ocr" "StoneSandstoneGrindstoneExposure.c1r"
		;
connectAttr "StoneSandstoneGrindstoneCrystallite.ocr" "StoneSandstoneGrindstoneExposure.c2r"
		;
connectAttr "StoneSandstoneGrindstonePoint.ocr" "StoneSandstoneGrindstoneExposure.b"
		;
connectAttr "StoneSandstoneGrindstoneBody0.o" "StoneSandstoneGrindstoneBody.i1[0]"
		;
connectAttr "StoneSandstoneGrindstoneBody1.o" "StoneSandstoneGrindstoneBody.i1[1]"
		;
connectAttr "StoneSandstoneGrindstoneBody2.o" "StoneSandstoneGrindstoneBody.i1[2]"
		;
connectAttr "StoneSandstoneGrindstoneRedBed.o1" "StoneSandstoneGrindstoneBody0.i1"
		;
connectAttr "StoneSandstoneGrindstoneExposure.opr" "StoneSandstoneGrindstoneBody1.i1"
		;
connectAttr "StoneSandstoneGrindstoneDress.ocr" "StoneSandstoneGrindstoneBody2.i1"
		;
connectAttr "StoneSandstoneGrindstoneRelief0.o" "StoneSandstoneGrindstoneRelief.i1[0]"
		;
connectAttr "StoneSandstoneGrindstoneRelief1.o" "StoneSandstoneGrindstoneRelief.i1[1]"
		;
connectAttr "StoneSandstoneGrindstoneDressing.o1" "StoneSandstoneGrindstoneRelief0.i1"
		;
connectAttr "StoneSandstoneGrindstoneExposure.opr" "StoneSandstoneGrindstoneRelief1.i1"
		;
connectAttr "StoneSandstoneGrindstoneContact0.o" "StoneSandstoneGrindstoneContact.i1[0]"
		;
connectAttr "StoneSandstoneGrindstoneContact1.o" "StoneSandstoneGrindstoneContact.i1[1]"
		;
connectAttr "StoneSandstoneGrindstoneContact2.o" "StoneSandstoneGrindstoneContact.i1[2]"
		;
connectAttr "StoneSandstoneGrindstoneContact3.o" "StoneSandstoneGrindstoneContact.i1[3]"
		;
connectAttr "StoneSandstoneGrindstonePoint.ocr" "StoneSandstoneGrindstoneContact0.i1"
		;
connectAttr "StoneSandstoneGrindstoneDressing.o1" "StoneSandstoneGrindstoneContact1.i1"
		;
connectAttr "StoneSandstoneGrindstoneCrystallite.ocr" "StoneSandstoneGrindstoneContact2.i1"
		;
connectAttr "StoneSandstoneGrindstoneDress.ocr" "StoneSandstoneGrindstoneContact3.i1"
		;
connectAttr "StoneSandstoneGrindstoneContact.o1" "StoneSandstoneGrindstoneScatterRange.ipr"
		;
connectAttr "StoneSandstoneGrindstoneScatterRange.opr" "StoneSandstoneGrindstoneScatter.v"
		;
connectAttr "StoneSandstoneGrindstoneBody.o1" "StoneSandstoneGrindstoneLinearRange.ipr"
		;
connectAttr "StoneSandstoneGrindstoneLinearRange.opr" "StoneSandstoneGrindstonePigment.v"
		;
connectAttr "StoneSandstoneGrindstoneRelief.o1" "StoneSandstoneGrindstoneStrike.bv"
		;
connectAttr "StoneSandstoneGrindstonePigment.oc" "StoneSandstoneGrindstone.base_color"
		;
connectAttr "StoneSandstoneGrindstoneScatter.ocr" "StoneSandstoneGrindstone.specular_roughness"
		;
connectAttr "StoneSandstoneGrindstoneStrike.o" "StoneSandstoneGrindstone.n";
connectAttr "StoneSandstoneGrindstone.out" "StoneSandstoneGrindstoneSG.ss";
connectAttr "StoneSandstoneGrindstoneBenchShape.iog" "StoneSandstoneGrindstoneSG.dsm"
		 -na;
connectAttr "StoneSandstoneGrindstoneSG.msg" "materialInfo12.sg";
connectAttr "StoneSandstoneGrindstoneRelief.o1" "StoneSandstoneGrindstoneReading.i1x"
		;
connectAttr "StoneSandstoneGrindstoneScatter.ocr" "StoneSandstoneGrindstoneReading.i1y"
		;
connectAttr "StoneAlabasterSedimentScale.o" "StoneAlabasterSediment.uv";
connectAttr "StoneAlabasterSedimentScale.ofs" "StoneAlabasterSediment.fs";
connectAttr "StoneAlabasterGroundmassScale.o" "StoneAlabasterGroundmass.uv";
connectAttr "StoneAlabasterGroundmassScale.ofs" "StoneAlabasterGroundmass.fs";
connectAttr "StoneAlabasterFaultScale.o" "StoneAlabasterFault.uv";
connectAttr "StoneAlabasterFaultScale.ofs" "StoneAlabasterFault.fs";
connectAttr "StoneAlabasterFault.ocr" "StoneAlabasterSparLineRange.ipr";
connectAttr "StoneAlabasterSparLineRange.opr" "StoneAlabasterSparLine.v";
connectAttr "StoneAlabasterGypsumScale.o" "StoneAlabasterGypsum.uv";
connectAttr "StoneAlabasterGypsumScale.ofs" "StoneAlabasterGypsum.fs";
connectAttr "StoneAlabasterGypsumSwell.o" "StoneAlabasterGypsumScale.ofv";
connectAttr "StoneAlabasterFault.ocr" "StoneAlabasterGypsumSwell.i1";
connectAttr "StoneAlabasterHoney0.o" "StoneAlabasterHoney.i1[0]";
connectAttr "StoneAlabasterHoney1.o" "StoneAlabasterHoney.i1[1]";
connectAttr "StoneAlabasterGypsum.ocr" "StoneAlabasterHoney0.i1";
connectAttr "StoneAlabasterSparLine.ocr" "StoneAlabasterHoney1.i1";
connectAttr "StoneAlabasterMineral0.o" "StoneAlabasterMineral.i1[0]";
connectAttr "StoneAlabasterMineral1.o" "StoneAlabasterMineral.i1[1]";
connectAttr "StoneAlabasterMineral2.o" "StoneAlabasterMineral.i1[2]";
connectAttr "StoneAlabasterSediment.ocr" "StoneAlabasterMineral0.i1";
connectAttr "StoneAlabasterHoney.o1" "StoneAlabasterMineral1.i1";
connectAttr "StoneAlabasterGroundmass.ocr" "StoneAlabasterMineral2.i1";
connectAttr "StoneAlabasterHighPolish0.o" "StoneAlabasterHighPolish.i1[0]";
connectAttr "StoneAlabasterHighPolish1.o" "StoneAlabasterHighPolish.i1[1]";
connectAttr "StoneAlabasterHighPolish2.o" "StoneAlabasterHighPolish.i1[2]";
connectAttr "StoneAlabasterSediment.ocr" "StoneAlabasterHighPolish0.i1";
connectAttr "StoneAlabasterGroundmass.ocr" "StoneAlabasterHighPolish1.i1";
connectAttr "StoneAlabasterHoney.o1" "StoneAlabasterHighPolish2.i1";
connectAttr "StoneAlabasterCrystalliteScale.o" "StoneAlabasterCrystallite.uv";
connectAttr "StoneAlabasterCrystalliteScale.ofs" "StoneAlabasterCrystallite.fs";
connectAttr "StoneAlabasterDressScale.o" "StoneAlabasterDress.uv";
connectAttr "StoneAlabasterDressScale.ofs" "StoneAlabasterDress.fs";
connectAttr "StoneAlabasterDress.ocr" "StoneAlabasterExposure.c1r";
connectAttr "StoneAlabasterCrystallite.ocr" "StoneAlabasterExposure.c2r";
connectAttr "StoneAlabasterHoney.o1" "StoneAlabasterExposure.b";
connectAttr "StoneAlabasterBody0.o" "StoneAlabasterBody.i1[0]";
connectAttr "StoneAlabasterBody1.o" "StoneAlabasterBody.i1[1]";
connectAttr "StoneAlabasterBody2.o" "StoneAlabasterBody.i1[2]";
connectAttr "StoneAlabasterMineral.o1" "StoneAlabasterBody0.i1";
connectAttr "StoneAlabasterExposure.opr" "StoneAlabasterBody1.i1";
connectAttr "StoneAlabasterDress.ocr" "StoneAlabasterBody2.i1";
connectAttr "StoneAlabasterRelief0.o" "StoneAlabasterRelief.i1[0]";
connectAttr "StoneAlabasterRelief1.o" "StoneAlabasterRelief.i1[1]";
connectAttr "StoneAlabasterHighPolish.o1" "StoneAlabasterRelief0.i1";
connectAttr "StoneAlabasterExposure.opr" "StoneAlabasterRelief1.i1";
connectAttr "StoneAlabasterContact0.o" "StoneAlabasterContact.i1[0]";
connectAttr "StoneAlabasterContact1.o" "StoneAlabasterContact.i1[1]";
connectAttr "StoneAlabasterContact2.o" "StoneAlabasterContact.i1[2]";
connectAttr "StoneAlabasterContact3.o" "StoneAlabasterContact.i1[3]";
connectAttr "StoneAlabasterHoney.o1" "StoneAlabasterContact0.i1";
connectAttr "StoneAlabasterHighPolish.o1" "StoneAlabasterContact1.i1";
connectAttr "StoneAlabasterCrystallite.ocr" "StoneAlabasterContact2.i1";
connectAttr "StoneAlabasterDress.ocr" "StoneAlabasterContact3.i1";
connectAttr "StoneAlabasterContact.o1" "StoneAlabasterScatterRange.ipr";
connectAttr "StoneAlabasterScatterRange.opr" "StoneAlabasterScatter.v";
connectAttr "StoneAlabasterBody.o1" "StoneAlabasterLinearRange.ipr";
connectAttr "StoneAlabasterLinearRange.opr" "StoneAlabasterPigment.v";
connectAttr "StoneAlabasterRelief.o1" "StoneAlabasterStrike.bv";
connectAttr "StoneAlabasterScatter.ocr" "StoneAlabaster.coat_roughness";
connectAttr "StoneAlabasterPigment.oc" "StoneAlabaster.base_color";
connectAttr "StoneAlabasterScatter.ocr" "StoneAlabaster.specular_roughness";
connectAttr "StoneAlabasterStrike.o" "StoneAlabaster.n";
connectAttr "StoneAlabaster.out" "StoneAlabasterSG.ss";
connectAttr "StoneAlabasterBenchShape.iog" "StoneAlabasterSG.dsm" -na;
connectAttr "StoneAlabasterSG.msg" "materialInfo13.sg";
connectAttr "StoneAlabasterRelief.o1" "StoneAlabasterReading.i1x";
connectAttr "StoneAlabasterScatter.ocr" "StoneAlabasterReading.i1y";
connectAttr "StoneYorkshireGritstoneSedimentScale.o" "StoneYorkshireGritstoneSediment.uv"
		;
connectAttr "StoneYorkshireGritstoneSedimentScale.ofs" "StoneYorkshireGritstoneSediment.fs"
		;
connectAttr "StoneYorkshireGritstoneGroundmassScale.o" "StoneYorkshireGritstoneGroundmass.uv"
		;
connectAttr "StoneYorkshireGritstoneGroundmassScale.ofs" "StoneYorkshireGritstoneGroundmass.fs"
		;
connectAttr "StoneYorkshireGritstoneSilicateScale.o" "StoneYorkshireGritstoneSilicate.uv"
		;
connectAttr "StoneYorkshireGritstoneSilicateScale.ofs" "StoneYorkshireGritstoneSilicate.fs"
		;
connectAttr "StoneYorkshireGritstoneSilicate.ocr" "StoneYorkshireGritstoneBeddingRange.ipr"
		;
connectAttr "StoneYorkshireGritstoneBeddingRange.opr" "StoneYorkshireGritstoneBedding.v"
		;
connectAttr "StoneYorkshireGritstoneClastScale.o" "StoneYorkshireGritstoneClast.uv"
		;
connectAttr "StoneYorkshireGritstoneClastScale.ofs" "StoneYorkshireGritstoneClast.fs"
		;
connectAttr "StoneYorkshireGritstoneRustBed0.o" "StoneYorkshireGritstoneRustBed.i1[0]"
		;
connectAttr "StoneYorkshireGritstoneRustBed1.o" "StoneYorkshireGritstoneRustBed.i1[1]"
		;
connectAttr "StoneYorkshireGritstoneRustBed2.o" "StoneYorkshireGritstoneRustBed.i1[2]"
		;
connectAttr "StoneYorkshireGritstoneRustBed3.o" "StoneYorkshireGritstoneRustBed.i1[3]"
		;
connectAttr "StoneYorkshireGritstoneSediment.ocr" "StoneYorkshireGritstoneRustBed0.i1"
		;
connectAttr "StoneYorkshireGritstoneBedding.ocr" "StoneYorkshireGritstoneRustBed1.i1"
		;
connectAttr "StoneYorkshireGritstoneGroundmass.ocr" "StoneYorkshireGritstoneRustBed2.i1"
		;
connectAttr "StoneYorkshireGritstoneClast.ocr" "StoneYorkshireGritstoneRustBed3.i1"
		;
connectAttr "StoneYorkshireGritstoneSplitFace0.o" "StoneYorkshireGritstoneSplitFace.i1[0]"
		;
connectAttr "StoneYorkshireGritstoneSplitFace1.o" "StoneYorkshireGritstoneSplitFace.i1[1]"
		;
connectAttr "StoneYorkshireGritstoneSplitFace2.o" "StoneYorkshireGritstoneSplitFace.i1[2]"
		;
connectAttr "StoneYorkshireGritstoneBedding.ocr" "StoneYorkshireGritstoneSplitFace0.i1"
		;
connectAttr "StoneYorkshireGritstoneClast.ocr" "StoneYorkshireGritstoneSplitFace1.i1"
		;
connectAttr "StoneYorkshireGritstoneGroundmass.ocr" "StoneYorkshireGritstoneSplitFace2.i1"
		;
connectAttr "StoneYorkshireGritstoneCrystalliteScale.o" "StoneYorkshireGritstoneCrystallite.uv"
		;
connectAttr "StoneYorkshireGritstoneCrystalliteScale.ofs" "StoneYorkshireGritstoneCrystallite.fs"
		;
connectAttr "StoneYorkshireGritstoneDressScale.o" "StoneYorkshireGritstoneDress.uv"
		;
connectAttr "StoneYorkshireGritstoneDressScale.ofs" "StoneYorkshireGritstoneDress.fs"
		;
connectAttr "StoneYorkshireGritstoneDress.ocr" "StoneYorkshireGritstoneExposure.c1r"
		;
connectAttr "StoneYorkshireGritstoneCrystallite.ocr" "StoneYorkshireGritstoneExposure.c2r"
		;
connectAttr "StoneYorkshireGritstoneClast.ocr" "StoneYorkshireGritstoneExposure.b"
		;
connectAttr "StoneYorkshireGritstoneBody0.o" "StoneYorkshireGritstoneBody.i1[0]"
		;
connectAttr "StoneYorkshireGritstoneBody1.o" "StoneYorkshireGritstoneBody.i1[1]"
		;
connectAttr "StoneYorkshireGritstoneBody2.o" "StoneYorkshireGritstoneBody.i1[2]"
		;
connectAttr "StoneYorkshireGritstoneRustBed.o1" "StoneYorkshireGritstoneBody0.i1"
		;
connectAttr "StoneYorkshireGritstoneExposure.opr" "StoneYorkshireGritstoneBody1.i1"
		;
connectAttr "StoneYorkshireGritstoneDress.ocr" "StoneYorkshireGritstoneBody2.i1"
		;
connectAttr "StoneYorkshireGritstoneRelief0.o" "StoneYorkshireGritstoneRelief.i1[0]"
		;
connectAttr "StoneYorkshireGritstoneRelief1.o" "StoneYorkshireGritstoneRelief.i1[1]"
		;
connectAttr "StoneYorkshireGritstoneSplitFace.o1" "StoneYorkshireGritstoneRelief0.i1"
		;
connectAttr "StoneYorkshireGritstoneExposure.opr" "StoneYorkshireGritstoneRelief1.i1"
		;
connectAttr "StoneYorkshireGritstoneContact0.o" "StoneYorkshireGritstoneContact.i1[0]"
		;
connectAttr "StoneYorkshireGritstoneContact1.o" "StoneYorkshireGritstoneContact.i1[1]"
		;
connectAttr "StoneYorkshireGritstoneContact2.o" "StoneYorkshireGritstoneContact.i1[2]"
		;
connectAttr "StoneYorkshireGritstoneContact3.o" "StoneYorkshireGritstoneContact.i1[3]"
		;
connectAttr "StoneYorkshireGritstoneClast.ocr" "StoneYorkshireGritstoneContact0.i1"
		;
connectAttr "StoneYorkshireGritstoneSplitFace.o1" "StoneYorkshireGritstoneContact1.i1"
		;
connectAttr "StoneYorkshireGritstoneCrystallite.ocr" "StoneYorkshireGritstoneContact2.i1"
		;
connectAttr "StoneYorkshireGritstoneDress.ocr" "StoneYorkshireGritstoneContact3.i1"
		;
connectAttr "StoneYorkshireGritstoneContact.o1" "StoneYorkshireGritstoneScatterRange.ipr"
		;
connectAttr "StoneYorkshireGritstoneScatterRange.opr" "StoneYorkshireGritstoneScatter.v"
		;
connectAttr "StoneYorkshireGritstoneBody.o1" "StoneYorkshireGritstoneLinearRange.ipr"
		;
connectAttr "StoneYorkshireGritstoneLinearRange.opr" "StoneYorkshireGritstonePigment.v"
		;
connectAttr "StoneYorkshireGritstoneRelief.o1" "StoneYorkshireGritstoneStrike.bv"
		;
connectAttr "StoneYorkshireGritstonePigment.oc" "StoneYorkshireGritstone.base_color"
		;
connectAttr "StoneYorkshireGritstoneScatter.ocr" "StoneYorkshireGritstone.specular_roughness"
		;
connectAttr "StoneYorkshireGritstoneStrike.o" "StoneYorkshireGritstone.n";
connectAttr "StoneYorkshireGritstone.out" "StoneYorkshireGritstoneSG.ss";
connectAttr "StoneYorkshireGritstoneBenchShape.iog" "StoneYorkshireGritstoneSG.dsm"
		 -na;
connectAttr "StoneYorkshireGritstoneSG.msg" "materialInfo14.sg";
connectAttr "StoneYorkshireGritstoneRelief.o1" "StoneYorkshireGritstoneReading.i1x"
		;
connectAttr "StoneYorkshireGritstoneScatter.ocr" "StoneYorkshireGritstoneReading.i1y"
		;
connectAttr "StoneMillstoneGritSedimentScale.o" "StoneMillstoneGritSediment.uv";
connectAttr "StoneMillstoneGritSedimentScale.ofs" "StoneMillstoneGritSediment.fs"
		;
connectAttr "StoneMillstoneGritGroundmassScale.o" "StoneMillstoneGritGroundmass.uv"
		;
connectAttr "StoneMillstoneGritGroundmassScale.ofs" "StoneMillstoneGritGroundmass.fs"
		;
connectAttr "StoneMillstoneGritSilicateScale.o" "StoneMillstoneGritSilicate.uv";
connectAttr "StoneMillstoneGritSilicateScale.ofs" "StoneMillstoneGritSilicate.fs"
		;
connectAttr "StoneMillstoneGritSilicate.ocr" "StoneMillstoneGritBeddingRange.ipr"
		;
connectAttr "StoneMillstoneGritBeddingRange.opr" "StoneMillstoneGritBedding.v";
connectAttr "StoneMillstoneGritClastScale.o" "StoneMillstoneGritClast.uv";
connectAttr "StoneMillstoneGritClastScale.ofs" "StoneMillstoneGritClast.fs";
connectAttr "StoneMillstoneGritRustBed0.o" "StoneMillstoneGritRustBed.i1[0]";
connectAttr "StoneMillstoneGritRustBed1.o" "StoneMillstoneGritRustBed.i1[1]";
connectAttr "StoneMillstoneGritRustBed2.o" "StoneMillstoneGritRustBed.i1[2]";
connectAttr "StoneMillstoneGritRustBed3.o" "StoneMillstoneGritRustBed.i1[3]";
connectAttr "StoneMillstoneGritSediment.ocr" "StoneMillstoneGritRustBed0.i1";
connectAttr "StoneMillstoneGritBedding.ocr" "StoneMillstoneGritRustBed1.i1";
connectAttr "StoneMillstoneGritGroundmass.ocr" "StoneMillstoneGritRustBed2.i1";
connectAttr "StoneMillstoneGritClast.ocr" "StoneMillstoneGritRustBed3.i1";
connectAttr "StoneMillstoneGritSplitFace0.o" "StoneMillstoneGritSplitFace.i1[0]"
		;
connectAttr "StoneMillstoneGritSplitFace1.o" "StoneMillstoneGritSplitFace.i1[1]"
		;
connectAttr "StoneMillstoneGritSplitFace2.o" "StoneMillstoneGritSplitFace.i1[2]"
		;
connectAttr "StoneMillstoneGritBedding.ocr" "StoneMillstoneGritSplitFace0.i1";
connectAttr "StoneMillstoneGritClast.ocr" "StoneMillstoneGritSplitFace1.i1";
connectAttr "StoneMillstoneGritGroundmass.ocr" "StoneMillstoneGritSplitFace2.i1"
		;
connectAttr "StoneMillstoneGritCrystalliteScale.o" "StoneMillstoneGritCrystallite.uv"
		;
connectAttr "StoneMillstoneGritCrystalliteScale.ofs" "StoneMillstoneGritCrystallite.fs"
		;
connectAttr "StoneMillstoneGritDressScale.o" "StoneMillstoneGritDress.uv";
connectAttr "StoneMillstoneGritDressScale.ofs" "StoneMillstoneGritDress.fs";
connectAttr "StoneMillstoneGritDress.ocr" "StoneMillstoneGritExposure.c1r";
connectAttr "StoneMillstoneGritCrystallite.ocr" "StoneMillstoneGritExposure.c2r"
		;
connectAttr "StoneMillstoneGritClast.ocr" "StoneMillstoneGritExposure.b";
connectAttr "StoneMillstoneGritBody0.o" "StoneMillstoneGritBody.i1[0]";
connectAttr "StoneMillstoneGritBody1.o" "StoneMillstoneGritBody.i1[1]";
connectAttr "StoneMillstoneGritBody2.o" "StoneMillstoneGritBody.i1[2]";
connectAttr "StoneMillstoneGritRustBed.o1" "StoneMillstoneGritBody0.i1";
connectAttr "StoneMillstoneGritExposure.opr" "StoneMillstoneGritBody1.i1";
connectAttr "StoneMillstoneGritDress.ocr" "StoneMillstoneGritBody2.i1";
connectAttr "StoneMillstoneGritRelief0.o" "StoneMillstoneGritRelief.i1[0]";
connectAttr "StoneMillstoneGritRelief1.o" "StoneMillstoneGritRelief.i1[1]";
connectAttr "StoneMillstoneGritSplitFace.o1" "StoneMillstoneGritRelief0.i1";
connectAttr "StoneMillstoneGritExposure.opr" "StoneMillstoneGritRelief1.i1";
connectAttr "StoneMillstoneGritContact0.o" "StoneMillstoneGritContact.i1[0]";
connectAttr "StoneMillstoneGritContact1.o" "StoneMillstoneGritContact.i1[1]";
connectAttr "StoneMillstoneGritContact2.o" "StoneMillstoneGritContact.i1[2]";
connectAttr "StoneMillstoneGritContact3.o" "StoneMillstoneGritContact.i1[3]";
connectAttr "StoneMillstoneGritClast.ocr" "StoneMillstoneGritContact0.i1";
connectAttr "StoneMillstoneGritSplitFace.o1" "StoneMillstoneGritContact1.i1";
connectAttr "StoneMillstoneGritCrystallite.ocr" "StoneMillstoneGritContact2.i1";
connectAttr "StoneMillstoneGritDress.ocr" "StoneMillstoneGritContact3.i1";
connectAttr "StoneMillstoneGritContact.o1" "StoneMillstoneGritScatterRange.ipr";
connectAttr "StoneMillstoneGritScatterRange.opr" "StoneMillstoneGritScatter.v";
connectAttr "StoneMillstoneGritBody.o1" "StoneMillstoneGritLinearRange.ipr";
connectAttr "StoneMillstoneGritLinearRange.opr" "StoneMillstoneGritPigment.v";
connectAttr "StoneMillstoneGritRelief.o1" "StoneMillstoneGritStrike.bv";
connectAttr "StoneMillstoneGritPigment.oc" "StoneMillstoneGrit.base_color";
connectAttr "StoneMillstoneGritScatter.ocr" "StoneMillstoneGrit.specular_roughness"
		;
connectAttr "StoneMillstoneGritStrike.o" "StoneMillstoneGrit.n";
connectAttr "StoneMillstoneGrit.out" "StoneMillstoneGritSG.ss";
connectAttr "StoneMillstoneGritBenchShape.iog" "StoneMillstoneGritSG.dsm" -na;
connectAttr "StoneMillstoneGritSG.msg" "materialInfo15.sg";
connectAttr "StoneMillstoneGritRelief.o1" "StoneMillstoneGritReading.i1x";
connectAttr "StoneMillstoneGritScatter.ocr" "StoneMillstoneGritReading.i1y";
connectAttr "StonePumiceSedimentScale.o" "StonePumiceSediment.uv";
connectAttr "StonePumiceSedimentScale.ofs" "StonePumiceSediment.fs";
connectAttr "StonePumiceGroundmassScale.o" "StonePumiceGroundmass.uv";
connectAttr "StonePumiceGroundmassScale.ofs" "StonePumiceGroundmass.fs";
connectAttr "StonePumiceShellsScale.o" "StonePumiceShells.uv";
connectAttr "StonePumiceShellsScale.ofs" "StonePumiceShells.fs";
connectAttr "StonePumiceShells.ocr" "StonePumiceShellWallRange.ipr";
connectAttr "StonePumiceShellWallRange.opr" "StonePumiceShellWall.v";
connectAttr "StonePumiceShells.ocr" "StonePumiceNegative.ix";
connectAttr "StonePumiceCementScale.o" "StonePumiceCement.uv";
connectAttr "StonePumiceCementScale.ofs" "StonePumiceCement.fs";
connectAttr "StonePumiceShells.ocr" "StonePumiceHollowRange.ipr";
connectAttr "StonePumiceHollowRange.opr" "StonePumiceHollow.v";
connectAttr "StonePumiceHoneycomb0.o" "StonePumiceHoneycomb.i1[0]";
connectAttr "StonePumiceHoneycomb1.o" "StonePumiceHoneycomb.i1[1]";
connectAttr "StonePumiceHoneycomb2.o" "StonePumiceHoneycomb.i1[2]";
connectAttr "StonePumiceHollow.ocr" "StonePumiceHoneycomb0.i1";
connectAttr "StonePumiceSediment.ocr" "StonePumiceHoneycomb1.i1";
connectAttr "StonePumiceShellWall.ocr" "StonePumiceHoneycomb2.i1";
connectAttr "StonePumiceTorn0.o" "StonePumiceTorn.i1[0]";
connectAttr "StonePumiceTorn1.o" "StonePumiceTorn.i1[1]";
connectAttr "StonePumiceTorn2.o" "StonePumiceTorn.i1[2]";
connectAttr "StonePumiceHollow.ocr" "StonePumiceTorn0.i1";
connectAttr "StonePumiceShellWall.ocr" "StonePumiceTorn1.i1";
connectAttr "StonePumiceGroundmass.ocr" "StonePumiceTorn2.i1";
connectAttr "StonePumiceCrystalliteScale.o" "StonePumiceCrystallite.uv";
connectAttr "StonePumiceCrystalliteScale.ofs" "StonePumiceCrystallite.fs";
connectAttr "StonePumiceDressScale.o" "StonePumiceDress.uv";
connectAttr "StonePumiceDressScale.ofs" "StonePumiceDress.fs";
connectAttr "StonePumiceDress.ocr" "StonePumiceExposure.c1r";
connectAttr "StonePumiceCrystallite.ocr" "StonePumiceExposure.c2r";
connectAttr "StonePumiceCement.ocr" "StonePumiceExposure.b";
connectAttr "StonePumiceBody0.o" "StonePumiceBody.i1[0]";
connectAttr "StonePumiceBody1.o" "StonePumiceBody.i1[1]";
connectAttr "StonePumiceBody2.o" "StonePumiceBody.i1[2]";
connectAttr "StonePumiceHoneycomb.o1" "StonePumiceBody0.i1";
connectAttr "StonePumiceExposure.opr" "StonePumiceBody1.i1";
connectAttr "StonePumiceDress.ocr" "StonePumiceBody2.i1";
connectAttr "StonePumiceRelief0.o" "StonePumiceRelief.i1[0]";
connectAttr "StonePumiceRelief1.o" "StonePumiceRelief.i1[1]";
connectAttr "StonePumiceTorn.o1" "StonePumiceRelief0.i1";
connectAttr "StonePumiceExposure.opr" "StonePumiceRelief1.i1";
connectAttr "StonePumiceContact0.o" "StonePumiceContact.i1[0]";
connectAttr "StonePumiceContact1.o" "StonePumiceContact.i1[1]";
connectAttr "StonePumiceContact2.o" "StonePumiceContact.i1[2]";
connectAttr "StonePumiceContact3.o" "StonePumiceContact.i1[3]";
connectAttr "StonePumiceCement.ocr" "StonePumiceContact0.i1";
connectAttr "StonePumiceTorn.o1" "StonePumiceContact1.i1";
connectAttr "StonePumiceCrystallite.ocr" "StonePumiceContact2.i1";
connectAttr "StonePumiceDress.ocr" "StonePumiceContact3.i1";
connectAttr "StonePumiceContact.o1" "StonePumiceScatterRange.ipr";
connectAttr "StonePumiceScatterRange.opr" "StonePumiceScatter.v";
connectAttr "StonePumiceBody.o1" "StonePumiceLinearRange.ipr";
connectAttr "StonePumiceLinearRange.opr" "StonePumicePigment.v";
connectAttr "StonePumiceRelief.o1" "StonePumiceStrike.bv";
connectAttr "StonePumicePigment.oc" "StonePumice.base_color";
connectAttr "StonePumiceScatter.ocr" "StonePumice.specular_roughness";
connectAttr "StonePumiceStrike.o" "StonePumice.n";
connectAttr "StonePumice.out" "StonePumiceSG.ss";
connectAttr "StonePumiceBenchShape.iog" "StonePumiceSG.dsm" -na;
connectAttr "StonePumiceSG.msg" "materialInfo16.sg";
connectAttr "StonePumiceRelief.o1" "StonePumiceReading.i1x";
connectAttr "StonePumiceScatter.ocr" "StonePumiceReading.i1y";
connectAttr "StoneChalkSedimentScale.o" "StoneChalkSediment.uv";
connectAttr "StoneChalkSedimentScale.ofs" "StoneChalkSediment.fs";
connectAttr "StoneChalkGroundmassScale.o" "StoneChalkGroundmass.uv";
connectAttr "StoneChalkGroundmassScale.ofs" "StoneChalkGroundmass.fs";
connectAttr "StoneChalkCalcareousGrainScale.o" "StoneChalkCalcareousGrain.uv";
connectAttr "StoneChalkCalcareousGrainScale.ofs" "StoneChalkCalcareousGrain.fs";
connectAttr "StoneChalkBoasterScale.o" "StoneChalkBoaster.uv";
connectAttr "StoneChalkBoasterScale.ofs" "StoneChalkBoaster.fs";
connectAttr "StoneChalkBoasterSwell.o" "StoneChalkBoasterScale.ofv";
connectAttr "StoneChalkSediment.ocr" "StoneChalkBoasterSwell.i1";
connectAttr "StoneChalkShellLensScale.o" "StoneChalkShellLens.uv";
connectAttr "StoneChalkShellLensScale.ofs" "StoneChalkShellLens.fs";
connectAttr "StoneChalkBrokenShell0.o" "StoneChalkBrokenShell.i1[0]";
connectAttr "StoneChalkBrokenShell1.o" "StoneChalkBrokenShell.i1[1]";
connectAttr "StoneChalkCalcareousGrain.ocr" "StoneChalkBrokenShell0.i1";
connectAttr "StoneChalkShellLens.ocr" "StoneChalkBrokenShell1.i1";
connectAttr "StoneChalkBrokenShell.o1" "StoneChalkChalkDust.c2r";
connectAttr "StoneChalkGroundmass.ocr" "StoneChalkChalkDust.b";
connectAttr "StoneChalkSawCut0.o" "StoneChalkSawCut.i1[0]";
connectAttr "StoneChalkSawCut1.o" "StoneChalkSawCut.i1[1]";
connectAttr "StoneChalkSawCut2.o" "StoneChalkSawCut.i1[2]";
connectAttr "StoneChalkGroundmass.ocr" "StoneChalkSawCut0.i1";
connectAttr "StoneChalkBoaster.ocr" "StoneChalkSawCut1.i1";
connectAttr "StoneChalkChalkDust.opr" "StoneChalkSawCut2.i1";
connectAttr "StoneChalkLimeBody0.o" "StoneChalkLimeBody.i1[0]";
connectAttr "StoneChalkLimeBody1.o" "StoneChalkLimeBody.i1[1]";
connectAttr "StoneChalkLimeBody2.o" "StoneChalkLimeBody.i1[2]";
connectAttr "StoneChalkLimeBody3.o" "StoneChalkLimeBody.i1[3]";
connectAttr "StoneChalkSediment.ocr" "StoneChalkLimeBody0.i1";
connectAttr "StoneChalkGroundmass.ocr" "StoneChalkLimeBody1.i1";
connectAttr "StoneChalkChalkDust.opr" "StoneChalkLimeBody2.i1";
connectAttr "StoneChalkSawCut.o1" "StoneChalkLimeBody3.i1";
connectAttr "StoneChalkCrystalliteScale.o" "StoneChalkCrystallite.uv";
connectAttr "StoneChalkCrystalliteScale.ofs" "StoneChalkCrystallite.fs";
connectAttr "StoneChalkDressScale.o" "StoneChalkDress.uv";
connectAttr "StoneChalkDressScale.ofs" "StoneChalkDress.fs";
connectAttr "StoneChalkDress.ocr" "StoneChalkExposure.c1r";
connectAttr "StoneChalkCrystallite.ocr" "StoneChalkExposure.c2r";
connectAttr "StoneChalkCalcareousGrain.ocr" "StoneChalkExposure.b";
connectAttr "StoneChalkBody0.o" "StoneChalkBody.i1[0]";
connectAttr "StoneChalkBody1.o" "StoneChalkBody.i1[1]";
connectAttr "StoneChalkBody2.o" "StoneChalkBody.i1[2]";
connectAttr "StoneChalkLimeBody.o1" "StoneChalkBody0.i1";
connectAttr "StoneChalkExposure.opr" "StoneChalkBody1.i1";
connectAttr "StoneChalkDress.ocr" "StoneChalkBody2.i1";
connectAttr "StoneChalkRelief0.o" "StoneChalkRelief.i1[0]";
connectAttr "StoneChalkRelief1.o" "StoneChalkRelief.i1[1]";
connectAttr "StoneChalkSawCut.o1" "StoneChalkRelief0.i1";
connectAttr "StoneChalkExposure.opr" "StoneChalkRelief1.i1";
connectAttr "StoneChalkContact0.o" "StoneChalkContact.i1[0]";
connectAttr "StoneChalkContact1.o" "StoneChalkContact.i1[1]";
connectAttr "StoneChalkContact2.o" "StoneChalkContact.i1[2]";
connectAttr "StoneChalkContact3.o" "StoneChalkContact.i1[3]";
connectAttr "StoneChalkCalcareousGrain.ocr" "StoneChalkContact0.i1";
connectAttr "StoneChalkSawCut.o1" "StoneChalkContact1.i1";
connectAttr "StoneChalkCrystallite.ocr" "StoneChalkContact2.i1";
connectAttr "StoneChalkDress.ocr" "StoneChalkContact3.i1";
connectAttr "StoneChalkContact.o1" "StoneChalkScatterRange.ipr";
connectAttr "StoneChalkScatterRange.opr" "StoneChalkScatter.v";
connectAttr "StoneChalkBody.o1" "StoneChalkLinearRange.ipr";
connectAttr "StoneChalkLinearRange.opr" "StoneChalkPigment.v";
connectAttr "StoneChalkRelief.o1" "StoneChalkStrike.bv";
connectAttr "StoneChalkPigment.oc" "StoneChalk.base_color";
connectAttr "StoneChalkScatter.ocr" "StoneChalk.specular_roughness";
connectAttr "StoneChalkStrike.o" "StoneChalk.n";
connectAttr "StoneChalk.out" "StoneChalkSG.ss";
connectAttr "StoneChalkBenchShape.iog" "StoneChalkSG.dsm" -na;
connectAttr "StoneChalkSG.msg" "materialInfo17.sg";
connectAttr "StoneChalkRelief.o1" "StoneChalkReading.i1x";
connectAttr "StoneChalkScatter.ocr" "StoneChalkReading.i1y";
connectAttr "StoneShingleSedimentScale.o" "StoneShingleSediment.uv";
connectAttr "StoneShingleSedimentScale.ofs" "StoneShingleSediment.fs";
connectAttr "StoneShingleGroundmassScale.o" "StoneShingleGroundmass.uv";
connectAttr "StoneShingleGroundmassScale.ofs" "StoneShingleGroundmass.fs";
connectAttr "StoneShingleAggregateScale.o" "StoneShingleAggregate.uv";
connectAttr "StoneShingleAggregateScale.ofs" "StoneShingleAggregate.fs";
connectAttr "StoneShingleAggregate.ocr" "StoneShingleCobbleRange.ipr";
connectAttr "StoneShingleCobbleRange.opr" "StoneShingleCobble.v";
connectAttr "StoneShingleMicaScale.o" "StoneShingleMica.uv";
connectAttr "StoneShingleMicaScale.ofs" "StoneShingleMica.fs";
connectAttr "StoneShingleMica.ocr" "StoneShingleDarkFleckRange.ipr";
connectAttr "StoneShingleDarkFleckRange.opr" "StoneShingleDarkFleck.v";
connectAttr "StoneShingleMinerals0.o" "StoneShingleMinerals.i1[0]";
connectAttr "StoneShingleMinerals1.o" "StoneShingleMinerals.i1[1]";
connectAttr "StoneShingleMinerals2.o" "StoneShingleMinerals.i1[2]";
connectAttr "StoneShingleMinerals3.o" "StoneShingleMinerals.i1[3]";
connectAttr "StoneShingleSediment.ocr" "StoneShingleMinerals0.i1";
connectAttr "StoneShingleGroundmass.ocr" "StoneShingleMinerals1.i1";
connectAttr "StoneShingleCobble.ocr" "StoneShingleMinerals2.i1";
connectAttr "StoneShingleDarkFleck.ocr" "StoneShingleMinerals3.i1";
connectAttr "StoneShingleCrush0.o" "StoneShingleCrush.i1[0]";
connectAttr "StoneShingleCrush1.o" "StoneShingleCrush.i1[1]";
connectAttr "StoneShingleCrush2.o" "StoneShingleCrush.i1[2]";
connectAttr "StoneShingleCobble.ocr" "StoneShingleCrush0.i1";
connectAttr "StoneShingleGroundmass.ocr" "StoneShingleCrush1.i1";
connectAttr "StoneShingleMica.ocr" "StoneShingleCrush2.i1";
connectAttr "StoneShingleCrystalliteScale.o" "StoneShingleCrystallite.uv";
connectAttr "StoneShingleCrystalliteScale.ofs" "StoneShingleCrystallite.fs";
connectAttr "StoneShingleDressScale.o" "StoneShingleDress.uv";
connectAttr "StoneShingleDressScale.ofs" "StoneShingleDress.fs";
connectAttr "StoneShingleDress.ocr" "StoneShingleExposure.c1r";
connectAttr "StoneShingleCrystallite.ocr" "StoneShingleExposure.c2r";
connectAttr "StoneShingleDarkFleck.ocr" "StoneShingleExposure.b";
connectAttr "StoneShingleBody0.o" "StoneShingleBody.i1[0]";
connectAttr "StoneShingleBody1.o" "StoneShingleBody.i1[1]";
connectAttr "StoneShingleBody2.o" "StoneShingleBody.i1[2]";
connectAttr "StoneShingleMinerals.o1" "StoneShingleBody0.i1";
connectAttr "StoneShingleExposure.opr" "StoneShingleBody1.i1";
connectAttr "StoneShingleDress.ocr" "StoneShingleBody2.i1";
connectAttr "StoneShingleRelief0.o" "StoneShingleRelief.i1[0]";
connectAttr "StoneShingleRelief1.o" "StoneShingleRelief.i1[1]";
connectAttr "StoneShingleCrush.o1" "StoneShingleRelief0.i1";
connectAttr "StoneShingleExposure.opr" "StoneShingleRelief1.i1";
connectAttr "StoneShingleContact0.o" "StoneShingleContact.i1[0]";
connectAttr "StoneShingleContact1.o" "StoneShingleContact.i1[1]";
connectAttr "StoneShingleContact2.o" "StoneShingleContact.i1[2]";
connectAttr "StoneShingleContact3.o" "StoneShingleContact.i1[3]";
connectAttr "StoneShingleDarkFleck.ocr" "StoneShingleContact0.i1";
connectAttr "StoneShingleCrush.o1" "StoneShingleContact1.i1";
connectAttr "StoneShingleCrystallite.ocr" "StoneShingleContact2.i1";
connectAttr "StoneShingleDress.ocr" "StoneShingleContact3.i1";
connectAttr "StoneShingleContact.o1" "StoneShingleScatterRange.ipr";
connectAttr "StoneShingleScatterRange.opr" "StoneShingleScatter.v";
connectAttr "StoneShingleBody.o1" "StoneShingleLinearRange.ipr";
connectAttr "StoneShingleLinearRange.opr" "StoneShinglePigment.v";
connectAttr "StoneShingleRelief.o1" "StoneShingleStrike.bv";
connectAttr "StoneShinglePigment.oc" "StoneShingle.base_color";
connectAttr "StoneShingleScatter.ocr" "StoneShingle.specular_roughness";
connectAttr "StoneShingleStrike.o" "StoneShingle.n";
connectAttr "StoneShingle.out" "StoneShingleSG.ss";
connectAttr "StoneShingleBenchShape.iog" "StoneShingleSG.dsm" -na;
connectAttr "StoneShingleSG.msg" "materialInfo18.sg";
connectAttr "StoneShingleRelief.o1" "StoneShingleReading.i1x";
connectAttr "StoneShingleScatter.ocr" "StoneShingleReading.i1y";
connectAttr "StoneBallastSedimentScale.o" "StoneBallastSediment.uv";
connectAttr "StoneBallastSedimentScale.ofs" "StoneBallastSediment.fs";
connectAttr "StoneBallastGroundmassScale.o" "StoneBallastGroundmass.uv";
connectAttr "StoneBallastGroundmassScale.ofs" "StoneBallastGroundmass.fs";
connectAttr "StoneBallastAggregateScale.o" "StoneBallastAggregate.uv";
connectAttr "StoneBallastAggregateScale.ofs" "StoneBallastAggregate.fs";
connectAttr "StoneBallastAggregate.ocr" "StoneBallastFacetRange.ipr";
connectAttr "StoneBallastFacetRange.opr" "StoneBallastFacet.v";
connectAttr "StoneBallastMicaScale.o" "StoneBallastMica.uv";
connectAttr "StoneBallastMicaScale.ofs" "StoneBallastMica.fs";
connectAttr "StoneBallastMica.ocr" "StoneBallastDarkFleckRange.ipr";
connectAttr "StoneBallastDarkFleckRange.opr" "StoneBallastDarkFleck.v";
connectAttr "StoneBallastMinerals0.o" "StoneBallastMinerals.i1[0]";
connectAttr "StoneBallastMinerals1.o" "StoneBallastMinerals.i1[1]";
connectAttr "StoneBallastMinerals2.o" "StoneBallastMinerals.i1[2]";
connectAttr "StoneBallastMinerals3.o" "StoneBallastMinerals.i1[3]";
connectAttr "StoneBallastSediment.ocr" "StoneBallastMinerals0.i1";
connectAttr "StoneBallastGroundmass.ocr" "StoneBallastMinerals1.i1";
connectAttr "StoneBallastFacet.ocr" "StoneBallastMinerals2.i1";
connectAttr "StoneBallastDarkFleck.ocr" "StoneBallastMinerals3.i1";
connectAttr "StoneBallastCrush0.o" "StoneBallastCrush.i1[0]";
connectAttr "StoneBallastCrush1.o" "StoneBallastCrush.i1[1]";
connectAttr "StoneBallastCrush2.o" "StoneBallastCrush.i1[2]";
connectAttr "StoneBallastFacet.ocr" "StoneBallastCrush0.i1";
connectAttr "StoneBallastGroundmass.ocr" "StoneBallastCrush1.i1";
connectAttr "StoneBallastMica.ocr" "StoneBallastCrush2.i1";
connectAttr "StoneBallastCrystalliteScale.o" "StoneBallastCrystallite.uv";
connectAttr "StoneBallastCrystalliteScale.ofs" "StoneBallastCrystallite.fs";
connectAttr "StoneBallastDressScale.o" "StoneBallastDress.uv";
connectAttr "StoneBallastDressScale.ofs" "StoneBallastDress.fs";
connectAttr "StoneBallastDress.ocr" "StoneBallastExposure.c1r";
connectAttr "StoneBallastCrystallite.ocr" "StoneBallastExposure.c2r";
connectAttr "StoneBallastDarkFleck.ocr" "StoneBallastExposure.b";
connectAttr "StoneBallastBody0.o" "StoneBallastBody.i1[0]";
connectAttr "StoneBallastBody1.o" "StoneBallastBody.i1[1]";
connectAttr "StoneBallastBody2.o" "StoneBallastBody.i1[2]";
connectAttr "StoneBallastMinerals.o1" "StoneBallastBody0.i1";
connectAttr "StoneBallastExposure.opr" "StoneBallastBody1.i1";
connectAttr "StoneBallastDress.ocr" "StoneBallastBody2.i1";
connectAttr "StoneBallastRelief0.o" "StoneBallastRelief.i1[0]";
connectAttr "StoneBallastRelief1.o" "StoneBallastRelief.i1[1]";
connectAttr "StoneBallastCrush.o1" "StoneBallastRelief0.i1";
connectAttr "StoneBallastExposure.opr" "StoneBallastRelief1.i1";
connectAttr "StoneBallastContact0.o" "StoneBallastContact.i1[0]";
connectAttr "StoneBallastContact1.o" "StoneBallastContact.i1[1]";
connectAttr "StoneBallastContact2.o" "StoneBallastContact.i1[2]";
connectAttr "StoneBallastContact3.o" "StoneBallastContact.i1[3]";
connectAttr "StoneBallastDarkFleck.ocr" "StoneBallastContact0.i1";
connectAttr "StoneBallastCrush.o1" "StoneBallastContact1.i1";
connectAttr "StoneBallastCrystallite.ocr" "StoneBallastContact2.i1";
connectAttr "StoneBallastDress.ocr" "StoneBallastContact3.i1";
connectAttr "StoneBallastContact.o1" "StoneBallastScatterRange.ipr";
connectAttr "StoneBallastScatterRange.opr" "StoneBallastScatter.v";
connectAttr "StoneBallastBody.o1" "StoneBallastLinearRange.ipr";
connectAttr "StoneBallastLinearRange.opr" "StoneBallastPigment.v";
connectAttr "StoneBallastRelief.o1" "StoneBallastStrike.bv";
connectAttr "StoneBallastPigment.oc" "StoneBallast.base_color";
connectAttr "StoneBallastScatter.ocr" "StoneBallast.specular_roughness";
connectAttr "StoneBallastStrike.o" "StoneBallast.n";
connectAttr "StoneBallast.out" "StoneBallastSG.ss";
connectAttr "StoneBallastBenchShape.iog" "StoneBallastSG.dsm" -na;
connectAttr "StoneBallastSG.msg" "materialInfo19.sg";
connectAttr "StoneBallastRelief.o1" "StoneBallastReading.i1x";
connectAttr "StoneBallastScatter.ocr" "StoneBallastReading.i1y";
connectAttr "StoneCrushedLimestoneSedimentScale.o" "StoneCrushedLimestoneSediment.uv"
		;
connectAttr "StoneCrushedLimestoneSedimentScale.ofs" "StoneCrushedLimestoneSediment.fs"
		;
connectAttr "StoneCrushedLimestoneGroundmassScale.o" "StoneCrushedLimestoneGroundmass.uv"
		;
connectAttr "StoneCrushedLimestoneGroundmassScale.ofs" "StoneCrushedLimestoneGroundmass.fs"
		;
connectAttr "StoneCrushedLimestoneAggregateScale.o" "StoneCrushedLimestoneAggregate.uv"
		;
connectAttr "StoneCrushedLimestoneAggregateScale.ofs" "StoneCrushedLimestoneAggregate.fs"
		;
connectAttr "StoneCrushedLimestoneAggregate.ocr" "StoneCrushedLimestoneFacetRange.ipr"
		;
connectAttr "StoneCrushedLimestoneFacetRange.opr" "StoneCrushedLimestoneFacet.v"
		;
connectAttr "StoneCrushedLimestoneMicaScale.o" "StoneCrushedLimestoneMica.uv";
connectAttr "StoneCrushedLimestoneMicaScale.ofs" "StoneCrushedLimestoneMica.fs";
connectAttr "StoneCrushedLimestoneMica.ocr" "StoneCrushedLimestoneDarkFleckRange.ipr"
		;
connectAttr "StoneCrushedLimestoneDarkFleckRange.opr" "StoneCrushedLimestoneDarkFleck.v"
		;
connectAttr "StoneCrushedLimestoneMinerals0.o" "StoneCrushedLimestoneMinerals.i1[0]"
		;
connectAttr "StoneCrushedLimestoneMinerals1.o" "StoneCrushedLimestoneMinerals.i1[1]"
		;
connectAttr "StoneCrushedLimestoneMinerals2.o" "StoneCrushedLimestoneMinerals.i1[2]"
		;
connectAttr "StoneCrushedLimestoneMinerals3.o" "StoneCrushedLimestoneMinerals.i1[3]"
		;
connectAttr "StoneCrushedLimestoneSediment.ocr" "StoneCrushedLimestoneMinerals0.i1"
		;
connectAttr "StoneCrushedLimestoneGroundmass.ocr" "StoneCrushedLimestoneMinerals1.i1"
		;
connectAttr "StoneCrushedLimestoneFacet.ocr" "StoneCrushedLimestoneMinerals2.i1"
		;
connectAttr "StoneCrushedLimestoneDarkFleck.ocr" "StoneCrushedLimestoneMinerals3.i1"
		;
connectAttr "StoneCrushedLimestoneCrush0.o" "StoneCrushedLimestoneCrush.i1[0]";
connectAttr "StoneCrushedLimestoneCrush1.o" "StoneCrushedLimestoneCrush.i1[1]";
connectAttr "StoneCrushedLimestoneCrush2.o" "StoneCrushedLimestoneCrush.i1[2]";
connectAttr "StoneCrushedLimestoneFacet.ocr" "StoneCrushedLimestoneCrush0.i1";
connectAttr "StoneCrushedLimestoneGroundmass.ocr" "StoneCrushedLimestoneCrush1.i1"
		;
connectAttr "StoneCrushedLimestoneMica.ocr" "StoneCrushedLimestoneCrush2.i1";
connectAttr "StoneCrushedLimestoneCrystalliteScale.o" "StoneCrushedLimestoneCrystallite.uv"
		;
connectAttr "StoneCrushedLimestoneCrystalliteScale.ofs" "StoneCrushedLimestoneCrystallite.fs"
		;
connectAttr "StoneCrushedLimestoneDressScale.o" "StoneCrushedLimestoneDress.uv";
connectAttr "StoneCrushedLimestoneDressScale.ofs" "StoneCrushedLimestoneDress.fs"
		;
connectAttr "StoneCrushedLimestoneDress.ocr" "StoneCrushedLimestoneExposure.c1r"
		;
connectAttr "StoneCrushedLimestoneCrystallite.ocr" "StoneCrushedLimestoneExposure.c2r"
		;
connectAttr "StoneCrushedLimestoneDarkFleck.ocr" "StoneCrushedLimestoneExposure.b"
		;
connectAttr "StoneCrushedLimestoneBody0.o" "StoneCrushedLimestoneBody.i1[0]";
connectAttr "StoneCrushedLimestoneBody1.o" "StoneCrushedLimestoneBody.i1[1]";
connectAttr "StoneCrushedLimestoneBody2.o" "StoneCrushedLimestoneBody.i1[2]";
connectAttr "StoneCrushedLimestoneMinerals.o1" "StoneCrushedLimestoneBody0.i1";
connectAttr "StoneCrushedLimestoneExposure.opr" "StoneCrushedLimestoneBody1.i1";
connectAttr "StoneCrushedLimestoneDress.ocr" "StoneCrushedLimestoneBody2.i1";
connectAttr "StoneCrushedLimestoneRelief0.o" "StoneCrushedLimestoneRelief.i1[0]"
		;
connectAttr "StoneCrushedLimestoneRelief1.o" "StoneCrushedLimestoneRelief.i1[1]"
		;
connectAttr "StoneCrushedLimestoneCrush.o1" "StoneCrushedLimestoneRelief0.i1";
connectAttr "StoneCrushedLimestoneExposure.opr" "StoneCrushedLimestoneRelief1.i1"
		;
connectAttr "StoneCrushedLimestoneContact0.o" "StoneCrushedLimestoneContact.i1[0]"
		;
connectAttr "StoneCrushedLimestoneContact1.o" "StoneCrushedLimestoneContact.i1[1]"
		;
connectAttr "StoneCrushedLimestoneContact2.o" "StoneCrushedLimestoneContact.i1[2]"
		;
connectAttr "StoneCrushedLimestoneContact3.o" "StoneCrushedLimestoneContact.i1[3]"
		;
connectAttr "StoneCrushedLimestoneDarkFleck.ocr" "StoneCrushedLimestoneContact0.i1"
		;
connectAttr "StoneCrushedLimestoneCrush.o1" "StoneCrushedLimestoneContact1.i1";
connectAttr "StoneCrushedLimestoneCrystallite.ocr" "StoneCrushedLimestoneContact2.i1"
		;
connectAttr "StoneCrushedLimestoneDress.ocr" "StoneCrushedLimestoneContact3.i1";
connectAttr "StoneCrushedLimestoneContact.o1" "StoneCrushedLimestoneScatterRange.ipr"
		;
connectAttr "StoneCrushedLimestoneScatterRange.opr" "StoneCrushedLimestoneScatter.v"
		;
connectAttr "StoneCrushedLimestoneBody.o1" "StoneCrushedLimestoneLinearRange.ipr"
		;
connectAttr "StoneCrushedLimestoneLinearRange.opr" "StoneCrushedLimestonePigment.v"
		;
connectAttr "StoneCrushedLimestoneRelief.o1" "StoneCrushedLimestoneStrike.bv";
connectAttr "StoneCrushedLimestonePigment.oc" "StoneCrushedLimestone.base_color"
		;
connectAttr "StoneCrushedLimestoneScatter.ocr" "StoneCrushedLimestone.specular_roughness"
		;
connectAttr "StoneCrushedLimestoneStrike.o" "StoneCrushedLimestone.n";
connectAttr "StoneCrushedLimestone.out" "StoneCrushedLimestoneSG.ss";
connectAttr "StoneCrushedLimestoneBenchShape.iog" "StoneCrushedLimestoneSG.dsm" 
		-na;
connectAttr "StoneCrushedLimestoneSG.msg" "materialInfo20.sg";
connectAttr "StoneCrushedLimestoneRelief.o1" "StoneCrushedLimestoneReading.i1x";
connectAttr "StoneCrushedLimestoneScatter.ocr" "StoneCrushedLimestoneReading.i1y"
		;
connectAttr "StoneKnappedFlintPanelSedimentScale.o" "StoneKnappedFlintPanelSediment.uv"
		;
connectAttr "StoneKnappedFlintPanelSedimentScale.ofs" "StoneKnappedFlintPanelSediment.fs"
		;
connectAttr "StoneKnappedFlintPanelGroundmassScale.o" "StoneKnappedFlintPanelGroundmass.uv"
		;
connectAttr "StoneKnappedFlintPanelGroundmassScale.ofs" "StoneKnappedFlintPanelGroundmass.fs"
		;
connectAttr "StoneKnappedFlintPanelFaultScale.o" "StoneKnappedFlintPanelFault.uv"
		;
connectAttr "StoneKnappedFlintPanelFaultScale.ofs" "StoneKnappedFlintPanelFault.fs"
		;
connectAttr "StoneKnappedFlintPanelFault.ocr" "StoneKnappedFlintPanelSparLineRange.ipr"
		;
connectAttr "StoneKnappedFlintPanelSparLineRange.opr" "StoneKnappedFlintPanelSparLine.v"
		;
connectAttr "StoneKnappedFlintPanelConchoidScale.o" "StoneKnappedFlintPanelConchoid.uv"
		;
connectAttr "StoneKnappedFlintPanelConchoidScale.ofs" "StoneKnappedFlintPanelConchoid.fs"
		;
connectAttr "StoneKnappedFlintPanelConchoidSwell.o" "StoneKnappedFlintPanelConchoidScale.ofv"
		;
connectAttr "StoneKnappedFlintPanelSediment.ocr" "StoneKnappedFlintPanelConchoidSwell.i1"
		;
connectAttr "StoneKnappedFlintPanelCortex0.o" "StoneKnappedFlintPanelCortex.i1[0]"
		;
connectAttr "StoneKnappedFlintPanelCortex1.o" "StoneKnappedFlintPanelCortex.i1[1]"
		;
connectAttr "StoneKnappedFlintPanelCortex2.o" "StoneKnappedFlintPanelCortex.i1[2]"
		;
connectAttr "StoneKnappedFlintPanelCortex3.o" "StoneKnappedFlintPanelCortex.i1[3]"
		;
connectAttr "StoneKnappedFlintPanelSparLine.ocr" "StoneKnappedFlintPanelCortex0.i1"
		;
connectAttr "StoneKnappedFlintPanelConchoid.ocr" "StoneKnappedFlintPanelCortex1.i1"
		;
connectAttr "StoneKnappedFlintPanelFault.ocr" "StoneKnappedFlintPanelCortex2.i1"
		;
connectAttr "StoneKnappedFlintPanelGroundmass.ocr" "StoneKnappedFlintPanelCortex3.i1"
		;
connectAttr "StoneKnappedFlintPanelShock0.o" "StoneKnappedFlintPanelShock.i1[0]"
		;
connectAttr "StoneKnappedFlintPanelShock1.o" "StoneKnappedFlintPanelShock.i1[1]"
		;
connectAttr "StoneKnappedFlintPanelShock2.o" "StoneKnappedFlintPanelShock.i1[2]"
		;
connectAttr "StoneKnappedFlintPanelConchoid.ocr" "StoneKnappedFlintPanelShock0.i1"
		;
connectAttr "StoneKnappedFlintPanelSediment.ocr" "StoneKnappedFlintPanelShock1.i1"
		;
connectAttr "StoneKnappedFlintPanelSparLine.ocr" "StoneKnappedFlintPanelShock2.i1"
		;
connectAttr "StoneKnappedFlintPanelCrystalliteScale.o" "StoneKnappedFlintPanelCrystallite.uv"
		;
connectAttr "StoneKnappedFlintPanelCrystalliteScale.ofs" "StoneKnappedFlintPanelCrystallite.fs"
		;
connectAttr "StoneKnappedFlintPanelDressScale.o" "StoneKnappedFlintPanelDress.uv"
		;
connectAttr "StoneKnappedFlintPanelDressScale.ofs" "StoneKnappedFlintPanelDress.fs"
		;
connectAttr "StoneKnappedFlintPanelDress.ocr" "StoneKnappedFlintPanelExposure.c1r"
		;
connectAttr "StoneKnappedFlintPanelCrystallite.ocr" "StoneKnappedFlintPanelExposure.c2r"
		;
connectAttr "StoneKnappedFlintPanelGroundmass.ocr" "StoneKnappedFlintPanelExposure.b"
		;
connectAttr "StoneKnappedFlintPanelBody0.o" "StoneKnappedFlintPanelBody.i1[0]";
connectAttr "StoneKnappedFlintPanelBody1.o" "StoneKnappedFlintPanelBody.i1[1]";
connectAttr "StoneKnappedFlintPanelBody2.o" "StoneKnappedFlintPanelBody.i1[2]";
connectAttr "StoneKnappedFlintPanelCortex.o1" "StoneKnappedFlintPanelBody0.i1";
connectAttr "StoneKnappedFlintPanelExposure.opr" "StoneKnappedFlintPanelBody1.i1"
		;
connectAttr "StoneKnappedFlintPanelDress.ocr" "StoneKnappedFlintPanelBody2.i1";
connectAttr "StoneKnappedFlintPanelRelief0.o" "StoneKnappedFlintPanelRelief.i1[0]"
		;
connectAttr "StoneKnappedFlintPanelRelief1.o" "StoneKnappedFlintPanelRelief.i1[1]"
		;
connectAttr "StoneKnappedFlintPanelShock.o1" "StoneKnappedFlintPanelRelief0.i1";
connectAttr "StoneKnappedFlintPanelExposure.opr" "StoneKnappedFlintPanelRelief1.i1"
		;
connectAttr "StoneKnappedFlintPanelContact0.o" "StoneKnappedFlintPanelContact.i1[0]"
		;
connectAttr "StoneKnappedFlintPanelContact1.o" "StoneKnappedFlintPanelContact.i1[1]"
		;
connectAttr "StoneKnappedFlintPanelContact2.o" "StoneKnappedFlintPanelContact.i1[2]"
		;
connectAttr "StoneKnappedFlintPanelContact3.o" "StoneKnappedFlintPanelContact.i1[3]"
		;
connectAttr "StoneKnappedFlintPanelGroundmass.ocr" "StoneKnappedFlintPanelContact0.i1"
		;
connectAttr "StoneKnappedFlintPanelShock.o1" "StoneKnappedFlintPanelContact1.i1"
		;
connectAttr "StoneKnappedFlintPanelCrystallite.ocr" "StoneKnappedFlintPanelContact2.i1"
		;
connectAttr "StoneKnappedFlintPanelDress.ocr" "StoneKnappedFlintPanelContact3.i1"
		;
connectAttr "StoneKnappedFlintPanelContact.o1" "StoneKnappedFlintPanelScatterRange.ipr"
		;
connectAttr "StoneKnappedFlintPanelScatterRange.opr" "StoneKnappedFlintPanelScatter.v"
		;
connectAttr "StoneKnappedFlintPanelBody.o1" "StoneKnappedFlintPanelLinearRange.ipr"
		;
connectAttr "StoneKnappedFlintPanelLinearRange.opr" "StoneKnappedFlintPanelPigment.v"
		;
connectAttr "StoneKnappedFlintPanelRelief.o1" "StoneKnappedFlintPanelStrike.bv";
connectAttr "StoneKnappedFlintPanelPigment.oc" "StoneKnappedFlintPanel.base_color"
		;
connectAttr "StoneKnappedFlintPanelScatter.ocr" "StoneKnappedFlintPanel.specular_roughness"
		;
connectAttr "StoneKnappedFlintPanelStrike.o" "StoneKnappedFlintPanel.n";
connectAttr "StoneKnappedFlintPanel.out" "StoneKnappedFlintPanelSG.ss";
connectAttr "StoneKnappedFlintPanelBenchShape.iog" "StoneKnappedFlintPanelSG.dsm"
		 -na;
connectAttr "StoneKnappedFlintPanelSG.msg" "materialInfo21.sg";
connectAttr "StoneKnappedFlintPanelRelief.o1" "StoneKnappedFlintPanelReading.i1x"
		;
connectAttr "StoneKnappedFlintPanelScatter.ocr" "StoneKnappedFlintPanelReading.i1y"
		;
connectAttr "StoneDraftedMarginAshlarSedimentScale.o" "StoneDraftedMarginAshlarSediment.uv"
		;
connectAttr "StoneDraftedMarginAshlarSedimentScale.ofs" "StoneDraftedMarginAshlarSediment.fs"
		;
connectAttr "StoneDraftedMarginAshlarGroundmassScale.o" "StoneDraftedMarginAshlarGroundmass.uv"
		;
connectAttr "StoneDraftedMarginAshlarGroundmassScale.ofs" "StoneDraftedMarginAshlarGroundmass.fs"
		;
connectAttr "StoneDraftedMarginAshlarChiselScale.o" "StoneDraftedMarginAshlarChisel.uv"
		;
connectAttr "StoneDraftedMarginAshlarChiselScale.ofs" "StoneDraftedMarginAshlarChisel.fs"
		;
connectAttr "StoneDraftedMarginAshlarChiselSwell.o" "StoneDraftedMarginAshlarChiselScale.ofv"
		;
connectAttr "StoneDraftedMarginAshlarSediment.ocr" "StoneDraftedMarginAshlarChiselSwell.i1"
		;
connectAttr "StoneDraftedMarginAshlarPointScale.o" "StoneDraftedMarginAshlarPoint.uv"
		;
connectAttr "StoneDraftedMarginAshlarPointScale.ofs" "StoneDraftedMarginAshlarPoint.fs"
		;
connectAttr "StoneDraftedMarginAshlarDraftScale.o" "StoneDraftedMarginAshlarDraft.uv"
		;
connectAttr "StoneDraftedMarginAshlarDraftScale.ofs" "StoneDraftedMarginAshlarDraft.fs"
		;
connectAttr "StoneDraftedMarginAshlarPoint.ocr" "StoneDraftedMarginAshlarOffset.c1r"
		;
connectAttr "StoneDraftedMarginAshlarChisel.ocr" "StoneDraftedMarginAshlarOffset.c2r"
		;
connectAttr "StoneDraftedMarginAshlarDraft.ocr" "StoneDraftedMarginAshlarOffset.b"
		;
connectAttr "StoneDraftedMarginAshlarChannel0.o" "StoneDraftedMarginAshlarChannel.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarChannel1.o" "StoneDraftedMarginAshlarChannel.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarOffset.opr" "StoneDraftedMarginAshlarChannel0.i1"
		;
connectAttr "StoneDraftedMarginAshlarDraft.ocr" "StoneDraftedMarginAshlarChannel1.i1"
		;
connectAttr "StoneDraftedMarginAshlarRedBed0.o" "StoneDraftedMarginAshlarRedBed.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarRedBed1.o" "StoneDraftedMarginAshlarRedBed.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarRedBed2.o" "StoneDraftedMarginAshlarRedBed.i1[2]"
		;
connectAttr "StoneDraftedMarginAshlarRedBed3.o" "StoneDraftedMarginAshlarRedBed.i1[3]"
		;
connectAttr "StoneDraftedMarginAshlarSediment.ocr" "StoneDraftedMarginAshlarRedBed0.i1"
		;
connectAttr "StoneDraftedMarginAshlarGroundmass.ocr" "StoneDraftedMarginAshlarRedBed1.i1"
		;
connectAttr "StoneDraftedMarginAshlarChannel.o1" "StoneDraftedMarginAshlarRedBed2.i1"
		;
connectAttr "StoneDraftedMarginAshlarPoint.ocr" "StoneDraftedMarginAshlarRedBed3.i1"
		;
connectAttr "StoneDraftedMarginAshlarDressing0.o" "StoneDraftedMarginAshlarDressing.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarDressing1.o" "StoneDraftedMarginAshlarDressing.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarDressing2.o" "StoneDraftedMarginAshlarDressing.i1[2]"
		;
connectAttr "StoneDraftedMarginAshlarChannel.o1" "StoneDraftedMarginAshlarDressing0.i1"
		;
connectAttr "StoneDraftedMarginAshlarGroundmass.ocr" "StoneDraftedMarginAshlarDressing1.i1"
		;
connectAttr "StoneDraftedMarginAshlarSediment.ocr" "StoneDraftedMarginAshlarDressing2.i1"
		;
connectAttr "StoneDraftedMarginAshlarCrystalliteScale.o" "StoneDraftedMarginAshlarCrystallite.uv"
		;
connectAttr "StoneDraftedMarginAshlarCrystalliteScale.ofs" "StoneDraftedMarginAshlarCrystallite.fs"
		;
connectAttr "StoneDraftedMarginAshlarDressScale.o" "StoneDraftedMarginAshlarDress.uv"
		;
connectAttr "StoneDraftedMarginAshlarDressScale.ofs" "StoneDraftedMarginAshlarDress.fs"
		;
connectAttr "StoneDraftedMarginAshlarDress.ocr" "StoneDraftedMarginAshlarExposure.c1r"
		;
connectAttr "StoneDraftedMarginAshlarCrystallite.ocr" "StoneDraftedMarginAshlarExposure.c2r"
		;
connectAttr "StoneDraftedMarginAshlarPoint.ocr" "StoneDraftedMarginAshlarExposure.b"
		;
connectAttr "StoneDraftedMarginAshlarBody0.o" "StoneDraftedMarginAshlarBody.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarBody1.o" "StoneDraftedMarginAshlarBody.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarBody2.o" "StoneDraftedMarginAshlarBody.i1[2]"
		;
connectAttr "StoneDraftedMarginAshlarRedBed.o1" "StoneDraftedMarginAshlarBody0.i1"
		;
connectAttr "StoneDraftedMarginAshlarExposure.opr" "StoneDraftedMarginAshlarBody1.i1"
		;
connectAttr "StoneDraftedMarginAshlarDress.ocr" "StoneDraftedMarginAshlarBody2.i1"
		;
connectAttr "StoneDraftedMarginAshlarRelief0.o" "StoneDraftedMarginAshlarRelief.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarRelief1.o" "StoneDraftedMarginAshlarRelief.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarDressing.o1" "StoneDraftedMarginAshlarRelief0.i1"
		;
connectAttr "StoneDraftedMarginAshlarExposure.opr" "StoneDraftedMarginAshlarRelief1.i1"
		;
connectAttr "StoneDraftedMarginAshlarContact0.o" "StoneDraftedMarginAshlarContact.i1[0]"
		;
connectAttr "StoneDraftedMarginAshlarContact1.o" "StoneDraftedMarginAshlarContact.i1[1]"
		;
connectAttr "StoneDraftedMarginAshlarContact2.o" "StoneDraftedMarginAshlarContact.i1[2]"
		;
connectAttr "StoneDraftedMarginAshlarContact3.o" "StoneDraftedMarginAshlarContact.i1[3]"
		;
connectAttr "StoneDraftedMarginAshlarPoint.ocr" "StoneDraftedMarginAshlarContact0.i1"
		;
connectAttr "StoneDraftedMarginAshlarDressing.o1" "StoneDraftedMarginAshlarContact1.i1"
		;
connectAttr "StoneDraftedMarginAshlarCrystallite.ocr" "StoneDraftedMarginAshlarContact2.i1"
		;
connectAttr "StoneDraftedMarginAshlarDress.ocr" "StoneDraftedMarginAshlarContact3.i1"
		;
connectAttr "StoneDraftedMarginAshlarContact.o1" "StoneDraftedMarginAshlarScatterRange.ipr"
		;
connectAttr "StoneDraftedMarginAshlarScatterRange.opr" "StoneDraftedMarginAshlarScatter.v"
		;
connectAttr "StoneDraftedMarginAshlarBody.o1" "StoneDraftedMarginAshlarLinearRange.ipr"
		;
connectAttr "StoneDraftedMarginAshlarLinearRange.opr" "StoneDraftedMarginAshlarPigment.v"
		;
connectAttr "StoneDraftedMarginAshlarRelief.o1" "StoneDraftedMarginAshlarStrike.bv"
		;
connectAttr "StoneDraftedMarginAshlarPigment.oc" "StoneDraftedMarginAshlar.base_color"
		;
connectAttr "StoneDraftedMarginAshlarScatter.ocr" "StoneDraftedMarginAshlar.specular_roughness"
		;
connectAttr "StoneDraftedMarginAshlarStrike.o" "StoneDraftedMarginAshlar.n";
connectAttr "StoneDraftedMarginAshlar.out" "StoneDraftedMarginAshlarSG.ss";
connectAttr "StoneDraftedMarginAshlarBenchShape.iog" "StoneDraftedMarginAshlarSG.dsm"
		 -na;
connectAttr "StoneDraftedMarginAshlarSG.msg" "materialInfo22.sg";
connectAttr "StoneDraftedMarginAshlarRelief.o1" "StoneDraftedMarginAshlarReading.i1x"
		;
connectAttr "StoneDraftedMarginAshlarScatter.ocr" "StoneDraftedMarginAshlarReading.i1y"
		;
connectAttr "StoneChannelledBasementBlockSedimentScale.o" "StoneChannelledBasementBlockSediment.uv"
		;
connectAttr "StoneChannelledBasementBlockSedimentScale.ofs" "StoneChannelledBasementBlockSediment.fs"
		;
connectAttr "StoneChannelledBasementBlockGroundmassScale.o" "StoneChannelledBasementBlockGroundmass.uv"
		;
connectAttr "StoneChannelledBasementBlockGroundmassScale.ofs" "StoneChannelledBasementBlockGroundmass.fs"
		;
connectAttr "StoneChannelledBasementBlockChiselScale.o" "StoneChannelledBasementBlockChisel.uv"
		;
connectAttr "StoneChannelledBasementBlockChiselScale.ofs" "StoneChannelledBasementBlockChisel.fs"
		;
connectAttr "StoneChannelledBasementBlockChiselSwell.o" "StoneChannelledBasementBlockChiselScale.ofv"
		;
connectAttr "StoneChannelledBasementBlockSediment.ocr" "StoneChannelledBasementBlockChiselSwell.i1"
		;
connectAttr "StoneChannelledBasementBlockPointScale.o" "StoneChannelledBasementBlockPoint.uv"
		;
connectAttr "StoneChannelledBasementBlockPointScale.ofs" "StoneChannelledBasementBlockPoint.fs"
		;
connectAttr "StoneChannelledBasementBlockDraftScale.o" "StoneChannelledBasementBlockDraft.uv"
		;
connectAttr "StoneChannelledBasementBlockDraftScale.ofs" "StoneChannelledBasementBlockDraft.fs"
		;
connectAttr "StoneChannelledBasementBlockGroundmass.ocr" "StoneChannelledBasementBlockOffset.c1r"
		;
connectAttr "StoneChannelledBasementBlockChisel.ocr" "StoneChannelledBasementBlockOffset.c2r"
		;
connectAttr "StoneChannelledBasementBlockDraft.ocr" "StoneChannelledBasementBlockOffset.b"
		;
connectAttr "StoneChannelledBasementBlockChannel0.o" "StoneChannelledBasementBlockChannel.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockChannel1.o" "StoneChannelledBasementBlockChannel.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockOffset.opr" "StoneChannelledBasementBlockChannel0.i1"
		;
connectAttr "StoneChannelledBasementBlockDraft.ocr" "StoneChannelledBasementBlockChannel1.i1"
		;
connectAttr "StoneChannelledBasementBlockRedBed0.o" "StoneChannelledBasementBlockRedBed.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockRedBed1.o" "StoneChannelledBasementBlockRedBed.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockRedBed2.o" "StoneChannelledBasementBlockRedBed.i1[2]"
		;
connectAttr "StoneChannelledBasementBlockRedBed3.o" "StoneChannelledBasementBlockRedBed.i1[3]"
		;
connectAttr "StoneChannelledBasementBlockSediment.ocr" "StoneChannelledBasementBlockRedBed0.i1"
		;
connectAttr "StoneChannelledBasementBlockGroundmass.ocr" "StoneChannelledBasementBlockRedBed1.i1"
		;
connectAttr "StoneChannelledBasementBlockChannel.o1" "StoneChannelledBasementBlockRedBed2.i1"
		;
connectAttr "StoneChannelledBasementBlockPoint.ocr" "StoneChannelledBasementBlockRedBed3.i1"
		;
connectAttr "StoneChannelledBasementBlockDressing0.o" "StoneChannelledBasementBlockDressing.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockDressing1.o" "StoneChannelledBasementBlockDressing.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockDressing2.o" "StoneChannelledBasementBlockDressing.i1[2]"
		;
connectAttr "StoneChannelledBasementBlockChannel.o1" "StoneChannelledBasementBlockDressing0.i1"
		;
connectAttr "StoneChannelledBasementBlockGroundmass.ocr" "StoneChannelledBasementBlockDressing1.i1"
		;
connectAttr "StoneChannelledBasementBlockSediment.ocr" "StoneChannelledBasementBlockDressing2.i1"
		;
connectAttr "StoneChannelledBasementBlockCrystalliteScale.o" "StoneChannelledBasementBlockCrystallite.uv"
		;
connectAttr "StoneChannelledBasementBlockCrystalliteScale.ofs" "StoneChannelledBasementBlockCrystallite.fs"
		;
connectAttr "StoneChannelledBasementBlockDressScale.o" "StoneChannelledBasementBlockDress.uv"
		;
connectAttr "StoneChannelledBasementBlockDressScale.ofs" "StoneChannelledBasementBlockDress.fs"
		;
connectAttr "StoneChannelledBasementBlockDress.ocr" "StoneChannelledBasementBlockExposure.c1r"
		;
connectAttr "StoneChannelledBasementBlockCrystallite.ocr" "StoneChannelledBasementBlockExposure.c2r"
		;
connectAttr "StoneChannelledBasementBlockPoint.ocr" "StoneChannelledBasementBlockExposure.b"
		;
connectAttr "StoneChannelledBasementBlockBody0.o" "StoneChannelledBasementBlockBody.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockBody1.o" "StoneChannelledBasementBlockBody.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockBody2.o" "StoneChannelledBasementBlockBody.i1[2]"
		;
connectAttr "StoneChannelledBasementBlockRedBed.o1" "StoneChannelledBasementBlockBody0.i1"
		;
connectAttr "StoneChannelledBasementBlockExposure.opr" "StoneChannelledBasementBlockBody1.i1"
		;
connectAttr "StoneChannelledBasementBlockDress.ocr" "StoneChannelledBasementBlockBody2.i1"
		;
connectAttr "StoneChannelledBasementBlockRelief0.o" "StoneChannelledBasementBlockRelief.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockRelief1.o" "StoneChannelledBasementBlockRelief.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockDressing.o1" "StoneChannelledBasementBlockRelief0.i1"
		;
connectAttr "StoneChannelledBasementBlockExposure.opr" "StoneChannelledBasementBlockRelief1.i1"
		;
connectAttr "StoneChannelledBasementBlockContact0.o" "StoneChannelledBasementBlockContact.i1[0]"
		;
connectAttr "StoneChannelledBasementBlockContact1.o" "StoneChannelledBasementBlockContact.i1[1]"
		;
connectAttr "StoneChannelledBasementBlockContact2.o" "StoneChannelledBasementBlockContact.i1[2]"
		;
connectAttr "StoneChannelledBasementBlockContact3.o" "StoneChannelledBasementBlockContact.i1[3]"
		;
connectAttr "StoneChannelledBasementBlockPoint.ocr" "StoneChannelledBasementBlockContact0.i1"
		;
connectAttr "StoneChannelledBasementBlockDressing.o1" "StoneChannelledBasementBlockContact1.i1"
		;
connectAttr "StoneChannelledBasementBlockCrystallite.ocr" "StoneChannelledBasementBlockContact2.i1"
		;
connectAttr "StoneChannelledBasementBlockDress.ocr" "StoneChannelledBasementBlockContact3.i1"
		;
connectAttr "StoneChannelledBasementBlockContact.o1" "StoneChannelledBasementBlockScatterRange.ipr"
		;
connectAttr "StoneChannelledBasementBlockScatterRange.opr" "StoneChannelledBasementBlockScatter.v"
		;
connectAttr "StoneChannelledBasementBlockBody.o1" "StoneChannelledBasementBlockLinearRange.ipr"
		;
connectAttr "StoneChannelledBasementBlockLinearRange.opr" "StoneChannelledBasementBlockPigment.v"
		;
connectAttr "StoneChannelledBasementBlockRelief.o1" "StoneChannelledBasementBlockStrike.bv"
		;
connectAttr "StoneChannelledBasementBlockPigment.oc" "StoneChannelledBasementBlock.base_color"
		;
connectAttr "StoneChannelledBasementBlockScatter.ocr" "StoneChannelledBasementBlock.specular_roughness"
		;
connectAttr "StoneChannelledBasementBlockStrike.o" "StoneChannelledBasementBlock.n"
		;
connectAttr "StoneChannelledBasementBlock.out" "StoneChannelledBasementBlockSG.ss"
		;
connectAttr "StoneChannelledBasementBlockBenchShape.iog" "StoneChannelledBasementBlockSG.dsm"
		 -na;
connectAttr "StoneChannelledBasementBlockSG.msg" "materialInfo23.sg";
connectAttr "StoneChannelledBasementBlockRelief.o1" "StoneChannelledBasementBlockReading.i1x"
		;
connectAttr "StoneChannelledBasementBlockScatter.ocr" "StoneChannelledBasementBlockReading.i1y"
		;
connectAttr "StoneAxedRedSandstoneSedimentScale.o" "StoneAxedRedSandstoneSediment.uv"
		;
connectAttr "StoneAxedRedSandstoneSedimentScale.ofs" "StoneAxedRedSandstoneSediment.fs"
		;
connectAttr "StoneAxedRedSandstoneGroundmassScale.o" "StoneAxedRedSandstoneGroundmass.uv"
		;
connectAttr "StoneAxedRedSandstoneGroundmassScale.ofs" "StoneAxedRedSandstoneGroundmass.fs"
		;
connectAttr "StoneAxedRedSandstoneChiselScale.o" "StoneAxedRedSandstoneChisel.uv"
		;
connectAttr "StoneAxedRedSandstoneChiselScale.ofs" "StoneAxedRedSandstoneChisel.fs"
		;
connectAttr "StoneAxedRedSandstoneChiselSwell.o" "StoneAxedRedSandstoneChiselScale.ofv"
		;
connectAttr "StoneAxedRedSandstoneSediment.ocr" "StoneAxedRedSandstoneChiselSwell.i1"
		;
connectAttr "StoneAxedRedSandstonePointScale.o" "StoneAxedRedSandstonePoint.uv";
connectAttr "StoneAxedRedSandstonePointScale.ofs" "StoneAxedRedSandstonePoint.fs"
		;
connectAttr "StoneAxedRedSandstoneRedBed0.o" "StoneAxedRedSandstoneRedBed.i1[0]"
		;
connectAttr "StoneAxedRedSandstoneRedBed1.o" "StoneAxedRedSandstoneRedBed.i1[1]"
		;
connectAttr "StoneAxedRedSandstoneRedBed2.o" "StoneAxedRedSandstoneRedBed.i1[2]"
		;
connectAttr "StoneAxedRedSandstoneRedBed3.o" "StoneAxedRedSandstoneRedBed.i1[3]"
		;
connectAttr "StoneAxedRedSandstoneSediment.ocr" "StoneAxedRedSandstoneRedBed0.i1"
		;
connectAttr "StoneAxedRedSandstoneGroundmass.ocr" "StoneAxedRedSandstoneRedBed1.i1"
		;
connectAttr "StoneAxedRedSandstoneChisel.ocr" "StoneAxedRedSandstoneRedBed2.i1";
connectAttr "StoneAxedRedSandstonePoint.ocr" "StoneAxedRedSandstoneRedBed3.i1";
connectAttr "StoneAxedRedSandstoneDressing0.o" "StoneAxedRedSandstoneDressing.i1[0]"
		;
connectAttr "StoneAxedRedSandstoneDressing1.o" "StoneAxedRedSandstoneDressing.i1[1]"
		;
connectAttr "StoneAxedRedSandstoneDressing2.o" "StoneAxedRedSandstoneDressing.i1[2]"
		;
connectAttr "StoneAxedRedSandstoneChisel.ocr" "StoneAxedRedSandstoneDressing0.i1"
		;
connectAttr "StoneAxedRedSandstoneGroundmass.ocr" "StoneAxedRedSandstoneDressing1.i1"
		;
connectAttr "StoneAxedRedSandstoneSediment.ocr" "StoneAxedRedSandstoneDressing2.i1"
		;
connectAttr "StoneAxedRedSandstoneCrystalliteScale.o" "StoneAxedRedSandstoneCrystallite.uv"
		;
connectAttr "StoneAxedRedSandstoneCrystalliteScale.ofs" "StoneAxedRedSandstoneCrystallite.fs"
		;
connectAttr "StoneAxedRedSandstoneDressScale.o" "StoneAxedRedSandstoneDress.uv";
connectAttr "StoneAxedRedSandstoneDressScale.ofs" "StoneAxedRedSandstoneDress.fs"
		;
connectAttr "StoneAxedRedSandstoneDress.ocr" "StoneAxedRedSandstoneExposure.c1r"
		;
connectAttr "StoneAxedRedSandstoneCrystallite.ocr" "StoneAxedRedSandstoneExposure.c2r"
		;
connectAttr "StoneAxedRedSandstonePoint.ocr" "StoneAxedRedSandstoneExposure.b";
connectAttr "StoneAxedRedSandstoneBody0.o" "StoneAxedRedSandstoneBody.i1[0]";
connectAttr "StoneAxedRedSandstoneBody1.o" "StoneAxedRedSandstoneBody.i1[1]";
connectAttr "StoneAxedRedSandstoneBody2.o" "StoneAxedRedSandstoneBody.i1[2]";
connectAttr "StoneAxedRedSandstoneRedBed.o1" "StoneAxedRedSandstoneBody0.i1";
connectAttr "StoneAxedRedSandstoneExposure.opr" "StoneAxedRedSandstoneBody1.i1";
connectAttr "StoneAxedRedSandstoneDress.ocr" "StoneAxedRedSandstoneBody2.i1";
connectAttr "StoneAxedRedSandstoneRelief0.o" "StoneAxedRedSandstoneRelief.i1[0]"
		;
connectAttr "StoneAxedRedSandstoneRelief1.o" "StoneAxedRedSandstoneRelief.i1[1]"
		;
connectAttr "StoneAxedRedSandstoneDressing.o1" "StoneAxedRedSandstoneRelief0.i1"
		;
connectAttr "StoneAxedRedSandstoneExposure.opr" "StoneAxedRedSandstoneRelief1.i1"
		;
connectAttr "StoneAxedRedSandstoneContact0.o" "StoneAxedRedSandstoneContact.i1[0]"
		;
connectAttr "StoneAxedRedSandstoneContact1.o" "StoneAxedRedSandstoneContact.i1[1]"
		;
connectAttr "StoneAxedRedSandstoneContact2.o" "StoneAxedRedSandstoneContact.i1[2]"
		;
connectAttr "StoneAxedRedSandstoneContact3.o" "StoneAxedRedSandstoneContact.i1[3]"
		;
connectAttr "StoneAxedRedSandstonePoint.ocr" "StoneAxedRedSandstoneContact0.i1";
connectAttr "StoneAxedRedSandstoneDressing.o1" "StoneAxedRedSandstoneContact1.i1"
		;
connectAttr "StoneAxedRedSandstoneCrystallite.ocr" "StoneAxedRedSandstoneContact2.i1"
		;
connectAttr "StoneAxedRedSandstoneDress.ocr" "StoneAxedRedSandstoneContact3.i1";
connectAttr "StoneAxedRedSandstoneContact.o1" "StoneAxedRedSandstoneScatterRange.ipr"
		;
connectAttr "StoneAxedRedSandstoneScatterRange.opr" "StoneAxedRedSandstoneScatter.v"
		;
connectAttr "StoneAxedRedSandstoneBody.o1" "StoneAxedRedSandstoneLinearRange.ipr"
		;
connectAttr "StoneAxedRedSandstoneLinearRange.opr" "StoneAxedRedSandstonePigment.v"
		;
connectAttr "StoneAxedRedSandstoneRelief.o1" "StoneAxedRedSandstoneStrike.bv";
connectAttr "StoneAxedRedSandstonePigment.oc" "StoneAxedRedSandstone.base_color"
		;
connectAttr "StoneAxedRedSandstoneScatter.ocr" "StoneAxedRedSandstone.specular_roughness"
		;
connectAttr "StoneAxedRedSandstoneStrike.o" "StoneAxedRedSandstone.n";
connectAttr "StoneAxedRedSandstone.out" "StoneAxedRedSandstoneSG.ss";
connectAttr "StoneAxedRedSandstoneBenchShape.iog" "StoneAxedRedSandstoneSG.dsm" 
		-na;
connectAttr "StoneAxedRedSandstoneSG.msg" "materialInfo24.sg";
connectAttr "StoneAxedRedSandstoneRelief.o1" "StoneAxedRedSandstoneReading.i1x";
connectAttr "StoneAxedRedSandstoneScatter.ocr" "StoneAxedRedSandstoneReading.i1y"
		;
connectAttr "StonePurbeckFlagstoneSedimentScale.o" "StonePurbeckFlagstoneSediment.uv"
		;
connectAttr "StonePurbeckFlagstoneSedimentScale.ofs" "StonePurbeckFlagstoneSediment.fs"
		;
connectAttr "StonePurbeckFlagstoneGroundmassScale.o" "StonePurbeckFlagstoneGroundmass.uv"
		;
connectAttr "StonePurbeckFlagstoneGroundmassScale.ofs" "StonePurbeckFlagstoneGroundmass.fs"
		;
connectAttr "StonePurbeckFlagstoneSilicateScale.o" "StonePurbeckFlagstoneSilicate.uv"
		;
connectAttr "StonePurbeckFlagstoneSilicateScale.ofs" "StonePurbeckFlagstoneSilicate.fs"
		;
connectAttr "StonePurbeckFlagstoneSilicate.ocr" "StonePurbeckFlagstoneBeddingRange.ipr"
		;
connectAttr "StonePurbeckFlagstoneBeddingRange.opr" "StonePurbeckFlagstoneBedding.v"
		;
connectAttr "StonePurbeckFlagstoneClastScale.o" "StonePurbeckFlagstoneClast.uv";
connectAttr "StonePurbeckFlagstoneClastScale.ofs" "StonePurbeckFlagstoneClast.fs"
		;
connectAttr "StonePurbeckFlagstoneRustBed0.o" "StonePurbeckFlagstoneRustBed.i1[0]"
		;
connectAttr "StonePurbeckFlagstoneRustBed1.o" "StonePurbeckFlagstoneRustBed.i1[1]"
		;
connectAttr "StonePurbeckFlagstoneRustBed2.o" "StonePurbeckFlagstoneRustBed.i1[2]"
		;
connectAttr "StonePurbeckFlagstoneRustBed3.o" "StonePurbeckFlagstoneRustBed.i1[3]"
		;
connectAttr "StonePurbeckFlagstoneSediment.ocr" "StonePurbeckFlagstoneRustBed0.i1"
		;
connectAttr "StonePurbeckFlagstoneBedding.ocr" "StonePurbeckFlagstoneRustBed1.i1"
		;
connectAttr "StonePurbeckFlagstoneGroundmass.ocr" "StonePurbeckFlagstoneRustBed2.i1"
		;
connectAttr "StonePurbeckFlagstoneClast.ocr" "StonePurbeckFlagstoneRustBed3.i1";
connectAttr "StonePurbeckFlagstoneSplitFace0.o" "StonePurbeckFlagstoneSplitFace.i1[0]"
		;
connectAttr "StonePurbeckFlagstoneSplitFace1.o" "StonePurbeckFlagstoneSplitFace.i1[1]"
		;
connectAttr "StonePurbeckFlagstoneSplitFace2.o" "StonePurbeckFlagstoneSplitFace.i1[2]"
		;
connectAttr "StonePurbeckFlagstoneBedding.ocr" "StonePurbeckFlagstoneSplitFace0.i1"
		;
connectAttr "StonePurbeckFlagstoneClast.ocr" "StonePurbeckFlagstoneSplitFace1.i1"
		;
connectAttr "StonePurbeckFlagstoneGroundmass.ocr" "StonePurbeckFlagstoneSplitFace2.i1"
		;
connectAttr "StonePurbeckFlagstoneCrystalliteScale.o" "StonePurbeckFlagstoneCrystallite.uv"
		;
connectAttr "StonePurbeckFlagstoneCrystalliteScale.ofs" "StonePurbeckFlagstoneCrystallite.fs"
		;
connectAttr "StonePurbeckFlagstoneDressScale.o" "StonePurbeckFlagstoneDress.uv";
connectAttr "StonePurbeckFlagstoneDressScale.ofs" "StonePurbeckFlagstoneDress.fs"
		;
connectAttr "StonePurbeckFlagstoneDress.ocr" "StonePurbeckFlagstoneExposure.c1r"
		;
connectAttr "StonePurbeckFlagstoneCrystallite.ocr" "StonePurbeckFlagstoneExposure.c2r"
		;
connectAttr "StonePurbeckFlagstoneClast.ocr" "StonePurbeckFlagstoneExposure.b";
connectAttr "StonePurbeckFlagstoneBody0.o" "StonePurbeckFlagstoneBody.i1[0]";
connectAttr "StonePurbeckFlagstoneBody1.o" "StonePurbeckFlagstoneBody.i1[1]";
connectAttr "StonePurbeckFlagstoneBody2.o" "StonePurbeckFlagstoneBody.i1[2]";
connectAttr "StonePurbeckFlagstoneRustBed.o1" "StonePurbeckFlagstoneBody0.i1";
connectAttr "StonePurbeckFlagstoneExposure.opr" "StonePurbeckFlagstoneBody1.i1";
connectAttr "StonePurbeckFlagstoneDress.ocr" "StonePurbeckFlagstoneBody2.i1";
connectAttr "StonePurbeckFlagstoneRelief0.o" "StonePurbeckFlagstoneRelief.i1[0]"
		;
connectAttr "StonePurbeckFlagstoneRelief1.o" "StonePurbeckFlagstoneRelief.i1[1]"
		;
connectAttr "StonePurbeckFlagstoneSplitFace.o1" "StonePurbeckFlagstoneRelief0.i1"
		;
connectAttr "StonePurbeckFlagstoneExposure.opr" "StonePurbeckFlagstoneRelief1.i1"
		;
connectAttr "StonePurbeckFlagstoneContact0.o" "StonePurbeckFlagstoneContact.i1[0]"
		;
connectAttr "StonePurbeckFlagstoneContact1.o" "StonePurbeckFlagstoneContact.i1[1]"
		;
connectAttr "StonePurbeckFlagstoneContact2.o" "StonePurbeckFlagstoneContact.i1[2]"
		;
connectAttr "StonePurbeckFlagstoneContact3.o" "StonePurbeckFlagstoneContact.i1[3]"
		;
connectAttr "StonePurbeckFlagstoneClast.ocr" "StonePurbeckFlagstoneContact0.i1";
connectAttr "StonePurbeckFlagstoneSplitFace.o1" "StonePurbeckFlagstoneContact1.i1"
		;
connectAttr "StonePurbeckFlagstoneCrystallite.ocr" "StonePurbeckFlagstoneContact2.i1"
		;
connectAttr "StonePurbeckFlagstoneDress.ocr" "StonePurbeckFlagstoneContact3.i1";
connectAttr "StonePurbeckFlagstoneContact.o1" "StonePurbeckFlagstoneScatterRange.ipr"
		;
connectAttr "StonePurbeckFlagstoneScatterRange.opr" "StonePurbeckFlagstoneScatter.v"
		;
connectAttr "StonePurbeckFlagstoneBody.o1" "StonePurbeckFlagstoneLinearRange.ipr"
		;
connectAttr "StonePurbeckFlagstoneLinearRange.opr" "StonePurbeckFlagstonePigment.v"
		;
connectAttr "StonePurbeckFlagstoneRelief.o1" "StonePurbeckFlagstoneStrike.bv";
connectAttr "StonePurbeckFlagstonePigment.oc" "StonePurbeckFlagstone.base_color"
		;
connectAttr "StonePurbeckFlagstoneScatter.ocr" "StonePurbeckFlagstone.specular_roughness"
		;
connectAttr "StonePurbeckFlagstoneStrike.o" "StonePurbeckFlagstone.n";
connectAttr "StonePurbeckFlagstone.out" "StonePurbeckFlagstoneSG.ss";
connectAttr "StonePurbeckFlagstoneBenchShape.iog" "StonePurbeckFlagstoneSG.dsm" 
		-na;
connectAttr "StonePurbeckFlagstoneSG.msg" "materialInfo25.sg";
connectAttr "StonePurbeckFlagstoneRelief.o1" "StonePurbeckFlagstoneReading.i1x";
connectAttr "StonePurbeckFlagstoneScatter.ocr" "StonePurbeckFlagstoneReading.i1y"
		;
connectAttr "StonePortlandRoachSG.pa" ":renderPartition.st" -na;
connectAttr "StoneWelshPurpleSlateSG.pa" ":renderPartition.st" -na;
connectAttr "StonePortlandBaseBedSG.pa" ":renderPartition.st" -na;
connectAttr "StoneBathFreestoneSG.pa" ":renderPartition.st" -na;
connectAttr "StonePurbeckLimestoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneCaenStoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneClipshamLimestoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneCarraraMarbleSG.pa" ":renderPartition.st" -na;
connectAttr "StoneKilkennyBlackLimestoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneSerpentineSG.pa" ":renderPartition.st" -na;
connectAttr "StoneAberdeenGraniteSG.pa" ":renderPartition.st" -na;
connectAttr "StoneSandstoneGrindstoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneAlabasterSG.pa" ":renderPartition.st" -na;
connectAttr "StoneYorkshireGritstoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneMillstoneGritSG.pa" ":renderPartition.st" -na;
connectAttr "StonePumiceSG.pa" ":renderPartition.st" -na;
connectAttr "StoneChalkSG.pa" ":renderPartition.st" -na;
connectAttr "StoneShingleSG.pa" ":renderPartition.st" -na;
connectAttr "StoneBallastSG.pa" ":renderPartition.st" -na;
connectAttr "StoneCrushedLimestoneSG.pa" ":renderPartition.st" -na;
connectAttr "StoneKnappedFlintPanelSG.pa" ":renderPartition.st" -na;
connectAttr "StoneDraftedMarginAshlarSG.pa" ":renderPartition.st" -na;
connectAttr "StoneChannelledBasementBlockSG.pa" ":renderPartition.st" -na;
connectAttr "StoneAxedRedSandstoneSG.pa" ":renderPartition.st" -na;
connectAttr "StonePurbeckFlagstoneSG.pa" ":renderPartition.st" -na;
connectAttr "StonePortlandRoach.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneWelshPurpleSlate.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePortlandBaseBed.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneBathFreestone.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePurbeckLimestone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneCaenStone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneClipshamLimestone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneCarraraMarble.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneKilkennyBlackLimestone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneSerpentine.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneAberdeenGranite.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneSandstoneGrindstone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneAlabaster.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneYorkshireGritstone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneMillstoneGrit.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePumice.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneChalk.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneShingle.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneBallast.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneCrushedLimestone.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneKnappedFlintPanel.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneDraftedMarginAshlar.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneChannelledBasementBlock.msg" ":defaultShaderList1.s" -na;
connectAttr "StoneAxedRedSandstone.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePurbeckFlagstone.msg" ":defaultShaderList1.s" -na;
connectAttr "StonePortlandRoachSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandRoachGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandRoachShellCastScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandRoachGastropodRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandRoachLipRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachOoidsScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandRoachCream.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachCream0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachCream1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachCream2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachCream3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachMould.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachMould0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachMould1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachMould2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachMould3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandRoachDressScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandRoachExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachScatterRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePortlandRoachLinearRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandRoachStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandRoachReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateSplitScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateSplitSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateLaminaScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateFlakesScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlatePurple.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlatePurple0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlatePurple1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlatePurple2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlatePurple3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateShale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateShale0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateShale1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateShale2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneWelshPurpleSlateRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneWelshPurpleSlateStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneWelshPurpleSlateReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedCalcareousGrainScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedBoasterScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedBoasterSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedShellLensScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedBrokenShell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedBrokenShell0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedBrokenShell1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedSawCut.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedSawCut0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedSawCut1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedSawCut2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedLimeBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedLimeBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedLimeBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedLimeBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedLimeBody3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedDressScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePortlandBaseBedExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePortlandBaseBedScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePortlandBaseBedStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePortlandBaseBedReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBathFreestoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBathFreestoneCalcareousGrainScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBathFreestoneBoasterScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBathFreestoneBoasterSwell.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBathFreestoneShellLensScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBathFreestoneBrokenShell.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneBrokenShell0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBathFreestoneBrokenShell1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBathFreestoneSawCut.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneSawCut0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneSawCut1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneSawCut2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneLimeBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneLimeBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneLimeBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneLimeBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneLimeBody3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneBathFreestoneDressScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneScatterRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneBathFreestoneLinearRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBathFreestoneStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBathFreestoneReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckLimestoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneShellsScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneShellWallRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneNegative.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneCementScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneSmallShells.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneSmallShells0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneSmallShells1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneSmallShells2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneFossilBed.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePurbeckLimestoneFossilBed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneFossilBed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneBuffed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneBuffed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneBuffed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneBuffed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckLimestoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckLimestoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckLimestoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckLimestoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckLimestoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckLimestoneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCaenStoneSedimentScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCaenStoneGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCaenStoneCalcareousGrainScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCaenStoneBoasterScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBoasterSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneShellLensScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCaenStoneBrokenShell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBrokenShell0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBrokenShell1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneSawCut.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneSawCut0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneSawCut1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneSawCut2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLimeBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLimeBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLimeBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLimeBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLimeBody3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCaenStoneDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCaenStoneReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneClipshamLimestoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneCalcareousGrainScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneBoasterScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneBoasterSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneShellLensScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneBrokenShell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneBrokenShell0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneBrokenShell1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneSawCut.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneSawCut0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneSawCut1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneSawCut2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneLimeBody.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneLimeBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneLimeBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneLimeBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneLimeBody3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneExposure.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneClipshamLimestoneBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneClipshamLimestoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneClipshamLimestoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneClipshamLimestoneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCarraraMarbleGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCarraraMarbleFaultScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleSparLineRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCarraraMarbleGraphite.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleMineral.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleMineral0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleMineral1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleMineral2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleHighPolish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleHighPolish0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleHighPolish1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleHighPolish2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCarraraMarbleDressScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleScatterRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCarraraMarbleLinearRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCarraraMarbleStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCarraraMarbleReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneKilkennyBlackLimestoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneShellsScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneShellWallRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneNegative.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneCementScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneSmallShells.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneSmallShells0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneSmallShells1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneSmallShells2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneStem.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneStem0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneStem1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneStem2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBuffed.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBuffed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBuffed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBuffed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSerpentineSedimentScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSerpentineGroundmassScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSerpentineFaultScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineSparLineRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSerpentineSutureScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineStringersRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSerpentineInterlock.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineMineral.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineMineral0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineMineral1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineMineral2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineHighPolish.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineHighPolish0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineHighPolish1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineHighPolish2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSerpentineDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineScatterRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSerpentineLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneSerpentineReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteAggregateScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteFacetRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAberdeenGraniteMicaScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteDarkFleckRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteMinerals.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteMinerals0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteMinerals1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteMinerals2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteMinerals3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteCrush.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteCrush0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteCrush1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteCrush2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteDressScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAberdeenGraniteExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAberdeenGraniteScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAberdeenGraniteStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAberdeenGraniteReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSandstoneGrindstoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneChiselScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneChiselSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstonePointScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneRedBed.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSandstoneGrindstoneRedBed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneRedBed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneRedBed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneRedBed3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneDressing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneDressing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneDressing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneDressing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSandstoneGrindstoneBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSandstoneGrindstoneBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSandstoneGrindstoneBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneSandstoneGrindstoneRelief.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSandstoneGrindstoneRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneSandstoneGrindstoneStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneSandstoneGrindstoneReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAlabasterSedimentScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAlabasterGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAlabasterFaultScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterSparLineRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAlabasterGypsumScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterGypsumSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHoney.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHoney0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHoney1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterMineral.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterMineral0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterMineral1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterMineral2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHighPolish.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHighPolish0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHighPolish1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterHighPolish2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterCrystalliteScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAlabasterDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAlabasterReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneYorkshireGritstoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneSilicateScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneBeddingRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneClastScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneRustBed.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneYorkshireGritstoneRustBed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneRustBed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneRustBed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneRustBed3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneSplitFace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneSplitFace0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneSplitFace1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneSplitFace2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneRelief0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneYorkshireGritstoneRelief1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneYorkshireGritstoneContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneYorkshireGritstoneContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneYorkshireGritstoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneYorkshireGritstoneReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMillstoneGritSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMillstoneGritGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMillstoneGritSilicateScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMillstoneGritBeddingRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMillstoneGritClastScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritRustBed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRustBed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRustBed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRustBed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRustBed3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritSplitFace.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritSplitFace0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritSplitFace1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritSplitFace2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneMillstoneGritDressScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritScatterRange.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneMillstoneGritLinearRange.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneMillstoneGritStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneMillstoneGritReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceSedimentScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceShellsScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceShellWallRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceNegative.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceCementScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceHollowRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceHoneycomb.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceHoneycomb0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceHoneycomb1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceHoneycomb2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceTorn.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceTorn0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceTorn1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceTorn2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceCrystalliteScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePumiceDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePumiceReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkSedimentScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkCalcareousGrainScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneChalkBoasterScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBoasterSwell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkShellLensScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBrokenShell.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBrokenShell0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBrokenShell1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkChalkDust.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkSawCut.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkSawCut0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkSawCut1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkSawCut2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLimeBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLimeBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLimeBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLimeBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLimeBody3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkCrystalliteScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneChalkReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleSedimentScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneShingleAggregateScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCobbleRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMicaScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleDarkFleckRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMinerals.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMinerals0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMinerals1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMinerals2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleMinerals3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCrush.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCrush0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCrush1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCrush2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleCrystalliteScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneShingleDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneShingleReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastSedimentScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastGroundmassScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBallastAggregateScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastFacetRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMicaScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastDarkFleckRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMinerals.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMinerals0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMinerals1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMinerals2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastMinerals3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastCrush.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastCrush0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastCrush1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastCrush2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastCrystalliteScale.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneBallastDressScale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastExposure.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastRelief.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastRelief0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastRelief1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastScatterRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastLinearRange.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneBallastReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneAggregateScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneFacetRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneMicaScale.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCrushedLimestoneDarkFleckRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneMinerals.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneMinerals0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCrushedLimestoneMinerals1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCrushedLimestoneMinerals2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCrushedLimestoneMinerals3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneCrushedLimestoneCrush.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneCrush0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneCrush1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneCrush2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneCrushedLimestoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneCrushedLimestoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneCrushedLimestoneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelFaultScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelSparLineRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelConchoidScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelConchoidSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelCortex.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelCortex0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelCortex1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelCortex2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelCortex3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelShock.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelShock0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelShock1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelShock2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelExposure.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneKnappedFlintPanelBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneKnappedFlintPanelBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneKnappedFlintPanelContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneKnappedFlintPanelContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneKnappedFlintPanelContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneKnappedFlintPanelScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneKnappedFlintPanelStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneKnappedFlintPanelReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDraftedMarginAshlarSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarChiselScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarChiselSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarPointScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDraftScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarOffset.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDraftedMarginAshlarChannel.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarChannel0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarChannel1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarRedBed.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDraftedMarginAshlarRedBed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarRedBed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarRedBed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarRedBed3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDressing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDressing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDressing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDressing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarBody.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDraftedMarginAshlarBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDraftedMarginAshlarBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDraftedMarginAshlarBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneDraftedMarginAshlarRelief.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDraftedMarginAshlarRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneDraftedMarginAshlarStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneDraftedMarginAshlarReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockChiselScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockChiselSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockPointScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDraftScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockOffset.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockChannel.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockChannel0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockChannel1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRedBed.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRedBed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRedBed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRedBed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRedBed3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDressing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDressing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDressing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDressing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockExposure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRelief.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRelief0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockRelief1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneChannelledBasementBlockReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneChiselScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneChiselSwell.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstonePointScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneRedBed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRedBed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRedBed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRedBed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRedBed3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneDressing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneDressing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAxedRedSandstoneDressing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAxedRedSandstoneDressing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StoneAxedRedSandstoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAxedRedSandstoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAxedRedSandstoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAxedRedSandstoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StoneAxedRedSandstoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StoneAxedRedSandstoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StoneAxedRedSandstoneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneSedimentScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneGroundmassScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneSilicateScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneBeddingRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneClastScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneRustBed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRustBed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRustBed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRustBed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRustBed3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneSplitFace.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StonePurbeckFlagstoneSplitFace0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneSplitFace1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneSplitFace2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneCrystalliteScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneDressScale.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneExposure.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckFlagstoneBody0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckFlagstoneBody1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckFlagstoneBody2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StonePurbeckFlagstoneRelief.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRelief0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneRelief1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneScatterRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneLinearRange.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StonePurbeckFlagstoneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StonePurbeckFlagstoneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "StonePortlandRoachSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachShellCast.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachGastropod.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachLip.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachOoids.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandRoachPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateSplit.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateLamina.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateFlakes.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneWelshPurpleSlateDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlateScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneWelshPurpleSlatePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedCalcareousGrain.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StonePortlandBaseBedBoaster.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedShellLens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePortlandBaseBedPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneCalcareousGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneBathFreestoneBoaster.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneShellLens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBathFreestonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneShells.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneShellWall.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneCement.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StonePurbeckLimestoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckLimestonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneCalcareousGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneBoaster.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneShellLens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCaenStonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestoneGroundmass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneClipshamLimestoneCalcareousGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneClipshamLimestoneBoaster.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestoneShellLens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneClipshamLimestoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneClipshamLimestonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleFault.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleSparLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarbleScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCarraraMarblePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKilkennyBlackLimestoneSediment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneKilkennyBlackLimestoneGroundmass.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneShells.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKilkennyBlackLimestoneShellWall.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneCement.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKilkennyBlackLimestoneCrystallite.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneKilkennyBlackLimestoneDress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKilkennyBlackLimestoneScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKilkennyBlackLimestonePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSerpentineSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineFault.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineSparLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineSuture.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineStringers.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentineScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSerpentinePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteAggregate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteFacet.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteMica.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteDarkFleck.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGraniteScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAberdeenGranitePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSandstoneGrindstoneSediment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSandstoneGrindstoneGroundmass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneSandstoneGrindstoneChisel.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSandstoneGrindstonePoint.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSandstoneGrindstoneCrystallite.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneSandstoneGrindstoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSandstoneGrindstoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneSandstoneGrindstonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterFault.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterSparLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterGypsum.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAlabasterPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneGroundmass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneYorkshireGritstoneSilicate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneBedding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneClast.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneYorkshireGritstoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneYorkshireGritstonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritSilicate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritBedding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritClast.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneMillstoneGritPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceShells.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceShellWall.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceCement.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceHollow.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumiceScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePumicePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkCalcareousGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkBoaster.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkShellLens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChalkPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleAggregate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleCobble.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleMica.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleDarkFleck.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShingleScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneShinglePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastAggregate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastFacet.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastMica.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastDarkFleck.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastCrystallite.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneBallastPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneAggregate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneFacet.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneMica.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneDarkFleck.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneCrushedLimestoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneCrushedLimestonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelGroundmass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKnappedFlintPanelFault.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelSparLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelConchoid.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneKnappedFlintPanelDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneKnappedFlintPanelPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarSediment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneDraftedMarginAshlarGroundmass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneDraftedMarginAshlarChisel.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarPoint.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarDraft.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarCrystallite.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneDraftedMarginAshlarDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneDraftedMarginAshlarPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneChannelledBasementBlockSediment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneChannelledBasementBlockGroundmass.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneChannelledBasementBlockChisel.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneChannelledBasementBlockPoint.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneChannelledBasementBlockDraft.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneChannelledBasementBlockCrystallite.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StoneChannelledBasementBlockDress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneChannelledBasementBlockScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneChannelledBasementBlockPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StoneAxedRedSandstoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstoneChisel.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstonePoint.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StoneAxedRedSandstoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StoneAxedRedSandstonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneSediment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneGroundmass.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneSilicate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneBedding.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneClast.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneCrystallite.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StonePurbeckFlagstoneDress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StonePurbeckFlagstonePigment.msg" ":defaultTextureList1.tx" -na;
// End of Quarry.ma
