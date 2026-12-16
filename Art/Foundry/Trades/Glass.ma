//Maya ASCII 2027ff03 scene
//Name: Glass.ma
//Last modified: Tue, Dec 15, 2026 06:01:54 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "A538658E-774E-5664-2D55-9B8A1B9A4BC1";
createNode transform -s -n "persp";
	rename -uid "8FDBAB2F-1B4B-E4F5-DEE7-2D804931D858";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "1C25D54A-F944-2C5F-D13F-F5A5F7B37E1A";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "FD209CED-DE44-74E1-880A-358CB4D37B1E";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "3A3F2C2E-C047-02FF-CAB7-CC8B59E70885";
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
	rename -uid "573069D7-0045-C95E-7953-79A7E42F99F8";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "E90C1115-454C-C8BF-857B-D09A96C47B57";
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
	rename -uid "40083F65-654F-6EB8-8104-838AF2743A94";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "FDAB0EF9-1144-F537-2726-88A01D4D5246";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "TradeGlassCrownGlassBench";
	rename -uid "1B8AAE2B-E04A-DE86-C821-668BCDD378CE";
	setAttr ".t" -type "double3" 0 0.12 0 ;
createNode mesh -n "TradeGlassCrownGlassBenchShape" -p "TradeGlassCrownGlassBench";
	rename -uid "4BA72556-2545-4791-8DA5-40B781D57B71";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassCylinderSheetGlassBench";
	rename -uid "C9933CF0-854A-818F-D8DC-B3B2EC8FA53E";
	setAttr ".t" -type "double3" 48 0.155 0 ;
createNode mesh -n "TradeGlassCylinderSheetGlassBenchShape" -p "TradeGlassCylinderSheetGlassBench";
	rename -uid "863E0DEB-A14C-7950-E8D1-05AC159CE4F4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassPolishedPlateGlassBench";
	rename -uid "F4B1A85F-FC4C-85E3-D6A9-1E849BC38DA7";
	setAttr ".t" -type "double3" 96 0.38 0 ;
createNode mesh -n "TradeGlassPolishedPlateGlassBenchShape" -p "TradeGlassPolishedPlateGlassBench";
	rename -uid "6FCB25C9-2241-0D26-7CFC-FCA28C4129FB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassRolledGlassBench";
	rename -uid "1CD363A2-E045-530D-A6C4-E9941B388B59";
	setAttr ".t" -type "double3" 144 0.23 0 ;
createNode mesh -n "TradeGlassRolledGlassBenchShape" -p "TradeGlassRolledGlassBench";
	rename -uid "5546C2B8-BF42-7E17-0166-9CBFCC2F9848";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassBullseyePaneBench";
	rename -uid "D388227B-1F4B-E010-84F6-4B8983F49BCB";
	setAttr ".t" -type "double3" 192 0.295 0 ;
createNode mesh -n "TradeGlassBullseyePaneBenchShape" -p "TradeGlassBullseyePaneBench";
	rename -uid "3A9933E6-0942-1581-53F2-2791A0674875";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassPrismPavementLightBench";
	rename -uid "43DDE97C-8842-523F-FD1D-85A6CD7901A2";
	setAttr ".t" -type "double3" 240 1.2 0 ;
createNode mesh -n "TradeGlassPrismPavementLightBenchShape" -p "TradeGlassPrismPavementLightBench";
	rename -uid "8EB88682-C443-5B6D-B09C-AEB1A813835C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassRippleGlassBench";
	rename -uid "B56858E5-9F4D-7C18-8D2A-A3914D1978DC";
	setAttr ".t" -type "double3" 0 0.24 48 ;
createNode mesh -n "TradeGlassRippleGlassBenchShape" -p "TradeGlassRippleGlassBench";
	rename -uid "1763F10B-6E45-A06A-6453-179DE6A4AE0B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassGroundGlassBench";
	rename -uid "E9D4319A-C246-2268-BEC5-BAAAC68AFF4C";
	setAttr ".t" -type "double3" 48 0.19 48 ;
createNode mesh -n "TradeGlassGroundGlassBenchShape" -p "TradeGlassGroundGlassBench";
	rename -uid "C55F1084-F94A-853F-49F0-249F3C50F25B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassAcidEtchedGlassBench";
	rename -uid "2BC7FB1D-1E48-7EA0-4C64-01A2F8931308";
	setAttr ".t" -type "double3" 96 0.255 48 ;
createNode mesh -n "TradeGlassAcidEtchedGlassBenchShape" -p "TradeGlassAcidEtchedGlassBench";
	rename -uid "398FB69F-D146-3078-8876-A0B013A44D06";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassPotMetalStainedGlassBench";
	rename -uid "7837AA8C-664D-35C3-7AA0-4F91A1F54D98";
	setAttr ".t" -type "double3" 144 0.18 48 ;
createNode mesh -n "TradeGlassPotMetalStainedGlassBenchShape" -p "TradeGlassPotMetalStainedGlassBench";
	rename -uid "DCCDF823-0C46-18E7-C07C-D68AC562B205";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassFlashedGlassBench";
	rename -uid "ED5BC834-7641-C3FB-003F-91AD362106A5";
	setAttr ".t" -type "double3" 192 0.17 48 ;
createNode mesh -n "TradeGlassFlashedGlassBenchShape" -p "TradeGlassFlashedGlassBench";
	rename -uid "89F385BE-0843-8D0E-1208-E8BE3B7BD575";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassOpalGlassBench";
	rename -uid "53165ED5-F340-A12A-42B9-3F80455B63F9";
	setAttr ".t" -type "double3" 240 0.245 48 ;
createNode mesh -n "TradeGlassOpalGlassBenchShape" -p "TradeGlassOpalGlassBench";
	rename -uid "0751E176-B548-681B-9EC5-079B40EB15E2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassCutLeadCrystalBench";
	rename -uid "F8B685B9-3A4D-5E2C-9BF2-C2B7FAF70444";
	setAttr ".t" -type "double3" 0 0.55 96 ;
createNode mesh -n "TradeGlassCutLeadCrystalBenchShape" -p "TradeGlassCutLeadCrystalBench";
	rename -uid "B88F72AD-C143-C540-1A8F-D594BB9C0C84";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassPressedGlassBench";
	rename -uid "03FF1107-E141-5C93-D3FD-0582BCDC9085";
	setAttr ".t" -type "double3" 48 0.375 96 ;
createNode mesh -n "TradeGlassPressedGlassBenchShape" -p "TradeGlassPressedGlassBench";
	rename -uid "87F91A64-E34E-569C-6549-739B06C9FDED";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassGreenBottleGlassBench";
	rename -uid "11A6E882-8548-55B2-3306-5EB19241F81F";
	setAttr ".t" -type "double3" 96 0.185 96 ;
createNode mesh -n "TradeGlassGreenBottleGlassBenchShape" -p "TradeGlassGreenBottleGlassBench";
	rename -uid "DD535455-5046-BBB9-5B2B-358CAEC15B39";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassBrownBottleGlassBench";
	rename -uid "D3C7D6AE-7346-7E29-3943-2C922D008799";
	setAttr ".t" -type "double3" 144 0.21 96 ;
createNode mesh -n "TradeGlassBrownBottleGlassBenchShape" -p "TradeGlassBrownBottleGlassBench";
	rename -uid "246B9A5E-AD4E-7CEE-7793-D29C049C2D0B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassMirroredGlassBench";
	rename -uid "9B31ADFE-0F43-2144-BE9C-F59F4CC5805A";
	setAttr ".t" -type "double3" 192 0.355 96 ;
createNode mesh -n "TradeGlassMirroredGlassBenchShape" -p "TradeGlassMirroredGlassBench";
	rename -uid "C4F535FA-384E-8749-ECA5-DB9D86CE6816";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassSilveredGlassBench";
	rename -uid "BAB035E7-1448-1F42-87F0-E6AA1F635E69";
	setAttr ".t" -type "double3" 240 0.29 96 ;
createNode mesh -n "TradeGlassSilveredGlassBenchShape" -p "TradeGlassSilveredGlassBench";
	rename -uid "91A464EB-134D-4CF6-CBFE-FEB8567F3AD4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassFlintOpticalGlassBench";
	rename -uid "084B628A-6645-B177-0B4E-958C9CFBE675";
	setAttr ".t" -type "double3" 0 0.8 144 ;
createNode mesh -n "TradeGlassFlintOpticalGlassBenchShape" -p "TradeGlassFlintOpticalGlassBench";
	rename -uid "7663C470-9C4E-6116-B030-36AD781D8916";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassGlassPasteBench";
	rename -uid "5DDC567B-B94F-20DC-5A66-95866BD8AD8A";
	setAttr ".t" -type "double3" 48 0.345 144 ;
createNode mesh -n "TradeGlassGlassPasteBenchShape" -p "TradeGlassGlassPasteBench";
	rename -uid "B11AE803-2D4B-A537-0614-F0AA28BC1AC0";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassGlassBeadsBench";
	rename -uid "D15B91F7-4D48-1A8D-E76F-C095149F8687";
	setAttr ".t" -type "double3" 96 0.195 144 ;
createNode mesh -n "TradeGlassGlassBeadsBenchShape" -p "TradeGlassGlassBeadsBench";
	rename -uid "29B9E61F-4242-BD11-2739-A6A0AF6D1D85";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassLampChimneyGlassBench";
	rename -uid "607338DF-A145-9203-C7CC-44B29791CAB6";
	setAttr ".t" -type "double3" 144 0.067 144 ;
createNode mesh -n "TradeGlassLampChimneyGlassBenchShape" -p "TradeGlassLampChimneyGlassBench";
	rename -uid "F5F1FFD4-EC44-F3F5-1404-72B35444B4C8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassWireCastRoofGlassBench";
	rename -uid "4583CA21-7146-9E09-FE33-E38120079CC8";
	setAttr ".t" -type "double3" 192 0.435 144 ;
createNode mesh -n "TradeGlassWireCastRoofGlassBenchShape" -p "TradeGlassWireCastRoofGlassBench";
	rename -uid "F9FB3070-AA42-63F0-871E-D3878C738264";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassStarPressedSaltCellarBench";
	rename -uid "614E6C17-5E4D-E63A-C508-E6BD5EED2B94";
	setAttr ".t" -type "double3" 240 0.6 144 ;
createNode mesh -n "TradeGlassStarPressedSaltCellarBenchShape" -p "TradeGlassStarPressedSaltCellarBench";
	rename -uid "6421BAC8-4640-10FD-5EDF-4B8B72A408F8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassRibbedSignalLanternBench";
	rename -uid "0B8182EC-A044-4E3F-8D52-8894D671A6E6";
	setAttr ".t" -type "double3" 0 0.39 192 ;
createNode mesh -n "TradeGlassRibbedSignalLanternBenchShape" -p "TradeGlassRibbedSignalLanternBench";
	rename -uid "85ABCE02-6D43-5C27-7CD8-01825342FE84";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeGlassWhiteEnamelledLetteringGlassBench";
	rename -uid "702DBBAB-7844-9857-2BD3-CABBED44A0B5";
	setAttr ".t" -type "double3" 48 0.215 192 ;
createNode mesh -n "TradeGlassWhiteEnamelledLetteringGlassBenchShape" -p "TradeGlassWhiteEnamelledLetteringGlassBench";
	rename -uid "709A820B-C841-A87A-E413-F7840A78554E";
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
	rename -uid "D99B1532-6A45-2080-EBB7-63ACE8893F2A";
	setAttr -s 28 ".lnk";
	setAttr -s 28 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "8756D494-3944-53A8-128B-4B939C8025E0";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "64F7B2F1-FE4E-9BC6-3017-02A52FBBA7D5";
createNode displayLayerManager -n "layerManager";
	rename -uid "E199CD67-8345-A697-B5EC-35B565E8FE1B";
createNode displayLayer -n "defaultLayer";
	rename -uid "BDB2110D-7E4C-A7B8-1A40-C4B7BAB7D492";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "AD4026F5-1D45-8AE3-81CB-A49C001F03A9";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "5C7AE887-B74D-A67F-7C91-09AB6628B13F";
	setAttr ".g" yes;
createNode ramp -n "TradeGlassCrownGlassBody";
	rename -uid "A0E29270-C54D-0688-C200-5EA7B0272098";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[6].ep" 0.8399999737739563;
	setAttr ".cel[6].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.38 0.38 0.38 ;
createNode place2dTexture -n "TradeGlassCrownGlassBodyLayout";
	rename -uid "214A63E4-8C41-8B92-1DC8-3B84F14354A6";
createNode ramp -n "TradeGlassCrownGlassProcess";
	rename -uid "33990781-1747-DF48-DF01-FF90A752A7A3";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassCrownGlassProcessLayout";
	rename -uid "5C151636-4A46-1903-CD73-DFA89FEB63D2";
	setAttr ".re" -type "float2" 3 3 ;
createNode fractal -n "TradeGlassCrownGlassInclusion";
	rename -uid "B032EFE1-E941-D9E6-D028-2A8602D15553";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassCrownGlassInclusionChart";
	rename -uid "09EC996D-0F41-8C34-37A2-268E07ED3EC5";
	setAttr ".re" -type "float2" 8 2 ;
createNode ramp -n "TradeGlassCrownGlassInclusionGauge";
	rename -uid "89A17EC7-6A4C-2AD7-16A1-16A6227620FC";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode ramp -n "TradeGlassCrownGlassGrain";
	rename -uid "98D2B2F1-C04F-E04F-6B6E-EDB88A0B4BF1";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassCrownGlassGrainLayout";
	rename -uid "D51FCB46-7848-A7FF-F722-E6B62088D9AD";
	setAttr ".re" -type "float2" 147 1 ;
	setAttr ".r" 11;
	setAttr ".n" -type "float2" 0.0020000001 0.0014600001 ;
createNode fractal -n "TradeGlassCrownGlassEdge";
	rename -uid "9FD41D84-D64A-D806-7EC9-C49D693EAA04";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassCrownGlassEdgeChart";
	rename -uid "87C0ABE0-9749-8E36-F9E9-F7AFDA53DAB8";
	setAttr ".re" -type "float2" 246 246 ;
createNode ramp -n "TradeGlassCrownGlassEdgeGauge";
	rename -uid "4843ED2B-FF4C-E072-9416-CFAB23C1D6F2";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode blendColors -n "TradeGlassCrownGlassCords";
	rename -uid "D2C2ACC2-7B44-05C9-6C2B-A49FD86B654F";
createNode plusMinusAverage -n "TradeGlassCrownGlassSweep";
	rename -uid "5F88427A-5441-561C-0D36-9C88ED35DCBC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCrownGlassSweep0";
	rename -uid "64F71BB6-C349-352F-4E47-3CBA25B9E90A";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeGlassCrownGlassSweep1";
	rename -uid "E65B7E44-0B47-D8FC-675F-248F9CC909E5";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeGlassCrownGlassSweep2";
	rename -uid "A58878FB-3646-B9E8-266A-19913E24AC3F";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeGlassCrownGlassGather";
	rename -uid "E662F714-8340-DE7B-03C1-57A49AA691A5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCrownGlassGather0";
	rename -uid "2D9D18DF-7A4F-D5D9-A51E-F1B8EA871ED7";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeGlassCrownGlassGather1";
	rename -uid "D6055869-D54F-391E-4FF4-7094F56E7189";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeGlassCrownGlassGather2";
	rename -uid "A53892DB-7C48-7007-6848-9B848FD51B47";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeGlassCrownGlassContact";
	rename -uid "384BCE41-E845-45AB-C988-9A83611CED8B";
createNode plusMinusAverage -n "TradeGlassCrownGlassBearing";
	rename -uid "476AFABD-E34C-C3E6-03D2-28B91D319144";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCrownGlassBearing0";
	rename -uid "EF681B28-F344-B6CA-1F12-A08FBC448AC9";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassCrownGlassBearing1";
	rename -uid "0E5EA08D-D441-7B59-D4E4-F08EF88E77B5";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassCrownGlassBearing2";
	rename -uid "BCAA6927-104B-30F4-9F91-8AB2D9597982";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassCrownGlassBearing3";
	rename -uid "5534F858-9E4E-5B25-94EA-0388B30E09B0";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassCrownGlassProfile";
	rename -uid "F1FF3C7F-DF43-29F7-A16D-97BF59F0AEB8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCrownGlassProfile0";
	rename -uid "B1F2A113-AA41-96F9-993C-E7B2947F1F09";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassCrownGlassProfile1";
	rename -uid "0ED3609C-BC4F-22C1-98E8-BAB5376A3CF7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassCrownGlassProfile2";
	rename -uid "FFA4F876-A849-A755-A2A3-23A287F11852";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassCrownGlassBodyColour";
	rename -uid "293C87C9-B745-6992-B5E6-B4A268C1120F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCrownGlassBodyColour0";
	rename -uid "46C7C501-6C41-63BF-F1CE-DFAE2B379F8C";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassCrownGlassBodyColour1";
	rename -uid "0071A3B9-8145-4F86-D765-A6AA5985E1B6";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassCrownGlassBodyColour2";
	rename -uid "636F1B90-2E44-AF46-3F94-7D82C065C70F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassCrownGlassBodyColour3";
	rename -uid "5D3AA6F5-8845-DE6F-7610-CBBF98E94686";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassCrownGlassPigment";
	rename -uid "B7D0ACAA-014E-F1F8-9A03-4EBE00681165";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.11953843 0.25015828 0.24228112 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.37626213 0.54572445 0.50888133 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74540418 0.86315721 0.84687322 ;
createNode ramp -n "TradeGlassCrownGlassScatter";
	rename -uid "4CE60F5F-5749-F14F-6778-25A9D5036AC6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.163 0.163 0.163 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.14764 0.14764 0.14764 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.059319999 0.059319999 0.059319999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.035 0.035 0.035 ;
createNode aiStandardSurface -n "TradeGlassCrownGlass";
	rename -uid "156A500B-8447-68C7-5FCD-3993859288CA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 24 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.24 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5130000114440918;
	setAttr ".specular_anisotropy" 0.15999999642372131;
	setAttr ".transmission" 0.98000001907348633;
	setAttr ".transmission_depth" 0.24;
	setAttr ".coat_roughness" 0.040320001542568207;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Potash lime sand with a slight iron cast\", \"family\": \"Glassworks and optics\", \"finish\": \"Fire polished sweep\", \"heightCm\": 24.0, \"key\": \"GlassCrownGlass\", \"metalness\": 0.0, \"method\": \"spin\", \"name\": \"Crown glass\", \"palette\": [\"618987\", \"a5c3bd\", \"e0efed\"], \"reliefCm\": 0.047, \"roughMax\": 0.163, \"roughMin\": 0.035, \"source\": \"Crown glass\", \"specularAnisotropy\": 0.16, \"specularIOR\": 1.513, \"structure\": \"Open spun gather away from pontil\", \"subsurface\": 0.0, \"thicknessCm\": 0.24, \"tools\": [\"boss1\", \"ring3\", \"cord8x2\", \"file147@11~.002\", \"blow246\"], \"transmission\": 0.98, \"widthCm\": 24.0}";
createNode bump2d -n "TradeGlassCrownGlassStrike";
	rename -uid "E438F640-A947-4C2F-C29A-55ACC5044582";
	setAttr ".bd" 0.046999998390674591;
createNode shadingEngine -n "TradeGlassCrownGlassSG";
	rename -uid "4B809860-9F47-F523-F161-F5965066B332";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "ADE61F44-CF4B-8346-37AD-E68473F2F7A8";
createNode polyCube -n "polyCube1";
	rename -uid "FAC59E48-1544-C276-0352-65B6B3ED45CE";
	setAttr ".w" 24;
	setAttr ".h" 0.24;
	setAttr ".d" 24;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassCrownGlassReading";
	rename -uid "874B071B-C842-57AE-ED79-5D93BCC5599E";
	setAttr ".i1" -type "float3" 0.46987155 0.11306251 1 ;
createNode ramp -n "TradeGlassCylinderSheetGlassBody";
	rename -uid "EDA34C2B-7A4C-11D7-749D-6DAEDDBB84A9";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassCylinderSheetGlassBodyLayout";
	rename -uid "52FFEC5A-6542-62D7-087A-45BAF1803980";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.061999999 0.045260001 ;
createNode fractal -n "TradeGlassCylinderSheetGlassProcess";
	rename -uid "F8EF745D-7942-6BA8-719B-118C5690F683";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassCylinderSheetGlassProcessChart";
	rename -uid "C31574A3-074C-B879-45C9-E894722A5C29";
	setAttr ".re" -type "float2" 13 2 ;
createNode ramp -n "TradeGlassCylinderSheetGlassProcessGauge";
	rename -uid "8D529264-FE41-4AA1-EF83-A1BB175F8A42";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassCylinderSheetGlassInclusion";
	rename -uid "9F9995DB-8545-64A5-71BB-A7B467D79106";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassCylinderSheetGlassInclusionChart";
	rename -uid "C6B2B506-1748-6958-F5A7-7F8D3E60D00B";
	setAttr ".re" -type "float2" 19 6 ;
createNode ramp -n "TradeGlassCylinderSheetGlassInclusionGauge";
	rename -uid "109BA33A-0248-D235-74C3-A294E3026DEA";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassCylinderSheetGlassGrain";
	rename -uid "D790A506-7443-A62E-9007-AF9E57E1CE6C";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[5].ep" 0.62999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.69999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode place2dTexture -n "TradeGlassCylinderSheetGlassGrainLayout";
	rename -uid "B5C2BAA1-D948-E845-2B09-95A214F5831B";
	setAttr ".re" -type "float2" 172 1 ;
	setAttr ".n" -type "float2" 0.0040000002 0.0029200001 ;
createNode fractal -n "TradeGlassCylinderSheetGlassEdge";
	rename -uid "9E6683C1-FF4A-89BA-B79D-FBA331ABB3C1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassCylinderSheetGlassEdgeChart";
	rename -uid "9B9781EA-DC48-8B07-4FE6-7F8979169091";
	setAttr ".re" -type "float2" 310 114 ;
createNode ramp -n "TradeGlassCylinderSheetGlassEdgeGauge";
	rename -uid "EBA6A334-974B-7767-D9AE-BBA3FB99E409";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode plusMinusAverage -n "TradeGlassCylinderSheetGlassDraw";
	rename -uid "392B236E-1246-E1B4-0934-958E8BCBD7A8";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassCylinderSheetGlassDraw0";
	rename -uid "CB792109-B849-6B61-97F7-12B47769212A";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeGlassCylinderSheetGlassDraw1";
	rename -uid "323ABC76-274B-7090-FB05-E8AA73CAB4E4";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeGlassCylinderSheetGlassRoller";
	rename -uid "FA0D9BA1-2D40-47CC-4125-69AFD63D5C81";
createNode plusMinusAverage -n "TradeGlassCylinderSheetGlassRibbon";
	rename -uid "F15881CC-0D43-7F72-E0D7-1CADFB99B530";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCylinderSheetGlassRibbon0";
	rename -uid "F311BED7-8345-0553-1260-9BBBDD7AC50F";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeGlassCylinderSheetGlassRibbon1";
	rename -uid "EDEEA064-9044-70F9-675A-919E5F4E7BBF";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeGlassCylinderSheetGlassRibbon2";
	rename -uid "00EE059F-0C4A-0386-4D57-1AB6054D7F58";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeGlassCylinderSheetGlassContact";
	rename -uid "0D73B466-EF46-C097-A5A1-A3A132D2F39C";
createNode plusMinusAverage -n "TradeGlassCylinderSheetGlassBearing";
	rename -uid "00DE6B13-1640-C23F-49F2-5AAF2062D696";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCylinderSheetGlassBearing0";
	rename -uid "81F5284E-474C-54D1-3993-1EA775B0C498";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassCylinderSheetGlassBearing1";
	rename -uid "3035964F-254F-346C-3652-71A065CAC319";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassCylinderSheetGlassBearing2";
	rename -uid "0CD486D5-CF43-0AB0-ABD3-98A26ED16041";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassCylinderSheetGlassBearing3";
	rename -uid "4B5FF433-9841-F517-0FDA-58BD34F996A3";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassCylinderSheetGlassProfile";
	rename -uid "FB20DA6F-414B-2CAC-AEC3-399B22DCAF23";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCylinderSheetGlassProfile0";
	rename -uid "E05446E1-3445-F9FA-7D8E-F1B25C31CE49";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassCylinderSheetGlassProfile1";
	rename -uid "20002D3B-7A4C-D4DA-A702-2BA3EFB1A373";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassCylinderSheetGlassProfile2";
	rename -uid "B7770060-0944-EE81-46B5-0BBA7F91F2FC";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassCylinderSheetGlassBodyColour";
	rename -uid "E40F189E-8E44-DA0C-1D19-579CAF433DF3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCylinderSheetGlassBodyColour0";
	rename -uid "E749B8A0-4D4B-5209-E641-FA8096663BD6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassCylinderSheetGlassBodyColour1";
	rename -uid "A17FBFDE-3C42-7CDC-BBF9-D3BFBCAB5C3C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassCylinderSheetGlassBodyColour2";
	rename -uid "77DB81EB-4E4B-FB6D-3076-668971D4B893";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassCylinderSheetGlassBodyColour3";
	rename -uid "BA9C0B9C-FD49-F181-1604-B6A2C8E26E29";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassCylinderSheetGlassPigment";
	rename -uid "3D786202-5747-233A-6152-8B9996407B5A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13563333 0.30498731 0.28744084 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38132602 0.57758045 0.52711511 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.68668532 0.86315721 0.8307699 ;
createNode ramp -n "TradeGlassCylinderSheetGlassScatter";
	rename -uid "98DF2AC0-9A47-2300-B165-93BCC9342138";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.19599999 0.19599999 0.19599999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.17764001 0.17764001 0.17764001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.072070003 0.072070003 0.072070003 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.043000001 0.043000001 0.043000001 ;
createNode aiStandardSurface -n "TradeGlassCylinderSheetGlass";
	rename -uid "02824C84-F742-DAAC-A3D1-AABF684F56F2";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 26 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.31 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.36000001430511475;
	setAttr ".transmission" 0.9649999737739563;
	setAttr ".transmission_depth" 0.31;
	setAttr ".coat_roughness" 0.04893999919295311;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Soda lime batch with faint green cord\", \"family\": \"Glassworks and optics\", \"finish\": \"Lengthwise blown striae\", \"heightCm\": 26.0, \"key\": \"GlassCylinderSheetGlass\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Cylinder sheet glass\", \"palette\": [\"679692\", \"a6c8c0\", \"d8efeb\"], \"reliefCm\": 0.026, \"roughMax\": 0.196, \"roughMin\": 0.043, \"source\": \"Cylinder sheet glass\", \"specularAnisotropy\": 0.36, \"specularIOR\": 1.518, \"structure\": \"Slit cylinder opened on a flattening stone\", \"subsurface\": 0.0, \"thicknessCm\": 0.31, \"tools\": [\"fly3~.062\", \"cord13x2\", \"blow19x6\", \"slot172~.004\", \"pore310x114\"], \"transmission\": 0.965, \"widthCm\": 17.0}";
createNode bump2d -n "TradeGlassCylinderSheetGlassStrike";
	rename -uid "6D588AEB-A040-A1C1-D96B-D5945A30FD6A";
	setAttr ".bd" 0.026000000536441803;
createNode shadingEngine -n "TradeGlassCylinderSheetGlassSG";
	rename -uid "741011D3-1C4F-D5E6-70BE-3DB71B8D3121";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "8E8ED696-2D4E-40D6-DB47-049036CE1FFF";
createNode polyCube -n "polyCube2";
	rename -uid "0C1B63A5-D24E-61CC-1911-2289E33894C9";
	setAttr ".w" 17;
	setAttr ".h" 0.31;
	setAttr ".d" 26;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassCylinderSheetGlassReading";
	rename -uid "4DAF4BB0-4142-459B-56B4-E7A23C99C095";
	setAttr ".i1" -type "float3" 0.58061707 0.10650234 1 ;
createNode fractal -n "TradeGlassPolishedPlateGlassBody";
	rename -uid "982854B4-804D-5113-82A5-74B0B7EB8F2D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPolishedPlateGlassBodyChart";
	rename -uid "94D304B2-6B4B-3EB6-BED0-1881D1C98982";
createNode ramp -n "TradeGlassPolishedPlateGlassBodyGauge";
	rename -uid "1B665088-9945-FC0E-E836-84BD5EDCE5A9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode ramp -n "TradeGlassPolishedPlateGlassProcess";
	rename -uid "7C457BF2-FB44-3621-FFEE-6B9EBBB0F6DD";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassPolishedPlateGlassProcessLayout";
	rename -uid "4FE66B96-0C42-BA9D-F26B-68B432782C60";
	setAttr ".re" -type "float2" 2 3 ;
createNode fractal -n "TradeGlassPolishedPlateGlassInclusion";
	rename -uid "0788569B-AD4B-1E2C-155A-0A86A225FA38";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPolishedPlateGlassInclusionChart";
	rename -uid "EA2B8EAA-AE49-1AAB-EFF9-F9A1B641C191";
	setAttr ".re" -type "float2" 27 27 ;
createNode ramp -n "TradeGlassPolishedPlateGlassInclusionGauge";
	rename -uid "1E14E071-6D4C-D29F-A24B-22BFD5915F5E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode ramp -n "TradeGlassPolishedPlateGlassGrain";
	rename -uid "A0D2EE26-1A4A-C0BD-7C59-AB82BB4DC106";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassPolishedPlateGlassGrainLayout";
	rename -uid "E5FBB5DF-C24C-5BFF-751A-8B821A11C7E0";
	setAttr ".re" -type "float2" 282 1 ;
	setAttr ".r" -19;
createNode fractal -n "TradeGlassPolishedPlateGlassEdge";
	rename -uid "99747E4D-9947-ADA9-C4C8-8989C11AFB98";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPolishedPlateGlassEdgeChart";
	rename -uid "70DBD325-DD4B-20E1-11BC-5A8E35C94C41";
	setAttr ".re" -type "float2" 421 421 ;
createNode ramp -n "TradeGlassPolishedPlateGlassEdgeGauge";
	rename -uid "1F304AF2-E349-2B20-BCDF-55BB62044BDA";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassPolishedPlateGlassPolisher";
	rename -uid "C5EA2635-4E4E-DFC2-2CA4-E19E8D5802F6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode plusMinusAverage -n "TradeGlassPolishedPlateGlassFacet";
	rename -uid "43D54430-C745-E1E8-B720-7A8A9293381B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPolishedPlateGlassFacet0";
	rename -uid "61E37493-F444-F900-F7B0-EA9090D7B488";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeGlassPolishedPlateGlassFacet1";
	rename -uid "F407156F-8440-9D25-9CBA-4CA680E886DA";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassPolishedPlateGlassFacet2";
	rename -uid "B9330BB8-4949-33F5-D8C6-F499101C190B";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeGlassPolishedPlateGlassGleam";
	rename -uid "9A7147ED-BB41-5064-2F31-0FB10919F1D2";
createNode blendColors -n "TradeGlassPolishedPlateGlassContact";
	rename -uid "911CCCB1-6F4C-A181-E9EF-ECA617D6F59E";
createNode plusMinusAverage -n "TradeGlassPolishedPlateGlassBearing";
	rename -uid "73648240-A44E-9F75-3253-26B2859FBD51";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPolishedPlateGlassBearing0";
	rename -uid "8E4BB834-CE46-EBD3-43A6-5D980373B91E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassPolishedPlateGlassBearing1";
	rename -uid "42ECDC25-E744-A42A-8523-81B6EA393FC1";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassPolishedPlateGlassBearing2";
	rename -uid "7940FAEA-EE43-FA3E-3F59-27972EC2923B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassPolishedPlateGlassBearing3";
	rename -uid "CFE098D5-5F4E-DB02-C8A9-6FADC10F73CC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassPolishedPlateGlassProfile";
	rename -uid "C485B3BF-CA49-6B1C-33E9-3480BBAAE974";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPolishedPlateGlassProfile0";
	rename -uid "63595B30-384A-3BB2-FC10-75A274713C62";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassPolishedPlateGlassProfile1";
	rename -uid "24065BE4-F24C-2AE9-A7C8-688646EC7DD8";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassPolishedPlateGlassProfile2";
	rename -uid "AD93BA84-4743-6F68-0AA0-C9BBF0E57220";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassPolishedPlateGlassBodyColour";
	rename -uid "E9255B8D-4645-0418-7200-85BCE753D107";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPolishedPlateGlassBodyColour0";
	rename -uid "C5B913AA-6440-8080-DBB5-71B9BC6030C6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassPolishedPlateGlassBodyColour1";
	rename -uid "DDFC3845-EB45-7EB2-D426-C4B69C8865E6";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassPolishedPlateGlassBodyColour2";
	rename -uid "0DDB95E2-1E4C-2526-9995-FFAF939A6522";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassPolishedPlateGlassBodyColour3";
	rename -uid "3B98AD88-3544-DD3D-6365-BFACFEA30AE9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassPolishedPlateGlassPigment";
	rename -uid "80399F8E-334D-EE07-659B-06AF3C8F42A7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.33245152 0.39675522 0.42869049 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.57758045 0.68668532 0.68668532 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81484658 0.92158186 0.89626938 ;
createNode ramp -n "TradeGlassPolishedPlateGlassScatter";
	rename -uid "77A64592-4344-03EF-31EC-6F99F35D1575";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.086999997 0.086999997 0.086999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.078720003 0.078720003 0.078720003 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.03111 0.03111 0.03111 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
createNode aiStandardSurface -n "TradeGlassPolishedPlateGlass";
	rename -uid "CE90D08A-5C44-C684-66DC-E68B58CA1433";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.76 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.079999998211860657;
	setAttr ".transmission" 0.99299997091293335;
	setAttr ".transmission_depth" 0.76;
	setAttr ".coat" 0.05000000074505806;
	setAttr ".coat_roughness" 0.021180000156164169;
	setAttr ".maker" -type "string" "{\"coat\": 0.05, \"composition\": \"Cast and ground plate\", \"family\": \"Glassworks and optics\", \"finish\": \"Rouged polishing sweeps\", \"heightCm\": 16.0, \"key\": \"GlassPolishedPlateGlass\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Polished plate glass\", \"palette\": [\"9ca9af\", \"c8d8d8\", \"e9f6f3\"], \"reliefCm\": 0.0022, \"roughMax\": 0.087, \"roughMin\": 0.018, \"source\": \"Polished plate glass\", \"specularAnisotropy\": 0.08, \"specularIOR\": 1.52, \"structure\": \"Twin faces levelled by abrasion\", \"subsurface\": 0.0, \"thicknessCm\": 0.76, \"tools\": [\"swell1\", \"ring2x3\", \"dust27\", \"file282@-19\", \"frost421\"], \"transmission\": 0.993, \"widthCm\": 16.0}";
createNode bump2d -n "TradeGlassPolishedPlateGlassStrike";
	rename -uid "F7FC3165-F34A-56DD-1FD4-D4AC9AE3E3CD";
	setAttr ".bd" 0.002199999988079071;
createNode shadingEngine -n "TradeGlassPolishedPlateGlassSG";
	rename -uid "7122EB60-154D-A8A4-11B8-01A38AD0BB2F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "74F48EE9-7844-EAF5-8AFA-59985C388F08";
createNode polyCube -n "polyCube3";
	rename -uid "B99C0434-A146-9253-3366-BBB146EBC151";
	setAttr ".w" 16;
	setAttr ".h" 0.76;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassPolishedPlateGlassReading";
	rename -uid "BBA27C0E-E24C-CCE8-7D65-5186EF55FF14";
	setAttr ".i1" -type "float3" 0.47080252 0.061726857 1 ;
createNode ramp -n "TradeGlassRolledGlassBody";
	rename -uid "223482B9-EA4B-FC3C-4B1F-4585FE0B5E12";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassRolledGlassBodyLayout";
	rename -uid "1D52811B-644F-CCEC-C2E0-E183C815EADF";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".n" -type "float2" 0.017999999 0.01314 ;
createNode fractal -n "TradeGlassRolledGlassProcess";
	rename -uid "2A15F90F-C24E-4ABA-F7E6-C9969DFB8C8C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassRolledGlassProcessChart";
	rename -uid "8ADFC91A-A04F-0C10-E9FA-A883898D79E2";
	setAttr ".re" -type "float2" 5 18 ;
createNode ramp -n "TradeGlassRolledGlassProcessGauge";
	rename -uid "57880399-1B40-A942-C873-C8869608FABD";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassRolledGlassInclusion";
	rename -uid "4B4253D9-DC47-A5D6-55A9-46983A4B6B32";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassRolledGlassInclusionChart";
	rename -uid "CBE4C399-4144-FC25-4C0F-B494BA026EFE";
	setAttr ".re" -type "float2" 32 24 ;
createNode ramp -n "TradeGlassRolledGlassInclusionGauge";
	rename -uid "1CC2CCD9-B246-3126-7107-6A86F3ADAB0F";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode ramp -n "TradeGlassRolledGlassGrain";
	rename -uid "60DBDC97-CF40-77FE-0B07-E9B4C2F20039";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassRolledGlassGrainLayout";
	rename -uid "2F842C22-5E47-39BA-B0CF-E380982106BA";
	setAttr ".re" -type "float2" 92 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0040000002 0.0029200001 ;
createNode fractal -n "TradeGlassRolledGlassEdge";
	rename -uid "92D3DC10-D945-52A2-CF2B-BBA64C2B1F5F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassRolledGlassEdgeChart";
	rename -uid "5183F550-A741-7E2C-27D6-0BBC496E136F";
	setAttr ".re" -type "float2" 165 165 ;
createNode ramp -n "TradeGlassRolledGlassEdgeGauge";
	rename -uid "63E80F43-6143-D2F3-8876-CEB81B7A5685";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.18999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.40000000596046448;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.28 0.28 0.28 ;
createNode plusMinusAverage -n "TradeGlassRolledGlassDraw";
	rename -uid "442123B9-7249-8EA0-6B49-329D308BB65C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassRolledGlassDraw0";
	rename -uid "B88E8B1A-3043-C83E-F02E-AD9B32706F63";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeGlassRolledGlassDraw1";
	rename -uid "A23D7E3A-E34B-D606-3910-12BA8B830B9E";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeGlassRolledGlassRoller";
	rename -uid "03EE5F0E-7841-0EE4-E0B2-9191139CD0C8";
createNode plusMinusAverage -n "TradeGlassRolledGlassRibbon";
	rename -uid "1A64A493-794F-8919-53FC-0F94A09D7AB2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRolledGlassRibbon0";
	rename -uid "9697257E-6A40-71BE-53EA-E7AB8DBCBFDC";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeGlassRolledGlassRibbon1";
	rename -uid "C93566BC-5448-E1F8-79D5-8B906728A168";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeGlassRolledGlassRibbon2";
	rename -uid "0881EDAE-4945-1F90-359C-7B9F3437A790";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeGlassRolledGlassContact";
	rename -uid "5AE7046C-DB43-438A-3055-B58954FD9A65";
createNode plusMinusAverage -n "TradeGlassRolledGlassBearing";
	rename -uid "49F342DD-044F-9FED-39F4-B8BA49BCFD09";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRolledGlassBearing0";
	rename -uid "AD2CE2D9-1543-FF88-F3E4-8BABCF10B05E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassRolledGlassBearing1";
	rename -uid "625FA349-A342-6812-0930-5CB66298D6A3";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassRolledGlassBearing2";
	rename -uid "DBF796F2-1E43-C5F2-3C83-FA89C57C336A";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassRolledGlassBearing3";
	rename -uid "7F389528-BF4F-0D85-EA58-BFA62C263918";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassRolledGlassProfile";
	rename -uid "78279797-3440-50BB-8B04-7BBD97146F57";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRolledGlassProfile0";
	rename -uid "9A43F87D-7D47-EC27-2A35-168739AD92FE";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassRolledGlassProfile1";
	rename -uid "9C7F0912-D047-8201-965C-7098EC29FEA6";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassRolledGlassProfile2";
	rename -uid "A60828D6-F94C-6BA9-B99C-4995EAED0777";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassRolledGlassBodyColour";
	rename -uid "E4E4A611-D14D-E300-CBED-B5AE1B92A184";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRolledGlassBodyColour0";
	rename -uid "6AD2BA7E-2148-230C-A80F-46B11C04A1EA";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassRolledGlassBodyColour1";
	rename -uid "3EC318F2-764E-B58A-083F-58808D61B0E4";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassRolledGlassBodyColour2";
	rename -uid "4953ED48-ED4A-2207-0D30-35A3A25B01AD";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassRolledGlassBodyColour3";
	rename -uid "77AB9F46-6A45-4552-4179-0C90469BD09A";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassRolledGlassPigment";
	rename -uid "8E90C76B-AC4E-31C1-144C-F6B5958D209D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13843161 0.2195262 0.26225066 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.30498731 0.45641103 0.47932017 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.7529422 0.838799 0.77582222 ;
createNode ramp -n "TradeGlassRolledGlassScatter";
	rename -uid "3498E607-574C-60E0-46B7-02863A2D4E19";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.26672 0.26672 0.26672 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13286 0.13286 0.13286 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.096000001 0.096000001 0.096000001 ;
createNode aiStandardSurface -n "TradeGlassRolledGlass";
	rename -uid "05388E5D-F74D-2A8B-6682-63B3DF93467D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.46 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.51999998092651367;
	setAttr ".transmission" 0.9100000262260437;
	setAttr ".transmission_depth" 0.46;
	setAttr ".coat_roughness" 0.088600002229213715;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Cast soda lime slab\", \"family\": \"Glassworks and optics\", \"finish\": \"Tool side dull\", \"heightCm\": 19.0, \"key\": \"GlassRolledGlass\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Rolled glass\", \"palette\": [\"68818c\", \"96b4b8\", \"e1ece4\"], \"reliefCm\": 0.049, \"roughMax\": 0.29, \"roughMin\": 0.096, \"source\": \"Rolled glass\", \"specularAnisotropy\": 0.52, \"specularIOR\": 1.51, \"structure\": \"Shallow parallel roller lands\", \"subsurface\": 0.0, \"thicknessCm\": 0.46, \"tools\": [\"roll6~.018\", \"swell5x18\", \"pore32x24\", \"roll92@90~.004\", \"scale165\"], \"transmission\": 0.91, \"widthCm\": 15.0}";
createNode bump2d -n "TradeGlassRolledGlassStrike";
	rename -uid "82E9B0C7-9244-BF7E-D13D-6A9CA7A38449";
	setAttr ".bd" 0.048999998718500137;
createNode shadingEngine -n "TradeGlassRolledGlassSG";
	rename -uid "24B1ADC1-0D4E-242D-60F4-A3BC8781C40F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "76DE4815-B440-2D9A-3346-31BCF8071AE0";
createNode polyCube -n "polyCube4";
	rename -uid "041CB57E-EC41-DA55-49CB-1486C864E98B";
	setAttr ".w" 15;
	setAttr ".h" 0.46;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassRolledGlassReading";
	rename -uid "B9425D86-A842-96FA-1125-8BAD07162238";
	setAttr ".i1" -type "float3" 0.48733604 0.19328387 1 ;
createNode ramp -n "TradeGlassBullseyePaneBody";
	rename -uid "B0F6D855-1B46-42D5-DD9D-7289BD2D0F63";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[6].ep" 0.8399999737739563;
	setAttr ".cel[6].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.38 0.38 0.38 ;
createNode place2dTexture -n "TradeGlassBullseyePaneBodyLayout";
	rename -uid "4B2F2C5F-5948-5005-A57A-8997D829666C";
createNode ramp -n "TradeGlassBullseyePaneProcess";
	rename -uid "D96586E5-5B4D-0D39-6262-00B2D7906F76";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[5].ep" 0.6600000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[6].ep" 0.76999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode place2dTexture -n "TradeGlassBullseyePaneProcessLayout";
	rename -uid "2B8F4BAF-B547-F55A-A0E4-078F3C7CE547";
	setAttr ".n" -type "float2" 0.014 0.01022 ;
createNode fractal -n "TradeGlassBullseyePaneInclusion";
	rename -uid "8F96E583-BD46-6F96-13D8-65B1C401F61E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassBullseyePaneInclusionChart";
	rename -uid "99F1FA27-8D41-E5CC-60D9-B480F265B272";
	setAttr ".re" -type "float2" 9 9 ;
createNode ramp -n "TradeGlassBullseyePaneInclusionGauge";
	rename -uid "AEAD3D14-9740-EBB3-C14B-9AA966D48069";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassBullseyePaneGrain";
	rename -uid "2264CEF6-A942-FAF5-6F0E-D79CE7A21D22";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassBullseyePaneGrainLayout";
	rename -uid "5F9ACB91-F344-0448-68F8-0BBFF42F6EE2";
	setAttr ".re" -type "float2" 87 92 ;
createNode fractal -n "TradeGlassBullseyePaneEdge";
	rename -uid "3477D86A-284B-C4B7-EC6A-56A68ED456A0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassBullseyePaneEdgeChart";
	rename -uid "71FAD330-F944-775D-AB05-64AC9A968653";
	setAttr ".re" -type "float2" 175 132 ;
createNode ramp -n "TradeGlassBullseyePaneEdgeGauge";
	rename -uid "493470C7-A04A-3687-5691-46830777D8F4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode blendColors -n "TradeGlassBullseyePaneCords";
	rename -uid "E62C590A-5241-0786-E153-D18C99BE5FA9";
createNode plusMinusAverage -n "TradeGlassBullseyePaneSweep";
	rename -uid "4A811C62-7340-B886-649A-E7883E768028";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassBullseyePaneSweep0";
	rename -uid "12248A16-9041-7BF3-3503-4F89C0BA3474";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeGlassBullseyePaneSweep1";
	rename -uid "675A0D30-3249-71B2-D35B-178DAE908D9E";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeGlassBullseyePaneSweep2";
	rename -uid "B1A591B4-3C48-D5A0-9EB3-899667C95583";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeGlassBullseyePaneGather";
	rename -uid "0D6907A3-234F-6893-90AA-0DBCA9E069E0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassBullseyePaneGather0";
	rename -uid "6F07F888-D541-3263-38C6-5A8580BBA9AE";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeGlassBullseyePaneGather1";
	rename -uid "CA2E1EA1-C346-8B9C-12F4-F8A8BAED57CE";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeGlassBullseyePaneGather2";
	rename -uid "D16845A7-0E40-420E-180F-6EB5E8F88513";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeGlassBullseyePaneContact";
	rename -uid "AD393FFD-AA41-B912-49B0-DD97C6CBFE23";
createNode plusMinusAverage -n "TradeGlassBullseyePaneBearing";
	rename -uid "BA4E0BFA-8841-0B7E-87C3-879F5E225F30";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassBullseyePaneBearing0";
	rename -uid "2787E5E9-9F46-D74F-2183-61AB57080F03";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassBullseyePaneBearing1";
	rename -uid "DD27C0FE-854C-869E-2E18-4582E396E670";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassBullseyePaneBearing2";
	rename -uid "F93A5168-6E40-CEE3-C2CB-2D981918073F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassBullseyePaneBearing3";
	rename -uid "C97B5402-0244-7146-FA35-3FA41EB82F0A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassBullseyePaneProfile";
	rename -uid "300914FA-524D-558E-9DF5-5482AB24DE74";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassBullseyePaneProfile0";
	rename -uid "FE047D27-3D48-C2A4-C27C-B48C41BE003A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassBullseyePaneProfile1";
	rename -uid "CF95BF57-F245-896F-A316-83B3C98EF508";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassBullseyePaneProfile2";
	rename -uid "CF695AEF-2D4C-8E68-FC5E-CB97EA434B9A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassBullseyePaneBodyColour";
	rename -uid "EDAE6624-9D45-762C-4176-27B66F7C4793";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassBullseyePaneBodyColour0";
	rename -uid "67E7D9B9-AC4F-0575-D5C0-3481BDEA224E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassBullseyePaneBodyColour1";
	rename -uid "8947B483-5746-4172-DF89-0FA00875C5E2";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassBullseyePaneBodyColour2";
	rename -uid "4F54D40B-B54A-2811-B6E5-47B40D987F87";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassBullseyePaneBodyColour3";
	rename -uid "04FE2761-0C4F-A27C-E10D-BF8082E3B146";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassBullseyePanePigment";
	rename -uid "85FC0F27-0244-CFB5-1B3F-E5BB7D60FAA0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.05780543 0.14126329 0.14126329 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.29613826 0.45078579 0.3662526 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.68668532 0.81484658 0.64447969 ;
createNode ramp -n "TradeGlassBullseyePaneScatter";
	rename -uid "0222917F-564B-A6D8-2F83-E183472B2288";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.1908 0.1908 0.1908 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.080399998 0.080399998 0.080399998 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode aiStandardSurface -n "TradeGlassBullseyePane";
	rename -uid "BADF238D-D044-94FB-DFB3-CBBA9481D139";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.59 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5119999647140503;
	setAttr ".specular_anisotropy" 0.090000003576278687;
	setAttr ".transmission" 0.93000000715255737;
	setAttr ".transmission_depth" 0.59;
	setAttr ".coat_roughness" 0.054400000721216202;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Thick greenish crown centre\", \"family\": \"Glassworks and optics\", \"finish\": \"Uneven broken collar\", \"heightCm\": 19.0, \"key\": \"GlassBullseyePane\", \"metalness\": 0.0, \"method\": \"spin\", \"name\": \"Bullseye pane\", \"palette\": [\"446969\", \"94b3a3\", \"d8e9d2\"], \"reliefCm\": 0.38, \"roughMax\": 0.21, \"roughMin\": 0.05, \"source\": \"Bullseye pane\", \"specularAnisotropy\": 0.09, \"specularIOR\": 1.512, \"structure\": \"Raised pontil and spun circular distortion\", \"subsurface\": 0.0, \"thicknessCm\": 0.59, \"tools\": [\"boss1\", \"eye1x1~.014\", \"blow9\", \"ring87x92\", \"cord175x132\"], \"transmission\": 0.93, \"widthCm\": 19.0}";
createNode bump2d -n "TradeGlassBullseyePaneStrike";
	rename -uid "247ACA0D-F348-3307-4A77-AFBA03E3DD30";
	setAttr ".bd" 0.37999999523162842;
createNode shadingEngine -n "TradeGlassBullseyePaneSG";
	rename -uid "7B19E0D7-6744-A3C1-F5BA-65AB2CA785FA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "32A29045-9B40-501D-9952-979B44935018";
createNode polyCube -n "polyCube5";
	rename -uid "BBCAB86E-214B-C866-BD37-7183EA21AB3A";
	setAttr ".w" 19;
	setAttr ".h" 0.59;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassBullseyePaneReading";
	rename -uid "3A39C16B-924F-BA64-990C-978F1A3CBC71";
	setAttr ".i1" -type "float3" 0.45193332 0.14676623 1 ;
createNode ramp -n "TradeGlassPrismPavementLightBody";
	rename -uid "C4BF197B-A745-8AD1-7AEB-478C550291E7";
	setAttr ".t" 1;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassPrismPavementLightBodyLayout";
	rename -uid "98569FC0-874A-CE50-0D04-1D950F88AF92";
	setAttr ".re" -type "float2" 5 1 ;
createNode ramp -n "TradeGlassPrismPavementLightProcess";
	rename -uid "65FA160E-C841-CFD3-7193-D89F47FDD126";
	setAttr ".t" 1;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassPrismPavementLightProcessLayout";
	rename -uid "A18323F7-D74F-B6C8-0622-67B0F49CCA0D";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeGlassPrismPavementLightInclusion";
	rename -uid "1884B52E-A145-5F47-DF69-38A202D4A226";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPrismPavementLightInclusionChart";
	rename -uid "4EDD0EF0-0741-DDBE-AF2A-D693B7C9E80C";
	setAttr ".re" -type "float2" 11 11 ;
createNode ramp -n "TradeGlassPrismPavementLightInclusionGauge";
	rename -uid "7D523B59-2842-7B43-5320-B0AA8D6D9D7F";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassPrismPavementLightGrain";
	rename -uid "53BA6E61-C046-5BAC-F3B0-4B803BC28B74";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassPrismPavementLightGrainLayout";
	rename -uid "95E6EEDB-9B46-2ADE-AA83-C28F2E369F59";
	setAttr ".re" -type "float2" 171 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeGlassPrismPavementLightEdge";
	rename -uid "C7C67C4D-7A42-FF0A-9916-06851FAA7F2B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPrismPavementLightEdgeChart";
	rename -uid "04E47942-B345-A33C-CAB3-C9B7826A3C61";
	setAttr ".re" -type "float2" 257 257 ;
createNode ramp -n "TradeGlassPrismPavementLightEdgeGauge";
	rename -uid "ABE3FD73-9846-3EFF-C1CC-71922F26BD39";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode ramp -n "TradeGlassPrismPavementLightPress";
	rename -uid "C54C7CB1-5442-F9D7-2FA1-D4BEEFF6D332";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "TradeGlassPrismPavementLightImpression";
	rename -uid "AF86C77B-184D-2E55-CFC5-21837E13BF94";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPrismPavementLightImpression0";
	rename -uid "11C6621E-1E4B-91C6-4A3E-CFB76CD0EEDC";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeGlassPrismPavementLightImpression1";
	rename -uid "5A61E4F5-8141-F0FE-6D53-E493A784CB52";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeGlassPrismPavementLightImpression2";
	rename -uid "9C9124FC-8A4A-27D6-2B4A-06BE6B269A60";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeGlassPrismPavementLightVent";
	rename -uid "7B21B3C7-E84E-A807-D5E3-66B5B38A8F8F";
createNode blendColors -n "TradeGlassPrismPavementLightContact";
	rename -uid "8829C7ED-A141-E949-5B09-C88F4841ABD1";
createNode plusMinusAverage -n "TradeGlassPrismPavementLightBearing";
	rename -uid "B7C5F3D0-C141-42D5-5DD0-DF8D5B500B2E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPrismPavementLightBearing0";
	rename -uid "B92EC1C5-9140-49B5-1E19-EBAAFEE49F44";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassPrismPavementLightBearing1";
	rename -uid "CC79A8A2-5B42-FF0B-666A-72A7F73AF416";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassPrismPavementLightBearing2";
	rename -uid "9CBDB1A7-EE43-87F0-D6D2-2984A4FA68D3";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassPrismPavementLightBearing3";
	rename -uid "95889949-1E41-1D67-8B1D-F1BF96FB2C0A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassPrismPavementLightProfile";
	rename -uid "EB38F683-6D44-75F7-6CE3-518164652739";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPrismPavementLightProfile0";
	rename -uid "144C89D3-3142-D314-DD55-5B9A80EEA534";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassPrismPavementLightProfile1";
	rename -uid "2ADFA102-C44D-5868-3C33-F1AFBEB72804";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassPrismPavementLightProfile2";
	rename -uid "B9BD23CA-DA44-1599-CFE7-02AC58A3F957";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassPrismPavementLightBodyColour";
	rename -uid "E764BDD3-E44A-F251-14CC-AAA478AB6290";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPrismPavementLightBodyColour0";
	rename -uid "813C180B-5249-868B-47FF-9EB302CF30C6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassPrismPavementLightBodyColour1";
	rename -uid "1909CF4A-E448-C824-A930-B88E537CADD7";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassPrismPavementLightBodyColour2";
	rename -uid "2826787B-4646-851A-277B-32A97857235B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassPrismPavementLightBodyColour3";
	rename -uid "A091E1B2-D443-8678-2350-6B8F254DD76A";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassPrismPavementLightPigment";
	rename -uid "A85893E5-8046-0D21-9BC1-FE99B6F8617E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.086500458 0.23455058 0.22322796 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.27467731 0.49693298 0.43965718 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.81484658 0.73791039 ;
createNode ramp -n "TradeGlassPrismPavementLightScatter";
	rename -uid "E1606AE0-FA47-649D-EA79-6B9D82B43754";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.1902 0.1902 0.1902 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.076350003 0.076350003 0.076350003 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode aiStandardSurface -n "TradeGlassPrismPavementLight";
	rename -uid "314235B7-4949-E909-F6B8-90A850387AB8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.4 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5219999551773071;
	setAttr ".specular_anisotropy" 0.34999999403953552;
	setAttr ".transmission" 0.94199997186660767;
	setAttr ".transmission_depth" 2.4;
	setAttr ".coat_roughness" 0.051899999380111694;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Pale iron glass cast in sections\", \"family\": \"Glassworks and optics\", \"finish\": \"Polished daylight face\", \"heightCm\": 13.0, \"key\": \"GlassPrismPavementLight\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Prism pavement light\", \"palette\": [\"538582\", \"8fbbb1\", \"d9e9df\"], \"reliefCm\": 1.02, \"roughMax\": 0.21, \"roughMin\": 0.045, \"source\": \"Prism pavement light\", \"specularAnisotropy\": 0.35, \"specularIOR\": 1.522, \"structure\": \"Steep refracting saw teeth across a pressed slab\", \"subsurface\": 0.0, \"thicknessCm\": 2.4, \"tools\": [\"tooth5\", \"step4@90\", \"blow11\", \"file171@90\", \"dust257\"], \"transmission\": 0.942, \"widthCm\": 13.0}";
createNode bump2d -n "TradeGlassPrismPavementLightStrike";
	rename -uid "44EA7FC9-E64A-D87D-159D-39884E116EAC";
	setAttr ".bd" 1.0199999809265137;
createNode shadingEngine -n "TradeGlassPrismPavementLightSG";
	rename -uid "A297CA86-9D49-901D-9F79-61BE5D6AFB7F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "FCE21FE4-0B4C-6AFB-85AA-45B753146C3D";
createNode polyCube -n "polyCube6";
	rename -uid "B6AD418A-D74E-1579-2D89-F8A0405882D1";
	setAttr ".w" 13;
	setAttr ".h" 2.4;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassPrismPavementLightReading";
	rename -uid "BF109027-E946-2175-C735-28BB44EF3D1A";
	setAttr ".i1" -type "float3" 0.2574544 0.18036748 1 ;
createNode ramp -n "TradeGlassRippleGlassBody";
	rename -uid "A4FEFB05-2942-68C7-2677-30953B46FAD0";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.60000002384185791;
	setAttr ".cel[3].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[4].ep" 0.95999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.14 0.14 0.14 ;
createNode place2dTexture -n "TradeGlassRippleGlassBodyLayout";
	rename -uid "1A8E261B-3B43-7373-CDF9-04B962B16F56";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".n" -type "float2" 0.082000002 0.059859999 ;
createNode ramp -n "TradeGlassRippleGlassProcess";
	rename -uid "CC4929F4-6944-7D10-5C59-3D9A1C7A8D57";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[4].ep" 0.61000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[5].ep" 0.76999998092651367;
	setAttr ".cel[5].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode place2dTexture -n "TradeGlassRippleGlassProcessLayout";
	rename -uid "FE32ECD6-EC40-05B1-C841-7A852DF77A93";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".r" 21;
	setAttr ".n" -type "float2" 0.061999999 0.045260001 ;
createNode fractal -n "TradeGlassRippleGlassInclusion";
	rename -uid "BCF1D07D-0B4F-1A7F-35BD-33BEC7433F07";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassRippleGlassInclusionChart";
	rename -uid "5C612C18-E74E-0C05-3D2D-3984B6037D83";
	setAttr ".re" -type "float2" 16 6 ;
createNode ramp -n "TradeGlassRippleGlassInclusionGauge";
	rename -uid "BA5207EB-CC49-F7B0-212E-D5AE497D85D2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassRippleGlassGrain";
	rename -uid "6B745135-124F-6725-A913-B48D6B695C6A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassRippleGlassGrainChart";
	rename -uid "CB39DA18-A249-F3C9-F21A-ABBCA6E238C4";
	setAttr ".re" -type "float2" 73 101 ;
createNode ramp -n "TradeGlassRippleGlassGrainGauge";
	rename -uid "2A8A0D5D-D748-DE06-5925-CF961A4C272A";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.14000000059604645;
	setAttr ".cel[2].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[4].ep" 0.40000000596046448;
	setAttr ".cel[4].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
createNode ramp -n "TradeGlassRippleGlassEdge";
	rename -uid "E688B64E-824B-718F-7392-1FB1B58E6B50";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.37000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassRippleGlassEdgeLayout";
	rename -uid "048463DA-094D-7FC5-2F9E-6E9FC4769E00";
	setAttr ".re" -type "float2" 134 1 ;
	setAttr ".r" 81;
	setAttr ".n" -type "float2" 0.012 0.0087599996 ;
createNode plusMinusAverage -n "TradeGlassRippleGlassDraw";
	rename -uid "65313089-B44D-87F6-52EC-A0A887117EFD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassRippleGlassDraw0";
	rename -uid "0BE24690-B04B-3EFD-20FF-9AA4AAD343F5";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeGlassRippleGlassDraw1";
	rename -uid "CB0B46D9-6642-407E-2B19-83B456F24B1B";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeGlassRippleGlassRoller";
	rename -uid "5FD7E5ED-BE47-9124-53DC-4D904095CA57";
createNode plusMinusAverage -n "TradeGlassRippleGlassRibbon";
	rename -uid "C6F48FD1-914F-3CDF-677A-96BC98B4D607";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRippleGlassRibbon0";
	rename -uid "053896B9-9B4E-DDFF-F9A6-56BBDCDD965A";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeGlassRippleGlassRibbon1";
	rename -uid "718E1685-6141-B371-D333-4A901CA3FB14";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeGlassRippleGlassRibbon2";
	rename -uid "A4A8B3B0-7644-1B7E-627B-31BF983CC907";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeGlassRippleGlassContact";
	rename -uid "F2307122-194F-87F6-B08C-CAADF2926D54";
createNode plusMinusAverage -n "TradeGlassRippleGlassBearing";
	rename -uid "4124534E-8A40-AB90-0751-9C8B1B3C80C7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRippleGlassBearing0";
	rename -uid "F47ED4E8-824C-781B-490A-BB84D72C5BEB";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassRippleGlassBearing1";
	rename -uid "830A814C-8645-E314-7638-B8AAB75D833A";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassRippleGlassBearing2";
	rename -uid "E74CBE76-8549-1289-A790-74B50255DEFD";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassRippleGlassBearing3";
	rename -uid "12B7AFB0-1041-B7E1-7632-9294104DFCB1";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassRippleGlassProfile";
	rename -uid "8ECD8813-2347-842F-D571-93AFEDE22944";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRippleGlassProfile0";
	rename -uid "341E5434-1947-970E-C906-80BAFEA34A70";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassRippleGlassProfile1";
	rename -uid "46C01C18-B94C-1876-8A94-D18196DA050E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassRippleGlassProfile2";
	rename -uid "0656D9A1-6C46-6764-7213-2A8C1619725E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassRippleGlassBodyColour";
	rename -uid "61E1FFFF-4347-B8AB-7FC2-AC9BC262E19A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRippleGlassBodyColour0";
	rename -uid "C6C86266-7948-107A-68A0-B5A5644580FF";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassRippleGlassBodyColour1";
	rename -uid "7224A160-C340-9E00-3EE3-2B871444E88F";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassRippleGlassBodyColour2";
	rename -uid "0D6CEF04-7D4D-E1B6-F48A-FD90451CA020";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassRippleGlassBodyColour3";
	rename -uid "F2E6ADE9-854E-DA6B-76EB-AA97EC9892E9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassRippleGlassPigment";
	rename -uid "F8A26A82-EB4C-8385-7C10-C5849EB998E5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.054480277 0.11193243 0.1682694 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.18782078 0.33716363 0.3277781 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.52711511 0.67244315 0.53327638 ;
createNode ramp -n "TradeGlassRippleGlassScatter";
	rename -uid "128DBB5F-8245-BFE8-3799-D59791FCB8B8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.235 0.235 0.235 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.21232 0.21232 0.21232 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.081909999 0.081909999 0.081909999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.046 0.046 0.046 ;
createNode aiStandardSurface -n "TradeGlassRippleGlass";
	rename -uid "C388FD93-BA4F-C4F9-3C4E-9BA5092617D6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.48 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.33000001311302185;
	setAttr ".transmission" 0.8399999737739563;
	setAttr ".transmission_depth" 0.48;
	setAttr ".subsurface" 0.059999998658895493;
	setAttr ".subsurface_scale" 0.1056;
	setAttr ".coat" 0.10000000149011612;
	setAttr ".coat_roughness" 0.055900000035762787;
	setAttr ".maker" -type "string" "{\"coat\": 0.1, \"composition\": \"Opaline streak in rolled soda lime glass\", \"family\": \"Glassworks and optics\", \"finish\": \"High gloss hollows\", \"heightCm\": 14.0, \"key\": \"GlassRippleGlass\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Ripple glass\", \"palette\": [\"425e72\", \"789d9b\", \"c0d6c1\"], \"reliefCm\": 0.117, \"roughMax\": 0.235, \"roughMin\": 0.046, \"source\": \"Ripple glass\", \"specularAnisotropy\": 0.33, \"specularIOR\": 1.51, \"structure\": \"Ridge roll pressed into hot ribbon\", \"subsurface\": 0.06, \"thicknessCm\": 0.48, \"tools\": [\"flute9~.082\", \"curl5@21~.062\", \"cord16x6\", \"vein73x101\", \"rib134@81~.012\"], \"transmission\": 0.84, \"widthCm\": 17.0}";
createNode bump2d -n "TradeGlassRippleGlassStrike";
	rename -uid "2A2A4E61-954C-1DBD-B2E8-C58D7A69A470";
	setAttr ".bd" 0.11699999868869781;
createNode shadingEngine -n "TradeGlassRippleGlassSG";
	rename -uid "02FD7B6F-6145-D1DB-BD5F-608918A1B414";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "6A7AA2A5-3841-44FF-87AC-9A8AC4F46949";
createNode polyCube -n "polyCube7";
	rename -uid "42FB81D6-CD40-A12C-8582-04B91F75EB37";
	setAttr ".w" 17;
	setAttr ".h" 0.48;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassRippleGlassReading";
	rename -uid "107A53C4-4B40-A960-51CB-07BD4786CE70";
	setAttr ".i1" -type "float3" 0.58588111 0.16772524 1 ;
createNode fractal -n "TradeGlassGroundGlassBody";
	rename -uid "EC2BD9BF-6840-A597-BBD0-BDAF9FA2F037";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGroundGlassBodyChart";
	rename -uid "DD9DE9E4-8443-A402-C630-9F9E84E29A35";
	setAttr ".re" -type "float2" 9 9 ;
createNode ramp -n "TradeGlassGroundGlassBodyGauge";
	rename -uid "FA5D1D39-4140-837A-57AE-1BB68DABC416";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassGroundGlassProcess";
	rename -uid "53EEEF70-1B4D-DDD0-980A-3F9475E3498C";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassGroundGlassProcessLayout";
	rename -uid "684CC5CA-2549-C500-57CB-79BACC384536";
	setAttr ".re" -type "float2" 4 5 ;
	setAttr ".n" -type "float2" 0.041999999 0.03066 ;
createNode ramp -n "TradeGlassGroundGlassInclusion";
	rename -uid "662F9D7B-A047-499D-DAC5-AFA924C7964B";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.8399999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode place2dTexture -n "TradeGlassGroundGlassInclusionLayout";
	rename -uid "DAA0F40A-B740-C83B-1635-6AA592DF2E21";
	setAttr ".re" -type "float2" 24 28 ;
	setAttr ".n" -type "float2" 0.037999999 0.02774 ;
createNode fractal -n "TradeGlassGroundGlassGrain";
	rename -uid "77955A83-7849-D832-A512-A9995DA70DA1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGroundGlassGrainChart";
	rename -uid "F014934A-9E42-9EE2-FB3A-75B69C559F81";
	setAttr ".re" -type "float2" 152 152 ;
createNode ramp -n "TradeGlassGroundGlassGrainGauge";
	rename -uid "DB65EE45-4248-35BA-BD93-C2B3007A3E7D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode fractal -n "TradeGlassGroundGlassEdge";
	rename -uid "50BC6919-E349-8FFC-9FD2-D99F2778E922";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGroundGlassEdgeChart";
	rename -uid "7E7DC8A9-3A44-6405-0F98-0DB246401CE8";
	setAttr ".re" -type "float2" 396 396 ;
createNode ramp -n "TradeGlassGroundGlassEdgeGauge";
	rename -uid "F0055068-284C-4727-F77A-38BA86FC1AFF";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode blendColors -n "TradeGlassGroundGlassGrains";
	rename -uid "62EA984D-FA4F-551F-CA36-B7B340CB72CA";
createNode plusMinusAverage -n "TradeGlassGroundGlassCompaction";
	rename -uid "7AD6BA3B-274F-C8DA-2714-1EABC04CA2E5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGroundGlassCompaction0";
	rename -uid "5EC3AD94-D242-2729-914E-50AA75511F12";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGroundGlassCompaction1";
	rename -uid "8747BDE0-2C4C-911A-16E4-96A2F7DE1F3D";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeGlassGroundGlassCompaction2";
	rename -uid "3ECEA0B5-9A47-ECC0-480A-39AFBA6EB956";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradeGlassGroundGlassBinder";
	rename -uid "A76A634E-794E-AC01-9806-A2B4F7544EC7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGroundGlassBinder0";
	rename -uid "472A44DE-3046-19DB-F689-81BB3A6B45AD";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGroundGlassBinder1";
	rename -uid "1749F921-E246-3CCE-83D5-38A9BDCBEA1B";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeGlassGroundGlassBinder2";
	rename -uid "8DAE4E1D-314C-DDCC-D269-E49BC8A6A14D";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradeGlassGroundGlassContact";
	rename -uid "4D533536-A248-EBFA-858E-9FBB760E4C11";
createNode plusMinusAverage -n "TradeGlassGroundGlassBearing";
	rename -uid "D9046292-F148-514B-8176-FCBB94ED6B33";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGroundGlassBearing0";
	rename -uid "F22677D8-C14F-5782-22F0-8DAD337A982E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGroundGlassBearing1";
	rename -uid "F31DF748-9643-A047-5E02-C5A09C4E004A";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassGroundGlassBearing2";
	rename -uid "C45BA968-2A4D-9F15-9BF3-4AAA975E1FB6";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassGroundGlassBearing3";
	rename -uid "DE7EA905-C74E-5602-9BB3-19A19BB0A1BA";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassGroundGlassProfile";
	rename -uid "A2AF3C93-E347-AE27-EA83-668DE31841E3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGroundGlassProfile0";
	rename -uid "F214E81F-8645-2712-BD54-18915E3B5DF8";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassGroundGlassProfile1";
	rename -uid "64FF1D99-FA44-B1A3-7F89-96B19E4B4AC1";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassGroundGlassProfile2";
	rename -uid "B1000AA5-944C-9277-735D-83AC65410CD6";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassGroundGlassBodyColour";
	rename -uid "4254E0F2-7D4D-A556-4FD5-209A92EEDF0C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGroundGlassBodyColour0";
	rename -uid "17EBC382-7B4B-7AC3-AD6A-7EA64B5C66C0";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassGroundGlassBodyColour1";
	rename -uid "5C694D9B-CC42-2489-06AD-F88D9827028D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassGroundGlassBodyColour2";
	rename -uid "1868DFFB-5B42-FA67-18A7-12AEB035D9A3";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassGroundGlassBodyColour3";
	rename -uid "C2B97B59-BE42-2945-DE35-B78F33D0CFC8";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassGroundGlassPigment";
	rename -uid "6E987F17-264B-87B2-106B-7185731B4113";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.31854677 0.39675522 0.42869049 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.54572445 0.61720657 0.63759685 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.79910272 0.84687322 0.86315721 ;
createNode ramp -n "TradeGlassGroundGlassScatter";
	rename -uid "EC2F31D1-9A44-718F-40FD-68B76F3E7095";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.73720002 0.73720002 0.73720002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.43360001 0.43360001 0.43360001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
createNode aiStandardSurface -n "TradeGlassGroundGlass";
	rename -uid "B9327368-5D44-7311-7BE0-07BD102DA421";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.38 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.059999998658895493;
	setAttr ".transmission" 0.82999998331069946;
	setAttr ".transmission_depth" 0.38;
	setAttr ".subsurface" 0.090000003576278687;
	setAttr ".subsurface_scale" 0.083600000000000008;
	setAttr ".coat_roughness" 0.28560000658035278;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Clear soda glass ground with sand\", \"family\": \"Glassworks and optics\", \"finish\": \"Frosted scatter\", \"heightCm\": 7.0, \"key\": \"GlassGroundGlass\", \"metalness\": 0.0, \"method\": \"powder\", \"name\": \"Ground glass\", \"palette\": [\"99a9af\", \"c3ced1\", \"e7edef\"], \"reliefCm\": 0.011, \"roughMax\": 0.79, \"roughMin\": 0.35, \"source\": \"Ground glass\", \"specularAnisotropy\": 0.06, \"specularIOR\": 1.519, \"structure\": \"Random cutting pits and laps\", \"subsurface\": 0.09, \"thicknessCm\": 0.38, \"tools\": [\"frost9\", \"ring4x5~.042\", \"pit24x28~.038\", \"frost152\", \"dust396\"], \"transmission\": 0.83, \"widthCm\": 7.0}";
createNode bump2d -n "TradeGlassGroundGlassStrike";
	rename -uid "F75E5036-4D41-2736-5C5C-44AD0E877964";
	setAttr ".bd" 0.010999999940395355;
createNode shadingEngine -n "TradeGlassGroundGlassSG";
	rename -uid "CBAAB9A2-714B-6DFA-B109-FDBE4A10D385";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "5536E40A-EC40-833A-63A3-6FA2AD29B02F";
createNode polyCube -n "polyCube8";
	rename -uid "2C8A7A73-B84F-DD40-9EF7-2A9B5B7DF122";
	setAttr ".w" 7;
	setAttr ".h" 0.38;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassGroundGlassReading";
	rename -uid "69E4D712-7C45-AD26-A006-10BE898C27BF";
	setAttr ".i1" -type "float3" 0.4870466 0.64352965 1 ;
createNode ramp -n "TradeGlassAcidEtchedGlassBody";
	rename -uid "F0B3B40D-BA49-DB9E-877F-978073FCBCE5";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[5].ep" 0.6600000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[6].ep" 0.76999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode place2dTexture -n "TradeGlassAcidEtchedGlassBodyLayout";
	rename -uid "2AB26E14-AE45-F052-5930-F1830CC568CE";
	setAttr ".re" -type "float2" 3 3 ;
createNode fractal -n "TradeGlassAcidEtchedGlassProcess";
	rename -uid "35AE9BAA-614F-D68E-278A-1A9DB0FCA700";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassAcidEtchedGlassProcessChart";
	rename -uid "51C4112D-3543-39F1-3842-1DA487777647";
	setAttr ".re" -type "float2" 13 13 ;
createNode ramp -n "TradeGlassAcidEtchedGlassProcessGauge";
	rename -uid "68720B10-1141-1D73-BFB2-B4A58CACD0D7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassAcidEtchedGlassInclusion";
	rename -uid "D579D90C-E74F-AC5B-C51D-A2B8A9DF80B3";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[5].ep" 0.62999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.69999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode place2dTexture -n "TradeGlassAcidEtchedGlassInclusionLayout";
	rename -uid "48080B40-F34D-6E37-58E0-5CA78C9B22C1";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 45;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeGlassAcidEtchedGlassGrain";
	rename -uid "71A3F34B-B241-5D11-4F5C-AA8E3D38807A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassAcidEtchedGlassGrainChart";
	rename -uid "BD706D51-E647-4FBC-B8BA-2BB6E92548BB";
	setAttr ".re" -type "float2" 116 89 ;
createNode ramp -n "TradeGlassAcidEtchedGlassGrainGauge";
	rename -uid "496BB105-D943-EB7C-D61C-89B252134AA6";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode fractal -n "TradeGlassAcidEtchedGlassEdge";
	rename -uid "B3836227-8D40-1A38-2355-E2BA44277AC4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassAcidEtchedGlassEdgeChart";
	rename -uid "1683BF23-CF40-E4C0-AAC1-34A4A13DB963";
	setAttr ".re" -type "float2" 288 288 ;
createNode ramp -n "TradeGlassAcidEtchedGlassEdgeGauge";
	rename -uid "4E383192-EE4C-C0ED-838D-2BAE10E17307";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassAcidEtchedGlassBite";
	rename -uid "FA73211C-E84C-784B-EE0C-4DA9E2C8B0F7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.52999997138977051;
	setAttr ".cel[2].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode blendColors -n "TradeGlassAcidEtchedGlassResist";
	rename -uid "5ADAF228-544D-AE27-8F57-148B747767A7";
createNode plusMinusAverage -n "TradeGlassAcidEtchedGlassBath";
	rename -uid "0FC00119-E04C-6EC6-65D4-87A3568E372C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassAcidEtchedGlassBath0";
	rename -uid "9A5872F3-1A4D-B9DE-BBAA-9C89EF75C7B9";
	setAttr ".i2" 0.56;
createNode multDL -n "TradeGlassAcidEtchedGlassBath1";
	rename -uid "708F5219-E940-6DF6-45CE-63ADC0B5C6F2";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeGlassAcidEtchedGlassBath2";
	rename -uid "5AFDC044-7D47-7F74-AF55-E2918AD2362D";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeGlassAcidEtchedGlassContact";
	rename -uid "1D8ED1D2-A143-C629-1C0C-698DDF9D2791";
createNode plusMinusAverage -n "TradeGlassAcidEtchedGlassBearing";
	rename -uid "C463F0B0-A34D-5BE6-9838-58A47DD9CAA0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassAcidEtchedGlassBearing0";
	rename -uid "1F0B0AF1-734B-C275-7E7E-2C9ABC2E8D3E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassAcidEtchedGlassBearing1";
	rename -uid "9C05DAA2-F649-0EE8-4DA3-ADAE05B43C7C";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassAcidEtchedGlassBearing2";
	rename -uid "319A7BF6-2B4D-F076-42CA-4C90CA986C1A";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassAcidEtchedGlassBearing3";
	rename -uid "C0E20F3D-5442-AF4D-8A39-33A7BEF5019F";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassAcidEtchedGlassProfile";
	rename -uid "985C0266-9844-3DE1-9397-36A342BFFDE4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassAcidEtchedGlassProfile0";
	rename -uid "D6CD3DBD-4D47-3AA6-D9EF-EB9432F53A90";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassAcidEtchedGlassProfile1";
	rename -uid "41C3177F-0941-4B2E-01AF-7EBD5CCD71F3";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassAcidEtchedGlassProfile2";
	rename -uid "09774BBA-CE41-635A-E438-1A8258493405";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassAcidEtchedGlassBodyColour";
	rename -uid "25F5687D-1449-91C1-4FE0-6D8CF3031EC5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassAcidEtchedGlassBodyColour0";
	rename -uid "CE6FD04B-414E-C399-5308-5FAE298E1C09";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassAcidEtchedGlassBodyColour1";
	rename -uid "7365CEA7-7A4C-112A-C439-E99874F818B9";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassAcidEtchedGlassBodyColour2";
	rename -uid "390CA44B-7645-F6A2-EAB2-89965D196672";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassAcidEtchedGlassBodyColour3";
	rename -uid "51D40AFE-A142-1581-8AF7-4CA32A6C1F27";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassAcidEtchedGlassPigment";
	rename -uid "187A89FA-1048-5307-2445-3D85D8258E7A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.17464741 0.2663556 0.27467731 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.42869049 0.53327638 0.53327638 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.76815116 0.8796224 0.838799 ;
createNode ramp -n "TradeGlassAcidEtchedGlassScatter";
	rename -uid "56322AAC-D84C-1400-4FB2-07B400013169";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.58135998 0.58135998 0.58135998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18668 0.18668 0.18668 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.078000002 0.078000002 0.078000002 ;
createNode aiStandardSurface -n "TradeGlassAcidEtchedGlass";
	rename -uid "84588FC7-444F-F06B-D3DC-F1A5A1064D44";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.51 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.10000000149011612;
	setAttr ".transmission" 0.93999999761581421;
	setAttr ".transmission_depth" 0.51;
	setAttr ".coat_roughness" 0.12999999523162842;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Clear plate with protected reserves\", \"family\": \"Glassworks and optics\", \"finish\": \"Matt cut on a bright field\", \"heightCm\": 16.0, \"key\": \"GlassAcidEtchedGlass\", \"metalness\": 0.0, \"method\": \"etch\", \"name\": \"Acid-etched glass\", \"palette\": [\"748d8f\", \"afc1c1\", \"e3f1ec\"], \"reliefCm\": 0.014, \"roughMax\": 0.65, \"roughMin\": 0.078, \"source\": \"Acid-etched glass\", \"specularAnisotropy\": 0.1, \"specularIOR\": 1.518, \"structure\": \"Alternating bite and untouched cartouches\", \"subsurface\": 0.0, \"thicknessCm\": 0.51, \"tools\": [\"eye3\", \"frost13\", \"slot9@45~.016\", \"pore116x89\", \"frost288\"], \"transmission\": 0.94, \"widthCm\": 16.0}";
createNode bump2d -n "TradeGlassAcidEtchedGlassStrike";
	rename -uid "FB6B3E3D-3D42-B92B-C1D2-9DA6727EEEAD";
	setAttr ".bd" 0.014000000432133675;
createNode shadingEngine -n "TradeGlassAcidEtchedGlassSG";
	rename -uid "9147D9B4-534C-D5E2-1FBB-B8B8928870D1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "31EBC748-B04E-75D3-16A9-669654EBB7DF";
createNode polyCube -n "polyCube9";
	rename -uid "C397D615-5147-B709-EFB6-0D8A8C70DB04";
	setAttr ".w" 16;
	setAttr ".h" 0.51;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassAcidEtchedGlassReading";
	rename -uid "DE49DA24-5C40-ABB2-3B37-658EC324A6CF";
	setAttr ".i1" -type "float3" 0.54278493 0.42989671 1 ;
createNode fractal -n "TradeGlassPotMetalStainedGlassBody";
	rename -uid "B1ABB2BC-8945-6B7E-B2E1-F397E644584A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassPotMetalStainedGlassBodyChart";
	rename -uid "BC17EC1E-D94B-1922-DC41-B7AC923D3BAD";
	setAttr ".re" -type "float2" 2 4 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassBodyGauge";
	rename -uid "F18BEDA6-D544-E2BA-9C64-9E946F55FA72";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassProcess";
	rename -uid "4C7AC60D-C24D-3F19-E3CE-AE8B88D08BAD";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassPotMetalStainedGlassProcessLayout";
	rename -uid "4F3B7B2A-0A43-6590-337E-7B97BF1904DE";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" -12.000000000000002;
	setAttr ".n" -type "float2" 0.050000001 0.036499999 ;
createNode fractal -n "TradeGlassPotMetalStainedGlassInclusion";
	rename -uid "C00BD394-C54E-D2F9-D982-4AA204034A84";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPotMetalStainedGlassInclusionChart";
	rename -uid "B44EABE1-AF45-E4A0-2C17-CF861F43DACB";
	setAttr ".re" -type "float2" 22 11 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassInclusionGauge";
	rename -uid "AF5BF2EC-0047-447C-EC3F-94BCA6BA31FE";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode fractal -n "TradeGlassPotMetalStainedGlassGrain";
	rename -uid "8BF85107-FE43-9F47-E72E-548040DCD4A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassPotMetalStainedGlassGrainChart";
	rename -uid "0D25DC1D-EA46-94A7-41BF-28AA495CDEF0";
	setAttr ".re" -type "float2" 157 63 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassGrainGauge";
	rename -uid "3F95B37A-A548-6861-39D9-D68EC5AD1429";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassPotMetalStainedGlassEdge";
	rename -uid "7F2C8356-7D49-9968-C9EF-83AD5854C564";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPotMetalStainedGlassEdgeChart";
	rename -uid "F780623D-EB4C-AFB3-BE16-859C8ADCAB03";
	setAttr ".re" -type "float2" 284 284 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassEdgeGauge";
	rename -uid "97286370-C848-1784-8B19-AA9C838618F5";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode plusMinusAverage -n "TradeGlassPotMetalStainedGlassChill";
	rename -uid "0D4B39B9-6342-B864-6EC0-2281D2667544";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassPotMetalStainedGlassChill0";
	rename -uid "287A439E-B144-37FA-6140-4FBE87FFF250";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeGlassPotMetalStainedGlassChill1";
	rename -uid "88823EEF-9B43-AE49-71CA-ACBB05480D66";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeGlassPotMetalStainedGlassGas";
	rename -uid "E20C28FA-3E4E-73F8-6933-73B5D629B9DD";
createNode plusMinusAverage -n "TradeGlassPotMetalStainedGlassMelt";
	rename -uid "E612EDBB-6147-8FCF-5FAC-F2BABEE6EC66";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPotMetalStainedGlassMelt0";
	rename -uid "7139C53B-144B-8592-D53A-99BD1DB4C984";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeGlassPotMetalStainedGlassMelt1";
	rename -uid "C7F28A7C-DE46-6582-E7AF-D4AD7148E28F";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeGlassPotMetalStainedGlassMelt2";
	rename -uid "EE9A7C68-1443-8449-2130-9CB2D6BF42FA";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeGlassPotMetalStainedGlassContact";
	rename -uid "F9A7F0FB-8A40-27FB-D587-9995BE579906";
createNode plusMinusAverage -n "TradeGlassPotMetalStainedGlassBearing";
	rename -uid "0DD6EE9E-574F-83F1-78B0-7E95D8316B2B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPotMetalStainedGlassBearing0";
	rename -uid "BC531E67-FB48-880A-C39D-61A2A48D012B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassPotMetalStainedGlassBearing1";
	rename -uid "35385AE8-CF4A-E55E-6BC8-239FCABBAFC2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassPotMetalStainedGlassBearing2";
	rename -uid "60A8D5A3-7F46-5B97-55AF-B98F8FFC1983";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassPotMetalStainedGlassBearing3";
	rename -uid "BA946F41-224B-59EB-E39C-BCAA63AFA327";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassPotMetalStainedGlassProfile";
	rename -uid "00CFDD6B-3247-3DFD-1C92-5D821089CFCD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPotMetalStainedGlassProfile0";
	rename -uid "C613B019-BE42-BA54-AF11-9BBCD97DCF4C";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassPotMetalStainedGlassProfile1";
	rename -uid "93C9C6A3-1F4D-25C7-3588-C79CE68FC26E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassPotMetalStainedGlassProfile2";
	rename -uid "2E38EBFA-DF4F-EA2A-C387-7CA8A364FE23";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassPotMetalStainedGlassBodyColour";
	rename -uid "F64C1A99-6F46-0385-F25B-3B9CE6FAFC25";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPotMetalStainedGlassBodyColour0";
	rename -uid "B08A2C8A-C044-0042-FCC1-0BA846843E9E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassPotMetalStainedGlassBodyColour1";
	rename -uid "BFAD1FBC-FB4A-1771-7646-698891C45C43";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassPotMetalStainedGlassBodyColour2";
	rename -uid "1B407296-FC4E-45EC-9DEC-F69D5304E2EC";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassPotMetalStainedGlassBodyColour3";
	rename -uid "34D5D44C-E84C-00E1-09CF-9EB8A257ABF7";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassPotMetalStainedGlassPigment";
	rename -uid "5B58048E-2B44-9592-83F5-32B27A3EE2AB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0051815165 0.0097212177 0.054480277 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.011612245 0.054480277 0.28744084 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.049706567 0.2704978 0.42326766 ;
createNode ramp -n "TradeGlassPotMetalStainedGlassScatter";
	rename -uid "FD0D5063-DB43-D11D-CDD0-39856640D556";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.20068 0.20068 0.20068 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.089589998 0.089589998 0.089589998 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.059 0.059 0.059 ;
createNode aiStandardSurface -n "TradeGlassPotMetalStainedGlass";
	rename -uid "E581AE7E-5340-0AB5-A8DD-3A8C812EF6EC";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 20 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.36 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".transmission" 0.89999997615814209;
	setAttr ".transmission_depth" 0.36;
	setAttr ".coat_roughness" 0.060300000011920929;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Cobalt in a deeply coloured melt\", \"family\": \"Glassworks and optics\", \"finish\": \"Melt cord and seeds\", \"heightCm\": 20.0, \"key\": \"GlassPotMetalStainedGlass\", \"metalness\": 0.0, \"method\": \"pour\", \"name\": \"Pot metal stained glass\", \"palette\": [\"101942\", \"1c4292\", \"3f8eae\"], \"reliefCm\": 0.044, \"roughMax\": 0.22, \"roughMin\": 0.059, \"source\": \"Pot metal stained glass\", \"specularAnisotropy\": 0.14, \"specularIOR\": 1.519, \"structure\": \"Colour throughout a blown sheet\", \"subsurface\": 0.0, \"thicknessCm\": 0.36, \"tools\": [\"cord2x4\", \"fly7@-12~.05\", \"blow22x11\", \"cord157x63\", \"pore284\"], \"transmission\": 0.9, \"widthCm\": 15.0}";
createNode bump2d -n "TradeGlassPotMetalStainedGlassStrike";
	rename -uid "C3B2AE9C-CB46-C270-C4AB-9EA28A943088";
	setAttr ".bd" 0.043999999761581421;
createNode shadingEngine -n "TradeGlassPotMetalStainedGlassSG";
	rename -uid "8239FC98-D041-6D22-182F-9EAD727D188B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "155A697B-9048-E9D3-8501-1CA01EB46C50";
createNode polyCube -n "polyCube10";
	rename -uid "200E8298-A741-0639-DB66-D4A45EB9B1E0";
	setAttr ".w" 15;
	setAttr ".h" 0.36;
	setAttr ".d" 20;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassPotMetalStainedGlassReading";
	rename -uid "97F371D1-F348-8843-DC5F-818436852682";
	setAttr ".i1" -type "float3" 0.55648261 0.13787046 1 ;
createNode fractal -n "TradeGlassFlashedGlassBody";
	rename -uid "0B670362-1B44-90C9-A8E9-EF82F13B5A36";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassFlashedGlassBodyChart";
	rename -uid "2B2F93DE-764C-93A9-DAED-5DB207313529";
	setAttr ".re" -type "float2" 2 6 ;
createNode ramp -n "TradeGlassFlashedGlassBodyGauge";
	rename -uid "56C4357B-984F-4EDC-9A50-39993CD6A66B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassFlashedGlassProcess";
	rename -uid "9F752E9A-6646-A040-8B9E-418C8F61C5F5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassFlashedGlassProcessChart";
	rename -uid "1C7ACEEF-9F44-0510-DB3B-1EA2DCCF6D76";
	setAttr ".re" -type "float2" 7 2 ;
createNode ramp -n "TradeGlassFlashedGlassProcessGauge";
	rename -uid "BED3DEA6-7348-B186-3891-99975C23E0D5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassFlashedGlassInclusion";
	rename -uid "EBDCE0FF-D54C-07BD-96D5-82AC8571BA53";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassFlashedGlassInclusionChart";
	rename -uid "EF217A05-C449-BF20-82AC-2A98F969E112";
	setAttr ".re" -type "float2" 9 26 ;
createNode ramp -n "TradeGlassFlashedGlassInclusionGauge";
	rename -uid "D97C7132-E545-C615-0AC0-8E8609477A68";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassFlashedGlassGrain";
	rename -uid "31991656-954D-190B-433E-A9B37E1EBA60";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassFlashedGlassGrainLayout";
	rename -uid "627270D2-EF4F-77FE-2059-CC86BB98870A";
	setAttr ".re" -type "float2" 82 1 ;
	setAttr ".r" 4;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeGlassFlashedGlassEdge";
	rename -uid "C50A83DC-ED4E-8D92-FBF9-8E81294C4201";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassFlashedGlassEdgeChart";
	rename -uid "78596A47-464E-AA55-9A64-BBBC7079F022";
	setAttr ".re" -type "float2" 209 72 ;
createNode ramp -n "TradeGlassFlashedGlassEdgeGauge";
	rename -uid "59045F39-204E-E5F2-8E65-2799A376F0E1";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.69999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassFlashedGlassCover";
	rename -uid "FC3F28A4-9A44-3F19-1971-33A012DFB0B5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.075000003 0.075000003 0.075000003 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.40999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.76999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
createNode plusMinusAverage -n "TradeGlassFlashedGlassRaisedCoat";
	rename -uid "22489D83-6141-A3F9-5920-84A6D71D559F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassFlashedGlassRaisedCoat0";
	rename -uid "D8E89D6F-EB4C-B146-9C15-C9B63C0FDD7B";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeGlassFlashedGlassRaisedCoat1";
	rename -uid "C73AF465-A74A-E3E7-5DC7-AE9F69B46F9B";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeGlassFlashedGlassRaisedCoat2";
	rename -uid "8C26E625-A243-E83A-C747-49AE69942387";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeGlassFlashedGlassRaisedCoat3";
	rename -uid "A821E762-304F-930B-744C-9198D1EEA2F4";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeGlassFlashedGlassGround";
	rename -uid "F4A12811-A940-D91C-3692-47A8CA14AF02";
createNode blendColors -n "TradeGlassFlashedGlassContact";
	rename -uid "D9CC2F5B-A240-0FA8-24B8-178428EBEB40";
createNode plusMinusAverage -n "TradeGlassFlashedGlassBearing";
	rename -uid "2D5059E1-AF4D-65BE-BB1B-818892A24F9F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassFlashedGlassBearing0";
	rename -uid "1023AD2E-AC49-8221-A91E-1CA0ED7C518A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassFlashedGlassBearing1";
	rename -uid "9AFE95AC-D24A-8A87-2587-679011638C54";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassFlashedGlassBearing2";
	rename -uid "46FD90C4-F342-734B-97A3-42AD9FC0CE9A";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassFlashedGlassBearing3";
	rename -uid "F5017287-844A-3742-E113-51BE7B7C7DFE";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassFlashedGlassProfile";
	rename -uid "E984EFDA-3848-73BC-5720-A799D3754407";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassFlashedGlassProfile0";
	rename -uid "CA9F518E-BE4F-7CF6-7CD0-E2804BB4F133";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassFlashedGlassProfile1";
	rename -uid "C25DFC9F-4141-52DB-0503-55AC375198E6";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassFlashedGlassProfile2";
	rename -uid "03D75C34-4C4F-686C-33F9-0985E883DC16";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassFlashedGlassBodyColour";
	rename -uid "E97A109F-4B4D-C36C-F47E-E5B6895B954E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassFlashedGlassBodyColour0";
	rename -uid "690FFA41-D945-3859-5454-EF8DCBAEF6D8";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassFlashedGlassBodyColour1";
	rename -uid "838EB07C-694A-7F61-C827-11B3791F8623";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassFlashedGlassBodyColour2";
	rename -uid "FA989FEE-8E46-B580-B940-33829524DAC5";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassFlashedGlassBodyColour3";
	rename -uid "91D67E36-CF46-3EFB-C223-AABE2812F7A6";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassFlashedGlassPigment";
	rename -uid "A77C199C-7548-78AC-8638-F9B6C91B1420";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.063010015 0.0024282159 0.010960094 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.37626213 0.015996294 0.036889449 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.30946892 0.23839757 ;
createNode ramp -n "TradeGlassFlashedGlassScatter";
	rename -uid "D854C54E-614D-1DB2-D60D-98994BB6A89E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.18284 0.18284 0.18284 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.084169999 0.084169999 0.084169999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.057 0.057 0.057 ;
createNode aiStandardSurface -n "TradeGlassFlashedGlass";
	rename -uid "FED1D45A-B741-22F1-A0DA-B7A4CC6718FB";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.34 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5230000019073486;
	setAttr ".specular_anisotropy" 0.25;
	setAttr ".transmission" 0.92000001668930054;
	setAttr ".transmission_depth" 0.34;
	setAttr ".coat" 0.2199999988079071;
	setAttr ".coat_roughness" 0.056499999016523361;
	setAttr ".maker" -type "string" "{\"coat\": 0.22, \"composition\": \"Thin ruby gather over clear glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Flowing ruby streaks\", \"heightCm\": 18.0, \"key\": \"GlassFlashedGlass\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Flashed glass\", \"palette\": [\"47081b\", \"a52236\", \"d99786\"], \"reliefCm\": 0.022, \"roughMax\": 0.2, \"roughMin\": 0.057, \"source\": \"Flashed glass\", \"specularAnisotropy\": 0.25, \"specularIOR\": 1.523, \"structure\": \"Coloured skin stretched across base sheet\", \"subsurface\": 0.0, \"thicknessCm\": 0.34, \"tools\": [\"swell2x6\", \"cord7x2\", \"blow9x26\", \"fly82@4~.016\", \"rind209x72\"], \"transmission\": 0.92, \"widthCm\": 13.0}";
createNode bump2d -n "TradeGlassFlashedGlassStrike";
	rename -uid "CD8ED9D8-D946-8B10-25D2-5AB61917B56B";
	setAttr ".bd" 0.02199999988079071;
createNode shadingEngine -n "TradeGlassFlashedGlassSG";
	rename -uid "C57966F8-E040-F066-B44A-5C902D0603EF";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "382A7610-9648-D045-B12A-949736BF6DDA";
createNode polyCube -n "polyCube11";
	rename -uid "BBF53727-544E-1DC0-9466-5E803F70A9BA";
	setAttr ".w" 13;
	setAttr ".h" 0.34;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassFlashedGlassReading";
	rename -uid "8E808D83-4041-CA54-6014-2FB38CCEBBA2";
	setAttr ".i1" -type "float3" 0.60805416 0.12041223 1 ;
createNode fractal -n "TradeGlassOpalGlassBody";
	rename -uid "E4CCAE70-A244-89EE-FF47-3C86B46C58C7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassOpalGlassBodyChart";
	rename -uid "96A63DDB-ED48-34BC-8DEA-1EAB85731691";
	setAttr ".re" -type "float2" 2 3 ;
createNode ramp -n "TradeGlassOpalGlassBodyGauge";
	rename -uid "EBC1A02D-294D-41C8-5122-D1AAE3F85451";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassOpalGlassProcess";
	rename -uid "C5B21074-D84E-2F55-773A-B4B8E2CDC3B1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassOpalGlassProcessChart";
	rename -uid "C95E7A96-CC47-0394-F0E2-3C8AD49AA0FF";
	setAttr ".re" -type "float2" 6 4 ;
createNode ramp -n "TradeGlassOpalGlassProcessGauge";
	rename -uid "5A6316A9-F141-CBFC-061A-D1B68B8761FA";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.69999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode fractal -n "TradeGlassOpalGlassInclusion";
	rename -uid "83A3F1E9-EF4C-E75D-185A-88BB06DC67E6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassOpalGlassInclusionChart";
	rename -uid "41B458FA-634E-E58A-1F61-FC936EDC2343";
	setAttr ".re" -type "float2" 27 16 ;
createNode ramp -n "TradeGlassOpalGlassInclusionGauge";
	rename -uid "880919A5-E64E-FED2-00CC-839D95AD122E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
createNode fractal -n "TradeGlassOpalGlassGrain";
	rename -uid "6A20B634-FD42-E309-07E5-3B99C0D6BF65";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassOpalGlassGrainChart";
	rename -uid "F9A48248-B948-B14B-4098-588F9A87281E";
	setAttr ".re" -type "float2" 136 136 ;
createNode ramp -n "TradeGlassOpalGlassGrainGauge";
	rename -uid "4E3EBC6C-EA44-879B-A428-2A9712170234";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode fractal -n "TradeGlassOpalGlassEdge";
	rename -uid "6A7CC2D0-9140-F978-420E-5AB4EE8F73D5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassOpalGlassEdgeChart";
	rename -uid "A91C5C02-2D49-A5C4-B359-90ADD2A0DBFF";
	setAttr ".re" -type "float2" 283 283 ;
createNode ramp -n "TradeGlassOpalGlassEdgeGauge";
	rename -uid "EC8B99F1-B24C-345F-9E6C-CF92240DDCDB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassOpalGlassFrit";
	rename -uid "0A5E2178-8C45-3A53-AE46-4CBFB6FE7FDE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "TradeGlassOpalGlassPool";
	rename -uid "2152421B-3F41-0A8D-5FC9-C199E6B1D355";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassOpalGlassPool0";
	rename -uid "68EB9FEF-334A-D3E0-0EE6-72A95F511059";
	setAttr ".i2" 0.25;
createNode multDL -n "TradeGlassOpalGlassPool1";
	rename -uid "3E1DDA35-2E49-C073-0EFD-4A91F61A34C6";
	setAttr ".i2" 0.51;
createNode multDL -n "TradeGlassOpalGlassPool2";
	rename -uid "DC118950-AD44-DB02-58A1-3EA03FA5F259";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradeGlassOpalGlassVitrify";
	rename -uid "0E1186D7-6149-FEB0-B664-6094620880D5";
createNode blendColors -n "TradeGlassOpalGlassContact";
	rename -uid "3B354334-B743-40F2-B4D1-6F9F421EE796";
createNode plusMinusAverage -n "TradeGlassOpalGlassBearing";
	rename -uid "5F49BAEF-814C-6D29-1A49-A58245B77657";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassOpalGlassBearing0";
	rename -uid "7486E0A0-7C45-90B6-DBBB-5EA47BA2B74F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassOpalGlassBearing1";
	rename -uid "6760EE64-A747-9C0B-3AA1-3E815F6E53BA";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassOpalGlassBearing2";
	rename -uid "46148AFC-4C4A-AE49-EB6A-3EA5BC5B534A";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassOpalGlassBearing3";
	rename -uid "AFB9B66D-ED44-5161-FD39-EFB511A82CB5";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassOpalGlassProfile";
	rename -uid "6CE5920D-4A4A-B556-B75B-FCBF1062DC2A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassOpalGlassProfile0";
	rename -uid "6A1620E2-4340-ED83-8062-2CBDB9280085";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassOpalGlassProfile1";
	rename -uid "AA7C11ED-8643-5CA2-6173-DB849465BB8B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassOpalGlassProfile2";
	rename -uid "20FACA8E-3944-C0ED-7565-A98DD233A333";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassOpalGlassBodyColour";
	rename -uid "DA1F8681-194E-EA4D-60ED-60B6B8AC56B4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassOpalGlassBodyColour0";
	rename -uid "AA1DD4EF-5E42-068C-025A-4C81545CCFB8";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassOpalGlassBodyColour1";
	rename -uid "A3468087-6D47-8612-603E-C1A65377CFF9";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassOpalGlassBodyColour2";
	rename -uid "D03F97A0-CB40-C9C1-7277-97A695953CFE";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassOpalGlassBodyColour3";
	rename -uid "EF16A1F9-C64A-8EEB-6F5C-A3B3DDC3899D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassOpalGlassPigment";
	rename -uid "361AE78D-7B4F-BC9C-4591-89895D205DE7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.33245152 0.30946892 0.23455058 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.66538727 0.61720657 0.52099556 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.91309863 0.90466118 0.7529422 ;
createNode ramp -n "TradeGlassOpalGlassScatter";
	rename -uid "B5561761-6444-97D9-2EAD-9B9DDD067CC4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.2308 0.2308 0.2308 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.1204 0.1204 0.1204 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
createNode aiStandardSurface -n "TradeGlassOpalGlass";
	rename -uid "039AB355-8E47-5C68-2E90-D0A223288422";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.49 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5049999952316284;
	setAttr ".specular_anisotropy" 0.019999999552965164;
	setAttr ".transmission" 0.18000000715255737;
	setAttr ".transmission_depth" 0.49;
	setAttr ".subsurface" 0.56000000238418579;
	setAttr ".subsurface_scale" 0.10779999999999999;
	setAttr ".coat" 0.31000000238418579;
	setAttr ".coat_roughness" 0.079999998211860657;
	setAttr ".maker" -type "string" "{\"coat\": 0.31, \"composition\": \"Milky glass with dispersed light-scattering phase\", \"family\": \"Glassworks and optics\", \"finish\": \"Gloss outer wall\", \"heightCm\": 12.0, \"key\": \"GlassOpalGlass\", \"metalness\": 0.0, \"method\": \"fire\", \"name\": \"Opal glass\", \"palette\": [\"9c9785\", \"d5cebf\", \"f5f4e1\"], \"reliefCm\": 0.024, \"roughMax\": 0.25, \"roughMin\": 0.09, \"source\": \"Opal glass\", \"specularAnisotropy\": 0.02, \"specularIOR\": 1.505, \"structure\": \"Stirred clouds below fused skin\", \"subsurface\": 0.56, \"thicknessCm\": 0.49, \"tools\": [\"swell2x3\", \"rind6x4\", \"fleck27x16\", \"blow136\", \"frost283\"], \"transmission\": 0.18, \"widthCm\": 11.0}";
createNode bump2d -n "TradeGlassOpalGlassStrike";
	rename -uid "82238C4E-ED4A-CB06-318F-78A5E88D710F";
	setAttr ".bd" 0.024000000208616257;
createNode shadingEngine -n "TradeGlassOpalGlassSG";
	rename -uid "2ECFBCE7-B44D-0761-0779-04AB7681AB00";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "77A80474-A646-0AFB-3869-E5977FFB6C64";
createNode polyCube -n "polyCube12";
	rename -uid "1B8D7184-1A4A-053B-EBFB-62A64F5CF0CB";
	setAttr ".w" 11;
	setAttr ".h" 0.49;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassOpalGlassReading";
	rename -uid "0933ADD4-8042-7794-AD4F-FBA3F0E1F482";
	setAttr ".i1" -type "float3" 0.52789927 0.17878935 1 ;
createNode ramp -n "TradeGlassCutLeadCrystalBody";
	rename -uid "69A61955-8448-E66A-004F-02845F20EFF5";
	setAttr ".t" 1;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassCutLeadCrystalBodyLayout";
	rename -uid "8C86404D-2640-6A17-8E10-CF976D511FE2";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 45;
createNode ramp -n "TradeGlassCutLeadCrystalProcess";
	rename -uid "07126655-3C46-909B-BB17-D4ADC2ACCCAD";
	setAttr ".t" 1;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassCutLeadCrystalProcessLayout";
	rename -uid "72C56DD5-3242-F454-991F-6C8D021C8754";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" -45;
createNode ramp -n "TradeGlassCutLeadCrystalInclusion";
	rename -uid "F315E4E3-1E48-CAD9-9642-8D8241DF03C7";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.8399999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode place2dTexture -n "TradeGlassCutLeadCrystalInclusionLayout";
	rename -uid "DAEB8E80-C443-CE4C-7796-73BAC88C4D66";
	setAttr ".re" -type "float2" 4 4 ;
createNode ramp -n "TradeGlassCutLeadCrystalGrain";
	rename -uid "FA617788-AE47-9CE0-A4AE-97B43F772D83";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassCutLeadCrystalGrainLayout";
	rename -uid "457F86E0-404D-C36B-B034-F49F33D9C865";
	setAttr ".re" -type "float2" 172 1 ;
	setAttr ".r" 45;
createNode ramp -n "TradeGlassCutLeadCrystalEdge";
	rename -uid "BD09E216-7048-3BA7-76CD-E69DB77DBDDD";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[5].ep" 0.62999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.69999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode place2dTexture -n "TradeGlassCutLeadCrystalEdgeLayout";
	rename -uid "AF1E9D78-A64F-42F1-809C-44AB0F585834";
	setAttr ".re" -type "float2" 303 1 ;
	setAttr ".r" -45;
createNode ramp -n "TradeGlassCutLeadCrystalPolisher";
	rename -uid "81299725-6745-9919-4949-30B13F81D7FE";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode plusMinusAverage -n "TradeGlassCutLeadCrystalFacet";
	rename -uid "47C76914-7A44-FBF5-A89C-7A97FDDD5891";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCutLeadCrystalFacet0";
	rename -uid "71A6E8EC-2044-9BB1-445E-B7ABE5A0E9F0";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeGlassCutLeadCrystalFacet1";
	rename -uid "9C514A01-354B-4E7A-C906-E5A5636F3344";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassCutLeadCrystalFacet2";
	rename -uid "A8E5E045-8841-1B06-C8A1-7387B75D4099";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeGlassCutLeadCrystalGleam";
	rename -uid "5CCF43BA-E542-D6A5-B850-FAA1C8C0DEE1";
createNode blendColors -n "TradeGlassCutLeadCrystalContact";
	rename -uid "24183D68-7742-348C-4F2C-6389FE8EA08A";
createNode plusMinusAverage -n "TradeGlassCutLeadCrystalBearing";
	rename -uid "77715BFD-CC4C-93E8-7E5E-BBBFDD9AA17B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCutLeadCrystalBearing0";
	rename -uid "46840C27-4D4F-DA85-856D-568615BB1FCC";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassCutLeadCrystalBearing1";
	rename -uid "701A27FC-1747-915D-BB9D-429D82BA6EB4";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassCutLeadCrystalBearing2";
	rename -uid "2D7B4239-7F4A-DAAB-7AD2-66A56A0231F8";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassCutLeadCrystalBearing3";
	rename -uid "AC198B5C-8044-486E-02E1-07ADF077CB2C";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassCutLeadCrystalProfile";
	rename -uid "CC6CB1A3-8749-AD11-3CA3-D599AD1659F9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassCutLeadCrystalProfile0";
	rename -uid "BF7BFF30-7341-9030-C49D-0389BE2AE0CE";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassCutLeadCrystalProfile1";
	rename -uid "B91C89C5-E947-CFF8-E735-718E19767FF0";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassCutLeadCrystalProfile2";
	rename -uid "8D831354-4A49-63F3-160F-5597664F802F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassCutLeadCrystalBodyColour";
	rename -uid "046759B5-2040-39FD-8E4B-54835E13523B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassCutLeadCrystalBodyColour0";
	rename -uid "03DC0890-5349-1342-CCC5-5DA61144C5F0";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassCutLeadCrystalBodyColour1";
	rename -uid "24657DF2-0949-A805-4075-9B973116C8AF";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassCutLeadCrystalBodyColour2";
	rename -uid "F18447FE-F04A-FE82-03C7-F1B818EFCF30";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassCutLeadCrystalBodyColour3";
	rename -uid "ABE46157-FF43-BDD3-E912-E49FDE503C44";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassCutLeadCrystalPigment";
	rename -uid "DDB994C2-8241-A691-F435-41BACF1D76AA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.28314874 0.32314321 0.46778381 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.59061885 0.67244315 0.73791039 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.90466118 0.95597333 1 ;
createNode ramp -n "TradeGlassCutLeadCrystalScatter";
	rename -uid "4DFC5A2E-E04F-4D19-040B-ECBF2C4646A7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.093999997 0.093999997 0.093999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.084760003 0.084760003 0.084760003 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.031629998 0.031629998 0.031629998 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.017000001 0.017000001 0.017000001 ;
createNode aiStandardSurface -n "TradeGlassCutLeadCrystal";
	rename -uid "F89574CE-EE42-B1A3-11AB-978EFDFD3AC9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.1 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6349999904632568;
	setAttr ".specular_anisotropy" 0.23000000417232513;
	setAttr ".transmission" 0.99299997091293335;
	setAttr ".transmission_depth" 1.1;
	setAttr ".coat" 0.059999998658895493;
	setAttr ".coat_roughness" 0.021660000085830688;
	setAttr ".maker" -type "string" "{\"coat\": 0.06, \"composition\": \"Lead-rich flint stock\", \"family\": \"Glassworks and optics\", \"finish\": \"Lapped ridges\", \"heightCm\": 9.0, \"key\": \"GlassCutLeadCrystal\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Cut lead crystal\", \"palette\": [\"919ab6\", \"cad6df\", \"f4faff\"], \"reliefCm\": 0.44, \"roughMax\": 0.094, \"roughMin\": 0.017, \"source\": \"Cut lead crystal\", \"specularAnisotropy\": 0.23, \"specularIOR\": 1.635, \"structure\": \"Opposing wheel facets and tapered valleys\", \"subsurface\": 0.0, \"thicknessCm\": 1.1, \"tools\": [\"tooth4@45\", \"tooth4@-45\", \"pit4x4\", \"file172@45\", \"slot303@-45\"], \"transmission\": 0.993, \"widthCm\": 9.0}";
createNode bump2d -n "TradeGlassCutLeadCrystalStrike";
	rename -uid "5A2E0C84-7941-DEA1-0A49-D187DCA42046";
	setAttr ".bd" 0.43999999761581421;
createNode shadingEngine -n "TradeGlassCutLeadCrystalSG";
	rename -uid "CB5C9265-5D4E-2512-5932-029EC0DBE8D7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "3363F862-E043-B94A-5C96-16AD91DA0C97";
createNode polyCube -n "polyCube13";
	rename -uid "F00FF8C1-3246-8694-3ED4-90B35E5D0EAA";
	setAttr ".w" 9;
	setAttr ".h" 1.1;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassCutLeadCrystalReading";
	rename -uid "88C5152D-D345-BA56-9CD5-F881A3C6EB99";
	setAttr ".i1" -type "float3" 0.69495952 0.031350542 1 ;
createNode ramp -n "TradeGlassPressedGlassBody";
	rename -uid "4144A8C0-3D47-7222-7B91-36AB8F7FBFBB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.79000002145767212;
	setAttr ".cel[3].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[4].ep" 0.92000001668930054;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassPressedGlassBodyLayout";
	rename -uid "C260662C-8746-4970-EE1F-EA87ACC15302";
	setAttr ".re" -type "float2" 5 7 ;
createNode ramp -n "TradeGlassPressedGlassProcess";
	rename -uid "BDBBF6E5-3B4C-6B6A-590F-18AF05886F2A";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.60000002384185791;
	setAttr ".cel[3].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[4].ep" 0.95999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.14 0.14 0.14 ;
createNode place2dTexture -n "TradeGlassPressedGlassProcessLayout";
	rename -uid "3131B171-C941-CF5A-82DB-BBB69A7144F8";
	setAttr ".re" -type "float2" 10 1 ;
createNode ramp -n "TradeGlassPressedGlassInclusion";
	rename -uid "826429E1-FA47-F5BA-9946-83B2E389544C";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.8399999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode place2dTexture -n "TradeGlassPressedGlassInclusionLayout";
	rename -uid "CF066054-0F4C-2984-E72C-6CAD134C214A";
	setAttr ".re" -type "float2" 21 27 ;
createNode fractal -n "TradeGlassPressedGlassGrain";
	rename -uid "E9E11FDB-F149-8E0D-FC66-819E528D5E60";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassPressedGlassGrainChart";
	rename -uid "36ECF97E-8B47-FB2B-6BE1-098420424DDA";
	setAttr ".re" -type "float2" 129 129 ;
createNode ramp -n "TradeGlassPressedGlassGrainGauge";
	rename -uid "716B9063-7943-41B9-F90B-E3B6DF782B7B";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassPressedGlassEdge";
	rename -uid "410C689B-0C42-108D-24AE-0CACC4FFE223";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.17000000178813934;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.67000001668930054;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.70999997854232788;
	setAttr ".cel[5].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[6].ep" 0.92000001668930054;
	setAttr ".cel[6].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.22 0.22 0.22 ;
createNode place2dTexture -n "TradeGlassPressedGlassEdgeLayout";
	rename -uid "BB9B5B6E-774A-5AF7-B3E3-DB999D8E3C84";
	setAttr ".re" -type "float2" 178 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassPressedGlassPress";
	rename -uid "930F4222-914D-72AD-A9DF-73BAE372983F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "TradeGlassPressedGlassImpression";
	rename -uid "4848F2AB-0245-27FB-F684-5D83BBFF74E3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPressedGlassImpression0";
	rename -uid "B176A266-7942-FC07-A6E3-FB84B223BA1C";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeGlassPressedGlassImpression1";
	rename -uid "152CE8AF-3F48-B205-70EB-23BC58D559B4";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeGlassPressedGlassImpression2";
	rename -uid "AE59A136-A843-4FEA-B692-07B5998755F4";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeGlassPressedGlassVent";
	rename -uid "6CD3003C-504B-CFD9-9D7C-03B9FD150E38";
createNode blendColors -n "TradeGlassPressedGlassContact";
	rename -uid "1F84A718-EA4D-8038-2F6F-2AAED9DD493E";
createNode plusMinusAverage -n "TradeGlassPressedGlassBearing";
	rename -uid "0ADD39C9-AE41-F07A-2635-C7ADA3FE2BB4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPressedGlassBearing0";
	rename -uid "1198975C-C144-41FB-FFD6-EC83FF8F7E9C";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassPressedGlassBearing1";
	rename -uid "CA2F775F-4B43-7BE0-CECB-E49EDA3BA728";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassPressedGlassBearing2";
	rename -uid "7AC537A4-CE46-8006-41CC-4489ADC488D2";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassPressedGlassBearing3";
	rename -uid "9ACB84E2-4045-D5C0-5143-8AAC53C5EA30";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassPressedGlassProfile";
	rename -uid "A4BE62BC-CB4E-89F9-D634-BFA6FC014B7F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassPressedGlassProfile0";
	rename -uid "0A72B69C-BC4D-AAFD-C679-849C9CCD83B2";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassPressedGlassProfile1";
	rename -uid "DACEC627-CF48-72F3-BE39-898173477AA8";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassPressedGlassProfile2";
	rename -uid "6ABCA2B2-E74E-38A9-6828-C9BF51B95168";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassPressedGlassBodyColour";
	rename -uid "4DA047C8-BE4E-200E-4E56-69A372C00CCA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassPressedGlassBodyColour0";
	rename -uid "788C6E8F-BA44-4F97-F4E4-31B2DEE7BA94";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassPressedGlassBodyColour1";
	rename -uid "346962DA-E64F-2FFB-3C58-A49181ED85DB";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassPressedGlassBodyColour2";
	rename -uid "B4E8606C-6C46-B7A7-98A1-4F8900026F6B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassPressedGlassBodyColour3";
	rename -uid "6E592087-A745-CA71-4308-BEA50493BF5F";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassPressedGlassPigment";
	rename -uid "1E779F6C-6743-CBAD-8DD2-5EA6F69D1B58";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13013647 0.22322796 0.27467731 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.36130679 0.51491767 0.55201143 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.76815116 0.838799 0.79910272 ;
createNode ramp -n "TradeGlassPressedGlassScatter";
	rename -uid "860D2A1D-F34E-CDAA-FE66-2B8B48BFF3E2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.226 0.226 0.226 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.20584001 0.20584001 0.20584001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.089919999 0.089919999 0.089919999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.057999998 0.057999998 0.057999998 ;
createNode aiStandardSurface -n "TradeGlassPressedGlass";
	rename -uid "F8910919-0D45-8DE0-C7CF-369FF0B3BCB1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.75 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5230000019073486;
	setAttr ".specular_anisotropy" 0.070000000298023224;
	setAttr ".transmission" 0.94499999284744263;
	setAttr ".transmission_depth" 0.75;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".coat_roughness" 0.060639999806880951;
	setAttr ".maker" -type "string" "{\"coat\": 0.19, \"composition\": \"Clear moulded pressed ware\", \"family\": \"Glassworks and optics\", \"finish\": \"Gloss with a stippled mould\", \"heightCm\": 14.0, \"key\": \"GlassPressedGlass\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Pressed glass\", \"palette\": [\"65828f\", \"a2bec4\", \"e3ece7\"], \"reliefCm\": 0.23, \"roughMax\": 0.226, \"roughMin\": 0.058, \"source\": \"Pressed glass\", \"specularAnisotropy\": 0.07, \"specularIOR\": 1.523, \"structure\": \"Rounded bosses above shallow flutes\", \"subsurface\": 0.0, \"thicknessCm\": 0.75, \"tools\": [\"bead5x7\", \"flute10\", \"pit21x27\", \"frost129\", \"hatch178@90\"], \"transmission\": 0.945, \"widthCm\": 10.0}";
createNode bump2d -n "TradeGlassPressedGlassStrike";
	rename -uid "78CEE7F1-D14E-38F1-6044-40ACDE6D8EAC";
	setAttr ".bd" 0.23000000417232513;
createNode shadingEngine -n "TradeGlassPressedGlassSG";
	rename -uid "D9275C12-EF4C-7622-F3B8-92810E9A1A57";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "C0F395E2-8B40-E85E-313D-DDA4A65C958F";
createNode polyCube -n "polyCube14";
	rename -uid "9FEDA43C-924A-901D-DA57-13BE0E773195";
	setAttr ".w" 10;
	setAttr ".h" 0.75;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassPressedGlassReading";
	rename -uid "CC65ECA5-9F4D-6D90-5E73-45A33616FEDB";
	setAttr ".i1" -type "float3" 0.24418198 0.2051134 1 ;
createNode ramp -n "TradeGlassGreenBottleGlassBody";
	rename -uid "F84FEAC0-7F4B-1596-8894-A08E1B2DE4B3";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[4].ep" 0.8399999737739563;
	setAttr ".cel[4].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[5].ep" 0.9100000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
createNode place2dTexture -n "TradeGlassGreenBottleGlassBodyLayout";
	rename -uid "B51F0136-164A-8C08-FDE9-8DA31DFFC127";
createNode fractal -n "TradeGlassGreenBottleGlassProcess";
	rename -uid "9CC57A31-0741-95C9-85A5-41848DB1BE3A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassGreenBottleGlassProcessChart";
	rename -uid "B775D0A0-1C42-2D9B-6560-248AC0299F24";
	setAttr ".re" -type "float2" 6 2 ;
createNode ramp -n "TradeGlassGreenBottleGlassProcessGauge";
	rename -uid "2DAF13AD-C042-44D8-EE97-1394793D7596";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassGreenBottleGlassInclusion";
	rename -uid "26778C8C-2247-A0C1-C0AC-69BBBCD76972";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGreenBottleGlassInclusionChart";
	rename -uid "3C7EE3C7-E14C-6B79-6115-B0BE4F9E1DE8";
	setAttr ".re" -type "float2" 28 13 ;
createNode ramp -n "TradeGlassGreenBottleGlassInclusionGauge";
	rename -uid "2413739A-5244-B059-1572-48B1BD6D1686";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode fractal -n "TradeGlassGreenBottleGlassGrain";
	rename -uid "A40F0336-D044-3BE9-BAF0-86883526253F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGreenBottleGlassGrainChart";
	rename -uid "CE91EB10-9547-3FEB-2E60-5BBE1BE0642C";
	setAttr ".re" -type "float2" 163 68 ;
createNode ramp -n "TradeGlassGreenBottleGlassGrainGauge";
	rename -uid "1BF2E953-CB41-899D-C21D-618A3A59DC37";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode ramp -n "TradeGlassGreenBottleGlassEdge";
	rename -uid "7E51AD8F-A748-DC93-EAF1-3DA21F6EFCB0";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.37000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassGreenBottleGlassEdgeLayout";
	rename -uid "CA1CD2D5-A24A-6750-DFF6-B781B536F01D";
	setAttr ".re" -type "float2" 178 1 ;
	setAttr ".r" 2;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode plusMinusAverage -n "TradeGlassGreenBottleGlassChill";
	rename -uid "E3656A1E-6546-255C-5948-EFB79F4484E0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassGreenBottleGlassChill0";
	rename -uid "341833D6-EE40-E0BF-AB2B-0B8739131663";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeGlassGreenBottleGlassChill1";
	rename -uid "69FFA066-2140-9F6D-21C4-31B7B3D511CD";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeGlassGreenBottleGlassGas";
	rename -uid "9EB22321-D74E-0D94-2D18-EE9BF15012BE";
createNode plusMinusAverage -n "TradeGlassGreenBottleGlassMelt";
	rename -uid "D9956433-7C49-0EFF-EEA4-5A8A54390FD7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGreenBottleGlassMelt0";
	rename -uid "04EAAB2F-0846-FA50-DEE9-70BF7EE7A148";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeGlassGreenBottleGlassMelt1";
	rename -uid "15F0736C-5542-C29F-CD3F-448C4301448B";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeGlassGreenBottleGlassMelt2";
	rename -uid "DF5DA8FD-A24C-BBB0-2CB5-2B8A2AB4E70C";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeGlassGreenBottleGlassContact";
	rename -uid "E671E86C-3541-0D1C-E563-DA825A16C748";
createNode plusMinusAverage -n "TradeGlassGreenBottleGlassBearing";
	rename -uid "28B41363-2B4A-F641-0ECC-6B8F266318DF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGreenBottleGlassBearing0";
	rename -uid "3E5B06A1-DD48-DFAD-4C82-5CAA169FF080";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGreenBottleGlassBearing1";
	rename -uid "F0FDA44B-9B48-2C21-3D38-CCBE6593246B";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassGreenBottleGlassBearing2";
	rename -uid "8A3FC0D6-4A43-CFC3-6194-DD950D2CCA5B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassGreenBottleGlassBearing3";
	rename -uid "D15DFACE-8B46-360B-A879-A9929B3FD095";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassGreenBottleGlassProfile";
	rename -uid "A4B3016F-FB4F-1AF2-4AC7-B7A6E71E92FB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGreenBottleGlassProfile0";
	rename -uid "797B42D2-9641-1712-3090-BA908221C57D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassGreenBottleGlassProfile1";
	rename -uid "C0BC4779-5C49-4BBD-A278-92ABAFAF83D8";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassGreenBottleGlassProfile2";
	rename -uid "BDE7753D-924A-0410-F038-179601C706B6";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassGreenBottleGlassBodyColour";
	rename -uid "71EEA17C-C243-17CE-9009-668D71D2589F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGreenBottleGlassBodyColour0";
	rename -uid "1FF9C9FF-9446-91A7-FA45-10914D9E55DB";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassGreenBottleGlassBodyColour1";
	rename -uid "B70678A1-774E-86B6-CFDB-AA87A8285151";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassGreenBottleGlassBodyColour2";
	rename -uid "A2FC7330-994D-09A0-36AE-B7825E2FB888";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassGreenBottleGlassBodyColour3";
	rename -uid "2EADD0D0-6749-4183-F054-C39600165DEC";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassGreenBottleGlassPigment";
	rename -uid "816749EB-DA42-A9F9-A186-F69E1AD4B219";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0080231931 0.025186859 0.010329823 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.049706567 0.12213878 0.019382361 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.24228112 0.31398872 0.061246052 ;
createNode ramp -n "TradeGlassGreenBottleGlassScatter";
	rename -uid "63FF7C0C-DD48-96B7-D72F-34A37F347C02";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.20332 0.20332 0.20332 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.10741 0.10741 0.10741 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.081 0.081 0.081 ;
createNode aiStandardSurface -n "TradeGlassGreenBottleGlass";
	rename -uid "2B0300D9-2346-F67D-337C-C290C78BAB90";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.37 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5240000486373901;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".transmission" 0.92000001668930054;
	setAttr ".transmission_depth" 0.37;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.071299999952316284;
	setAttr ".maker" -type "string" "{\"coat\": 0.08, \"composition\": \"Iron-bearing bottle batch\", \"family\": \"Glassworks and optics\", \"finish\": \"Gloss with stretched seeds\", \"heightCm\": 18.0, \"key\": \"GlassGreenBottleGlass\", \"metalness\": 0.0, \"method\": \"pour\", \"name\": \"Green bottle glass\", \"palette\": [\"162c1a\", \"3f6226\", \"879846\"], \"reliefCm\": 0.068, \"roughMax\": 0.22, \"roughMin\": 0.081, \"source\": \"Green bottle glass\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.524, \"structure\": \"Vertical mould line and uneven wall\", \"subsurface\": 0.0, \"thicknessCm\": 0.37, \"tools\": [\"lap1\", \"cord6x2\", \"blow28x13\", \"pore163x68\", \"rib178@2~.016\"], \"transmission\": 0.92, \"widthCm\": 11.0}";
createNode bump2d -n "TradeGlassGreenBottleGlassStrike";
	rename -uid "BC863E8C-BD40-ADBA-0478-D3BE0D1B33E9";
	setAttr ".bd" 0.068000003695487976;
createNode shadingEngine -n "TradeGlassGreenBottleGlassSG";
	rename -uid "BF4840FC-A648-5E40-9277-C296CBD8790C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "FEBF5FD7-F646-6D98-73D2-B0A78E35F469";
createNode polyCube -n "polyCube15";
	rename -uid "4C8E35EE-4245-34DB-FB5C-5391690A58A6";
	setAttr ".w" 11;
	setAttr ".h" 0.37;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassGreenBottleGlassReading";
	rename -uid "873A4E34-6F4B-35A5-CBE9-2ABC546908E2";
	setAttr ".i1" -type "float3" 0.52706611 0.18346633 1 ;
createNode ramp -n "TradeGlassBrownBottleGlassBody";
	rename -uid "34D15629-5148-8922-5B9E-B682DC9249F3";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassBrownBottleGlassBodyLayout";
	rename -uid "EFFF3E5E-8640-A811-3EF5-4EAF9F4168CA";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassBrownBottleGlassProcess";
	rename -uid "E1AB7935-E448-EABB-989B-4395B464ABB4";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[4].ep" 0.8399999737739563;
	setAttr ".cel[4].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[5].ep" 0.9100000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
createNode place2dTexture -n "TradeGlassBrownBottleGlassProcessLayout";
	rename -uid "92B9CFA7-0342-7E93-1D08-5B9A423E7DC1";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode fractal -n "TradeGlassBrownBottleGlassInclusion";
	rename -uid "58E20893-4E4C-2F34-1168-9AB3924744A2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassBrownBottleGlassInclusionChart";
	rename -uid "BD11E294-514F-30AF-E805-7EAD08A5A85A";
	setAttr ".re" -type "float2" 13 19 ;
createNode ramp -n "TradeGlassBrownBottleGlassInclusionGauge";
	rename -uid "F7F1C247-5F4D-A884-0B44-0BBFEEF8B14B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
createNode fractal -n "TradeGlassBrownBottleGlassGrain";
	rename -uid "5DA8B6B5-124F-51F7-AB98-BB9FFDE579AF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassBrownBottleGlassGrainChart";
	rename -uid "08AFBD0D-6A4D-5058-F7D0-B3ADE8D62EBD";
	setAttr ".re" -type "float2" 168 67 ;
createNode ramp -n "TradeGlassBrownBottleGlassGrainGauge";
	rename -uid "6E61E303-2D4D-A038-5737-C097FD2BF607";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassBrownBottleGlassEdge";
	rename -uid "EA00A967-A941-28EE-4C01-AE94F8D8DD93";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassBrownBottleGlassEdgeLayout";
	rename -uid "20119958-8445-7DE3-F5E0-A3BFD4668CF8";
	setAttr ".re" -type "float2" 134 1 ;
	setAttr ".n" -type "float2" 0.013 0.0094900001 ;
createNode plusMinusAverage -n "TradeGlassBrownBottleGlassDraw";
	rename -uid "E8F7C71F-3043-0655-18CA-C2940EC93AFE";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeGlassBrownBottleGlassDraw0";
	rename -uid "8555489B-FF47-2804-A57C-A79C22FABD91";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeGlassBrownBottleGlassDraw1";
	rename -uid "BD16BD24-0249-F59A-6287-C7A68D10BADD";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeGlassBrownBottleGlassRoller";
	rename -uid "44EDE4F2-EC42-DA17-AD80-70BE32BD883E";
createNode plusMinusAverage -n "TradeGlassBrownBottleGlassRibbon";
	rename -uid "F17DD461-8B4E-A76A-539E-4CBA668ED6C8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassBrownBottleGlassRibbon0";
	rename -uid "498E12F3-A649-CE90-8C82-ED928324261D";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeGlassBrownBottleGlassRibbon1";
	rename -uid "FD642F82-5F42-85BB-3C3B-C5B99C4120A2";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeGlassBrownBottleGlassRibbon2";
	rename -uid "6A8095BC-5D47-ABA1-90C7-E891CAC51507";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeGlassBrownBottleGlassContact";
	rename -uid "AEDCA5C6-E541-C695-D07C-65A90C3C1F2F";
createNode plusMinusAverage -n "TradeGlassBrownBottleGlassBearing";
	rename -uid "E5B2CC44-114F-094E-94E2-C987EC19A055";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassBrownBottleGlassBearing0";
	rename -uid "C54D348C-E84C-FE1B-9332-B58699931E82";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassBrownBottleGlassBearing1";
	rename -uid "5783416F-3F43-371D-2559-0CAF35764D9D";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassBrownBottleGlassBearing2";
	rename -uid "0E7052AA-BF4C-C035-FBAF-9EA103C31D14";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassBrownBottleGlassBearing3";
	rename -uid "6C87FEE0-C54A-61EC-6318-86A5CF467E98";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassBrownBottleGlassProfile";
	rename -uid "F59EAFEC-BC4D-F2A0-D080-85BB2CABC06D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassBrownBottleGlassProfile0";
	rename -uid "D18498E0-2D4C-4438-F6FA-EFA9751F78E1";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassBrownBottleGlassProfile1";
	rename -uid "279F8564-C643-6AB3-1B4E-04BB6DB247A7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassBrownBottleGlassProfile2";
	rename -uid "6E358E46-C247-C15B-E3D2-D280ECFC3B4E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassBrownBottleGlassBodyColour";
	rename -uid "B8A90DE7-CA46-6426-0A3B-A2B93352D684";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassBrownBottleGlassBodyColour0";
	rename -uid "0E1B16DD-A645-7875-A96A-75AE1D31D1DD";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassBrownBottleGlassBodyColour1";
	rename -uid "4C4C9710-374F-4B94-F126-14AD8E3B8B92";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassBrownBottleGlassBodyColour2";
	rename -uid "8AC123D6-0544-C673-1C99-03A4CB1BC52B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassBrownBottleGlassBodyColour3";
	rename -uid "1F21EB9B-D443-8FEE-A3F2-13B48E3E7ED1";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassBrownBottleGlassPigment";
	rename -uid "E89BA0A7-4E4B-0188-7F34-4BB16D349FCC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.031896032 0.0065120906 0.0018211619 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.14995979 0.035601314 0.0056053917 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.46207699 0.20863687 0.038204372 ;
createNode ramp -n "TradeGlassBrownBottleGlassScatter";
	rename -uid "BC493D1B-624F-9381-D9EC-A3824DD8DFCD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.236 0.236 0.236 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.097999997 0.097999997 0.097999997 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode aiStandardSurface -n "TradeGlassBrownBottleGlass";
	rename -uid "A208A2BD-7943-5110-3A4D-999BBFB59C18";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.42 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.23999999463558197;
	setAttr ".transmission" 0.9100000262260437;
	setAttr ".transmission_depth" 0.42;
	setAttr ".coat" 0.090000003576278687;
	setAttr ".coat_roughness" 0.066399998962879181;
	setAttr ".maker" -type "string" "{\"coat\": 0.09, \"composition\": \"Amber bottle glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Oxidised amber melt colour\", \"heightCm\": 19.0, \"key\": \"GlassBrownBottleGlass\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Brown bottle glass\", \"palette\": [\"321306\", \"6c3511\", \"b57e37\"], \"reliefCm\": 0.083, \"roughMax\": 0.26, \"roughMin\": 0.06, \"source\": \"Brown bottle glass\", \"specularAnisotropy\": 0.24, \"specularIOR\": 1.519, \"structure\": \"Rolled heel and longitudinal mould rib\", \"subsurface\": 0.0, \"thicknessCm\": 0.42, \"tools\": [\"roll2@90\", \"lap2~.009\", \"fleck13x19\", \"blow168x67\", \"file134~.013\"], \"transmission\": 0.91, \"widthCm\": 12.0}";
createNode bump2d -n "TradeGlassBrownBottleGlassStrike";
	rename -uid "FDF88EC1-5141-A344-C6AA-AC9BF4D48424";
	setAttr ".bd" 0.082999996840953827;
createNode shadingEngine -n "TradeGlassBrownBottleGlassSG";
	rename -uid "B977EEE9-0C4E-B537-CD7E-02814E4F76DE";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "A2B8F62C-B44E-437F-D559-CBA91EE9895D";
createNode polyCube -n "polyCube16";
	rename -uid "53802B01-7C4D-34D0-0E2E-CDA86FCFF731";
	setAttr ".w" 12;
	setAttr ".h" 0.42;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassBrownBottleGlassReading";
	rename -uid "46B48B96-5B4C-C84F-53CC-79A82A8140E1";
	setAttr ".i1" -type "float3" 0.48871315 0.18069398 1 ;
createNode ramp -n "TradeGlassMirroredGlassBody";
	rename -uid "C3DB97F5-534E-DE54-821B-7F8DCF83D723";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassMirroredGlassBodyLayout";
	rename -uid "7CF9A4E4-D24F-3B5F-A7C3-9EA084A8C55D";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeGlassMirroredGlassProcess";
	rename -uid "EA5B3295-1048-40F6-0E6E-CE99AC8314C2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassMirroredGlassProcessChart";
	rename -uid "2B21EAB5-BE4C-6D0E-A559-CEAF36C45E68";
	setAttr ".re" -type "float2" 4 6 ;
createNode ramp -n "TradeGlassMirroredGlassProcessGauge";
	rename -uid "3E11DF34-134F-7B4B-4DC6-90A428D069A4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassMirroredGlassInclusion";
	rename -uid "3F262228-4341-6C25-CB54-AB8517077C36";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassMirroredGlassInclusionChart";
	rename -uid "A7042E81-5545-DD69-5798-0DB5A4931D70";
	setAttr ".re" -type "float2" 18 11 ;
createNode ramp -n "TradeGlassMirroredGlassInclusionGauge";
	rename -uid "EC447BD9-F243-81B2-3CEF-93A04FF785E9";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.18999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.40000000596046448;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.28 0.28 0.28 ;
createNode ramp -n "TradeGlassMirroredGlassGrain";
	rename -uid "0533EF27-9247-38FA-A77D-6EB78B9CD322";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassMirroredGlassGrainLayout";
	rename -uid "D30A2631-7E46-5D95-7065-0085DDF836C4";
	setAttr ".re" -type "float2" 101 83 ;
createNode fractal -n "TradeGlassMirroredGlassEdge";
	rename -uid "9D1B7AED-424F-11E4-7FE1-B69B8B75D28A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassMirroredGlassEdgeChart";
	rename -uid "E27D50CD-F84A-BF73-DC0C-E2AD0486715A";
	setAttr ".re" -type "float2" 221 221 ;
createNode ramp -n "TradeGlassMirroredGlassEdgeGauge";
	rename -uid "6A3A3943-6E45-2A7D-C2F6-EE93C8AFEF59";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
createNode ramp -n "TradeGlassMirroredGlassCover";
	rename -uid "030820B0-5047-8058-A8B0-49A94D1C4D09";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.075000003 0.075000003 0.075000003 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.40999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.76999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
createNode plusMinusAverage -n "TradeGlassMirroredGlassRaisedCoat";
	rename -uid "9BF0C133-254A-D63E-83AA-549325D8619D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassMirroredGlassRaisedCoat0";
	rename -uid "A06E75EB-CD48-25AA-929A-D9841F64EC4E";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeGlassMirroredGlassRaisedCoat1";
	rename -uid "3C365D4B-6144-3EBF-2CEC-04AA6D179F1B";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeGlassMirroredGlassRaisedCoat2";
	rename -uid "CC4F927A-B546-8B00-4ADA-4797ED2567F7";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeGlassMirroredGlassRaisedCoat3";
	rename -uid "76A400F6-0D4C-A788-9B3D-E2A55B943677";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeGlassMirroredGlassGround";
	rename -uid "E846874C-E84E-748E-DA2A-248B37DE190A";
createNode blendColors -n "TradeGlassMirroredGlassContact";
	rename -uid "ECF3C313-1B40-4EF5-6FBF-1C840C897D72";
createNode plusMinusAverage -n "TradeGlassMirroredGlassBearing";
	rename -uid "B3DBB9E6-C04F-2060-5776-588A7C8AAC0A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassMirroredGlassBearing0";
	rename -uid "ED62357E-854A-D0D0-FC27-B5BA82E12CD2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassMirroredGlassBearing1";
	rename -uid "A3AD02AE-A441-C536-8832-4F9EF84800C2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassMirroredGlassBearing2";
	rename -uid "F64B04A2-7944-CC9C-96EA-7EABCD6B5211";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassMirroredGlassBearing3";
	rename -uid "FBBA6E89-E044-7E98-659D-199FFBCC7A60";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassMirroredGlassProfile";
	rename -uid "F1AAF5A9-464E-28A8-3DCC-94801497786A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassMirroredGlassProfile0";
	rename -uid "58C09EA1-A645-14E1-7800-E6ABD84759D4";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassMirroredGlassProfile1";
	rename -uid "A5F76AC8-0A43-E47E-C2BB-35B6FB92DF1D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassMirroredGlassProfile2";
	rename -uid "F3C7EA8A-1746-AD7F-9293-C790BE6492F4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassMirroredGlassBodyColour";
	rename -uid "F8D4B22E-6242-4E63-E875-4599D76B06BA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassMirroredGlassBodyColour0";
	rename -uid "CE0228DC-DF49-6562-41C4-65BBE4EE2CDB";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassMirroredGlassBodyColour1";
	rename -uid "9D52B367-284B-82CB-087A-E793B8DE1D40";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassMirroredGlassBodyColour2";
	rename -uid "F2F59D82-2146-9532-9B27-B5995CF09295";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassMirroredGlassBodyColour3";
	rename -uid "D7CB133F-4E4E-E7DD-E4C7-54851D8C17B7";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassMirroredGlassPigment";
	rename -uid "A81BC853-4B48-944A-CA29-17A2C9359006";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.15592647 0.18116425 0.15592647 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.49693298 0.53947949 0.50288647 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.76815116 0.81484658 0.78353781 ;
createNode ramp -n "TradeGlassMirroredGlassScatter";
	rename -uid "2DEC0597-D548-12CF-6FB6-04A09E05714B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.11728 0.11728 0.11728 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.04414 0.04414 0.04414 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.024 0.024 0.024 ;
createNode aiStandardSurface -n "TradeGlassMirroredGlass";
	rename -uid "690706CC-8242-D2CD-5E5E-89880F33A333";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 20 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.71 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.070000000298023224;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 0.71;
	setAttr ".coat" 0.74000000953674316;
	setAttr ".coat_roughness" 0.03020000085234642;
	setAttr ".maker" -type "string" "{\"coat\": 0.74, \"composition\": \"Plate over opaque tin amalgam reflector\", \"family\": \"Glassworks and optics\", \"finish\": \"Specular cold foil\", \"heightCm\": 20.0, \"key\": \"GlassMirroredGlass\", \"metalness\": 0.94, \"method\": \"layer\", \"name\": \"Mirrored glass\", \"palette\": [\"6e766e\", \"bbc2bc\", \"e3e9e5\"], \"reliefCm\": 0.0039, \"roughMax\": 0.13, \"roughMin\": 0.024, \"source\": \"Mirrored glass\", \"specularAnisotropy\": 0.07, \"specularIOR\": 1.519, \"structure\": \"Polished front over irregular backing\", \"subsurface\": 0.0, \"thicknessCm\": 0.71, \"tools\": [\"roll2@90\", \"swell4x6\", \"scale18x11\", \"ring101x83\", \"fleck221\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradeGlassMirroredGlassStrike";
	rename -uid "9F8FDD89-0A42-B77F-77FB-4CABD8B37F73";
	setAttr ".bd" 0.0038999998942017555;
createNode shadingEngine -n "TradeGlassMirroredGlassSG";
	rename -uid "B176B873-7349-AE0E-8D78-7BAA61051E3B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "F461D99A-4C49-4653-D8CA-AAB51E3E9E2D";
createNode polyCube -n "polyCube17";
	rename -uid "CC9314B9-9745-58B4-DA43-DCA604EBE589";
	setAttr ".w" 14;
	setAttr ".h" 0.71;
	setAttr ".d" 20;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassMirroredGlassReading";
	rename -uid "4B1993FE-4447-76D3-3D0F-36912AE3E446";
	setAttr ".i1" -type "float3" 0.50147152 0.056531742 1 ;
createNode fractal -n "TradeGlassSilveredGlassBody";
	rename -uid "434FC9AB-6E40-3D54-1646-CB9D3C4B1210";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassSilveredGlassBodyChart";
	rename -uid "D6298DCB-7640-46A8-0EB9-1492D0B6429C";
	setAttr ".re" -type "float2" 4 3 ;
createNode ramp -n "TradeGlassSilveredGlassBodyGauge";
	rename -uid "2776EF3E-EB4C-23E5-0E5C-1785C066CAD8";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassSilveredGlassProcess";
	rename -uid "D89B95FB-CD46-417D-D343-F5ACCB974435";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassSilveredGlassProcessChart";
	rename -uid "DD46782A-8A47-819C-0327-2D9F27345EA0";
	setAttr ".re" -type "float2" 6 9 ;
createNode ramp -n "TradeGlassSilveredGlassProcessGauge";
	rename -uid "974A8FE1-6A40-BFEF-C071-98BDF0514C8A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassSilveredGlassInclusion";
	rename -uid "D425FA6C-7747-3829-FFF6-DE96EE02AF21";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassSilveredGlassInclusionChart";
	rename -uid "7ADADD42-584B-0113-4A64-6185D9FD1906";
	setAttr ".re" -type "float2" 23 31 ;
createNode ramp -n "TradeGlassSilveredGlassInclusionGauge";
	rename -uid "01223B52-A949-F73E-0579-80BC384B01EE";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.69999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode fractal -n "TradeGlassSilveredGlassGrain";
	rename -uid "3339EE83-3542-C152-05E4-D08ECF0774B2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassSilveredGlassGrainChart";
	rename -uid "3CE3FB2E-CD46-2E38-A953-1EBF54C46D85";
	setAttr ".re" -type "float2" 113 113 ;
createNode ramp -n "TradeGlassSilveredGlassGrainGauge";
	rename -uid "D61B9253-2F44-7FC6-34F2-46AC5B0DEF84";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode fractal -n "TradeGlassSilveredGlassEdge";
	rename -uid "00A4B1DC-C545-B933-5ED2-F4913B86E03F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassSilveredGlassEdgeChart";
	rename -uid "D2E9D565-DB4E-0C50-676D-C0B8E4E66766";
	setAttr ".re" -type "float2" 361 361 ;
createNode ramp -n "TradeGlassSilveredGlassEdgeGauge";
	rename -uid "A469D99C-B040-E4A0-BAAF-3A9A593ECDB9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode ramp -n "TradeGlassSilveredGlassPlatelet";
	rename -uid "F14417BC-B14C-8EFE-B494-739C20416B98";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.79000002145767212;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode blendColors -n "TradeGlassSilveredGlassFlakes";
	rename -uid "855C363A-3142-636A-ED29-45968EB4C45A";
createNode plusMinusAverage -n "TradeGlassSilveredGlassSpecimen";
	rename -uid "42F86011-B640-9156-DCE8-318F8861631C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassSilveredGlassSpecimen0";
	rename -uid "AFE8A884-7445-3888-4CB8-BE9FD0C55B52";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeGlassSilveredGlassSpecimen1";
	rename -uid "A1A74B3C-6840-0CCF-9738-5B9C964E3A33";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeGlassSilveredGlassSpecimen2";
	rename -uid "152AE201-C643-98F2-9E36-6CBAF3ED4153";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeGlassSilveredGlassContact";
	rename -uid "2BB9825F-0A45-D5A5-151C-94B2A98C6027";
createNode plusMinusAverage -n "TradeGlassSilveredGlassBearing";
	rename -uid "C378326D-C046-45FB-52C5-F6ABB9DCA2B0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassSilveredGlassBearing0";
	rename -uid "CF9DA053-CE42-A117-05CB-2888DE8E7CFA";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassSilveredGlassBearing1";
	rename -uid "53864ACB-8046-79BB-78E1-AA96C12FC988";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassSilveredGlassBearing2";
	rename -uid "82372E13-9143-FB19-C2B0-00A60897470C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassSilveredGlassBearing3";
	rename -uid "4F3B16DD-5D4F-56A7-D073-9E92DE6D2F43";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassSilveredGlassProfile";
	rename -uid "DFAC2CF5-474F-FFD3-BE63-8A99463E8DCF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassSilveredGlassProfile0";
	rename -uid "A71D5928-5E49-64F7-1EED-45969F9AEC02";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassSilveredGlassProfile1";
	rename -uid "AB3F90DD-6549-4F00-9CC4-38A6542F1210";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassSilveredGlassProfile2";
	rename -uid "9022FE3C-E74B-D149-1C15-778E945281FC";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassSilveredGlassBodyColour";
	rename -uid "B07898C8-8042-35BE-F604-F1B83EF2D144";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassSilveredGlassBodyColour0";
	rename -uid "13D3EE3A-0A45-308C-7AF2-6B901C6BCED9";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassSilveredGlassBodyColour1";
	rename -uid "625977D1-364D-BE19-3750-DEB65DD81A1E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassSilveredGlassBodyColour2";
	rename -uid "8A624E31-6140-A2E0-48AA-B6B76EC1B805";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassSilveredGlassBodyColour3";
	rename -uid "42BBD218-1B4C-EA05-BA34-8EB725174DEE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassSilveredGlassPigment";
	rename -uid "D7856F2F-8541-C916-2C88-FD82D568AF82";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.20155625 0.18447499 0.16202937 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.54572445 0.51491767 0.46207699 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.88792312 0.838799 0.73791039 ;
createNode ramp -n "TradeGlassSilveredGlassScatter";
	rename -uid "848CC9DA-7849-97D0-953D-CBBC6AA71BA6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.106 0.106 0.106 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.095559999 0.095559999 0.095559999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.035530001 0.035530001 0.035530001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
createNode aiStandardSurface -n "TradeGlassSilveredGlass";
	rename -uid "9E53004B-DC4F-9C0B-02FB-34A2236E4373";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.58 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5219999551773071;
	setAttr ".specular_anisotropy" 0.045000001788139343;
	setAttr ".metalness" 0.98000001907348633;
	setAttr ".transmission_depth" 0.58;
	setAttr ".coat" 0.82999998331069946;
	setAttr ".coat_roughness" 0.024340000003576279;
	setAttr ".maker" -type "string" "{\"coat\": 0.83, \"composition\": \"Silver film on clear plate\", \"family\": \"Glassworks and optics\", \"finish\": \"Bright silver with fine granulation\", \"heightCm\": 18.0, \"key\": \"GlassSilveredGlass\", \"metalness\": 0.98, \"method\": \"flake\", \"name\": \"Silvered glass\", \"palette\": [\"7c7770\", \"c3beb5\", \"f2ecdf\"], \"reliefCm\": 0.0025, \"roughMax\": 0.106, \"roughMin\": 0.019, \"source\": \"Silvered glass\", \"specularAnisotropy\": 0.045, \"specularIOR\": 1.522, \"structure\": \"Wet-deposited metal below a protective skin\", \"subsurface\": 0.0, \"thicknessCm\": 0.58, \"tools\": [\"swell4x3\", \"cord6x9\", \"rind23x31\", \"pore113\", \"dust361\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradeGlassSilveredGlassStrike";
	rename -uid "09A5DD4E-E94A-C7E7-F4F4-47893D79CF7B";
	setAttr ".bd" 0.0024999999441206455;
createNode shadingEngine -n "TradeGlassSilveredGlassSG";
	rename -uid "21D0D494-8343-FC09-C236-B88C07CC43A9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "B5239F82-3145-FFBA-8B39-2489E94AE0CF";
createNode polyCube -n "polyCube18";
	rename -uid "4F480474-B947-93AB-B1DB-C2953360ED5A";
	setAttr ".w" 12;
	setAttr ".h" 0.58;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassSilveredGlassReading";
	rename -uid "3BC37659-404C-CA9F-31EC-13A6A2356C1F";
	setAttr ".i1" -type "float3" 0.66727209 0.055499133 1 ;
createNode ramp -n "TradeGlassFlintOpticalGlassBody";
	rename -uid "928C782F-8143-C41C-5423-6ABB83FEF8D2";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassFlintOpticalGlassBodyLayout";
	rename -uid "A53FDF28-3E4F-CA76-08B0-5791883D09B3";
createNode ramp -n "TradeGlassFlintOpticalGlassProcess";
	rename -uid "22D33F3D-AF4D-80CB-6F8F-15AF9B579710";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassFlintOpticalGlassProcessLayout";
	rename -uid "1EFBF452-5F40-704F-1FD8-1C9468659B1B";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" -24.000000000000004;
	setAttr ".n" -type "float2" 0.026000001 0.01898 ;
createNode fractal -n "TradeGlassFlintOpticalGlassInclusion";
	rename -uid "96E80AD0-7D40-FA49-3899-03BC477403C4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassFlintOpticalGlassInclusionChart";
	rename -uid "8ED2A49B-2441-C9C0-EAC5-E29B14E79FD6";
	setAttr ".re" -type "float2" 17 4 ;
createNode ramp -n "TradeGlassFlintOpticalGlassInclusionGauge";
	rename -uid "F4747164-714B-003C-0D8B-2E8676CB5406";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode ramp -n "TradeGlassFlintOpticalGlassGrain";
	rename -uid "69F975B7-F047-141A-AEDE-F493358BB811";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[5].ep" 0.6600000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[6].ep" 0.76999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode place2dTexture -n "TradeGlassFlintOpticalGlassGrainLayout";
	rename -uid "50BEABAC-0E4E-4A49-D741-C5BB70AB0203";
	setAttr ".re" -type "float2" 97 103 ;
createNode ramp -n "TradeGlassFlintOpticalGlassEdge";
	rename -uid "9FEC4BA2-B64E-2C67-6188-F5A5525B67B4";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassFlintOpticalGlassEdgeLayout";
	rename -uid "FCE9DF3A-B849-4CF0-9606-99B44C9DE5B5";
	setAttr ".re" -type "float2" 291 1 ;
	setAttr ".r" 67;
createNode ramp -n "TradeGlassFlintOpticalGlassPolisher";
	rename -uid "EC2F9E03-694D-6901-40AA-1980AFFA1837";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode plusMinusAverage -n "TradeGlassFlintOpticalGlassFacet";
	rename -uid "31B3B792-FE44-30FD-D555-D999AB15397A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassFlintOpticalGlassFacet0";
	rename -uid "29620245-DA46-BAF7-040F-BE963CE3A27A";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeGlassFlintOpticalGlassFacet1";
	rename -uid "B3ED89D5-B041-657F-8F11-4CA1DA179CB8";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassFlintOpticalGlassFacet2";
	rename -uid "E7EB5FB2-6442-2A41-E83C-11943B8AEEF9";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeGlassFlintOpticalGlassGleam";
	rename -uid "E705EC76-4A4F-83F4-2BA6-778C3949A4BF";
createNode blendColors -n "TradeGlassFlintOpticalGlassContact";
	rename -uid "547F69C6-B243-7F2B-AC24-1BAEBE0D6158";
createNode plusMinusAverage -n "TradeGlassFlintOpticalGlassBearing";
	rename -uid "26F1E674-F541-6177-6572-D6ABA181A572";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassFlintOpticalGlassBearing0";
	rename -uid "44426A21-5A43-89DA-D78E-3EA473AC1D7E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassFlintOpticalGlassBearing1";
	rename -uid "6B2E832E-2741-FC6A-1B4E-4EA84C990192";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassFlintOpticalGlassBearing2";
	rename -uid "D05C911A-C441-4465-EB94-048051190BCC";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassFlintOpticalGlassBearing3";
	rename -uid "EB8FC67D-AD41-C68A-B445-E7A320E0C746";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassFlintOpticalGlassProfile";
	rename -uid "C959F3BF-DA44-673E-3633-29A4F01CB41A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassFlintOpticalGlassProfile0";
	rename -uid "DA2D6DB1-FA49-8B72-E12D-6295C4F25883";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassFlintOpticalGlassProfile1";
	rename -uid "6AF234F2-6C49-7F29-E411-08946509BEAF";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassFlintOpticalGlassProfile2";
	rename -uid "EAAA4FA1-964D-B747-FDC2-9A9B338B0C3B";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassFlintOpticalGlassBodyColour";
	rename -uid "A75F8BB1-974C-6C17-A9D5-0C9AE58A267B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassFlintOpticalGlassBodyColour0";
	rename -uid "ED286C15-6C47-B7B2-2A76-0CBB15F28243";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassFlintOpticalGlassBodyColour1";
	rename -uid "30F1DB5B-8341-129B-45E1-C48C6679112E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassFlintOpticalGlassBodyColour2";
	rename -uid "74DEC93D-F343-9B93-A2BB-50BBB624533F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassFlintOpticalGlassBodyColour3";
	rename -uid "B130A1F4-5244-D3D1-A0F5-7AA09EC1A290";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassFlintOpticalGlassPigment";
	rename -uid "482AE0C1-C94E-5846-E3CA-76979ECD2090";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.30054379 0.34670407 0.42869049 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.56471151 0.63759685 0.73791039 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81484658 0.89626938 0.95597333 ;
createNode ramp -n "TradeGlassFlintOpticalGlassScatter";
	rename -uid "A5881B53-1B45-C803-C4C3-DEA742061382";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.052999999 0.052999999 0.052999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.048080001 0.048080001 0.048080001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.019789999 0.019789999 0.019789999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.012 0.012 0.012 ;
createNode aiStandardSurface -n "TradeGlassFlintOpticalGlass";
	rename -uid "5E6DCE97-0C40-D9AB-C942-FA80AFAB4034";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.6 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6200000047683716;
	setAttr ".specular_anisotropy" 0.079999998211860657;
	setAttr ".transmission" 0.99699997901916504;
	setAttr ".transmission_depth" 1.6;
	setAttr ".coat_roughness" 0.013419999741017818;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Dense lead flint disc\", \"family\": \"Glassworks and optics\", \"finish\": \"Pitch polished using fine rouge\", \"heightCm\": 8.0, \"key\": \"GlassFlintOpticalGlass\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Flint optical glass\", \"palette\": [\"959faf\", \"c6d1df\", \"e9f3fa\"], \"reliefCm\": 0.00056, \"roughMax\": 0.053, \"roughMin\": 0.012, \"source\": \"Flint optical glass\", \"specularAnisotropy\": 0.08, \"specularIOR\": 1.62, \"structure\": \"Slumped blank with faint melt striae\", \"subsurface\": 0.0, \"thicknessCm\": 1.6, \"tools\": [\"ring1\", \"fly3@-24~.026\", \"cord17x4\", \"eye97x103\", \"file291@67\"], \"transmission\": 0.997, \"widthCm\": 8.0}";
createNode bump2d -n "TradeGlassFlintOpticalGlassStrike";
	rename -uid "E8A7EB05-D549-8FA7-7D46-07B8604FBAEC";
	setAttr ".bd" 0.00056000001495704055;
createNode shadingEngine -n "TradeGlassFlintOpticalGlassSG";
	rename -uid "6A1670EC-924F-99CC-F815-B0BD9A9C39B6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "A0B0C59C-984C-2FC3-07B1-2AB4155129F1";
createNode polyCube -n "polyCube19";
	rename -uid "F37A6083-F049-D009-209F-5AA598EA111F";
	setAttr ".w" 8;
	setAttr ".h" 1.6;
	setAttr ".d" 8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassFlintOpticalGlassReading";
	rename -uid "9FB8D057-2849-A4C2-4D83-FF9C45ACEE0C";
	setAttr ".i1" -type "float3" 0.46907628 0.037471376 1 ;
createNode ramp -n "TradeGlassGlassPasteBody";
	rename -uid "F26187C8-A944-C366-140D-A5A851625C99";
	setAttr ".t" 1;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassGlassPasteBodyLayout";
	rename -uid "8E0F4C64-2245-9B18-3B4F-9EAF04CFBA2B";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 31;
createNode ramp -n "TradeGlassGlassPasteProcess";
	rename -uid "25EF7A03-2443-DC44-07DF-1C945CFA55D5";
	setAttr ".t" 1;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassGlassPasteProcessLayout";
	rename -uid "E8002826-2C43-E511-01CE-32AE20C31059";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" -34;
createNode fractal -n "TradeGlassGlassPasteInclusion";
	rename -uid "DF3AA7EC-4D4D-9A41-9E06-27BC5EABEDF7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGlassPasteInclusionChart";
	rename -uid "4BE2FF4B-C845-4D5B-A98F-42B29E7D20DD";
	setAttr ".re" -type "float2" 13 12 ;
createNode ramp -n "TradeGlassGlassPasteInclusionGauge";
	rename -uid "CECA1EE0-2343-BF9E-0AE4-3DB2C7747817";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassGlassPasteGrain";
	rename -uid "618CE10E-6544-9DB4-17EB-D099FF06C7A7";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassGlassPasteGrainLayout";
	rename -uid "9CF8C447-A947-DF69-DBF1-6285E8BF415A";
	setAttr ".re" -type "float2" 96 1 ;
	setAttr ".r" 59.000000000000007;
createNode fractal -n "TradeGlassGlassPasteEdge";
	rename -uid "8B2EFC93-0A45-61A2-F7A8-349CF37ADC63";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGlassPasteEdgeChart";
	rename -uid "492E61F9-E24A-8E59-EB3D-DF8FF4BE658C";
	setAttr ".re" -type "float2" 165 165 ;
createNode ramp -n "TradeGlassGlassPasteEdgeGauge";
	rename -uid "AA8F7D38-8C4E-57D9-D2E1-2BB43324820E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode ramp -n "TradeGlassGlassPastePress";
	rename -uid "D204FFE5-ED40-CFF8-25C9-C4B4D075DDE0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "TradeGlassGlassPasteImpression";
	rename -uid "7C92C22F-4D4B-2F01-A9CD-6B9AC1378A01";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGlassPasteImpression0";
	rename -uid "8A0C275A-8547-9D8D-4F07-D989A89CB373";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeGlassGlassPasteImpression1";
	rename -uid "D3FEC4C7-E343-0C1A-CE74-26964827F39B";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeGlassGlassPasteImpression2";
	rename -uid "0883C646-FC44-14F4-BD5F-C4ABD40250A2";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeGlassGlassPasteVent";
	rename -uid "88DA2456-3F47-A0B9-F58F-7F97C8BFDE27";
createNode blendColors -n "TradeGlassGlassPasteContact";
	rename -uid "F9077726-1843-97F5-E097-119AA5DDDFF5";
createNode plusMinusAverage -n "TradeGlassGlassPasteBearing";
	rename -uid "59CB277D-B94E-DF6E-549A-D3AE30C1F779";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGlassPasteBearing0";
	rename -uid "1B67D0F3-6943-252E-7C5F-3C8AF78AFC63";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGlassPasteBearing1";
	rename -uid "FA117251-4143-32FA-9AD8-D1BDA88C48B3";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassGlassPasteBearing2";
	rename -uid "D4E2A336-6B4D-2C84-6026-CFB33961776B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassGlassPasteBearing3";
	rename -uid "96A6E4B1-A147-4031-BBB3-FAB2B71303DC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassGlassPasteProfile";
	rename -uid "6DEC15F7-4B4D-ED14-D922-1B8673E9B967";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGlassPasteProfile0";
	rename -uid "CD07C538-5547-A713-5EEE-0BAD9A37FA96";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassGlassPasteProfile1";
	rename -uid "7ACFD812-034D-73BE-DA09-27BD196D5B2C";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassGlassPasteProfile2";
	rename -uid "8EC78F8A-4D4F-B78C-5C8B-D49EAA197833";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassGlassPasteBodyColour";
	rename -uid "5664E860-2144-D292-B50C-70B237D3491F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGlassPasteBodyColour0";
	rename -uid "7DDEAA9F-4240-A588-CEC8-0AB7C1FA4A4C";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassGlassPasteBodyColour1";
	rename -uid "8598E3D1-F84B-88C5-75E3-AF85E3137036";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassGlassPasteBodyColour2";
	rename -uid "4CC2B7A9-BF43-4F12-8855-CFA42093B328";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassGlassPasteBodyColour3";
	rename -uid "B0BF52F4-634A-E759-D747-5BBE666C5D1D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassGlassPastePigment";
	rename -uid "3F5BCCBE-2342-A95B-A0ED-04A710B31B3E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.01850022 0.0074990322 0.02121901 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.17464741 0.043735031 0.097587347 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.55201143 0.24228112 0.35153261 ;
createNode ramp -n "TradeGlassGlassPasteScatter";
	rename -uid "CE66A927-4546-8ED2-6316-37925E5706AB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.169 0.169 0.169 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.15436 0.15436 0.15436 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.070179999 0.070179999 0.070179999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.046999998 0.046999998 0.046999998 ;
createNode aiStandardSurface -n "TradeGlassGlassPaste";
	rename -uid "10400059-FA49-3833-EA13-72931D4BFCA9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.69 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6100000143051147;
	setAttr ".specular_anisotropy" 0.12999999523162842;
	setAttr ".transmission" 0.77999997138977051;
	setAttr ".transmission_depth" 0.69;
	setAttr ".subsurface" 0.045000001788139343;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.10999999940395355;
	setAttr ".coat_roughness" 0.04715999960899353;
	setAttr ".maker" -type "string" "{\"coat\": 0.11, \"composition\": \"Lead potash imitation gem glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Bright facets and small trapped bubbles\", \"heightCm\": 2.9, \"key\": \"GlassGlassPaste\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Glass paste\", \"palette\": [\"251528\", \"743b58\", \"c487a0\"], \"reliefCm\": 0.24, \"roughMax\": 0.169, \"roughMin\": 0.047, \"source\": \"Glass paste\", \"specularAnisotropy\": 0.13, \"specularIOR\": 1.61, \"structure\": \"Pressed into a grooved die\", \"subsurface\": 0.045, \"thicknessCm\": 0.69, \"tools\": [\"step3@31\", \"tooth3@-34\", \"blow13x12\", \"file96@59\", \"dust165\"], \"transmission\": 0.78, \"widthCm\": 2.7}";
createNode bump2d -n "TradeGlassGlassPasteStrike";
	rename -uid "18E8D51F-D446-571A-7E9E-E382F92E16C8";
	setAttr ".bd" 0.23999999463558197;
createNode shadingEngine -n "TradeGlassGlassPasteSG";
	rename -uid "3DD75AB1-484A-B60C-C072-5F92827AF4E6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "3C56B786-6841-D114-2AF8-E78EDCA7681B";
createNode polyCube -n "polyCube20";
	rename -uid "A275213D-F845-EABE-2A92-BC8D3FA817A7";
	setAttr ".w" 2.7;
	setAttr ".h" 0.69;
	setAttr ".d" 2.9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassGlassPasteReading";
	rename -uid "4FC441C2-C94B-5262-8B84-D5A4DD7B1D3D";
	setAttr ".i1" -type "float3" 0.72734171 0.078066714 1 ;
createNode ramp -n "TradeGlassGlassBeadsBody";
	rename -uid "83804739-A949-9F72-8D82-9F8C2432088F";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[5].ep" 0.6600000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[6].ep" 0.76999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode place2dTexture -n "TradeGlassGlassBeadsBodyLayout";
	rename -uid "09D4C13E-884E-D633-B554-AAA329557A3C";
	setAttr ".re" -type "float2" 6 5 ;
createNode ramp -n "TradeGlassGlassBeadsProcess";
	rename -uid "39D12B6E-7242-DE55-4B11-B5A6B95F307F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[4].ep" 0.85000002384185791;
	setAttr ".cel[4].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "TradeGlassGlassBeadsProcessLayout";
	rename -uid "86A3EBAE-4643-376F-8561-758CBAE0E975";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeGlassGlassBeadsInclusion";
	rename -uid "16A61F90-FC42-EFE9-2C00-CFACB1A36B3F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassGlassBeadsInclusionChart";
	rename -uid "BE7BB10A-2242-16F2-FBF4-F1B7433F7F3F";
	setAttr ".re" -type "float2" 14 8 ;
createNode ramp -n "TradeGlassGlassBeadsInclusionGauge";
	rename -uid "7B76F778-A04F-BB7F-EF3C-5A93402AFFD5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode ramp -n "TradeGlassGlassBeadsGrain";
	rename -uid "7B76CCC3-1343-F948-1FD9-DDAA3939AFCC";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.37000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassGlassBeadsGrainLayout";
	rename -uid "603951FD-684C-DAAA-F86D-BA8BA6AE4E08";
	setAttr ".re" -type "float2" 113 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode fractal -n "TradeGlassGlassBeadsEdge";
	rename -uid "239507BF-E74C-3AD2-491C-F98A05FE1A0B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassGlassBeadsEdgeChart";
	rename -uid "982069C1-5145-1F57-8EC2-3E8AD839B6F8";
	setAttr ".re" -type "float2" 182 182 ;
createNode ramp -n "TradeGlassGlassBeadsEdgeGauge";
	rename -uid "B282C787-6F43-A7BE-90B0-0484067730A0";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode ramp -n "TradeGlassGlassBeadsPress";
	rename -uid "4EF52A46-714D-F18E-8D8E-B3A49B615617";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "TradeGlassGlassBeadsImpression";
	rename -uid "02736009-6548-DDF2-6042-219748A22E80";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGlassBeadsImpression0";
	rename -uid "5605D1E8-764E-563F-BD9D-F58A22B0556D";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeGlassGlassBeadsImpression1";
	rename -uid "A741615E-3741-0E08-9D29-17B38F1E4054";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeGlassGlassBeadsImpression2";
	rename -uid "EDF96FD4-F745-CCE0-3ED7-7BA583EADCDE";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeGlassGlassBeadsVent";
	rename -uid "7F61E134-574C-9DBA-44EC-F6B3D7EC92F0";
createNode blendColors -n "TradeGlassGlassBeadsContact";
	rename -uid "4F5A0D0C-4B4A-83C5-3C4C-6DA5BFE2EED3";
createNode plusMinusAverage -n "TradeGlassGlassBeadsBearing";
	rename -uid "9FEA5B09-134B-6E88-182D-F69EA408E25E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGlassBeadsBearing0";
	rename -uid "3D8D8088-8F48-A17A-B98C-C0B83292B072";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassGlassBeadsBearing1";
	rename -uid "77D7DE4D-534B-4446-579F-9EBC784F9EB0";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassGlassBeadsBearing2";
	rename -uid "49B7C62C-1743-C470-F74A-03AA7E9D0F5B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassGlassBeadsBearing3";
	rename -uid "250C2AE8-884A-3C76-45DB-DA9FF133484A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassGlassBeadsProfile";
	rename -uid "3F44BD15-614B-1BA4-F064-F6AC097D7BB1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassGlassBeadsProfile0";
	rename -uid "D0A6A3A3-974E-FF25-A18F-6FA5F55677CF";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassGlassBeadsProfile1";
	rename -uid "71A29338-754B-7C20-EEAF-43A541CE176B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassGlassBeadsProfile2";
	rename -uid "00C9D48F-8245-8A6B-5D8C-9E89645296B7";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassGlassBeadsBodyColour";
	rename -uid "D6CDBB5D-BC4E-8DEB-8278-2E982524A853";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassGlassBeadsBodyColour0";
	rename -uid "16A794A6-D141-4B05-F850-62AC0364E55F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassGlassBeadsBodyColour1";
	rename -uid "DBE68FD4-964E-98B4-9C79-09B291CCF69D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassGlassBeadsBodyColour2";
	rename -uid "E2A98DD8-254A-291D-C4FA-8A86654F0414";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassGlassBeadsBodyColour3";
	rename -uid "3AEB1775-A749-C0A4-58FE-B5A6E20521E3";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassGlassBeadsPigment";
	rename -uid "C3EB450A-7B4D-C5CE-3E82-56B0BE2349DE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0047769533 0.022173885 0.054480277 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.026241222 0.13843161 0.18447499 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.21223076 0.47932017 0.42326766 ;
createNode ramp -n "TradeGlassGlassBeadsScatter";
	rename -uid "19883C1F-654F-849A-D565-C29E39A77ACE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.185 0.185 0.185 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.098750003 0.098750003 0.098750003 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.075000003 0.075000003 0.075000003 ;
createNode aiStandardSurface -n "TradeGlassGlassBeads";
	rename -uid "08B9021C-CE45-A901-670F-38A03D13DE47";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.39 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5249999761581421;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".transmission" 0.82999998331069946;
	setAttr ".transmission_depth" 0.39;
	setAttr ".coat" 0.2800000011920929;
	setAttr ".coat_roughness" 0.06549999862909317;
	setAttr ".maker" -type "string" "{\"coat\": 0.28, \"composition\": \"Small drawn cobalt tubes\", \"family\": \"Glassworks and optics\", \"finish\": \"Heat-rounded shoulders\", \"heightCm\": 2.5, \"key\": \"GlassGlassBeads\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Glass beads\", \"palette\": [\"0f2942\", \"2d6877\", \"7fb8ae\"], \"reliefCm\": 0.163, \"roughMax\": 0.2, \"roughMin\": 0.075, \"source\": \"Glass beads\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.525, \"structure\": \"Rounded collars and winding tracks\", \"subsurface\": 0.0, \"thicknessCm\": 0.39, \"tools\": [\"eye6x5\", \"wire5@90\", \"cord14x8\", \"rib113@90~.009\", \"pore182\"], \"transmission\": 0.83, \"widthCm\": 3.1}";
createNode bump2d -n "TradeGlassGlassBeadsStrike";
	rename -uid "DAA457FC-3D43-D9CF-63C0-76BBA091E86B";
	setAttr ".bd" 0.16300000250339508;
createNode shadingEngine -n "TradeGlassGlassBeadsSG";
	rename -uid "73B3B62D-A346-3419-E07B-F7B8C07786A6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "66A99FEE-334C-DAD7-42D6-6F943ACE9E91";
createNode polyCube -n "polyCube21";
	rename -uid "626EC017-E24A-2F0E-3AE7-C193C2A9BA6C";
	setAttr ".w" 3.1;
	setAttr ".h" 0.39;
	setAttr ".d" 2.5;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassGlassBeadsReading";
	rename -uid "2DBE32D2-3648-0E8C-E468-7795DD716F5B";
	setAttr ".i1" -type "float3" 0.43442723 0.1494367 1 ;
createNode ramp -n "TradeGlassLampChimneyGlassBody";
	rename -uid "50D480D2-FD49-720B-69EA-05A8804CD16E";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[3].ep" 0.52999997138977051;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode place2dTexture -n "TradeGlassLampChimneyGlassBodyLayout";
	rename -uid "4D23B834-C942-5E74-677B-E0BE40BB23BF";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.055 0.040150002 ;
createNode fractal -n "TradeGlassLampChimneyGlassProcess";
	rename -uid "C2EE9D45-0E43-D6D3-8DAC-A29EBF836879";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassLampChimneyGlassProcessChart";
	rename -uid "8385694E-D94E-C813-E259-EBA42D74C19C";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "TradeGlassLampChimneyGlassProcessGauge";
	rename -uid "7DCE8790-8343-9705-7386-A7B941D997B7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode fractal -n "TradeGlassLampChimneyGlassInclusion";
	rename -uid "F25281F2-8241-9E08-6ABF-17827BF53B4E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassLampChimneyGlassInclusionChart";
	rename -uid "C76A9301-AD44-8671-8392-5BA3453A8CAA";
	setAttr ".re" -type "float2" 14 37 ;
createNode ramp -n "TradeGlassLampChimneyGlassInclusionGauge";
	rename -uid "80444FCD-DA40-3A41-328B-1CB2F00375B6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassLampChimneyGlassGrain";
	rename -uid "74F61174-1D46-895C-84DD-13AA5A78E019";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[4].ep" 0.61000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[5].ep" 0.76999998092651367;
	setAttr ".cel[5].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode place2dTexture -n "TradeGlassLampChimneyGlassGrainLayout";
	rename -uid "035579A8-844F-6B4E-03CA-0C8D43A8C4D6";
	setAttr ".re" -type "float2" 94 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode fractal -n "TradeGlassLampChimneyGlassEdge";
	rename -uid "B8F2D24F-0B4C-F72B-CD1A-80A3910EB85E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassLampChimneyGlassEdgeChart";
	rename -uid "272BE01A-6847-C5FF-B5BA-F1AE405B5369";
	setAttr ".re" -type "float2" 206 323 ;
createNode ramp -n "TradeGlassLampChimneyGlassEdgeGauge";
	rename -uid "2A709128-E84E-116A-1A37-8C9A9166624B";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
createNode blendColors -n "TradeGlassLampChimneyGlassCords";
	rename -uid "405C687D-6643-C1FF-A879-3FB97158FB17";
createNode plusMinusAverage -n "TradeGlassLampChimneyGlassSweep";
	rename -uid "285140CF-B940-838A-5672-2A95E843CA71";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassLampChimneyGlassSweep0";
	rename -uid "A02A7668-BD41-7C75-4555-319C757CF088";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeGlassLampChimneyGlassSweep1";
	rename -uid "E58B8508-6A4F-F2F6-C6C6-F29D715398A4";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeGlassLampChimneyGlassSweep2";
	rename -uid "59763936-B444-D106-4EFB-7192D4449D8A";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeGlassLampChimneyGlassGather";
	rename -uid "A02D1311-BC41-8255-4CA4-AEBAC71A7509";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassLampChimneyGlassGather0";
	rename -uid "414F26A6-DF43-82C9-2E84-B5B9303C43D8";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeGlassLampChimneyGlassGather1";
	rename -uid "85994309-CC45-AA18-187F-2388209CE6F3";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeGlassLampChimneyGlassGather2";
	rename -uid "EBA80413-D74F-EB38-57DB-42866888DB2C";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeGlassLampChimneyGlassContact";
	rename -uid "1037DF6A-3C44-D156-32F4-3B8467CD9888";
createNode plusMinusAverage -n "TradeGlassLampChimneyGlassBearing";
	rename -uid "452D6C42-F741-7200-34E6-46BDAB7851DC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassLampChimneyGlassBearing0";
	rename -uid "5B5001D1-E140-1A81-4CF6-A79340D85CDC";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassLampChimneyGlassBearing1";
	rename -uid "2B2BB710-E34F-F354-FDA1-DBA2104A0E86";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassLampChimneyGlassBearing2";
	rename -uid "7ABC2736-F940-1C87-3E7B-1A8000992F08";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassLampChimneyGlassBearing3";
	rename -uid "634F0D20-C644-B797-524B-039C4C642D03";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassLampChimneyGlassProfile";
	rename -uid "7866DD2C-9B41-99B2-3E7C-35993D68B074";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassLampChimneyGlassProfile0";
	rename -uid "93DDE5E9-0449-5793-3EBF-93B4613952CC";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassLampChimneyGlassProfile1";
	rename -uid "D55DC7B6-6447-8403-B30B-CBB9AA351F1A";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassLampChimneyGlassProfile2";
	rename -uid "ABA14D28-E84E-CBBA-5196-82983F1CF209";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassLampChimneyGlassBodyColour";
	rename -uid "34B2EFC8-8145-6F83-1DF9-268BE8238B82";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassLampChimneyGlassBodyColour0";
	rename -uid "4E626D76-1B40-CD30-A68F-218842D1B5C3";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassLampChimneyGlassBodyColour1";
	rename -uid "E21F9149-0049-DFD2-7F6E-9397D5516BEB";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassLampChimneyGlassBodyColour2";
	rename -uid "75D5FB01-9B47-CB14-7F91-77B579A6E75C";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassLampChimneyGlassBodyColour3";
	rename -uid "15D8390E-1047-F1CA-8D88-F48EE5490694";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassLampChimneyGlassPigment";
	rename -uid "E6AA441A-3B4B-1D5E-2271-CFBCC56BBBB1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.28744084 0.32314321 0.30946892 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55201143 0.61720657 0.52099556 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.86315721 0.89626938 0.69387174 ;
createNode ramp -n "TradeGlassLampChimneyGlassScatter";
	rename -uid "6F09689F-3F4D-A966-3711-44AC5A6B8300";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.145 0.145 0.145 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.1318 0.1318 0.1318 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.0559 0.0559 0.0559 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.035 0.035 0.035 ;
createNode aiStandardSurface -n "TradeGlassLampChimneyGlass";
	rename -uid "AD0FF999-D442-376A-5F56-9898ADE22CC2";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.134 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5069999694824219;
	setAttr ".specular_anisotropy" 0.18999999761581421;
	setAttr ".transmission" 0.9779999852180481;
	setAttr ".transmission_depth" 0.134;
	setAttr ".coat_roughness" 0.037799999117851257;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Thin clear blown lamp shell\", \"family\": \"Glassworks and optics\", \"finish\": \"Flame polished\", \"heightCm\": 21.0, \"key\": \"GlassLampChimneyGlass\", \"metalness\": 0.0, \"method\": \"spin\", \"name\": \"Lamp chimney glass\", \"palette\": [\"929a97\", \"c4cebf\", \"eff3d9\"], \"reliefCm\": 0.013, \"roughMax\": 0.145, \"roughMin\": 0.035, \"source\": \"Lamp chimney glass\", \"specularAnisotropy\": 0.19, \"specularIOR\": 1.507, \"structure\": \"Circumferential lip and lightly drawn striae\", \"subsurface\": 0.0, \"thicknessCm\": 0.134, \"tools\": [\"fly3@90~.055\", \"swell4x1\", \"blow14x37\", \"curl94@90~.009\", \"pore206x323\"], \"transmission\": 0.978, \"widthCm\": 13.0}";
createNode bump2d -n "TradeGlassLampChimneyGlassStrike";
	rename -uid "37D73415-9A41-8215-0628-899AB40AB591";
	setAttr ".bd" 0.013000000268220901;
createNode shadingEngine -n "TradeGlassLampChimneyGlassSG";
	rename -uid "2E7F66F7-8843-1899-DC0C-3E907FA98751";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "942CF05E-4443-B935-D0EF-4EB339FC353A";
createNode polyCube -n "polyCube22";
	rename -uid "EEEADD6E-2C4E-A4EC-9F6A-948170EA23A2";
	setAttr ".w" 13;
	setAttr ".h" 0.134;
	setAttr ".d" 21;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassLampChimneyGlassReading";
	rename -uid "2E1567B7-9E41-0AAB-0FD0-C7BDCF935FDC";
	setAttr ".i1" -type "float3" 0.34404337 0.11550935 1 ;
createNode ramp -n "TradeGlassWireCastRoofGlassBody";
	rename -uid "19005DD3-564F-1A37-3666-C0AB52AD8748";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[5].ep" 0.62999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.69999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode place2dTexture -n "TradeGlassWireCastRoofGlassBodyLayout";
	rename -uid "C86CAA25-D948-47C0-4E04-F5A60DCC1FEF";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassWireCastRoofGlassProcess";
	rename -uid "6499FDCB-AB45-A35A-9EE3-458F701B08C2";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.43000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[5].ep" 0.62999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.69999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode place2dTexture -n "TradeGlassWireCastRoofGlassProcessLayout";
	rename -uid "025730AA-F741-6361-6327-FDAC5C2FD346";
	setAttr ".re" -type "float2" 8 1 ;
createNode fractal -n "TradeGlassWireCastRoofGlassInclusion";
	rename -uid "A5E567E4-B04D-81B6-BE3F-D3A08A35695A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassWireCastRoofGlassInclusionChart";
	rename -uid "646BFA7D-4043-7146-B573-ACB8F0DC9410";
	setAttr ".re" -type "float2" 6 11 ;
createNode ramp -n "TradeGlassWireCastRoofGlassInclusionGauge";
	rename -uid "F6CA45FD-6541-92F2-56DD-A3A2FEB78416";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.64999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode fractal -n "TradeGlassWireCastRoofGlassGrain";
	rename -uid "030E13DA-474A-482A-DFA9-8B8679B8E0E9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassWireCastRoofGlassGrainChart";
	rename -uid "8158E9C8-F347-ABD4-1DEB-4C973F8E5CC2";
	setAttr ".re" -type "float2" 87 152 ;
createNode ramp -n "TradeGlassWireCastRoofGlassGrainGauge";
	rename -uid "D350AD88-1B42-D674-0CC1-03AACA286C04";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.18999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.40000000596046448;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.28 0.28 0.28 ;
createNode ramp -n "TradeGlassWireCastRoofGlassEdge";
	rename -uid "7287E5B4-C646-D03C-80F6-F38C44DB0FC3";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassWireCastRoofGlassEdgeLayout";
	rename -uid "01AE78F8-DD4A-86DE-72A3-64B21E59D9E5";
	setAttr ".re" -type "float2" 167 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassWireCastRoofGlassKeyway";
	rename -uid "4BA9A196-4042-BAA0-9714-77A1ACB80718";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
createNode plusMinusAverage -n "TradeGlassWireCastRoofGlassDam";
	rename -uid "D2B9A0F9-D848-3FEB-56FD-E58FD0C10E47";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassWireCastRoofGlassDam0";
	rename -uid "5BF6877F-524F-5AD1-D9CE-37B03577D786";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeGlassWireCastRoofGlassDam1";
	rename -uid "D86FE81B-4B47-1855-73DA-86BD9A874E57";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeGlassWireCastRoofGlassDam2";
	rename -uid "B5D5CB30-BB42-29FB-FC34-EAAB17365D44";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeGlassWireCastRoofGlassSet";
	rename -uid "CA9AF886-7541-FD20-B42A-CA8F001AB82D";
createNode blendColors -n "TradeGlassWireCastRoofGlassContact";
	rename -uid "344F7919-024E-2DAD-CC8F-AD873B24823F";
createNode plusMinusAverage -n "TradeGlassWireCastRoofGlassBearing";
	rename -uid "A468E00F-DC43-E0D2-56C7-ECA1117E1CDF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassWireCastRoofGlassBearing0";
	rename -uid "863886F2-6F40-135A-DBED-58A00017CD4C";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassWireCastRoofGlassBearing1";
	rename -uid "86C72E67-E243-2661-CD97-3CB89214D41D";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassWireCastRoofGlassBearing2";
	rename -uid "D2BDF142-7345-E4A1-9397-E6BDC256129C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassWireCastRoofGlassBearing3";
	rename -uid "7E574481-C24C-C26B-C0A3-919579E4F24B";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassWireCastRoofGlassProfile";
	rename -uid "988DB0C9-A34D-B139-E6D6-E781A6449CCD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassWireCastRoofGlassProfile0";
	rename -uid "A87A2903-D84D-2516-F587-EA9533BB9B77";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassWireCastRoofGlassProfile1";
	rename -uid "F4F5887D-474F-FD94-8BDB-A38DE47381E9";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassWireCastRoofGlassProfile2";
	rename -uid "C70F90EB-C840-658F-DAE5-1F924C07DAF3";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassWireCastRoofGlassBodyColour";
	rename -uid "0CD136FA-6F48-AE34-BBDF-80BFAAFFD28C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassWireCastRoofGlassBodyColour0";
	rename -uid "3BB756C6-014A-85D4-4989-30A7C26D3492";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassWireCastRoofGlassBodyColour1";
	rename -uid "7338CC9B-AE43-FA8C-BF39-BDB47E0CACD2";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassWireCastRoofGlassBodyColour2";
	rename -uid "929D3A90-FE42-9D37-7D41-C78A419BA809";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassWireCastRoofGlassBodyColour3";
	rename -uid "3062F5BD-9E49-3B8C-84FC-2D9333E984FB";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassWireCastRoofGlassPigment";
	rename -uid "991E62D0-834D-4674-2DE2-75A60DE629CC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.088655584 0.13286832 0.14412847 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.28744084 0.40197778 0.34670407 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.67954248 0.56471151 ;
createNode ramp -n "TradeGlassWireCastRoofGlassScatter";
	rename -uid "DAC7DBA0-A74E-3D41-7598-CEBCC4E644A8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.29312 0.29312 0.29312 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13856 0.13856 0.13856 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.096000001 0.096000001 0.096000001 ;
createNode aiStandardSurface -n "TradeGlassWireCastRoofGlass";
	rename -uid "D55CEE5E-8945-F6E7-7B27-FAB57F2258E9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.87 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.090000003576278687;
	setAttr ".transmission" 0.70999997854232788;
	setAttr ".transmission_depth" 0.87;
	setAttr ".coat_roughness" 0.092799998819828033;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Cast panel with enclosed steel mesh\", \"family\": \"Glassworks and optics\", \"finish\": \"Impressed edge and cold lines\", \"heightCm\": 18.0, \"key\": \"GlassWireCastRoofGlass\", \"metalness\": 0.0, \"method\": \"inlay\", \"name\": \"Wire cast roof glass\", \"palette\": [\"54666a\", \"92aa9f\", \"c3d7c6\"], \"reliefCm\": 0.054, \"roughMax\": 0.32, \"roughMin\": 0.096, \"source\": \"\", \"specularAnisotropy\": 0.09, \"specularIOR\": 1.519, \"structure\": \"Opposing rolls over square reinforcement\", \"subsurface\": 0.0, \"thicknessCm\": 0.87, \"tools\": [\"slot8@90\", \"slot8\", \"cord6x11\", \"scale87x152\", \"file167@90\"], \"transmission\": 0.71, \"widthCm\": 18.0}";
createNode bump2d -n "TradeGlassWireCastRoofGlassStrike";
	rename -uid "70A6BB87-AB42-69FF-E9C2-DB9B06662622";
	setAttr ".bd" 0.054000001400709152;
createNode shadingEngine -n "TradeGlassWireCastRoofGlassSG";
	rename -uid "B163258D-FE45-9BAE-5047-5296A89B15FC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "D9981EEF-CA41-9B3B-4C6D-4FBCC434794C";
createNode polyCube -n "polyCube23";
	rename -uid "55083A52-C94B-B204-E9F3-C78B51E68497";
	setAttr ".w" 18;
	setAttr ".h" 0.87;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassWireCastRoofGlassReading";
	rename -uid "2B5606EF-B54D-7363-189F-0C945FA9D9BD";
	setAttr ".i1" -type "float3" 0.70047438 0.13849252 1 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarBody";
	rename -uid "80F53E34-0F43-1519-EABE-FB99D9D571AB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.63999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.2 0.2 0.2 ;
createNode place2dTexture -n "TradeGlassStarPressedSaltCellarBodyLayout";
	rename -uid "47D4BE32-A949-C165-ADEB-6DA83131B947";
	setAttr ".re" -type "float2" 4 4 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarProcess";
	rename -uid "315B981C-1B45-87CF-5E3C-1BAD81A8E286";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[2].ep" 0.2800000011920929;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.49000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[5].ep" 0.6600000262260437;
	setAttr ".cel[5].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[6].ep" 0.76999998092651367;
	setAttr ".cel[6].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode place2dTexture -n "TradeGlassStarPressedSaltCellarProcessLayout";
	rename -uid "F3D288D6-C244-3A7E-1080-64ABBED2BBE2";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarInclusion";
	rename -uid "5D6BE0AF-1140-1CB8-87C3-7BB39C8FBC73";
	setAttr ".t" 1;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassStarPressedSaltCellarInclusionLayout";
	rename -uid "645E9257-1949-A3E9-B002-9EAF015A1A0C";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" 45;
createNode ramp -n "TradeGlassStarPressedSaltCellarGrain";
	rename -uid "A87223D2-F047-B334-DDB8-A2A2D55AD964";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.8399999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode place2dTexture -n "TradeGlassStarPressedSaltCellarGrainLayout";
	rename -uid "D6319984-1D4A-7A0E-DB1D-E78E386EE2C5";
	setAttr ".re" -type "float2" 68 91 ;
createNode fractal -n "TradeGlassStarPressedSaltCellarEdge";
	rename -uid "142B34A6-0342-749C-8EB6-EFA0B79D626F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassStarPressedSaltCellarEdgeChart";
	rename -uid "74157FAF-1245-B7FF-97F0-4B90B51819AA";
	setAttr ".re" -type "float2" 184 184 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarEdgeGauge";
	rename -uid "6B559E91-1147-F00A-BE0A-6EAF30615ADB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[4].ep" 0.70999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarPress";
	rename -uid "E4306D05-2349-DFF6-F5FB-11988ED151F0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.72000002861022949;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "TradeGlassStarPressedSaltCellarImpression";
	rename -uid "3B4040CD-E34D-18FA-2B92-26B82998F7D9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassStarPressedSaltCellarImpression0";
	rename -uid "0E26F1E7-2F40-E22D-4F4B-599C89EAC331";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeGlassStarPressedSaltCellarImpression1";
	rename -uid "7D7C61B9-E440-ADAB-9712-7A85B247819C";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeGlassStarPressedSaltCellarImpression2";
	rename -uid "EECF8B54-F841-DA4B-4C5D-93AFA10D016B";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeGlassStarPressedSaltCellarVent";
	rename -uid "66B7DCAD-2D4B-99EB-813E-CDB0466F3146";
createNode blendColors -n "TradeGlassStarPressedSaltCellarContact";
	rename -uid "5430827A-D841-EE7B-1DA3-5F821C6C5E3C";
createNode plusMinusAverage -n "TradeGlassStarPressedSaltCellarBearing";
	rename -uid "3C7411FD-3647-CEF0-D7A3-C8BDB3249E23";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassStarPressedSaltCellarBearing0";
	rename -uid "7041B445-2549-B209-0B36-9E8FE7047499";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassStarPressedSaltCellarBearing1";
	rename -uid "4AFEAA08-7540-3A12-AF06-20A044B209B9";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassStarPressedSaltCellarBearing2";
	rename -uid "D69608B7-8D4D-34AE-4D62-D8B1221D032B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassStarPressedSaltCellarBearing3";
	rename -uid "67BD7828-294D-460A-034B-B5AFDFAE2C45";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassStarPressedSaltCellarProfile";
	rename -uid "9809A6A4-1E48-B710-7AF3-7480ECFEE649";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassStarPressedSaltCellarProfile0";
	rename -uid "88263EA4-9348-62D6-0628-6F97BEFA2BE2";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassStarPressedSaltCellarProfile1";
	rename -uid "85877C86-0C41-1CE0-AABB-2A8892DB20DA";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassStarPressedSaltCellarProfile2";
	rename -uid "BBA5CDA9-EC42-BD31-EF40-CE929CE8A711";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassStarPressedSaltCellarBodyColour";
	rename -uid "FE2A27B7-F540-929F-C2ED-BB937B6AA24B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassStarPressedSaltCellarBodyColour0";
	rename -uid "EC488653-104D-7511-166E-5C9ED9D0092A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassStarPressedSaltCellarBodyColour1";
	rename -uid "C9AA83DB-9D4D-C916-953A-0F8FBB7EF1C1";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassStarPressedSaltCellarBodyColour2";
	rename -uid "102DD961-7847-593B-BC44-FEA185CF7DAB";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassStarPressedSaltCellarBodyColour3";
	rename -uid "6C241AFB-5746-C1CB-DAE8-6B9447B80CEE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassStarPressedSaltCellarPigment";
	rename -uid "13E9904D-F64D-4BEF-F9FE-50B1823AE924";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.2663556 0.28744084 0.40197778 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.43965718 0.51491767 0.64447969 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.79129791 0.838799 0.8307699 ;
createNode ramp -n "TradeGlassStarPressedSaltCellarScatter";
	rename -uid "4690BA09-B145-10E4-2916-F1BD6384F998";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.12800001 0.12800001 0.12800001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.059 0.059 0.059 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode aiStandardSurface -n "TradeGlassStarPressedSaltCellar";
	rename -uid "4D170A9B-8F44-A8B5-7387-28B9EC14805C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.2 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6069999933242798;
	setAttr ".specular_anisotropy" 0.090000003576278687;
	setAttr ".transmission" 0.95800000429153442;
	setAttr ".transmission_depth" 1.2;
	setAttr ".coat" 0.20999999344348907;
	setAttr ".coat_roughness" 0.039599999785423279;
	setAttr ".maker" -type "string" "{\"coat\": 0.21, \"composition\": \"Colourless flint glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Buffed after pressing\", \"heightCm\": 7.0, \"key\": \"GlassStarPressedSaltCellar\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Star pressed salt cellar\", \"palette\": [\"8d92aa\", \"b1bed2\", \"e6eceb\"], \"reliefCm\": 0.38, \"roughMax\": 0.14, \"roughMin\": 0.04, \"source\": \"\", \"specularAnisotropy\": 0.09, \"specularIOR\": 1.607, \"structure\": \"Moulded daisy bosses on a radial foot\", \"subsurface\": 0.0, \"thicknessCm\": 1.2, \"tools\": [\"dome4\", \"eye2x2\", \"step7@45\", \"pit68x91\", \"frost184\"], \"transmission\": 0.958, \"widthCm\": 7.0}";
createNode bump2d -n "TradeGlassStarPressedSaltCellarStrike";
	rename -uid "F9FBCA6A-5543-C3BC-7D13-B598E6A981C3";
	setAttr ".bd" 0.37999999523162842;
createNode shadingEngine -n "TradeGlassStarPressedSaltCellarSG";
	rename -uid "AF93C314-AE4C-B262-CAA4-E3918328B7A6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "D3E94317-3749-2B21-57AB-84A635A1399A";
createNode polyCube -n "polyCube24";
	rename -uid "8DA40D8D-8D41-F5A1-ECE9-098C6E7C72B1";
	setAttr ".w" 7;
	setAttr ".h" 1.2;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassStarPressedSaltCellarReading";
	rename -uid "1DE5DA2E-9C4E-E56A-9653-3293782BF1DC";
	setAttr ".i1" -type "float3" 0.36893308 0.10642713 1 ;
createNode ramp -n "TradeGlassRibbedSignalLanternBody";
	rename -uid "3F9563CA-E343-DA10-E323-2289EEEF81C0";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.38999998569488525;
	setAttr ".cel[1].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.60000002384185791;
	setAttr ".cel[3].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[4].ep" 0.95999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.14 0.14 0.14 ;
createNode place2dTexture -n "TradeGlassRibbedSignalLanternBodyLayout";
	rename -uid "992FF58C-014C-A91E-04BF-51AB60F3B199";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassRibbedSignalLanternProcess";
	rename -uid "8B1702E5-EE46-C051-4EBE-CE9D369F29B5";
	setAttr ".t" 1;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.81000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
createNode place2dTexture -n "TradeGlassRibbedSignalLanternProcessLayout";
	rename -uid "49123074-8B47-B1B0-2A56-41ADC5E77501";
	setAttr ".re" -type "float2" 9 1 ;
createNode fractal -n "TradeGlassRibbedSignalLanternInclusion";
	rename -uid "426EE2DC-F548-AB61-BE06-6F86B7ACABE2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassRibbedSignalLanternInclusionChart";
	rename -uid "A7F622FE-2946-97CB-AE65-2C89C1094DF5";
	setAttr ".re" -type "float2" 19 12 ;
createNode ramp -n "TradeGlassRibbedSignalLanternInclusionGauge";
	rename -uid "738495A0-2540-9B8D-5F1E-C8AF25767A05";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.49000000953674316;
	setAttr ".cel[1].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[2].ep" 0.62999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.81000000238418579;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode ramp -n "TradeGlassRibbedSignalLanternGrain";
	rename -uid "FBC7F0A1-2E49-7D18-1DF5-0A8D880879A6";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[2].ep" 0.20000000298023224;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.54000002145767212;
	setAttr ".cel[3].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[4].ep" 0.62999999523162842;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.70999997854232788;
	setAttr ".cel[5].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[6].ep" 0.86000001430511475;
	setAttr ".cel[6].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.16 0.16 0.16 ;
createNode place2dTexture -n "TradeGlassRibbedSignalLanternGrainLayout";
	rename -uid "164830DB-F840-6E64-862D-0E850FA63C7B";
	setAttr ".re" -type "float2" 97 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeGlassRibbedSignalLanternEdge";
	rename -uid "B094BF12-6743-C85E-E419-9CBD12E385F5";
	setAttr ".t" 1;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.68000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[6].ep" 0.81999999284744263;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode place2dTexture -n "TradeGlassRibbedSignalLanternEdgeLayout";
	rename -uid "4AEBD854-CD42-EA69-2F17-C18AD11A53DE";
	setAttr ".re" -type "float2" 226 1 ;
createNode ramp -n "TradeGlassRibbedSignalLanternPolisher";
	rename -uid "4329A86C-044A-BD96-FDB6-658B533B3DDE";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
createNode plusMinusAverage -n "TradeGlassRibbedSignalLanternFacet";
	rename -uid "20F865E1-A348-DA5E-4E72-2CB6D2CB1CE4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRibbedSignalLanternFacet0";
	rename -uid "C9A277D9-2844-AA4D-614C-B7ACD1103ECF";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeGlassRibbedSignalLanternFacet1";
	rename -uid "4A557A83-8940-4BEA-F1F9-0CA934A42092";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassRibbedSignalLanternFacet2";
	rename -uid "D46B2071-584A-15BC-956C-26922381A84A";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeGlassRibbedSignalLanternGleam";
	rename -uid "22F50847-0C44-DF75-2BE0-B5AAF1176530";
createNode blendColors -n "TradeGlassRibbedSignalLanternContact";
	rename -uid "93A32EF7-2B4F-73FA-4A98-F99A0BC8FCEE";
createNode plusMinusAverage -n "TradeGlassRibbedSignalLanternBearing";
	rename -uid "B99092D3-1949-A357-869B-4BB3BA0C6706";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRibbedSignalLanternBearing0";
	rename -uid "E30D74A8-E846-18E6-1A21-BEB75523EA18";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassRibbedSignalLanternBearing1";
	rename -uid "91FB55BA-B84E-A731-0664-12BBB71895B6";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassRibbedSignalLanternBearing2";
	rename -uid "2AC785D9-3348-4D25-94D2-A080DA592E56";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassRibbedSignalLanternBearing3";
	rename -uid "50A9205A-0D46-7CD8-C876-C8B6854FD674";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassRibbedSignalLanternProfile";
	rename -uid "6F28EF59-8B43-BEFD-B5A2-D8B3D946A540";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassRibbedSignalLanternProfile0";
	rename -uid "6FCF1457-9A45-DEE2-28F9-DC899F9959CC";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassRibbedSignalLanternProfile1";
	rename -uid "EB5D1695-864C-0D5A-66C6-8682A6D8C99C";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassRibbedSignalLanternProfile2";
	rename -uid "A98D5965-1F42-99C1-94F6-FF9081802108";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassRibbedSignalLanternBodyColour";
	rename -uid "EB17F6D6-FA4F-794A-DB1E-908E9B059A00";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassRibbedSignalLanternBodyColour0";
	rename -uid "EA7D14EC-554C-5405-2B61-61BE5DACD444";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassRibbedSignalLanternBodyColour1";
	rename -uid "6F55BCFC-B547-4234-7DEA-3D9FB0C9792F";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassRibbedSignalLanternBodyColour2";
	rename -uid "1C826139-434E-FD00-F828-F4B5ADBAC23B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassRibbedSignalLanternBodyColour3";
	rename -uid "2D5E8DEC-334F-C773-8E6C-E89428CD0DFB";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassRibbedSignalLanternPigment";
	rename -uid "AA80FE76-6042-4ED2-3AB1-868BD8A19749";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.090841711 0.0069954102 0.016807375 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.39675522 0.026241222 0.029556835 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8713671 0.17144111 0.070360094 ;
createNode ramp -n "TradeGlassRibbedSignalLanternScatter";
	rename -uid "AA5253BC-A746-DDF5-8286-CC8E3F35481B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.245 0.245 0.245 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.22304 0.22304 0.22304 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.096770003 0.096770003 0.096770003 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode aiStandardSurface -n "TradeGlassRibbedSignalLantern";
	rename -uid "98F2482B-2B48-2135-9F7C-6A9DD12EE71A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.78 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5279999971389771;
	setAttr ".specular_anisotropy" 0.38999998569488525;
	setAttr ".transmission" 0.89600002765655518;
	setAttr ".transmission_depth" 0.78;
	setAttr ".coat" 0.18999999761581421;
	setAttr ".coat_roughness" 0.065300002694129944;
	setAttr ".maker" -type "string" "{\"coat\": 0.19, \"composition\": \"Deep red glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Glossed warning pane\", \"heightCm\": 10.0, \"key\": \"GlassRibbedSignalLantern\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Ribbed signal lantern\", \"palette\": [\"551423\", \"a92d30\", \"f0734b\"], \"reliefCm\": 0.25, \"roughMax\": 0.245, \"roughMin\": 0.062, \"source\": \"\", \"specularAnisotropy\": 0.39, \"specularIOR\": 1.528, \"structure\": \"Combined rolled prisms and horizontal lens ribs\", \"subsurface\": 0.0, \"thicknessCm\": 0.78, \"tools\": [\"flute6@90\", \"tooth9\", \"blow19x12\", \"comb97@90\", \"file226\"], \"transmission\": 0.896, \"widthCm\": 15.0}";
createNode bump2d -n "TradeGlassRibbedSignalLanternStrike";
	rename -uid "C941B957-2F40-937F-0935-6D9B40601E7D";
	setAttr ".bd" 0.25;
createNode shadingEngine -n "TradeGlassRibbedSignalLanternSG";
	rename -uid "EA9B8FF8-7744-D727-BB52-D19393DE34A6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "04EF3609-4545-ECCE-7C0C-1AA97CE8E343";
createNode polyCube -n "polyCube25";
	rename -uid "47CBF81B-5942-8DE6-215E-7DBE2E8131B1";
	setAttr ".w" 15;
	setAttr ".h" 0.78;
	setAttr ".d" 10;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassRibbedSignalLanternReading";
	rename -uid "73118FB2-7046-57C8-5052-B1AFD8F6C253";
	setAttr ".i1" -type "float3" 0.2316509 0.20212048 1 ;
createNode fractal -n "TradeGlassWhiteEnamelledLetteringGlassBody";
	rename -uid "6B928DEA-4743-B8F8-3774-F3A495E991CF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeGlassWhiteEnamelledLetteringGlassBodyChart";
	rename -uid "8B5B51C3-644A-71F4-78B1-30957284642E";
	setAttr ".re" -type "float2" 4 8 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassBodyGauge";
	rename -uid "533EE088-CC46-7974-E40E-2E8B3772B079";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.69999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassProcess";
	rename -uid "558540A1-C342-4ADA-380B-F49B9C90CB78";
	setAttr ".t" 1;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[5].ep" 0.89999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "TradeGlassWhiteEnamelledLetteringGlassProcessLayout";
	rename -uid "7597E60A-4F42-E395-FA5B-D38AEF9299C3";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".r" 32;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassInclusion";
	rename -uid "F15B4FCA-5C4F-A786-7A3B-E7B6A2B9FD2F";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[3].ep" 0.57999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[6].ep" 0.94999998807907104;
	setAttr ".cel[6].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode place2dTexture -n "TradeGlassWhiteEnamelledLetteringGlassInclusionLayout";
	rename -uid "F012F1C8-7F45-7E50-22D4-EBA0AD0D3CE0";
	setAttr ".re" -type "float2" 4 6 ;
createNode fractal -n "TradeGlassWhiteEnamelledLetteringGlassGrain";
	rename -uid "B4CCCEBD-5F45-75BA-5317-58907B4D91D6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassWhiteEnamelledLetteringGlassGrainChart";
	rename -uid "015AE3E1-CF49-CE02-6E3F-BA902BF80A9E";
	setAttr ".re" -type "float2" 132 132 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassGrainGauge";
	rename -uid "DF7669CC-804A-02B8-0CB9-A5B80840D824";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.034000001847743988;
	setAttr ".cel[1].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[2].ep" 0.076999999582767487;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.11999999731779099;
	setAttr ".cel[3].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode fractal -n "TradeGlassWhiteEnamelledLetteringGlassEdge";
	rename -uid "DEDABCE1-D946-95FA-741A-D5987D014309";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeGlassWhiteEnamelledLetteringGlassEdgeChart";
	rename -uid "9F23F9CE-B54A-6D8A-9BBA-57A9F831AE4B";
	setAttr ".re" -type "float2" 201 201 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge";
	rename -uid "9AE9EAA8-E74A-C6D4-C87F-A1BE9B1B8163";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.33000001311302185;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.51999998092651367;
	setAttr ".cel[4].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.44 0.44 0.44 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassFrit";
	rename -uid "20508CC6-3949-E067-9107-DA999DAF8A30";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "TradeGlassWhiteEnamelledLetteringGlassPool";
	rename -uid "1F82902D-534E-1E1E-BFB7-0E94446F2635";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassPool0";
	rename -uid "E27D3CFC-614A-EF3A-E916-28A54867ACB0";
	setAttr ".i2" 0.25;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassPool1";
	rename -uid "11BDA0B6-8545-1EF9-501B-89B8DD947D38";
	setAttr ".i2" 0.51;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassPool2";
	rename -uid "87B0A4FD-3A4B-988D-69DC-C28B4F0ED231";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradeGlassWhiteEnamelledLetteringGlassVitrify";
	rename -uid "6B312A0D-ED48-456C-E1EF-409FE1E9138F";
createNode blendColors -n "TradeGlassWhiteEnamelledLetteringGlassContact";
	rename -uid "93DDD8D7-CC49-BB15-BFD7-F3A7CECF4EE4";
createNode plusMinusAverage -n "TradeGlassWhiteEnamelledLetteringGlassBearing";
	rename -uid "410185EB-E449-7777-2738-DAB55A13D8B1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBearing0";
	rename -uid "736E7E81-2B4E-5874-B802-10B4F333552F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBearing1";
	rename -uid "E4C08ED2-6147-91D9-FAEC-5EAC031E1F42";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBearing2";
	rename -uid "5A2FD3EC-EA4E-EFBB-D2DC-57AE025568FB";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBearing3";
	rename -uid "7DAE8D6D-424B-6133-8A21-7F9202B9F061";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeGlassWhiteEnamelledLetteringGlassProfile";
	rename -uid "BD11F9A5-6A4D-7586-31B1-FBA9E2599D02";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassProfile0";
	rename -uid "E282B939-6F40-9779-57CC-C383DC21F5BF";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassProfile1";
	rename -uid "920DECC1-6D4E-5526-2DC6-9FA8671369C0";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassProfile2";
	rename -uid "73AA7A17-F84B-96DC-956B-A480FAD1A305";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeGlassWhiteEnamelledLetteringGlassBodyColour";
	rename -uid "3FF70820-5A45-1BA7-8EFD-6EA9BD4940F3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBodyColour0";
	rename -uid "B0B3418D-734B-C064-D692-4BABBFD4FD44";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBodyColour1";
	rename -uid "4FEAB70B-7B47-1549-4EB5-2CB7E233D460";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBodyColour2";
	rename -uid "7B039ADA-AF48-F846-B96A-5BAFC36FDFE5";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeGlassWhiteEnamelledLetteringGlassBodyColour3";
	rename -uid "CAE6D6E7-904B-3A9B-4EFF-D1B45A2784CE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassPigment";
	rename -uid "4AB8B6CD-3E4A-883A-E377-FAA5F1C20E90";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.033104766 0.086500458 0.078187421 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.22322796 0.29177064 0.25015828 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8307699 0.71569347 0.55834037 ;
createNode ramp -n "TradeGlassWhiteEnamelledLetteringGlassScatter";
	rename -uid "D1F85206-AC4D-E48F-8C22-83A47F1264DB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.45039999 0.45039999 0.45039999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.2227 0.2227 0.2227 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
createNode aiStandardSurface -n "TradeGlassWhiteEnamelledLetteringGlass";
	rename -uid "4E21DC26-254A-B065-B3FB-CB92181E0A6E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.43 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5169999599456787;
	setAttr ".specular_anisotropy" 0.070000000298023224;
	setAttr ".transmission" 0.25999999046325684;
	setAttr ".transmission_depth" 0.43;
	setAttr ".subsurface" 0.18000000715255737;
	setAttr ".subsurface_scale" 0.0946;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.14859999716281891;
	setAttr ".maker" -type "string" "{\"coat\": 0.17, \"composition\": \"Opaque vitreous white on bottle glass\", \"family\": \"Glassworks and optics\", \"finish\": \"Partly matte firing\", \"heightCm\": 12.0, \"key\": \"GlassWhiteEnamelledLetteringGlass\", \"metalness\": 0.0, \"method\": \"fire\", \"name\": \"White enamelled lettering glass\", \"palette\": [\"33534f\", \"829389\", \"ebdcc5\"], \"reliefCm\": 0.011, \"roughMax\": 0.49, \"roughMin\": 0.16, \"source\": \"\", \"specularAnisotropy\": 0.07, \"specularIOR\": 1.517, \"structure\": \"Stencil reserve fused to a coloured ground\", \"subsurface\": 0.18, \"thicknessCm\": 0.43, \"tools\": [\"rind4x8\", \"step5@32\", \"ring4x6\", \"crazing132\", \"fleck201\"], \"transmission\": 0.26, \"widthCm\": 8.0}";
createNode bump2d -n "TradeGlassWhiteEnamelledLetteringGlassStrike";
	rename -uid "3AE1EE6E-C846-B99C-116D-99B3C5876625";
	setAttr ".bd" 0.010999999940395355;
createNode shadingEngine -n "TradeGlassWhiteEnamelledLetteringGlassSG";
	rename -uid "FBEC857D-AD48-86A2-20B0-19854D39FB2F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo26";
	rename -uid "132DA2B3-6242-C703-DC21-BCBFDF623652";
createNode polyCube -n "polyCube26";
	rename -uid "6AE68F7A-BF47-FBAE-8E79-7B8092D08DE3";
	setAttr ".w" 8;
	setAttr ".h" 0.43;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeGlassWhiteEnamelledLetteringGlassReading";
	rename -uid "190F0823-1146-B865-A029-70A53720623D";
	setAttr ".i1" -type "float3" 0.64610112 0.23965196 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "3695CFFD-E34C-2B6B-97EF-8DAB51B187E7";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "F59571DA-3C44-E3FF-F9FE-06B70989AEAE";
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
	setAttr -s 28 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 32 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 738 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 263 ".tx";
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
connectAttr "polyCube1.out" "TradeGlassCrownGlassBenchShape.i";
connectAttr "polyCube2.out" "TradeGlassCylinderSheetGlassBenchShape.i";
connectAttr "polyCube3.out" "TradeGlassPolishedPlateGlassBenchShape.i";
connectAttr "polyCube4.out" "TradeGlassRolledGlassBenchShape.i";
connectAttr "polyCube5.out" "TradeGlassBullseyePaneBenchShape.i";
connectAttr "polyCube6.out" "TradeGlassPrismPavementLightBenchShape.i";
connectAttr "polyCube7.out" "TradeGlassRippleGlassBenchShape.i";
connectAttr "polyCube8.out" "TradeGlassGroundGlassBenchShape.i";
connectAttr "polyCube9.out" "TradeGlassAcidEtchedGlassBenchShape.i";
connectAttr "polyCube10.out" "TradeGlassPotMetalStainedGlassBenchShape.i";
connectAttr "polyCube11.out" "TradeGlassFlashedGlassBenchShape.i";
connectAttr "polyCube12.out" "TradeGlassOpalGlassBenchShape.i";
connectAttr "polyCube13.out" "TradeGlassCutLeadCrystalBenchShape.i";
connectAttr "polyCube14.out" "TradeGlassPressedGlassBenchShape.i";
connectAttr "polyCube15.out" "TradeGlassGreenBottleGlassBenchShape.i";
connectAttr "polyCube16.out" "TradeGlassBrownBottleGlassBenchShape.i";
connectAttr "polyCube17.out" "TradeGlassMirroredGlassBenchShape.i";
connectAttr "polyCube18.out" "TradeGlassSilveredGlassBenchShape.i";
connectAttr "polyCube19.out" "TradeGlassFlintOpticalGlassBenchShape.i";
connectAttr "polyCube20.out" "TradeGlassGlassPasteBenchShape.i";
connectAttr "polyCube21.out" "TradeGlassGlassBeadsBenchShape.i";
connectAttr "polyCube22.out" "TradeGlassLampChimneyGlassBenchShape.i";
connectAttr "polyCube23.out" "TradeGlassWireCastRoofGlassBenchShape.i";
connectAttr "polyCube24.out" "TradeGlassStarPressedSaltCellarBenchShape.i";
connectAttr "polyCube25.out" "TradeGlassRibbedSignalLanternBenchShape.i";
connectAttr "polyCube26.out" "TradeGlassWhiteEnamelledLetteringGlassBenchShape.i"
		;
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassCrownGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassCylinderSheetGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassPolishedPlateGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassRolledGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassBullseyePaneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassPrismPavementLightSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassRippleGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassGroundGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassAcidEtchedGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassPotMetalStainedGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassFlashedGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassOpalGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassCutLeadCrystalSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassPressedGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassGreenBottleGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassBrownBottleGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassMirroredGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassSilveredGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassFlintOpticalGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassGlassPasteSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassGlassBeadsSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassLampChimneyGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassWireCastRoofGlassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassStarPressedSaltCellarSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassRibbedSignalLanternSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeGlassWhiteEnamelledLetteringGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassCrownGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassCylinderSheetGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassPolishedPlateGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassRolledGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassBullseyePaneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassPrismPavementLightSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassRippleGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassGroundGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassAcidEtchedGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassPotMetalStainedGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassFlashedGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassOpalGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassCutLeadCrystalSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassPressedGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassGreenBottleGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassBrownBottleGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassMirroredGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassSilveredGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassFlintOpticalGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassGlassPasteSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassGlassBeadsSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassLampChimneyGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassWireCastRoofGlassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassStarPressedSaltCellarSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassRibbedSignalLanternSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeGlassWhiteEnamelledLetteringGlassSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "TradeGlassCrownGlassBodyLayout.o" "TradeGlassCrownGlassBody.uv";
connectAttr "TradeGlassCrownGlassBodyLayout.ofs" "TradeGlassCrownGlassBody.fs";
connectAttr "TradeGlassCrownGlassProcessLayout.o" "TradeGlassCrownGlassProcess.uv"
		;
connectAttr "TradeGlassCrownGlassProcessLayout.ofs" "TradeGlassCrownGlassProcess.fs"
		;
connectAttr "TradeGlassCrownGlassInclusionChart.o" "TradeGlassCrownGlassInclusion.uv"
		;
connectAttr "TradeGlassCrownGlassInclusionChart.ofs" "TradeGlassCrownGlassInclusion.fs"
		;
connectAttr "TradeGlassCrownGlassInclusion.ocr" "TradeGlassCrownGlassInclusionGauge.v"
		;
connectAttr "TradeGlassCrownGlassGrainLayout.o" "TradeGlassCrownGlassGrain.uv";
connectAttr "TradeGlassCrownGlassGrainLayout.ofs" "TradeGlassCrownGlassGrain.fs"
		;
connectAttr "TradeGlassCrownGlassEdgeChart.o" "TradeGlassCrownGlassEdge.uv";
connectAttr "TradeGlassCrownGlassEdgeChart.ofs" "TradeGlassCrownGlassEdge.fs";
connectAttr "TradeGlassCrownGlassEdge.ocr" "TradeGlassCrownGlassEdgeGauge.v";
connectAttr "TradeGlassCrownGlassBody.ocr" "TradeGlassCrownGlassCords.c1r";
connectAttr "TradeGlassCrownGlassProcess.ocr" "TradeGlassCrownGlassCords.c2r";
connectAttr "TradeGlassCrownGlassInclusionGauge.ocr" "TradeGlassCrownGlassCords.b"
		;
connectAttr "TradeGlassCrownGlassSweep0.o" "TradeGlassCrownGlassSweep.i1[0]";
connectAttr "TradeGlassCrownGlassSweep1.o" "TradeGlassCrownGlassSweep.i1[1]";
connectAttr "TradeGlassCrownGlassSweep2.o" "TradeGlassCrownGlassSweep.i1[2]";
connectAttr "TradeGlassCrownGlassCords.opr" "TradeGlassCrownGlassSweep0.i1";
connectAttr "TradeGlassCrownGlassBody.ocr" "TradeGlassCrownGlassSweep1.i1";
connectAttr "TradeGlassCrownGlassInclusionGauge.ocr" "TradeGlassCrownGlassSweep2.i1"
		;
connectAttr "TradeGlassCrownGlassGather0.o" "TradeGlassCrownGlassGather.i1[0]";
connectAttr "TradeGlassCrownGlassGather1.o" "TradeGlassCrownGlassGather.i1[1]";
connectAttr "TradeGlassCrownGlassGather2.o" "TradeGlassCrownGlassGather.i1[2]";
connectAttr "TradeGlassCrownGlassInclusionGauge.ocr" "TradeGlassCrownGlassGather0.i1"
		;
connectAttr "TradeGlassCrownGlassProcess.ocr" "TradeGlassCrownGlassGather1.i1";
connectAttr "TradeGlassCrownGlassBody.ocr" "TradeGlassCrownGlassGather2.i1";
connectAttr "TradeGlassCrownGlassGrain.ocr" "TradeGlassCrownGlassContact.c1r";
connectAttr "TradeGlassCrownGlassEdgeGauge.ocr" "TradeGlassCrownGlassContact.c2r"
		;
connectAttr "TradeGlassCrownGlassProcess.ocr" "TradeGlassCrownGlassContact.b";
connectAttr "TradeGlassCrownGlassBearing0.o" "TradeGlassCrownGlassBearing.i1[0]"
		;
connectAttr "TradeGlassCrownGlassBearing1.o" "TradeGlassCrownGlassBearing.i1[1]"
		;
connectAttr "TradeGlassCrownGlassBearing2.o" "TradeGlassCrownGlassBearing.i1[2]"
		;
connectAttr "TradeGlassCrownGlassBearing3.o" "TradeGlassCrownGlassBearing.i1[3]"
		;
connectAttr "TradeGlassCrownGlassSweep.o1" "TradeGlassCrownGlassBearing0.i1";
connectAttr "TradeGlassCrownGlassContact.opr" "TradeGlassCrownGlassBearing1.i1";
connectAttr "TradeGlassCrownGlassEdgeGauge.ocr" "TradeGlassCrownGlassBearing2.i1"
		;
connectAttr "TradeGlassCrownGlassInclusionGauge.ocr" "TradeGlassCrownGlassBearing3.i1"
		;
connectAttr "TradeGlassCrownGlassProfile0.o" "TradeGlassCrownGlassProfile.i1[0]"
		;
connectAttr "TradeGlassCrownGlassProfile1.o" "TradeGlassCrownGlassProfile.i1[1]"
		;
connectAttr "TradeGlassCrownGlassProfile2.o" "TradeGlassCrownGlassProfile.i1[2]"
		;
connectAttr "TradeGlassCrownGlassSweep.o1" "TradeGlassCrownGlassProfile0.i1";
connectAttr "TradeGlassCrownGlassContact.opr" "TradeGlassCrownGlassProfile1.i1";
connectAttr "TradeGlassCrownGlassGrain.ocr" "TradeGlassCrownGlassProfile2.i1";
connectAttr "TradeGlassCrownGlassBodyColour0.o" "TradeGlassCrownGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassCrownGlassBodyColour1.o" "TradeGlassCrownGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassCrownGlassBodyColour2.o" "TradeGlassCrownGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassCrownGlassBodyColour3.o" "TradeGlassCrownGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassCrownGlassGather.o1" "TradeGlassCrownGlassBodyColour0.i1"
		;
connectAttr "TradeGlassCrownGlassProcess.ocr" "TradeGlassCrownGlassBodyColour1.i1"
		;
connectAttr "TradeGlassCrownGlassContact.opr" "TradeGlassCrownGlassBodyColour2.i1"
		;
connectAttr "TradeGlassCrownGlassEdgeGauge.ocr" "TradeGlassCrownGlassBodyColour3.i1"
		;
connectAttr "TradeGlassCrownGlassBodyColour.o1" "TradeGlassCrownGlassPigment.v";
connectAttr "TradeGlassCrownGlassBearing.o1" "TradeGlassCrownGlassScatter.v";
connectAttr "TradeGlassCrownGlassPigment.oc" "TradeGlassCrownGlass.transmission_color"
		;
connectAttr "TradeGlassCrownGlassPigment.oc" "TradeGlassCrownGlass.base_color";
connectAttr "TradeGlassCrownGlassScatter.ocr" "TradeGlassCrownGlass.specular_roughness"
		;
connectAttr "TradeGlassCrownGlassStrike.o" "TradeGlassCrownGlass.n";
connectAttr "TradeGlassCrownGlassProfile.o1" "TradeGlassCrownGlassStrike.bv";
connectAttr "TradeGlassCrownGlass.out" "TradeGlassCrownGlassSG.ss";
connectAttr "TradeGlassCrownGlassBenchShape.iog" "TradeGlassCrownGlassSG.dsm" -na
		;
connectAttr "TradeGlassCrownGlassSG.msg" "materialInfo1.sg";
connectAttr "TradeGlassCrownGlassProfile.o1" "TradeGlassCrownGlassReading.i1x";
connectAttr "TradeGlassCrownGlassScatter.ocr" "TradeGlassCrownGlassReading.i1y";
connectAttr "TradeGlassCylinderSheetGlassBodyLayout.o" "TradeGlassCylinderSheetGlassBody.uv"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyLayout.ofs" "TradeGlassCylinderSheetGlassBody.fs"
		;
connectAttr "TradeGlassCylinderSheetGlassProcessChart.o" "TradeGlassCylinderSheetGlassProcess.uv"
		;
connectAttr "TradeGlassCylinderSheetGlassProcessChart.ofs" "TradeGlassCylinderSheetGlassProcess.fs"
		;
connectAttr "TradeGlassCylinderSheetGlassProcess.ocr" "TradeGlassCylinderSheetGlassProcessGauge.v"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusionChart.o" "TradeGlassCylinderSheetGlassInclusion.uv"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusionChart.ofs" "TradeGlassCylinderSheetGlassInclusion.fs"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusion.ocr" "TradeGlassCylinderSheetGlassInclusionGauge.v"
		;
connectAttr "TradeGlassCylinderSheetGlassGrainLayout.o" "TradeGlassCylinderSheetGlassGrain.uv"
		;
connectAttr "TradeGlassCylinderSheetGlassGrainLayout.ofs" "TradeGlassCylinderSheetGlassGrain.fs"
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeChart.o" "TradeGlassCylinderSheetGlassEdge.uv"
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeChart.ofs" "TradeGlassCylinderSheetGlassEdge.fs"
		;
connectAttr "TradeGlassCylinderSheetGlassEdge.ocr" "TradeGlassCylinderSheetGlassEdgeGauge.v"
		;
connectAttr "TradeGlassCylinderSheetGlassDraw0.o" "TradeGlassCylinderSheetGlassDraw.i1[0]"
		;
connectAttr "TradeGlassCylinderSheetGlassDraw1.o" "TradeGlassCylinderSheetGlassDraw.i1[1]"
		;
connectAttr "TradeGlassCylinderSheetGlassProcessGauge.ocr" "TradeGlassCylinderSheetGlassDraw0.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassBody.ocr" "TradeGlassCylinderSheetGlassDraw1.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassDraw.o1" "TradeGlassCylinderSheetGlassRoller.c1r"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusionGauge.ocr" "TradeGlassCylinderSheetGlassRoller.c2r"
		;
connectAttr "TradeGlassCylinderSheetGlassBody.ocr" "TradeGlassCylinderSheetGlassRoller.b"
		;
connectAttr "TradeGlassCylinderSheetGlassRibbon0.o" "TradeGlassCylinderSheetGlassRibbon.i1[0]"
		;
connectAttr "TradeGlassCylinderSheetGlassRibbon1.o" "TradeGlassCylinderSheetGlassRibbon.i1[1]"
		;
connectAttr "TradeGlassCylinderSheetGlassRibbon2.o" "TradeGlassCylinderSheetGlassRibbon.i1[2]"
		;
connectAttr "TradeGlassCylinderSheetGlassBody.ocr" "TradeGlassCylinderSheetGlassRibbon0.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassDraw.o1" "TradeGlassCylinderSheetGlassRibbon1.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusionGauge.ocr" "TradeGlassCylinderSheetGlassRibbon2.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassGrain.ocr" "TradeGlassCylinderSheetGlassContact.c1r"
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeGauge.ocr" "TradeGlassCylinderSheetGlassContact.c2r"
		;
connectAttr "TradeGlassCylinderSheetGlassProcessGauge.ocr" "TradeGlassCylinderSheetGlassContact.b"
		;
connectAttr "TradeGlassCylinderSheetGlassBearing0.o" "TradeGlassCylinderSheetGlassBearing.i1[0]"
		;
connectAttr "TradeGlassCylinderSheetGlassBearing1.o" "TradeGlassCylinderSheetGlassBearing.i1[1]"
		;
connectAttr "TradeGlassCylinderSheetGlassBearing2.o" "TradeGlassCylinderSheetGlassBearing.i1[2]"
		;
connectAttr "TradeGlassCylinderSheetGlassBearing3.o" "TradeGlassCylinderSheetGlassBearing.i1[3]"
		;
connectAttr "TradeGlassCylinderSheetGlassRoller.opr" "TradeGlassCylinderSheetGlassBearing0.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassContact.opr" "TradeGlassCylinderSheetGlassBearing1.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeGauge.ocr" "TradeGlassCylinderSheetGlassBearing2.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassInclusionGauge.ocr" "TradeGlassCylinderSheetGlassBearing3.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassProfile0.o" "TradeGlassCylinderSheetGlassProfile.i1[0]"
		;
connectAttr "TradeGlassCylinderSheetGlassProfile1.o" "TradeGlassCylinderSheetGlassProfile.i1[1]"
		;
connectAttr "TradeGlassCylinderSheetGlassProfile2.o" "TradeGlassCylinderSheetGlassProfile.i1[2]"
		;
connectAttr "TradeGlassCylinderSheetGlassRoller.opr" "TradeGlassCylinderSheetGlassProfile0.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassContact.opr" "TradeGlassCylinderSheetGlassProfile1.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassGrain.ocr" "TradeGlassCylinderSheetGlassProfile2.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyColour0.o" "TradeGlassCylinderSheetGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyColour1.o" "TradeGlassCylinderSheetGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyColour2.o" "TradeGlassCylinderSheetGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyColour3.o" "TradeGlassCylinderSheetGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassCylinderSheetGlassRibbon.o1" "TradeGlassCylinderSheetGlassBodyColour0.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassProcessGauge.ocr" "TradeGlassCylinderSheetGlassBodyColour1.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassContact.opr" "TradeGlassCylinderSheetGlassBodyColour2.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeGauge.ocr" "TradeGlassCylinderSheetGlassBodyColour3.i1"
		;
connectAttr "TradeGlassCylinderSheetGlassBodyColour.o1" "TradeGlassCylinderSheetGlassPigment.v"
		;
connectAttr "TradeGlassCylinderSheetGlassBearing.o1" "TradeGlassCylinderSheetGlassScatter.v"
		;
connectAttr "TradeGlassCylinderSheetGlassPigment.oc" "TradeGlassCylinderSheetGlass.transmission_color"
		;
connectAttr "TradeGlassCylinderSheetGlassPigment.oc" "TradeGlassCylinderSheetGlass.base_color"
		;
connectAttr "TradeGlassCylinderSheetGlassScatter.ocr" "TradeGlassCylinderSheetGlass.specular_roughness"
		;
connectAttr "TradeGlassCylinderSheetGlassStrike.o" "TradeGlassCylinderSheetGlass.n"
		;
connectAttr "TradeGlassCylinderSheetGlassProfile.o1" "TradeGlassCylinderSheetGlassStrike.bv"
		;
connectAttr "TradeGlassCylinderSheetGlass.out" "TradeGlassCylinderSheetGlassSG.ss"
		;
connectAttr "TradeGlassCylinderSheetGlassBenchShape.iog" "TradeGlassCylinderSheetGlassSG.dsm"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassSG.msg" "materialInfo2.sg";
connectAttr "TradeGlassCylinderSheetGlassProfile.o1" "TradeGlassCylinderSheetGlassReading.i1x"
		;
connectAttr "TradeGlassCylinderSheetGlassScatter.ocr" "TradeGlassCylinderSheetGlassReading.i1y"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyChart.o" "TradeGlassPolishedPlateGlassBody.uv"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyChart.ofs" "TradeGlassPolishedPlateGlassBody.fs"
		;
connectAttr "TradeGlassPolishedPlateGlassBody.ocr" "TradeGlassPolishedPlateGlassBodyGauge.v"
		;
connectAttr "TradeGlassPolishedPlateGlassProcessLayout.o" "TradeGlassPolishedPlateGlassProcess.uv"
		;
connectAttr "TradeGlassPolishedPlateGlassProcessLayout.ofs" "TradeGlassPolishedPlateGlassProcess.fs"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusionChart.o" "TradeGlassPolishedPlateGlassInclusion.uv"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusionChart.ofs" "TradeGlassPolishedPlateGlassInclusion.fs"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusion.ocr" "TradeGlassPolishedPlateGlassInclusionGauge.v"
		;
connectAttr "TradeGlassPolishedPlateGlassGrainLayout.o" "TradeGlassPolishedPlateGlassGrain.uv"
		;
connectAttr "TradeGlassPolishedPlateGlassGrainLayout.ofs" "TradeGlassPolishedPlateGlassGrain.fs"
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeChart.o" "TradeGlassPolishedPlateGlassEdge.uv"
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeChart.ofs" "TradeGlassPolishedPlateGlassEdge.fs"
		;
connectAttr "TradeGlassPolishedPlateGlassEdge.ocr" "TradeGlassPolishedPlateGlassEdgeGauge.v"
		;
connectAttr "TradeGlassPolishedPlateGlassProcess.ocr" "TradeGlassPolishedPlateGlassPolisher.v"
		;
connectAttr "TradeGlassPolishedPlateGlassFacet0.o" "TradeGlassPolishedPlateGlassFacet.i1[0]"
		;
connectAttr "TradeGlassPolishedPlateGlassFacet1.o" "TradeGlassPolishedPlateGlassFacet.i1[1]"
		;
connectAttr "TradeGlassPolishedPlateGlassFacet2.o" "TradeGlassPolishedPlateGlassFacet.i1[2]"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyGauge.ocr" "TradeGlassPolishedPlateGlassFacet0.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassPolisher.ocr" "TradeGlassPolishedPlateGlassFacet1.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusionGauge.ocr" "TradeGlassPolishedPlateGlassFacet2.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassPolisher.ocr" "TradeGlassPolishedPlateGlassGleam.c1r"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusionGauge.ocr" "TradeGlassPolishedPlateGlassGleam.c2r"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyGauge.ocr" "TradeGlassPolishedPlateGlassGleam.b"
		;
connectAttr "TradeGlassPolishedPlateGlassGrain.ocr" "TradeGlassPolishedPlateGlassContact.c1r"
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeGauge.ocr" "TradeGlassPolishedPlateGlassContact.c2r"
		;
connectAttr "TradeGlassPolishedPlateGlassProcess.ocr" "TradeGlassPolishedPlateGlassContact.b"
		;
connectAttr "TradeGlassPolishedPlateGlassBearing0.o" "TradeGlassPolishedPlateGlassBearing.i1[0]"
		;
connectAttr "TradeGlassPolishedPlateGlassBearing1.o" "TradeGlassPolishedPlateGlassBearing.i1[1]"
		;
connectAttr "TradeGlassPolishedPlateGlassBearing2.o" "TradeGlassPolishedPlateGlassBearing.i1[2]"
		;
connectAttr "TradeGlassPolishedPlateGlassBearing3.o" "TradeGlassPolishedPlateGlassBearing.i1[3]"
		;
connectAttr "TradeGlassPolishedPlateGlassFacet.o1" "TradeGlassPolishedPlateGlassBearing0.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassContact.opr" "TradeGlassPolishedPlateGlassBearing1.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeGauge.ocr" "TradeGlassPolishedPlateGlassBearing2.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassInclusionGauge.ocr" "TradeGlassPolishedPlateGlassBearing3.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassProfile0.o" "TradeGlassPolishedPlateGlassProfile.i1[0]"
		;
connectAttr "TradeGlassPolishedPlateGlassProfile1.o" "TradeGlassPolishedPlateGlassProfile.i1[1]"
		;
connectAttr "TradeGlassPolishedPlateGlassProfile2.o" "TradeGlassPolishedPlateGlassProfile.i1[2]"
		;
connectAttr "TradeGlassPolishedPlateGlassFacet.o1" "TradeGlassPolishedPlateGlassProfile0.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassContact.opr" "TradeGlassPolishedPlateGlassProfile1.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassGrain.ocr" "TradeGlassPolishedPlateGlassProfile2.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyColour0.o" "TradeGlassPolishedPlateGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyColour1.o" "TradeGlassPolishedPlateGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyColour2.o" "TradeGlassPolishedPlateGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyColour3.o" "TradeGlassPolishedPlateGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassPolishedPlateGlassGleam.opr" "TradeGlassPolishedPlateGlassBodyColour0.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassProcess.ocr" "TradeGlassPolishedPlateGlassBodyColour1.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassContact.opr" "TradeGlassPolishedPlateGlassBodyColour2.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeGauge.ocr" "TradeGlassPolishedPlateGlassBodyColour3.i1"
		;
connectAttr "TradeGlassPolishedPlateGlassBodyColour.o1" "TradeGlassPolishedPlateGlassPigment.v"
		;
connectAttr "TradeGlassPolishedPlateGlassBearing.o1" "TradeGlassPolishedPlateGlassScatter.v"
		;
connectAttr "TradeGlassPolishedPlateGlassPigment.oc" "TradeGlassPolishedPlateGlass.transmission_color"
		;
connectAttr "TradeGlassPolishedPlateGlassPigment.oc" "TradeGlassPolishedPlateGlass.base_color"
		;
connectAttr "TradeGlassPolishedPlateGlassScatter.ocr" "TradeGlassPolishedPlateGlass.specular_roughness"
		;
connectAttr "TradeGlassPolishedPlateGlassStrike.o" "TradeGlassPolishedPlateGlass.n"
		;
connectAttr "TradeGlassPolishedPlateGlassProfile.o1" "TradeGlassPolishedPlateGlassStrike.bv"
		;
connectAttr "TradeGlassPolishedPlateGlass.out" "TradeGlassPolishedPlateGlassSG.ss"
		;
connectAttr "TradeGlassPolishedPlateGlassBenchShape.iog" "TradeGlassPolishedPlateGlassSG.dsm"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassSG.msg" "materialInfo3.sg";
connectAttr "TradeGlassPolishedPlateGlassProfile.o1" "TradeGlassPolishedPlateGlassReading.i1x"
		;
connectAttr "TradeGlassPolishedPlateGlassScatter.ocr" "TradeGlassPolishedPlateGlassReading.i1y"
		;
connectAttr "TradeGlassRolledGlassBodyLayout.o" "TradeGlassRolledGlassBody.uv";
connectAttr "TradeGlassRolledGlassBodyLayout.ofs" "TradeGlassRolledGlassBody.fs"
		;
connectAttr "TradeGlassRolledGlassProcessChart.o" "TradeGlassRolledGlassProcess.uv"
		;
connectAttr "TradeGlassRolledGlassProcessChart.ofs" "TradeGlassRolledGlassProcess.fs"
		;
connectAttr "TradeGlassRolledGlassProcess.ocr" "TradeGlassRolledGlassProcessGauge.v"
		;
connectAttr "TradeGlassRolledGlassInclusionChart.o" "TradeGlassRolledGlassInclusion.uv"
		;
connectAttr "TradeGlassRolledGlassInclusionChart.ofs" "TradeGlassRolledGlassInclusion.fs"
		;
connectAttr "TradeGlassRolledGlassInclusion.ocr" "TradeGlassRolledGlassInclusionGauge.v"
		;
connectAttr "TradeGlassRolledGlassGrainLayout.o" "TradeGlassRolledGlassGrain.uv"
		;
connectAttr "TradeGlassRolledGlassGrainLayout.ofs" "TradeGlassRolledGlassGrain.fs"
		;
connectAttr "TradeGlassRolledGlassEdgeChart.o" "TradeGlassRolledGlassEdge.uv";
connectAttr "TradeGlassRolledGlassEdgeChart.ofs" "TradeGlassRolledGlassEdge.fs";
connectAttr "TradeGlassRolledGlassEdge.ocr" "TradeGlassRolledGlassEdgeGauge.v";
connectAttr "TradeGlassRolledGlassDraw0.o" "TradeGlassRolledGlassDraw.i1[0]";
connectAttr "TradeGlassRolledGlassDraw1.o" "TradeGlassRolledGlassDraw.i1[1]";
connectAttr "TradeGlassRolledGlassProcessGauge.ocr" "TradeGlassRolledGlassDraw0.i1"
		;
connectAttr "TradeGlassRolledGlassBody.ocr" "TradeGlassRolledGlassDraw1.i1";
connectAttr "TradeGlassRolledGlassDraw.o1" "TradeGlassRolledGlassRoller.c1r";
connectAttr "TradeGlassRolledGlassInclusionGauge.ocr" "TradeGlassRolledGlassRoller.c2r"
		;
connectAttr "TradeGlassRolledGlassBody.ocr" "TradeGlassRolledGlassRoller.b";
connectAttr "TradeGlassRolledGlassRibbon0.o" "TradeGlassRolledGlassRibbon.i1[0]"
		;
connectAttr "TradeGlassRolledGlassRibbon1.o" "TradeGlassRolledGlassRibbon.i1[1]"
		;
connectAttr "TradeGlassRolledGlassRibbon2.o" "TradeGlassRolledGlassRibbon.i1[2]"
		;
connectAttr "TradeGlassRolledGlassBody.ocr" "TradeGlassRolledGlassRibbon0.i1";
connectAttr "TradeGlassRolledGlassDraw.o1" "TradeGlassRolledGlassRibbon1.i1";
connectAttr "TradeGlassRolledGlassInclusionGauge.ocr" "TradeGlassRolledGlassRibbon2.i1"
		;
connectAttr "TradeGlassRolledGlassGrain.ocr" "TradeGlassRolledGlassContact.c1r";
connectAttr "TradeGlassRolledGlassEdgeGauge.ocr" "TradeGlassRolledGlassContact.c2r"
		;
connectAttr "TradeGlassRolledGlassProcessGauge.ocr" "TradeGlassRolledGlassContact.b"
		;
connectAttr "TradeGlassRolledGlassBearing0.o" "TradeGlassRolledGlassBearing.i1[0]"
		;
connectAttr "TradeGlassRolledGlassBearing1.o" "TradeGlassRolledGlassBearing.i1[1]"
		;
connectAttr "TradeGlassRolledGlassBearing2.o" "TradeGlassRolledGlassBearing.i1[2]"
		;
connectAttr "TradeGlassRolledGlassBearing3.o" "TradeGlassRolledGlassBearing.i1[3]"
		;
connectAttr "TradeGlassRolledGlassRoller.opr" "TradeGlassRolledGlassBearing0.i1"
		;
connectAttr "TradeGlassRolledGlassContact.opr" "TradeGlassRolledGlassBearing1.i1"
		;
connectAttr "TradeGlassRolledGlassEdgeGauge.ocr" "TradeGlassRolledGlassBearing2.i1"
		;
connectAttr "TradeGlassRolledGlassInclusionGauge.ocr" "TradeGlassRolledGlassBearing3.i1"
		;
connectAttr "TradeGlassRolledGlassProfile0.o" "TradeGlassRolledGlassProfile.i1[0]"
		;
connectAttr "TradeGlassRolledGlassProfile1.o" "TradeGlassRolledGlassProfile.i1[1]"
		;
connectAttr "TradeGlassRolledGlassProfile2.o" "TradeGlassRolledGlassProfile.i1[2]"
		;
connectAttr "TradeGlassRolledGlassRoller.opr" "TradeGlassRolledGlassProfile0.i1"
		;
connectAttr "TradeGlassRolledGlassContact.opr" "TradeGlassRolledGlassProfile1.i1"
		;
connectAttr "TradeGlassRolledGlassGrain.ocr" "TradeGlassRolledGlassProfile2.i1";
connectAttr "TradeGlassRolledGlassBodyColour0.o" "TradeGlassRolledGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassRolledGlassBodyColour1.o" "TradeGlassRolledGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassRolledGlassBodyColour2.o" "TradeGlassRolledGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassRolledGlassBodyColour3.o" "TradeGlassRolledGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassRolledGlassRibbon.o1" "TradeGlassRolledGlassBodyColour0.i1"
		;
connectAttr "TradeGlassRolledGlassProcessGauge.ocr" "TradeGlassRolledGlassBodyColour1.i1"
		;
connectAttr "TradeGlassRolledGlassContact.opr" "TradeGlassRolledGlassBodyColour2.i1"
		;
connectAttr "TradeGlassRolledGlassEdgeGauge.ocr" "TradeGlassRolledGlassBodyColour3.i1"
		;
connectAttr "TradeGlassRolledGlassBodyColour.o1" "TradeGlassRolledGlassPigment.v"
		;
connectAttr "TradeGlassRolledGlassBearing.o1" "TradeGlassRolledGlassScatter.v";
connectAttr "TradeGlassRolledGlassPigment.oc" "TradeGlassRolledGlass.transmission_color"
		;
connectAttr "TradeGlassRolledGlassPigment.oc" "TradeGlassRolledGlass.base_color"
		;
connectAttr "TradeGlassRolledGlassScatter.ocr" "TradeGlassRolledGlass.specular_roughness"
		;
connectAttr "TradeGlassRolledGlassStrike.o" "TradeGlassRolledGlass.n";
connectAttr "TradeGlassRolledGlassProfile.o1" "TradeGlassRolledGlassStrike.bv";
connectAttr "TradeGlassRolledGlass.out" "TradeGlassRolledGlassSG.ss";
connectAttr "TradeGlassRolledGlassBenchShape.iog" "TradeGlassRolledGlassSG.dsm" 
		-na;
connectAttr "TradeGlassRolledGlassSG.msg" "materialInfo4.sg";
connectAttr "TradeGlassRolledGlassProfile.o1" "TradeGlassRolledGlassReading.i1x"
		;
connectAttr "TradeGlassRolledGlassScatter.ocr" "TradeGlassRolledGlassReading.i1y"
		;
connectAttr "TradeGlassBullseyePaneBodyLayout.o" "TradeGlassBullseyePaneBody.uv"
		;
connectAttr "TradeGlassBullseyePaneBodyLayout.ofs" "TradeGlassBullseyePaneBody.fs"
		;
connectAttr "TradeGlassBullseyePaneProcessLayout.o" "TradeGlassBullseyePaneProcess.uv"
		;
connectAttr "TradeGlassBullseyePaneProcessLayout.ofs" "TradeGlassBullseyePaneProcess.fs"
		;
connectAttr "TradeGlassBullseyePaneInclusionChart.o" "TradeGlassBullseyePaneInclusion.uv"
		;
connectAttr "TradeGlassBullseyePaneInclusionChart.ofs" "TradeGlassBullseyePaneInclusion.fs"
		;
connectAttr "TradeGlassBullseyePaneInclusion.ocr" "TradeGlassBullseyePaneInclusionGauge.v"
		;
connectAttr "TradeGlassBullseyePaneGrainLayout.o" "TradeGlassBullseyePaneGrain.uv"
		;
connectAttr "TradeGlassBullseyePaneGrainLayout.ofs" "TradeGlassBullseyePaneGrain.fs"
		;
connectAttr "TradeGlassBullseyePaneEdgeChart.o" "TradeGlassBullseyePaneEdge.uv";
connectAttr "TradeGlassBullseyePaneEdgeChart.ofs" "TradeGlassBullseyePaneEdge.fs"
		;
connectAttr "TradeGlassBullseyePaneEdge.ocr" "TradeGlassBullseyePaneEdgeGauge.v"
		;
connectAttr "TradeGlassBullseyePaneBody.ocr" "TradeGlassBullseyePaneCords.c1r";
connectAttr "TradeGlassBullseyePaneProcess.ocr" "TradeGlassBullseyePaneCords.c2r"
		;
connectAttr "TradeGlassBullseyePaneInclusionGauge.ocr" "TradeGlassBullseyePaneCords.b"
		;
connectAttr "TradeGlassBullseyePaneSweep0.o" "TradeGlassBullseyePaneSweep.i1[0]"
		;
connectAttr "TradeGlassBullseyePaneSweep1.o" "TradeGlassBullseyePaneSweep.i1[1]"
		;
connectAttr "TradeGlassBullseyePaneSweep2.o" "TradeGlassBullseyePaneSweep.i1[2]"
		;
connectAttr "TradeGlassBullseyePaneCords.opr" "TradeGlassBullseyePaneSweep0.i1";
connectAttr "TradeGlassBullseyePaneBody.ocr" "TradeGlassBullseyePaneSweep1.i1";
connectAttr "TradeGlassBullseyePaneInclusionGauge.ocr" "TradeGlassBullseyePaneSweep2.i1"
		;
connectAttr "TradeGlassBullseyePaneGather0.o" "TradeGlassBullseyePaneGather.i1[0]"
		;
connectAttr "TradeGlassBullseyePaneGather1.o" "TradeGlassBullseyePaneGather.i1[1]"
		;
connectAttr "TradeGlassBullseyePaneGather2.o" "TradeGlassBullseyePaneGather.i1[2]"
		;
connectAttr "TradeGlassBullseyePaneInclusionGauge.ocr" "TradeGlassBullseyePaneGather0.i1"
		;
connectAttr "TradeGlassBullseyePaneProcess.ocr" "TradeGlassBullseyePaneGather1.i1"
		;
connectAttr "TradeGlassBullseyePaneBody.ocr" "TradeGlassBullseyePaneGather2.i1";
connectAttr "TradeGlassBullseyePaneGrain.ocr" "TradeGlassBullseyePaneContact.c1r"
		;
connectAttr "TradeGlassBullseyePaneEdgeGauge.ocr" "TradeGlassBullseyePaneContact.c2r"
		;
connectAttr "TradeGlassBullseyePaneProcess.ocr" "TradeGlassBullseyePaneContact.b"
		;
connectAttr "TradeGlassBullseyePaneBearing0.o" "TradeGlassBullseyePaneBearing.i1[0]"
		;
connectAttr "TradeGlassBullseyePaneBearing1.o" "TradeGlassBullseyePaneBearing.i1[1]"
		;
connectAttr "TradeGlassBullseyePaneBearing2.o" "TradeGlassBullseyePaneBearing.i1[2]"
		;
connectAttr "TradeGlassBullseyePaneBearing3.o" "TradeGlassBullseyePaneBearing.i1[3]"
		;
connectAttr "TradeGlassBullseyePaneSweep.o1" "TradeGlassBullseyePaneBearing0.i1"
		;
connectAttr "TradeGlassBullseyePaneContact.opr" "TradeGlassBullseyePaneBearing1.i1"
		;
connectAttr "TradeGlassBullseyePaneEdgeGauge.ocr" "TradeGlassBullseyePaneBearing2.i1"
		;
connectAttr "TradeGlassBullseyePaneInclusionGauge.ocr" "TradeGlassBullseyePaneBearing3.i1"
		;
connectAttr "TradeGlassBullseyePaneProfile0.o" "TradeGlassBullseyePaneProfile.i1[0]"
		;
connectAttr "TradeGlassBullseyePaneProfile1.o" "TradeGlassBullseyePaneProfile.i1[1]"
		;
connectAttr "TradeGlassBullseyePaneProfile2.o" "TradeGlassBullseyePaneProfile.i1[2]"
		;
connectAttr "TradeGlassBullseyePaneSweep.o1" "TradeGlassBullseyePaneProfile0.i1"
		;
connectAttr "TradeGlassBullseyePaneContact.opr" "TradeGlassBullseyePaneProfile1.i1"
		;
connectAttr "TradeGlassBullseyePaneGrain.ocr" "TradeGlassBullseyePaneProfile2.i1"
		;
connectAttr "TradeGlassBullseyePaneBodyColour0.o" "TradeGlassBullseyePaneBodyColour.i1[0]"
		;
connectAttr "TradeGlassBullseyePaneBodyColour1.o" "TradeGlassBullseyePaneBodyColour.i1[1]"
		;
connectAttr "TradeGlassBullseyePaneBodyColour2.o" "TradeGlassBullseyePaneBodyColour.i1[2]"
		;
connectAttr "TradeGlassBullseyePaneBodyColour3.o" "TradeGlassBullseyePaneBodyColour.i1[3]"
		;
connectAttr "TradeGlassBullseyePaneGather.o1" "TradeGlassBullseyePaneBodyColour0.i1"
		;
connectAttr "TradeGlassBullseyePaneProcess.ocr" "TradeGlassBullseyePaneBodyColour1.i1"
		;
connectAttr "TradeGlassBullseyePaneContact.opr" "TradeGlassBullseyePaneBodyColour2.i1"
		;
connectAttr "TradeGlassBullseyePaneEdgeGauge.ocr" "TradeGlassBullseyePaneBodyColour3.i1"
		;
connectAttr "TradeGlassBullseyePaneBodyColour.o1" "TradeGlassBullseyePanePigment.v"
		;
connectAttr "TradeGlassBullseyePaneBearing.o1" "TradeGlassBullseyePaneScatter.v"
		;
connectAttr "TradeGlassBullseyePanePigment.oc" "TradeGlassBullseyePane.transmission_color"
		;
connectAttr "TradeGlassBullseyePanePigment.oc" "TradeGlassBullseyePane.base_color"
		;
connectAttr "TradeGlassBullseyePaneScatter.ocr" "TradeGlassBullseyePane.specular_roughness"
		;
connectAttr "TradeGlassBullseyePaneStrike.o" "TradeGlassBullseyePane.n";
connectAttr "TradeGlassBullseyePaneProfile.o1" "TradeGlassBullseyePaneStrike.bv"
		;
connectAttr "TradeGlassBullseyePane.out" "TradeGlassBullseyePaneSG.ss";
connectAttr "TradeGlassBullseyePaneBenchShape.iog" "TradeGlassBullseyePaneSG.dsm"
		 -na;
connectAttr "TradeGlassBullseyePaneSG.msg" "materialInfo5.sg";
connectAttr "TradeGlassBullseyePaneProfile.o1" "TradeGlassBullseyePaneReading.i1x"
		;
connectAttr "TradeGlassBullseyePaneScatter.ocr" "TradeGlassBullseyePaneReading.i1y"
		;
connectAttr "TradeGlassPrismPavementLightBodyLayout.o" "TradeGlassPrismPavementLightBody.uv"
		;
connectAttr "TradeGlassPrismPavementLightBodyLayout.ofs" "TradeGlassPrismPavementLightBody.fs"
		;
connectAttr "TradeGlassPrismPavementLightProcessLayout.o" "TradeGlassPrismPavementLightProcess.uv"
		;
connectAttr "TradeGlassPrismPavementLightProcessLayout.ofs" "TradeGlassPrismPavementLightProcess.fs"
		;
connectAttr "TradeGlassPrismPavementLightInclusionChart.o" "TradeGlassPrismPavementLightInclusion.uv"
		;
connectAttr "TradeGlassPrismPavementLightInclusionChart.ofs" "TradeGlassPrismPavementLightInclusion.fs"
		;
connectAttr "TradeGlassPrismPavementLightInclusion.ocr" "TradeGlassPrismPavementLightInclusionGauge.v"
		;
connectAttr "TradeGlassPrismPavementLightGrainLayout.o" "TradeGlassPrismPavementLightGrain.uv"
		;
connectAttr "TradeGlassPrismPavementLightGrainLayout.ofs" "TradeGlassPrismPavementLightGrain.fs"
		;
connectAttr "TradeGlassPrismPavementLightEdgeChart.o" "TradeGlassPrismPavementLightEdge.uv"
		;
connectAttr "TradeGlassPrismPavementLightEdgeChart.ofs" "TradeGlassPrismPavementLightEdge.fs"
		;
connectAttr "TradeGlassPrismPavementLightEdge.ocr" "TradeGlassPrismPavementLightEdgeGauge.v"
		;
connectAttr "TradeGlassPrismPavementLightBody.ocr" "TradeGlassPrismPavementLightPress.v"
		;
connectAttr "TradeGlassPrismPavementLightImpression0.o" "TradeGlassPrismPavementLightImpression.i1[0]"
		;
connectAttr "TradeGlassPrismPavementLightImpression1.o" "TradeGlassPrismPavementLightImpression.i1[1]"
		;
connectAttr "TradeGlassPrismPavementLightImpression2.o" "TradeGlassPrismPavementLightImpression.i1[2]"
		;
connectAttr "TradeGlassPrismPavementLightBody.ocr" "TradeGlassPrismPavementLightImpression0.i1"
		;
connectAttr "TradeGlassPrismPavementLightProcess.ocr" "TradeGlassPrismPavementLightImpression1.i1"
		;
connectAttr "TradeGlassPrismPavementLightInclusionGauge.ocr" "TradeGlassPrismPavementLightImpression2.i1"
		;
connectAttr "TradeGlassPrismPavementLightProcess.ocr" "TradeGlassPrismPavementLightVent.c1r"
		;
connectAttr "TradeGlassPrismPavementLightInclusionGauge.ocr" "TradeGlassPrismPavementLightVent.c2r"
		;
connectAttr "TradeGlassPrismPavementLightPress.ocr" "TradeGlassPrismPavementLightVent.b"
		;
connectAttr "TradeGlassPrismPavementLightGrain.ocr" "TradeGlassPrismPavementLightContact.c1r"
		;
connectAttr "TradeGlassPrismPavementLightEdgeGauge.ocr" "TradeGlassPrismPavementLightContact.c2r"
		;
connectAttr "TradeGlassPrismPavementLightProcess.ocr" "TradeGlassPrismPavementLightContact.b"
		;
connectAttr "TradeGlassPrismPavementLightBearing0.o" "TradeGlassPrismPavementLightBearing.i1[0]"
		;
connectAttr "TradeGlassPrismPavementLightBearing1.o" "TradeGlassPrismPavementLightBearing.i1[1]"
		;
connectAttr "TradeGlassPrismPavementLightBearing2.o" "TradeGlassPrismPavementLightBearing.i1[2]"
		;
connectAttr "TradeGlassPrismPavementLightBearing3.o" "TradeGlassPrismPavementLightBearing.i1[3]"
		;
connectAttr "TradeGlassPrismPavementLightImpression.o1" "TradeGlassPrismPavementLightBearing0.i1"
		;
connectAttr "TradeGlassPrismPavementLightContact.opr" "TradeGlassPrismPavementLightBearing1.i1"
		;
connectAttr "TradeGlassPrismPavementLightEdgeGauge.ocr" "TradeGlassPrismPavementLightBearing2.i1"
		;
connectAttr "TradeGlassPrismPavementLightInclusionGauge.ocr" "TradeGlassPrismPavementLightBearing3.i1"
		;
connectAttr "TradeGlassPrismPavementLightProfile0.o" "TradeGlassPrismPavementLightProfile.i1[0]"
		;
connectAttr "TradeGlassPrismPavementLightProfile1.o" "TradeGlassPrismPavementLightProfile.i1[1]"
		;
connectAttr "TradeGlassPrismPavementLightProfile2.o" "TradeGlassPrismPavementLightProfile.i1[2]"
		;
connectAttr "TradeGlassPrismPavementLightImpression.o1" "TradeGlassPrismPavementLightProfile0.i1"
		;
connectAttr "TradeGlassPrismPavementLightContact.opr" "TradeGlassPrismPavementLightProfile1.i1"
		;
connectAttr "TradeGlassPrismPavementLightGrain.ocr" "TradeGlassPrismPavementLightProfile2.i1"
		;
connectAttr "TradeGlassPrismPavementLightBodyColour0.o" "TradeGlassPrismPavementLightBodyColour.i1[0]"
		;
connectAttr "TradeGlassPrismPavementLightBodyColour1.o" "TradeGlassPrismPavementLightBodyColour.i1[1]"
		;
connectAttr "TradeGlassPrismPavementLightBodyColour2.o" "TradeGlassPrismPavementLightBodyColour.i1[2]"
		;
connectAttr "TradeGlassPrismPavementLightBodyColour3.o" "TradeGlassPrismPavementLightBodyColour.i1[3]"
		;
connectAttr "TradeGlassPrismPavementLightVent.opr" "TradeGlassPrismPavementLightBodyColour0.i1"
		;
connectAttr "TradeGlassPrismPavementLightProcess.ocr" "TradeGlassPrismPavementLightBodyColour1.i1"
		;
connectAttr "TradeGlassPrismPavementLightContact.opr" "TradeGlassPrismPavementLightBodyColour2.i1"
		;
connectAttr "TradeGlassPrismPavementLightEdgeGauge.ocr" "TradeGlassPrismPavementLightBodyColour3.i1"
		;
connectAttr "TradeGlassPrismPavementLightBodyColour.o1" "TradeGlassPrismPavementLightPigment.v"
		;
connectAttr "TradeGlassPrismPavementLightBearing.o1" "TradeGlassPrismPavementLightScatter.v"
		;
connectAttr "TradeGlassPrismPavementLightPigment.oc" "TradeGlassPrismPavementLight.transmission_color"
		;
connectAttr "TradeGlassPrismPavementLightPigment.oc" "TradeGlassPrismPavementLight.base_color"
		;
connectAttr "TradeGlassPrismPavementLightScatter.ocr" "TradeGlassPrismPavementLight.specular_roughness"
		;
connectAttr "TradeGlassPrismPavementLightStrike.o" "TradeGlassPrismPavementLight.n"
		;
connectAttr "TradeGlassPrismPavementLightProfile.o1" "TradeGlassPrismPavementLightStrike.bv"
		;
connectAttr "TradeGlassPrismPavementLight.out" "TradeGlassPrismPavementLightSG.ss"
		;
connectAttr "TradeGlassPrismPavementLightBenchShape.iog" "TradeGlassPrismPavementLightSG.dsm"
		 -na;
connectAttr "TradeGlassPrismPavementLightSG.msg" "materialInfo6.sg";
connectAttr "TradeGlassPrismPavementLightProfile.o1" "TradeGlassPrismPavementLightReading.i1x"
		;
connectAttr "TradeGlassPrismPavementLightScatter.ocr" "TradeGlassPrismPavementLightReading.i1y"
		;
connectAttr "TradeGlassRippleGlassBodyLayout.o" "TradeGlassRippleGlassBody.uv";
connectAttr "TradeGlassRippleGlassBodyLayout.ofs" "TradeGlassRippleGlassBody.fs"
		;
connectAttr "TradeGlassRippleGlassProcessLayout.o" "TradeGlassRippleGlassProcess.uv"
		;
connectAttr "TradeGlassRippleGlassProcessLayout.ofs" "TradeGlassRippleGlassProcess.fs"
		;
connectAttr "TradeGlassRippleGlassInclusionChart.o" "TradeGlassRippleGlassInclusion.uv"
		;
connectAttr "TradeGlassRippleGlassInclusionChart.ofs" "TradeGlassRippleGlassInclusion.fs"
		;
connectAttr "TradeGlassRippleGlassInclusion.ocr" "TradeGlassRippleGlassInclusionGauge.v"
		;
connectAttr "TradeGlassRippleGlassGrainChart.o" "TradeGlassRippleGlassGrain.uv";
connectAttr "TradeGlassRippleGlassGrainChart.ofs" "TradeGlassRippleGlassGrain.fs"
		;
connectAttr "TradeGlassRippleGlassGrain.ocr" "TradeGlassRippleGlassGrainGauge.v"
		;
connectAttr "TradeGlassRippleGlassEdgeLayout.o" "TradeGlassRippleGlassEdge.uv";
connectAttr "TradeGlassRippleGlassEdgeLayout.ofs" "TradeGlassRippleGlassEdge.fs"
		;
connectAttr "TradeGlassRippleGlassDraw0.o" "TradeGlassRippleGlassDraw.i1[0]";
connectAttr "TradeGlassRippleGlassDraw1.o" "TradeGlassRippleGlassDraw.i1[1]";
connectAttr "TradeGlassRippleGlassProcess.ocr" "TradeGlassRippleGlassDraw0.i1";
connectAttr "TradeGlassRippleGlassBody.ocr" "TradeGlassRippleGlassDraw1.i1";
connectAttr "TradeGlassRippleGlassDraw.o1" "TradeGlassRippleGlassRoller.c1r";
connectAttr "TradeGlassRippleGlassInclusionGauge.ocr" "TradeGlassRippleGlassRoller.c2r"
		;
connectAttr "TradeGlassRippleGlassBody.ocr" "TradeGlassRippleGlassRoller.b";
connectAttr "TradeGlassRippleGlassRibbon0.o" "TradeGlassRippleGlassRibbon.i1[0]"
		;
connectAttr "TradeGlassRippleGlassRibbon1.o" "TradeGlassRippleGlassRibbon.i1[1]"
		;
connectAttr "TradeGlassRippleGlassRibbon2.o" "TradeGlassRippleGlassRibbon.i1[2]"
		;
connectAttr "TradeGlassRippleGlassBody.ocr" "TradeGlassRippleGlassRibbon0.i1";
connectAttr "TradeGlassRippleGlassDraw.o1" "TradeGlassRippleGlassRibbon1.i1";
connectAttr "TradeGlassRippleGlassInclusionGauge.ocr" "TradeGlassRippleGlassRibbon2.i1"
		;
connectAttr "TradeGlassRippleGlassGrainGauge.ocr" "TradeGlassRippleGlassContact.c1r"
		;
connectAttr "TradeGlassRippleGlassEdge.ocr" "TradeGlassRippleGlassContact.c2r";
connectAttr "TradeGlassRippleGlassProcess.ocr" "TradeGlassRippleGlassContact.b";
connectAttr "TradeGlassRippleGlassBearing0.o" "TradeGlassRippleGlassBearing.i1[0]"
		;
connectAttr "TradeGlassRippleGlassBearing1.o" "TradeGlassRippleGlassBearing.i1[1]"
		;
connectAttr "TradeGlassRippleGlassBearing2.o" "TradeGlassRippleGlassBearing.i1[2]"
		;
connectAttr "TradeGlassRippleGlassBearing3.o" "TradeGlassRippleGlassBearing.i1[3]"
		;
connectAttr "TradeGlassRippleGlassRoller.opr" "TradeGlassRippleGlassBearing0.i1"
		;
connectAttr "TradeGlassRippleGlassContact.opr" "TradeGlassRippleGlassBearing1.i1"
		;
connectAttr "TradeGlassRippleGlassEdge.ocr" "TradeGlassRippleGlassBearing2.i1";
connectAttr "TradeGlassRippleGlassInclusionGauge.ocr" "TradeGlassRippleGlassBearing3.i1"
		;
connectAttr "TradeGlassRippleGlassProfile0.o" "TradeGlassRippleGlassProfile.i1[0]"
		;
connectAttr "TradeGlassRippleGlassProfile1.o" "TradeGlassRippleGlassProfile.i1[1]"
		;
connectAttr "TradeGlassRippleGlassProfile2.o" "TradeGlassRippleGlassProfile.i1[2]"
		;
connectAttr "TradeGlassRippleGlassRoller.opr" "TradeGlassRippleGlassProfile0.i1"
		;
connectAttr "TradeGlassRippleGlassContact.opr" "TradeGlassRippleGlassProfile1.i1"
		;
connectAttr "TradeGlassRippleGlassGrainGauge.ocr" "TradeGlassRippleGlassProfile2.i1"
		;
connectAttr "TradeGlassRippleGlassBodyColour0.o" "TradeGlassRippleGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassRippleGlassBodyColour1.o" "TradeGlassRippleGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassRippleGlassBodyColour2.o" "TradeGlassRippleGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassRippleGlassBodyColour3.o" "TradeGlassRippleGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassRippleGlassRibbon.o1" "TradeGlassRippleGlassBodyColour0.i1"
		;
connectAttr "TradeGlassRippleGlassProcess.ocr" "TradeGlassRippleGlassBodyColour1.i1"
		;
connectAttr "TradeGlassRippleGlassContact.opr" "TradeGlassRippleGlassBodyColour2.i1"
		;
connectAttr "TradeGlassRippleGlassEdge.ocr" "TradeGlassRippleGlassBodyColour3.i1"
		;
connectAttr "TradeGlassRippleGlassBodyColour.o1" "TradeGlassRippleGlassPigment.v"
		;
connectAttr "TradeGlassRippleGlassBearing.o1" "TradeGlassRippleGlassScatter.v";
connectAttr "TradeGlassRippleGlassPigment.oc" "TradeGlassRippleGlass.transmission_color"
		;
connectAttr "TradeGlassRippleGlassPigment.oc" "TradeGlassRippleGlass.subsurface_color"
		;
connectAttr "TradeGlassRippleGlassPigment.oc" "TradeGlassRippleGlass.base_color"
		;
connectAttr "TradeGlassRippleGlassScatter.ocr" "TradeGlassRippleGlass.specular_roughness"
		;
connectAttr "TradeGlassRippleGlassStrike.o" "TradeGlassRippleGlass.n";
connectAttr "TradeGlassRippleGlassProfile.o1" "TradeGlassRippleGlassStrike.bv";
connectAttr "TradeGlassRippleGlass.out" "TradeGlassRippleGlassSG.ss";
connectAttr "TradeGlassRippleGlassBenchShape.iog" "TradeGlassRippleGlassSG.dsm" 
		-na;
connectAttr "TradeGlassRippleGlassSG.msg" "materialInfo7.sg";
connectAttr "TradeGlassRippleGlassProfile.o1" "TradeGlassRippleGlassReading.i1x"
		;
connectAttr "TradeGlassRippleGlassScatter.ocr" "TradeGlassRippleGlassReading.i1y"
		;
connectAttr "TradeGlassGroundGlassBodyChart.o" "TradeGlassGroundGlassBody.uv";
connectAttr "TradeGlassGroundGlassBodyChart.ofs" "TradeGlassGroundGlassBody.fs";
connectAttr "TradeGlassGroundGlassBody.ocr" "TradeGlassGroundGlassBodyGauge.v";
connectAttr "TradeGlassGroundGlassProcessLayout.o" "TradeGlassGroundGlassProcess.uv"
		;
connectAttr "TradeGlassGroundGlassProcessLayout.ofs" "TradeGlassGroundGlassProcess.fs"
		;
connectAttr "TradeGlassGroundGlassInclusionLayout.o" "TradeGlassGroundGlassInclusion.uv"
		;
connectAttr "TradeGlassGroundGlassInclusionLayout.ofs" "TradeGlassGroundGlassInclusion.fs"
		;
connectAttr "TradeGlassGroundGlassGrainChart.o" "TradeGlassGroundGlassGrain.uv";
connectAttr "TradeGlassGroundGlassGrainChart.ofs" "TradeGlassGroundGlassGrain.fs"
		;
connectAttr "TradeGlassGroundGlassGrain.ocr" "TradeGlassGroundGlassGrainGauge.v"
		;
connectAttr "TradeGlassGroundGlassEdgeChart.o" "TradeGlassGroundGlassEdge.uv";
connectAttr "TradeGlassGroundGlassEdgeChart.ofs" "TradeGlassGroundGlassEdge.fs";
connectAttr "TradeGlassGroundGlassEdge.ocr" "TradeGlassGroundGlassEdgeGauge.v";
connectAttr "TradeGlassGroundGlassGrainGauge.ocr" "TradeGlassGroundGlassGrains.c1r"
		;
connectAttr "TradeGlassGroundGlassInclusion.ocr" "TradeGlassGroundGlassGrains.c2r"
		;
connectAttr "TradeGlassGroundGlassBodyGauge.ocr" "TradeGlassGroundGlassGrains.b"
		;
connectAttr "TradeGlassGroundGlassCompaction0.o" "TradeGlassGroundGlassCompaction.i1[0]"
		;
connectAttr "TradeGlassGroundGlassCompaction1.o" "TradeGlassGroundGlassCompaction.i1[1]"
		;
connectAttr "TradeGlassGroundGlassCompaction2.o" "TradeGlassGroundGlassCompaction.i1[2]"
		;
connectAttr "TradeGlassGroundGlassGrains.opr" "TradeGlassGroundGlassCompaction0.i1"
		;
connectAttr "TradeGlassGroundGlassProcess.ocr" "TradeGlassGroundGlassCompaction1.i1"
		;
connectAttr "TradeGlassGroundGlassBodyGauge.ocr" "TradeGlassGroundGlassCompaction2.i1"
		;
connectAttr "TradeGlassGroundGlassBinder0.o" "TradeGlassGroundGlassBinder.i1[0]"
		;
connectAttr "TradeGlassGroundGlassBinder1.o" "TradeGlassGroundGlassBinder.i1[1]"
		;
connectAttr "TradeGlassGroundGlassBinder2.o" "TradeGlassGroundGlassBinder.i1[2]"
		;
connectAttr "TradeGlassGroundGlassProcess.ocr" "TradeGlassGroundGlassBinder0.i1"
		;
connectAttr "TradeGlassGroundGlassBodyGauge.ocr" "TradeGlassGroundGlassBinder1.i1"
		;
connectAttr "TradeGlassGroundGlassGrains.opr" "TradeGlassGroundGlassBinder2.i1";
connectAttr "TradeGlassGroundGlassGrainGauge.ocr" "TradeGlassGroundGlassContact.c1r"
		;
connectAttr "TradeGlassGroundGlassEdgeGauge.ocr" "TradeGlassGroundGlassContact.c2r"
		;
connectAttr "TradeGlassGroundGlassProcess.ocr" "TradeGlassGroundGlassContact.b";
connectAttr "TradeGlassGroundGlassBearing0.o" "TradeGlassGroundGlassBearing.i1[0]"
		;
connectAttr "TradeGlassGroundGlassBearing1.o" "TradeGlassGroundGlassBearing.i1[1]"
		;
connectAttr "TradeGlassGroundGlassBearing2.o" "TradeGlassGroundGlassBearing.i1[2]"
		;
connectAttr "TradeGlassGroundGlassBearing3.o" "TradeGlassGroundGlassBearing.i1[3]"
		;
connectAttr "TradeGlassGroundGlassCompaction.o1" "TradeGlassGroundGlassBearing0.i1"
		;
connectAttr "TradeGlassGroundGlassContact.opr" "TradeGlassGroundGlassBearing1.i1"
		;
connectAttr "TradeGlassGroundGlassEdgeGauge.ocr" "TradeGlassGroundGlassBearing2.i1"
		;
connectAttr "TradeGlassGroundGlassInclusion.ocr" "TradeGlassGroundGlassBearing3.i1"
		;
connectAttr "TradeGlassGroundGlassProfile0.o" "TradeGlassGroundGlassProfile.i1[0]"
		;
connectAttr "TradeGlassGroundGlassProfile1.o" "TradeGlassGroundGlassProfile.i1[1]"
		;
connectAttr "TradeGlassGroundGlassProfile2.o" "TradeGlassGroundGlassProfile.i1[2]"
		;
connectAttr "TradeGlassGroundGlassCompaction.o1" "TradeGlassGroundGlassProfile0.i1"
		;
connectAttr "TradeGlassGroundGlassContact.opr" "TradeGlassGroundGlassProfile1.i1"
		;
connectAttr "TradeGlassGroundGlassGrainGauge.ocr" "TradeGlassGroundGlassProfile2.i1"
		;
connectAttr "TradeGlassGroundGlassBodyColour0.o" "TradeGlassGroundGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassGroundGlassBodyColour1.o" "TradeGlassGroundGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassGroundGlassBodyColour2.o" "TradeGlassGroundGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassGroundGlassBodyColour3.o" "TradeGlassGroundGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassGroundGlassBinder.o1" "TradeGlassGroundGlassBodyColour0.i1"
		;
connectAttr "TradeGlassGroundGlassProcess.ocr" "TradeGlassGroundGlassBodyColour1.i1"
		;
connectAttr "TradeGlassGroundGlassContact.opr" "TradeGlassGroundGlassBodyColour2.i1"
		;
connectAttr "TradeGlassGroundGlassEdgeGauge.ocr" "TradeGlassGroundGlassBodyColour3.i1"
		;
connectAttr "TradeGlassGroundGlassBodyColour.o1" "TradeGlassGroundGlassPigment.v"
		;
connectAttr "TradeGlassGroundGlassBearing.o1" "TradeGlassGroundGlassScatter.v";
connectAttr "TradeGlassGroundGlassPigment.oc" "TradeGlassGroundGlass.transmission_color"
		;
connectAttr "TradeGlassGroundGlassPigment.oc" "TradeGlassGroundGlass.subsurface_color"
		;
connectAttr "TradeGlassGroundGlassPigment.oc" "TradeGlassGroundGlass.base_color"
		;
connectAttr "TradeGlassGroundGlassScatter.ocr" "TradeGlassGroundGlass.specular_roughness"
		;
connectAttr "TradeGlassGroundGlassStrike.o" "TradeGlassGroundGlass.n";
connectAttr "TradeGlassGroundGlassProfile.o1" "TradeGlassGroundGlassStrike.bv";
connectAttr "TradeGlassGroundGlass.out" "TradeGlassGroundGlassSG.ss";
connectAttr "TradeGlassGroundGlassBenchShape.iog" "TradeGlassGroundGlassSG.dsm" 
		-na;
connectAttr "TradeGlassGroundGlassSG.msg" "materialInfo8.sg";
connectAttr "TradeGlassGroundGlassProfile.o1" "TradeGlassGroundGlassReading.i1x"
		;
connectAttr "TradeGlassGroundGlassScatter.ocr" "TradeGlassGroundGlassReading.i1y"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyLayout.o" "TradeGlassAcidEtchedGlassBody.uv"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyLayout.ofs" "TradeGlassAcidEtchedGlassBody.fs"
		;
connectAttr "TradeGlassAcidEtchedGlassProcessChart.o" "TradeGlassAcidEtchedGlassProcess.uv"
		;
connectAttr "TradeGlassAcidEtchedGlassProcessChart.ofs" "TradeGlassAcidEtchedGlassProcess.fs"
		;
connectAttr "TradeGlassAcidEtchedGlassProcess.ocr" "TradeGlassAcidEtchedGlassProcessGauge.v"
		;
connectAttr "TradeGlassAcidEtchedGlassInclusionLayout.o" "TradeGlassAcidEtchedGlassInclusion.uv"
		;
connectAttr "TradeGlassAcidEtchedGlassInclusionLayout.ofs" "TradeGlassAcidEtchedGlassInclusion.fs"
		;
connectAttr "TradeGlassAcidEtchedGlassGrainChart.o" "TradeGlassAcidEtchedGlassGrain.uv"
		;
connectAttr "TradeGlassAcidEtchedGlassGrainChart.ofs" "TradeGlassAcidEtchedGlassGrain.fs"
		;
connectAttr "TradeGlassAcidEtchedGlassGrain.ocr" "TradeGlassAcidEtchedGlassGrainGauge.v"
		;
connectAttr "TradeGlassAcidEtchedGlassEdgeChart.o" "TradeGlassAcidEtchedGlassEdge.uv"
		;
connectAttr "TradeGlassAcidEtchedGlassEdgeChart.ofs" "TradeGlassAcidEtchedGlassEdge.fs"
		;
connectAttr "TradeGlassAcidEtchedGlassEdge.ocr" "TradeGlassAcidEtchedGlassEdgeGauge.v"
		;
connectAttr "TradeGlassAcidEtchedGlassBody.ocr" "TradeGlassAcidEtchedGlassBite.v"
		;
connectAttr "TradeGlassAcidEtchedGlassProcessGauge.ocr" "TradeGlassAcidEtchedGlassResist.c1r"
		;
connectAttr "TradeGlassAcidEtchedGlassInclusion.ocr" "TradeGlassAcidEtchedGlassResist.c2r"
		;
connectAttr "TradeGlassAcidEtchedGlassBite.ocr" "TradeGlassAcidEtchedGlassResist.b"
		;
connectAttr "TradeGlassAcidEtchedGlassBath0.o" "TradeGlassAcidEtchedGlassBath.i1[0]"
		;
connectAttr "TradeGlassAcidEtchedGlassBath1.o" "TradeGlassAcidEtchedGlassBath.i1[1]"
		;
connectAttr "TradeGlassAcidEtchedGlassBath2.o" "TradeGlassAcidEtchedGlassBath.i1[2]"
		;
connectAttr "TradeGlassAcidEtchedGlassBite.ocr" "TradeGlassAcidEtchedGlassBath0.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassResist.opr" "TradeGlassAcidEtchedGlassBath1.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassBody.ocr" "TradeGlassAcidEtchedGlassBath2.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassGrainGauge.ocr" "TradeGlassAcidEtchedGlassContact.c1r"
		;
connectAttr "TradeGlassAcidEtchedGlassEdgeGauge.ocr" "TradeGlassAcidEtchedGlassContact.c2r"
		;
connectAttr "TradeGlassAcidEtchedGlassProcessGauge.ocr" "TradeGlassAcidEtchedGlassContact.b"
		;
connectAttr "TradeGlassAcidEtchedGlassBearing0.o" "TradeGlassAcidEtchedGlassBearing.i1[0]"
		;
connectAttr "TradeGlassAcidEtchedGlassBearing1.o" "TradeGlassAcidEtchedGlassBearing.i1[1]"
		;
connectAttr "TradeGlassAcidEtchedGlassBearing2.o" "TradeGlassAcidEtchedGlassBearing.i1[2]"
		;
connectAttr "TradeGlassAcidEtchedGlassBearing3.o" "TradeGlassAcidEtchedGlassBearing.i1[3]"
		;
connectAttr "TradeGlassAcidEtchedGlassResist.opr" "TradeGlassAcidEtchedGlassBearing0.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassContact.opr" "TradeGlassAcidEtchedGlassBearing1.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassEdgeGauge.ocr" "TradeGlassAcidEtchedGlassBearing2.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassInclusion.ocr" "TradeGlassAcidEtchedGlassBearing3.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassProfile0.o" "TradeGlassAcidEtchedGlassProfile.i1[0]"
		;
connectAttr "TradeGlassAcidEtchedGlassProfile1.o" "TradeGlassAcidEtchedGlassProfile.i1[1]"
		;
connectAttr "TradeGlassAcidEtchedGlassProfile2.o" "TradeGlassAcidEtchedGlassProfile.i1[2]"
		;
connectAttr "TradeGlassAcidEtchedGlassResist.opr" "TradeGlassAcidEtchedGlassProfile0.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassContact.opr" "TradeGlassAcidEtchedGlassProfile1.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassGrainGauge.ocr" "TradeGlassAcidEtchedGlassProfile2.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyColour0.o" "TradeGlassAcidEtchedGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyColour1.o" "TradeGlassAcidEtchedGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyColour2.o" "TradeGlassAcidEtchedGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyColour3.o" "TradeGlassAcidEtchedGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassAcidEtchedGlassBath.o1" "TradeGlassAcidEtchedGlassBodyColour0.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassProcessGauge.ocr" "TradeGlassAcidEtchedGlassBodyColour1.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassContact.opr" "TradeGlassAcidEtchedGlassBodyColour2.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassEdgeGauge.ocr" "TradeGlassAcidEtchedGlassBodyColour3.i1"
		;
connectAttr "TradeGlassAcidEtchedGlassBodyColour.o1" "TradeGlassAcidEtchedGlassPigment.v"
		;
connectAttr "TradeGlassAcidEtchedGlassBearing.o1" "TradeGlassAcidEtchedGlassScatter.v"
		;
connectAttr "TradeGlassAcidEtchedGlassPigment.oc" "TradeGlassAcidEtchedGlass.transmission_color"
		;
connectAttr "TradeGlassAcidEtchedGlassPigment.oc" "TradeGlassAcidEtchedGlass.base_color"
		;
connectAttr "TradeGlassAcidEtchedGlassScatter.ocr" "TradeGlassAcidEtchedGlass.specular_roughness"
		;
connectAttr "TradeGlassAcidEtchedGlassStrike.o" "TradeGlassAcidEtchedGlass.n";
connectAttr "TradeGlassAcidEtchedGlassProfile.o1" "TradeGlassAcidEtchedGlassStrike.bv"
		;
connectAttr "TradeGlassAcidEtchedGlass.out" "TradeGlassAcidEtchedGlassSG.ss";
connectAttr "TradeGlassAcidEtchedGlassBenchShape.iog" "TradeGlassAcidEtchedGlassSG.dsm"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassSG.msg" "materialInfo9.sg";
connectAttr "TradeGlassAcidEtchedGlassProfile.o1" "TradeGlassAcidEtchedGlassReading.i1x"
		;
connectAttr "TradeGlassAcidEtchedGlassScatter.ocr" "TradeGlassAcidEtchedGlassReading.i1y"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyChart.o" "TradeGlassPotMetalStainedGlassBody.uv"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyChart.ofs" "TradeGlassPotMetalStainedGlassBody.fs"
		;
connectAttr "TradeGlassPotMetalStainedGlassBody.ocr" "TradeGlassPotMetalStainedGlassBodyGauge.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcessLayout.o" "TradeGlassPotMetalStainedGlassProcess.uv"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcessLayout.ofs" "TradeGlassPotMetalStainedGlassProcess.fs"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionChart.o" "TradeGlassPotMetalStainedGlassInclusion.uv"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionChart.ofs" "TradeGlassPotMetalStainedGlassInclusion.fs"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusion.ocr" "TradeGlassPotMetalStainedGlassInclusionGauge.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassGrainChart.o" "TradeGlassPotMetalStainedGlassGrain.uv"
		;
connectAttr "TradeGlassPotMetalStainedGlassGrainChart.ofs" "TradeGlassPotMetalStainedGlassGrain.fs"
		;
connectAttr "TradeGlassPotMetalStainedGlassGrain.ocr" "TradeGlassPotMetalStainedGlassGrainGauge.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeChart.o" "TradeGlassPotMetalStainedGlassEdge.uv"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeChart.ofs" "TradeGlassPotMetalStainedGlassEdge.fs"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdge.ocr" "TradeGlassPotMetalStainedGlassEdgeGauge.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassChill0.o" "TradeGlassPotMetalStainedGlassChill.i1[0]"
		;
connectAttr "TradeGlassPotMetalStainedGlassChill1.o" "TradeGlassPotMetalStainedGlassChill.i1[1]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyGauge.ocr" "TradeGlassPotMetalStainedGlassChill0.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionGauge.ocr" "TradeGlassPotMetalStainedGlassChill1.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassChill.o1" "TradeGlassPotMetalStainedGlassGas.c1r"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcess.ocr" "TradeGlassPotMetalStainedGlassGas.c2r"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionGauge.ocr" "TradeGlassPotMetalStainedGlassGas.b"
		;
connectAttr "TradeGlassPotMetalStainedGlassMelt0.o" "TradeGlassPotMetalStainedGlassMelt.i1[0]"
		;
connectAttr "TradeGlassPotMetalStainedGlassMelt1.o" "TradeGlassPotMetalStainedGlassMelt.i1[1]"
		;
connectAttr "TradeGlassPotMetalStainedGlassMelt2.o" "TradeGlassPotMetalStainedGlassMelt.i1[2]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyGauge.ocr" "TradeGlassPotMetalStainedGlassMelt0.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcess.ocr" "TradeGlassPotMetalStainedGlassMelt1.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionGauge.ocr" "TradeGlassPotMetalStainedGlassMelt2.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassGrainGauge.ocr" "TradeGlassPotMetalStainedGlassContact.c1r"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeGauge.ocr" "TradeGlassPotMetalStainedGlassContact.c2r"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcess.ocr" "TradeGlassPotMetalStainedGlassContact.b"
		;
connectAttr "TradeGlassPotMetalStainedGlassBearing0.o" "TradeGlassPotMetalStainedGlassBearing.i1[0]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBearing1.o" "TradeGlassPotMetalStainedGlassBearing.i1[1]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBearing2.o" "TradeGlassPotMetalStainedGlassBearing.i1[2]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBearing3.o" "TradeGlassPotMetalStainedGlassBearing.i1[3]"
		;
connectAttr "TradeGlassPotMetalStainedGlassGas.opr" "TradeGlassPotMetalStainedGlassBearing0.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassContact.opr" "TradeGlassPotMetalStainedGlassBearing1.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeGauge.ocr" "TradeGlassPotMetalStainedGlassBearing2.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassInclusionGauge.ocr" "TradeGlassPotMetalStainedGlassBearing3.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassProfile0.o" "TradeGlassPotMetalStainedGlassProfile.i1[0]"
		;
connectAttr "TradeGlassPotMetalStainedGlassProfile1.o" "TradeGlassPotMetalStainedGlassProfile.i1[1]"
		;
connectAttr "TradeGlassPotMetalStainedGlassProfile2.o" "TradeGlassPotMetalStainedGlassProfile.i1[2]"
		;
connectAttr "TradeGlassPotMetalStainedGlassGas.opr" "TradeGlassPotMetalStainedGlassProfile0.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassContact.opr" "TradeGlassPotMetalStainedGlassProfile1.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassGrainGauge.ocr" "TradeGlassPotMetalStainedGlassProfile2.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour0.o" "TradeGlassPotMetalStainedGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour1.o" "TradeGlassPotMetalStainedGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour2.o" "TradeGlassPotMetalStainedGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour3.o" "TradeGlassPotMetalStainedGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassPotMetalStainedGlassMelt.o1" "TradeGlassPotMetalStainedGlassBodyColour0.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassProcess.ocr" "TradeGlassPotMetalStainedGlassBodyColour1.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassContact.opr" "TradeGlassPotMetalStainedGlassBodyColour2.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeGauge.ocr" "TradeGlassPotMetalStainedGlassBodyColour3.i1"
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour.o1" "TradeGlassPotMetalStainedGlassPigment.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassBearing.o1" "TradeGlassPotMetalStainedGlassScatter.v"
		;
connectAttr "TradeGlassPotMetalStainedGlassPigment.oc" "TradeGlassPotMetalStainedGlass.transmission_color"
		;
connectAttr "TradeGlassPotMetalStainedGlassPigment.oc" "TradeGlassPotMetalStainedGlass.base_color"
		;
connectAttr "TradeGlassPotMetalStainedGlassScatter.ocr" "TradeGlassPotMetalStainedGlass.specular_roughness"
		;
connectAttr "TradeGlassPotMetalStainedGlassStrike.o" "TradeGlassPotMetalStainedGlass.n"
		;
connectAttr "TradeGlassPotMetalStainedGlassProfile.o1" "TradeGlassPotMetalStainedGlassStrike.bv"
		;
connectAttr "TradeGlassPotMetalStainedGlass.out" "TradeGlassPotMetalStainedGlassSG.ss"
		;
connectAttr "TradeGlassPotMetalStainedGlassBenchShape.iog" "TradeGlassPotMetalStainedGlassSG.dsm"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassSG.msg" "materialInfo10.sg";
connectAttr "TradeGlassPotMetalStainedGlassProfile.o1" "TradeGlassPotMetalStainedGlassReading.i1x"
		;
connectAttr "TradeGlassPotMetalStainedGlassScatter.ocr" "TradeGlassPotMetalStainedGlassReading.i1y"
		;
connectAttr "TradeGlassFlashedGlassBodyChart.o" "TradeGlassFlashedGlassBody.uv";
connectAttr "TradeGlassFlashedGlassBodyChart.ofs" "TradeGlassFlashedGlassBody.fs"
		;
connectAttr "TradeGlassFlashedGlassBody.ocr" "TradeGlassFlashedGlassBodyGauge.v"
		;
connectAttr "TradeGlassFlashedGlassProcessChart.o" "TradeGlassFlashedGlassProcess.uv"
		;
connectAttr "TradeGlassFlashedGlassProcessChart.ofs" "TradeGlassFlashedGlassProcess.fs"
		;
connectAttr "TradeGlassFlashedGlassProcess.ocr" "TradeGlassFlashedGlassProcessGauge.v"
		;
connectAttr "TradeGlassFlashedGlassInclusionChart.o" "TradeGlassFlashedGlassInclusion.uv"
		;
connectAttr "TradeGlassFlashedGlassInclusionChart.ofs" "TradeGlassFlashedGlassInclusion.fs"
		;
connectAttr "TradeGlassFlashedGlassInclusion.ocr" "TradeGlassFlashedGlassInclusionGauge.v"
		;
connectAttr "TradeGlassFlashedGlassGrainLayout.o" "TradeGlassFlashedGlassGrain.uv"
		;
connectAttr "TradeGlassFlashedGlassGrainLayout.ofs" "TradeGlassFlashedGlassGrain.fs"
		;
connectAttr "TradeGlassFlashedGlassEdgeChart.o" "TradeGlassFlashedGlassEdge.uv";
connectAttr "TradeGlassFlashedGlassEdgeChart.ofs" "TradeGlassFlashedGlassEdge.fs"
		;
connectAttr "TradeGlassFlashedGlassEdge.ocr" "TradeGlassFlashedGlassEdgeGauge.v"
		;
connectAttr "TradeGlassFlashedGlassProcessGauge.ocr" "TradeGlassFlashedGlassCover.v"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat0.o" "TradeGlassFlashedGlassRaisedCoat.i1[0]"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat1.o" "TradeGlassFlashedGlassRaisedCoat.i1[1]"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat2.o" "TradeGlassFlashedGlassRaisedCoat.i1[2]"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat3.o" "TradeGlassFlashedGlassRaisedCoat.i1[3]"
		;
connectAttr "TradeGlassFlashedGlassBodyGauge.ocr" "TradeGlassFlashedGlassRaisedCoat0.i1"
		;
connectAttr "TradeGlassFlashedGlassProcessGauge.ocr" "TradeGlassFlashedGlassRaisedCoat1.i1"
		;
connectAttr "TradeGlassFlashedGlassInclusionGauge.ocr" "TradeGlassFlashedGlassRaisedCoat2.i1"
		;
connectAttr "TradeGlassFlashedGlassCover.ocr" "TradeGlassFlashedGlassRaisedCoat3.i1"
		;
connectAttr "TradeGlassFlashedGlassInclusionGauge.ocr" "TradeGlassFlashedGlassGround.c1r"
		;
connectAttr "TradeGlassFlashedGlassBodyGauge.ocr" "TradeGlassFlashedGlassGround.c2r"
		;
connectAttr "TradeGlassFlashedGlassCover.ocr" "TradeGlassFlashedGlassGround.b";
connectAttr "TradeGlassFlashedGlassGrain.ocr" "TradeGlassFlashedGlassContact.c1r"
		;
connectAttr "TradeGlassFlashedGlassEdgeGauge.ocr" "TradeGlassFlashedGlassContact.c2r"
		;
connectAttr "TradeGlassFlashedGlassProcessGauge.ocr" "TradeGlassFlashedGlassContact.b"
		;
connectAttr "TradeGlassFlashedGlassBearing0.o" "TradeGlassFlashedGlassBearing.i1[0]"
		;
connectAttr "TradeGlassFlashedGlassBearing1.o" "TradeGlassFlashedGlassBearing.i1[1]"
		;
connectAttr "TradeGlassFlashedGlassBearing2.o" "TradeGlassFlashedGlassBearing.i1[2]"
		;
connectAttr "TradeGlassFlashedGlassBearing3.o" "TradeGlassFlashedGlassBearing.i1[3]"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat.o1" "TradeGlassFlashedGlassBearing0.i1"
		;
connectAttr "TradeGlassFlashedGlassContact.opr" "TradeGlassFlashedGlassBearing1.i1"
		;
connectAttr "TradeGlassFlashedGlassEdgeGauge.ocr" "TradeGlassFlashedGlassBearing2.i1"
		;
connectAttr "TradeGlassFlashedGlassInclusionGauge.ocr" "TradeGlassFlashedGlassBearing3.i1"
		;
connectAttr "TradeGlassFlashedGlassProfile0.o" "TradeGlassFlashedGlassProfile.i1[0]"
		;
connectAttr "TradeGlassFlashedGlassProfile1.o" "TradeGlassFlashedGlassProfile.i1[1]"
		;
connectAttr "TradeGlassFlashedGlassProfile2.o" "TradeGlassFlashedGlassProfile.i1[2]"
		;
connectAttr "TradeGlassFlashedGlassRaisedCoat.o1" "TradeGlassFlashedGlassProfile0.i1"
		;
connectAttr "TradeGlassFlashedGlassContact.opr" "TradeGlassFlashedGlassProfile1.i1"
		;
connectAttr "TradeGlassFlashedGlassGrain.ocr" "TradeGlassFlashedGlassProfile2.i1"
		;
connectAttr "TradeGlassFlashedGlassBodyColour0.o" "TradeGlassFlashedGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassFlashedGlassBodyColour1.o" "TradeGlassFlashedGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassFlashedGlassBodyColour2.o" "TradeGlassFlashedGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassFlashedGlassBodyColour3.o" "TradeGlassFlashedGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassFlashedGlassGround.opr" "TradeGlassFlashedGlassBodyColour0.i1"
		;
connectAttr "TradeGlassFlashedGlassProcessGauge.ocr" "TradeGlassFlashedGlassBodyColour1.i1"
		;
connectAttr "TradeGlassFlashedGlassContact.opr" "TradeGlassFlashedGlassBodyColour2.i1"
		;
connectAttr "TradeGlassFlashedGlassEdgeGauge.ocr" "TradeGlassFlashedGlassBodyColour3.i1"
		;
connectAttr "TradeGlassFlashedGlassBodyColour.o1" "TradeGlassFlashedGlassPigment.v"
		;
connectAttr "TradeGlassFlashedGlassBearing.o1" "TradeGlassFlashedGlassScatter.v"
		;
connectAttr "TradeGlassFlashedGlassPigment.oc" "TradeGlassFlashedGlass.transmission_color"
		;
connectAttr "TradeGlassFlashedGlassPigment.oc" "TradeGlassFlashedGlass.base_color"
		;
connectAttr "TradeGlassFlashedGlassScatter.ocr" "TradeGlassFlashedGlass.specular_roughness"
		;
connectAttr "TradeGlassFlashedGlassStrike.o" "TradeGlassFlashedGlass.n";
connectAttr "TradeGlassFlashedGlassProfile.o1" "TradeGlassFlashedGlassStrike.bv"
		;
connectAttr "TradeGlassFlashedGlass.out" "TradeGlassFlashedGlassSG.ss";
connectAttr "TradeGlassFlashedGlassBenchShape.iog" "TradeGlassFlashedGlassSG.dsm"
		 -na;
connectAttr "TradeGlassFlashedGlassSG.msg" "materialInfo11.sg";
connectAttr "TradeGlassFlashedGlassProfile.o1" "TradeGlassFlashedGlassReading.i1x"
		;
connectAttr "TradeGlassFlashedGlassScatter.ocr" "TradeGlassFlashedGlassReading.i1y"
		;
connectAttr "TradeGlassOpalGlassBodyChart.o" "TradeGlassOpalGlassBody.uv";
connectAttr "TradeGlassOpalGlassBodyChart.ofs" "TradeGlassOpalGlassBody.fs";
connectAttr "TradeGlassOpalGlassBody.ocr" "TradeGlassOpalGlassBodyGauge.v";
connectAttr "TradeGlassOpalGlassProcessChart.o" "TradeGlassOpalGlassProcess.uv";
connectAttr "TradeGlassOpalGlassProcessChart.ofs" "TradeGlassOpalGlassProcess.fs"
		;
connectAttr "TradeGlassOpalGlassProcess.ocr" "TradeGlassOpalGlassProcessGauge.v"
		;
connectAttr "TradeGlassOpalGlassInclusionChart.o" "TradeGlassOpalGlassInclusion.uv"
		;
connectAttr "TradeGlassOpalGlassInclusionChart.ofs" "TradeGlassOpalGlassInclusion.fs"
		;
connectAttr "TradeGlassOpalGlassInclusion.ocr" "TradeGlassOpalGlassInclusionGauge.v"
		;
connectAttr "TradeGlassOpalGlassGrainChart.o" "TradeGlassOpalGlassGrain.uv";
connectAttr "TradeGlassOpalGlassGrainChart.ofs" "TradeGlassOpalGlassGrain.fs";
connectAttr "TradeGlassOpalGlassGrain.ocr" "TradeGlassOpalGlassGrainGauge.v";
connectAttr "TradeGlassOpalGlassEdgeChart.o" "TradeGlassOpalGlassEdge.uv";
connectAttr "TradeGlassOpalGlassEdgeChart.ofs" "TradeGlassOpalGlassEdge.fs";
connectAttr "TradeGlassOpalGlassEdge.ocr" "TradeGlassOpalGlassEdgeGauge.v";
connectAttr "TradeGlassOpalGlassInclusionGauge.ocr" "TradeGlassOpalGlassFrit.v";
connectAttr "TradeGlassOpalGlassPool0.o" "TradeGlassOpalGlassPool.i1[0]";
connectAttr "TradeGlassOpalGlassPool1.o" "TradeGlassOpalGlassPool.i1[1]";
connectAttr "TradeGlassOpalGlassPool2.o" "TradeGlassOpalGlassPool.i1[2]";
connectAttr "TradeGlassOpalGlassBodyGauge.ocr" "TradeGlassOpalGlassPool0.i1";
connectAttr "TradeGlassOpalGlassProcessGauge.ocr" "TradeGlassOpalGlassPool1.i1";
connectAttr "TradeGlassOpalGlassFrit.ocr" "TradeGlassOpalGlassPool2.i1";
connectAttr "TradeGlassOpalGlassBodyGauge.ocr" "TradeGlassOpalGlassVitrify.c1r";
connectAttr "TradeGlassOpalGlassProcessGauge.ocr" "TradeGlassOpalGlassVitrify.c2r"
		;
connectAttr "TradeGlassOpalGlassFrit.ocr" "TradeGlassOpalGlassVitrify.b";
connectAttr "TradeGlassOpalGlassGrainGauge.ocr" "TradeGlassOpalGlassContact.c1r"
		;
connectAttr "TradeGlassOpalGlassEdgeGauge.ocr" "TradeGlassOpalGlassContact.c2r";
connectAttr "TradeGlassOpalGlassProcessGauge.ocr" "TradeGlassOpalGlassContact.b"
		;
connectAttr "TradeGlassOpalGlassBearing0.o" "TradeGlassOpalGlassBearing.i1[0]";
connectAttr "TradeGlassOpalGlassBearing1.o" "TradeGlassOpalGlassBearing.i1[1]";
connectAttr "TradeGlassOpalGlassBearing2.o" "TradeGlassOpalGlassBearing.i1[2]";
connectAttr "TradeGlassOpalGlassBearing3.o" "TradeGlassOpalGlassBearing.i1[3]";
connectAttr "TradeGlassOpalGlassPool.o1" "TradeGlassOpalGlassBearing0.i1";
connectAttr "TradeGlassOpalGlassContact.opr" "TradeGlassOpalGlassBearing1.i1";
connectAttr "TradeGlassOpalGlassEdgeGauge.ocr" "TradeGlassOpalGlassBearing2.i1";
connectAttr "TradeGlassOpalGlassInclusionGauge.ocr" "TradeGlassOpalGlassBearing3.i1"
		;
connectAttr "TradeGlassOpalGlassProfile0.o" "TradeGlassOpalGlassProfile.i1[0]";
connectAttr "TradeGlassOpalGlassProfile1.o" "TradeGlassOpalGlassProfile.i1[1]";
connectAttr "TradeGlassOpalGlassProfile2.o" "TradeGlassOpalGlassProfile.i1[2]";
connectAttr "TradeGlassOpalGlassPool.o1" "TradeGlassOpalGlassProfile0.i1";
connectAttr "TradeGlassOpalGlassContact.opr" "TradeGlassOpalGlassProfile1.i1";
connectAttr "TradeGlassOpalGlassGrainGauge.ocr" "TradeGlassOpalGlassProfile2.i1"
		;
connectAttr "TradeGlassOpalGlassBodyColour0.o" "TradeGlassOpalGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassOpalGlassBodyColour1.o" "TradeGlassOpalGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassOpalGlassBodyColour2.o" "TradeGlassOpalGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassOpalGlassBodyColour3.o" "TradeGlassOpalGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassOpalGlassVitrify.opr" "TradeGlassOpalGlassBodyColour0.i1"
		;
connectAttr "TradeGlassOpalGlassProcessGauge.ocr" "TradeGlassOpalGlassBodyColour1.i1"
		;
connectAttr "TradeGlassOpalGlassContact.opr" "TradeGlassOpalGlassBodyColour2.i1"
		;
connectAttr "TradeGlassOpalGlassEdgeGauge.ocr" "TradeGlassOpalGlassBodyColour3.i1"
		;
connectAttr "TradeGlassOpalGlassBodyColour.o1" "TradeGlassOpalGlassPigment.v";
connectAttr "TradeGlassOpalGlassBearing.o1" "TradeGlassOpalGlassScatter.v";
connectAttr "TradeGlassOpalGlassPigment.oc" "TradeGlassOpalGlass.transmission_color"
		;
connectAttr "TradeGlassOpalGlassPigment.oc" "TradeGlassOpalGlass.subsurface_color"
		;
connectAttr "TradeGlassOpalGlassPigment.oc" "TradeGlassOpalGlass.base_color";
connectAttr "TradeGlassOpalGlassScatter.ocr" "TradeGlassOpalGlass.specular_roughness"
		;
connectAttr "TradeGlassOpalGlassStrike.o" "TradeGlassOpalGlass.n";
connectAttr "TradeGlassOpalGlassProfile.o1" "TradeGlassOpalGlassStrike.bv";
connectAttr "TradeGlassOpalGlass.out" "TradeGlassOpalGlassSG.ss";
connectAttr "TradeGlassOpalGlassBenchShape.iog" "TradeGlassOpalGlassSG.dsm" -na;
connectAttr "TradeGlassOpalGlassSG.msg" "materialInfo12.sg";
connectAttr "TradeGlassOpalGlassProfile.o1" "TradeGlassOpalGlassReading.i1x";
connectAttr "TradeGlassOpalGlassScatter.ocr" "TradeGlassOpalGlassReading.i1y";
connectAttr "TradeGlassCutLeadCrystalBodyLayout.o" "TradeGlassCutLeadCrystalBody.uv"
		;
connectAttr "TradeGlassCutLeadCrystalBodyLayout.ofs" "TradeGlassCutLeadCrystalBody.fs"
		;
connectAttr "TradeGlassCutLeadCrystalProcessLayout.o" "TradeGlassCutLeadCrystalProcess.uv"
		;
connectAttr "TradeGlassCutLeadCrystalProcessLayout.ofs" "TradeGlassCutLeadCrystalProcess.fs"
		;
connectAttr "TradeGlassCutLeadCrystalInclusionLayout.o" "TradeGlassCutLeadCrystalInclusion.uv"
		;
connectAttr "TradeGlassCutLeadCrystalInclusionLayout.ofs" "TradeGlassCutLeadCrystalInclusion.fs"
		;
connectAttr "TradeGlassCutLeadCrystalGrainLayout.o" "TradeGlassCutLeadCrystalGrain.uv"
		;
connectAttr "TradeGlassCutLeadCrystalGrainLayout.ofs" "TradeGlassCutLeadCrystalGrain.fs"
		;
connectAttr "TradeGlassCutLeadCrystalEdgeLayout.o" "TradeGlassCutLeadCrystalEdge.uv"
		;
connectAttr "TradeGlassCutLeadCrystalEdgeLayout.ofs" "TradeGlassCutLeadCrystalEdge.fs"
		;
connectAttr "TradeGlassCutLeadCrystalProcess.ocr" "TradeGlassCutLeadCrystalPolisher.v"
		;
connectAttr "TradeGlassCutLeadCrystalFacet0.o" "TradeGlassCutLeadCrystalFacet.i1[0]"
		;
connectAttr "TradeGlassCutLeadCrystalFacet1.o" "TradeGlassCutLeadCrystalFacet.i1[1]"
		;
connectAttr "TradeGlassCutLeadCrystalFacet2.o" "TradeGlassCutLeadCrystalFacet.i1[2]"
		;
connectAttr "TradeGlassCutLeadCrystalBody.ocr" "TradeGlassCutLeadCrystalFacet0.i1"
		;
connectAttr "TradeGlassCutLeadCrystalPolisher.ocr" "TradeGlassCutLeadCrystalFacet1.i1"
		;
connectAttr "TradeGlassCutLeadCrystalInclusion.ocr" "TradeGlassCutLeadCrystalFacet2.i1"
		;
connectAttr "TradeGlassCutLeadCrystalPolisher.ocr" "TradeGlassCutLeadCrystalGleam.c1r"
		;
connectAttr "TradeGlassCutLeadCrystalInclusion.ocr" "TradeGlassCutLeadCrystalGleam.c2r"
		;
connectAttr "TradeGlassCutLeadCrystalBody.ocr" "TradeGlassCutLeadCrystalGleam.b"
		;
connectAttr "TradeGlassCutLeadCrystalGrain.ocr" "TradeGlassCutLeadCrystalContact.c1r"
		;
connectAttr "TradeGlassCutLeadCrystalEdge.ocr" "TradeGlassCutLeadCrystalContact.c2r"
		;
connectAttr "TradeGlassCutLeadCrystalProcess.ocr" "TradeGlassCutLeadCrystalContact.b"
		;
connectAttr "TradeGlassCutLeadCrystalBearing0.o" "TradeGlassCutLeadCrystalBearing.i1[0]"
		;
connectAttr "TradeGlassCutLeadCrystalBearing1.o" "TradeGlassCutLeadCrystalBearing.i1[1]"
		;
connectAttr "TradeGlassCutLeadCrystalBearing2.o" "TradeGlassCutLeadCrystalBearing.i1[2]"
		;
connectAttr "TradeGlassCutLeadCrystalBearing3.o" "TradeGlassCutLeadCrystalBearing.i1[3]"
		;
connectAttr "TradeGlassCutLeadCrystalFacet.o1" "TradeGlassCutLeadCrystalBearing0.i1"
		;
connectAttr "TradeGlassCutLeadCrystalContact.opr" "TradeGlassCutLeadCrystalBearing1.i1"
		;
connectAttr "TradeGlassCutLeadCrystalEdge.ocr" "TradeGlassCutLeadCrystalBearing2.i1"
		;
connectAttr "TradeGlassCutLeadCrystalInclusion.ocr" "TradeGlassCutLeadCrystalBearing3.i1"
		;
connectAttr "TradeGlassCutLeadCrystalProfile0.o" "TradeGlassCutLeadCrystalProfile.i1[0]"
		;
connectAttr "TradeGlassCutLeadCrystalProfile1.o" "TradeGlassCutLeadCrystalProfile.i1[1]"
		;
connectAttr "TradeGlassCutLeadCrystalProfile2.o" "TradeGlassCutLeadCrystalProfile.i1[2]"
		;
connectAttr "TradeGlassCutLeadCrystalFacet.o1" "TradeGlassCutLeadCrystalProfile0.i1"
		;
connectAttr "TradeGlassCutLeadCrystalContact.opr" "TradeGlassCutLeadCrystalProfile1.i1"
		;
connectAttr "TradeGlassCutLeadCrystalGrain.ocr" "TradeGlassCutLeadCrystalProfile2.i1"
		;
connectAttr "TradeGlassCutLeadCrystalBodyColour0.o" "TradeGlassCutLeadCrystalBodyColour.i1[0]"
		;
connectAttr "TradeGlassCutLeadCrystalBodyColour1.o" "TradeGlassCutLeadCrystalBodyColour.i1[1]"
		;
connectAttr "TradeGlassCutLeadCrystalBodyColour2.o" "TradeGlassCutLeadCrystalBodyColour.i1[2]"
		;
connectAttr "TradeGlassCutLeadCrystalBodyColour3.o" "TradeGlassCutLeadCrystalBodyColour.i1[3]"
		;
connectAttr "TradeGlassCutLeadCrystalGleam.opr" "TradeGlassCutLeadCrystalBodyColour0.i1"
		;
connectAttr "TradeGlassCutLeadCrystalProcess.ocr" "TradeGlassCutLeadCrystalBodyColour1.i1"
		;
connectAttr "TradeGlassCutLeadCrystalContact.opr" "TradeGlassCutLeadCrystalBodyColour2.i1"
		;
connectAttr "TradeGlassCutLeadCrystalEdge.ocr" "TradeGlassCutLeadCrystalBodyColour3.i1"
		;
connectAttr "TradeGlassCutLeadCrystalBodyColour.o1" "TradeGlassCutLeadCrystalPigment.v"
		;
connectAttr "TradeGlassCutLeadCrystalBearing.o1" "TradeGlassCutLeadCrystalScatter.v"
		;
connectAttr "TradeGlassCutLeadCrystalPigment.oc" "TradeGlassCutLeadCrystal.transmission_color"
		;
connectAttr "TradeGlassCutLeadCrystalPigment.oc" "TradeGlassCutLeadCrystal.base_color"
		;
connectAttr "TradeGlassCutLeadCrystalScatter.ocr" "TradeGlassCutLeadCrystal.specular_roughness"
		;
connectAttr "TradeGlassCutLeadCrystalStrike.o" "TradeGlassCutLeadCrystal.n";
connectAttr "TradeGlassCutLeadCrystalProfile.o1" "TradeGlassCutLeadCrystalStrike.bv"
		;
connectAttr "TradeGlassCutLeadCrystal.out" "TradeGlassCutLeadCrystalSG.ss";
connectAttr "TradeGlassCutLeadCrystalBenchShape.iog" "TradeGlassCutLeadCrystalSG.dsm"
		 -na;
connectAttr "TradeGlassCutLeadCrystalSG.msg" "materialInfo13.sg";
connectAttr "TradeGlassCutLeadCrystalProfile.o1" "TradeGlassCutLeadCrystalReading.i1x"
		;
connectAttr "TradeGlassCutLeadCrystalScatter.ocr" "TradeGlassCutLeadCrystalReading.i1y"
		;
connectAttr "TradeGlassPressedGlassBodyLayout.o" "TradeGlassPressedGlassBody.uv"
		;
connectAttr "TradeGlassPressedGlassBodyLayout.ofs" "TradeGlassPressedGlassBody.fs"
		;
connectAttr "TradeGlassPressedGlassProcessLayout.o" "TradeGlassPressedGlassProcess.uv"
		;
connectAttr "TradeGlassPressedGlassProcessLayout.ofs" "TradeGlassPressedGlassProcess.fs"
		;
connectAttr "TradeGlassPressedGlassInclusionLayout.o" "TradeGlassPressedGlassInclusion.uv"
		;
connectAttr "TradeGlassPressedGlassInclusionLayout.ofs" "TradeGlassPressedGlassInclusion.fs"
		;
connectAttr "TradeGlassPressedGlassGrainChart.o" "TradeGlassPressedGlassGrain.uv"
		;
connectAttr "TradeGlassPressedGlassGrainChart.ofs" "TradeGlassPressedGlassGrain.fs"
		;
connectAttr "TradeGlassPressedGlassGrain.ocr" "TradeGlassPressedGlassGrainGauge.v"
		;
connectAttr "TradeGlassPressedGlassEdgeLayout.o" "TradeGlassPressedGlassEdge.uv"
		;
connectAttr "TradeGlassPressedGlassEdgeLayout.ofs" "TradeGlassPressedGlassEdge.fs"
		;
connectAttr "TradeGlassPressedGlassBody.ocr" "TradeGlassPressedGlassPress.v";
connectAttr "TradeGlassPressedGlassImpression0.o" "TradeGlassPressedGlassImpression.i1[0]"
		;
connectAttr "TradeGlassPressedGlassImpression1.o" "TradeGlassPressedGlassImpression.i1[1]"
		;
connectAttr "TradeGlassPressedGlassImpression2.o" "TradeGlassPressedGlassImpression.i1[2]"
		;
connectAttr "TradeGlassPressedGlassBody.ocr" "TradeGlassPressedGlassImpression0.i1"
		;
connectAttr "TradeGlassPressedGlassProcess.ocr" "TradeGlassPressedGlassImpression1.i1"
		;
connectAttr "TradeGlassPressedGlassInclusion.ocr" "TradeGlassPressedGlassImpression2.i1"
		;
connectAttr "TradeGlassPressedGlassProcess.ocr" "TradeGlassPressedGlassVent.c1r"
		;
connectAttr "TradeGlassPressedGlassInclusion.ocr" "TradeGlassPressedGlassVent.c2r"
		;
connectAttr "TradeGlassPressedGlassPress.ocr" "TradeGlassPressedGlassVent.b";
connectAttr "TradeGlassPressedGlassGrainGauge.ocr" "TradeGlassPressedGlassContact.c1r"
		;
connectAttr "TradeGlassPressedGlassEdge.ocr" "TradeGlassPressedGlassContact.c2r"
		;
connectAttr "TradeGlassPressedGlassProcess.ocr" "TradeGlassPressedGlassContact.b"
		;
connectAttr "TradeGlassPressedGlassBearing0.o" "TradeGlassPressedGlassBearing.i1[0]"
		;
connectAttr "TradeGlassPressedGlassBearing1.o" "TradeGlassPressedGlassBearing.i1[1]"
		;
connectAttr "TradeGlassPressedGlassBearing2.o" "TradeGlassPressedGlassBearing.i1[2]"
		;
connectAttr "TradeGlassPressedGlassBearing3.o" "TradeGlassPressedGlassBearing.i1[3]"
		;
connectAttr "TradeGlassPressedGlassImpression.o1" "TradeGlassPressedGlassBearing0.i1"
		;
connectAttr "TradeGlassPressedGlassContact.opr" "TradeGlassPressedGlassBearing1.i1"
		;
connectAttr "TradeGlassPressedGlassEdge.ocr" "TradeGlassPressedGlassBearing2.i1"
		;
connectAttr "TradeGlassPressedGlassInclusion.ocr" "TradeGlassPressedGlassBearing3.i1"
		;
connectAttr "TradeGlassPressedGlassProfile0.o" "TradeGlassPressedGlassProfile.i1[0]"
		;
connectAttr "TradeGlassPressedGlassProfile1.o" "TradeGlassPressedGlassProfile.i1[1]"
		;
connectAttr "TradeGlassPressedGlassProfile2.o" "TradeGlassPressedGlassProfile.i1[2]"
		;
connectAttr "TradeGlassPressedGlassImpression.o1" "TradeGlassPressedGlassProfile0.i1"
		;
connectAttr "TradeGlassPressedGlassContact.opr" "TradeGlassPressedGlassProfile1.i1"
		;
connectAttr "TradeGlassPressedGlassGrainGauge.ocr" "TradeGlassPressedGlassProfile2.i1"
		;
connectAttr "TradeGlassPressedGlassBodyColour0.o" "TradeGlassPressedGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassPressedGlassBodyColour1.o" "TradeGlassPressedGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassPressedGlassBodyColour2.o" "TradeGlassPressedGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassPressedGlassBodyColour3.o" "TradeGlassPressedGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassPressedGlassVent.opr" "TradeGlassPressedGlassBodyColour0.i1"
		;
connectAttr "TradeGlassPressedGlassProcess.ocr" "TradeGlassPressedGlassBodyColour1.i1"
		;
connectAttr "TradeGlassPressedGlassContact.opr" "TradeGlassPressedGlassBodyColour2.i1"
		;
connectAttr "TradeGlassPressedGlassEdge.ocr" "TradeGlassPressedGlassBodyColour3.i1"
		;
connectAttr "TradeGlassPressedGlassBodyColour.o1" "TradeGlassPressedGlassPigment.v"
		;
connectAttr "TradeGlassPressedGlassBearing.o1" "TradeGlassPressedGlassScatter.v"
		;
connectAttr "TradeGlassPressedGlassPigment.oc" "TradeGlassPressedGlass.transmission_color"
		;
connectAttr "TradeGlassPressedGlassPigment.oc" "TradeGlassPressedGlass.base_color"
		;
connectAttr "TradeGlassPressedGlassScatter.ocr" "TradeGlassPressedGlass.specular_roughness"
		;
connectAttr "TradeGlassPressedGlassStrike.o" "TradeGlassPressedGlass.n";
connectAttr "TradeGlassPressedGlassProfile.o1" "TradeGlassPressedGlassStrike.bv"
		;
connectAttr "TradeGlassPressedGlass.out" "TradeGlassPressedGlassSG.ss";
connectAttr "TradeGlassPressedGlassBenchShape.iog" "TradeGlassPressedGlassSG.dsm"
		 -na;
connectAttr "TradeGlassPressedGlassSG.msg" "materialInfo14.sg";
connectAttr "TradeGlassPressedGlassProfile.o1" "TradeGlassPressedGlassReading.i1x"
		;
connectAttr "TradeGlassPressedGlassScatter.ocr" "TradeGlassPressedGlassReading.i1y"
		;
connectAttr "TradeGlassGreenBottleGlassBodyLayout.o" "TradeGlassGreenBottleGlassBody.uv"
		;
connectAttr "TradeGlassGreenBottleGlassBodyLayout.ofs" "TradeGlassGreenBottleGlassBody.fs"
		;
connectAttr "TradeGlassGreenBottleGlassProcessChart.o" "TradeGlassGreenBottleGlassProcess.uv"
		;
connectAttr "TradeGlassGreenBottleGlassProcessChart.ofs" "TradeGlassGreenBottleGlassProcess.fs"
		;
connectAttr "TradeGlassGreenBottleGlassProcess.ocr" "TradeGlassGreenBottleGlassProcessGauge.v"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionChart.o" "TradeGlassGreenBottleGlassInclusion.uv"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionChart.ofs" "TradeGlassGreenBottleGlassInclusion.fs"
		;
connectAttr "TradeGlassGreenBottleGlassInclusion.ocr" "TradeGlassGreenBottleGlassInclusionGauge.v"
		;
connectAttr "TradeGlassGreenBottleGlassGrainChart.o" "TradeGlassGreenBottleGlassGrain.uv"
		;
connectAttr "TradeGlassGreenBottleGlassGrainChart.ofs" "TradeGlassGreenBottleGlassGrain.fs"
		;
connectAttr "TradeGlassGreenBottleGlassGrain.ocr" "TradeGlassGreenBottleGlassGrainGauge.v"
		;
connectAttr "TradeGlassGreenBottleGlassEdgeLayout.o" "TradeGlassGreenBottleGlassEdge.uv"
		;
connectAttr "TradeGlassGreenBottleGlassEdgeLayout.ofs" "TradeGlassGreenBottleGlassEdge.fs"
		;
connectAttr "TradeGlassGreenBottleGlassChill0.o" "TradeGlassGreenBottleGlassChill.i1[0]"
		;
connectAttr "TradeGlassGreenBottleGlassChill1.o" "TradeGlassGreenBottleGlassChill.i1[1]"
		;
connectAttr "TradeGlassGreenBottleGlassBody.ocr" "TradeGlassGreenBottleGlassChill0.i1"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionGauge.ocr" "TradeGlassGreenBottleGlassChill1.i1"
		;
connectAttr "TradeGlassGreenBottleGlassChill.o1" "TradeGlassGreenBottleGlassGas.c1r"
		;
connectAttr "TradeGlassGreenBottleGlassProcessGauge.ocr" "TradeGlassGreenBottleGlassGas.c2r"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionGauge.ocr" "TradeGlassGreenBottleGlassGas.b"
		;
connectAttr "TradeGlassGreenBottleGlassMelt0.o" "TradeGlassGreenBottleGlassMelt.i1[0]"
		;
connectAttr "TradeGlassGreenBottleGlassMelt1.o" "TradeGlassGreenBottleGlassMelt.i1[1]"
		;
connectAttr "TradeGlassGreenBottleGlassMelt2.o" "TradeGlassGreenBottleGlassMelt.i1[2]"
		;
connectAttr "TradeGlassGreenBottleGlassBody.ocr" "TradeGlassGreenBottleGlassMelt0.i1"
		;
connectAttr "TradeGlassGreenBottleGlassProcessGauge.ocr" "TradeGlassGreenBottleGlassMelt1.i1"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionGauge.ocr" "TradeGlassGreenBottleGlassMelt2.i1"
		;
connectAttr "TradeGlassGreenBottleGlassGrainGauge.ocr" "TradeGlassGreenBottleGlassContact.c1r"
		;
connectAttr "TradeGlassGreenBottleGlassEdge.ocr" "TradeGlassGreenBottleGlassContact.c2r"
		;
connectAttr "TradeGlassGreenBottleGlassProcessGauge.ocr" "TradeGlassGreenBottleGlassContact.b"
		;
connectAttr "TradeGlassGreenBottleGlassBearing0.o" "TradeGlassGreenBottleGlassBearing.i1[0]"
		;
connectAttr "TradeGlassGreenBottleGlassBearing1.o" "TradeGlassGreenBottleGlassBearing.i1[1]"
		;
connectAttr "TradeGlassGreenBottleGlassBearing2.o" "TradeGlassGreenBottleGlassBearing.i1[2]"
		;
connectAttr "TradeGlassGreenBottleGlassBearing3.o" "TradeGlassGreenBottleGlassBearing.i1[3]"
		;
connectAttr "TradeGlassGreenBottleGlassGas.opr" "TradeGlassGreenBottleGlassBearing0.i1"
		;
connectAttr "TradeGlassGreenBottleGlassContact.opr" "TradeGlassGreenBottleGlassBearing1.i1"
		;
connectAttr "TradeGlassGreenBottleGlassEdge.ocr" "TradeGlassGreenBottleGlassBearing2.i1"
		;
connectAttr "TradeGlassGreenBottleGlassInclusionGauge.ocr" "TradeGlassGreenBottleGlassBearing3.i1"
		;
connectAttr "TradeGlassGreenBottleGlassProfile0.o" "TradeGlassGreenBottleGlassProfile.i1[0]"
		;
connectAttr "TradeGlassGreenBottleGlassProfile1.o" "TradeGlassGreenBottleGlassProfile.i1[1]"
		;
connectAttr "TradeGlassGreenBottleGlassProfile2.o" "TradeGlassGreenBottleGlassProfile.i1[2]"
		;
connectAttr "TradeGlassGreenBottleGlassGas.opr" "TradeGlassGreenBottleGlassProfile0.i1"
		;
connectAttr "TradeGlassGreenBottleGlassContact.opr" "TradeGlassGreenBottleGlassProfile1.i1"
		;
connectAttr "TradeGlassGreenBottleGlassGrainGauge.ocr" "TradeGlassGreenBottleGlassProfile2.i1"
		;
connectAttr "TradeGlassGreenBottleGlassBodyColour0.o" "TradeGlassGreenBottleGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassGreenBottleGlassBodyColour1.o" "TradeGlassGreenBottleGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassGreenBottleGlassBodyColour2.o" "TradeGlassGreenBottleGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassGreenBottleGlassBodyColour3.o" "TradeGlassGreenBottleGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassGreenBottleGlassMelt.o1" "TradeGlassGreenBottleGlassBodyColour0.i1"
		;
connectAttr "TradeGlassGreenBottleGlassProcessGauge.ocr" "TradeGlassGreenBottleGlassBodyColour1.i1"
		;
connectAttr "TradeGlassGreenBottleGlassContact.opr" "TradeGlassGreenBottleGlassBodyColour2.i1"
		;
connectAttr "TradeGlassGreenBottleGlassEdge.ocr" "TradeGlassGreenBottleGlassBodyColour3.i1"
		;
connectAttr "TradeGlassGreenBottleGlassBodyColour.o1" "TradeGlassGreenBottleGlassPigment.v"
		;
connectAttr "TradeGlassGreenBottleGlassBearing.o1" "TradeGlassGreenBottleGlassScatter.v"
		;
connectAttr "TradeGlassGreenBottleGlassPigment.oc" "TradeGlassGreenBottleGlass.transmission_color"
		;
connectAttr "TradeGlassGreenBottleGlassPigment.oc" "TradeGlassGreenBottleGlass.base_color"
		;
connectAttr "TradeGlassGreenBottleGlassScatter.ocr" "TradeGlassGreenBottleGlass.specular_roughness"
		;
connectAttr "TradeGlassGreenBottleGlassStrike.o" "TradeGlassGreenBottleGlass.n";
connectAttr "TradeGlassGreenBottleGlassProfile.o1" "TradeGlassGreenBottleGlassStrike.bv"
		;
connectAttr "TradeGlassGreenBottleGlass.out" "TradeGlassGreenBottleGlassSG.ss";
connectAttr "TradeGlassGreenBottleGlassBenchShape.iog" "TradeGlassGreenBottleGlassSG.dsm"
		 -na;
connectAttr "TradeGlassGreenBottleGlassSG.msg" "materialInfo15.sg";
connectAttr "TradeGlassGreenBottleGlassProfile.o1" "TradeGlassGreenBottleGlassReading.i1x"
		;
connectAttr "TradeGlassGreenBottleGlassScatter.ocr" "TradeGlassGreenBottleGlassReading.i1y"
		;
connectAttr "TradeGlassBrownBottleGlassBodyLayout.o" "TradeGlassBrownBottleGlassBody.uv"
		;
connectAttr "TradeGlassBrownBottleGlassBodyLayout.ofs" "TradeGlassBrownBottleGlassBody.fs"
		;
connectAttr "TradeGlassBrownBottleGlassProcessLayout.o" "TradeGlassBrownBottleGlassProcess.uv"
		;
connectAttr "TradeGlassBrownBottleGlassProcessLayout.ofs" "TradeGlassBrownBottleGlassProcess.fs"
		;
connectAttr "TradeGlassBrownBottleGlassInclusionChart.o" "TradeGlassBrownBottleGlassInclusion.uv"
		;
connectAttr "TradeGlassBrownBottleGlassInclusionChart.ofs" "TradeGlassBrownBottleGlassInclusion.fs"
		;
connectAttr "TradeGlassBrownBottleGlassInclusion.ocr" "TradeGlassBrownBottleGlassInclusionGauge.v"
		;
connectAttr "TradeGlassBrownBottleGlassGrainChart.o" "TradeGlassBrownBottleGlassGrain.uv"
		;
connectAttr "TradeGlassBrownBottleGlassGrainChart.ofs" "TradeGlassBrownBottleGlassGrain.fs"
		;
connectAttr "TradeGlassBrownBottleGlassGrain.ocr" "TradeGlassBrownBottleGlassGrainGauge.v"
		;
connectAttr "TradeGlassBrownBottleGlassEdgeLayout.o" "TradeGlassBrownBottleGlassEdge.uv"
		;
connectAttr "TradeGlassBrownBottleGlassEdgeLayout.ofs" "TradeGlassBrownBottleGlassEdge.fs"
		;
connectAttr "TradeGlassBrownBottleGlassDraw0.o" "TradeGlassBrownBottleGlassDraw.i1[0]"
		;
connectAttr "TradeGlassBrownBottleGlassDraw1.o" "TradeGlassBrownBottleGlassDraw.i1[1]"
		;
connectAttr "TradeGlassBrownBottleGlassProcess.ocr" "TradeGlassBrownBottleGlassDraw0.i1"
		;
connectAttr "TradeGlassBrownBottleGlassBody.ocr" "TradeGlassBrownBottleGlassDraw1.i1"
		;
connectAttr "TradeGlassBrownBottleGlassDraw.o1" "TradeGlassBrownBottleGlassRoller.c1r"
		;
connectAttr "TradeGlassBrownBottleGlassInclusionGauge.ocr" "TradeGlassBrownBottleGlassRoller.c2r"
		;
connectAttr "TradeGlassBrownBottleGlassBody.ocr" "TradeGlassBrownBottleGlassRoller.b"
		;
connectAttr "TradeGlassBrownBottleGlassRibbon0.o" "TradeGlassBrownBottleGlassRibbon.i1[0]"
		;
connectAttr "TradeGlassBrownBottleGlassRibbon1.o" "TradeGlassBrownBottleGlassRibbon.i1[1]"
		;
connectAttr "TradeGlassBrownBottleGlassRibbon2.o" "TradeGlassBrownBottleGlassRibbon.i1[2]"
		;
connectAttr "TradeGlassBrownBottleGlassBody.ocr" "TradeGlassBrownBottleGlassRibbon0.i1"
		;
connectAttr "TradeGlassBrownBottleGlassDraw.o1" "TradeGlassBrownBottleGlassRibbon1.i1"
		;
connectAttr "TradeGlassBrownBottleGlassInclusionGauge.ocr" "TradeGlassBrownBottleGlassRibbon2.i1"
		;
connectAttr "TradeGlassBrownBottleGlassGrainGauge.ocr" "TradeGlassBrownBottleGlassContact.c1r"
		;
connectAttr "TradeGlassBrownBottleGlassEdge.ocr" "TradeGlassBrownBottleGlassContact.c2r"
		;
connectAttr "TradeGlassBrownBottleGlassProcess.ocr" "TradeGlassBrownBottleGlassContact.b"
		;
connectAttr "TradeGlassBrownBottleGlassBearing0.o" "TradeGlassBrownBottleGlassBearing.i1[0]"
		;
connectAttr "TradeGlassBrownBottleGlassBearing1.o" "TradeGlassBrownBottleGlassBearing.i1[1]"
		;
connectAttr "TradeGlassBrownBottleGlassBearing2.o" "TradeGlassBrownBottleGlassBearing.i1[2]"
		;
connectAttr "TradeGlassBrownBottleGlassBearing3.o" "TradeGlassBrownBottleGlassBearing.i1[3]"
		;
connectAttr "TradeGlassBrownBottleGlassRoller.opr" "TradeGlassBrownBottleGlassBearing0.i1"
		;
connectAttr "TradeGlassBrownBottleGlassContact.opr" "TradeGlassBrownBottleGlassBearing1.i1"
		;
connectAttr "TradeGlassBrownBottleGlassEdge.ocr" "TradeGlassBrownBottleGlassBearing2.i1"
		;
connectAttr "TradeGlassBrownBottleGlassInclusionGauge.ocr" "TradeGlassBrownBottleGlassBearing3.i1"
		;
connectAttr "TradeGlassBrownBottleGlassProfile0.o" "TradeGlassBrownBottleGlassProfile.i1[0]"
		;
connectAttr "TradeGlassBrownBottleGlassProfile1.o" "TradeGlassBrownBottleGlassProfile.i1[1]"
		;
connectAttr "TradeGlassBrownBottleGlassProfile2.o" "TradeGlassBrownBottleGlassProfile.i1[2]"
		;
connectAttr "TradeGlassBrownBottleGlassRoller.opr" "TradeGlassBrownBottleGlassProfile0.i1"
		;
connectAttr "TradeGlassBrownBottleGlassContact.opr" "TradeGlassBrownBottleGlassProfile1.i1"
		;
connectAttr "TradeGlassBrownBottleGlassGrainGauge.ocr" "TradeGlassBrownBottleGlassProfile2.i1"
		;
connectAttr "TradeGlassBrownBottleGlassBodyColour0.o" "TradeGlassBrownBottleGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassBrownBottleGlassBodyColour1.o" "TradeGlassBrownBottleGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassBrownBottleGlassBodyColour2.o" "TradeGlassBrownBottleGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassBrownBottleGlassBodyColour3.o" "TradeGlassBrownBottleGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassBrownBottleGlassRibbon.o1" "TradeGlassBrownBottleGlassBodyColour0.i1"
		;
connectAttr "TradeGlassBrownBottleGlassProcess.ocr" "TradeGlassBrownBottleGlassBodyColour1.i1"
		;
connectAttr "TradeGlassBrownBottleGlassContact.opr" "TradeGlassBrownBottleGlassBodyColour2.i1"
		;
connectAttr "TradeGlassBrownBottleGlassEdge.ocr" "TradeGlassBrownBottleGlassBodyColour3.i1"
		;
connectAttr "TradeGlassBrownBottleGlassBodyColour.o1" "TradeGlassBrownBottleGlassPigment.v"
		;
connectAttr "TradeGlassBrownBottleGlassBearing.o1" "TradeGlassBrownBottleGlassScatter.v"
		;
connectAttr "TradeGlassBrownBottleGlassPigment.oc" "TradeGlassBrownBottleGlass.transmission_color"
		;
connectAttr "TradeGlassBrownBottleGlassPigment.oc" "TradeGlassBrownBottleGlass.base_color"
		;
connectAttr "TradeGlassBrownBottleGlassScatter.ocr" "TradeGlassBrownBottleGlass.specular_roughness"
		;
connectAttr "TradeGlassBrownBottleGlassStrike.o" "TradeGlassBrownBottleGlass.n";
connectAttr "TradeGlassBrownBottleGlassProfile.o1" "TradeGlassBrownBottleGlassStrike.bv"
		;
connectAttr "TradeGlassBrownBottleGlass.out" "TradeGlassBrownBottleGlassSG.ss";
connectAttr "TradeGlassBrownBottleGlassBenchShape.iog" "TradeGlassBrownBottleGlassSG.dsm"
		 -na;
connectAttr "TradeGlassBrownBottleGlassSG.msg" "materialInfo16.sg";
connectAttr "TradeGlassBrownBottleGlassProfile.o1" "TradeGlassBrownBottleGlassReading.i1x"
		;
connectAttr "TradeGlassBrownBottleGlassScatter.ocr" "TradeGlassBrownBottleGlassReading.i1y"
		;
connectAttr "TradeGlassMirroredGlassBodyLayout.o" "TradeGlassMirroredGlassBody.uv"
		;
connectAttr "TradeGlassMirroredGlassBodyLayout.ofs" "TradeGlassMirroredGlassBody.fs"
		;
connectAttr "TradeGlassMirroredGlassProcessChart.o" "TradeGlassMirroredGlassProcess.uv"
		;
connectAttr "TradeGlassMirroredGlassProcessChart.ofs" "TradeGlassMirroredGlassProcess.fs"
		;
connectAttr "TradeGlassMirroredGlassProcess.ocr" "TradeGlassMirroredGlassProcessGauge.v"
		;
connectAttr "TradeGlassMirroredGlassInclusionChart.o" "TradeGlassMirroredGlassInclusion.uv"
		;
connectAttr "TradeGlassMirroredGlassInclusionChart.ofs" "TradeGlassMirroredGlassInclusion.fs"
		;
connectAttr "TradeGlassMirroredGlassInclusion.ocr" "TradeGlassMirroredGlassInclusionGauge.v"
		;
connectAttr "TradeGlassMirroredGlassGrainLayout.o" "TradeGlassMirroredGlassGrain.uv"
		;
connectAttr "TradeGlassMirroredGlassGrainLayout.ofs" "TradeGlassMirroredGlassGrain.fs"
		;
connectAttr "TradeGlassMirroredGlassEdgeChart.o" "TradeGlassMirroredGlassEdge.uv"
		;
connectAttr "TradeGlassMirroredGlassEdgeChart.ofs" "TradeGlassMirroredGlassEdge.fs"
		;
connectAttr "TradeGlassMirroredGlassEdge.ocr" "TradeGlassMirroredGlassEdgeGauge.v"
		;
connectAttr "TradeGlassMirroredGlassProcessGauge.ocr" "TradeGlassMirroredGlassCover.v"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat0.o" "TradeGlassMirroredGlassRaisedCoat.i1[0]"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat1.o" "TradeGlassMirroredGlassRaisedCoat.i1[1]"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat2.o" "TradeGlassMirroredGlassRaisedCoat.i1[2]"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat3.o" "TradeGlassMirroredGlassRaisedCoat.i1[3]"
		;
connectAttr "TradeGlassMirroredGlassBody.ocr" "TradeGlassMirroredGlassRaisedCoat0.i1"
		;
connectAttr "TradeGlassMirroredGlassProcessGauge.ocr" "TradeGlassMirroredGlassRaisedCoat1.i1"
		;
connectAttr "TradeGlassMirroredGlassInclusionGauge.ocr" "TradeGlassMirroredGlassRaisedCoat2.i1"
		;
connectAttr "TradeGlassMirroredGlassCover.ocr" "TradeGlassMirroredGlassRaisedCoat3.i1"
		;
connectAttr "TradeGlassMirroredGlassInclusionGauge.ocr" "TradeGlassMirroredGlassGround.c1r"
		;
connectAttr "TradeGlassMirroredGlassBody.ocr" "TradeGlassMirroredGlassGround.c2r"
		;
connectAttr "TradeGlassMirroredGlassCover.ocr" "TradeGlassMirroredGlassGround.b"
		;
connectAttr "TradeGlassMirroredGlassGrain.ocr" "TradeGlassMirroredGlassContact.c1r"
		;
connectAttr "TradeGlassMirroredGlassEdgeGauge.ocr" "TradeGlassMirroredGlassContact.c2r"
		;
connectAttr "TradeGlassMirroredGlassProcessGauge.ocr" "TradeGlassMirroredGlassContact.b"
		;
connectAttr "TradeGlassMirroredGlassBearing0.o" "TradeGlassMirroredGlassBearing.i1[0]"
		;
connectAttr "TradeGlassMirroredGlassBearing1.o" "TradeGlassMirroredGlassBearing.i1[1]"
		;
connectAttr "TradeGlassMirroredGlassBearing2.o" "TradeGlassMirroredGlassBearing.i1[2]"
		;
connectAttr "TradeGlassMirroredGlassBearing3.o" "TradeGlassMirroredGlassBearing.i1[3]"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat.o1" "TradeGlassMirroredGlassBearing0.i1"
		;
connectAttr "TradeGlassMirroredGlassContact.opr" "TradeGlassMirroredGlassBearing1.i1"
		;
connectAttr "TradeGlassMirroredGlassEdgeGauge.ocr" "TradeGlassMirroredGlassBearing2.i1"
		;
connectAttr "TradeGlassMirroredGlassInclusionGauge.ocr" "TradeGlassMirroredGlassBearing3.i1"
		;
connectAttr "TradeGlassMirroredGlassProfile0.o" "TradeGlassMirroredGlassProfile.i1[0]"
		;
connectAttr "TradeGlassMirroredGlassProfile1.o" "TradeGlassMirroredGlassProfile.i1[1]"
		;
connectAttr "TradeGlassMirroredGlassProfile2.o" "TradeGlassMirroredGlassProfile.i1[2]"
		;
connectAttr "TradeGlassMirroredGlassRaisedCoat.o1" "TradeGlassMirroredGlassProfile0.i1"
		;
connectAttr "TradeGlassMirroredGlassContact.opr" "TradeGlassMirroredGlassProfile1.i1"
		;
connectAttr "TradeGlassMirroredGlassGrain.ocr" "TradeGlassMirroredGlassProfile2.i1"
		;
connectAttr "TradeGlassMirroredGlassBodyColour0.o" "TradeGlassMirroredGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassMirroredGlassBodyColour1.o" "TradeGlassMirroredGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassMirroredGlassBodyColour2.o" "TradeGlassMirroredGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassMirroredGlassBodyColour3.o" "TradeGlassMirroredGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassMirroredGlassGround.opr" "TradeGlassMirroredGlassBodyColour0.i1"
		;
connectAttr "TradeGlassMirroredGlassProcessGauge.ocr" "TradeGlassMirroredGlassBodyColour1.i1"
		;
connectAttr "TradeGlassMirroredGlassContact.opr" "TradeGlassMirroredGlassBodyColour2.i1"
		;
connectAttr "TradeGlassMirroredGlassEdgeGauge.ocr" "TradeGlassMirroredGlassBodyColour3.i1"
		;
connectAttr "TradeGlassMirroredGlassBodyColour.o1" "TradeGlassMirroredGlassPigment.v"
		;
connectAttr "TradeGlassMirroredGlassBearing.o1" "TradeGlassMirroredGlassScatter.v"
		;
connectAttr "TradeGlassMirroredGlassPigment.oc" "TradeGlassMirroredGlass.base_color"
		;
connectAttr "TradeGlassMirroredGlassScatter.ocr" "TradeGlassMirroredGlass.specular_roughness"
		;
connectAttr "TradeGlassMirroredGlassStrike.o" "TradeGlassMirroredGlass.n";
connectAttr "TradeGlassMirroredGlassProfile.o1" "TradeGlassMirroredGlassStrike.bv"
		;
connectAttr "TradeGlassMirroredGlass.out" "TradeGlassMirroredGlassSG.ss";
connectAttr "TradeGlassMirroredGlassBenchShape.iog" "TradeGlassMirroredGlassSG.dsm"
		 -na;
connectAttr "TradeGlassMirroredGlassSG.msg" "materialInfo17.sg";
connectAttr "TradeGlassMirroredGlassProfile.o1" "TradeGlassMirroredGlassReading.i1x"
		;
connectAttr "TradeGlassMirroredGlassScatter.ocr" "TradeGlassMirroredGlassReading.i1y"
		;
connectAttr "TradeGlassSilveredGlassBodyChart.o" "TradeGlassSilveredGlassBody.uv"
		;
connectAttr "TradeGlassSilveredGlassBodyChart.ofs" "TradeGlassSilveredGlassBody.fs"
		;
connectAttr "TradeGlassSilveredGlassBody.ocr" "TradeGlassSilveredGlassBodyGauge.v"
		;
connectAttr "TradeGlassSilveredGlassProcessChart.o" "TradeGlassSilveredGlassProcess.uv"
		;
connectAttr "TradeGlassSilveredGlassProcessChart.ofs" "TradeGlassSilveredGlassProcess.fs"
		;
connectAttr "TradeGlassSilveredGlassProcess.ocr" "TradeGlassSilveredGlassProcessGauge.v"
		;
connectAttr "TradeGlassSilveredGlassInclusionChart.o" "TradeGlassSilveredGlassInclusion.uv"
		;
connectAttr "TradeGlassSilveredGlassInclusionChart.ofs" "TradeGlassSilveredGlassInclusion.fs"
		;
connectAttr "TradeGlassSilveredGlassInclusion.ocr" "TradeGlassSilveredGlassInclusionGauge.v"
		;
connectAttr "TradeGlassSilveredGlassGrainChart.o" "TradeGlassSilveredGlassGrain.uv"
		;
connectAttr "TradeGlassSilveredGlassGrainChart.ofs" "TradeGlassSilveredGlassGrain.fs"
		;
connectAttr "TradeGlassSilveredGlassGrain.ocr" "TradeGlassSilveredGlassGrainGauge.v"
		;
connectAttr "TradeGlassSilveredGlassEdgeChart.o" "TradeGlassSilveredGlassEdge.uv"
		;
connectAttr "TradeGlassSilveredGlassEdgeChart.ofs" "TradeGlassSilveredGlassEdge.fs"
		;
connectAttr "TradeGlassSilveredGlassEdge.ocr" "TradeGlassSilveredGlassEdgeGauge.v"
		;
connectAttr "TradeGlassSilveredGlassInclusionGauge.ocr" "TradeGlassSilveredGlassPlatelet.v"
		;
connectAttr "TradeGlassSilveredGlassPlatelet.ocr" "TradeGlassSilveredGlassFlakes.c1r"
		;
connectAttr "TradeGlassSilveredGlassBodyGauge.ocr" "TradeGlassSilveredGlassFlakes.c2r"
		;
connectAttr "TradeGlassSilveredGlassProcessGauge.ocr" "TradeGlassSilveredGlassFlakes.b"
		;
connectAttr "TradeGlassSilveredGlassSpecimen0.o" "TradeGlassSilveredGlassSpecimen.i1[0]"
		;
connectAttr "TradeGlassSilveredGlassSpecimen1.o" "TradeGlassSilveredGlassSpecimen.i1[1]"
		;
connectAttr "TradeGlassSilveredGlassSpecimen2.o" "TradeGlassSilveredGlassSpecimen.i1[2]"
		;
connectAttr "TradeGlassSilveredGlassPlatelet.ocr" "TradeGlassSilveredGlassSpecimen0.i1"
		;
connectAttr "TradeGlassSilveredGlassBodyGauge.ocr" "TradeGlassSilveredGlassSpecimen1.i1"
		;
connectAttr "TradeGlassSilveredGlassProcessGauge.ocr" "TradeGlassSilveredGlassSpecimen2.i1"
		;
connectAttr "TradeGlassSilveredGlassGrainGauge.ocr" "TradeGlassSilveredGlassContact.c1r"
		;
connectAttr "TradeGlassSilveredGlassEdgeGauge.ocr" "TradeGlassSilveredGlassContact.c2r"
		;
connectAttr "TradeGlassSilveredGlassProcessGauge.ocr" "TradeGlassSilveredGlassContact.b"
		;
connectAttr "TradeGlassSilveredGlassBearing0.o" "TradeGlassSilveredGlassBearing.i1[0]"
		;
connectAttr "TradeGlassSilveredGlassBearing1.o" "TradeGlassSilveredGlassBearing.i1[1]"
		;
connectAttr "TradeGlassSilveredGlassBearing2.o" "TradeGlassSilveredGlassBearing.i1[2]"
		;
connectAttr "TradeGlassSilveredGlassBearing3.o" "TradeGlassSilveredGlassBearing.i1[3]"
		;
connectAttr "TradeGlassSilveredGlassFlakes.opr" "TradeGlassSilveredGlassBearing0.i1"
		;
connectAttr "TradeGlassSilveredGlassContact.opr" "TradeGlassSilveredGlassBearing1.i1"
		;
connectAttr "TradeGlassSilveredGlassEdgeGauge.ocr" "TradeGlassSilveredGlassBearing2.i1"
		;
connectAttr "TradeGlassSilveredGlassInclusionGauge.ocr" "TradeGlassSilveredGlassBearing3.i1"
		;
connectAttr "TradeGlassSilveredGlassProfile0.o" "TradeGlassSilveredGlassProfile.i1[0]"
		;
connectAttr "TradeGlassSilveredGlassProfile1.o" "TradeGlassSilveredGlassProfile.i1[1]"
		;
connectAttr "TradeGlassSilveredGlassProfile2.o" "TradeGlassSilveredGlassProfile.i1[2]"
		;
connectAttr "TradeGlassSilveredGlassFlakes.opr" "TradeGlassSilveredGlassProfile0.i1"
		;
connectAttr "TradeGlassSilveredGlassContact.opr" "TradeGlassSilveredGlassProfile1.i1"
		;
connectAttr "TradeGlassSilveredGlassGrainGauge.ocr" "TradeGlassSilveredGlassProfile2.i1"
		;
connectAttr "TradeGlassSilveredGlassBodyColour0.o" "TradeGlassSilveredGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassSilveredGlassBodyColour1.o" "TradeGlassSilveredGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassSilveredGlassBodyColour2.o" "TradeGlassSilveredGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassSilveredGlassBodyColour3.o" "TradeGlassSilveredGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassSilveredGlassSpecimen.o1" "TradeGlassSilveredGlassBodyColour0.i1"
		;
connectAttr "TradeGlassSilveredGlassProcessGauge.ocr" "TradeGlassSilveredGlassBodyColour1.i1"
		;
connectAttr "TradeGlassSilveredGlassContact.opr" "TradeGlassSilveredGlassBodyColour2.i1"
		;
connectAttr "TradeGlassSilveredGlassEdgeGauge.ocr" "TradeGlassSilveredGlassBodyColour3.i1"
		;
connectAttr "TradeGlassSilveredGlassBodyColour.o1" "TradeGlassSilveredGlassPigment.v"
		;
connectAttr "TradeGlassSilveredGlassBearing.o1" "TradeGlassSilveredGlassScatter.v"
		;
connectAttr "TradeGlassSilveredGlassPigment.oc" "TradeGlassSilveredGlass.base_color"
		;
connectAttr "TradeGlassSilveredGlassScatter.ocr" "TradeGlassSilveredGlass.specular_roughness"
		;
connectAttr "TradeGlassSilveredGlassStrike.o" "TradeGlassSilveredGlass.n";
connectAttr "TradeGlassSilveredGlassProfile.o1" "TradeGlassSilveredGlassStrike.bv"
		;
connectAttr "TradeGlassSilveredGlass.out" "TradeGlassSilveredGlassSG.ss";
connectAttr "TradeGlassSilveredGlassBenchShape.iog" "TradeGlassSilveredGlassSG.dsm"
		 -na;
connectAttr "TradeGlassSilveredGlassSG.msg" "materialInfo18.sg";
connectAttr "TradeGlassSilveredGlassProfile.o1" "TradeGlassSilveredGlassReading.i1x"
		;
connectAttr "TradeGlassSilveredGlassScatter.ocr" "TradeGlassSilveredGlassReading.i1y"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyLayout.o" "TradeGlassFlintOpticalGlassBody.uv"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyLayout.ofs" "TradeGlassFlintOpticalGlassBody.fs"
		;
connectAttr "TradeGlassFlintOpticalGlassProcessLayout.o" "TradeGlassFlintOpticalGlassProcess.uv"
		;
connectAttr "TradeGlassFlintOpticalGlassProcessLayout.ofs" "TradeGlassFlintOpticalGlassProcess.fs"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusionChart.o" "TradeGlassFlintOpticalGlassInclusion.uv"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusionChart.ofs" "TradeGlassFlintOpticalGlassInclusion.fs"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusion.ocr" "TradeGlassFlintOpticalGlassInclusionGauge.v"
		;
connectAttr "TradeGlassFlintOpticalGlassGrainLayout.o" "TradeGlassFlintOpticalGlassGrain.uv"
		;
connectAttr "TradeGlassFlintOpticalGlassGrainLayout.ofs" "TradeGlassFlintOpticalGlassGrain.fs"
		;
connectAttr "TradeGlassFlintOpticalGlassEdgeLayout.o" "TradeGlassFlintOpticalGlassEdge.uv"
		;
connectAttr "TradeGlassFlintOpticalGlassEdgeLayout.ofs" "TradeGlassFlintOpticalGlassEdge.fs"
		;
connectAttr "TradeGlassFlintOpticalGlassProcess.ocr" "TradeGlassFlintOpticalGlassPolisher.v"
		;
connectAttr "TradeGlassFlintOpticalGlassFacet0.o" "TradeGlassFlintOpticalGlassFacet.i1[0]"
		;
connectAttr "TradeGlassFlintOpticalGlassFacet1.o" "TradeGlassFlintOpticalGlassFacet.i1[1]"
		;
connectAttr "TradeGlassFlintOpticalGlassFacet2.o" "TradeGlassFlintOpticalGlassFacet.i1[2]"
		;
connectAttr "TradeGlassFlintOpticalGlassBody.ocr" "TradeGlassFlintOpticalGlassFacet0.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassPolisher.ocr" "TradeGlassFlintOpticalGlassFacet1.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusionGauge.ocr" "TradeGlassFlintOpticalGlassFacet2.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassPolisher.ocr" "TradeGlassFlintOpticalGlassGleam.c1r"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusionGauge.ocr" "TradeGlassFlintOpticalGlassGleam.c2r"
		;
connectAttr "TradeGlassFlintOpticalGlassBody.ocr" "TradeGlassFlintOpticalGlassGleam.b"
		;
connectAttr "TradeGlassFlintOpticalGlassGrain.ocr" "TradeGlassFlintOpticalGlassContact.c1r"
		;
connectAttr "TradeGlassFlintOpticalGlassEdge.ocr" "TradeGlassFlintOpticalGlassContact.c2r"
		;
connectAttr "TradeGlassFlintOpticalGlassProcess.ocr" "TradeGlassFlintOpticalGlassContact.b"
		;
connectAttr "TradeGlassFlintOpticalGlassBearing0.o" "TradeGlassFlintOpticalGlassBearing.i1[0]"
		;
connectAttr "TradeGlassFlintOpticalGlassBearing1.o" "TradeGlassFlintOpticalGlassBearing.i1[1]"
		;
connectAttr "TradeGlassFlintOpticalGlassBearing2.o" "TradeGlassFlintOpticalGlassBearing.i1[2]"
		;
connectAttr "TradeGlassFlintOpticalGlassBearing3.o" "TradeGlassFlintOpticalGlassBearing.i1[3]"
		;
connectAttr "TradeGlassFlintOpticalGlassFacet.o1" "TradeGlassFlintOpticalGlassBearing0.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassContact.opr" "TradeGlassFlintOpticalGlassBearing1.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassEdge.ocr" "TradeGlassFlintOpticalGlassBearing2.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassInclusionGauge.ocr" "TradeGlassFlintOpticalGlassBearing3.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassProfile0.o" "TradeGlassFlintOpticalGlassProfile.i1[0]"
		;
connectAttr "TradeGlassFlintOpticalGlassProfile1.o" "TradeGlassFlintOpticalGlassProfile.i1[1]"
		;
connectAttr "TradeGlassFlintOpticalGlassProfile2.o" "TradeGlassFlintOpticalGlassProfile.i1[2]"
		;
connectAttr "TradeGlassFlintOpticalGlassFacet.o1" "TradeGlassFlintOpticalGlassProfile0.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassContact.opr" "TradeGlassFlintOpticalGlassProfile1.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassGrain.ocr" "TradeGlassFlintOpticalGlassProfile2.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyColour0.o" "TradeGlassFlintOpticalGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyColour1.o" "TradeGlassFlintOpticalGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyColour2.o" "TradeGlassFlintOpticalGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyColour3.o" "TradeGlassFlintOpticalGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassFlintOpticalGlassGleam.opr" "TradeGlassFlintOpticalGlassBodyColour0.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassProcess.ocr" "TradeGlassFlintOpticalGlassBodyColour1.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassContact.opr" "TradeGlassFlintOpticalGlassBodyColour2.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassEdge.ocr" "TradeGlassFlintOpticalGlassBodyColour3.i1"
		;
connectAttr "TradeGlassFlintOpticalGlassBodyColour.o1" "TradeGlassFlintOpticalGlassPigment.v"
		;
connectAttr "TradeGlassFlintOpticalGlassBearing.o1" "TradeGlassFlintOpticalGlassScatter.v"
		;
connectAttr "TradeGlassFlintOpticalGlassPigment.oc" "TradeGlassFlintOpticalGlass.transmission_color"
		;
connectAttr "TradeGlassFlintOpticalGlassPigment.oc" "TradeGlassFlintOpticalGlass.base_color"
		;
connectAttr "TradeGlassFlintOpticalGlassScatter.ocr" "TradeGlassFlintOpticalGlass.specular_roughness"
		;
connectAttr "TradeGlassFlintOpticalGlassStrike.o" "TradeGlassFlintOpticalGlass.n"
		;
connectAttr "TradeGlassFlintOpticalGlassProfile.o1" "TradeGlassFlintOpticalGlassStrike.bv"
		;
connectAttr "TradeGlassFlintOpticalGlass.out" "TradeGlassFlintOpticalGlassSG.ss"
		;
connectAttr "TradeGlassFlintOpticalGlassBenchShape.iog" "TradeGlassFlintOpticalGlassSG.dsm"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassSG.msg" "materialInfo19.sg";
connectAttr "TradeGlassFlintOpticalGlassProfile.o1" "TradeGlassFlintOpticalGlassReading.i1x"
		;
connectAttr "TradeGlassFlintOpticalGlassScatter.ocr" "TradeGlassFlintOpticalGlassReading.i1y"
		;
connectAttr "TradeGlassGlassPasteBodyLayout.o" "TradeGlassGlassPasteBody.uv";
connectAttr "TradeGlassGlassPasteBodyLayout.ofs" "TradeGlassGlassPasteBody.fs";
connectAttr "TradeGlassGlassPasteProcessLayout.o" "TradeGlassGlassPasteProcess.uv"
		;
connectAttr "TradeGlassGlassPasteProcessLayout.ofs" "TradeGlassGlassPasteProcess.fs"
		;
connectAttr "TradeGlassGlassPasteInclusionChart.o" "TradeGlassGlassPasteInclusion.uv"
		;
connectAttr "TradeGlassGlassPasteInclusionChart.ofs" "TradeGlassGlassPasteInclusion.fs"
		;
connectAttr "TradeGlassGlassPasteInclusion.ocr" "TradeGlassGlassPasteInclusionGauge.v"
		;
connectAttr "TradeGlassGlassPasteGrainLayout.o" "TradeGlassGlassPasteGrain.uv";
connectAttr "TradeGlassGlassPasteGrainLayout.ofs" "TradeGlassGlassPasteGrain.fs"
		;
connectAttr "TradeGlassGlassPasteEdgeChart.o" "TradeGlassGlassPasteEdge.uv";
connectAttr "TradeGlassGlassPasteEdgeChart.ofs" "TradeGlassGlassPasteEdge.fs";
connectAttr "TradeGlassGlassPasteEdge.ocr" "TradeGlassGlassPasteEdgeGauge.v";
connectAttr "TradeGlassGlassPasteBody.ocr" "TradeGlassGlassPastePress.v";
connectAttr "TradeGlassGlassPasteImpression0.o" "TradeGlassGlassPasteImpression.i1[0]"
		;
connectAttr "TradeGlassGlassPasteImpression1.o" "TradeGlassGlassPasteImpression.i1[1]"
		;
connectAttr "TradeGlassGlassPasteImpression2.o" "TradeGlassGlassPasteImpression.i1[2]"
		;
connectAttr "TradeGlassGlassPasteBody.ocr" "TradeGlassGlassPasteImpression0.i1";
connectAttr "TradeGlassGlassPasteProcess.ocr" "TradeGlassGlassPasteImpression1.i1"
		;
connectAttr "TradeGlassGlassPasteInclusionGauge.ocr" "TradeGlassGlassPasteImpression2.i1"
		;
connectAttr "TradeGlassGlassPasteProcess.ocr" "TradeGlassGlassPasteVent.c1r";
connectAttr "TradeGlassGlassPasteInclusionGauge.ocr" "TradeGlassGlassPasteVent.c2r"
		;
connectAttr "TradeGlassGlassPastePress.ocr" "TradeGlassGlassPasteVent.b";
connectAttr "TradeGlassGlassPasteGrain.ocr" "TradeGlassGlassPasteContact.c1r";
connectAttr "TradeGlassGlassPasteEdgeGauge.ocr" "TradeGlassGlassPasteContact.c2r"
		;
connectAttr "TradeGlassGlassPasteProcess.ocr" "TradeGlassGlassPasteContact.b";
connectAttr "TradeGlassGlassPasteBearing0.o" "TradeGlassGlassPasteBearing.i1[0]"
		;
connectAttr "TradeGlassGlassPasteBearing1.o" "TradeGlassGlassPasteBearing.i1[1]"
		;
connectAttr "TradeGlassGlassPasteBearing2.o" "TradeGlassGlassPasteBearing.i1[2]"
		;
connectAttr "TradeGlassGlassPasteBearing3.o" "TradeGlassGlassPasteBearing.i1[3]"
		;
connectAttr "TradeGlassGlassPasteImpression.o1" "TradeGlassGlassPasteBearing0.i1"
		;
connectAttr "TradeGlassGlassPasteContact.opr" "TradeGlassGlassPasteBearing1.i1";
connectAttr "TradeGlassGlassPasteEdgeGauge.ocr" "TradeGlassGlassPasteBearing2.i1"
		;
connectAttr "TradeGlassGlassPasteInclusionGauge.ocr" "TradeGlassGlassPasteBearing3.i1"
		;
connectAttr "TradeGlassGlassPasteProfile0.o" "TradeGlassGlassPasteProfile.i1[0]"
		;
connectAttr "TradeGlassGlassPasteProfile1.o" "TradeGlassGlassPasteProfile.i1[1]"
		;
connectAttr "TradeGlassGlassPasteProfile2.o" "TradeGlassGlassPasteProfile.i1[2]"
		;
connectAttr "TradeGlassGlassPasteImpression.o1" "TradeGlassGlassPasteProfile0.i1"
		;
connectAttr "TradeGlassGlassPasteContact.opr" "TradeGlassGlassPasteProfile1.i1";
connectAttr "TradeGlassGlassPasteGrain.ocr" "TradeGlassGlassPasteProfile2.i1";
connectAttr "TradeGlassGlassPasteBodyColour0.o" "TradeGlassGlassPasteBodyColour.i1[0]"
		;
connectAttr "TradeGlassGlassPasteBodyColour1.o" "TradeGlassGlassPasteBodyColour.i1[1]"
		;
connectAttr "TradeGlassGlassPasteBodyColour2.o" "TradeGlassGlassPasteBodyColour.i1[2]"
		;
connectAttr "TradeGlassGlassPasteBodyColour3.o" "TradeGlassGlassPasteBodyColour.i1[3]"
		;
connectAttr "TradeGlassGlassPasteVent.opr" "TradeGlassGlassPasteBodyColour0.i1";
connectAttr "TradeGlassGlassPasteProcess.ocr" "TradeGlassGlassPasteBodyColour1.i1"
		;
connectAttr "TradeGlassGlassPasteContact.opr" "TradeGlassGlassPasteBodyColour2.i1"
		;
connectAttr "TradeGlassGlassPasteEdgeGauge.ocr" "TradeGlassGlassPasteBodyColour3.i1"
		;
connectAttr "TradeGlassGlassPasteBodyColour.o1" "TradeGlassGlassPastePigment.v";
connectAttr "TradeGlassGlassPasteBearing.o1" "TradeGlassGlassPasteScatter.v";
connectAttr "TradeGlassGlassPastePigment.oc" "TradeGlassGlassPaste.transmission_color"
		;
connectAttr "TradeGlassGlassPastePigment.oc" "TradeGlassGlassPaste.subsurface_color"
		;
connectAttr "TradeGlassGlassPastePigment.oc" "TradeGlassGlassPaste.base_color";
connectAttr "TradeGlassGlassPasteScatter.ocr" "TradeGlassGlassPaste.specular_roughness"
		;
connectAttr "TradeGlassGlassPasteStrike.o" "TradeGlassGlassPaste.n";
connectAttr "TradeGlassGlassPasteProfile.o1" "TradeGlassGlassPasteStrike.bv";
connectAttr "TradeGlassGlassPaste.out" "TradeGlassGlassPasteSG.ss";
connectAttr "TradeGlassGlassPasteBenchShape.iog" "TradeGlassGlassPasteSG.dsm" -na
		;
connectAttr "TradeGlassGlassPasteSG.msg" "materialInfo20.sg";
connectAttr "TradeGlassGlassPasteProfile.o1" "TradeGlassGlassPasteReading.i1x";
connectAttr "TradeGlassGlassPasteScatter.ocr" "TradeGlassGlassPasteReading.i1y";
connectAttr "TradeGlassGlassBeadsBodyLayout.o" "TradeGlassGlassBeadsBody.uv";
connectAttr "TradeGlassGlassBeadsBodyLayout.ofs" "TradeGlassGlassBeadsBody.fs";
connectAttr "TradeGlassGlassBeadsProcessLayout.o" "TradeGlassGlassBeadsProcess.uv"
		;
connectAttr "TradeGlassGlassBeadsProcessLayout.ofs" "TradeGlassGlassBeadsProcess.fs"
		;
connectAttr "TradeGlassGlassBeadsInclusionChart.o" "TradeGlassGlassBeadsInclusion.uv"
		;
connectAttr "TradeGlassGlassBeadsInclusionChart.ofs" "TradeGlassGlassBeadsInclusion.fs"
		;
connectAttr "TradeGlassGlassBeadsInclusion.ocr" "TradeGlassGlassBeadsInclusionGauge.v"
		;
connectAttr "TradeGlassGlassBeadsGrainLayout.o" "TradeGlassGlassBeadsGrain.uv";
connectAttr "TradeGlassGlassBeadsGrainLayout.ofs" "TradeGlassGlassBeadsGrain.fs"
		;
connectAttr "TradeGlassGlassBeadsEdgeChart.o" "TradeGlassGlassBeadsEdge.uv";
connectAttr "TradeGlassGlassBeadsEdgeChart.ofs" "TradeGlassGlassBeadsEdge.fs";
connectAttr "TradeGlassGlassBeadsEdge.ocr" "TradeGlassGlassBeadsEdgeGauge.v";
connectAttr "TradeGlassGlassBeadsBody.ocr" "TradeGlassGlassBeadsPress.v";
connectAttr "TradeGlassGlassBeadsImpression0.o" "TradeGlassGlassBeadsImpression.i1[0]"
		;
connectAttr "TradeGlassGlassBeadsImpression1.o" "TradeGlassGlassBeadsImpression.i1[1]"
		;
connectAttr "TradeGlassGlassBeadsImpression2.o" "TradeGlassGlassBeadsImpression.i1[2]"
		;
connectAttr "TradeGlassGlassBeadsBody.ocr" "TradeGlassGlassBeadsImpression0.i1";
connectAttr "TradeGlassGlassBeadsProcess.ocr" "TradeGlassGlassBeadsImpression1.i1"
		;
connectAttr "TradeGlassGlassBeadsInclusionGauge.ocr" "TradeGlassGlassBeadsImpression2.i1"
		;
connectAttr "TradeGlassGlassBeadsProcess.ocr" "TradeGlassGlassBeadsVent.c1r";
connectAttr "TradeGlassGlassBeadsInclusionGauge.ocr" "TradeGlassGlassBeadsVent.c2r"
		;
connectAttr "TradeGlassGlassBeadsPress.ocr" "TradeGlassGlassBeadsVent.b";
connectAttr "TradeGlassGlassBeadsGrain.ocr" "TradeGlassGlassBeadsContact.c1r";
connectAttr "TradeGlassGlassBeadsEdgeGauge.ocr" "TradeGlassGlassBeadsContact.c2r"
		;
connectAttr "TradeGlassGlassBeadsProcess.ocr" "TradeGlassGlassBeadsContact.b";
connectAttr "TradeGlassGlassBeadsBearing0.o" "TradeGlassGlassBeadsBearing.i1[0]"
		;
connectAttr "TradeGlassGlassBeadsBearing1.o" "TradeGlassGlassBeadsBearing.i1[1]"
		;
connectAttr "TradeGlassGlassBeadsBearing2.o" "TradeGlassGlassBeadsBearing.i1[2]"
		;
connectAttr "TradeGlassGlassBeadsBearing3.o" "TradeGlassGlassBeadsBearing.i1[3]"
		;
connectAttr "TradeGlassGlassBeadsImpression.o1" "TradeGlassGlassBeadsBearing0.i1"
		;
connectAttr "TradeGlassGlassBeadsContact.opr" "TradeGlassGlassBeadsBearing1.i1";
connectAttr "TradeGlassGlassBeadsEdgeGauge.ocr" "TradeGlassGlassBeadsBearing2.i1"
		;
connectAttr "TradeGlassGlassBeadsInclusionGauge.ocr" "TradeGlassGlassBeadsBearing3.i1"
		;
connectAttr "TradeGlassGlassBeadsProfile0.o" "TradeGlassGlassBeadsProfile.i1[0]"
		;
connectAttr "TradeGlassGlassBeadsProfile1.o" "TradeGlassGlassBeadsProfile.i1[1]"
		;
connectAttr "TradeGlassGlassBeadsProfile2.o" "TradeGlassGlassBeadsProfile.i1[2]"
		;
connectAttr "TradeGlassGlassBeadsImpression.o1" "TradeGlassGlassBeadsProfile0.i1"
		;
connectAttr "TradeGlassGlassBeadsContact.opr" "TradeGlassGlassBeadsProfile1.i1";
connectAttr "TradeGlassGlassBeadsGrain.ocr" "TradeGlassGlassBeadsProfile2.i1";
connectAttr "TradeGlassGlassBeadsBodyColour0.o" "TradeGlassGlassBeadsBodyColour.i1[0]"
		;
connectAttr "TradeGlassGlassBeadsBodyColour1.o" "TradeGlassGlassBeadsBodyColour.i1[1]"
		;
connectAttr "TradeGlassGlassBeadsBodyColour2.o" "TradeGlassGlassBeadsBodyColour.i1[2]"
		;
connectAttr "TradeGlassGlassBeadsBodyColour3.o" "TradeGlassGlassBeadsBodyColour.i1[3]"
		;
connectAttr "TradeGlassGlassBeadsVent.opr" "TradeGlassGlassBeadsBodyColour0.i1";
connectAttr "TradeGlassGlassBeadsProcess.ocr" "TradeGlassGlassBeadsBodyColour1.i1"
		;
connectAttr "TradeGlassGlassBeadsContact.opr" "TradeGlassGlassBeadsBodyColour2.i1"
		;
connectAttr "TradeGlassGlassBeadsEdgeGauge.ocr" "TradeGlassGlassBeadsBodyColour3.i1"
		;
connectAttr "TradeGlassGlassBeadsBodyColour.o1" "TradeGlassGlassBeadsPigment.v";
connectAttr "TradeGlassGlassBeadsBearing.o1" "TradeGlassGlassBeadsScatter.v";
connectAttr "TradeGlassGlassBeadsPigment.oc" "TradeGlassGlassBeads.transmission_color"
		;
connectAttr "TradeGlassGlassBeadsPigment.oc" "TradeGlassGlassBeads.base_color";
connectAttr "TradeGlassGlassBeadsScatter.ocr" "TradeGlassGlassBeads.specular_roughness"
		;
connectAttr "TradeGlassGlassBeadsStrike.o" "TradeGlassGlassBeads.n";
connectAttr "TradeGlassGlassBeadsProfile.o1" "TradeGlassGlassBeadsStrike.bv";
connectAttr "TradeGlassGlassBeads.out" "TradeGlassGlassBeadsSG.ss";
connectAttr "TradeGlassGlassBeadsBenchShape.iog" "TradeGlassGlassBeadsSG.dsm" -na
		;
connectAttr "TradeGlassGlassBeadsSG.msg" "materialInfo21.sg";
connectAttr "TradeGlassGlassBeadsProfile.o1" "TradeGlassGlassBeadsReading.i1x";
connectAttr "TradeGlassGlassBeadsScatter.ocr" "TradeGlassGlassBeadsReading.i1y";
connectAttr "TradeGlassLampChimneyGlassBodyLayout.o" "TradeGlassLampChimneyGlassBody.uv"
		;
connectAttr "TradeGlassLampChimneyGlassBodyLayout.ofs" "TradeGlassLampChimneyGlassBody.fs"
		;
connectAttr "TradeGlassLampChimneyGlassProcessChart.o" "TradeGlassLampChimneyGlassProcess.uv"
		;
connectAttr "TradeGlassLampChimneyGlassProcessChart.ofs" "TradeGlassLampChimneyGlassProcess.fs"
		;
connectAttr "TradeGlassLampChimneyGlassProcess.ocr" "TradeGlassLampChimneyGlassProcessGauge.v"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionChart.o" "TradeGlassLampChimneyGlassInclusion.uv"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionChart.ofs" "TradeGlassLampChimneyGlassInclusion.fs"
		;
connectAttr "TradeGlassLampChimneyGlassInclusion.ocr" "TradeGlassLampChimneyGlassInclusionGauge.v"
		;
connectAttr "TradeGlassLampChimneyGlassGrainLayout.o" "TradeGlassLampChimneyGlassGrain.uv"
		;
connectAttr "TradeGlassLampChimneyGlassGrainLayout.ofs" "TradeGlassLampChimneyGlassGrain.fs"
		;
connectAttr "TradeGlassLampChimneyGlassEdgeChart.o" "TradeGlassLampChimneyGlassEdge.uv"
		;
connectAttr "TradeGlassLampChimneyGlassEdgeChart.ofs" "TradeGlassLampChimneyGlassEdge.fs"
		;
connectAttr "TradeGlassLampChimneyGlassEdge.ocr" "TradeGlassLampChimneyGlassEdgeGauge.v"
		;
connectAttr "TradeGlassLampChimneyGlassBody.ocr" "TradeGlassLampChimneyGlassCords.c1r"
		;
connectAttr "TradeGlassLampChimneyGlassProcessGauge.ocr" "TradeGlassLampChimneyGlassCords.c2r"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionGauge.ocr" "TradeGlassLampChimneyGlassCords.b"
		;
connectAttr "TradeGlassLampChimneyGlassSweep0.o" "TradeGlassLampChimneyGlassSweep.i1[0]"
		;
connectAttr "TradeGlassLampChimneyGlassSweep1.o" "TradeGlassLampChimneyGlassSweep.i1[1]"
		;
connectAttr "TradeGlassLampChimneyGlassSweep2.o" "TradeGlassLampChimneyGlassSweep.i1[2]"
		;
connectAttr "TradeGlassLampChimneyGlassCords.opr" "TradeGlassLampChimneyGlassSweep0.i1"
		;
connectAttr "TradeGlassLampChimneyGlassBody.ocr" "TradeGlassLampChimneyGlassSweep1.i1"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionGauge.ocr" "TradeGlassLampChimneyGlassSweep2.i1"
		;
connectAttr "TradeGlassLampChimneyGlassGather0.o" "TradeGlassLampChimneyGlassGather.i1[0]"
		;
connectAttr "TradeGlassLampChimneyGlassGather1.o" "TradeGlassLampChimneyGlassGather.i1[1]"
		;
connectAttr "TradeGlassLampChimneyGlassGather2.o" "TradeGlassLampChimneyGlassGather.i1[2]"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionGauge.ocr" "TradeGlassLampChimneyGlassGather0.i1"
		;
connectAttr "TradeGlassLampChimneyGlassProcessGauge.ocr" "TradeGlassLampChimneyGlassGather1.i1"
		;
connectAttr "TradeGlassLampChimneyGlassBody.ocr" "TradeGlassLampChimneyGlassGather2.i1"
		;
connectAttr "TradeGlassLampChimneyGlassGrain.ocr" "TradeGlassLampChimneyGlassContact.c1r"
		;
connectAttr "TradeGlassLampChimneyGlassEdgeGauge.ocr" "TradeGlassLampChimneyGlassContact.c2r"
		;
connectAttr "TradeGlassLampChimneyGlassProcessGauge.ocr" "TradeGlassLampChimneyGlassContact.b"
		;
connectAttr "TradeGlassLampChimneyGlassBearing0.o" "TradeGlassLampChimneyGlassBearing.i1[0]"
		;
connectAttr "TradeGlassLampChimneyGlassBearing1.o" "TradeGlassLampChimneyGlassBearing.i1[1]"
		;
connectAttr "TradeGlassLampChimneyGlassBearing2.o" "TradeGlassLampChimneyGlassBearing.i1[2]"
		;
connectAttr "TradeGlassLampChimneyGlassBearing3.o" "TradeGlassLampChimneyGlassBearing.i1[3]"
		;
connectAttr "TradeGlassLampChimneyGlassSweep.o1" "TradeGlassLampChimneyGlassBearing0.i1"
		;
connectAttr "TradeGlassLampChimneyGlassContact.opr" "TradeGlassLampChimneyGlassBearing1.i1"
		;
connectAttr "TradeGlassLampChimneyGlassEdgeGauge.ocr" "TradeGlassLampChimneyGlassBearing2.i1"
		;
connectAttr "TradeGlassLampChimneyGlassInclusionGauge.ocr" "TradeGlassLampChimneyGlassBearing3.i1"
		;
connectAttr "TradeGlassLampChimneyGlassProfile0.o" "TradeGlassLampChimneyGlassProfile.i1[0]"
		;
connectAttr "TradeGlassLampChimneyGlassProfile1.o" "TradeGlassLampChimneyGlassProfile.i1[1]"
		;
connectAttr "TradeGlassLampChimneyGlassProfile2.o" "TradeGlassLampChimneyGlassProfile.i1[2]"
		;
connectAttr "TradeGlassLampChimneyGlassSweep.o1" "TradeGlassLampChimneyGlassProfile0.i1"
		;
connectAttr "TradeGlassLampChimneyGlassContact.opr" "TradeGlassLampChimneyGlassProfile1.i1"
		;
connectAttr "TradeGlassLampChimneyGlassGrain.ocr" "TradeGlassLampChimneyGlassProfile2.i1"
		;
connectAttr "TradeGlassLampChimneyGlassBodyColour0.o" "TradeGlassLampChimneyGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassLampChimneyGlassBodyColour1.o" "TradeGlassLampChimneyGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassLampChimneyGlassBodyColour2.o" "TradeGlassLampChimneyGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassLampChimneyGlassBodyColour3.o" "TradeGlassLampChimneyGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassLampChimneyGlassGather.o1" "TradeGlassLampChimneyGlassBodyColour0.i1"
		;
connectAttr "TradeGlassLampChimneyGlassProcessGauge.ocr" "TradeGlassLampChimneyGlassBodyColour1.i1"
		;
connectAttr "TradeGlassLampChimneyGlassContact.opr" "TradeGlassLampChimneyGlassBodyColour2.i1"
		;
connectAttr "TradeGlassLampChimneyGlassEdgeGauge.ocr" "TradeGlassLampChimneyGlassBodyColour3.i1"
		;
connectAttr "TradeGlassLampChimneyGlassBodyColour.o1" "TradeGlassLampChimneyGlassPigment.v"
		;
connectAttr "TradeGlassLampChimneyGlassBearing.o1" "TradeGlassLampChimneyGlassScatter.v"
		;
connectAttr "TradeGlassLampChimneyGlassPigment.oc" "TradeGlassLampChimneyGlass.transmission_color"
		;
connectAttr "TradeGlassLampChimneyGlassPigment.oc" "TradeGlassLampChimneyGlass.base_color"
		;
connectAttr "TradeGlassLampChimneyGlassScatter.ocr" "TradeGlassLampChimneyGlass.specular_roughness"
		;
connectAttr "TradeGlassLampChimneyGlassStrike.o" "TradeGlassLampChimneyGlass.n";
connectAttr "TradeGlassLampChimneyGlassProfile.o1" "TradeGlassLampChimneyGlassStrike.bv"
		;
connectAttr "TradeGlassLampChimneyGlass.out" "TradeGlassLampChimneyGlassSG.ss";
connectAttr "TradeGlassLampChimneyGlassBenchShape.iog" "TradeGlassLampChimneyGlassSG.dsm"
		 -na;
connectAttr "TradeGlassLampChimneyGlassSG.msg" "materialInfo22.sg";
connectAttr "TradeGlassLampChimneyGlassProfile.o1" "TradeGlassLampChimneyGlassReading.i1x"
		;
connectAttr "TradeGlassLampChimneyGlassScatter.ocr" "TradeGlassLampChimneyGlassReading.i1y"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyLayout.o" "TradeGlassWireCastRoofGlassBody.uv"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyLayout.ofs" "TradeGlassWireCastRoofGlassBody.fs"
		;
connectAttr "TradeGlassWireCastRoofGlassProcessLayout.o" "TradeGlassWireCastRoofGlassProcess.uv"
		;
connectAttr "TradeGlassWireCastRoofGlassProcessLayout.ofs" "TradeGlassWireCastRoofGlassProcess.fs"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusionChart.o" "TradeGlassWireCastRoofGlassInclusion.uv"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusionChart.ofs" "TradeGlassWireCastRoofGlassInclusion.fs"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusion.ocr" "TradeGlassWireCastRoofGlassInclusionGauge.v"
		;
connectAttr "TradeGlassWireCastRoofGlassGrainChart.o" "TradeGlassWireCastRoofGlassGrain.uv"
		;
connectAttr "TradeGlassWireCastRoofGlassGrainChart.ofs" "TradeGlassWireCastRoofGlassGrain.fs"
		;
connectAttr "TradeGlassWireCastRoofGlassGrain.ocr" "TradeGlassWireCastRoofGlassGrainGauge.v"
		;
connectAttr "TradeGlassWireCastRoofGlassEdgeLayout.o" "TradeGlassWireCastRoofGlassEdge.uv"
		;
connectAttr "TradeGlassWireCastRoofGlassEdgeLayout.ofs" "TradeGlassWireCastRoofGlassEdge.fs"
		;
connectAttr "TradeGlassWireCastRoofGlassBody.ocr" "TradeGlassWireCastRoofGlassKeyway.v"
		;
connectAttr "TradeGlassWireCastRoofGlassDam0.o" "TradeGlassWireCastRoofGlassDam.i1[0]"
		;
connectAttr "TradeGlassWireCastRoofGlassDam1.o" "TradeGlassWireCastRoofGlassDam.i1[1]"
		;
connectAttr "TradeGlassWireCastRoofGlassDam2.o" "TradeGlassWireCastRoofGlassDam.i1[2]"
		;
connectAttr "TradeGlassWireCastRoofGlassBody.ocr" "TradeGlassWireCastRoofGlassDam0.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassProcess.ocr" "TradeGlassWireCastRoofGlassDam1.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusionGauge.ocr" "TradeGlassWireCastRoofGlassDam2.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassProcess.ocr" "TradeGlassWireCastRoofGlassSet.c1r"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusionGauge.ocr" "TradeGlassWireCastRoofGlassSet.c2r"
		;
connectAttr "TradeGlassWireCastRoofGlassKeyway.ocr" "TradeGlassWireCastRoofGlassSet.b"
		;
connectAttr "TradeGlassWireCastRoofGlassGrainGauge.ocr" "TradeGlassWireCastRoofGlassContact.c1r"
		;
connectAttr "TradeGlassWireCastRoofGlassEdge.ocr" "TradeGlassWireCastRoofGlassContact.c2r"
		;
connectAttr "TradeGlassWireCastRoofGlassProcess.ocr" "TradeGlassWireCastRoofGlassContact.b"
		;
connectAttr "TradeGlassWireCastRoofGlassBearing0.o" "TradeGlassWireCastRoofGlassBearing.i1[0]"
		;
connectAttr "TradeGlassWireCastRoofGlassBearing1.o" "TradeGlassWireCastRoofGlassBearing.i1[1]"
		;
connectAttr "TradeGlassWireCastRoofGlassBearing2.o" "TradeGlassWireCastRoofGlassBearing.i1[2]"
		;
connectAttr "TradeGlassWireCastRoofGlassBearing3.o" "TradeGlassWireCastRoofGlassBearing.i1[3]"
		;
connectAttr "TradeGlassWireCastRoofGlassDam.o1" "TradeGlassWireCastRoofGlassBearing0.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassContact.opr" "TradeGlassWireCastRoofGlassBearing1.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassEdge.ocr" "TradeGlassWireCastRoofGlassBearing2.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassInclusionGauge.ocr" "TradeGlassWireCastRoofGlassBearing3.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassProfile0.o" "TradeGlassWireCastRoofGlassProfile.i1[0]"
		;
connectAttr "TradeGlassWireCastRoofGlassProfile1.o" "TradeGlassWireCastRoofGlassProfile.i1[1]"
		;
connectAttr "TradeGlassWireCastRoofGlassProfile2.o" "TradeGlassWireCastRoofGlassProfile.i1[2]"
		;
connectAttr "TradeGlassWireCastRoofGlassDam.o1" "TradeGlassWireCastRoofGlassProfile0.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassContact.opr" "TradeGlassWireCastRoofGlassProfile1.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassGrainGauge.ocr" "TradeGlassWireCastRoofGlassProfile2.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyColour0.o" "TradeGlassWireCastRoofGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyColour1.o" "TradeGlassWireCastRoofGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyColour2.o" "TradeGlassWireCastRoofGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyColour3.o" "TradeGlassWireCastRoofGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassWireCastRoofGlassSet.opr" "TradeGlassWireCastRoofGlassBodyColour0.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassProcess.ocr" "TradeGlassWireCastRoofGlassBodyColour1.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassContact.opr" "TradeGlassWireCastRoofGlassBodyColour2.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassEdge.ocr" "TradeGlassWireCastRoofGlassBodyColour3.i1"
		;
connectAttr "TradeGlassWireCastRoofGlassBodyColour.o1" "TradeGlassWireCastRoofGlassPigment.v"
		;
connectAttr "TradeGlassWireCastRoofGlassBearing.o1" "TradeGlassWireCastRoofGlassScatter.v"
		;
connectAttr "TradeGlassWireCastRoofGlassPigment.oc" "TradeGlassWireCastRoofGlass.transmission_color"
		;
connectAttr "TradeGlassWireCastRoofGlassPigment.oc" "TradeGlassWireCastRoofGlass.base_color"
		;
connectAttr "TradeGlassWireCastRoofGlassScatter.ocr" "TradeGlassWireCastRoofGlass.specular_roughness"
		;
connectAttr "TradeGlassWireCastRoofGlassStrike.o" "TradeGlassWireCastRoofGlass.n"
		;
connectAttr "TradeGlassWireCastRoofGlassProfile.o1" "TradeGlassWireCastRoofGlassStrike.bv"
		;
connectAttr "TradeGlassWireCastRoofGlass.out" "TradeGlassWireCastRoofGlassSG.ss"
		;
connectAttr "TradeGlassWireCastRoofGlassBenchShape.iog" "TradeGlassWireCastRoofGlassSG.dsm"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassSG.msg" "materialInfo23.sg";
connectAttr "TradeGlassWireCastRoofGlassProfile.o1" "TradeGlassWireCastRoofGlassReading.i1x"
		;
connectAttr "TradeGlassWireCastRoofGlassScatter.ocr" "TradeGlassWireCastRoofGlassReading.i1y"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyLayout.o" "TradeGlassStarPressedSaltCellarBody.uv"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyLayout.ofs" "TradeGlassStarPressedSaltCellarBody.fs"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcessLayout.o" "TradeGlassStarPressedSaltCellarProcess.uv"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcessLayout.ofs" "TradeGlassStarPressedSaltCellarProcess.fs"
		;
connectAttr "TradeGlassStarPressedSaltCellarInclusionLayout.o" "TradeGlassStarPressedSaltCellarInclusion.uv"
		;
connectAttr "TradeGlassStarPressedSaltCellarInclusionLayout.ofs" "TradeGlassStarPressedSaltCellarInclusion.fs"
		;
connectAttr "TradeGlassStarPressedSaltCellarGrainLayout.o" "TradeGlassStarPressedSaltCellarGrain.uv"
		;
connectAttr "TradeGlassStarPressedSaltCellarGrainLayout.ofs" "TradeGlassStarPressedSaltCellarGrain.fs"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdgeChart.o" "TradeGlassStarPressedSaltCellarEdge.uv"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdgeChart.ofs" "TradeGlassStarPressedSaltCellarEdge.fs"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdge.ocr" "TradeGlassStarPressedSaltCellarEdgeGauge.v"
		;
connectAttr "TradeGlassStarPressedSaltCellarBody.ocr" "TradeGlassStarPressedSaltCellarPress.v"
		;
connectAttr "TradeGlassStarPressedSaltCellarImpression0.o" "TradeGlassStarPressedSaltCellarImpression.i1[0]"
		;
connectAttr "TradeGlassStarPressedSaltCellarImpression1.o" "TradeGlassStarPressedSaltCellarImpression.i1[1]"
		;
connectAttr "TradeGlassStarPressedSaltCellarImpression2.o" "TradeGlassStarPressedSaltCellarImpression.i1[2]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBody.ocr" "TradeGlassStarPressedSaltCellarImpression0.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcess.ocr" "TradeGlassStarPressedSaltCellarImpression1.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarInclusion.ocr" "TradeGlassStarPressedSaltCellarImpression2.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcess.ocr" "TradeGlassStarPressedSaltCellarVent.c1r"
		;
connectAttr "TradeGlassStarPressedSaltCellarInclusion.ocr" "TradeGlassStarPressedSaltCellarVent.c2r"
		;
connectAttr "TradeGlassStarPressedSaltCellarPress.ocr" "TradeGlassStarPressedSaltCellarVent.b"
		;
connectAttr "TradeGlassStarPressedSaltCellarGrain.ocr" "TradeGlassStarPressedSaltCellarContact.c1r"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdgeGauge.ocr" "TradeGlassStarPressedSaltCellarContact.c2r"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcess.ocr" "TradeGlassStarPressedSaltCellarContact.b"
		;
connectAttr "TradeGlassStarPressedSaltCellarBearing0.o" "TradeGlassStarPressedSaltCellarBearing.i1[0]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBearing1.o" "TradeGlassStarPressedSaltCellarBearing.i1[1]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBearing2.o" "TradeGlassStarPressedSaltCellarBearing.i1[2]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBearing3.o" "TradeGlassStarPressedSaltCellarBearing.i1[3]"
		;
connectAttr "TradeGlassStarPressedSaltCellarImpression.o1" "TradeGlassStarPressedSaltCellarBearing0.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarContact.opr" "TradeGlassStarPressedSaltCellarBearing1.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdgeGauge.ocr" "TradeGlassStarPressedSaltCellarBearing2.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarInclusion.ocr" "TradeGlassStarPressedSaltCellarBearing3.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarProfile0.o" "TradeGlassStarPressedSaltCellarProfile.i1[0]"
		;
connectAttr "TradeGlassStarPressedSaltCellarProfile1.o" "TradeGlassStarPressedSaltCellarProfile.i1[1]"
		;
connectAttr "TradeGlassStarPressedSaltCellarProfile2.o" "TradeGlassStarPressedSaltCellarProfile.i1[2]"
		;
connectAttr "TradeGlassStarPressedSaltCellarImpression.o1" "TradeGlassStarPressedSaltCellarProfile0.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarContact.opr" "TradeGlassStarPressedSaltCellarProfile1.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarGrain.ocr" "TradeGlassStarPressedSaltCellarProfile2.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour0.o" "TradeGlassStarPressedSaltCellarBodyColour.i1[0]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour1.o" "TradeGlassStarPressedSaltCellarBodyColour.i1[1]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour2.o" "TradeGlassStarPressedSaltCellarBodyColour.i1[2]"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour3.o" "TradeGlassStarPressedSaltCellarBodyColour.i1[3]"
		;
connectAttr "TradeGlassStarPressedSaltCellarVent.opr" "TradeGlassStarPressedSaltCellarBodyColour0.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarProcess.ocr" "TradeGlassStarPressedSaltCellarBodyColour1.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarContact.opr" "TradeGlassStarPressedSaltCellarBodyColour2.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarEdgeGauge.ocr" "TradeGlassStarPressedSaltCellarBodyColour3.i1"
		;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour.o1" "TradeGlassStarPressedSaltCellarPigment.v"
		;
connectAttr "TradeGlassStarPressedSaltCellarBearing.o1" "TradeGlassStarPressedSaltCellarScatter.v"
		;
connectAttr "TradeGlassStarPressedSaltCellarPigment.oc" "TradeGlassStarPressedSaltCellar.transmission_color"
		;
connectAttr "TradeGlassStarPressedSaltCellarPigment.oc" "TradeGlassStarPressedSaltCellar.base_color"
		;
connectAttr "TradeGlassStarPressedSaltCellarScatter.ocr" "TradeGlassStarPressedSaltCellar.specular_roughness"
		;
connectAttr "TradeGlassStarPressedSaltCellarStrike.o" "TradeGlassStarPressedSaltCellar.n"
		;
connectAttr "TradeGlassStarPressedSaltCellarProfile.o1" "TradeGlassStarPressedSaltCellarStrike.bv"
		;
connectAttr "TradeGlassStarPressedSaltCellar.out" "TradeGlassStarPressedSaltCellarSG.ss"
		;
connectAttr "TradeGlassStarPressedSaltCellarBenchShape.iog" "TradeGlassStarPressedSaltCellarSG.dsm"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarSG.msg" "materialInfo24.sg";
connectAttr "TradeGlassStarPressedSaltCellarProfile.o1" "TradeGlassStarPressedSaltCellarReading.i1x"
		;
connectAttr "TradeGlassStarPressedSaltCellarScatter.ocr" "TradeGlassStarPressedSaltCellarReading.i1y"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyLayout.o" "TradeGlassRibbedSignalLanternBody.uv"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyLayout.ofs" "TradeGlassRibbedSignalLanternBody.fs"
		;
connectAttr "TradeGlassRibbedSignalLanternProcessLayout.o" "TradeGlassRibbedSignalLanternProcess.uv"
		;
connectAttr "TradeGlassRibbedSignalLanternProcessLayout.ofs" "TradeGlassRibbedSignalLanternProcess.fs"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusionChart.o" "TradeGlassRibbedSignalLanternInclusion.uv"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusionChart.ofs" "TradeGlassRibbedSignalLanternInclusion.fs"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusion.ocr" "TradeGlassRibbedSignalLanternInclusionGauge.v"
		;
connectAttr "TradeGlassRibbedSignalLanternGrainLayout.o" "TradeGlassRibbedSignalLanternGrain.uv"
		;
connectAttr "TradeGlassRibbedSignalLanternGrainLayout.ofs" "TradeGlassRibbedSignalLanternGrain.fs"
		;
connectAttr "TradeGlassRibbedSignalLanternEdgeLayout.o" "TradeGlassRibbedSignalLanternEdge.uv"
		;
connectAttr "TradeGlassRibbedSignalLanternEdgeLayout.ofs" "TradeGlassRibbedSignalLanternEdge.fs"
		;
connectAttr "TradeGlassRibbedSignalLanternProcess.ocr" "TradeGlassRibbedSignalLanternPolisher.v"
		;
connectAttr "TradeGlassRibbedSignalLanternFacet0.o" "TradeGlassRibbedSignalLanternFacet.i1[0]"
		;
connectAttr "TradeGlassRibbedSignalLanternFacet1.o" "TradeGlassRibbedSignalLanternFacet.i1[1]"
		;
connectAttr "TradeGlassRibbedSignalLanternFacet2.o" "TradeGlassRibbedSignalLanternFacet.i1[2]"
		;
connectAttr "TradeGlassRibbedSignalLanternBody.ocr" "TradeGlassRibbedSignalLanternFacet0.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternPolisher.ocr" "TradeGlassRibbedSignalLanternFacet1.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusionGauge.ocr" "TradeGlassRibbedSignalLanternFacet2.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternPolisher.ocr" "TradeGlassRibbedSignalLanternGleam.c1r"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusionGauge.ocr" "TradeGlassRibbedSignalLanternGleam.c2r"
		;
connectAttr "TradeGlassRibbedSignalLanternBody.ocr" "TradeGlassRibbedSignalLanternGleam.b"
		;
connectAttr "TradeGlassRibbedSignalLanternGrain.ocr" "TradeGlassRibbedSignalLanternContact.c1r"
		;
connectAttr "TradeGlassRibbedSignalLanternEdge.ocr" "TradeGlassRibbedSignalLanternContact.c2r"
		;
connectAttr "TradeGlassRibbedSignalLanternProcess.ocr" "TradeGlassRibbedSignalLanternContact.b"
		;
connectAttr "TradeGlassRibbedSignalLanternBearing0.o" "TradeGlassRibbedSignalLanternBearing.i1[0]"
		;
connectAttr "TradeGlassRibbedSignalLanternBearing1.o" "TradeGlassRibbedSignalLanternBearing.i1[1]"
		;
connectAttr "TradeGlassRibbedSignalLanternBearing2.o" "TradeGlassRibbedSignalLanternBearing.i1[2]"
		;
connectAttr "TradeGlassRibbedSignalLanternBearing3.o" "TradeGlassRibbedSignalLanternBearing.i1[3]"
		;
connectAttr "TradeGlassRibbedSignalLanternFacet.o1" "TradeGlassRibbedSignalLanternBearing0.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternContact.opr" "TradeGlassRibbedSignalLanternBearing1.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternEdge.ocr" "TradeGlassRibbedSignalLanternBearing2.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternInclusionGauge.ocr" "TradeGlassRibbedSignalLanternBearing3.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternProfile0.o" "TradeGlassRibbedSignalLanternProfile.i1[0]"
		;
connectAttr "TradeGlassRibbedSignalLanternProfile1.o" "TradeGlassRibbedSignalLanternProfile.i1[1]"
		;
connectAttr "TradeGlassRibbedSignalLanternProfile2.o" "TradeGlassRibbedSignalLanternProfile.i1[2]"
		;
connectAttr "TradeGlassRibbedSignalLanternFacet.o1" "TradeGlassRibbedSignalLanternProfile0.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternContact.opr" "TradeGlassRibbedSignalLanternProfile1.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternGrain.ocr" "TradeGlassRibbedSignalLanternProfile2.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyColour0.o" "TradeGlassRibbedSignalLanternBodyColour.i1[0]"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyColour1.o" "TradeGlassRibbedSignalLanternBodyColour.i1[1]"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyColour2.o" "TradeGlassRibbedSignalLanternBodyColour.i1[2]"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyColour3.o" "TradeGlassRibbedSignalLanternBodyColour.i1[3]"
		;
connectAttr "TradeGlassRibbedSignalLanternGleam.opr" "TradeGlassRibbedSignalLanternBodyColour0.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternProcess.ocr" "TradeGlassRibbedSignalLanternBodyColour1.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternContact.opr" "TradeGlassRibbedSignalLanternBodyColour2.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternEdge.ocr" "TradeGlassRibbedSignalLanternBodyColour3.i1"
		;
connectAttr "TradeGlassRibbedSignalLanternBodyColour.o1" "TradeGlassRibbedSignalLanternPigment.v"
		;
connectAttr "TradeGlassRibbedSignalLanternBearing.o1" "TradeGlassRibbedSignalLanternScatter.v"
		;
connectAttr "TradeGlassRibbedSignalLanternPigment.oc" "TradeGlassRibbedSignalLantern.transmission_color"
		;
connectAttr "TradeGlassRibbedSignalLanternPigment.oc" "TradeGlassRibbedSignalLantern.base_color"
		;
connectAttr "TradeGlassRibbedSignalLanternScatter.ocr" "TradeGlassRibbedSignalLantern.specular_roughness"
		;
connectAttr "TradeGlassRibbedSignalLanternStrike.o" "TradeGlassRibbedSignalLantern.n"
		;
connectAttr "TradeGlassRibbedSignalLanternProfile.o1" "TradeGlassRibbedSignalLanternStrike.bv"
		;
connectAttr "TradeGlassRibbedSignalLantern.out" "TradeGlassRibbedSignalLanternSG.ss"
		;
connectAttr "TradeGlassRibbedSignalLanternBenchShape.iog" "TradeGlassRibbedSignalLanternSG.dsm"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternSG.msg" "materialInfo25.sg";
connectAttr "TradeGlassRibbedSignalLanternProfile.o1" "TradeGlassRibbedSignalLanternReading.i1x"
		;
connectAttr "TradeGlassRibbedSignalLanternScatter.ocr" "TradeGlassRibbedSignalLanternReading.i1y"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyChart.o" "TradeGlassWhiteEnamelledLetteringGlassBody.uv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyChart.ofs" "TradeGlassWhiteEnamelledLetteringGlassBody.fs"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBody.ocr" "TradeGlassWhiteEnamelledLetteringGlassBodyGauge.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcessLayout.o" "TradeGlassWhiteEnamelledLetteringGlassProcess.uv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcessLayout.ofs" "TradeGlassWhiteEnamelledLetteringGlassProcess.fs"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusionLayout.o" "TradeGlassWhiteEnamelledLetteringGlassInclusion.uv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusionLayout.ofs" "TradeGlassWhiteEnamelledLetteringGlassInclusion.fs"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainChart.o" "TradeGlassWhiteEnamelledLetteringGlassGrain.uv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainChart.ofs" "TradeGlassWhiteEnamelledLetteringGlassGrain.fs"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrain.ocr" "TradeGlassWhiteEnamelledLetteringGlassGrainGauge.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeChart.o" "TradeGlassWhiteEnamelledLetteringGlassEdge.uv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeChart.ofs" "TradeGlassWhiteEnamelledLetteringGlassEdge.fs"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdge.ocr" "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusion.ocr" "TradeGlassWhiteEnamelledLetteringGlassFrit.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool0.o" "TradeGlassWhiteEnamelledLetteringGlassPool.i1[0]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool1.o" "TradeGlassWhiteEnamelledLetteringGlassPool.i1[1]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool2.o" "TradeGlassWhiteEnamelledLetteringGlassPool.i1[2]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassPool0.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcess.ocr" "TradeGlassWhiteEnamelledLetteringGlassPool1.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassFrit.ocr" "TradeGlassWhiteEnamelledLetteringGlassPool2.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassVitrify.c1r"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcess.ocr" "TradeGlassWhiteEnamelledLetteringGlassVitrify.c2r"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassFrit.ocr" "TradeGlassWhiteEnamelledLetteringGlassVitrify.b"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassContact.c1r"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassContact.c2r"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcess.ocr" "TradeGlassWhiteEnamelledLetteringGlassContact.b"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing0.o" "TradeGlassWhiteEnamelledLetteringGlassBearing.i1[0]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing1.o" "TradeGlassWhiteEnamelledLetteringGlassBearing.i1[1]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing2.o" "TradeGlassWhiteEnamelledLetteringGlassBearing.i1[2]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing3.o" "TradeGlassWhiteEnamelledLetteringGlassBearing.i1[3]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool.o1" "TradeGlassWhiteEnamelledLetteringGlassBearing0.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassContact.opr" "TradeGlassWhiteEnamelledLetteringGlassBearing1.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassBearing2.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusion.ocr" "TradeGlassWhiteEnamelledLetteringGlassBearing3.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile0.o" "TradeGlassWhiteEnamelledLetteringGlassProfile.i1[0]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile1.o" "TradeGlassWhiteEnamelledLetteringGlassProfile.i1[1]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile2.o" "TradeGlassWhiteEnamelledLetteringGlassProfile.i1[2]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool.o1" "TradeGlassWhiteEnamelledLetteringGlassProfile0.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassContact.opr" "TradeGlassWhiteEnamelledLetteringGlassProfile1.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassProfile2.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour0.o" "TradeGlassWhiteEnamelledLetteringGlassBodyColour.i1[0]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour1.o" "TradeGlassWhiteEnamelledLetteringGlassBodyColour.i1[1]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour2.o" "TradeGlassWhiteEnamelledLetteringGlassBodyColour.i1[2]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour3.o" "TradeGlassWhiteEnamelledLetteringGlassBodyColour.i1[3]"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassVitrify.opr" "TradeGlassWhiteEnamelledLetteringGlassBodyColour0.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcess.ocr" "TradeGlassWhiteEnamelledLetteringGlassBodyColour1.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassContact.opr" "TradeGlassWhiteEnamelledLetteringGlassBodyColour2.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge.ocr" "TradeGlassWhiteEnamelledLetteringGlassBodyColour3.i1"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour.o1" "TradeGlassWhiteEnamelledLetteringGlassPigment.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing.o1" "TradeGlassWhiteEnamelledLetteringGlassScatter.v"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPigment.oc" "TradeGlassWhiteEnamelledLetteringGlass.transmission_color"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPigment.oc" "TradeGlassWhiteEnamelledLetteringGlass.subsurface_color"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPigment.oc" "TradeGlassWhiteEnamelledLetteringGlass.base_color"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassScatter.ocr" "TradeGlassWhiteEnamelledLetteringGlass.specular_roughness"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassStrike.o" "TradeGlassWhiteEnamelledLetteringGlass.n"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile.o1" "TradeGlassWhiteEnamelledLetteringGlassStrike.bv"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlass.out" "TradeGlassWhiteEnamelledLetteringGlassSG.ss"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBenchShape.iog" "TradeGlassWhiteEnamelledLetteringGlassSG.dsm"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassSG.msg" "materialInfo26.sg";
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile.o1" "TradeGlassWhiteEnamelledLetteringGlassReading.i1x"
		;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassScatter.ocr" "TradeGlassWhiteEnamelledLetteringGlassReading.i1y"
		;
connectAttr "TradeGlassCrownGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassCylinderSheetGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassPolishedPlateGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassRolledGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassBullseyePaneSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassPrismPavementLightSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassRippleGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassGroundGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassAcidEtchedGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassPotMetalStainedGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassFlashedGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassOpalGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassCutLeadCrystalSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassPressedGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassGreenBottleGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassBrownBottleGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassMirroredGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassSilveredGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassFlintOpticalGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassGlassPasteSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassGlassBeadsSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassLampChimneyGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassWireCastRoofGlassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassStarPressedSaltCellarSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassRibbedSignalLanternSG.pa" ":renderPartition.st" -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassSG.pa" ":renderPartition.st" 
		-na;
connectAttr "TradeGlassCrownGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassCylinderSheetGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassPolishedPlateGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassRolledGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassBullseyePane.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassPrismPavementLight.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassRippleGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassGroundGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassAcidEtchedGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassPotMetalStainedGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassFlashedGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassOpalGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassCutLeadCrystal.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassPressedGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassGreenBottleGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassBrownBottleGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassMirroredGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassSilveredGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassFlintOpticalGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassGlassPaste.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassGlassBeads.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassLampChimneyGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassWireCastRoofGlass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassStarPressedSaltCellar.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassRibbedSignalLantern.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlass.msg" ":defaultShaderList1.s"
		 -na;
connectAttr "TradeGlassCrownGlassBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCrownGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassCords.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassSweep.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassSweep0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassSweep1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassSweep2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassGather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassGather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassGather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassGather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCrownGlassBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCrownGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCrownGlassStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCrownGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCylinderSheetGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassDraw.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassRibbon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassRolledGlassDraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRolledGlassDraw0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRolledGlassDraw1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRolledGlassRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassRibbon0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassRibbon1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassRibbon2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRolledGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRolledGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneCords.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneSweep.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneSweep0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneSweep1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneSweep2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneGather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneGather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneGather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneGather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBullseyePaneBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBullseyePaneStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassBullseyePaneReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassPrismPavementLightBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPrismPavementLightReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassDraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRippleGlassDraw0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRippleGlassDraw1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassRippleGlassRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassRibbon0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassRibbon1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassRibbon2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRippleGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassRippleGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBodyChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGroundGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGroundGlassGrains.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassBinder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBinder0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBinder1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBinder2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGroundGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGroundGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassAcidEtchedGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassResist.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBath.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassAcidEtchedGlassBath0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassAcidEtchedGlassBath1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassAcidEtchedGlassBath2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassAcidEtchedGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassGas.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassMelt.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassFlashedGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassFlashedGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassFlashedGlassBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassFlashedGlassProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlashedGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlashedGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassFlashedGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBodyChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassOpalGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassOpalGlassGrainChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassPool.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassPool0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassPool1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassPool2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassVitrify.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassOpalGlassBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassOpalGlassBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassOpalGlassBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassOpalGlassBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassOpalGlassStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassOpalGlassReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassCutLeadCrystalBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalFacet.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCutLeadCrystalFacet0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCutLeadCrystalFacet1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCutLeadCrystalFacet2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCutLeadCrystalGleam.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassCutLeadCrystalContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassCutLeadCrystalStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassCutLeadCrystalReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassVent.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassPressedGlassContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassPressedGlassBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassPressedGlassBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassPressedGlassProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassPressedGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassPressedGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassPressedGlassReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGreenBottleGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassGas.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGreenBottleGlassMelt.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGreenBottleGlassMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGreenBottleGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassDraw.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassBrownBottleGlassDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassRibbon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassBrownBottleGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassMirroredGlassContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassMirroredGlassBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassMirroredGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassMirroredGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassMirroredGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassMirroredGlassReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassSilveredGlassBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassFlakes.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassSilveredGlassSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassSilveredGlassBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassSilveredGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassSilveredGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassSilveredGlassStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassSilveredGlassReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassFlintOpticalGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassPasteProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassPasteImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteVent.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassGlassPasteContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassPasteBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassPasteBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassPasteStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassGlassPasteReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassBeadsProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassBeadsImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsVent.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassGlassBeadsContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassGlassBeadsBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassGlassBeadsBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassGlassBeadsStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeGlassGlassBeadsReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeGlassLampChimneyGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassCords.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassSweep.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassSweep0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassSweep1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassSweep2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGather.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGather0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGather1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGather2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassLampChimneyGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassDam.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassWireCastRoofGlassDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassSet.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeGlassWireCastRoofGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPool2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassVitrify.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "TradeGlassCrownGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCrownGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCrownGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCylinderSheetGlassBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCylinderSheetGlassProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassCylinderSheetGlassProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCylinderSheetGlassEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCylinderSheetGlassEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassCylinderSheetGlassPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassCylinderSheetGlassScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPolishedPlateGlassBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPolishedPlateGlassBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPolishedPlateGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPolishedPlateGlassEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPolishedPlateGlassEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassPolisher.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPolishedPlateGlassPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPolishedPlateGlassScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassRolledGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassRolledGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassRolledGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRolledGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassBullseyePaneGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePanePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBullseyePaneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPrismPavementLightBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPrismPavementLightProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPrismPavementLightInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPrismPavementLightInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPrismPavementLightGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPrismPavementLightEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPrismPavementLightEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPrismPavementLightPress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPrismPavementLightPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPrismPavementLightScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassRippleGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassRippleGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassRippleGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGroundGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassAcidEtchedGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassAcidEtchedGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassAcidEtchedGlassProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassAcidEtchedGlassInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassAcidEtchedGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassAcidEtchedGlassGrainGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassAcidEtchedGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassAcidEtchedGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassAcidEtchedGlassBite.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassAcidEtchedGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassAcidEtchedGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPotMetalStainedGlassBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPotMetalStainedGlassBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassGrain.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassPotMetalStainedGlassGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPotMetalStainedGlassEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassPotMetalStainedGlassScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassFlashedGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassFlashedGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassFlashedGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlashedGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassProcessGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassOpalGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassFrit.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassOpalGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCutLeadCrystalGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalPolisher.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassCutLeadCrystalPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassCutLeadCrystalScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassPressedGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassPressedGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGreenBottleGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGreenBottleGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassGreenBottleGlassProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassGreenBottleGlassInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassGreenBottleGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassGreenBottleGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGreenBottleGlassGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassGreenBottleGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGreenBottleGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassGreenBottleGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassBrownBottleGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBrownBottleGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassBrownBottleGlassInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassBrownBottleGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassBrownBottleGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBrownBottleGlassGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassBrownBottleGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassBrownBottleGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassBrownBottleGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassMirroredGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassMirroredGlassInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassMirroredGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassMirroredGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassMirroredGlassCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassMirroredGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassSilveredGlassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassSilveredGlassInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassSilveredGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassSilveredGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassSilveredGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassSilveredGlassPlatelet.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassSilveredGlassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlintOpticalGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlintOpticalGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassFlintOpticalGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassFlintOpticalGlassGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassFlintOpticalGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassFlintOpticalGlassPolisher.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassFlintOpticalGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassFlintOpticalGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassGlassPasteBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassGlassPasteGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPastePress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPastePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassPasteScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassGlassBeadsGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassGlassBeadsScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassLampChimneyGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassLampChimneyGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassLampChimneyGlassProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassLampChimneyGlassInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassLampChimneyGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassLampChimneyGlassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassLampChimneyGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassLampChimneyGlassEdgeGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassLampChimneyGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassLampChimneyGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassWireCastRoofGlassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassWireCastRoofGlassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassWireCastRoofGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassWireCastRoofGlassGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWireCastRoofGlassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeGlassWireCastRoofGlassKeyway.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassWireCastRoofGlassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassWireCastRoofGlassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassStarPressedSaltCellarBody.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassStarPressedSaltCellarProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarEdge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeGlassStarPressedSaltCellarEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarPress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassStarPressedSaltCellarScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassRibbedSignalLanternProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassRibbedSignalLanternEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeGlassRibbedSignalLanternPolisher.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassRibbedSignalLanternScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassFrit.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeGlassWhiteEnamelledLetteringGlassScatter.msg" ":defaultTextureList1.tx"
		 -na;
// End of Glass.ma
