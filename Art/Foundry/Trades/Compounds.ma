//Maya ASCII 2027ff03 scene
//Name: Compounds.ma
//Last modified: Tue, Dec 15, 2026 06:01:51 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "9E21065C-9D40-9242-BFD9-3BBB0A1C1C0C";
createNode transform -s -n "persp";
	rename -uid "A4AFE8E9-C24C-F5FA-D691-CFA9EDDEE5EB";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "1C5B754E-DA43-6834-7689-3A9D1CAACE54";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "83CE7F52-6546-FF32-E428-9788ECDE07D1";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "6E5BBEE6-2F43-52C3-4706-E9BE05DADCC4";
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
	rename -uid "128BDE27-7D4D-76B2-38C4-E0A853C215BC";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "861CE2EF-9F4B-40A1-1DD4-9F8F144FA506";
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
	rename -uid "31ADED99-5F47-1A55-B654-8FA0D09B74BC";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "E4428F9D-9546-150B-BB9F-9B871B45B245";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "TradeCompoundsHornBench";
	rename -uid "677FF279-BF41-0EA1-D0CD-02A7724DDAF2";
	setAttr ".t" -type "double3" 0 0.145 0 ;
createNode mesh -n "TradeCompoundsHornBenchShape" -p "TradeCompoundsHornBench";
	rename -uid "BCCB512B-7240-405C-7B34-4EBE8079518F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsBoneBench";
	rename -uid "58E5DB76-A54A-6229-1146-8DA3EBE8CEE1";
	setAttr ".t" -type "double3" 48 0.305 0 ;
createNode mesh -n "TradeCompoundsBoneBenchShape" -p "TradeCompoundsBoneBench";
	rename -uid "C71CE716-644E-B7F8-67E9-A9A91D41D23B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsAntlerBench";
	rename -uid "12E55974-9C4B-8F11-E1DC-98AC6F8F86F1";
	setAttr ".t" -type "double3" 96 0.7 0 ;
createNode mesh -n "TradeCompoundsAntlerBenchShape" -p "TradeCompoundsAntlerBench";
	rename -uid "D6B625B0-5A47-0688-C43B-CCB4EE8B4986";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsMotherOfPearlBench";
	rename -uid "70989D52-0C4A-9125-1B7F-DF8EF75908BD";
	setAttr ".t" -type "double3" 144 0.071 0 ;
createNode mesh -n "TradeCompoundsMotherOfPearlBenchShape" -p "TradeCompoundsMotherOfPearlBench";
	rename -uid "F8307298-7C48-CDDD-C5C3-CC9184E7FD0F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsJetBench";
	rename -uid "CE287337-4741-5383-3550-0694979F4256";
	setAttr ".t" -type "double3" 192 0.275 0 ;
createNode mesh -n "TradeCompoundsJetBenchShape" -p "TradeCompoundsJetBench";
	rename -uid "64D02FDE-974F-3FE8-AC44-50AD6F38C430";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsAmberBench";
	rename -uid "0DA69109-3345-0FD4-BAE3-618ED5DC1434";
	setAttr ".t" -type "double3" 240 0.405 0 ;
createNode mesh -n "TradeCompoundsAmberBenchShape" -p "TradeCompoundsAmberBench";
	rename -uid "72C4761C-B446-E15E-0CCC-4CB3DC72E74A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsCoralBench";
	rename -uid "DB1521A1-6941-1834-360F-278D3099BD5D";
	setAttr ".t" -type "double3" 0 0.325 48 ;
createNode mesh -n "TradeCompoundsCoralBenchShape" -p "TradeCompoundsCoralBench";
	rename -uid "51B8B22D-4042-249F-1180-2280BC492B3B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsPearlBench";
	rename -uid "F7DBFE6D-8B42-49E6-6280-C4B8D6669DB9";
	setAttr ".t" -type "double3" 48 0.47 48 ;
createNode mesh -n "TradeCompoundsPearlBenchShape" -p "TradeCompoundsPearlBench";
	rename -uid "B53C0734-2741-4369-46A4-B1B964A31AEF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsTortoiseshellBench";
	rename -uid "21809E74-9F4C-97F3-651A-6AAB8A84FB47";
	setAttr ".t" -type "double3" 96 0.16 48 ;
createNode mesh -n "TradeCompoundsTortoiseshellBenchShape" -p "TradeCompoundsTortoiseshellBench";
	rename -uid "6ADA3BCA-7047-AB5C-7A6D-D08865E2271D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsIvoryBench";
	rename -uid "C5E1CA78-E249-3867-938B-179220958C36";
	setAttr ".t" -type "double3" 144 0.33 48 ;
createNode mesh -n "TradeCompoundsIvoryBenchShape" -p "TradeCompoundsIvoryBench";
	rename -uid "F1AF7381-FE4B-901F-3771-49BE42A2791C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsGutStringsBench";
	rename -uid "CF09D4B2-3944-C43E-F9E8-CEBEB001CC50";
	setAttr ".t" -type "double3" 192 0.084 48 ;
createNode mesh -n "TradeCompoundsGutStringsBenchShape" -p "TradeCompoundsGutStringsBench";
	rename -uid "5913B3AA-324E-0D45-3092-1D81CA5F3D24";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsNaturalRubberBench";
	rename -uid "C65978FE-974B-1226-BFAB-B29B5D477956";
	setAttr ".t" -type "double3" 240 0.215 48 ;
createNode mesh -n "TradeCompoundsNaturalRubberBenchShape" -p "TradeCompoundsNaturalRubberBench";
	rename -uid "097AEAF0-434B-2616-001C-2D93687CBADE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsEboniteBench";
	rename -uid "1F89B129-BC45-807F-1806-28A2D9F9CD66";
	setAttr ".t" -type "double3" 0 0.255 96 ;
createNode mesh -n "TradeCompoundsEboniteBenchShape" -p "TradeCompoundsEboniteBench";
	rename -uid "49D42DEB-EA4D-50A6-C2A3-B49E3A9F8474";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsGuttaPerchaBench";
	rename -uid "0F4D0550-484F-5598-1946-B29C0F2DF6E2";
	setAttr ".t" -type "double3" 48 0.32 96 ;
createNode mesh -n "TradeCompoundsGuttaPerchaBenchShape" -p "TradeCompoundsGuttaPerchaBench";
	rename -uid "B7B0EB86-0849-E476-6A24-E48F882090CC";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsParkesineBench";
	rename -uid "41D6674A-D941-DF34-1EE2-9FB3F527FEE1";
	setAttr ".t" -type "double3" 96 0.13 96 ;
createNode mesh -n "TradeCompoundsParkesineBenchShape" -p "TradeCompoundsParkesineBench";
	rename -uid "6ED725E8-FD4E-CB72-0D69-64B41E427D2E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsCelluloidBench";
	rename -uid "14236BE3-4446-91F3-BD74-FB870A4571A9";
	setAttr ".t" -type "double3" 144 0.33 96 ;
createNode mesh -n "TradeCompoundsCelluloidBenchShape" -p "TradeCompoundsCelluloidBench";
	rename -uid "88777872-8746-74F2-1CF8-64BFB966840D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsShellacMouldingBench";
	rename -uid "BFA80EDA-9741-B7A1-4C2F-31A6352A153C";
	setAttr ".t" -type "double3" 192 0.235 96 ;
createNode mesh -n "TradeCompoundsShellacMouldingBenchShape" -p "TradeCompoundsShellacMouldingBench";
	rename -uid "511888BA-7A45-E51C-A2A7-9C9D44B33AE8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsBoiledLeatherBench";
	rename -uid "F2ADF044-974A-4641-12DE-EBA75941501D";
	setAttr ".t" -type "double3" 240 0.32 96 ;
createNode mesh -n "TradeCompoundsBoiledLeatherBenchShape" -p "TradeCompoundsBoiledLeatherBench";
	rename -uid "FE1F9DE5-DC4F-B321-5D91-21BCAED26CED";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsPressedCorkBench";
	rename -uid "06099990-8D43-B0BB-41CF-53AC6821F6D5";
	setAttr ".t" -type "double3" 0 0.46 144 ;
createNode mesh -n "TradeCompoundsPressedCorkBenchShape" -p "TradeCompoundsPressedCorkBench";
	rename -uid "6A8F1C70-D54C-B2C5-0FF3-04A8007FB90C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsHardenedFibreBench";
	rename -uid "8AA5196A-FE42-6CC2-DFCB-E9B6246CF1DE";
	setAttr ".t" -type "double3" 48 0.27 144 ;
createNode mesh -n "TradeCompoundsHardenedFibreBenchShape" -p "TradeCompoundsHardenedFibreBench";
	rename -uid "DE78E62A-0945-DE0D-4BE4-56A22360AF76";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsCompositionOrnamentBench";
	rename -uid "F42A7439-FB49-AFAC-4DAD-56BAD8A7881B";
	setAttr ".t" -type "double3" 96 0.435 144 ;
createNode mesh -n "TradeCompoundsCompositionOrnamentBenchShape" -p "TradeCompoundsCompositionOrnamentBench";
	rename -uid "5AD915DC-1A4E-C0E5-4FF3-0F8E10077150";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsMarbledVulcaniteStockBench";
	rename -uid "B08D17B7-8F48-FED1-48C6-889ADDED5EE1";
	setAttr ".t" -type "double3" 144 0.405 144 ;
createNode mesh -n "TradeCompoundsMarbledVulcaniteStockBenchShape" -p "TradeCompoundsMarbledVulcaniteStockBench";
	rename -uid "7F27E215-8943-69D2-2A94-2EB8613FDE5A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsGuttaPerchaCableJacketBench";
	rename -uid "EA3F9EFC-E344-A89F-C79C-68BC64D980BD";
	setAttr ".t" -type "double3" 192 0.205 144 ;
createNode mesh -n "TradeCompoundsGuttaPerchaCableJacketBenchShape" -p "TradeCompoundsGuttaPerchaCableJacketBench";
	rename -uid "F0E79AF1-2D40-AD20-3CD8-C4885FC63F0D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsPressedHornCombBackBench";
	rename -uid "F0C1C628-194A-24D8-2DFF-CD9208E6C31B";
	setAttr ".t" -type "double3" 240 0.265 144 ;
createNode mesh -n "TradeCompoundsPressedHornCombBackBenchShape" -p "TradeCompoundsPressedHornCombBackBench";
	rename -uid "5BBF5A2C-9A40-29EF-D0B9-2BA265CFAFBD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsPapierMacheCarcassBench";
	rename -uid "873AA448-3243-21BB-5F6E-A085B0EBB2A0";
	setAttr ".t" -type "double3" 0 0.42 192 ;
createNode mesh -n "TradeCompoundsPapierMacheCarcassBenchShape" -p "TradeCompoundsPapierMacheCarcassBench";
	rename -uid "818BC18B-BD4D-807A-B871-E0A3A3CD12D0";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeCompoundsImitationShellCelluloidBench";
	rename -uid "44B17E9F-C54E-A364-C18C-7BB936ED733E";
	setAttr ".t" -type "double3" 48 0.155 192 ;
createNode mesh -n "TradeCompoundsImitationShellCelluloidBenchShape" -p "TradeCompoundsImitationShellCelluloidBench";
	rename -uid "BDB54DBB-7341-1CE5-D234-F98E838769D6";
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
	rename -uid "FB98A41D-2848-C261-6AB8-E6B31619476F";
	setAttr -s 28 ".lnk";
	setAttr -s 28 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "EE8CC5A2-EE49-0A57-6DB0-8CA25B062A44";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "74C72EA1-A041-6B6A-B30E-6D8703862C3A";
createNode displayLayerManager -n "layerManager";
	rename -uid "E17BA80B-204A-F8A6-C1E9-1D8C1788ECAF";
createNode displayLayer -n "defaultLayer";
	rename -uid "4D464A61-FC4E-B05F-F8AE-05971C3155A4";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "1D3134F6-B946-3C11-441B-EBA9401E63D8";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "C4CBE3C4-EA4E-2725-E999-A8B593E2F3A5";
	setAttr ".g" yes;
createNode fractal -n "TradeCompoundsHornBody";
	rename -uid "81EBB916-8F4C-A1EB-9C45-9A868E17DBF1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsHornBodyChart";
	rename -uid "6326CEDC-2542-9DB2-9077-9A99FCB7E44F";
	setAttr ".re" -type "float2" 5 1 ;
createNode ramp -n "TradeCompoundsHornBodyGauge";
	rename -uid "F887C767-3645-AC45-8CA3-A2AB58B853E5";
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
createNode ramp -n "TradeCompoundsHornProcess";
	rename -uid "2927F913-A64D-8514-B4F2-48A7B4DF27FD";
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
createNode place2dTexture -n "TradeCompoundsHornProcessLayout";
	rename -uid "599683A0-A741-E7FF-10E1-73957B36DD71";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".n" -type "float2" 0.050999999 0.03723 ;
createNode fractal -n "TradeCompoundsHornInclusion";
	rename -uid "4B30197F-634B-AD94-7EEA-80AD707DBE23";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsHornInclusionChart";
	rename -uid "31E3B34F-4B4F-A7CD-A819-BEB7421AB016";
	setAttr ".re" -type "float2" 23 3 ;
createNode ramp -n "TradeCompoundsHornInclusionGauge";
	rename -uid "487B2733-0042-8028-722D-2EA6BCF81DE0";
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
createNode ramp -n "TradeCompoundsHornGrain";
	rename -uid "989ABA56-D740-7ED5-6A19-1187B72563CA";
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
createNode place2dTexture -n "TradeCompoundsHornGrainLayout";
	rename -uid "38418605-FF49-18AA-0E3A-DB85B58520D6";
	setAttr ".re" -type "float2" 134 1 ;
	setAttr ".n" -type "float2" 0.012 0.0087599996 ;
createNode fractal -n "TradeCompoundsHornEdge";
	rename -uid "871407EA-2442-70C8-E430-B0B8AFF8E343";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsHornEdgeChart";
	rename -uid "20E393BE-7040-E7F3-1298-80958E0A2D94";
	setAttr ".re" -type "float2" 261 19 ;
createNode ramp -n "TradeCompoundsHornEdgeGauge";
	rename -uid "9373ED0B-A941-6A90-ACED-C289E9C83A77";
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
createNode ramp -n "TradeCompoundsHornContour";
	rename -uid "598E6933-B343-0AD1-7809-33A28360CDA5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsHornPlies";
	rename -uid "5659208E-1944-9102-A698-179089D31218";
createNode plusMinusAverage -n "TradeCompoundsHornStack";
	rename -uid "1E0E6F1B-8A42-05DB-0825-9E96EEE053D1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsHornStack0";
	rename -uid "D9BD7F4F-054B-1113-4B54-E2A936EE45C4";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsHornStack1";
	rename -uid "74EC5A3B-554F-F136-D15C-8C8627AFAD02";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsHornStack2";
	rename -uid "42B26297-7A4A-B2B0-0ECC-33BB466D8BD8";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsHornContact";
	rename -uid "7B7C4591-7C4D-A8A9-56E7-FCA8565FAA48";
createNode plusMinusAverage -n "TradeCompoundsHornBearing";
	rename -uid "F785B5DE-494F-4951-A135-84AB28EE788E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsHornBearing0";
	rename -uid "1A22D7F5-9A4E-7D68-A881-8EA01F189F0A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsHornBearing1";
	rename -uid "5ECACC5C-FB45-5508-C922-A1A7C3F502EB";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsHornBearing2";
	rename -uid "BC57B476-354E-27D5-A8F9-9992115D2D2E";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsHornBearing3";
	rename -uid "99493531-FA42-94A2-C8A1-1F9115692A2A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsHornProfile";
	rename -uid "F5BFB91F-2646-818C-1B68-FBAF17CE3724";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsHornProfile0";
	rename -uid "73EFB43E-684C-CBF8-1AA0-E5A6FE8D7CA4";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsHornProfile1";
	rename -uid "C928FF8B-5D46-2FDA-5B9D-9F93B92204D2";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsHornProfile2";
	rename -uid "67FC8D88-FC44-4B85-E2A1-BDAD7AF1E359";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsHornBodyColour";
	rename -uid "C24F51F8-A546-A618-3E1A-6C8C0F7B22AC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsHornBodyColour0";
	rename -uid "21BC22C7-DF4D-7557-D4BE-32947C1A52DE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsHornBodyColour1";
	rename -uid "A88AAD02-AB4A-3125-FAF9-308E1BFFB3E0";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsHornBodyColour2";
	rename -uid "B7259560-7A4E-504A-CBB0-39A248938A10";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsHornBodyColour3";
	rename -uid "D86B32BC-5544-6510-083B-B99C20933825";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsHornPigment";
	rename -uid "544FD766-364A-5876-B839-31BAE5255EF9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.040915199 0.017641954 0.0074990322 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.27889428 0.16202937 0.066625938 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.68668532 0.46778381 0.18447499 ;
createNode ramp -n "TradeCompoundsHornScatter";
	rename -uid "448F3C25-4D45-3335-993C-11BA42FC05B9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.40900001 0.40900001 0.40900001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.38104001 0.38104001 0.38104001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.22026999 0.22026999 0.22026999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.176 0.176 0.176 ;
createNode aiStandardSurface -n "TradeCompoundsHorn";
	rename -uid "A5ED1786-6648-8BD2-A8EB-DDB620044B9D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.29 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5479999780654907;
	setAttr ".specular_anisotropy" 0.56999999284744263;
	setAttr ".transmission" 0.2800000011920929;
	setAttr ".transmission_depth" 0.29;
	setAttr ".subsurface" 0.15399999916553497;
	setAttr ".subsurface_scale" 0.0638;
	setAttr ".coat" 0.18000000715255737;
	setAttr ".coat_roughness" 0.14526000618934631;
	setAttr ".maker" -type "string" "{\"coat\": 0.18, \"composition\": \"Translucent keratin sheath\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Steam formed and rubbed\", \"heightCm\": 13.0, \"key\": \"CompoundsHorn\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Horn\", \"palette\": [\"392415\", \"907049\", \"d8b677\"], \"reliefCm\": 0.012, \"roughMax\": 0.409, \"roughMin\": 0.176, \"source\": \"Horn\", \"specularAnisotropy\": 0.57, \"specularIOR\": 1.548, \"structure\": \"Long unbroken fibres in tapering bands\", \"subsurface\": 0.154, \"thicknessCm\": 0.29, \"tools\": [\"cord5x1\", \"roll12~.051\", \"vein23x3\", \"file134~.012\", \"cord261x19\"], \"transmission\": 0.28, \"widthCm\": 5.0}";
createNode bump2d -n "TradeCompoundsHornStrike";
	rename -uid "32E29F65-6344-B4FB-322A-90BF992CD83C";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeCompoundsHornSG";
	rename -uid "F8D55524-064E-3B5C-DE50-EF839F40E5E2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "0AD005D9-2842-1AB9-7E5E-019C705939A8";
createNode polyCube -n "polyCube1";
	rename -uid "2C8D97AA-7948-58CA-5231-289C0A836771";
	setAttr ".w" 5;
	setAttr ".h" 0.29;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsHornReading";
	rename -uid "B20B4975-6C44-AE0B-9814-F1883804B1B3";
	setAttr ".i1" -type "float3" 0.47457969 0.29977405 1 ;
createNode fractal -n "TradeCompoundsBoneBody";
	rename -uid "5442D5C0-2B47-4D9B-AB4E-EBA90F968683";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsBoneBodyChart";
	rename -uid "A2A7C18A-A743-6031-0966-5692C99A524E";
	setAttr ".re" -type "float2" 4 7 ;
createNode ramp -n "TradeCompoundsBoneBodyGauge";
	rename -uid "3CC28AB9-4441-CD0A-DA74-E782F267237B";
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
createNode fractal -n "TradeCompoundsBoneProcess";
	rename -uid "7092F935-7745-2AE2-7D1A-9788925ADE2B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsBoneProcessChart";
	rename -uid "0AB3BA97-AC46-4F43-7A49-5780B91B6EB0";
	setAttr ".re" -type "float2" 17 3 ;
createNode ramp -n "TradeCompoundsBoneProcessGauge";
	rename -uid "424165E2-4841-6EC0-7899-92B1FE0CC0FD";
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
createNode fractal -n "TradeCompoundsBoneInclusion";
	rename -uid "57C27EB5-794D-2FF7-4514-2CBF9750EDE0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsBoneInclusionChart";
	rename -uid "198B57B6-A640-21CC-2D05-F094E682BD6A";
	setAttr ".re" -type "float2" 16 5 ;
createNode ramp -n "TradeCompoundsBoneInclusionGauge";
	rename -uid "20FFC671-1B41-F6BD-D951-96A22A45C0D3";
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
createNode ramp -n "TradeCompoundsBoneGrain";
	rename -uid "2C081797-554E-03F7-96B6-8D848F777581";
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
createNode place2dTexture -n "TradeCompoundsBoneGrainLayout";
	rename -uid "A9C738AA-4F40-5D1F-6E2B-F89D788DA871";
	setAttr ".re" -type "float2" 103 1 ;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeCompoundsBoneEdge";
	rename -uid "EE01A06A-A043-578A-DE7B-94931878E95F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsBoneEdgeChart";
	rename -uid "3434A7F0-5F42-1024-EEC9-F090AB7A1C85";
	setAttr ".re" -type "float2" 195 64 ;
createNode ramp -n "TradeCompoundsBoneEdgeGauge";
	rename -uid "F45965A5-ED42-5FCA-8B21-158F54DA7198";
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
createNode plusMinusAverage -n "TradeCompoundsBonePores";
	rename -uid "1E0E19A1-A848-853A-7EDE-819D4CDC9665";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsBonePores0";
	rename -uid "C563BA45-7444-7A63-73F7-A3B074466EF5";
	setAttr ".i2" 0.35;
createNode multDL -n "TradeCompoundsBonePores1";
	rename -uid "C1BBE4E6-3C47-622A-D49C-0D8FFD664DBC";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeCompoundsBonePores2";
	rename -uid "5DB35644-2D4F-D146-9DB9-EAA267E26D85";
	setAttr ".i2" 0.38;
createNode blendColors -n "TradeCompoundsBoneRay";
	rename -uid "64B93A22-4145-D79A-3399-1FBAB1D141BE";
createNode blendColors -n "TradeCompoundsBoneContact";
	rename -uid "F59108E0-8D4D-FD65-3894-E9AA8632B6DD";
createNode plusMinusAverage -n "TradeCompoundsBoneBearing";
	rename -uid "B85DA329-2645-BE7D-D43A-C0982624E69F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsBoneBearing0";
	rename -uid "3D4E882A-2147-8E94-B371-67B5BF81A51B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsBoneBearing1";
	rename -uid "08C6B682-1F46-FF93-503E-09AF3D636422";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsBoneBearing2";
	rename -uid "45DCEFE7-2841-95C3-2916-52A027B029B4";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsBoneBearing3";
	rename -uid "DF144B74-EF40-1195-30A5-218217B5C289";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsBoneProfile";
	rename -uid "D7E60AB9-0143-B30E-5FA1-6D980BEBF3A4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsBoneProfile0";
	rename -uid "23594810-D841-1A6A-36B5-138C6AC8C935";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsBoneProfile1";
	rename -uid "0032DB33-2F4F-9477-AB47-AF9892DFECBF";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsBoneProfile2";
	rename -uid "E3FD8E26-8543-4D10-E860-F8A32611F369";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsBoneBodyColour";
	rename -uid "F7C56760-5243-93D3-617F-D3A184E30D1F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsBoneBodyColour0";
	rename -uid "C50E90F6-6F4E-7F65-0804-80A4B0CD3FFE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsBoneBodyColour1";
	rename -uid "7F75F965-6547-C266-3BAB-95AC6797F4CD";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsBoneBodyColour2";
	rename -uid "D2198B87-804E-FA7E-23E6-8DA157FDCD14";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsBoneBodyColour3";
	rename -uid "8040A7FE-2D4C-5A18-5F28-F6A881BA1AAE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsBonePigment";
	rename -uid "980605C6-6C45-2E2D-AA75-25A4E4152C73";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.23839757 0.16202937 0.090841711 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.62396038 0.50288647 0.30498731 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.838799 0.7529422 0.55834037 ;
createNode ramp -n "TradeCompoundsBoneScatter";
	rename -uid "3C5CB222-3744-0425-AB30-1C90E95F24C2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.57800001 0.57800001 0.57800001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54295999 0.54295999 0.54295999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.34147999 0.34147999 0.34147999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.28600001 0.28600001 0.28600001 ;
createNode aiStandardSurface -n "TradeCompoundsBone";
	rename -uid "C6A56FA3-A144-D0A6-CB12-B3AE065F14F4";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.61 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5460000038146973;
	setAttr ".specular_anisotropy" 0.34999999403953552;
	setAttr ".transmission" 0.014000000432133675;
	setAttr ".transmission_depth" 0.61;
	setAttr ".subsurface" 0.33000001311302185;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.054000001400709152;
	setAttr ".coat_roughness" 0.22392000257968903;
	setAttr ".maker" -type "string" "{\"coat\": 0.054, \"composition\": \"Compact bone with vascular passages\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Smoothed and bleached\", \"heightCm\": 9.0, \"key\": \"CompoundsBone\", \"metalness\": 0.0, \"method\": \"grain\", \"name\": \"Bone\", \"palette\": [\"867055\", \"cfbc96\", \"ece1c5\"], \"reliefCm\": 0.037, \"roughMax\": 0.578, \"roughMin\": 0.286, \"source\": \"Bone\", \"specularAnisotropy\": 0.35, \"specularIOR\": 1.546, \"structure\": \"Fine longitudinal pores beside a dense wall\", \"subsurface\": 0.33, \"thicknessCm\": 0.61, \"tools\": [\"swell4x7\", \"cord17x3\", \"pore16x5\", \"file103~.016\", \"blow195x64\"], \"transmission\": 0.014, \"widthCm\": 3.4}";
createNode bump2d -n "TradeCompoundsBoneStrike";
	rename -uid "967ECFF8-2749-937B-DBE3-68A0FFF5A279";
	setAttr ".bd" 0.037000000476837158;
createNode shadingEngine -n "TradeCompoundsBoneSG";
	rename -uid "149AA5AD-AA46-D374-3AC9-3DB0D18F0E3F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "E9289602-DF45-06E6-99E4-02AC7346DBAF";
createNode polyCube -n "polyCube2";
	rename -uid "DB53F803-B94B-35FB-2150-49BF2FA167DE";
	setAttr ".w" 3.4;
	setAttr ".h" 0.61;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsBoneReading";
	rename -uid "CB5A939B-7B43-FB1D-38B5-FC9CA8E43475";
	setAttr ".i1" -type "float3" 0.58107501 0.41528291 1 ;
createNode ramp -n "TradeCompoundsAntlerBody";
	rename -uid "79426DAC-D149-E915-D34E-1CBC91469213";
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
createNode place2dTexture -n "TradeCompoundsAntlerBodyLayout";
	rename -uid "876DEEEA-A14F-83EA-EE69-BE924E7B73F6";
createNode fractal -n "TradeCompoundsAntlerProcess";
	rename -uid "510C3EF5-FB46-8345-FB32-B78F6D219FC3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsAntlerProcessChart";
	rename -uid "A01AC93A-D74D-E669-0120-AEA1102004A1";
	setAttr ".re" -type "float2" 9 7 ;
createNode ramp -n "TradeCompoundsAntlerProcessGauge";
	rename -uid "DCC28D5E-5643-5DF4-49BF-B58E76BD3289";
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
createNode fractal -n "TradeCompoundsAntlerInclusion";
	rename -uid "78EE3E01-7442-9DEC-56AE-A3BE93D79A80";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsAntlerInclusionChart";
	rename -uid "3A448DA4-D74A-1BC9-9065-9280022052B2";
	setAttr ".re" -type "float2" 22 18 ;
createNode ramp -n "TradeCompoundsAntlerInclusionGauge";
	rename -uid "97070751-2A4D-BE5B-7DE2-EFAF10F3FE9C";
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
createNode ramp -n "TradeCompoundsAntlerGrain";
	rename -uid "FC4C00D1-614F-99D9-5A39-B7BD478C20E2";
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
createNode place2dTexture -n "TradeCompoundsAntlerGrainLayout";
	rename -uid "AEA8F53C-4C46-3959-E371-0984A9AF414B";
	setAttr ".re" -type "float2" 87 65 ;
	setAttr ".n" -type "float2" 0.125 0.091250002 ;
createNode fractal -n "TradeCompoundsAntlerEdge";
	rename -uid "0F69B67B-314F-A95F-4EB1-78960E7B05B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsAntlerEdgeChart";
	rename -uid "9E2E8B4F-544F-7DF7-538C-28B8F5E830AA";
	setAttr ".re" -type "float2" 168 168 ;
createNode ramp -n "TradeCompoundsAntlerEdgeGauge";
	rename -uid "D5769B99-154F-A3B0-6F4F-859951A44700";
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
createNode plusMinusAverage -n "TradeCompoundsAntlerChill";
	rename -uid "1FFB4D61-024E-2B06-EB54-B38BBC838D54";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsAntlerChill0";
	rename -uid "6E6EAB82-F047-1650-13D4-D79768F74A2E";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeCompoundsAntlerChill1";
	rename -uid "75DDB013-9246-E02C-408B-B68ED1DC2E88";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeCompoundsAntlerGas";
	rename -uid "89B30F04-A546-D04F-E905-66A7517BEBC0";
createNode plusMinusAverage -n "TradeCompoundsAntlerMelt";
	rename -uid "7FD17015-B046-A320-15CE-E788B9F100F7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsAntlerMelt0";
	rename -uid "184A2011-B045-AE41-2B8A-73B9ADADA0FB";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeCompoundsAntlerMelt1";
	rename -uid "D790B4DD-E64C-1EF5-ED0B-D7ABBFF95FF9";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeCompoundsAntlerMelt2";
	rename -uid "D3C4FEF1-6C4C-D152-117C-539E932DEF2D";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeCompoundsAntlerContact";
	rename -uid "4CA06A00-364B-C51E-C285-3FA5298904CC";
createNode plusMinusAverage -n "TradeCompoundsAntlerBearing";
	rename -uid "955EAC69-D143-F29B-BD73-E6A96C2D8C17";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsAntlerBearing0";
	rename -uid "9CA0FF62-814C-F093-462C-99AF822B3818";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsAntlerBearing1";
	rename -uid "A4710B06-0647-22EF-CABC-DB86C5101965";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsAntlerBearing2";
	rename -uid "54CC90D9-E446-2BC7-39EA-14A00DD0FDB4";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsAntlerBearing3";
	rename -uid "F3F641C9-A542-6DBB-3D52-6A93AB0A4541";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsAntlerProfile";
	rename -uid "1ABE8E95-6945-70BE-BF7F-5AB732CE930C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsAntlerProfile0";
	rename -uid "29090A16-8340-2DFE-D73E-2987E5F2B51B";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsAntlerProfile1";
	rename -uid "4B6C73BD-FF49-914E-5FED-429A34073333";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsAntlerProfile2";
	rename -uid "810287F1-304B-D505-18C9-98A5DB2CFC61";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsAntlerBodyColour";
	rename -uid "EB436599-D64C-256A-F01D-0F933BA1D5A7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsAntlerBodyColour0";
	rename -uid "AE95455B-A14F-D455-0970-06852CFFA0C0";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsAntlerBodyColour1";
	rename -uid "F5ADB3AC-8447-2304-B931-AE90603F54F0";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsAntlerBodyColour2";
	rename -uid "8177FF28-884C-32B8-96D6-D9833ECCC243";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsAntlerBodyColour3";
	rename -uid "929BE876-FA41-F798-C7BD-268D4124498F";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsAntlerPigment";
	rename -uid "65ABF1BE-2645-A897-6F35-EE9AD757B8DD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.063010015 0.035601314 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.41254261 0.25415209 0.10702311 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.73791039 0.57112485 0.35640013 ;
createNode ramp -n "TradeCompoundsAntlerScatter";
	rename -uid "1EE55E1A-E144-A890-17C7-8698C130ADA3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.74632001 0.74632001 0.74632001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.49516001 0.49516001 0.49516001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.426 0.426 0.426 ;
createNode aiStandardSurface -n "TradeCompoundsAntler";
	rename -uid "400BFFC8-704E-52EA-4D04-33BCD1D40F88";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.4 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5460000038146973;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".transmission_depth" 1.4;
	setAttr ".subsurface" 0.21899999678134918;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat_roughness" 0.32359999418258667;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Cervid antler with compact outer cortex\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Sawed cross section\", \"heightCm\": 7.0, \"key\": \"CompoundsAntler\", \"metalness\": 0.0, \"method\": \"pour\", \"name\": \"Antler\", \"palette\": [\"644735\", \"ac8a5c\", \"dfc7a1\"], \"reliefCm\": 0.181, \"roughMax\": 0.79, \"roughMin\": 0.426, \"source\": \"Antler\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.546, \"structure\": \"Growing channels grading into porous core\", \"subsurface\": 0.219, \"thicknessCm\": 1.4, \"tools\": [\"dome1\", \"scale9x7\", \"pore22x18\", \"pit87x65~.125\", \"dust168\"], \"transmission\": 0.0, \"widthCm\": 6.0}";
createNode bump2d -n "TradeCompoundsAntlerStrike";
	rename -uid "B07FC6C1-C44E-F627-D0C5-ECB1EFF25921";
	setAttr ".bd" 0.1809999942779541;
createNode shadingEngine -n "TradeCompoundsAntlerSG";
	rename -uid "30490A09-2240-29F8-928F-2F9E66BEF18F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "145A78BD-1040-A6AD-6D35-4697947A249B";
createNode polyCube -n "polyCube3";
	rename -uid "B14A3BDD-9746-7E21-B916-EAAB177D9851";
	setAttr ".w" 6;
	setAttr ".h" 1.4;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsAntlerReading";
	rename -uid "F0B0ED88-9A41-AAE2-196B-4A81F3781949";
	setAttr ".i1" -type "float3" 0.52038443 0.6319418 1 ;
createNode ramp -n "TradeCompoundsMotherOfPearlBody";
	rename -uid "56F9C118-3E49-CE39-E083-0282E70AA346";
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
createNode place2dTexture -n "TradeCompoundsMotherOfPearlBodyLayout";
	rename -uid "FC9DF138-9C47-FCCB-A2F7-EDBFFCF11CAC";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 29.000000000000004;
	setAttr ".n" -type "float2" 0.075999998 0.05548 ;
createNode ramp -n "TradeCompoundsMotherOfPearlProcess";
	rename -uid "F6A9B9A7-EE4E-0BC1-235E-2FA24126593B";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsMotherOfPearlProcessLayout";
	rename -uid "7D53CF2E-E045-E014-4821-E48F9BF36287";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".r" 28;
	setAttr ".n" -type "float2" 0.063000001 0.045990001 ;
createNode fractal -n "TradeCompoundsMotherOfPearlInclusion";
	rename -uid "12A18A50-3045-0C92-88C7-318D76B623C6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsMotherOfPearlInclusionChart";
	rename -uid "9A1E7FBF-5A4A-9543-33F2-1A90FEBE408D";
	setAttr ".re" -type "float2" 21 8 ;
createNode ramp -n "TradeCompoundsMotherOfPearlInclusionGauge";
	rename -uid "771C72C7-B841-AF15-50D0-CDAF14C311B0";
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
createNode ramp -n "TradeCompoundsMotherOfPearlGrain";
	rename -uid "3A546CD1-5248-03E6-3F04-D9A932EDB6D3";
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
createNode place2dTexture -n "TradeCompoundsMotherOfPearlGrainLayout";
	rename -uid "E2E36B70-4C4C-B75E-006F-EBB545F3AA1A";
	setAttr ".re" -type "float2" 111 1 ;
	setAttr ".r" 26;
	setAttr ".n" -type "float2" 0.028000001 0.020439999 ;
createNode fractal -n "TradeCompoundsMotherOfPearlEdge";
	rename -uid "52CF2CAC-7B45-A206-B3D9-B2A19516FD1E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsMotherOfPearlEdgeChart";
	rename -uid "809A7F31-4148-05A3-1C9F-22844BEC0A52";
	setAttr ".re" -type "float2" 326 57 ;
createNode ramp -n "TradeCompoundsMotherOfPearlEdgeGauge";
	rename -uid "F91564D9-AC42-E691-E93E-06AD4A88F702";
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
createNode ramp -n "TradeCompoundsMotherOfPearlContour";
	rename -uid "6823A6B7-F249-BEAF-C904-75B865B77B3A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsMotherOfPearlPlies";
	rename -uid "578E2923-9A4B-4E17-FCD8-95BDD759ABFC";
createNode plusMinusAverage -n "TradeCompoundsMotherOfPearlStack";
	rename -uid "1EF4D979-7F4E-2377-BA58-7D8CDB81CF50";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsMotherOfPearlStack0";
	rename -uid "C2F3B2AA-D643-83FA-1482-14A61D7AD555";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsMotherOfPearlStack1";
	rename -uid "08E8F088-3A4D-380D-5CB2-0BB36C7EA6D0";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsMotherOfPearlStack2";
	rename -uid "939589B6-7440-B9B8-5ADD-CFAE617E8307";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsMotherOfPearlContact";
	rename -uid "53AEEC14-B445-8BB5-83A8-9BAA039A166A";
createNode plusMinusAverage -n "TradeCompoundsMotherOfPearlBearing";
	rename -uid "8FD485E3-254D-2623-B6D7-1B8D2F3C3A86";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsMotherOfPearlBearing0";
	rename -uid "5EC3170F-974E-ED91-D10A-20992181C057";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsMotherOfPearlBearing1";
	rename -uid "1CCDED9E-3E4A-3DDF-0FDA-FBA9C2FCADC7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsMotherOfPearlBearing2";
	rename -uid "49AB455E-054A-C7EC-7BFE-3DB23E644256";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsMotherOfPearlBearing3";
	rename -uid "C562863A-0D45-A816-5BB1-F6AE6273F3CA";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsMotherOfPearlProfile";
	rename -uid "F4067A2C-2541-DB9E-F168-2C877BBC491C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsMotherOfPearlProfile0";
	rename -uid "CEECD928-EF4D-608B-A2EB-0682B00A2BBA";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsMotherOfPearlProfile1";
	rename -uid "9C927121-AD44-9F65-3709-2DB3F16CF7EA";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsMotherOfPearlProfile2";
	rename -uid "E87E3D1A-9346-0D8E-F672-D891C522FA7A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsMotherOfPearlBodyColour";
	rename -uid "502432ED-3340-9195-E03A-519C892C32AF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsMotherOfPearlBodyColour0";
	rename -uid "762B3E7B-9C44-5FF4-D9AE-2CAAF3EC4D90";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsMotherOfPearlBodyColour1";
	rename -uid "89AA1F96-054B-393E-7837-87A18B00816C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsMotherOfPearlBodyColour2";
	rename -uid "689E8C7A-0A44-290F-3817-7C9B88C37B63";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsMotherOfPearlBodyColour3";
	rename -uid "C88EB5C7-4540-D136-45F5-7C82A7EFC9EA";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsMotherOfPearlPigment";
	rename -uid "DA295B5F-9141-5AF5-48D7-36B00F392F7A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13286832 0.23839757 0.26225066 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55201143 0.46778381 0.44520119 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.79910272 0.84687322 0.62396038 ;
createNode ramp -n "TradeCompoundsMotherOfPearlScatter";
	rename -uid "74B0A197-A449-1F55-E4EE-2D87DD9F01EB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31099999 0.31099999 0.31099999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.28748 0.28748 0.28748 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.15223999 0.15223999 0.15223999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.115 0.115 0.115 ;
createNode aiStandardSurface -n "TradeCompoundsMotherOfPearl";
	rename -uid "98F32C9F-0B41-6F9D-CEEC-EFAFEA4DDA52";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.142 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6200000047683716;
	setAttr ".specular_anisotropy" 0.37000000476837158;
	setAttr ".transmission" 0.096000000834465027;
	setAttr ".transmission_depth" 0.142;
	setAttr ".subsurface" 0.31499999761581421;
	setAttr ".subsurface_scale" 0.031239999999999997;
	setAttr ".coat" 0.22599999606609344;
	setAttr ".coat_roughness" 0.10103999823331833;
	setAttr ".thin_film_thickness" 434;
	setAttr ".thin_film_IOR" 1.5240000486373901;
	setAttr ".maker" -type "string" "{\"coat\": 0.226, \"composition\": \"Layered aragonite and organic matrix\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Polished shell panel\", \"heightCm\": 6.0, \"key\": \"CompoundsMotherOfPearl\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Mother-of-pearl\", \"palette\": [\"66868c\", \"c4b6b2\", \"e7edcf\"], \"reliefCm\": 0.0096, \"roughMax\": 0.311, \"roughMin\": 0.115, \"source\": \"Mother-of-pearl\", \"specularAnisotropy\": 0.37, \"specularIOR\": 1.62, \"structure\": \"Cut lamellae with overlapping terraces\", \"subsurface\": 0.315, \"thicknessCm\": 0.142, \"thinFilmIOR\": 1.524, \"thinFilmThickness\": 434.0, \"tools\": [\"curl3@29~.076\", \"fold14@28~.063\", \"fleck21x8\", \"step111@26~.028\", \"cord326x57\"], \"transmission\": 0.096, \"widthCm\": 4.6}";
createNode bump2d -n "TradeCompoundsMotherOfPearlStrike";
	rename -uid "24ABDCDB-EE42-F96A-426F-2CA86961CBD5";
	setAttr ".bd" 0.0096000004559755325;
createNode shadingEngine -n "TradeCompoundsMotherOfPearlSG";
	rename -uid "87629C22-E24A-A7D7-F3AE-219EA5C39506";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "FD0AD40A-034C-9D06-EE2D-82A1056D3768";
createNode polyCube -n "polyCube4";
	rename -uid "439C8428-CC44-6C35-6691-D88ABC2E77FE";
	setAttr ".w" 4.6;
	setAttr ".h" 0.142;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsMotherOfPearlReading";
	rename -uid "F0EFC6F4-0B4C-66B2-E7E2-58ABC07FB283";
	setAttr ".i1" -type "float3" 0.72248912 0.1522304 1 ;
createNode ramp -n "TradeCompoundsJetBody";
	rename -uid "4ADD29F1-B94F-6205-2E48-D6B71C9D4797";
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
createNode place2dTexture -n "TradeCompoundsJetBodyLayout";
	rename -uid "16A8466B-8C4B-2EA5-0487-C29E9A0CA947";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 42;
createNode ramp -n "TradeCompoundsJetProcess";
	rename -uid "16674F79-B044-FB44-F5CD-3EAB88FC2D4E";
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
createNode place2dTexture -n "TradeCompoundsJetProcessLayout";
	rename -uid "8A746AFB-4D4A-AB6B-4EAB-389701ED99F0";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" -42;
createNode fractal -n "TradeCompoundsJetInclusion";
	rename -uid "9AB75159-5549-C2CD-F82F-C49DBB44A117";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsJetInclusionChart";
	rename -uid "0D03FD82-484C-ED02-8D41-53B6BB149F4F";
	setAttr ".re" -type "float2" 21 3 ;
createNode ramp -n "TradeCompoundsJetInclusionGauge";
	rename -uid "D787BBE1-0F4C-CDE8-88C6-B8904E5AD842";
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
createNode ramp -n "TradeCompoundsJetGrain";
	rename -uid "5BEDCA61-9F44-2D34-3EA5-11A8A683FBA8";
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
createNode place2dTexture -n "TradeCompoundsJetGrainLayout";
	rename -uid "6B1449CD-0446-5C72-0B40-EBB2F4929DBB";
	setAttr ".re" -type "float2" 93 1 ;
	setAttr ".r" 48.000000000000007;
createNode fractal -n "TradeCompoundsJetEdge";
	rename -uid "5F5A9218-974A-FE74-D2B8-C7A87D277589";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsJetEdgeChart";
	rename -uid "A695B1C0-5748-DA8A-4756-378FF70C38DA";
	setAttr ".re" -type "float2" 281 281 ;
createNode ramp -n "TradeCompoundsJetEdgeGauge";
	rename -uid "F46A437E-3C4D-D58D-342F-F7B25554093F";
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
createNode ramp -n "TradeCompoundsJetPolisher";
	rename -uid "CFCC6BAE-9649-3251-F4DA-74A879D1C171";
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
createNode plusMinusAverage -n "TradeCompoundsJetFacet";
	rename -uid "B84D07BC-6646-DDD2-F2EC-AAA18D3345B2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsJetFacet0";
	rename -uid "78526CD1-204C-B9DF-BEB6-099E77015ED8";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeCompoundsJetFacet1";
	rename -uid "894A98B2-EA47-B519-147E-A4A80674F9AE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsJetFacet2";
	rename -uid "817C0282-934A-68B2-89F5-56A11FF75256";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeCompoundsJetGleam";
	rename -uid "B328DA6E-3048-0628-E1E5-709BDF331328";
createNode blendColors -n "TradeCompoundsJetContact";
	rename -uid "3449EFA5-B741-B8A2-DCDC-5198C11FF10B";
createNode plusMinusAverage -n "TradeCompoundsJetBearing";
	rename -uid "D390BDE8-0540-20ED-8E6F-A4ADC67AD991";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsJetBearing0";
	rename -uid "E69D04A0-954F-D9B8-4714-FD85AFE49160";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsJetBearing1";
	rename -uid "372E1A8F-E449-079A-2CB1-C68D7EAC3C53";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsJetBearing2";
	rename -uid "41050C88-7248-48FC-A8C2-4B91483C8B35";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsJetBearing3";
	rename -uid "CC2A6091-1F48-06B8-2027-84A5150E047F";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsJetProfile";
	rename -uid "F0E560DD-E74F-C91F-2FAD-C68EECAD41EA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsJetProfile0";
	rename -uid "530F994C-1146-E88F-A11E-A9BB21316959";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsJetProfile1";
	rename -uid "106D769A-3D42-03A2-96B0-1AB244600392";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsJetProfile2";
	rename -uid "D9EB5B25-BF47-6C53-83AA-3888317FADF5";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsJetBodyColour";
	rename -uid "FC12CC9F-0F43-669F-DF21-2D9CC2B079A4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsJetBodyColour0";
	rename -uid "AAAAA211-9546-49D0-9F4C-1E9205E18464";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsJetBodyColour1";
	rename -uid "E2561727-C64F-AB5F-6AD2-C3ABB8D5350D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsJetBodyColour2";
	rename -uid "797B1537-DB41-CA0C-3DF0-C0848D0D24F3";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsJetBodyColour3";
	rename -uid "6A01D0A5-7643-8B95-4EE4-E5A7D066C061";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsJetPigment";
	rename -uid "0774B873-EE42-06AE-D6A3-8696F19B4D5F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0021246888 0.0018211619 0.0030352699 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.0097212177 0.0080231931 0.011612245 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.034339808 0.029556835 0.036889449 ;
createNode ramp -n "TradeCompoundsJetScatter";
	rename -uid "517B0026-2E42-FC52-D65A-CE9FE8125843";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.23683999 0.23683999 0.23683999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.10367 0.10367 0.10367 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.067000002 0.067000002 0.067000002 ;
createNode aiStandardSurface -n "TradeCompoundsJet";
	rename -uid "79DD3BF3-2D4C-E0E7-3EC1-689B3F46C62C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.2 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.55 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6599999666213989;
	setAttr ".specular_anisotropy" 0.23000000417232513;
	setAttr ".transmission_depth" 0.55;
	setAttr ".coat" 0.56999999284744263;
	setAttr ".coat_roughness" 0.069899998605251312;
	setAttr ".maker" -type "string" "{\"coat\": 0.57, \"composition\": \"Compact fossil wood\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Lapped mourning jewellery\", \"heightCm\": 4.0, \"key\": \"CompoundsJet\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Jet\", \"palette\": [\"07060a\", \"19161c\", \"343036\"], \"reliefCm\": 0.117, \"roughMax\": 0.26, \"roughMin\": 0.067, \"source\": \"Jet\", \"specularAnisotropy\": 0.23, \"specularIOR\": 1.66, \"structure\": \"Hairline bedding across cut facets\", \"subsurface\": 0.0, \"thicknessCm\": 0.55, \"tools\": [\"tooth4@42\", \"step4@-42\", \"cord21x3\", \"file93@48\", \"dust281\"], \"transmission\": 0.0, \"widthCm\": 3.2}";
createNode bump2d -n "TradeCompoundsJetStrike";
	rename -uid "0F0DED41-B64A-DC2B-0D61-EFB0D21E8AA5";
	setAttr ".bd" 0.11699999868869781;
createNode shadingEngine -n "TradeCompoundsJetSG";
	rename -uid "420C1F6C-3C43-DBE6-5648-579D3D5B0022";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "A1C5F045-D942-502C-FEDC-E8B1A5ED358F";
createNode polyCube -n "polyCube5";
	rename -uid "DA5D5B9E-5445-850F-D24E-188D7CD7EDE6";
	setAttr ".w" 3.2;
	setAttr ".h" 0.55;
	setAttr ".d" 4;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsJetReading";
	rename -uid "B5E57B8A-FB44-8B47-9AD9-9A87810F597F";
	setAttr ".i1" -type "float3" 0.66686946 0.12445717 1 ;
createNode ramp -n "TradeCompoundsAmberBody";
	rename -uid "08DFB69A-5A4F-D6F4-075C-B7BCA9A6DBDB";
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
createNode place2dTexture -n "TradeCompoundsAmberBodyLayout";
	rename -uid "80E60BA7-2844-5BF0-5AA4-DDB4ECE08C39";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 35;
	setAttr ".n" -type "float2" 0.11 0.080300003 ;
createNode fractal -n "TradeCompoundsAmberProcess";
	rename -uid "8161C284-AB47-3032-4910-7B8D0AA50A24";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsAmberProcessChart";
	rename -uid "DCE9FF0C-ED44-653C-C07C-CEAEBABC431B";
	setAttr ".re" -type "float2" 5 3 ;
createNode ramp -n "TradeCompoundsAmberProcessGauge";
	rename -uid "A64E2AF4-6741-3CDB-C4F8-1C9F9B5704D0";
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
createNode fractal -n "TradeCompoundsAmberInclusion";
	rename -uid "2EAAF7F9-7D4A-2B6D-BCE4-5AA66D9E82ED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsAmberInclusionChart";
	rename -uid "F93FF0FE-5947-A61C-668A-BCAB9C972308";
	setAttr ".re" -type "float2" 19 16 ;
createNode ramp -n "TradeCompoundsAmberInclusionGauge";
	rename -uid "49B4E1DE-5341-95C7-6FC4-8EBDC75D6BDB";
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
createNode fractal -n "TradeCompoundsAmberGrain";
	rename -uid "9170BECE-B249-8DB3-556F-22B62C8F2EB4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsAmberGrainChart";
	rename -uid "9588C89B-4849-233F-948B-4B92AE7B07F9";
	setAttr ".re" -type "float2" 79 64 ;
createNode ramp -n "TradeCompoundsAmberGrainGauge";
	rename -uid "CBDCC47E-334C-821E-FE20-14B6F2E46756";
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
createNode fractal -n "TradeCompoundsAmberEdge";
	rename -uid "A8E5A9EB-6E4E-7CD7-05F1-E6A929DF8D68";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsAmberEdgeChart";
	rename -uid "C6716D74-CF41-EED2-8C9C-9CB2D776BC3E";
	setAttr ".re" -type "float2" 204 204 ;
createNode ramp -n "TradeCompoundsAmberEdgeGauge";
	rename -uid "B08273F8-9446-371E-BD5E-15B625FB33E8";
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
createNode plusMinusAverage -n "TradeCompoundsAmberChill";
	rename -uid "E55C07BB-774A-D9DE-9CAE-D4ACAC7BF482";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsAmberChill0";
	rename -uid "B59E704F-084B-8A34-E0FB-91AD719ED38F";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeCompoundsAmberChill1";
	rename -uid "171F65B2-3E41-A24D-3175-2AA4E9A46FDF";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeCompoundsAmberGas";
	rename -uid "1244EB77-E340-E1DD-7AF5-4E969C7194CC";
createNode plusMinusAverage -n "TradeCompoundsAmberMelt";
	rename -uid "D17BA07F-BD45-E114-B8D0-D182B39B37FD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsAmberMelt0";
	rename -uid "A838BBA2-CF49-2E34-7558-E1A9CC60E110";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeCompoundsAmberMelt1";
	rename -uid "DCF56AA5-184F-251D-5128-6C8C104BA0BE";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeCompoundsAmberMelt2";
	rename -uid "A308F5CF-A941-6584-BEC3-B69D3133E9D6";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeCompoundsAmberContact";
	rename -uid "CD45CA41-734E-666B-6F80-01887C294E7A";
createNode plusMinusAverage -n "TradeCompoundsAmberBearing";
	rename -uid "8D7FAE3B-4244-CBE7-169B-ABA4009652FF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsAmberBearing0";
	rename -uid "0D3F3C2C-BA4E-740B-2141-C1812D78F629";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsAmberBearing1";
	rename -uid "734EBCC0-2547-D4C9-CC66-B1AC424239FA";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsAmberBearing2";
	rename -uid "F7F4A9FA-C349-F873-AC26-8E9BDB51E7ED";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsAmberBearing3";
	rename -uid "D9A4E1BC-9840-E347-596C-DB8E89A1333F";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsAmberProfile";
	rename -uid "FF781111-BD46-6E2E-371B-BEAA05ED9F7B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsAmberProfile0";
	rename -uid "085FCA0F-F647-A683-B89D-D49372AE9475";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsAmberProfile1";
	rename -uid "F872A418-4943-FDF0-6C7B-549414B541AE";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsAmberProfile2";
	rename -uid "CFF312E6-B945-4A07-B9A1-07A66DBA4FD3";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsAmberBodyColour";
	rename -uid "F86925DF-F441-98E0-7013-328D33153227";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsAmberBodyColour0";
	rename -uid "62D2C3D7-3045-5474-6C68-E5AC92E40603";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsAmberBodyColour1";
	rename -uid "38F29701-D440-DA79-CA1B-02886831F257";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsAmberBodyColour2";
	rename -uid "150C3F9B-A94E-C0D2-DDBB-9AA5BDB31A40";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsAmberBodyColour3";
	rename -uid "E2F71A5C-884B-047C-65FE-D48DA0ADD98A";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsAmberPigment";
	rename -uid "395B42DE-D343-0B6A-A51D-029A45461DD8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.097587347 0.014443844 0.0018211619 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55201143 0.10946171 0.004024717 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.78353781 0.45641103 0.066625938 ;
createNode ramp -n "TradeCompoundsAmberScatter";
	rename -uid "AFE3F170-2849-C057-C9D4-5381BCD5C473";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.24600001 0.24600001 0.24600001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.22596 0.22596 0.22596 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.11073 0.11073 0.11073 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.079000004 0.079000004 0.079000004 ;
createNode aiStandardSurface -n "TradeCompoundsAmber";
	rename -uid "33886C9B-BC41-1B90-3F2D-D8A01FC30C1E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.81 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.048000000417232513;
	setAttr ".transmission" 0.74500000476837158;
	setAttr ".transmission_depth" 0.81;
	setAttr ".subsurface" 0.046000000089406967;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.33000001311302185;
	setAttr ".coat_roughness" 0.073940001428127289;
	setAttr ".maker" -type "string" "{\"coat\": 0.33, \"composition\": \"Fossil resin with internal flow\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Clear cabinet polish\", \"heightCm\": 6.0, \"key\": \"CompoundsAmber\", \"metalness\": 0.0, \"method\": \"pour\", \"name\": \"Amber\", \"palette\": [\"582006\", \"c45d0d\", \"e5b449\"], \"reliefCm\": 0.019, \"roughMax\": 0.246, \"roughMin\": 0.079, \"source\": \"Amber\", \"specularAnisotropy\": 0.048, \"specularIOR\": 1.54, \"structure\": \"Broad whorls enclosing minute gas inclusions\", \"subsurface\": 0.046, \"thicknessCm\": 0.81, \"tools\": [\"curl2@35~.11\", \"rind5x3\", \"blow19x16\", \"pore79x64\", \"fleck204\"], \"transmission\": 0.745, \"widthCm\": 4.9}";
createNode bump2d -n "TradeCompoundsAmberStrike";
	rename -uid "04F0CADE-F94E-59FF-FDC0-87B22C50C767";
	setAttr ".bd" 0.018999999389052391;
createNode shadingEngine -n "TradeCompoundsAmberSG";
	rename -uid "F4ECFFAA-B043-27A0-DE7E-7B9BD94879B1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "57BB01D3-004D-C5E1-78DA-3883018A8290";
createNode polyCube -n "polyCube6";
	rename -uid "8FCDA3EE-A447-697E-E57F-B88239F87374";
	setAttr ".w" 4.9;
	setAttr ".h" 0.81;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsAmberReading";
	rename -uid "DACEA3D6-024A-0A9F-93DC-76A12CE7C194";
	setAttr ".i1" -type "float3" 0.54664552 0.12939507 1 ;
createNode ramp -n "TradeCompoundsCoralBody";
	rename -uid "C6359A77-E443-0E6B-351A-8A9EB177A85D";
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
createNode place2dTexture -n "TradeCompoundsCoralBodyLayout";
	rename -uid "5350FF06-A944-C037-B102-618E9E5EFF88";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.026000001 0.01898 ;
createNode ramp -n "TradeCompoundsCoralProcess";
	rename -uid "654E462B-044B-8AE2-E67D-C6815EEE1F8C";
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
createNode place2dTexture -n "TradeCompoundsCoralProcessLayout";
	rename -uid "9B3544D0-B943-22AD-CDB4-5AB3115405C3";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".n" -type "float2" 0.039000001 0.02847 ;
createNode fractal -n "TradeCompoundsCoralInclusion";
	rename -uid "9204C2B6-844D-A58F-F127-FC99E91DD714";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsCoralInclusionChart";
	rename -uid "6296CB84-424F-E6E2-1FCD-0781A4175D3E";
	setAttr ".re" -type "float2" 19 8 ;
createNode ramp -n "TradeCompoundsCoralInclusionGauge";
	rename -uid "4D02A5E4-1B4F-2780-DBDF-C6AC6B158CAF";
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
createNode ramp -n "TradeCompoundsCoralGrain";
	rename -uid "EB1D023D-B04E-6C37-2F98-F78BF1FE6BAC";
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
createNode place2dTexture -n "TradeCompoundsCoralGrainLayout";
	rename -uid "2016040D-2E41-DB96-2262-248B1F23AEDD";
	setAttr ".re" -type "float2" 89 1 ;
	setAttr ".n" -type "float2" 0.013 0.0094900001 ;
createNode fractal -n "TradeCompoundsCoralEdge";
	rename -uid "EA5D4982-0848-6163-30B2-C497E6C1629F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsCoralEdgeChart";
	rename -uid "56EECC53-F945-A5FE-EA1B-E6BC3AB17E35";
	setAttr ".re" -type "float2" 197 53 ;
createNode ramp -n "TradeCompoundsCoralEdgeGauge";
	rename -uid "E623F829-1A4B-F444-C685-9D9488400277";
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
createNode plusMinusAverage -n "TradeCompoundsCoralPores";
	rename -uid "F43D9D9A-1845-C67A-6353-639E5B38DACD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCoralPores0";
	rename -uid "664414E6-414C-BDD2-5FE0-00B8FAF3D00F";
	setAttr ".i2" 0.35;
createNode multDL -n "TradeCompoundsCoralPores1";
	rename -uid "AF609710-174C-C1FE-0466-13A0EE254C66";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeCompoundsCoralPores2";
	rename -uid "1EF6763A-CE4D-7756-EEB9-7CB5CCD77D74";
	setAttr ".i2" 0.38;
createNode blendColors -n "TradeCompoundsCoralRay";
	rename -uid "D603FE1B-2749-0A30-CADA-C89BF4D043FE";
createNode blendColors -n "TradeCompoundsCoralContact";
	rename -uid "486F12C1-2745-9C29-6178-01B8D4561800";
createNode plusMinusAverage -n "TradeCompoundsCoralBearing";
	rename -uid "268B6072-C04E-CED8-B07E-49838040AB68";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCoralBearing0";
	rename -uid "FA04B084-7E4E-3C98-1EC4-358E86A3EEA5";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsCoralBearing1";
	rename -uid "A282426A-6644-C01B-8A0A-50BD429D42D2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsCoralBearing2";
	rename -uid "89013567-444F-78F6-2125-DCAEC959B550";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsCoralBearing3";
	rename -uid "3EDC36FD-E84A-FE69-862C-D6BE343C8280";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsCoralProfile";
	rename -uid "D19E8952-AB43-230F-E935-C8BA5BAD0766";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCoralProfile0";
	rename -uid "D8A6FF08-9249-AD5A-9803-5F93E5A59FFE";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsCoralProfile1";
	rename -uid "37EF8237-D743-2CCA-234C-DEBF4612CE41";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsCoralProfile2";
	rename -uid "2878243A-A348-BFF8-837A-0EB1B9E517BE";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsCoralBodyColour";
	rename -uid "60646599-174C-25BB-DB6F-42B90B61CF1E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCoralBodyColour0";
	rename -uid "204548AD-5443-B6D9-503B-21A911EAE7AD";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsCoralBodyColour1";
	rename -uid "0C215FEE-7B41-093B-79DD-A2A2011D0FA9";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsCoralBodyColour2";
	rename -uid "7332C3E2-F144-D893-07FD-249220730989";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsCoralBodyColour3";
	rename -uid "F1A4526B-D44D-60DC-63D0-DB8E15E58CF9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsCoralPigment";
	rename -uid "E3B503ED-1249-7BFE-C35D-229BD87D7260";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.27467731 0.022173885 0.015208514 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55201143 0.086500458 0.040915199 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.76052451 0.32314321 0.14126329 ;
createNode ramp -n "TradeCompoundsCoralScatter";
	rename -uid "C18CC1A4-AD44-21AE-F080-2BB024036A09";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.40200001 0.40200001 0.40200001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.37608001 0.37608001 0.37608001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.22703999 0.22703999 0.22703999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.186 0.186 0.186 ;
createNode aiStandardSurface -n "TradeCompoundsCoral";
	rename -uid "12A2CC41-E94D-FD4A-CE4C-2BBF8EF48F6C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5.2 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.65 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5700000524520874;
	setAttr ".specular_anisotropy" 0.31000000238418579;
	setAttr ".transmission" 0.024000000208616257;
	setAttr ".transmission_depth" 0.65;
	setAttr ".subsurface" 0.23000000417232513;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.2800000011920929;
	setAttr ".coat_roughness" 0.14927999675273895;
	setAttr ".maker" -type "string" "{\"coat\": 0.28, \"composition\": \"Polished historical red coral surface\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Rounded cutting with soft polish\", \"heightCm\": 5.2, \"key\": \"CompoundsCoral\", \"metalness\": 0.0, \"method\": \"grain\", \"name\": \"Coral\", \"palette\": [\"8f2921\", \"c45339\", \"e29a69\"], \"reliefCm\": 0.016, \"roughMax\": 0.402, \"roughMin\": 0.186, \"source\": \"Coral\", \"specularAnisotropy\": 0.31, \"specularIOR\": 1.57, \"structure\": \"Fine lengthwise grooves and lenticular voids\", \"subsurface\": 0.23, \"thicknessCm\": 0.65, \"tools\": [\"fly3~.026\", \"rib12~.039\", \"pore19x8\", \"file89~.013\", \"fleck197x53\"], \"transmission\": 0.024, \"widthCm\": 1.9}";
createNode bump2d -n "TradeCompoundsCoralStrike";
	rename -uid "04CAC92F-8143-0BC9-AE28-A3982E967BD7";
	setAttr ".bd" 0.016000000759959221;
createNode shadingEngine -n "TradeCompoundsCoralSG";
	rename -uid "50B88059-EF4F-D7DB-FDCF-C480297492D2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "CEDC6080-E043-F2E5-BDA8-9F93A7735194";
createNode polyCube -n "polyCube7";
	rename -uid "51F44CAC-EE4B-805B-6243-85A2743F19B8";
	setAttr ".w" 1.9;
	setAttr ".h" 0.65;
	setAttr ".d" 5.2;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsCoralReading";
	rename -uid "B277CE84-BF4E-82C3-889B-E1B894F8C089";
	setAttr ".i1" -type "float3" 0.41154122 0.33780551 1 ;
createNode ramp -n "TradeCompoundsPearlBody";
	rename -uid "7380CED6-6541-8B47-51A2-B78F41B985EA";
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
createNode place2dTexture -n "TradeCompoundsPearlBodyLayout";
	rename -uid "D6C5F055-9D44-0BF0-7A70-BAA7C5797E17";
createNode ramp -n "TradeCompoundsPearlProcess";
	rename -uid "03D2D130-1148-8A84-8852-44A2A6402FC8";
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
createNode place2dTexture -n "TradeCompoundsPearlProcessLayout";
	rename -uid "59875269-A742-14CE-37A7-DBB8C60A7537";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".n" -type "float2" 0.090999998 0.066430002 ;
createNode fractal -n "TradeCompoundsPearlInclusion";
	rename -uid "6C8CF704-ED4C-96D5-1F0C-679F9DAFED06";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsPearlInclusionChart";
	rename -uid "5669DAF0-1142-4557-954F-83AAE5F74349";
	setAttr ".re" -type "float2" 22 23 ;
createNode ramp -n "TradeCompoundsPearlInclusionGauge";
	rename -uid "BC0BA699-574E-0EA2-7C4B-E5AC776CF344";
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
createNode ramp -n "TradeCompoundsPearlGrain";
	rename -uid "F3A95526-6C4C-FE77-7253-C59280F1F32C";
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
createNode place2dTexture -n "TradeCompoundsPearlGrainLayout";
	rename -uid "4F845C65-F04B-BCC1-EC8A-CABDE9CA69C0";
	setAttr ".re" -type "float2" 93 103 ;
	setAttr ".n" -type "float2" 0.035 0.02555 ;
createNode fractal -n "TradeCompoundsPearlEdge";
	rename -uid "492EC506-E840-AA52-56C7-EC90F0C01462";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPearlEdgeChart";
	rename -uid "A9C54F5F-0C4F-83A0-B336-929C12E0A7A8";
	setAttr ".re" -type "float2" 173 173 ;
createNode ramp -n "TradeCompoundsPearlEdgeGauge";
	rename -uid "BFCF4A9C-5C45-D609-BDE4-F4AC8CD35533";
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
createNode blendColors -n "TradeCompoundsPearlCords";
	rename -uid "F55A93D2-C643-A728-AAA0-93BFFABC34EC";
createNode plusMinusAverage -n "TradeCompoundsPearlSweep";
	rename -uid "06A10189-2C4E-1A0C-6461-9CB2D4B5CB20";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPearlSweep0";
	rename -uid "15F4F63C-0F4E-1780-9722-DB8A10FAC966";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeCompoundsPearlSweep1";
	rename -uid "00993CA7-124F-A04D-09E8-F59E7D6E324C";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeCompoundsPearlSweep2";
	rename -uid "7F955C3E-0B4A-8B6F-4288-39BE436F3DEA";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeCompoundsPearlGather";
	rename -uid "CB83BF81-0941-4B71-D5CE-88A8FB95849A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPearlGather0";
	rename -uid "2E95D369-A44C-571D-422C-65AF5AE38BDB";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeCompoundsPearlGather1";
	rename -uid "A7CEFEAD-CD4E-8732-F55C-0793CDA7BC7D";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeCompoundsPearlGather2";
	rename -uid "4CDAD35D-0D42-F834-EC42-A3A4610985B4";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeCompoundsPearlContact";
	rename -uid "D90C5906-A94D-73A3-EF1E-ACBDAADB7CD8";
createNode plusMinusAverage -n "TradeCompoundsPearlBearing";
	rename -uid "FC3F1305-914B-9980-CCF0-9495104B2AEF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPearlBearing0";
	rename -uid "391C58B5-AF45-0B6C-B1DE-F1A0EDA57D63";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPearlBearing1";
	rename -uid "866BC3A4-904A-BA96-562D-B3AF23AE4511";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsPearlBearing2";
	rename -uid "D6B26BFD-9B45-F9EB-C50B-D688C3F521F9";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsPearlBearing3";
	rename -uid "721F6754-B646-2558-AEF5-81801C0BC171";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsPearlProfile";
	rename -uid "55358546-2E42-89A7-0929-EBBBD976B78D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPearlProfile0";
	rename -uid "811A2D48-1E44-E37E-B32B-4CBB0780697D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsPearlProfile1";
	rename -uid "2D31CE23-504A-9EAD-3791-A88CBF721DD9";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsPearlProfile2";
	rename -uid "EA414EC7-0346-060A-EDD9-83A2B379B035";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsPearlBodyColour";
	rename -uid "33D3A18F-0D42-653C-0684-FFA0CE09926A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPearlBodyColour0";
	rename -uid "8A41BBD3-F14F-E42F-1BB5-0C83230EE8AA";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsPearlBodyColour1";
	rename -uid "A465B39F-444A-1256-BE60-5BA56A5FADD6";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsPearlBodyColour2";
	rename -uid "445EEAAB-3045-68C9-8F5C-37B4B9E4814D";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsPearlBodyColour3";
	rename -uid "D13233F4-1040-F79B-A3E5-0CA2BAD7ED1E";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsPearlPigment";
	rename -uid "03EBF8F9-5D45-D6A7-C08E-86956FE7AEFD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.34191442 0.2158605 0.19461784 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.66538727 0.51491767 0.40724021 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.89626938 0.82278574 0.59720176 ;
createNode ramp -n "TradeCompoundsPearlScatter";
	rename -uid "B4FDA83B-7F4D-6254-D713-B4B54816203E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31400001 0.31400001 0.31400001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.29264 0.29264 0.29264 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.16982 0.16982 0.16982 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.13600001 0.13600001 0.13600001 ;
createNode aiStandardSurface -n "TradeCompoundsPearl";
	rename -uid "9050883B-0944-BBE1-08BA-B782EB96E644";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.94 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6119999885559082;
	setAttr ".specular_anisotropy" 0.20999999344348907;
	setAttr ".transmission" 0.05299999937415123;
	setAttr ".transmission_depth" 0.94;
	setAttr ".subsurface" 0.34900000691413879;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.21299999952316284;
	setAttr ".coat_roughness" 0.11196000128984451;
	setAttr ".thin_film_thickness" 373;
	setAttr ".thin_film_IOR" 1.5160000324249268;
	setAttr ".maker" -type "string" "{\"coat\": 0.213, \"composition\": \"Concentric nacre on a curved substrate\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Natural orient with faint pits\", \"heightCm\": 1.4, \"key\": \"CompoundsPearl\", \"metalness\": 0.0, \"method\": \"spin\", \"name\": \"Pearl\", \"palette\": [\"9e807a\", \"d5beab\", \"f3eacb\"], \"reliefCm\": 0.008, \"roughMax\": 0.314, \"roughMin\": 0.136, \"source\": \"Pearl\", \"specularAnisotropy\": 0.21, \"specularIOR\": 1.612, \"structure\": \"Overlapping irregular growth terraces\", \"subsurface\": 0.349, \"thicknessCm\": 0.94, \"thinFilmIOR\": 1.516, \"thinFilmThickness\": 373.0, \"tools\": [\"dome1\", \"ring3x4~.091\", \"blow22x23\", \"ring93x103~.035\", \"fleck173\"], \"transmission\": 0.053, \"widthCm\": 1.4}";
createNode bump2d -n "TradeCompoundsPearlStrike";
	rename -uid "A1524711-7641-EF29-F018-81B8A85EDCB8";
	setAttr ".bd" 0.0080000003799796104;
createNode shadingEngine -n "TradeCompoundsPearlSG";
	rename -uid "3734D20D-704B-416E-7B4E-77A520EEF896";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "E0989C93-5448-EEAA-598A-F99B0C227507";
createNode polyCube -n "polyCube8";
	rename -uid "4798A830-264F-9866-B439-7ABCE980301E";
	setAttr ".w" 1.4;
	setAttr ".h" 0.94;
	setAttr ".d" 1.4;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsPearlReading";
	rename -uid "54DF93B4-D648-E24C-EC35-CA8E54A3C96F";
	setAttr ".i1" -type "float3" 0.40751201 0.22207746 1 ;
createNode fractal -n "TradeCompoundsTortoiseshellBody";
	rename -uid "DF8C2A18-4044-31C9-0E8A-3CAE47E25F7C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsTortoiseshellBodyChart";
	rename -uid "3FFEF340-D645-4F8F-3733-3FAA05B7FFB2";
	setAttr ".re" -type "float2" 4 3 ;
createNode ramp -n "TradeCompoundsTortoiseshellBodyGauge";
	rename -uid "19450DA3-164D-C924-AB7A-578645ADC343";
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
createNode fractal -n "TradeCompoundsTortoiseshellProcess";
	rename -uid "212EA543-C049-D105-4AD3-BCAD247E8FED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsTortoiseshellProcessChart";
	rename -uid "9BAE3D1D-5C42-BFBE-6D9C-C3A7B812239D";
	setAttr ".re" -type "float2" 12 4 ;
createNode ramp -n "TradeCompoundsTortoiseshellProcessGauge";
	rename -uid "17412C45-9E4A-13C3-6765-EA9F7B369776";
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
createNode fractal -n "TradeCompoundsTortoiseshellInclusion";
	rename -uid "2421C258-CB4F-C0CB-45D2-4BA89A4E413D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsTortoiseshellInclusionChart";
	rename -uid "AD7F78BF-754E-1584-0187-16BACD558795";
	setAttr ".re" -type "float2" 7 6 ;
createNode ramp -n "TradeCompoundsTortoiseshellInclusionGauge";
	rename -uid "23BAC65B-D54E-03E0-949B-2E8BFE6B274F";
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
createNode fractal -n "TradeCompoundsTortoiseshellGrain";
	rename -uid "85986D94-A146-7D5B-C88D-059B4D51A0B5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsTortoiseshellGrainChart";
	rename -uid "D0D70BF1-A14E-C79E-E881-9F9C2E79315B";
	setAttr ".re" -type "float2" 138 56 ;
createNode ramp -n "TradeCompoundsTortoiseshellGrainGauge";
	rename -uid "66F2FBA1-2342-C907-DF3B-A6BD3DE943CE";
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
createNode fractal -n "TradeCompoundsTortoiseshellEdge";
	rename -uid "2569DAA2-0940-E87E-0C38-87805AEAB2C0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsTortoiseshellEdgeChart";
	rename -uid "E2B54A29-EE49-F111-8C78-039A0A1FF872";
	setAttr ".re" -type "float2" 241 241 ;
createNode ramp -n "TradeCompoundsTortoiseshellEdgeGauge";
	rename -uid "F1109CAC-E642-CBF6-5870-59BE79B26809";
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
createNode ramp -n "TradeCompoundsTortoiseshellPlatelet";
	rename -uid "A3616323-4B43-8F65-F09C-298CE2647CC9";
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
createNode blendColors -n "TradeCompoundsTortoiseshellFlakes";
	rename -uid "CCBB184A-FF46-E18D-4A2B-BE97592E3FB1";
createNode plusMinusAverage -n "TradeCompoundsTortoiseshellSpecimen";
	rename -uid "33809857-0D4D-48C8-4DB5-459E8CA81E01";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsTortoiseshellSpecimen0";
	rename -uid "B1DF191D-5B40-A499-BA03-C3918DF8EE72";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeCompoundsTortoiseshellSpecimen1";
	rename -uid "A0191C71-DE45-8F2E-DFA0-E687EB2BFFD3";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeCompoundsTortoiseshellSpecimen2";
	rename -uid "AC855EE4-EC47-8186-3EA9-C28019D1E3DC";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeCompoundsTortoiseshellContact";
	rename -uid "D6E15A65-A742-AB66-C763-B094675F651E";
createNode plusMinusAverage -n "TradeCompoundsTortoiseshellBearing";
	rename -uid "FEE833A8-B149-97B1-FC71-188B6DB77051";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsTortoiseshellBearing0";
	rename -uid "8A472239-FB4A-D8A7-6F0E-CBBCD9DB9E1B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsTortoiseshellBearing1";
	rename -uid "22ACF8AC-3442-8DBF-2785-BB926A545036";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsTortoiseshellBearing2";
	rename -uid "C5872F4D-D146-CA63-94B7-3D890819DFF1";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsTortoiseshellBearing3";
	rename -uid "2753B759-F14C-39CC-97B4-EBB3A8F4D54B";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsTortoiseshellProfile";
	rename -uid "638D82F3-E24F-BF82-CDD3-62B3F6B1456A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsTortoiseshellProfile0";
	rename -uid "38412AEC-E845-5DBC-4C19-58A35C51B9A0";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsTortoiseshellProfile1";
	rename -uid "F55B57D8-6041-E315-5712-C2BCB41EFEAD";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsTortoiseshellProfile2";
	rename -uid "4F95E042-FE4F-11B0-1F72-518AB85CD65E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsTortoiseshellBodyColour";
	rename -uid "E13D9477-484D-15EC-B2F6-9586DDC989C4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsTortoiseshellBodyColour0";
	rename -uid "7B8FECFD-794F-1DC7-4378-3F9F0A2D6E90";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsTortoiseshellBodyColour1";
	rename -uid "50E73FEF-474F-3DB7-A197-2A847FEA0179";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsTortoiseshellBodyColour2";
	rename -uid "AB77561F-FB46-1BCB-38E0-ABB3BBD65AB0";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsTortoiseshellBodyColour3";
	rename -uid "1BADA641-D044-8F61-8A49-3E9A044737ED";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsTortoiseshellPigment";
	rename -uid "EEEC82BA-A745-FAB4-504A-E28C29D161BA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.020288562 0.0036765074 0.0027317428 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.17464741 0.033104766 0.010960094 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74540418 0.35640013 0.056128491 ;
createNode ramp -n "TradeCompoundsTortoiseshellScatter";
	rename -uid "7CA4B98B-3641-F90E-533C-659B9022255F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31200001 0.31200001 0.31200001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.28799999 0.28799999 0.28799999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.112 0.112 0.112 ;
createNode aiStandardSurface -n "TradeCompoundsTortoiseshell";
	rename -uid "654622A0-1F42-7FD7-09CA-2998B92F93E1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.32 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5520000457763672;
	setAttr ".specular_anisotropy" 0.17399999499320984;
	setAttr ".transmission" 0.38999998569488525;
	setAttr ".transmission_depth" 0.32;
	setAttr ".subsurface" 0.12999999523162842;
	setAttr ".subsurface_scale" 0.0704;
	setAttr ".coat" 0.41200000047683716;
	setAttr ".coat_roughness" 0.099679999053478241;
	setAttr ".maker" -type "string" "{\"coat\": 0.412, \"composition\": \"Translucent mottled keratin scute\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Pressed and hand polished\", \"heightCm\": 12.0, \"key\": \"CompoundsTortoiseshell\", \"metalness\": 0.0, \"method\": \"flake\", \"name\": \"Tortoiseshell\", \"palette\": [\"270c09\", \"74331b\", \"e0a143\"], \"reliefCm\": 0.011, \"roughMax\": 0.312, \"roughMin\": 0.112, \"source\": \"Tortoiseshell\", \"specularAnisotropy\": 0.174, \"specularIOR\": 1.552, \"structure\": \"Dark pigment islands with lighter boundaries\", \"subsurface\": 0.13, \"thicknessCm\": 0.32, \"tools\": [\"swell4x3\", \"cord12x4\", \"fleck7x6\", \"vein138x56\", \"dust241\"], \"transmission\": 0.39, \"widthCm\": 7.9}";
createNode bump2d -n "TradeCompoundsTortoiseshellStrike";
	rename -uid "9877FFE8-D54A-25C8-799F-CC942AB941DE";
	setAttr ".bd" 0.010999999940395355;
createNode shadingEngine -n "TradeCompoundsTortoiseshellSG";
	rename -uid "1FF6EB92-AD47-3230-59A8-C2A9C5C70E60";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "A4783046-CA45-6F60-7A41-769F69FFD13D";
createNode polyCube -n "polyCube9";
	rename -uid "F298DA59-2C43-713E-7993-238BE191A855";
	setAttr ".w" 7.9;
	setAttr ".h" 0.32;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsTortoiseshellReading";
	rename -uid "CC6108B9-1944-C3F9-6ED6-B3B198DD70DF";
	setAttr ".i1" -type "float3" 0.66947377 0.19138634 1 ;
createNode ramp -n "TradeCompoundsIvoryBody";
	rename -uid "50D10960-F34E-9035-0F9F-5597BC821C1B";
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
createNode place2dTexture -n "TradeCompoundsIvoryBodyLayout";
	rename -uid "F5FB4E7D-9341-4CFF-A0EE-758FBB0F5519";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" 49;
	setAttr ".n" -type "float2" 0.034000002 0.02482 ;
createNode ramp -n "TradeCompoundsIvoryProcess";
	rename -uid "18CDABD4-1B41-5289-D25E-85B825D234B9";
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
createNode place2dTexture -n "TradeCompoundsIvoryProcessLayout";
	rename -uid "CD742FBB-1449-326A-048F-21B0059617F3";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" -49;
	setAttr ".n" -type "float2" 0.034000002 0.02482 ;
createNode fractal -n "TradeCompoundsIvoryInclusion";
	rename -uid "D199813E-BE4B-1829-87D5-AAA5C82303BE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsIvoryInclusionChart";
	rename -uid "E210FB74-3E4C-9EE3-84B0-B4B654B126C5";
	setAttr ".re" -type "float2" 7 4 ;
createNode ramp -n "TradeCompoundsIvoryInclusionGauge";
	rename -uid "79B442CF-DA47-A242-6771-169C78B7C411";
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
createNode ramp -n "TradeCompoundsIvoryGrain";
	rename -uid "9481178E-F640-EE93-C219-50BDBF3D4522";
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
createNode place2dTexture -n "TradeCompoundsIvoryGrainLayout";
	rename -uid "080ADA18-B34D-4945-F2C3-B0B3BC097524";
	setAttr ".re" -type "float2" 103 1 ;
	setAttr ".r" 52;
createNode ramp -n "TradeCompoundsIvoryEdge";
	rename -uid "F7539021-174F-647B-56A6-F6B97303E0E3";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsIvoryEdgeLayout";
	rename -uid "0523BFAD-FC41-6EF6-1DC7-31BB0B7C9B6C";
	setAttr ".re" -type "float2" 181 1 ;
	setAttr ".r" -47;
	setAttr ".n" -type "float2" 0.015 0.01095 ;
createNode ramp -n "TradeCompoundsIvoryKeyway";
	rename -uid "FC9CA454-1F41-C923-6071-01B43037B051";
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
createNode plusMinusAverage -n "TradeCompoundsIvoryDam";
	rename -uid "E9B80482-AD48-674C-F5BD-698FEB003887";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsIvoryDam0";
	rename -uid "6578DF23-E949-7C6C-76C6-5A8353352D5D";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeCompoundsIvoryDam1";
	rename -uid "F0ADF504-D74F-459B-F904-1FA24B3C0DD8";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeCompoundsIvoryDam2";
	rename -uid "DB0B3528-E543-77A5-D118-80A1EC054D6C";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeCompoundsIvorySet";
	rename -uid "AE88F883-5D49-F15D-CB78-BEBCCFA2AA06";
createNode blendColors -n "TradeCompoundsIvoryContact";
	rename -uid "C74265AB-0444-FE99-7662-30B2AA68B30E";
createNode plusMinusAverage -n "TradeCompoundsIvoryBearing";
	rename -uid "3797ED8A-2A41-6314-32A1-E6A905187912";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsIvoryBearing0";
	rename -uid "C52B322D-594E-6C54-5E11-9EB78D607E18";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsIvoryBearing1";
	rename -uid "1405C1FE-4B4D-BE71-691D-1F98F9A5E7EE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsIvoryBearing2";
	rename -uid "254EE16D-C640-DBDE-0CA3-5FBD6B6FBFC3";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsIvoryBearing3";
	rename -uid "32117135-8A4F-6B43-7FA6-6CA34F56A831";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsIvoryProfile";
	rename -uid "A04F99AD-FE46-7B81-13BE-58B077737D88";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsIvoryProfile0";
	rename -uid "DDFE23AC-2D48-EDD7-D71F-B4962647407E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsIvoryProfile1";
	rename -uid "FCCB4670-294D-90A6-CDE0-A2B02370DA82";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsIvoryProfile2";
	rename -uid "048228C8-824E-2BCD-D966-84BD93784B54";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsIvoryBodyColour";
	rename -uid "3056041A-EB4D-C5A7-E2FD-E386D7C904BA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsIvoryBodyColour0";
	rename -uid "2E426F8B-9B40-2F52-0367-4D9B5FF0E378";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsIvoryBodyColour1";
	rename -uid "7111FDDD-E642-3802-3FE4-2DA81CB89848";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsIvoryBodyColour2";
	rename -uid "ED7DFCA1-9E48-FE0C-4D9C-04BC4EDFE293";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsIvoryBodyColour3";
	rename -uid "1CF2AEFB-FE4B-7B3C-1FB9-8A8321B940A6";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsIvoryPigment";
	rename -uid "087F5425-C349-0C8F-6693-E8BFD215F371";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.38132602 0.26225066 0.12743768 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.68668532 0.56471151 0.35640013 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8796224 0.81484658 0.65837485 ;
createNode ramp -n "TradeCompoundsIvoryScatter";
	rename -uid "90446096-7D42-9D6E-1187-D5A717B94814";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.361 0.361 0.361 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.33880001 0.33880001 0.33880001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.21115001 0.21115001 0.21115001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.176 0.176 0.176 ;
createNode aiStandardSurface -n "TradeCompoundsIvory";
	rename -uid "1EC1BB88-F644-F9E4-431F-D394C4DA2D15";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 4.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.66 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5490000247955322;
	setAttr ".specular_anisotropy" 0.15099999308586121;
	setAttr ".transmission" 0.032999999821186066;
	setAttr ".transmission_depth" 0.66;
	setAttr ".subsurface" 0.37999999523162842;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.23199999332427979;
	setAttr ".coat_roughness" 0.13853999972343445;
	setAttr ".maker" -type "string" "{\"coat\": 0.232, \"composition\": \"Historical carved dentine surface\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Close warm polish\", \"heightCm\": 4.8, \"key\": \"CompoundsIvory\", \"metalness\": 0.0, \"method\": \"inlay\", \"name\": \"Ivory\", \"palette\": [\"a68c64\", \"d8c6a1\", \"f1e9d4\"], \"reliefCm\": 0.0067, \"roughMax\": 0.361, \"roughMin\": 0.176, \"source\": \"Ivory\", \"specularAnisotropy\": 0.151, \"specularIOR\": 1.549, \"structure\": \"Fine crossing light lines on transverse cut\", \"subsurface\": 0.38, \"thicknessCm\": 0.66, \"tools\": [\"curl11@49~.034\", \"curl11@-49~.034\", \"rind7x4\", \"file103@52\", \"fold181@-47~.015\"], \"transmission\": 0.033, \"widthCm\": 4.1}";
createNode bump2d -n "TradeCompoundsIvoryStrike";
	rename -uid "F6382177-D94C-1B7E-355D-7F9B7368EC8E";
	setAttr ".bd" 0.0066999997943639755;
createNode shadingEngine -n "TradeCompoundsIvorySG";
	rename -uid "FBABCE9D-0248-FD71-B054-35831FAAF30C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "7EB82ABA-9345-C24A-7941-6EB2A098B327";
createNode polyCube -n "polyCube10";
	rename -uid "FD4CEBB7-6F4A-C510-CA5D-EF987460A5B0";
	setAttr ".w" 4.1;
	setAttr ".h" 0.66;
	setAttr ".d" 4.8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsIvoryReading";
	rename -uid "1DCC368B-2449-748B-DF20-04B1A586A931";
	setAttr ".i1" -type "float3" 0.51779133 0.27389771 1 ;
createNode ramp -n "TradeCompoundsGutStringsBody";
	rename -uid "89888058-794F-C60A-4E5E-14A24CFAD54C";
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
createNode place2dTexture -n "TradeCompoundsGutStringsBodyLayout";
	rename -uid "A866CE49-1848-3B6F-A45F-44BBAA9B4619";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "TradeCompoundsGutStringsProcess";
	rename -uid "10A5664C-B843-4D9C-F58E-1B9054D83D15";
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
createNode place2dTexture -n "TradeCompoundsGutStringsProcessLayout";
	rename -uid "5C0E79A9-5D41-5A76-FCD9-129B95E9FDA0";
	setAttr ".re" -type "float2" 10 1 ;
	setAttr ".r" 43;
createNode fractal -n "TradeCompoundsGutStringsInclusion";
	rename -uid "DD8F5CC0-C04B-B151-AC16-CC989BD0DE60";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsGutStringsInclusionChart";
	rename -uid "52C2EF60-8549-8FB6-7615-63A07284B484";
	setAttr ".re" -type "float2" 24 3 ;
createNode ramp -n "TradeCompoundsGutStringsInclusionGauge";
	rename -uid "04BA10A1-5C4E-3EAC-030B-8DA1E55ECB43";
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
createNode ramp -n "TradeCompoundsGutStringsGrain";
	rename -uid "CA921F09-1043-C3BE-7A49-338FEF9B1965";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsGutStringsGrainLayout";
	rename -uid "25DADD7A-9941-70DB-A03C-BBA5C49C6362";
	setAttr ".re" -type "float2" 116 1 ;
	setAttr ".r" 46;
	setAttr ".n" -type "float2" 0.014 0.01022 ;
createNode ramp -n "TradeCompoundsGutStringsEdge";
	rename -uid "0FE6D03B-9E4E-74EC-92B2-A88518292E65";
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
createNode place2dTexture -n "TradeCompoundsGutStringsEdgeLayout";
	rename -uid "631C9240-EC4A-8AB7-0244-49BDB0D078A0";
	setAttr ".re" -type "float2" 231 1 ;
createNode plusMinusAverage -n "TradeCompoundsGutStringsDraw";
	rename -uid "E006B61F-884D-6917-A3B0-B6A3D01262F3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsGutStringsDraw0";
	rename -uid "3B48C204-A649-6520-76FD-2BBAA04F4E7F";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeCompoundsGutStringsDraw1";
	rename -uid "96214199-054F-4AC9-D7B6-58B7A7BB95AE";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeCompoundsGutStringsRoller";
	rename -uid "F5FDEC25-4A45-937A-F193-0C921305088B";
createNode plusMinusAverage -n "TradeCompoundsGutStringsRibbon";
	rename -uid "8238E3C9-5043-A780-E540-9F9EB739431A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGutStringsRibbon0";
	rename -uid "7BC85E54-0749-D851-16C5-8DBF0F743D1A";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeCompoundsGutStringsRibbon1";
	rename -uid "EF3E5056-E742-AEE5-7BB8-4DA26B5E2C98";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeCompoundsGutStringsRibbon2";
	rename -uid "F5BA2F7D-A746-66A4-3443-18A8CF591198";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeCompoundsGutStringsContact";
	rename -uid "DE056D5E-C749-BF14-74E7-BCA408587998";
createNode plusMinusAverage -n "TradeCompoundsGutStringsBearing";
	rename -uid "911537C1-4948-86C3-7D3E-5D9E8682975A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGutStringsBearing0";
	rename -uid "1ADAE4E4-4545-F41B-9EDA-76BBB214F56F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsGutStringsBearing1";
	rename -uid "EE20F5D2-0049-442C-7622-C5BE02A882D8";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsGutStringsBearing2";
	rename -uid "E194B5E7-4349-247A-07C0-3887D289F13B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsGutStringsBearing3";
	rename -uid "8846A0B7-3845-9C09-4B72-7DA6DD8C9A99";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsGutStringsProfile";
	rename -uid "C6EC707B-D44F-9EC0-99B1-51A2E948CC27";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGutStringsProfile0";
	rename -uid "D75E59CC-5846-ADC8-D842-5E87A9EFB4E4";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsGutStringsProfile1";
	rename -uid "A2B4B8FD-6F4C-D76D-0FC9-0B9AF1875EB1";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsGutStringsProfile2";
	rename -uid "55591196-754C-3EDF-82A0-319E5F24C1DD";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsGutStringsBodyColour";
	rename -uid "F80661E0-DA4D-8B88-207C-0082C955569D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGutStringsBodyColour0";
	rename -uid "AF2B42E8-434F-32B8-99E8-C5A1471248A1";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsGutStringsBodyColour1";
	rename -uid "A2B540ED-D644-A6F3-0CF6-B0A2E86BC6DE";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsGutStringsBodyColour2";
	rename -uid "99855481-C448-DCE0-8C0D-D380D9BF3AA6";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsGutStringsBodyColour3";
	rename -uid "F54CBACE-494F-BD5D-FD49-479B8B5A5268";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsGutStringsPigment";
	rename -uid "D8DC186D-0441-4CC2-856F-78B1E6DBED80";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.17788842 0.05780543 0.020288562 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.51491767 0.24228112 0.08021982 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.82278574 0.64447969 0.31854677 ;
createNode ramp -n "TradeCompoundsGutStringsScatter";
	rename -uid "19A29009-9B48-BD8A-B48A-8288952D122F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.442 0.442 0.442 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.41104001 0.41104001 0.41104001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.23301999 0.23301999 0.23301999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.184 0.184 0.184 ;
createNode aiStandardSurface -n "TradeCompoundsGutStrings";
	rename -uid "E565F0D5-4D40-F507-D58B-86B2E06EECFA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.48 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6.2 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.168 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5420000553131104;
	setAttr ".specular_anisotropy" 0.67400002479553223;
	setAttr ".transmission" 0.16899999976158142;
	setAttr ".transmission_depth" 0.168;
	setAttr ".subsurface" 0.10300000011920929;
	setAttr ".subsurface_scale" 0.03696;
	setAttr ".coat" 0.24500000476837158;
	setAttr ".coat_roughness" 0.15388000011444092;
	setAttr ".maker" -type "string" "{\"coat\": 0.245, \"composition\": \"Twisted collagen ribbon\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Sized and oiled\", \"heightCm\": 6.2, \"key\": \"CompoundsGutStrings\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Gut strings\", \"palette\": [\"754427\", \"be8750\", \"ead299\"], \"reliefCm\": 0.085, \"roughMax\": 0.442, \"roughMin\": 0.184, \"source\": \"Gut strings\", \"specularAnisotropy\": 0.674, \"specularIOR\": 1.542, \"structure\": \"Closely laid strands compressed together\", \"subsurface\": 0.103, \"thicknessCm\": 0.168, \"tools\": [\"wire8\", \"comb10@43\", \"cord24x3\", \"fold116@46~.014\", \"file231\"], \"transmission\": 0.169, \"widthCm\": 1.48}";
createNode bump2d -n "TradeCompoundsGutStringsStrike";
	rename -uid "F8F3C1BE-B64B-03ED-A8E2-7AB0D6CEEFA5";
	setAttr ".bd" 0.085000000894069672;
createNode shadingEngine -n "TradeCompoundsGutStringsSG";
	rename -uid "B62A9498-A943-C2CA-D198-1882DA1475C5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "D814FDFA-A849-5AE8-58DB-81B5DB00F7DC";
createNode polyCube -n "polyCube11";
	rename -uid "B90A72A4-784C-8A21-D733-0F85CF16B89F";
	setAttr ".w" 1.48;
	setAttr ".h" 0.168;
	setAttr ".d" 6.2;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsGutStringsReading";
	rename -uid "2225B9CB-0E4C-482C-2AF6-D4821C4782DC";
	setAttr ".i1" -type "float3" 0.58776414 0.27786738 1 ;
createNode fractal -n "TradeCompoundsNaturalRubberBody";
	rename -uid "AE4693FF-1442-FE78-44AC-218B1C6CE46C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsNaturalRubberBodyChart";
	rename -uid "3C3521AC-9A49-1A22-0C02-828265337242";
	setAttr ".re" -type "float2" 4 6 ;
createNode ramp -n "TradeCompoundsNaturalRubberBodyGauge";
	rename -uid "91F8FCE7-BD40-EF8F-6B79-FC880E105CE2";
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
createNode ramp -n "TradeCompoundsNaturalRubberProcess";
	rename -uid "FDCB3B74-EA4F-78B6-322A-28B2A127B29D";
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
createNode place2dTexture -n "TradeCompoundsNaturalRubberProcessLayout";
	rename -uid "34F3D1F4-6441-7704-0496-C597FAF977DB";
	setAttr ".re" -type "float2" 17 1 ;
	setAttr ".n" -type "float2" 0.054000001 0.039420001 ;
createNode fractal -n "TradeCompoundsNaturalRubberInclusion";
	rename -uid "371AC678-4E41-4560-D28B-95B20F6E235D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsNaturalRubberInclusionChart";
	rename -uid "71430A31-494F-74CF-7006-77BB4A40F587";
	setAttr ".re" -type "float2" 34 19 ;
createNode ramp -n "TradeCompoundsNaturalRubberInclusionGauge";
	rename -uid "0381F107-814F-9EC3-5A5B-548F555B935C";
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
createNode ramp -n "TradeCompoundsNaturalRubberGrain";
	rename -uid "F29FC1A0-FC42-B2CA-54BE-05AA39A673AC";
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
createNode place2dTexture -n "TradeCompoundsNaturalRubberGrainLayout";
	rename -uid "9F7B3982-CD4D-BA12-C95C-83B319D73C97";
	setAttr ".re" -type "float2" 145 1 ;
	setAttr ".n" -type "float2" 0.023 0.016790001 ;
createNode fractal -n "TradeCompoundsNaturalRubberEdge";
	rename -uid "90119CFD-3C49-5FA5-7AF4-89BF1C859B17";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsNaturalRubberEdgeChart";
	rename -uid "E7F5ED00-1346-D20A-984F-A19C65DF65D9";
	setAttr ".re" -type "float2" 231 165 ;
createNode ramp -n "TradeCompoundsNaturalRubberEdgeGauge";
	rename -uid "AC88B62E-074F-3C0C-D87F-D39632327AA2";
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
createNode plusMinusAverage -n "TradeCompoundsNaturalRubberDraw";
	rename -uid "52EAA942-6C44-6730-2EB1-149E52DAD4D2";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsNaturalRubberDraw0";
	rename -uid "F61698B4-3E43-3A73-9C5F-529D88E617A2";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeCompoundsNaturalRubberDraw1";
	rename -uid "0BACD7C0-2E4F-E2C1-DDBE-7F95E0BBC5E2";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeCompoundsNaturalRubberRoller";
	rename -uid "F69ECFC4-B447-C968-EEBD-AFA3CF8AF13C";
createNode plusMinusAverage -n "TradeCompoundsNaturalRubberRibbon";
	rename -uid "2ED28A8D-5742-3682-8928-15974686AA67";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsNaturalRubberRibbon0";
	rename -uid "FFCBE0F6-6E4D-FD9E-DC8A-1787A1D1F194";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeCompoundsNaturalRubberRibbon1";
	rename -uid "11EA3830-714A-84E5-11FC-87BD123F3D5B";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeCompoundsNaturalRubberRibbon2";
	rename -uid "8D7EE7F3-544E-F1D8-F2DE-C091D11C0ACA";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeCompoundsNaturalRubberContact";
	rename -uid "D3F76FCF-C542-2986-1925-1E928B980455";
createNode plusMinusAverage -n "TradeCompoundsNaturalRubberBearing";
	rename -uid "BD99DC02-9D4E-8D7D-647B-CCA762810784";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsNaturalRubberBearing0";
	rename -uid "7806634D-EA41-BB39-27B4-BDA358AA79AC";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsNaturalRubberBearing1";
	rename -uid "FAB9B674-194D-1922-4840-359B394B60F7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsNaturalRubberBearing2";
	rename -uid "8ED7AFB7-484B-E87F-0EBA-2FB94DC0CCB2";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsNaturalRubberBearing3";
	rename -uid "583B46F7-A44E-2728-63E1-DCBE46C7A314";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsNaturalRubberProfile";
	rename -uid "4F77B661-F847-B1E7-48C0-73AD7BAE12F5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsNaturalRubberProfile0";
	rename -uid "B16BCE17-2D44-A23D-E40A-869FF259C9BF";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsNaturalRubberProfile1";
	rename -uid "B4BFAA95-DD44-B882-B8A4-44828390B2A9";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsNaturalRubberProfile2";
	rename -uid "811260D6-3D45-FB83-6491-5790DDAB1C75";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsNaturalRubberBodyColour";
	rename -uid "2ACBEC37-2847-0A0A-16EC-C8952EA6A594";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsNaturalRubberBodyColour0";
	rename -uid "F013DB14-7B44-7FCB-C587-FBB5AAA5FE52";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsNaturalRubberBodyColour1";
	rename -uid "1F8D8F4C-3941-7E40-EAC1-0E987DFD7F04";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsNaturalRubberBodyColour2";
	rename -uid "53E4F910-4C4F-EED8-C374-A7BBEE64824F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsNaturalRubberBodyColour3";
	rename -uid "F8C7D10F-924A-4232-05C1-0FA828FAFB1D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsNaturalRubberPigment";
	rename -uid "381075E8-8346-88FE-AC0C-D39CA310ED1B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.11953843 0.059511237 0.015996294 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.3662526 0.18447499 0.056128491 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.67954248 0.40197778 0.14126329 ;
createNode ramp -n "TradeCompoundsNaturalRubberScatter";
	rename -uid "98E11157-BF40-7FB9-C011-1EAF60B5CA3F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.57484001 0.57484001 0.57484001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.37266999 0.37266999 0.37266999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.317 0.317 0.317 ;
createNode aiStandardSurface -n "TradeCompoundsNaturalRubber";
	rename -uid "1F67DE66-7543-AD7A-45C2-F9A6926ED00C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 17 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.43 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5140000581741333;
	setAttr ".specular_anisotropy" 0.23000000417232513;
	setAttr ".transmission" 0.10000000149011612;
	setAttr ".transmission_depth" 0.43;
	setAttr ".subsurface" 0.11599999666213989;
	setAttr ".subsurface_scale" 0.0946;
	setAttr ".coat" 0.079000003635883331;
	setAttr ".coat_roughness" 0.24390000104904175;
	setAttr ".maker" -type "string" "{\"coat\": 0.079, \"composition\": \"Coagulated latex sheet\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Unfilled satin rubber\", \"heightCm\": 17.0, \"key\": \"CompoundsNaturalRubber\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Natural rubber\", \"palette\": [\"614522\", \"a37743\", \"d7aa69\"], \"reliefCm\": 0.026, \"roughMax\": 0.61, \"roughMin\": 0.317, \"source\": \"Natural rubber\", \"specularAnisotropy\": 0.23, \"specularIOR\": 1.514, \"structure\": \"Calendered drag over irregular coagulum\", \"subsurface\": 0.116, \"thicknessCm\": 0.43, \"tools\": [\"rind4x6\", \"roll17~.054\", \"blow34x19\", \"file145~.023\", \"frost231x165\"], \"transmission\": 0.1, \"widthCm\": 12.0}";
createNode bump2d -n "TradeCompoundsNaturalRubberStrike";
	rename -uid "5E638016-D542-90F3-21FA-18BD7B9E7988";
	setAttr ".bd" 0.026000000536441803;
createNode shadingEngine -n "TradeCompoundsNaturalRubberSG";
	rename -uid "43D9D833-6D48-27E9-28E8-2C9007A5B09A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "E8373CD6-5645-A513-06C6-578011748A16";
createNode polyCube -n "polyCube12";
	rename -uid "D65103D5-7041-0195-3D83-3EAF6213FA75";
	setAttr ".w" 12;
	setAttr ".h" 0.43;
	setAttr ".d" 17;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsNaturalRubberReading";
	rename -uid "5881E52F-DB44-4436-B607-B781A7574EE7";
	setAttr ".i1" -type "float3" 0.55121046 0.47138962 1 ;
createNode ramp -n "TradeCompoundsEboniteBody";
	rename -uid "BB3F9DD7-B647-4D37-F6B7-81B35D64042D";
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
createNode place2dTexture -n "TradeCompoundsEboniteBodyLayout";
	rename -uid "6F4C8972-D34A-373B-0026-15B0BE24E66D";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "TradeCompoundsEboniteProcess";
	rename -uid "D54A7253-2A4A-9EE8-6FCA-1790D77F75C2";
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
createNode place2dTexture -n "TradeCompoundsEboniteProcessLayout";
	rename -uid "7934FEA2-1045-7733-C5EA-0FBDB6324794";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsEboniteInclusion";
	rename -uid "C3629204-1A43-F935-6302-BEAB0D68CD09";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsEboniteInclusionChart";
	rename -uid "6C325030-B245-B9E4-DEC0-6C97D818EAC2";
	setAttr ".re" -type "float2" 16 30 ;
createNode ramp -n "TradeCompoundsEboniteInclusionGauge";
	rename -uid "E4229F51-F940-242A-872E-8482F865EA5C";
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
createNode ramp -n "TradeCompoundsEboniteGrain";
	rename -uid "CA0B6354-1541-82A0-80B7-DD802B6D75B6";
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
createNode place2dTexture -n "TradeCompoundsEboniteGrainLayout";
	rename -uid "7D503148-2948-CE1D-34E8-0F984E39BD44";
	setAttr ".re" -type "float2" 129 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsEboniteEdge";
	rename -uid "E0C1128F-484F-2E8A-FC1D-CDA3460E8565";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsEboniteEdgeChart";
	rename -uid "9391D321-9444-8888-0298-0497F3E67022";
	setAttr ".re" -type "float2" 234 234 ;
createNode ramp -n "TradeCompoundsEboniteEdgeGauge";
	rename -uid "72B52BBA-7D42-0B80-2F74-06AFD918D07A";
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
createNode ramp -n "TradeCompoundsEbonitePolisher";
	rename -uid "97277025-2745-0292-2C26-AF9231A834F7";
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
createNode plusMinusAverage -n "TradeCompoundsEboniteFacet";
	rename -uid "D619589D-404A-A988-B863-73ADE9AE02D8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsEboniteFacet0";
	rename -uid "F900C12C-054F-CF60-24C4-6CB9F3E83A4E";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeCompoundsEboniteFacet1";
	rename -uid "51B9525F-A242-6CFA-F017-29ACA586B950";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsEboniteFacet2";
	rename -uid "87F0D9D9-FA4D-2EA3-CF1E-3C9F23C0FEEE";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeCompoundsEboniteGleam";
	rename -uid "FC09DBD5-6440-33D5-4FEF-98984FB3F21B";
createNode blendColors -n "TradeCompoundsEboniteContact";
	rename -uid "DD0CB814-604B-0F4A-3A77-25A12F2DDB9A";
createNode plusMinusAverage -n "TradeCompoundsEboniteBearing";
	rename -uid "D50E1FAA-8F40-B0EC-CA52-03B941AD522A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsEboniteBearing0";
	rename -uid "43F761BD-3049-5BE0-7449-A3B47CD49E60";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsEboniteBearing1";
	rename -uid "B15388ED-7B42-D272-7BB3-E08FB662ACC4";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsEboniteBearing2";
	rename -uid "DB867F1D-894E-1969-6479-BCA89EF8A55D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsEboniteBearing3";
	rename -uid "0F239785-7B48-B54C-8D95-75884BD90DDC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsEboniteProfile";
	rename -uid "4BF45421-9B48-BE2B-A690-458487C0B96B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsEboniteProfile0";
	rename -uid "95DE8D3B-2841-EB01-72BB-D892878AE50A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsEboniteProfile1";
	rename -uid "175E2E74-0040-34B0-F311-3B89D40E0FF7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsEboniteProfile2";
	rename -uid "9D4FA3F4-0548-9C2A-CAFD-1CA7F7E3FD58";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsEboniteBodyColour";
	rename -uid "A3EE7F04-0345-1E6B-DDAE-88B3550A1C81";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsEboniteBodyColour0";
	rename -uid "BCFEC645-AF4C-514F-3BC2-A4935DECD8E9";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsEboniteBodyColour1";
	rename -uid "E14E7B26-614A-FD7A-EDE3-A697F58F3B12";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsEboniteBodyColour2";
	rename -uid "B01C47FD-1140-4C6E-1CFE-038A40CAC0AF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsEboniteBodyColour3";
	rename -uid "3F1C698B-1E47-6A21-DA5A-2EB5CDE07B74";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsEbonitePigment";
	rename -uid "94845928-3F4F-92BE-2520-2E857177748D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0030352699 0.0033465358 0.004024717 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.01850022 0.014443844 0.010960094 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.066625938 0.051269457 0.025186859 ;
createNode ramp -n "TradeCompoundsEboniteScatter";
	rename -uid "53E5E065-CC45-F3BC-CAF9-869738875EB3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.40799999 0.40799999 0.40799999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.37452 0.37452 0.37452 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18200999 0.18200999 0.18200999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.12899999 0.12899999 0.12899999 ;
createNode aiStandardSurface -n "TradeCompoundsEbonite";
	rename -uid "8BF89ED1-444D-95B6-C37E-EBA5E9787F6C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.51 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5740000009536743;
	setAttr ".specular_anisotropy" 0.31799998879432678;
	setAttr ".transmission_depth" 0.51;
	setAttr ".coat" 0.26399999856948853;
	setAttr ".coat_roughness" 0.12161999940872192;
	setAttr ".maker" -type "string" "{\"coat\": 0.264, \"composition\": \"Hard vulcanised rubber\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Buffed hard rubber\", \"heightCm\": 11.0, \"key\": \"CompoundsEbonite\", \"metalness\": 0.0, \"method\": \"cut\", \"name\": \"Ebonite\", \"palette\": [\"0a0b0d\", \"25201b\", \"49402c\"], \"reliefCm\": 0.043, \"roughMax\": 0.408, \"roughMin\": 0.129, \"source\": \"Ebonite\", \"specularAnisotropy\": 0.318, \"specularIOR\": 1.574, \"structure\": \"Pressed black stock with machined shoulders\", \"subsurface\": 0.0, \"thicknessCm\": 0.51, \"tools\": [\"slot4\", \"roll9@90\", \"pore16x30\", \"tooth129@90\", \"dust234\"], \"transmission\": 0.0, \"widthCm\": 5.4}";
createNode bump2d -n "TradeCompoundsEboniteStrike";
	rename -uid "F21ABA26-6E42-D0D4-A89A-9E873D3AC671";
	setAttr ".bd" 0.043000001460313797;
createNode shadingEngine -n "TradeCompoundsEboniteSG";
	rename -uid "31739C5A-D140-58AF-0E8B-25A59B191E43";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "526E89FB-354A-CEEB-9106-D99D4A158634";
createNode polyCube -n "polyCube13";
	rename -uid "71DCF0BE-8E45-185F-4489-028F601AE0EB";
	setAttr ".w" 5.4;
	setAttr ".h" 0.51;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsEboniteReading";
	rename -uid "D27C57C8-C546-7F63-58FB-56AAEF193917";
	setAttr ".i1" -type "float3" 0.50035405 0.2931526 1 ;
createNode ramp -n "TradeCompoundsGuttaPerchaBody";
	rename -uid "0F341B07-5E4E-7F0C-713C-12B0E547D173";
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
createNode place2dTexture -n "TradeCompoundsGuttaPerchaBodyLayout";
	rename -uid "961008F1-A646-28B9-4293-B4A2801CB508";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "TradeCompoundsGuttaPerchaProcess";
	rename -uid "20CDD895-AF41-2211-9F77-69AFE480890C";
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
createNode place2dTexture -n "TradeCompoundsGuttaPerchaProcessLayout";
	rename -uid "70BF84F1-104A-B867-95A0-BE9397F0D10B";
	setAttr ".re" -type "float2" 6 6 ;
createNode ramp -n "TradeCompoundsGuttaPerchaInclusion";
	rename -uid "F1D7EAC7-0943-AEAD-B0FA-938826E6152E";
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
createNode place2dTexture -n "TradeCompoundsGuttaPerchaInclusionLayout";
	rename -uid "D3AB8166-5B49-02E6-4762-1B9755329E5F";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".r" 29.000000000000004;
createNode ramp -n "TradeCompoundsGuttaPerchaGrain";
	rename -uid "D7D5E862-7147-278A-A7C5-38A808564050";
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
createNode place2dTexture -n "TradeCompoundsGuttaPerchaGrainLayout";
	rename -uid "9ABF4847-384B-DD3D-35E3-0480D2E3020B";
	setAttr ".re" -type "float2" 114 112 ;
createNode fractal -n "TradeCompoundsGuttaPerchaEdge";
	rename -uid "03E3CB43-4B4F-62F4-FD2D-EFB9C17B7D15";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsGuttaPerchaEdgeChart";
	rename -uid "D9A4E9D8-7646-FBBA-20F8-F1B41CBDD9A0";
	setAttr ".re" -type "float2" 271 271 ;
createNode ramp -n "TradeCompoundsGuttaPerchaEdgeGauge";
	rename -uid "B47BF237-FA45-147E-958B-6F8C7A346ED2";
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
createNode ramp -n "TradeCompoundsGuttaPerchaPress";
	rename -uid "39572946-9D41-EF52-0798-278BCB2F64BA";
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
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaImpression";
	rename -uid "CA0018AD-6948-6847-39A3-529B5CF7D2FD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaImpression0";
	rename -uid "FAAFC4A1-2240-72A5-16CB-0289BEBCC7E9";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeCompoundsGuttaPerchaImpression1";
	rename -uid "BC37C8EB-F24C-DD4A-2A42-7890C3242FED";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeCompoundsGuttaPerchaImpression2";
	rename -uid "ADEF9F74-7C42-3CBF-BA71-E299CCEA6D5F";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeCompoundsGuttaPerchaVent";
	rename -uid "8FF00CF5-9D41-74CD-E524-EF816C9CBA62";
createNode blendColors -n "TradeCompoundsGuttaPerchaContact";
	rename -uid "BEAB7F2F-B246-E309-CE26-07B2A00D1FBF";
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaBearing";
	rename -uid "943F18CA-414C-02FB-D292-B186603F2D19";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaBearing0";
	rename -uid "5DCB8E01-CA4A-080F-D5A2-158E6BC322C2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsGuttaPerchaBearing1";
	rename -uid "8E9BDA4C-7847-BF1E-E144-37A24142FF13";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsGuttaPerchaBearing2";
	rename -uid "62FEF9C0-6247-719E-027E-D4BE9E3D8C05";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsGuttaPerchaBearing3";
	rename -uid "6287A657-E343-39C3-3FDB-DAA40B492767";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaProfile";
	rename -uid "AE00B888-4448-031F-49D3-769716702535";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaProfile0";
	rename -uid "73F204B3-9641-AB04-B39C-0FB5AD18027F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsGuttaPerchaProfile1";
	rename -uid "AEC709A7-0941-A22F-BBF3-BC972388057D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsGuttaPerchaProfile2";
	rename -uid "C48A0DFB-6147-1B14-B8AD-459C60EC7F99";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaBodyColour";
	rename -uid "82750B0F-C14D-922F-5254-3FA78632554D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaBodyColour0";
	rename -uid "C3E0B253-A64E-596E-05B0-A78F1A75949A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsGuttaPerchaBodyColour1";
	rename -uid "89E769DA-DC40-9AB9-4E02-48994C014663";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsGuttaPerchaBodyColour2";
	rename -uid "43AA5F0B-5E42-62A8-B299-FA8D6BE2E07F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsGuttaPerchaBodyColour3";
	rename -uid "3D3418EA-5F4A-730F-2703-2AACC6C7BEA8";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsGuttaPerchaPigment";
	rename -uid "85CBC481-A143-FF0F-A3CE-C7A3C739A47D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.043735031 0.012286488 0.0065120906 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.14995979 0.040915199 0.014443844 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.30054379 0.086500458 0.031896032 ;
createNode ramp -n "TradeCompoundsGuttaPerchaScatter";
	rename -uid "59C07CE4-7346-A0F8-5925-8FA19E7B8E5F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.47299999 0.47299999 0.47299999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.44227999 0.44227999 0.44227999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.26563999 0.26563999 0.26563999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.21699999 0.21699999 0.21699999 ;
createNode aiStandardSurface -n "TradeCompoundsGuttaPercha";
	rename -uid "34F69761-304F-4FAC-B4EA-5288906EE20E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.64 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5190000534057617;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".transmission" 0.017000000923871994;
	setAttr ".transmission_depth" 0.64;
	setAttr ".subsurface" 0.10499999672174454;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.19200000166893005;
	setAttr ".coat_roughness" 0.17472000420093536;
	setAttr ".maker" -type "string" "{\"coat\": 0.192, \"composition\": \"Brown thermoplastic latex\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Warm die impression\", \"heightCm\": 7.0, \"key\": \"CompoundsGuttaPercha\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Gutta-percha\", \"palette\": [\"3b1d13\", \"6c3920\", \"955332\"], \"reliefCm\": 0.112, \"roughMax\": 0.473, \"roughMin\": 0.217, \"source\": \"Gutta-percha\", \"specularAnisotropy\": 0.29, \"specularIOR\": 1.519, \"structure\": \"Pressed lid with engine-turned ornament\", \"subsurface\": 0.105, \"thicknessCm\": 0.64, \"tools\": [\"eye2\", \"ring6x6\", \"curl12@29\", \"eye114x112\", \"frost271\"], \"transmission\": 0.017, \"widthCm\": 7.0}";
createNode bump2d -n "TradeCompoundsGuttaPerchaStrike";
	rename -uid "8FC92282-E140-8CB8-DCC9-A78F4FC03CDF";
	setAttr ".bd" 0.1120000034570694;
createNode shadingEngine -n "TradeCompoundsGuttaPerchaSG";
	rename -uid "5FEB4417-E649-3FE0-9E50-BB901C29CBD1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "4DF50864-9C49-4202-D117-C5B0A1C062CD";
createNode polyCube -n "polyCube14";
	rename -uid "F5988285-BB49-B5CD-B031-4A93C73B64FF";
	setAttr ".w" 7;
	setAttr ".h" 0.64;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsGuttaPerchaReading";
	rename -uid "80301AF8-2240-075E-1DB3-5CAD217C1EDF";
	setAttr ".i1" -type "float3" 0.52217102 0.34935194 1 ;
createNode fractal -n "TradeCompoundsParkesineBody";
	rename -uid "5A01B18C-0743-4A5D-DD77-8CA99113CC98";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsParkesineBodyChart";
	rename -uid "B2082964-AF4D-D27D-5589-C998E36ACD09";
	setAttr ".re" -type "float2" 4 3 ;
createNode ramp -n "TradeCompoundsParkesineBodyGauge";
	rename -uid "89678B41-CC40-613E-E6C7-5FA15F4AA166";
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
createNode fractal -n "TradeCompoundsParkesineProcess";
	rename -uid "DD3F74CE-D84E-A923-9ED8-2C9F0EE5C531";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsParkesineProcessChart";
	rename -uid "68CC5EC8-7B4A-829D-83FF-F6857442BCB5";
	setAttr ".re" -type "float2" 11 5 ;
createNode ramp -n "TradeCompoundsParkesineProcessGauge";
	rename -uid "16C80E1C-A84D-5353-7A78-F6A18F1EC539";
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
createNode ramp -n "TradeCompoundsParkesineInclusion";
	rename -uid "36B86956-4646-9F8A-6E21-9B8C059036A5";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsParkesineInclusionLayout";
	rename -uid "410F0D53-ED46-C329-77D8-EE9A5A52B917";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 57.000000000000007;
	setAttr ".n" -type "float2" 0.068999998 0.05037 ;
createNode fractal -n "TradeCompoundsParkesineGrain";
	rename -uid "0F97FA55-C549-FEAF-4306-F4A3B93A1DBE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsParkesineGrainChart";
	rename -uid "536A0863-664A-806D-7820-53B23EB3BAC1";
	setAttr ".re" -type "float2" 137 19 ;
createNode ramp -n "TradeCompoundsParkesineGrainGauge";
	rename -uid "FBD606B2-5841-348D-5D3C-6581097A1DDE";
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
createNode fractal -n "TradeCompoundsParkesineEdge";
	rename -uid "BBB88A94-2B4E-D974-09D0-4CB878174673";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsParkesineEdgeChart";
	rename -uid "0C3A5D36-ED4D-3F64-35E3-DCBB294C91AB";
	setAttr ".re" -type "float2" 229 117 ;
createNode ramp -n "TradeCompoundsParkesineEdgeGauge";
	rename -uid "4B511F99-0840-4F3F-EA87-8C80AD423B89";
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
createNode ramp -n "TradeCompoundsParkesineContour";
	rename -uid "46D6471E-2D47-E5BC-D911-2A988D7CECF2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsParkesinePlies";
	rename -uid "8E9E8FCF-C845-D14C-40B2-6B9A3056F859";
createNode plusMinusAverage -n "TradeCompoundsParkesineStack";
	rename -uid "D71062BC-E644-5919-EF94-5A8B4B899933";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsParkesineStack0";
	rename -uid "CE0ABA24-4A40-74F8-F9BA-62B907DE8037";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsParkesineStack1";
	rename -uid "A6A46E09-1645-E968-4713-479CFF731A37";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsParkesineStack2";
	rename -uid "71C43396-7C42-3F07-D242-E1A8ABB3CA34";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsParkesineContact";
	rename -uid "35C76ACD-0842-9C77-FAAC-A19D31E3117B";
createNode plusMinusAverage -n "TradeCompoundsParkesineBearing";
	rename -uid "5C1B58BB-2641-A8EE-7904-4BA7E0AE88B6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsParkesineBearing0";
	rename -uid "6335F674-3941-5AEC-C765-659F5EF8F410";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsParkesineBearing1";
	rename -uid "212C29E6-0E4E-37E5-2E74-C19940D9D5D2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsParkesineBearing2";
	rename -uid "D6CADACA-F243-C7E3-080C-AEB4F42528EE";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsParkesineBearing3";
	rename -uid "E2408D18-6842-CB05-40AB-9DA647A92B24";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsParkesineProfile";
	rename -uid "1FEEB045-974A-9188-C8F3-3A868D4841D0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsParkesineProfile0";
	rename -uid "DDC2CD41-474A-8926-65B2-CC95EB82EC32";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsParkesineProfile1";
	rename -uid "89E1B89A-E241-F29F-CAB9-428455707959";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsParkesineProfile2";
	rename -uid "C01C668F-304C-F401-7844-B0AEA5715017";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsParkesineBodyColour";
	rename -uid "1994C8F4-684E-0BAD-1BBF-3CAC5D738A25";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsParkesineBodyColour0";
	rename -uid "4766E95D-6547-C4DD-9D99-4492C639B84F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsParkesineBodyColour1";
	rename -uid "9758F740-D641-E240-4FAA-F2B6C3D25135";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsParkesineBodyColour2";
	rename -uid "89AEA700-F04E-4358-1212-71BF83FECBC7";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsParkesineBodyColour3";
	rename -uid "EC9DAF15-AD41-E08E-1F12-CDBC37B42F3A";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsParkesinePigment";
	rename -uid "4D8A1401-914A-DD46-D9A3-57910A6C5C14";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.030713445 0.066625938 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.051269457 0.18447499 0.12743768 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.19120169 0.059511237 ;
createNode ramp -n "TradeCompoundsParkesineScatter";
	rename -uid "E44BB5AA-AE45-A3A7-EDC3-A9B395537004";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43700001 0.43700001 0.43700001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.40424001 0.40424001 0.40424001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.21586999 0.21586999 0.21586999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.164 0.164 0.164 ;
createNode aiStandardSurface -n "TradeCompoundsParkesine";
	rename -uid "5D4CA8D9-4342-0E90-4496-95936F4D51AC";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.26 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5039999485015869;
	setAttr ".specular_anisotropy" 0.17299999296665192;
	setAttr ".transmission" 0.11599999666213989;
	setAttr ".transmission_depth" 0.26;
	setAttr ".subsurface" 0.11400000005960464;
	setAttr ".subsurface_scale" 0.0572;
	setAttr ".coat" 0.18299999833106995;
	setAttr ".coat_roughness" 0.1431799978017807;
	setAttr ".maker" -type "string" "{\"coat\": 0.183, \"composition\": \"Early cellulose nitrate with marbled pigment\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Pressed and hand finished\", \"heightCm\": 16.0, \"key\": \"CompoundsParkesine\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Parkesine\", \"palette\": [\"233149\", \"407764\", \"c37945\"], \"reliefCm\": 0.013, \"roughMax\": 0.437, \"roughMin\": 0.164, \"source\": \"Parkesine\", \"specularAnisotropy\": 0.173, \"specularIOR\": 1.504, \"structure\": \"Layered mottled blue green and orange sheet\", \"subsurface\": 0.114, \"thicknessCm\": 0.26, \"tools\": [\"fleck4x3\", \"scale11x5\", \"fold8@57~.069\", \"cord137x19\", \"crazing229x117\"], \"transmission\": 0.116, \"widthCm\": 10.0}";
createNode bump2d -n "TradeCompoundsParkesineStrike";
	rename -uid "2051B8CF-124B-210A-7CCE-5F900E520A35";
	setAttr ".bd" 0.013000000268220901;
createNode shadingEngine -n "TradeCompoundsParkesineSG";
	rename -uid "AA5F3851-434A-F652-08F1-AEBE9204E646";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "7998646B-2F4B-0FB6-22F9-F98587C981FA";
createNode polyCube -n "polyCube15";
	rename -uid "C49FE3B8-4F4E-B196-D1B0-2E836AE20FB4";
	setAttr ".w" 10;
	setAttr ".h" 0.26;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsParkesineReading";
	rename -uid "8682F5F0-B14D-E582-4B04-4A8818A8D1FD";
	setAttr ".i1" -type "float3" 0.45601144 0.32818329 1 ;
createNode ramp -n "TradeCompoundsCelluloidBody";
	rename -uid "B2EAAB1A-6848-1546-D40D-268D3D128BC3";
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
createNode place2dTexture -n "TradeCompoundsCelluloidBodyLayout";
	rename -uid "692384EB-B141-EA7B-FEE1-3C869FFAD248";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".n" -type "float2" 0.0080000004 0.0058400002 ;
createNode ramp -n "TradeCompoundsCelluloidProcess";
	rename -uid "035CED0A-B946-D564-8F4A-74B5A43F5630";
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
createNode place2dTexture -n "TradeCompoundsCelluloidProcessLayout";
	rename -uid "013C2C20-3A4F-AEEB-699D-9B9FDBD27B3B";
	setAttr ".re" -type "float2" 17 1 ;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeCompoundsCelluloidInclusion";
	rename -uid "D916A787-D748-20DC-C70A-1BACFF5B22C1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsCelluloidInclusionChart";
	rename -uid "50AC11C6-724A-401F-B489-23BF67E8E846";
	setAttr ".re" -type "float2" 32 5 ;
createNode ramp -n "TradeCompoundsCelluloidInclusionGauge";
	rename -uid "CC96CE47-F141-A640-A451-6F853834EC37";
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
createNode ramp -n "TradeCompoundsCelluloidGrain";
	rename -uid "8EBB4CB4-6448-35D6-092C-B1BCBF690905";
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
createNode place2dTexture -n "TradeCompoundsCelluloidGrainLayout";
	rename -uid "F9147DD9-2245-C5FC-A9AC-71B22C608B9F";
	setAttr ".re" -type "float2" 149 1 ;
	setAttr ".n" -type "float2" 0.003 0.0021899999 ;
createNode ramp -n "TradeCompoundsCelluloidEdge";
	rename -uid "9A5C4FE8-BB41-1A79-9A62-5F87D8119679";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsCelluloidEdgeLayout";
	rename -uid "6DE18B3E-8F4B-64CD-A016-E3B4EF57C3BE";
	setAttr ".re" -type "float2" 211 1 ;
	setAttr ".r" 6.0000000000000009;
createNode ramp -n "TradeCompoundsCelluloidContour";
	rename -uid "7B5E0EB9-E744-F71C-94A8-9B8BFC745C8C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsCelluloidPlies";
	rename -uid "84D52680-F240-6241-3D65-B6A6D1EF3723";
createNode plusMinusAverage -n "TradeCompoundsCelluloidStack";
	rename -uid "32556C22-3C4D-B2C1-7039-AB9030DF8B7B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCelluloidStack0";
	rename -uid "A9D6D1B6-3C47-BB0A-4882-D4AB5A3234D5";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsCelluloidStack1";
	rename -uid "69D26CF2-6E40-6224-0AF7-51806A06C551";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsCelluloidStack2";
	rename -uid "42B03955-6642-6F02-011F-EA8AE1440A06";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsCelluloidContact";
	rename -uid "163D05B9-3142-AA28-39D1-68AA441E54BB";
createNode plusMinusAverage -n "TradeCompoundsCelluloidBearing";
	rename -uid "CCC14FA6-7048-4A8D-E8A0-91AC092F2377";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCelluloidBearing0";
	rename -uid "7057FB9C-A14A-C4AE-28F9-10AE759C3EE1";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsCelluloidBearing1";
	rename -uid "A0EEF7F4-4640-CFC2-CC91-C88DF075EE66";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsCelluloidBearing2";
	rename -uid "56D387AC-E145-B2D7-1889-70A0BBD2FEAE";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsCelluloidBearing3";
	rename -uid "A29BBFFE-9E41-C45E-C1C1-408C9A4B283E";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsCelluloidProfile";
	rename -uid "1CD7CCD2-1241-7A25-4A5B-C58830BCDCB7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCelluloidProfile0";
	rename -uid "26CA04AC-5446-EF6B-A44C-9F9785FA16D8";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsCelluloidProfile1";
	rename -uid "ACF24ACA-614F-3F92-368F-D8B12C04C380";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsCelluloidProfile2";
	rename -uid "4D6BEE68-0843-1CFF-16CC-5FB07F69F650";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsCelluloidBodyColour";
	rename -uid "9E05078D-8A4C-616E-2083-2290AB06229E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCelluloidBodyColour0";
	rename -uid "6A57FD8D-B741-CDB1-D90C-539783F9F08C";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsCelluloidBodyColour1";
	rename -uid "19069160-084D-ED8F-E5CA-D6AC7437E456";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsCelluloidBodyColour2";
	rename -uid "C0C1B65B-6E48-381C-2E08-9AB00D1F2C81";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsCelluloidBodyColour3";
	rename -uid "4B5DAA59-DE4E-0620-3FBF-00B96FA959E6";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsCelluloidPigment";
	rename -uid "308F50D5-CC40-EDBA-B553-9B87BDC47255";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.48514995 0.31398872 0.13286832 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.73791039 0.57112485 0.29177064 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.88792312 0.76815116 0.57758045 ;
createNode ramp -n "TradeCompoundsCelluloidScatter";
	rename -uid "112B11EE-594D-AAD3-C2C2-AE8A8D5181E4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.33276001 0.33276001 0.33276001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17613 0.17613 0.17613 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.133 0.133 0.133 ;
createNode aiStandardSurface -n "TradeCompoundsCelluloid";
	rename -uid "E4DF2511-3E47-827D-D26D-69837821A5B1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.66 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5060000419616699;
	setAttr ".specular_anisotropy" 0.38400000333786011;
	setAttr ".transmission" 0.13699999451637268;
	setAttr ".transmission_depth" 0.66;
	setAttr ".subsurface" 0.25299999117851257;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.27000001072883606;
	setAttr ".coat_roughness" 0.1168999969959259;
	setAttr ".maker" -type "string" "{\"coat\": 0.27, \"composition\": \"Camphor plasticised cellulose nitrate\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Ivory imitation machine polish\", \"heightCm\": 16.0, \"key\": \"CompoundsCelluloid\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Celluloid\", \"palette\": [\"b99866\", \"dfc793\", \"f2e3c8\"], \"reliefCm\": 0.016, \"roughMax\": 0.36, \"roughMin\": 0.133, \"source\": \"Celluloid\", \"specularAnisotropy\": 0.384, \"specularIOR\": 1.506, \"structure\": \"Alternating pale sheets cut across the grain\", \"subsurface\": 0.253, \"thicknessCm\": 0.66, \"tools\": [\"step6~.008\", \"curl17~.016\", \"cord32x5\", \"file149~.003\", \"fold211@6\"], \"transmission\": 0.137, \"widthCm\": 7.8}";
createNode bump2d -n "TradeCompoundsCelluloidStrike";
	rename -uid "6BC5CE76-D145-F883-6070-B790C970AC25";
	setAttr ".bd" 0.016000000759959221;
createNode shadingEngine -n "TradeCompoundsCelluloidSG";
	rename -uid "43C30247-B445-1802-7287-9F8E821956E4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "D059114C-B44F-2347-FEFF-D1B600873B17";
createNode polyCube -n "polyCube16";
	rename -uid "DA3A7121-D94D-4E59-1FC6-9585C030DD60";
	setAttr ".w" 7.8;
	setAttr ".h" 0.66;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsCelluloidReading";
	rename -uid "AAF3DBE1-7A4B-3113-C2F1-1BA658DB3474";
	setAttr ".i1" -type "float3" 0.41595966 0.27685198 1 ;
createNode ramp -n "TradeCompoundsShellacMouldingBody";
	rename -uid "217ADE40-5543-B51D-5330-BE9559900D77";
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
createNode place2dTexture -n "TradeCompoundsShellacMouldingBodyLayout";
	rename -uid "64FCCB06-0A43-D4DE-96D8-D99973C8CDB9";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradeCompoundsShellacMouldingProcess";
	rename -uid "303A00A5-DB41-4407-79DE-34835FA091C8";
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
createNode place2dTexture -n "TradeCompoundsShellacMouldingProcessLayout";
	rename -uid "F6941F44-AD42-9415-F4D9-3ABD6126E3C0";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsShellacMouldingInclusion";
	rename -uid "E5B4B79D-C143-0FBC-9411-3C85A57C28B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsShellacMouldingInclusionChart";
	rename -uid "08712E55-2F40-3F9A-028E-39B4A0D3C18F";
	setAttr ".re" -type "float2" 24 17 ;
createNode ramp -n "TradeCompoundsShellacMouldingInclusionGauge";
	rename -uid "16095481-934C-44B1-CB2F-3487F0ADC828";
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
createNode fractal -n "TradeCompoundsShellacMouldingGrain";
	rename -uid "5EEE68FD-1342-64E4-8714-8697BB47E8F7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsShellacMouldingGrainChart";
	rename -uid "779B51CD-A64C-D037-BB34-21BEC5B9BAD3";
	setAttr ".re" -type "float2" 88 124 ;
createNode ramp -n "TradeCompoundsShellacMouldingGrainGauge";
	rename -uid "559724AF-884E-2DCA-E8E8-7CBC72539D51";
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
createNode fractal -n "TradeCompoundsShellacMouldingEdge";
	rename -uid "F1E78218-A94D-F608-A75B-1CAFCFAAEA13";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsShellacMouldingEdgeChart";
	rename -uid "885272E8-6A45-A296-455C-F392CF85261A";
	setAttr ".re" -type "float2" 268 268 ;
createNode ramp -n "TradeCompoundsShellacMouldingEdgeGauge";
	rename -uid "8C478575-E046-7889-84D0-9198F3BCF9A9";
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
createNode ramp -n "TradeCompoundsShellacMouldingPress";
	rename -uid "986C71CD-374F-C762-98C9-C29265DEAE8A";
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
createNode plusMinusAverage -n "TradeCompoundsShellacMouldingImpression";
	rename -uid "7D06A59B-EC40-09E4-1831-88A72109632F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsShellacMouldingImpression0";
	rename -uid "AFD77391-B941-B553-AABA-519F0D9F9493";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeCompoundsShellacMouldingImpression1";
	rename -uid "D773547D-6A40-31CC-983F-F087D98AD39E";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeCompoundsShellacMouldingImpression2";
	rename -uid "5BED5A0F-A041-E608-F3E9-F884085DBE10";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeCompoundsShellacMouldingVent";
	rename -uid "ADE6A282-B04B-0083-533F-49AE7FEBB79F";
createNode blendColors -n "TradeCompoundsShellacMouldingContact";
	rename -uid "E725B660-564E-F62A-BEC8-2597901AED13";
createNode plusMinusAverage -n "TradeCompoundsShellacMouldingBearing";
	rename -uid "483342DE-5049-1F01-2B95-D087D2590F14";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsShellacMouldingBearing0";
	rename -uid "AF143A67-3D4C-A0A0-33C0-C68426F265D2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsShellacMouldingBearing1";
	rename -uid "10C45997-854F-94A9-FA22-E9809A8510DB";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsShellacMouldingBearing2";
	rename -uid "6FE695F4-5B49-2414-2507-DDA6FB895086";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsShellacMouldingBearing3";
	rename -uid "6395C671-DD43-9179-E962-799E80CFA9E7";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsShellacMouldingProfile";
	rename -uid "61AB23B8-1949-602A-C7E2-B28ED1DD4A99";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsShellacMouldingProfile0";
	rename -uid "CBED2D24-B142-27A2-66DD-54B9A4165EF5";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsShellacMouldingProfile1";
	rename -uid "B8CB4FCE-124E-92AC-04BC-9FAF4B0FF4AE";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsShellacMouldingProfile2";
	rename -uid "4CF1B23A-F249-F29E-FC3C-6EB000FE07EF";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsShellacMouldingBodyColour";
	rename -uid "8286B8EE-7C40-B7CC-BEE9-42B12685C1B3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsShellacMouldingBodyColour0";
	rename -uid "C21F49A1-3C4B-90F4-6C5C-47A12777C763";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsShellacMouldingBodyColour1";
	rename -uid "DDDF3622-CB4A-C2F5-F9E4-458E196D271F";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsShellacMouldingBodyColour2";
	rename -uid "416EE233-FF45-6CE7-82C9-17AC04EB7D0B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsShellacMouldingBodyColour3";
	rename -uid "D6E85B20-694A-2E7C-E474-EEB3858C5708";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsShellacMouldingPigment";
	rename -uid "B356E3F9-9B47-BAB3-CE34-7089991DAAD1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.031896032 0.012286488 0.0069954102 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.040915199 0.017641954 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.25015828 0.095307469 0.042311411 ;
createNode ramp -n "TradeCompoundsShellacMouldingScatter";
	rename -uid "810495C6-8846-5F8C-F0A7-EFA7017F1D26";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.45199999 0.45199999 0.45199999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.41431999 0.41431999 0.41431999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19766 0.19766 0.19766 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.138 0.138 0.138 ;
createNode aiStandardSurface -n "TradeCompoundsShellacMoulding";
	rename -uid "1DFD22DB-834D-EF3F-7ED4-D5A179A6B32C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.47 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.531000018119812;
	setAttr ".specular_anisotropy" 0.15099999308586121;
	setAttr ".transmission_depth" 0.47;
	setAttr ".subsurface" 0.05000000074505806;
	setAttr ".subsurface_scale" 0.10339999999999999;
	setAttr ".coat" 0.33500000834465027;
	setAttr ".coat_roughness" 0.13228000700473785;
	setAttr ".maker" -type "string" "{\"coat\": 0.335, \"composition\": \"Filled shellac compound\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Gloss mould face with dusty recesses\", \"heightCm\": 11.0, \"key\": \"CompoundsShellacMoulding\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Shellac moulding\", \"palette\": [\"321d14\", \"623924\", \"89573a\"], \"reliefCm\": 0.245, \"roughMax\": 0.452, \"roughMin\": 0.138, \"source\": \"Shellac moulding\", \"specularAnisotropy\": 0.151, \"specularIOR\": 1.531, \"structure\": \"Raised border and rounded punch marks\", \"subsurface\": 0.05, \"thicknessCm\": 0.47, \"tools\": [\"boss3x4\", \"rib7@90\", \"pore24x17\", \"scale88x124\", \"dust268\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeCompoundsShellacMouldingStrike";
	rename -uid "A2D47EAD-0049-055D-3413-FEA0D5FC2113";
	setAttr ".bd" 0.24500000476837158;
createNode shadingEngine -n "TradeCompoundsShellacMouldingSG";
	rename -uid "8687080A-CD48-B0B8-72A8-038031BEAF62";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "9397A90E-E743-5037-81E3-D88DF81CC810";
createNode polyCube -n "polyCube17";
	rename -uid "C0FB8450-6A42-455F-66B3-CFAC5749689C";
	setAttr ".w" 9;
	setAttr ".h" 0.47;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsShellacMouldingReading";
	rename -uid "1152192F-2E4C-3AB9-9180-F38488ECF12C";
	setAttr ".i1" -type "float3" 0.41037631 0.35905212 1 ;
createNode ramp -n "TradeCompoundsBoiledLeatherBody";
	rename -uid "EBD7F43F-DC4D-6AD2-3037-0CBF25F0364F";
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
createNode place2dTexture -n "TradeCompoundsBoiledLeatherBodyLayout";
	rename -uid "1A14C7A2-174A-B4FF-DE09-558091901E59";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.030999999 0.02263 ;
createNode fractal -n "TradeCompoundsBoiledLeatherProcess";
	rename -uid "1BFDCE30-A74C-9024-6A5E-B684D53AC8F9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsBoiledLeatherProcessChart";
	rename -uid "09D80A2C-2F4A-56F4-710B-7A8245378532";
	setAttr ".re" -type "float2" 11 7 ;
createNode ramp -n "TradeCompoundsBoiledLeatherProcessGauge";
	rename -uid "0CA521A9-9944-619D-DDA9-48B29380877F";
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
createNode fractal -n "TradeCompoundsBoiledLeatherInclusion";
	rename -uid "9AC7BE33-2245-89B7-7CE8-1883824F161E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsBoiledLeatherInclusionChart";
	rename -uid "D056D316-1C45-495B-65EA-E3941C8A4DA3";
	setAttr ".re" -type "float2" 37 18 ;
createNode ramp -n "TradeCompoundsBoiledLeatherInclusionGauge";
	rename -uid "1DC36432-864D-53EE-2B5D-EFB71EC3F89D";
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
createNode fractal -n "TradeCompoundsBoiledLeatherGrain";
	rename -uid "4060A730-1047-AE84-C893-E18E969F0734";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsBoiledLeatherGrainChart";
	rename -uid "1BDD7D44-1F4F-FEBC-30E9-9294D26AA676";
	setAttr ".re" -type "float2" 124 95 ;
createNode ramp -n "TradeCompoundsBoiledLeatherGrainGauge";
	rename -uid "D3B834D5-2147-9693-0202-C2A4A899AB0A";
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
createNode fractal -n "TradeCompoundsBoiledLeatherEdge";
	rename -uid "1F367863-F34C-555C-1516-9BBEC38346FE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsBoiledLeatherEdgeChart";
	rename -uid "FBA9B539-114A-3C4B-1503-9694E9D3F76E";
	setAttr ".re" -type "float2" 254 84 ;
createNode ramp -n "TradeCompoundsBoiledLeatherEdgeGauge";
	rename -uid "F76113D6-4343-7E96-04CC-60955EFD9EAD";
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
createNode ramp -n "TradeCompoundsBoiledLeatherPress";
	rename -uid "A437A5A0-8E40-40D9-46A4-9E9941EAE184";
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
createNode plusMinusAverage -n "TradeCompoundsBoiledLeatherImpression";
	rename -uid "5EFC0630-F24B-24EB-8723-FBA1432A6390";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsBoiledLeatherImpression0";
	rename -uid "F9CF7FF1-2B4D-1835-87DC-DDAA35FB823B";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeCompoundsBoiledLeatherImpression1";
	rename -uid "60CE83CD-BB45-C89F-6223-FD97DCBD6EAF";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeCompoundsBoiledLeatherImpression2";
	rename -uid "466B70FA-BD43-FAC9-1048-A09829389EBE";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeCompoundsBoiledLeatherVent";
	rename -uid "5183EB88-884D-74E0-118C-29A04522C139";
createNode blendColors -n "TradeCompoundsBoiledLeatherContact";
	rename -uid "0BB872A4-0B4D-75A7-A191-0D8332E567B2";
createNode plusMinusAverage -n "TradeCompoundsBoiledLeatherBearing";
	rename -uid "2F0C81B8-214F-25A1-A151-24894D1F76BE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsBoiledLeatherBearing0";
	rename -uid "34CB2241-964A-F5FF-9EBF-89AC499E10E1";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsBoiledLeatherBearing1";
	rename -uid "4406BD71-D743-4534-D830-F6923586A12B";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsBoiledLeatherBearing2";
	rename -uid "EE6FE80D-4741-8690-49DD-84BF79937D85";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsBoiledLeatherBearing3";
	rename -uid "A110A98F-464C-6822-3BA0-838EE8197C3E";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsBoiledLeatherProfile";
	rename -uid "E3005514-3345-92C7-A4B5-9EB85E04EA34";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsBoiledLeatherProfile0";
	rename -uid "08EEE350-5C4C-7FDE-C4E5-08A4332A3926";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsBoiledLeatherProfile1";
	rename -uid "E00DE739-AA43-0ADF-47BF-65ABE5E93982";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsBoiledLeatherProfile2";
	rename -uid "37E1083F-6448-6136-4589-81A3CD15EA47";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsBoiledLeatherBodyColour";
	rename -uid "91553089-CC49-C28F-DF82-8EB345432DF7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsBoiledLeatherBodyColour0";
	rename -uid "03175E29-CA42-D9FD-EF3D-AA8F1682753E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsBoiledLeatherBodyColour1";
	rename -uid "4631C396-5A49-112F-8909-61A67356D48D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsBoiledLeatherBodyColour2";
	rename -uid "9F500F2D-434C-2E55-0F32-498F0CE802B7";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsBoiledLeatherBodyColour3";
	rename -uid "EC3BD104-D143-BAAA-EFDD-4BB60EB20EF9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsBoiledLeatherPigment";
	rename -uid "67EE071E-B94D-73F0-4943-D49AFBA3C471";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.035601314 0.013702083 0.0065120906 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.16513219 0.052860647 0.019382361 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.39675522 0.14995979 0.039546236 ;
createNode ramp -n "TradeCompoundsBoiledLeatherScatter";
	rename -uid "201273B7-724D-4876-0ED3-B597EFC8FA8F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55400002 0.55400002 0.55400002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.51463997 0.51463997 0.51463997 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.28832 0.28832 0.28832 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.226 0.226 0.226 ;
createNode aiStandardSurface -n "TradeCompoundsBoiledLeather";
	rename -uid "AD891FA8-2947-3639-2FE9-DE8D526E9EB7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.64 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5119999647140503;
	setAttr ".specular_anisotropy" 0.31999999284744263;
	setAttr ".transmission_depth" 0.64;
	setAttr ".subsurface" 0.070000000298023224;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.2199999988079071;
	setAttr ".coat_roughness" 0.1905599981546402;
	setAttr ".maker" -type "string" "{\"coat\": 0.22, \"composition\": \"Hardened vegetable tanned hide\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Pressed and wax rubbed\", \"heightCm\": 18.0, \"key\": \"CompoundsBoiledLeather\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Boiled leather\", \"palette\": [\"351f13\", \"714126\", \"a96c38\"], \"reliefCm\": 0.351, \"roughMax\": 0.554, \"roughMin\": 0.226, \"source\": \"Boiled leather\", \"specularAnisotropy\": 0.32, \"specularIOR\": 1.512, \"structure\": \"Drawn grain over a moulded ridge\", \"subsurface\": 0.07, \"thicknessCm\": 0.64, \"tools\": [\"wire3~.031\", \"rind11x7\", \"pore37x18\", \"crazing124x95\", \"cord254x84\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradeCompoundsBoiledLeatherStrike";
	rename -uid "ED2285A9-5945-68C9-EDD8-3E943B18030B";
	setAttr ".bd" 0.35100001096725464;
createNode shadingEngine -n "TradeCompoundsBoiledLeatherSG";
	rename -uid "DC604247-364F-3801-7578-49A0DCD0A0A7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "840C5273-3E45-30C4-F66E-21903F09A855";
createNode polyCube -n "polyCube18";
	rename -uid "D00690B9-5F4A-62E8-E57F-A2BFB1C33BF9";
	setAttr ".w" 13;
	setAttr ".h" 0.64;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsBoiledLeatherReading";
	rename -uid "619F518F-AC41-3555-9278-6AAD15357A5C";
	setAttr ".i1" -type "float3" 0.39002591 0.43842781 1 ;
createNode fractal -n "TradeCompoundsPressedCorkBody";
	rename -uid "1DD469AF-6F43-4B86-59E9-E8A937C7FE26";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPressedCorkBodyChart";
	rename -uid "B9B1CA8F-D941-1F65-6006-A2A977E06F2A";
	setAttr ".re" -type "float2" 5 7 ;
createNode ramp -n "TradeCompoundsPressedCorkBodyGauge";
	rename -uid "F552A182-B948-4AE6-D82A-C482B67C3EED";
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
createNode fractal -n "TradeCompoundsPressedCorkProcess";
	rename -uid "F56173A3-5741-FD58-3801-649C2D416C69";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPressedCorkProcessChart";
	rename -uid "40E03839-F145-3FDF-D5BE-09A09C14821E";
	setAttr ".re" -type "float2" 13 18 ;
createNode ramp -n "TradeCompoundsPressedCorkProcessGauge";
	rename -uid "A1B7512D-884C-7676-65EC-1396B00AB582";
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
createNode fractal -n "TradeCompoundsPressedCorkInclusion";
	rename -uid "03F23913-D347-E8FF-C688-4DB2821832FA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsPressedCorkInclusionChart";
	rename -uid "9DEF9145-FD49-6286-C630-BFB86AC98A28";
	setAttr ".re" -type "float2" 36 24 ;
createNode ramp -n "TradeCompoundsPressedCorkInclusionGauge";
	rename -uid "7969BCBA-024B-FFEB-4A16-89A3B1CB0F44";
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
createNode ramp -n "TradeCompoundsPressedCorkGrain";
	rename -uid "B811CCA0-AA4C-8558-E965-2888C08B2880";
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
createNode place2dTexture -n "TradeCompoundsPressedCorkGrainLayout";
	rename -uid "C5F19E52-B248-26B8-A37C-978AD081DDFC";
	setAttr ".re" -type "float2" 127 98 ;
	setAttr ".n" -type "float2" 0.114 0.083219998 ;
createNode fractal -n "TradeCompoundsPressedCorkEdge";
	rename -uid "D247FE7D-3A41-A5FF-F9B8-CF9571A22649";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPressedCorkEdgeChart";
	rename -uid "C01E6C5C-F343-6A5D-0FC8-8DBAD6939165";
	setAttr ".re" -type "float2" 236 168 ;
createNode ramp -n "TradeCompoundsPressedCorkEdgeGauge";
	rename -uid "5A9EDB7D-EB45-9330-16D2-86ADFA40FBDB";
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
createNode blendColors -n "TradeCompoundsPressedCorkGrains";
	rename -uid "C8D28F0C-354E-852A-0820-2EA900898846";
createNode plusMinusAverage -n "TradeCompoundsPressedCorkCompaction";
	rename -uid "32989D3B-6847-05EA-5C5D-A0B21E41E69A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPressedCorkCompaction0";
	rename -uid "91F798CD-A84F-7B84-FE6C-058F72B5B5D4";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPressedCorkCompaction1";
	rename -uid "6761594E-BB41-6859-D84B-08AA5FBFA910";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeCompoundsPressedCorkCompaction2";
	rename -uid "C78FF3C7-0344-E558-6407-FDB130D2079A";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradeCompoundsPressedCorkBinder";
	rename -uid "347992DD-2D47-141E-F1BF-5FBCF944A37A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPressedCorkBinder0";
	rename -uid "8C03F47A-6846-D877-3082-06A7FEE0FE58";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPressedCorkBinder1";
	rename -uid "BAC88117-3842-8C6C-24F3-A8BACC836C57";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeCompoundsPressedCorkBinder2";
	rename -uid "11E228A0-6C47-76D1-4ACA-D597015328B7";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradeCompoundsPressedCorkContact";
	rename -uid "5FF11A05-034A-C6A2-EBF4-4CAAFBF35A3D";
createNode plusMinusAverage -n "TradeCompoundsPressedCorkBearing";
	rename -uid "77B2D319-234A-00A3-7246-7CA886DDFB63";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPressedCorkBearing0";
	rename -uid "E3F53C57-864A-300D-5DD9-4DB2213D61B7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPressedCorkBearing1";
	rename -uid "69A10D4A-F144-2278-D47C-8A8F7910C443";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsPressedCorkBearing2";
	rename -uid "5EB0FA4C-4A43-A5E8-52CB-168412FD0E37";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsPressedCorkBearing3";
	rename -uid "D85DF3DC-A748-7BE7-5D6D-2394EDC5945A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsPressedCorkProfile";
	rename -uid "E9F7B0CC-4841-3813-92AE-5F8DF0214962";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPressedCorkProfile0";
	rename -uid "02B107FE-7545-DF2B-412F-FF9E737C4DF6";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsPressedCorkProfile1";
	rename -uid "46CB0A7A-754F-5BCF-796C-BFA443F227F0";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsPressedCorkProfile2";
	rename -uid "3A0EA332-E544-605C-A61C-05BD0C6213EF";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsPressedCorkBodyColour";
	rename -uid "C3189F53-894D-A99F-D6CC-5EB827F76AB0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPressedCorkBodyColour0";
	rename -uid "A25383CF-334B-8396-1F04-469DD7AD6574";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsPressedCorkBodyColour1";
	rename -uid "D36C4791-B94A-D411-B34A-4FB117CF357B";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsPressedCorkBodyColour2";
	rename -uid "AD878E1C-804D-1C93-514F-A8B720A84942";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsPressedCorkBodyColour3";
	rename -uid "3EC1831F-A344-C041-F705-54880327FF31";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsPressedCorkPigment";
	rename -uid "9EE05132-374E-F033-450A-E69AC192F652";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.042311411 0.015208514 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.45078579 0.23455058 0.08021982 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.66538727 0.43415365 0.17144111 ;
createNode ramp -n "TradeCompoundsPressedCorkScatter";
	rename -uid "5348EDF9-254C-A429-5793-B8A110934765";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88099998 0.88099998 0.88099998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.83936 0.83936 0.83936 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.59992999 0.59992999 0.59992999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.53399998 0.53399998 0.53399998 ;
createNode aiStandardSurface -n "TradeCompoundsPressedCork";
	rename -uid "009ECDA0-BE47-E993-8D54-B5B8B43100A4";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.92 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4700000286102295;
	setAttr ".specular_anisotropy" 0.20999999344348907;
	setAttr ".transmission_depth" 0.92;
	setAttr ".subsurface" 0.039999999105930328;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat_roughness" 0.39034000039100647;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Compressed cork granules\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Open cut face\", \"heightCm\": 14.0, \"key\": \"CompoundsPressedCork\", \"metalness\": 0.0, \"method\": \"powder\", \"name\": \"Pressed cork\", \"palette\": [\"523a21\", \"b38550\", \"d5b073\"], \"reliefCm\": 0.098, \"roughMax\": 0.881, \"roughMin\": 0.534, \"source\": \"Pressed cork\", \"specularAnisotropy\": 0.21, \"specularIOR\": 1.47, \"structure\": \"Angular walls and flattened cell clusters\", \"subsurface\": 0.04, \"thicknessCm\": 0.92, \"tools\": [\"scale5x7\", \"fleck13x18\", \"pore36x24\", \"pit127x98~.114\", \"fleck236x168\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradeCompoundsPressedCorkStrike";
	rename -uid "C06197BA-1445-B9CF-3863-8399DFD4F27D";
	setAttr ".bd" 0.097999997437000275;
createNode shadingEngine -n "TradeCompoundsPressedCorkSG";
	rename -uid "2355E646-954D-715C-EC48-FFB0892D4E08";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "A2881BD3-1049-0E03-AE7A-528106C61C1A";
createNode polyCube -n "polyCube19";
	rename -uid "2F7E9A29-524E-4013-D3B5-5D926E6D5621";
	setAttr ".w" 11;
	setAttr ".h" 0.92;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsPressedCorkReading";
	rename -uid "1EC6F313-AA48-234D-5F1F-5ABCA0EE4E22";
	setAttr ".i1" -type "float3" 0.5307067 0.65266144 1 ;
createNode ramp -n "TradeCompoundsHardenedFibreBody";
	rename -uid "2ECFC848-A546-8C32-093A-78870DA7BC9E";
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
createNode place2dTexture -n "TradeCompoundsHardenedFibreBodyLayout";
	rename -uid "90F9F4AD-0B46-43D8-58BD-0C9147DC8528";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeCompoundsHardenedFibreProcess";
	rename -uid "FBF2BFE9-954A-C777-8728-2CA37269CF87";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsHardenedFibreProcessLayout";
	rename -uid "D72ED167-4946-DB60-D4FA-58A5D20E9A3C";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".r" 89;
	setAttr ".n" -type "float2" 0.024 0.017519999 ;
createNode fractal -n "TradeCompoundsHardenedFibreInclusion";
	rename -uid "C2B18A4F-684A-C8FC-5B5C-1DA7AE014D8C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsHardenedFibreInclusionChart";
	rename -uid "89426829-7648-0EA4-4ED7-F6B838AB7082";
	setAttr ".re" -type "float2" 6 26 ;
createNode ramp -n "TradeCompoundsHardenedFibreInclusionGauge";
	rename -uid "48DF9DB1-A443-C8C3-45EE-E08BC94DD3A0";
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
createNode ramp -n "TradeCompoundsHardenedFibreGrain";
	rename -uid "51BEBAD7-0E45-1080-3A83-ED988D662B67";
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
createNode place2dTexture -n "TradeCompoundsHardenedFibreGrainLayout";
	rename -uid "1E931DA0-7D41-E2CB-25CE-E39A353165D7";
	setAttr ".re" -type "float2" 142 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsHardenedFibreEdge";
	rename -uid "DBFDFF45-5148-EA79-C36B-8EAD93BE9B3F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsHardenedFibreEdgeChart";
	rename -uid "B722E264-8347-BE6D-E7E6-69AD76CA70EB";
	setAttr ".re" -type "float2" 303 303 ;
createNode ramp -n "TradeCompoundsHardenedFibreEdgeGauge";
	rename -uid "CCA0639C-334C-6D46-F4BC-8287D17E4FE2";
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
createNode ramp -n "TradeCompoundsHardenedFibreContour";
	rename -uid "7C33521B-5644-2D60-EF48-0694F926B1D9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsHardenedFibrePlies";
	rename -uid "30303D9D-7343-5AE2-8E64-76B0F13B1CF2";
createNode plusMinusAverage -n "TradeCompoundsHardenedFibreStack";
	rename -uid "77D276C3-434D-9221-6620-83A9930FA4B5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsHardenedFibreStack0";
	rename -uid "AD75D4FC-7945-D9B2-0E30-C0BD7A5FCDC6";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsHardenedFibreStack1";
	rename -uid "4BB7DBA8-4845-C136-FF7D-21BD88F4DCA1";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsHardenedFibreStack2";
	rename -uid "E8136311-FD4A-8139-6668-57B95F6371D7";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsHardenedFibreContact";
	rename -uid "F454624F-DC49-F720-AE77-F39DCC95D91C";
createNode plusMinusAverage -n "TradeCompoundsHardenedFibreBearing";
	rename -uid "787F05EA-0D4A-0CE5-D1D3-D399E0D7F600";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsHardenedFibreBearing0";
	rename -uid "C85FDAA3-374D-2BC9-4761-999BD49FDAB2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsHardenedFibreBearing1";
	rename -uid "61BC892A-3043-2CAC-C9E0-A692BDFFDC71";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsHardenedFibreBearing2";
	rename -uid "370F029B-D840-C333-2694-10B2698760AC";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsHardenedFibreBearing3";
	rename -uid "7E0601CE-A247-C151-C8F9-0A88EC811B59";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsHardenedFibreProfile";
	rename -uid "0102CD0C-1145-6D69-0875-BEA1671E2F5B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsHardenedFibreProfile0";
	rename -uid "6CDF78F4-724A-28F9-1656-D1991BD705A3";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsHardenedFibreProfile1";
	rename -uid "59441D69-7746-C50D-4E05-A2B2D9398F2A";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsHardenedFibreProfile2";
	rename -uid "A0DF4EF6-CD4E-3474-7220-B59A3784FA3F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsHardenedFibreBodyColour";
	rename -uid "570D774C-BD40-2FE0-9F7F-9A818B323F2B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsHardenedFibreBodyColour0";
	rename -uid "D8FB7171-334E-BBA7-F6E7-3ABD6418860F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsHardenedFibreBodyColour1";
	rename -uid "B70C40DB-8946-BA60-4CCC-1FAE83B204DB";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsHardenedFibreBodyColour2";
	rename -uid "4719750C-214C-32CB-FC48-DA8F728B9B3D";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsHardenedFibreBodyColour3";
	rename -uid "7C7BBA28-EA45-D614-CEFC-409EE54291F9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsHardenedFibrePigment";
	rename -uid "DE412704-B447-13A6-F9DE-7DAC2EB9CFEA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.066625938 0.029556835 0.019382361 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.26225066 0.070360094 0.035601314 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.43965718 0.16513219 0.074213572 ;
createNode ramp -n "TradeCompoundsHardenedFibreScatter";
	rename -uid "3EB1070A-0D45-A56F-524C-E8877B9B613A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63200003 0.63200003 0.63200003 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.58903998 0.58903998 0.58903998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.34202 0.34202 0.34202 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.27399999 0.27399999 0.27399999 ;
createNode aiStandardSurface -n "TradeCompoundsHardenedFibre";
	rename -uid "03BA04F0-C64D-CB2F-CC66-32943AC0BD94";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.54 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4930000305175781;
	setAttr ".specular_anisotropy" 0.36899998784065247;
	setAttr ".transmission_depth" 0.54;
	setAttr ".subsurface" 0.024000000208616257;
	setAttr ".subsurface_scale" 0.1188;
	setAttr ".coat" 0.12399999797344208;
	setAttr ".coat_roughness" 0.22548000514507294;
	setAttr ".maker" -type "string" "{\"coat\": 0.124, \"composition\": \"Pressure consolidated cellulose sheets\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Dense calendered sheen\", \"heightCm\": 11.0, \"key\": \"CompoundsHardenedFibre\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Hardened fibre\", \"palette\": [\"493026\", \"8c4b35\", \"b1714d\"], \"reliefCm\": 0.039, \"roughMax\": 0.632, \"roughMin\": 0.274, \"source\": \"Hardened fibre\", \"specularAnisotropy\": 0.369, \"specularIOR\": 1.493, \"structure\": \"Longitudinal cut faces and laminate edges\", \"subsurface\": 0.024, \"thicknessCm\": 0.54, \"tools\": [\"step8@90\", \"fold14@89~.024\", \"cord6x26\", \"hatch142@90\", \"dust303\"], \"transmission\": 0.0, \"widthCm\": 7.5}";
createNode bump2d -n "TradeCompoundsHardenedFibreStrike";
	rename -uid "D6B5D829-AA49-773E-B4C2-7A8D393B44EF";
	setAttr ".bd" 0.039000000804662704;
createNode shadingEngine -n "TradeCompoundsHardenedFibreSG";
	rename -uid "E780A0ED-604B-46F3-E3B3-209FBA17D206";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "913A5E7C-2041-2E4C-7B15-5CB336D0CC40";
createNode polyCube -n "polyCube20";
	rename -uid "8EA180F7-E946-FBA2-49F4-21A9C70ECBBB";
	setAttr ".w" 7.5;
	setAttr ".h" 0.54;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsHardenedFibreReading";
	rename -uid "44FEE3F8-A94B-9ACE-D7D7-859F870ECDB6";
	setAttr ".i1" -type "float3" 0.32045504 0.5577383 1 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentBody";
	rename -uid "0F3F3507-7B48-AA3C-83FD-6EB16C586723";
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
createNode place2dTexture -n "TradeCompoundsCompositionOrnamentBodyLayout";
	rename -uid "AB793E9F-B148-DFE2-53CF-96A8A05B756A";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentProcess";
	rename -uid "AB4565CA-5548-E8D8-2A2D-D9AA2A0D7B06";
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
createNode place2dTexture -n "TradeCompoundsCompositionOrnamentProcessLayout";
	rename -uid "718A4460-5E47-7C53-7D73-DDA541668863";
	setAttr ".re" -type "float2" 6 8 ;
createNode fractal -n "TradeCompoundsCompositionOrnamentInclusion";
	rename -uid "4AE7B115-9D4B-6D0A-28C3-D2A73BBE24A4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsCompositionOrnamentInclusionChart";
	rename -uid "02F1E312-C042-3735-019D-6EAD6234A12C";
	setAttr ".re" -type "float2" 7 11 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentInclusionGauge";
	rename -uid "E57A64E6-284B-6325-F696-3A918853F0B9";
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
createNode fractal -n "TradeCompoundsCompositionOrnamentGrain";
	rename -uid "E5CEDB5A-E840-AEB4-40DE-4990775C4FFD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsCompositionOrnamentGrainChart";
	rename -uid "0A55BB8F-DA4F-8B1C-8C39-EFB1E4B1060A";
	setAttr ".re" -type "float2" 88 111 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentGrainGauge";
	rename -uid "34EED723-2046-260E-F165-8BAC76BE16C3";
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
createNode fractal -n "TradeCompoundsCompositionOrnamentEdge";
	rename -uid "B32AEC5B-D046-8D8B-9963-D8946D12CA00";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsCompositionOrnamentEdgeChart";
	rename -uid "013F1E49-7D49-0CE6-5D6B-79890AEE66BD";
	setAttr ".re" -type "float2" 266 266 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentEdgeGauge";
	rename -uid "086628DB-C448-715E-3D50-329DABE214FD";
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
createNode ramp -n "TradeCompoundsCompositionOrnamentPress";
	rename -uid "4453F3D4-0641-8F87-C772-40AB760A295E";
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
createNode plusMinusAverage -n "TradeCompoundsCompositionOrnamentImpression";
	rename -uid "071906DA-7A41-EECE-AEDF-CFA0361FDD40";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCompositionOrnamentImpression0";
	rename -uid "C0091C39-F44B-7F83-6AF7-A9B0149C1057";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeCompoundsCompositionOrnamentImpression1";
	rename -uid "D9CF7E36-1F48-D48A-6CBC-AC959D207C11";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeCompoundsCompositionOrnamentImpression2";
	rename -uid "1C2E398A-6E40-85FB-55E8-23AC63C8FDF9";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeCompoundsCompositionOrnamentVent";
	rename -uid "6C028282-6944-70A3-8835-9D80EF1FA853";
createNode blendColors -n "TradeCompoundsCompositionOrnamentContact";
	rename -uid "A566D338-DA44-A62E-017A-529FC3439F5B";
createNode plusMinusAverage -n "TradeCompoundsCompositionOrnamentBearing";
	rename -uid "6DDE1B56-7F4B-3895-433D-86847EF1B3C8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCompositionOrnamentBearing0";
	rename -uid "12F00DD4-6A4F-80C5-C9B9-5B909B3877E5";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsCompositionOrnamentBearing1";
	rename -uid "B4AA420A-6341-D1D3-834F-0EABDEDEA785";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsCompositionOrnamentBearing2";
	rename -uid "6C9ACAF2-474F-1A6E-E8DF-A6A3F4617284";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsCompositionOrnamentBearing3";
	rename -uid "E860E025-7D44-0D56-4BC5-69BA4AB3E1C1";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsCompositionOrnamentProfile";
	rename -uid "1931E457-7444-EEAB-2EE4-599D509D7480";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsCompositionOrnamentProfile0";
	rename -uid "B15D7B06-1743-9F97-0B0E-06853D55BCBF";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsCompositionOrnamentProfile1";
	rename -uid "3C46047D-4D43-EAE9-291E-3EB32E6A4BF4";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsCompositionOrnamentProfile2";
	rename -uid "19D3E75F-0346-8A06-2BCB-68B343C89945";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsCompositionOrnamentBodyColour";
	rename -uid "CB43C1C4-164D-089D-753D-519E86035A4F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsCompositionOrnamentBodyColour0";
	rename -uid "A5BC9FD7-634F-958D-658D-36950666D378";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsCompositionOrnamentBodyColour1";
	rename -uid "63FA5F61-1B4C-FB6E-A210-3C8F0806AC02";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsCompositionOrnamentBodyColour2";
	rename -uid "72A38F86-C441-A92B-889A-76831E7261D4";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsCompositionOrnamentBodyColour3";
	rename -uid "DFA5A080-C34B-4217-2E71-FE8A3A55F621";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsCompositionOrnamentPigment";
	rename -uid "5E2169D8-8849-4DAB-C09E-89B526893FE1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.1682694 0.082282707 0.038204372 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.43965718 0.25415209 0.11697067 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.67244315 0.48514995 0.27889428 ;
createNode ramp -n "TradeCompoundsCompositionOrnamentScatter";
	rename -uid "65F1FC7E-EB4A-167C-BAEC-14B746E7785B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.71344 0.71344 0.71344 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.44571999 0.44571999 0.44571999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.37200001 0.37200001 0.37200001 ;
createNode aiStandardSurface -n "TradeCompoundsCompositionOrnament";
	rename -uid "CA43611C-AA46-B22F-BF65-C7A9B3415C8A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.87 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5119999647140503;
	setAttr ".specular_anisotropy" 0.061000000685453415;
	setAttr ".transmission_depth" 0.87;
	setAttr ".subsurface" 0.043999999761581421;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.064000003039836884;
	setAttr ".coat_roughness" 0.29240000247955322;
	setAttr ".maker" -type "string" "{\"coat\": 0.064, \"composition\": \"Chalk glue resin and oil compound\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Crisp mould with drying cracks\", \"heightCm\": 15.0, \"key\": \"CompoundsCompositionOrnament\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Composition ornament\", \"palette\": [\"725137\", \"b18a60\", \"d6b990\"], \"reliefCm\": 0.59, \"roughMax\": 0.76, \"roughMin\": 0.372, \"source\": \"Composition ornament\", \"specularAnisotropy\": 0.061, \"specularIOR\": 1.512, \"structure\": \"Pressed floral relief over timber\", \"subsurface\": 0.044, \"thicknessCm\": 0.87, \"tools\": [\"boss3x4\", \"bead6x8\", \"crazing7x11\", \"pore88x111\", \"frost266\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradeCompoundsCompositionOrnamentStrike";
	rename -uid "CD9442F9-044A-CEFA-3F32-39A17B44EDCD";
	setAttr ".bd" 0.5899999737739563;
createNode shadingEngine -n "TradeCompoundsCompositionOrnamentSG";
	rename -uid "09034AC5-ED4A-3DF0-410F-4FA967A56DED";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "B1ACBB7B-FF47-7C57-40ED-0ABB25831220";
createNode polyCube -n "polyCube21";
	rename -uid "1DCA2188-8441-FFEB-BF78-CD8E28DC149A";
	setAttr ".w" 12;
	setAttr ".h" 0.87;
	setAttr ".d" 15;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsCompositionOrnamentReading";
	rename -uid "ED9311AF-4447-4B65-7736-559D19338700";
	setAttr ".i1" -type "float3" 0.40428156 0.6387943 1 ;
createNode fractal -n "TradeCompoundsMarbledVulcaniteStockBody";
	rename -uid "CB75BF96-A640-FD4D-835C-D8B7B69F7E64";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsMarbledVulcaniteStockBodyChart";
	rename -uid "571D4339-7D48-7487-A1BE-368A3926E1C3";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockBodyGauge";
	rename -uid "6B969D06-1442-5C8B-2994-30B7B7D8E0DA";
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
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockProcess";
	rename -uid "3C9D637F-D14F-320A-5EB8-87A6EEB48C94";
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
createNode place2dTexture -n "TradeCompoundsMarbledVulcaniteStockProcessLayout";
	rename -uid "92FB1141-6149-6ADE-3281-4FA0743A0E89";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" 32;
	setAttr ".n" -type "float2" 0.111 0.081029996 ;
createNode fractal -n "TradeCompoundsMarbledVulcaniteStockInclusion";
	rename -uid "67D55B3D-B54B-33E3-C51A-DBAABB6A0EAC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsMarbledVulcaniteStockInclusionChart";
	rename -uid "F3168A56-394C-D6B9-7076-4693DDF88F3D";
	setAttr ".re" -type "float2" 16 5 ;
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockInclusionGauge";
	rename -uid "92AC621D-0248-25C6-2BCE-74B1555D79F6";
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
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockGrain";
	rename -uid "62BB447C-A145-D78B-6F68-12BCA835F1BF";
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
createNode place2dTexture -n "TradeCompoundsMarbledVulcaniteStockGrainLayout";
	rename -uid "2318E8F6-7A4B-9A72-124E-369118A56686";
	setAttr ".re" -type "float2" 135 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsMarbledVulcaniteStockEdge";
	rename -uid "001DB9AE-9844-594A-E7AB-98AF5EB93B1E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsMarbledVulcaniteStockEdgeChart";
	rename -uid "772B240F-8A46-531B-EFC4-9480506651AC";
	setAttr ".re" -type "float2" 233 79 ;
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockEdgeGauge";
	rename -uid "94E90CE7-2D47-0F95-6C6D-E8A2197EF973";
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
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockContour";
	rename -uid "6B2912A9-C84A-5DB8-530F-4AA7F429A117";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsMarbledVulcaniteStockPlies";
	rename -uid "75366FF7-3B43-FD2D-DAC7-E8AD99D82BB1";
createNode plusMinusAverage -n "TradeCompoundsMarbledVulcaniteStockStack";
	rename -uid "7002F263-2046-6DFB-99D0-288201970154";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockStack0";
	rename -uid "835F5DF7-6142-F190-0D5E-C3A31C212B8E";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockStack1";
	rename -uid "8CCA6271-E341-C753-8D18-A4946049F5E3";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockStack2";
	rename -uid "F1A51A37-A943-1843-F175-45851570AF11";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsMarbledVulcaniteStockContact";
	rename -uid "53A550C7-F54D-7584-9CB2-25A78A41A73B";
createNode plusMinusAverage -n "TradeCompoundsMarbledVulcaniteStockBearing";
	rename -uid "EBD14584-5744-7062-B1BC-9EA4885F7A0C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBearing0";
	rename -uid "274534D5-AD4F-8D86-60AC-39AA15B6326F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBearing1";
	rename -uid "F8B11449-BD4F-22BF-EF67-F2A373042888";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBearing2";
	rename -uid "CB61789E-2441-FBE3-487D-5BABD64DCDA4";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBearing3";
	rename -uid "4DE9A942-594E-C49B-EFAA-FDB024A0C662";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsMarbledVulcaniteStockProfile";
	rename -uid "083A6DCD-B145-B605-DCF8-E28C79EE3AA6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockProfile0";
	rename -uid "A017C9E5-704D-619B-D2EA-F591B0DF493A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockProfile1";
	rename -uid "0F9162A8-D149-17C4-7480-A99C269E1442";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockProfile2";
	rename -uid "6CD10F41-854E-0C1F-5B61-A98786DA8066";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsMarbledVulcaniteStockBodyColour";
	rename -uid "8A24D6EC-834E-DE56-5D8D-1D9DAA66C931";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBodyColour0";
	rename -uid "22D86C2B-0546-7FFB-0A80-DB9997EF10B4";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBodyColour1";
	rename -uid "4D5AE842-084D-DEA3-D3D8-5BB35CD8808D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBodyColour2";
	rename -uid "911682AD-FA4E-A65A-35CA-37938BB9EEEC";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsMarbledVulcaniteStockBodyColour3";
	rename -uid "C7B269F1-CF4F-D3E0-A813-578029AB0C05";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockPigment";
	rename -uid "947FF42C-FA42-FCBA-4238-628AD98EC4E4";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.015996294 0.0085681258 0.010329823 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.12477182 0.033104766 0.02121901 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.40197778 0.093058966 0.051269457 ;
createNode ramp -n "TradeCompoundsMarbledVulcaniteStockScatter";
	rename -uid "F34533AA-9E4E-761F-0BD1-F4AC49DAB276";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.36899999 0.36899999 0.36899999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34235999 0.34235999 0.34235999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18918 0.18918 0.18918 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.147 0.147 0.147 ;
createNode aiStandardSurface -n "TradeCompoundsMarbledVulcaniteStock";
	rename -uid "E884CF24-9C47-E3A2-3A5B-E7AD8CB08ECA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.81 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5779999494552612;
	setAttr ".specular_anisotropy" 0.37999999523162842;
	setAttr ".transmission_depth" 0.81;
	setAttr ".coat" 0.2460000067949295;
	setAttr ".coat_roughness" 0.12515999376773834;
	setAttr ".maker" -type "string" "{\"coat\": 0.246, \"composition\": \"Red and black vulcanised rubber\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Turned and polished\", \"heightCm\": 9.0, \"key\": \"CompoundsMarbledVulcaniteStock\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Marbled vulcanite stock\", \"palette\": [\"22171a\", \"633328\", \"aa5640\"], \"reliefCm\": 0.013, \"roughMax\": 0.369, \"roughMin\": 0.147, \"source\": \"\", \"specularAnisotropy\": 0.38, \"specularIOR\": 1.578, \"structure\": \"Interleaved streams in a rod blank\", \"subsurface\": 0.0, \"thicknessCm\": 0.81, \"tools\": [\"cord4x2\", \"curl11@32~.111\", \"vein16x5\", \"file135@90\", \"rind233x79\"], \"transmission\": 0.0, \"widthCm\": 4.6}";
createNode bump2d -n "TradeCompoundsMarbledVulcaniteStockStrike";
	rename -uid "BA76C5E0-8348-E1F9-2176-7EA2AAB72076";
	setAttr ".bd" 0.013000000268220901;
createNode shadingEngine -n "TradeCompoundsMarbledVulcaniteStockSG";
	rename -uid "86BC2263-AC47-BC3D-1DE9-ED8D6A9F90DD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "E31FCCC9-C34E-3B9E-2C1B-4EA5BD63E777";
createNode polyCube -n "polyCube22";
	rename -uid "C37E99CD-F041-9ED1-0590-B58533E1107A";
	setAttr ".w" 4.6;
	setAttr ".h" 0.81;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsMarbledVulcaniteStockReading";
	rename -uid "8229CCC2-814F-CC0B-1E92-3C9535690B5E";
	setAttr ".i1" -type "float3" 0.46315724 0.29054886 1 ;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketBody";
	rename -uid "D0EE1B81-B349-32EB-AAD7-EABBD4B494AD";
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
createNode place2dTexture -n "TradeCompoundsGuttaPerchaCableJacketBodyLayout";
	rename -uid "1D56AF12-DC4A-1DB6-6767-3CB0F2E7384C";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeCompoundsGuttaPerchaCableJacketProcess";
	rename -uid "8EB54B10-704E-A179-6C3A-4890ADCBF21A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsGuttaPerchaCableJacketProcessChart";
	rename -uid "5A9EE41B-624A-73FC-401F-0BAE714F7DA6";
	setAttr ".re" -type "float2" 13 2 ;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketProcessGauge";
	rename -uid "6BE17B02-024C-FF3E-78E6-7580E171AD24";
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
createNode fractal -n "TradeCompoundsGuttaPerchaCableJacketInclusion";
	rename -uid "9458E331-B744-7EBB-FB55-06BFF7C32457";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsGuttaPerchaCableJacketInclusionChart";
	rename -uid "46493160-9F40-E5AB-8EA2-C3840340C787";
	setAttr ".re" -type "float2" 19 4 ;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketInclusionGauge";
	rename -uid "C34ACC81-6045-CBC3-60DF-1A83EB730562";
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
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketGrain";
	rename -uid "B0E284B5-F243-F31A-0D81-3CB20BB46341";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsGuttaPerchaCableJacketGrainLayout";
	rename -uid "5BAB50A2-3246-2D72-5F5E-19965C9243E1";
	setAttr ".re" -type "float2" 115 1 ;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeCompoundsGuttaPerchaCableJacketEdge";
	rename -uid "C085B641-E847-8B05-D3CA-D9A308357D0C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsGuttaPerchaCableJacketEdgeChart";
	rename -uid "60394254-9244-E6A6-A857-FE936C591C6E";
	setAttr ".re" -type "float2" 234 56 ;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketEdgeGauge";
	rename -uid "8A128967-D14A-FBD6-4FD3-0899F3F7AB8A";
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
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaCableJacketDraw";
	rename -uid "4D086805-4546-FDF6-5E60-2E93C53662EE";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketDraw0";
	rename -uid "AE5ED603-C544-135F-AB07-94B21439B9C6";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketDraw1";
	rename -uid "661FA02E-204B-CEFC-BFBE-0180C7CC3962";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeCompoundsGuttaPerchaCableJacketRoller";
	rename -uid "7C57C5AB-B841-7310-C5EE-F89F614A0773";
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaCableJacketRibbon";
	rename -uid "095B649B-3E4D-CD45-7233-4CB2732DF813";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketRibbon0";
	rename -uid "DAE45A7E-154F-BEC0-BACA-4AAE18120585";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketRibbon1";
	rename -uid "EE48DB20-104F-85C7-205B-30BD642BE004";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketRibbon2";
	rename -uid "9D947BDB-9240-C296-2B47-4D988F0A06F6";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeCompoundsGuttaPerchaCableJacketContact";
	rename -uid "E70CDB44-9D4B-315E-360F-3CA8EFD5B6E0";
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaCableJacketBearing";
	rename -uid "B157B535-5741-81E9-0A6A-53B25554363F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBearing0";
	rename -uid "75EF97C4-6E47-EBEC-6FAE-AD9B89D36AD0";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBearing1";
	rename -uid "AF92B0FC-F645-5781-F583-57A8DE59677C";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBearing2";
	rename -uid "886B0102-BA47-886D-EF2C-FE8ABE508C75";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBearing3";
	rename -uid "61B48D17-8040-A0A2-84E8-719C3F7FEC85";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaCableJacketProfile";
	rename -uid "706A0CCE-914F-C354-6AD3-C4A49DD91539";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketProfile0";
	rename -uid "112DEFED-994D-7C53-8A01-F482BF7CE06C";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketProfile1";
	rename -uid "67327AEB-B544-7CBB-B597-89A3DA6415CF";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketProfile2";
	rename -uid "039DB7C1-644B-A3DB-6203-0AB4ABA79CD4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsGuttaPerchaCableJacketBodyColour";
	rename -uid "674B24F6-8B43-2478-5971-84BCCA8DFE7B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBodyColour0";
	rename -uid "C3995341-AB43-EE05-4376-25A06B402AAD";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBodyColour1";
	rename -uid "0C11AEFB-BB40-C505-0169-4BA99558E403";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBodyColour2";
	rename -uid "7BD6D2C8-9A45-9563-F7A3-B88D761F48FB";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsGuttaPerchaCableJacketBodyColour3";
	rename -uid "396C69A1-B14E-BE6C-6608-D0A29ED5AD08";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketPigment";
	rename -uid "B9B070A4-FA49-8E55-012B-AE82D7818BEA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.035601314 0.016807375 0.0074990322 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.13843161 0.054480277 0.025186859 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.31398872 0.13013647 0.056128491 ;
createNode ramp -n "TradeCompoundsGuttaPerchaCableJacketScatter";
	rename -uid "AF08DCD6-A840-EABB-0346-15B8B5C3061C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.685 0.685 0.685 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.64143997 0.64143997 0.64143997 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.39096999 0.39096999 0.39096999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.322 0.322 0.322 ;
createNode aiStandardSurface -n "TradeCompoundsGuttaPerchaCableJacket";
	rename -uid "B9EF9865-2945-41F3-0667-3198C5496961";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.41 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.38999998569488525;
	setAttr ".transmission_depth" 0.41;
	setAttr ".subsurface" 0.10300000011920929;
	setAttr ".subsurface_scale" 0.090199999999999989;
	setAttr ".coat" 0.083999998867511749;
	setAttr ".coat_roughness" 0.25690001249313354;
	setAttr ".maker" -type "string" "{\"coat\": 0.084, \"composition\": \"Insulating gutta-percha with a moulded joint\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Extruded resilient skin\", \"heightCm\": 14.0, \"key\": \"CompoundsGuttaPerchaCableJacket\", \"metalness\": 0.0, \"method\": \"pull\", \"name\": \"Gutta-percha cable jacket\", \"palette\": [\"352315\", \"68422c\", \"986543\"], \"reliefCm\": 0.056, \"roughMax\": 0.685, \"roughMin\": 0.322, \"source\": \"\", \"specularAnisotropy\": 0.39, \"specularIOR\": 1.518, \"structure\": \"Draw marks along the insulated run\", \"subsurface\": 0.103, \"thicknessCm\": 0.41, \"tools\": [\"lap2@90\", \"cord13x2\", \"rind19x4\", \"fold115~.016\", \"vein234x56\"], \"transmission\": 0.0, \"widthCm\": 4.0}";
createNode bump2d -n "TradeCompoundsGuttaPerchaCableJacketStrike";
	rename -uid "164E66AF-5B47-E88C-D167-0B99D1B52CB0";
	setAttr ".bd" 0.056000001728534698;
createNode shadingEngine -n "TradeCompoundsGuttaPerchaCableJacketSG";
	rename -uid "9969D0D4-5841-DAA5-2F06-E283B3E3BD41";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "688B9E72-E34A-906A-67B5-188D4BC95C0E";
createNode polyCube -n "polyCube23";
	rename -uid "00DED523-674D-0640-4B0E-B4AB8EE2F55A";
	setAttr ".w" 4;
	setAttr ".h" 0.41;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsGuttaPerchaCableJacketReading";
	rename -uid "077F894B-3444-0486-9F36-A5AD82DD5359";
	setAttr ".i1" -type "float3" 0.44688323 0.57486993 1 ;
createNode ramp -n "TradeCompoundsPressedHornCombBackBody";
	rename -uid "4E6C27EF-5B4D-DDC9-8D10-CDA3D85DAA65";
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
createNode place2dTexture -n "TradeCompoundsPressedHornCombBackBodyLayout";
	rename -uid "0F8E8F16-6742-CB60-7232-35A157F8E5B7";
	setAttr ".re" -type "float2" 2 4 ;
createNode ramp -n "TradeCompoundsPressedHornCombBackProcess";
	rename -uid "FA96C1D4-4149-6F4D-8EDF-DEBB49D70E3F";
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
createNode place2dTexture -n "TradeCompoundsPressedHornCombBackProcessLayout";
	rename -uid "F1E92BA5-B644-85C1-5962-78A7C71A6246";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" -29.000000000000004;
	setAttr ".n" -type "float2" 0.07 0.051100001 ;
createNode fractal -n "TradeCompoundsPressedHornCombBackInclusion";
	rename -uid "497782BA-9747-9A25-41C0-EE8DE58D9810";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPressedHornCombBackInclusionChart";
	rename -uid "C927B8BD-244B-5099-B967-35B1FC56B221";
	setAttr ".re" -type "float2" 17 4 ;
createNode ramp -n "TradeCompoundsPressedHornCombBackInclusionGauge";
	rename -uid "5CFBF97B-EC46-4031-342F-B7BD5A3A8C42";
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
createNode ramp -n "TradeCompoundsPressedHornCombBackGrain";
	rename -uid "C39147E1-B446-68EA-7F64-ED84AB5002F6";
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
createNode place2dTexture -n "TradeCompoundsPressedHornCombBackGrainLayout";
	rename -uid "39912EBF-0149-5B97-EB7C-57A2083D8324";
	setAttr ".re" -type "float2" 137 1 ;
	setAttr ".r" -28;
createNode ramp -n "TradeCompoundsPressedHornCombBackEdge";
	rename -uid "79FF33CD-E24D-955D-76E9-28810F046553";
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
createNode place2dTexture -n "TradeCompoundsPressedHornCombBackEdgeLayout";
	rename -uid "C3376F14-8A4C-6DF6-AE58-F587C0B46C31";
	setAttr ".re" -type "float2" 222 1 ;
createNode ramp -n "TradeCompoundsPressedHornCombBackKeyway";
	rename -uid "80AFA0B9-464E-2326-A177-B78DE4838CAE";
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
createNode plusMinusAverage -n "TradeCompoundsPressedHornCombBackDam";
	rename -uid "F394F868-1644-D1D8-4A00-F8B2ED111BBA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPressedHornCombBackDam0";
	rename -uid "5CE3F408-F947-77EC-1FA6-32A8FFD9B77C";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeCompoundsPressedHornCombBackDam1";
	rename -uid "6A8C0F40-1A4D-6082-035A-65AD6ABD42B5";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeCompoundsPressedHornCombBackDam2";
	rename -uid "D0E54B75-A541-CEE5-C98E-6787A9078C67";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeCompoundsPressedHornCombBackSet";
	rename -uid "730ADC4C-C843-17AC-5457-D9B2AFCEF015";
createNode blendColors -n "TradeCompoundsPressedHornCombBackContact";
	rename -uid "9EFEC032-904D-4A8A-7ECC-5FB6252632F9";
createNode plusMinusAverage -n "TradeCompoundsPressedHornCombBackBearing";
	rename -uid "F69DC798-3C46-77F2-3506-95B320E2D3CC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPressedHornCombBackBearing0";
	rename -uid "7AA974AE-B84F-46BE-3041-739CDDF7C700";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPressedHornCombBackBearing1";
	rename -uid "D6A83D03-AF4C-27B3-A7DA-A69BACD6F102";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsPressedHornCombBackBearing2";
	rename -uid "E36368DB-CD4D-C2E5-5C28-22B7683313C2";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsPressedHornCombBackBearing3";
	rename -uid "83A445CD-444B-BC2E-2712-3782679FBA61";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsPressedHornCombBackProfile";
	rename -uid "F7315303-E943-2DFE-1127-E4B8C87E715F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPressedHornCombBackProfile0";
	rename -uid "55323394-5148-D818-7D0B-78A3A5469887";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsPressedHornCombBackProfile1";
	rename -uid "D0A0EE72-7649-8331-7CD8-D7AD5EC9D326";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsPressedHornCombBackProfile2";
	rename -uid "136B79CB-0A48-8614-FE2A-D195B2C2992F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsPressedHornCombBackBodyColour";
	rename -uid "704DC276-3A45-E0AE-BDD9-B999943664E7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPressedHornCombBackBodyColour0";
	rename -uid "11830D8F-2147-D83A-17E8-3BBCA6721046";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsPressedHornCombBackBodyColour1";
	rename -uid "36925919-144D-91BB-3F3D-6A816016EEA1";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsPressedHornCombBackBodyColour2";
	rename -uid "129F7240-3646-25F9-703E-FA818DA6574D";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsPressedHornCombBackBodyColour3";
	rename -uid "7303CD43-2340-AA68-876D-CEB5F80C4DCC";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsPressedHornCombBackPigment";
	rename -uid "9EA8FC9F-F640-45B6-0FBC-FFB1B40825AC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.0085681258 0.0065120906 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.051269457 0.01850022 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.58407843 0.33245152 0.099898726 ;
createNode ramp -n "TradeCompoundsPressedHornCombBackScatter";
	rename -uid "DC0C8DCA-3446-E56E-0441-82A0C96B99BA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.35499999 0.35499999 0.35499999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.33052 0.33052 0.33052 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18976 0.18976 0.18976 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.15099999 0.15099999 0.15099999 ;
createNode aiStandardSurface -n "TradeCompoundsPressedHornCombBack";
	rename -uid "EEB37FC8-0A4E-F7F0-7260-C1AFBD908BF8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.53 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5460000038146973;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".transmission" 0.24500000476837158;
	setAttr ".transmission_depth" 0.53;
	setAttr ".subsurface" 0.11500000208616257;
	setAttr ".subsurface_scale" 0.11660000000000001;
	setAttr ".coat" 0.25299999117851257;
	setAttr ".coat_roughness" 0.12520000338554382;
	setAttr ".maker" -type "string" "{\"coat\": 0.253, \"composition\": \"Heated horn face\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"High polish on raised work\", \"heightCm\": 13.0, \"key\": \"CompoundsPressedHornCombBack\", \"metalness\": 0.0, \"method\": \"inlay\", \"name\": \"Pressed horn comb back\", \"palette\": [\"241713\", \"624025\", \"c99c59\"], \"reliefCm\": 0.115, \"roughMax\": 0.355, \"roughMin\": 0.151, \"source\": \"\", \"specularAnisotropy\": 0.29, \"specularIOR\": 1.546, \"structure\": \"Carved scroll under pressed striae\", \"subsurface\": 0.115, \"thicknessCm\": 0.53, \"tools\": [\"ring2x4\", \"fly7@-29~.07\", \"cord17x4\", \"slot137@-28\", \"file222\"], \"transmission\": 0.245, \"widthCm\": 4.5}";
createNode bump2d -n "TradeCompoundsPressedHornCombBackStrike";
	rename -uid "53E817E6-7844-5988-64DA-458D927A84A4";
	setAttr ".bd" 0.11500000208616257;
createNode shadingEngine -n "TradeCompoundsPressedHornCombBackSG";
	rename -uid "60C50D23-2D47-8A81-3AF3-9793DB3EA7A4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "0077B604-EB4B-C08D-0BBC-CF9E84E347C3";
createNode polyCube -n "polyCube24";
	rename -uid "26099908-574D-1F38-DD6B-55BD044A9D0D";
	setAttr ".w" 4.5;
	setAttr ".h" 0.53;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsPressedHornCombBackReading";
	rename -uid "87745DCB-3A40-D493-00DF-72B07204A4EB";
	setAttr ".i1" -type "float3" 0.65644997 0.18975994 1 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassBody";
	rename -uid "845D8D14-4648-2883-A834-78BE9F3BDF8F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.52999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.70999997854232788;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.63 0.63 0.63 ;
createNode place2dTexture -n "TradeCompoundsPapierMacheCarcassBodyLayout";
	rename -uid "6727CE9A-CB42-453F-E923-0FB61112A6C1";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 63;
	setAttr ".n" -type "float2" 0.082999997 0.060589999 ;
createNode fractal -n "TradeCompoundsPapierMacheCarcassProcess";
	rename -uid "1852FD53-AB42-CA9F-CBF1-F3AF0082323D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPapierMacheCarcassProcessChart";
	rename -uid "C279F19D-634D-826D-21DC-4E8CE9592D9A";
	setAttr ".re" -type "float2" 8 5 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassProcessGauge";
	rename -uid "40990162-8A4C-8E77-5942-57A2F90416CC";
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
createNode fractal -n "TradeCompoundsPapierMacheCarcassInclusion";
	rename -uid "69C58A71-C045-EAF8-6E94-1A91E1FB95ED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsPapierMacheCarcassInclusionChart";
	rename -uid "88872202-794A-1154-1986-8A966D6A0C36";
	setAttr ".re" -type "float2" 26 14 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassInclusionGauge";
	rename -uid "311E0E5A-6B4E-FA1E-3F48-BB9569F786BC";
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
createNode ramp -n "TradeCompoundsPapierMacheCarcassGrain";
	rename -uid "4338CE20-0F42-3D52-CF20-E097387F2434";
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
createNode place2dTexture -n "TradeCompoundsPapierMacheCarcassGrainLayout";
	rename -uid "8D95836A-7C43-6D02-06B5-7C9011BBD3B4";
	setAttr ".re" -type "float2" 135 1 ;
	setAttr ".r" 34;
	setAttr ".n" -type "float2" 0.029999999 0.0219 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassEdge";
	rename -uid "625CC7C8-B849-C6F8-B209-E4BF49C3CAFD";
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
createNode place2dTexture -n "TradeCompoundsPapierMacheCarcassEdgeLayout";
	rename -uid "D1DAEB14-374E-8968-647E-7DA5AC90F577";
	setAttr ".re" -type "float2" 213 1 ;
	setAttr ".r" -22;
	setAttr ".n" -type "float2" 0.050999999 0.03723 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassContour";
	rename -uid "E47D0CA5-F742-CC6F-68A3-99B9F8FC210F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.51999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.73000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
createNode blendColors -n "TradeCompoundsPapierMacheCarcassPlies";
	rename -uid "50DD75A4-8843-FF93-246E-79B959E1E854";
createNode plusMinusAverage -n "TradeCompoundsPapierMacheCarcassStack";
	rename -uid "A516C24F-A548-1F9D-421B-2CBBD2B4915C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPapierMacheCarcassStack0";
	rename -uid "F0695194-5145-CAEC-BAE7-CD948784B619";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeCompoundsPapierMacheCarcassStack1";
	rename -uid "4357C7A8-1643-3796-7F61-CABF23FFF574";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeCompoundsPapierMacheCarcassStack2";
	rename -uid "C25BC9FA-8E4E-3654-2DCF-83A7976CE60E";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeCompoundsPapierMacheCarcassContact";
	rename -uid "A04DB499-B242-DB16-43E8-E597947B329F";
createNode plusMinusAverage -n "TradeCompoundsPapierMacheCarcassBearing";
	rename -uid "F3DC31CC-444F-4729-CDEA-4E8357BB000C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPapierMacheCarcassBearing0";
	rename -uid "D2364CB8-C342-C16E-E75F-77BCE641CD5E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBearing1";
	rename -uid "43915FA9-3F4B-93E0-DFF9-06B3A14FC4B5";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBearing2";
	rename -uid "B6FADD7A-0A4A-ABD8-1848-04AF294122A3";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBearing3";
	rename -uid "E97A9001-F049-FE85-A37B-2F84705E6237";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsPapierMacheCarcassProfile";
	rename -uid "637E0126-7847-EFA3-48BB-E1ACA839B674";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsPapierMacheCarcassProfile0";
	rename -uid "26D77717-624D-3D16-3CEE-BBBC1EC32C6F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsPapierMacheCarcassProfile1";
	rename -uid "144A4FFC-EF46-CAD1-DAAE-978B6B3B8D7B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsPapierMacheCarcassProfile2";
	rename -uid "D3C7FA65-AA49-806F-813B-8C908453224B";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsPapierMacheCarcassBodyColour";
	rename -uid "0D326E5C-1E48-FFBC-3E87-AAA38C71065A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsPapierMacheCarcassBodyColour0";
	rename -uid "F9FAE2D5-ED40-633C-C429-AE820537BA2F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBodyColour1";
	rename -uid "C52548F1-7B44-27B8-0EFD-7E9EB24FE477";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBodyColour2";
	rename -uid "35A55922-1E48-595F-B889-49BC84F6D024";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsPapierMacheCarcassBodyColour3";
	rename -uid "2990D7E3-B147-60E0-5BEA-EDA41D08D393";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsPapierMacheCarcassPigment";
	rename -uid "4ED69717-0845-DCCA-2C6A-E290BACCEB43";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.051269457 0.027320892 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.26225066 0.16513219 0.082282707 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.45641103 0.3277781 0.17464741 ;
createNode ramp -n "TradeCompoundsPapierMacheCarcassScatter";
	rename -uid "3E6DFEF1-234E-075F-A7FA-F98D3F92204D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.84399998 0.84399998 0.84399998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.80956 0.80956 0.80956 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.61153001 0.61153001 0.61153001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.55699998 0.55699998 0.55699998 ;
createNode aiStandardSurface -n "TradeCompoundsPapierMacheCarcass";
	rename -uid "F5A9399F-FA42-E52A-821D-919C52D5769E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.84 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.503000020980835;
	setAttr ".specular_anisotropy" 0.22599999606609344;
	setAttr ".transmission_depth" 0.84;
	setAttr ".subsurface" 0.05000000074505806;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.035999998450279236;
	setAttr ".coat_roughness" 0.39666000008583069;
	setAttr ".maker" -type "string" "{\"coat\": 0.036, \"composition\": \"Glued torn paper fibres and size\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Bare mould face\", \"heightCm\": 16.0, \"key\": \"CompoundsPapierMacheCarcass\", \"metalness\": 0.0, \"method\": \"lamina\", \"name\": \"Papier m\\u00e2ch\\u00e9 carcass\", \"palette\": [\"51402e\", \"8c7151\", \"b49b74\"], \"reliefCm\": 0.092, \"roughMax\": 0.844, \"roughMin\": 0.557, \"source\": \"\", \"specularAnisotropy\": 0.226, \"specularIOR\": 1.503, \"structure\": \"Pressed laminae under light sanding\", \"subsurface\": 0.05, \"thicknessCm\": 0.84, \"tools\": [\"fold4@63~.083\", \"scale8x5\", \"fleck26x14\", \"file135@34~.03\", \"rib213@-22~.051\"], \"transmission\": 0.0, \"widthCm\": 15.0}";
createNode bump2d -n "TradeCompoundsPapierMacheCarcassStrike";
	rename -uid "8956CA76-BF42-81D1-6B24-828AB95B6EB8";
	setAttr ".bd" 0.092000000178813934;
createNode shadingEngine -n "TradeCompoundsPapierMacheCarcassSG";
	rename -uid "6FEA1387-C44B-A85E-AA77-CEA89A7CDDB5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "587EB195-1643-7814-36BD-DBA547B50D3B";
createNode polyCube -n "polyCube25";
	rename -uid "BC5B7BE8-EE41-BA5D-B375-11ADCBEFEF94";
	setAttr ".w" 15;
	setAttr ".h" 0.84;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsPapierMacheCarcassReading";
	rename -uid "3B398486-424E-5E51-138A-FD8D3259BBC3";
	setAttr ".i1" -type "float3" 0.43915796 0.77864861 1 ;
createNode fractal -n "TradeCompoundsImitationShellCelluloidBody";
	rename -uid "1C784C6E-A146-7430-1D38-7BA69DDBD7BA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsImitationShellCelluloidBodyChart";
	rename -uid "35BCC730-1A48-A1A6-CC36-3696CE837813";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "TradeCompoundsImitationShellCelluloidBodyGauge";
	rename -uid "B54588C7-4D4B-76E1-ACDC-5CAD452D5FF9";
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
createNode fractal -n "TradeCompoundsImitationShellCelluloidProcess";
	rename -uid "83C0AFA8-B14C-A3D3-1F14-13903F5EB551";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsImitationShellCelluloidProcessChart";
	rename -uid "709DA9F0-7747-30A8-733F-D6B835127517";
	setAttr ".re" -type "float2" 17 5 ;
createNode ramp -n "TradeCompoundsImitationShellCelluloidProcessGauge";
	rename -uid "AB6C46A8-9849-7EDF-6214-7E97139853F7";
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
createNode fractal -n "TradeCompoundsImitationShellCelluloidInclusion";
	rename -uid "CFC5C229-1B48-DF9B-5FA1-E3B077D4CD19";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeCompoundsImitationShellCelluloidInclusionChart";
	rename -uid "30C2D289-2F40-3C65-B4A0-BC8B4F1A8AFD";
	setAttr ".re" -type "float2" 9 4 ;
createNode ramp -n "TradeCompoundsImitationShellCelluloidInclusionGauge";
	rename -uid "FE21C600-984D-B350-D558-2096D3B63463";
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
createNode ramp -n "TradeCompoundsImitationShellCelluloidGrain";
	rename -uid "AA86BC24-DC43-5474-E59B-D08B284CB738";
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
createNode place2dTexture -n "TradeCompoundsImitationShellCelluloidGrainLayout";
	rename -uid "9021CC2A-BF48-ABEF-AE40-458F3C50A3D6";
	setAttr ".re" -type "float2" 83 1 ;
	setAttr ".n" -type "float2" 0.025 0.01825 ;
createNode fractal -n "TradeCompoundsImitationShellCelluloidEdge";
	rename -uid "7F204649-744A-A1FC-0C93-F1A243876EDD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeCompoundsImitationShellCelluloidEdgeChart";
	rename -uid "A4937E13-1D43-A3E2-9589-BCA8DC18067C";
	setAttr ".re" -type "float2" 211 163 ;
createNode ramp -n "TradeCompoundsImitationShellCelluloidEdgeGauge";
	rename -uid "C8DA3D58-DC4C-82B0-3671-6F8A96043B87";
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
createNode plusMinusAverage -n "TradeCompoundsImitationShellCelluloidChill";
	rename -uid "590F67B4-C042-9401-522A-DA8F9DD389C6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeCompoundsImitationShellCelluloidChill0";
	rename -uid "8E19D537-5546-7174-6DBC-D19DD1BCCF3D";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeCompoundsImitationShellCelluloidChill1";
	rename -uid "62ACC889-8342-A6DD-369A-7498FB7A37CA";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeCompoundsImitationShellCelluloidGas";
	rename -uid "BDC7670B-C647-EFF3-A66C-BE91ED9E8724";
createNode plusMinusAverage -n "TradeCompoundsImitationShellCelluloidMelt";
	rename -uid "A0362392-F64A-E286-C1B4-E89CF1B3D763";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsImitationShellCelluloidMelt0";
	rename -uid "9F99A949-2849-A93E-25D2-71948FCE1017";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeCompoundsImitationShellCelluloidMelt1";
	rename -uid "744F4C4A-C14F-B7CC-5391-C4974DBCE233";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeCompoundsImitationShellCelluloidMelt2";
	rename -uid "B898000A-454A-64DB-57C4-67BB485439CE";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeCompoundsImitationShellCelluloidContact";
	rename -uid "68685BE2-2B46-708F-EFA2-C9B24C61120D";
createNode plusMinusAverage -n "TradeCompoundsImitationShellCelluloidBearing";
	rename -uid "277A5C3A-0A4A-B7E5-58D8-0196339C9703";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsImitationShellCelluloidBearing0";
	rename -uid "FECB8829-2A47-EB06-E8BA-6A8212B86950";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBearing1";
	rename -uid "F8079FEA-6D4A-333B-40D5-E9B50EDF8CF3";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBearing2";
	rename -uid "F4C966FC-374B-2B3E-86C9-3C87FFF95198";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBearing3";
	rename -uid "34314AF3-7445-5A0D-14D6-80AB41FBF182";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeCompoundsImitationShellCelluloidProfile";
	rename -uid "313C1D40-A34E-9DE2-D380-BEBE104548BD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeCompoundsImitationShellCelluloidProfile0";
	rename -uid "69BDA544-9445-FE0E-9001-4ABF0FDFF626";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeCompoundsImitationShellCelluloidProfile1";
	rename -uid "0B16C71A-4346-6BC8-6683-5B91B89EB5E7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeCompoundsImitationShellCelluloidProfile2";
	rename -uid "F7824B47-E849-9857-554B-CB86021CEA93";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeCompoundsImitationShellCelluloidBodyColour";
	rename -uid "61E21908-D045-6477-3077-E9A968CEA52F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeCompoundsImitationShellCelluloidBodyColour0";
	rename -uid "CBB3EC7D-5548-F500-45D4-FB859DB3FBB8";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBodyColour1";
	rename -uid "9AAF528B-B644-E950-19C5-0D912130B99B";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBodyColour2";
	rename -uid "59B9C58B-B443-C119-5260-ED892BA003B9";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeCompoundsImitationShellCelluloidBodyColour3";
	rename -uid "195EB7F1-C244-3909-599F-1D9DF7DF2E73";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeCompoundsImitationShellCelluloidPigment";
	rename -uid "F0D1BB39-FC4B-E7C7-0FAE-AE9702FB658D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.040915199 0.0074990322 0.0056053917 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.30498731 0.051269457 0.010329823 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.73791039 0.34670407 0.056128491 ;
createNode ramp -n "TradeCompoundsImitationShellCelluloidScatter";
	rename -uid "4B8DFC2F-E545-A8E2-FAA7-BBAA6A57ECFD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34799999 0.34799999 0.34799999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.32291999 0.32291999 0.32291999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17871 0.17871 0.17871 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.139 0.139 0.139 ;
createNode aiStandardSurface -n "TradeCompoundsImitationShellCelluloid";
	rename -uid "114254FF-FE46-7AC4-FBD3-5E9BDD6300A6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.31 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5069999694824219;
	setAttr ".specular_anisotropy" 0.20499999821186066;
	setAttr ".transmission" 0.289000004529953;
	setAttr ".transmission_depth" 0.31;
	setAttr ".subsurface" 0.13699999451637268;
	setAttr ".subsurface_scale" 0.0682;
	setAttr ".coat" 0.30199998617172241;
	setAttr ".coat_roughness" 0.1182200014591217;
	setAttr ".maker" -type "string" "{\"coat\": 0.302, \"composition\": \"Coloured cellulose nitrate sheets\", \"family\": \"Natural and early industrial compounds\", \"finish\": \"Roller gloss\", \"heightCm\": 13.0, \"key\": \"CompoundsImitationShellCelluloid\", \"metalness\": 0.0, \"method\": \"pour\", \"name\": \"Imitation shell celluloid\", \"palette\": [\"391511\", \"96401a\", \"df9f43\"], \"reliefCm\": 0.0094, \"roughMax\": 0.348, \"roughMin\": 0.139, \"source\": \"\", \"specularAnisotropy\": 0.205, \"specularIOR\": 1.507, \"structure\": \"Cut-through amber and brown flow bands\", \"subsurface\": 0.137, \"thicknessCm\": 0.31, \"tools\": [\"rind4x2\", \"cord17x5\", \"fleck9x4\", \"curl83~.025\", \"pore211x163\"], \"transmission\": 0.289, \"widthCm\": 8.0}";
createNode bump2d -n "TradeCompoundsImitationShellCelluloidStrike";
	rename -uid "575F09F0-4547-BF8B-4CF2-96B28FBB67D1";
	setAttr ".bd" 0.0093999998643994331;
createNode shadingEngine -n "TradeCompoundsImitationShellCelluloidSG";
	rename -uid "1FA2004C-784B-2A56-B943-2CB71EB8495D";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo26";
	rename -uid "10A3D4B6-E443-0A5F-6100-738A50751A90";
createNode polyCube -n "polyCube26";
	rename -uid "D3675319-AB45-EF6F-1486-989FE8900CBF";
	setAttr ".w" 8;
	setAttr ".h" 0.31;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeCompoundsImitationShellCelluloidReading";
	rename -uid "B659EA93-8447-0D8E-0D6B-5C961BE97775";
	setAttr ".i1" -type "float3" 0.5765087 0.23259534 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "8DB14B58-C248-6447-0338-98A72A84A7A2";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "11955C22-D54F-B00E-5678-3E8549475756";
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
	setAttr -s 728 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 267 ".tx";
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
connectAttr "polyCube1.out" "TradeCompoundsHornBenchShape.i";
connectAttr "polyCube2.out" "TradeCompoundsBoneBenchShape.i";
connectAttr "polyCube3.out" "TradeCompoundsAntlerBenchShape.i";
connectAttr "polyCube4.out" "TradeCompoundsMotherOfPearlBenchShape.i";
connectAttr "polyCube5.out" "TradeCompoundsJetBenchShape.i";
connectAttr "polyCube6.out" "TradeCompoundsAmberBenchShape.i";
connectAttr "polyCube7.out" "TradeCompoundsCoralBenchShape.i";
connectAttr "polyCube8.out" "TradeCompoundsPearlBenchShape.i";
connectAttr "polyCube9.out" "TradeCompoundsTortoiseshellBenchShape.i";
connectAttr "polyCube10.out" "TradeCompoundsIvoryBenchShape.i";
connectAttr "polyCube11.out" "TradeCompoundsGutStringsBenchShape.i";
connectAttr "polyCube12.out" "TradeCompoundsNaturalRubberBenchShape.i";
connectAttr "polyCube13.out" "TradeCompoundsEboniteBenchShape.i";
connectAttr "polyCube14.out" "TradeCompoundsGuttaPerchaBenchShape.i";
connectAttr "polyCube15.out" "TradeCompoundsParkesineBenchShape.i";
connectAttr "polyCube16.out" "TradeCompoundsCelluloidBenchShape.i";
connectAttr "polyCube17.out" "TradeCompoundsShellacMouldingBenchShape.i";
connectAttr "polyCube18.out" "TradeCompoundsBoiledLeatherBenchShape.i";
connectAttr "polyCube19.out" "TradeCompoundsPressedCorkBenchShape.i";
connectAttr "polyCube20.out" "TradeCompoundsHardenedFibreBenchShape.i";
connectAttr "polyCube21.out" "TradeCompoundsCompositionOrnamentBenchShape.i";
connectAttr "polyCube22.out" "TradeCompoundsMarbledVulcaniteStockBenchShape.i";
connectAttr "polyCube23.out" "TradeCompoundsGuttaPerchaCableJacketBenchShape.i";
connectAttr "polyCube24.out" "TradeCompoundsPressedHornCombBackBenchShape.i";
connectAttr "polyCube25.out" "TradeCompoundsPapierMacheCarcassBenchShape.i";
connectAttr "polyCube26.out" "TradeCompoundsImitationShellCelluloidBenchShape.i"
		;
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsHornSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsBoneSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsAntlerSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsMotherOfPearlSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsJetSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsAmberSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsCoralSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsPearlSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsTortoiseshellSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsIvorySG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsGutStringsSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsNaturalRubberSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsEboniteSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsGuttaPerchaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsParkesineSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsCelluloidSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsShellacMouldingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsBoiledLeatherSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsPressedCorkSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsHardenedFibreSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsCompositionOrnamentSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsMarbledVulcaniteStockSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsGuttaPerchaCableJacketSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsPressedHornCombBackSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsPapierMacheCarcassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeCompoundsImitationShellCelluloidSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsHornSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsBoneSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsAntlerSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsMotherOfPearlSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsJetSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsAmberSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsCoralSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsPearlSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsTortoiseshellSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsIvorySG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsGutStringsSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsNaturalRubberSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsEboniteSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsGuttaPerchaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsParkesineSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsCelluloidSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsShellacMouldingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsBoiledLeatherSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsPressedCorkSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsHardenedFibreSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsCompositionOrnamentSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsMarbledVulcaniteStockSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsGuttaPerchaCableJacketSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsPressedHornCombBackSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsPapierMacheCarcassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeCompoundsImitationShellCelluloidSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "TradeCompoundsHornBodyChart.o" "TradeCompoundsHornBody.uv";
connectAttr "TradeCompoundsHornBodyChart.ofs" "TradeCompoundsHornBody.fs";
connectAttr "TradeCompoundsHornBody.ocr" "TradeCompoundsHornBodyGauge.v";
connectAttr "TradeCompoundsHornProcessLayout.o" "TradeCompoundsHornProcess.uv";
connectAttr "TradeCompoundsHornProcessLayout.ofs" "TradeCompoundsHornProcess.fs"
		;
connectAttr "TradeCompoundsHornInclusionChart.o" "TradeCompoundsHornInclusion.uv"
		;
connectAttr "TradeCompoundsHornInclusionChart.ofs" "TradeCompoundsHornInclusion.fs"
		;
connectAttr "TradeCompoundsHornInclusion.ocr" "TradeCompoundsHornInclusionGauge.v"
		;
connectAttr "TradeCompoundsHornGrainLayout.o" "TradeCompoundsHornGrain.uv";
connectAttr "TradeCompoundsHornGrainLayout.ofs" "TradeCompoundsHornGrain.fs";
connectAttr "TradeCompoundsHornEdgeChart.o" "TradeCompoundsHornEdge.uv";
connectAttr "TradeCompoundsHornEdgeChart.ofs" "TradeCompoundsHornEdge.fs";
connectAttr "TradeCompoundsHornEdge.ocr" "TradeCompoundsHornEdgeGauge.v";
connectAttr "TradeCompoundsHornBodyGauge.ocr" "TradeCompoundsHornContour.v";
connectAttr "TradeCompoundsHornContour.ocr" "TradeCompoundsHornPlies.c1r";
connectAttr "TradeCompoundsHornInclusionGauge.ocr" "TradeCompoundsHornPlies.c2r"
		;
connectAttr "TradeCompoundsHornProcess.ocr" "TradeCompoundsHornPlies.b";
connectAttr "TradeCompoundsHornStack0.o" "TradeCompoundsHornStack.i1[0]";
connectAttr "TradeCompoundsHornStack1.o" "TradeCompoundsHornStack.i1[1]";
connectAttr "TradeCompoundsHornStack2.o" "TradeCompoundsHornStack.i1[2]";
connectAttr "TradeCompoundsHornProcess.ocr" "TradeCompoundsHornStack0.i1";
connectAttr "TradeCompoundsHornContour.ocr" "TradeCompoundsHornStack1.i1";
connectAttr "TradeCompoundsHornInclusionGauge.ocr" "TradeCompoundsHornStack2.i1"
		;
connectAttr "TradeCompoundsHornGrain.ocr" "TradeCompoundsHornContact.c1r";
connectAttr "TradeCompoundsHornEdgeGauge.ocr" "TradeCompoundsHornContact.c2r";
connectAttr "TradeCompoundsHornProcess.ocr" "TradeCompoundsHornContact.b";
connectAttr "TradeCompoundsHornBearing0.o" "TradeCompoundsHornBearing.i1[0]";
connectAttr "TradeCompoundsHornBearing1.o" "TradeCompoundsHornBearing.i1[1]";
connectAttr "TradeCompoundsHornBearing2.o" "TradeCompoundsHornBearing.i1[2]";
connectAttr "TradeCompoundsHornBearing3.o" "TradeCompoundsHornBearing.i1[3]";
connectAttr "TradeCompoundsHornPlies.opr" "TradeCompoundsHornBearing0.i1";
connectAttr "TradeCompoundsHornContact.opr" "TradeCompoundsHornBearing1.i1";
connectAttr "TradeCompoundsHornEdgeGauge.ocr" "TradeCompoundsHornBearing2.i1";
connectAttr "TradeCompoundsHornInclusionGauge.ocr" "TradeCompoundsHornBearing3.i1"
		;
connectAttr "TradeCompoundsHornProfile0.o" "TradeCompoundsHornProfile.i1[0]";
connectAttr "TradeCompoundsHornProfile1.o" "TradeCompoundsHornProfile.i1[1]";
connectAttr "TradeCompoundsHornProfile2.o" "TradeCompoundsHornProfile.i1[2]";
connectAttr "TradeCompoundsHornPlies.opr" "TradeCompoundsHornProfile0.i1";
connectAttr "TradeCompoundsHornContact.opr" "TradeCompoundsHornProfile1.i1";
connectAttr "TradeCompoundsHornGrain.ocr" "TradeCompoundsHornProfile2.i1";
connectAttr "TradeCompoundsHornBodyColour0.o" "TradeCompoundsHornBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsHornBodyColour1.o" "TradeCompoundsHornBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsHornBodyColour2.o" "TradeCompoundsHornBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsHornBodyColour3.o" "TradeCompoundsHornBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsHornStack.o1" "TradeCompoundsHornBodyColour0.i1";
connectAttr "TradeCompoundsHornProcess.ocr" "TradeCompoundsHornBodyColour1.i1";
connectAttr "TradeCompoundsHornContact.opr" "TradeCompoundsHornBodyColour2.i1";
connectAttr "TradeCompoundsHornEdgeGauge.ocr" "TradeCompoundsHornBodyColour3.i1"
		;
connectAttr "TradeCompoundsHornBodyColour.o1" "TradeCompoundsHornPigment.v";
connectAttr "TradeCompoundsHornBearing.o1" "TradeCompoundsHornScatter.v";
connectAttr "TradeCompoundsHornPigment.oc" "TradeCompoundsHorn.transmission_color"
		;
connectAttr "TradeCompoundsHornPigment.oc" "TradeCompoundsHorn.subsurface_color"
		;
connectAttr "TradeCompoundsHornPigment.oc" "TradeCompoundsHorn.base_color";
connectAttr "TradeCompoundsHornScatter.ocr" "TradeCompoundsHorn.specular_roughness"
		;
connectAttr "TradeCompoundsHornStrike.o" "TradeCompoundsHorn.n";
connectAttr "TradeCompoundsHornProfile.o1" "TradeCompoundsHornStrike.bv";
connectAttr "TradeCompoundsHorn.out" "TradeCompoundsHornSG.ss";
connectAttr "TradeCompoundsHornBenchShape.iog" "TradeCompoundsHornSG.dsm" -na;
connectAttr "TradeCompoundsHornSG.msg" "materialInfo1.sg";
connectAttr "TradeCompoundsHornProfile.o1" "TradeCompoundsHornReading.i1x";
connectAttr "TradeCompoundsHornScatter.ocr" "TradeCompoundsHornReading.i1y";
connectAttr "TradeCompoundsBoneBodyChart.o" "TradeCompoundsBoneBody.uv";
connectAttr "TradeCompoundsBoneBodyChart.ofs" "TradeCompoundsBoneBody.fs";
connectAttr "TradeCompoundsBoneBody.ocr" "TradeCompoundsBoneBodyGauge.v";
connectAttr "TradeCompoundsBoneProcessChart.o" "TradeCompoundsBoneProcess.uv";
connectAttr "TradeCompoundsBoneProcessChart.ofs" "TradeCompoundsBoneProcess.fs";
connectAttr "TradeCompoundsBoneProcess.ocr" "TradeCompoundsBoneProcessGauge.v";
connectAttr "TradeCompoundsBoneInclusionChart.o" "TradeCompoundsBoneInclusion.uv"
		;
connectAttr "TradeCompoundsBoneInclusionChart.ofs" "TradeCompoundsBoneInclusion.fs"
		;
connectAttr "TradeCompoundsBoneInclusion.ocr" "TradeCompoundsBoneInclusionGauge.v"
		;
connectAttr "TradeCompoundsBoneGrainLayout.o" "TradeCompoundsBoneGrain.uv";
connectAttr "TradeCompoundsBoneGrainLayout.ofs" "TradeCompoundsBoneGrain.fs";
connectAttr "TradeCompoundsBoneEdgeChart.o" "TradeCompoundsBoneEdge.uv";
connectAttr "TradeCompoundsBoneEdgeChart.ofs" "TradeCompoundsBoneEdge.fs";
connectAttr "TradeCompoundsBoneEdge.ocr" "TradeCompoundsBoneEdgeGauge.v";
connectAttr "TradeCompoundsBonePores0.o" "TradeCompoundsBonePores.i1[0]";
connectAttr "TradeCompoundsBonePores1.o" "TradeCompoundsBonePores.i1[1]";
connectAttr "TradeCompoundsBonePores2.o" "TradeCompoundsBonePores.i1[2]";
connectAttr "TradeCompoundsBoneBodyGauge.ocr" "TradeCompoundsBonePores0.i1";
connectAttr "TradeCompoundsBoneProcessGauge.ocr" "TradeCompoundsBonePores1.i1";
connectAttr "TradeCompoundsBoneInclusionGauge.ocr" "TradeCompoundsBonePores2.i1"
		;
connectAttr "TradeCompoundsBoneBodyGauge.ocr" "TradeCompoundsBoneRay.c1r";
connectAttr "TradeCompoundsBoneProcessGauge.ocr" "TradeCompoundsBoneRay.c2r";
connectAttr "TradeCompoundsBoneInclusionGauge.ocr" "TradeCompoundsBoneRay.b";
connectAttr "TradeCompoundsBoneGrain.ocr" "TradeCompoundsBoneContact.c1r";
connectAttr "TradeCompoundsBoneEdgeGauge.ocr" "TradeCompoundsBoneContact.c2r";
connectAttr "TradeCompoundsBoneProcessGauge.ocr" "TradeCompoundsBoneContact.b";
connectAttr "TradeCompoundsBoneBearing0.o" "TradeCompoundsBoneBearing.i1[0]";
connectAttr "TradeCompoundsBoneBearing1.o" "TradeCompoundsBoneBearing.i1[1]";
connectAttr "TradeCompoundsBoneBearing2.o" "TradeCompoundsBoneBearing.i1[2]";
connectAttr "TradeCompoundsBoneBearing3.o" "TradeCompoundsBoneBearing.i1[3]";
connectAttr "TradeCompoundsBonePores.o1" "TradeCompoundsBoneBearing0.i1";
connectAttr "TradeCompoundsBoneContact.opr" "TradeCompoundsBoneBearing1.i1";
connectAttr "TradeCompoundsBoneEdgeGauge.ocr" "TradeCompoundsBoneBearing2.i1";
connectAttr "TradeCompoundsBoneInclusionGauge.ocr" "TradeCompoundsBoneBearing3.i1"
		;
connectAttr "TradeCompoundsBoneProfile0.o" "TradeCompoundsBoneProfile.i1[0]";
connectAttr "TradeCompoundsBoneProfile1.o" "TradeCompoundsBoneProfile.i1[1]";
connectAttr "TradeCompoundsBoneProfile2.o" "TradeCompoundsBoneProfile.i1[2]";
connectAttr "TradeCompoundsBonePores.o1" "TradeCompoundsBoneProfile0.i1";
connectAttr "TradeCompoundsBoneContact.opr" "TradeCompoundsBoneProfile1.i1";
connectAttr "TradeCompoundsBoneGrain.ocr" "TradeCompoundsBoneProfile2.i1";
connectAttr "TradeCompoundsBoneBodyColour0.o" "TradeCompoundsBoneBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsBoneBodyColour1.o" "TradeCompoundsBoneBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsBoneBodyColour2.o" "TradeCompoundsBoneBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsBoneBodyColour3.o" "TradeCompoundsBoneBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsBoneRay.opr" "TradeCompoundsBoneBodyColour0.i1";
connectAttr "TradeCompoundsBoneProcessGauge.ocr" "TradeCompoundsBoneBodyColour1.i1"
		;
connectAttr "TradeCompoundsBoneContact.opr" "TradeCompoundsBoneBodyColour2.i1";
connectAttr "TradeCompoundsBoneEdgeGauge.ocr" "TradeCompoundsBoneBodyColour3.i1"
		;
connectAttr "TradeCompoundsBoneBodyColour.o1" "TradeCompoundsBonePigment.v";
connectAttr "TradeCompoundsBoneBearing.o1" "TradeCompoundsBoneScatter.v";
connectAttr "TradeCompoundsBonePigment.oc" "TradeCompoundsBone.transmission_color"
		;
connectAttr "TradeCompoundsBonePigment.oc" "TradeCompoundsBone.subsurface_color"
		;
connectAttr "TradeCompoundsBonePigment.oc" "TradeCompoundsBone.base_color";
connectAttr "TradeCompoundsBoneScatter.ocr" "TradeCompoundsBone.specular_roughness"
		;
connectAttr "TradeCompoundsBoneStrike.o" "TradeCompoundsBone.n";
connectAttr "TradeCompoundsBoneProfile.o1" "TradeCompoundsBoneStrike.bv";
connectAttr "TradeCompoundsBone.out" "TradeCompoundsBoneSG.ss";
connectAttr "TradeCompoundsBoneBenchShape.iog" "TradeCompoundsBoneSG.dsm" -na;
connectAttr "TradeCompoundsBoneSG.msg" "materialInfo2.sg";
connectAttr "TradeCompoundsBoneProfile.o1" "TradeCompoundsBoneReading.i1x";
connectAttr "TradeCompoundsBoneScatter.ocr" "TradeCompoundsBoneReading.i1y";
connectAttr "TradeCompoundsAntlerBodyLayout.o" "TradeCompoundsAntlerBody.uv";
connectAttr "TradeCompoundsAntlerBodyLayout.ofs" "TradeCompoundsAntlerBody.fs";
connectAttr "TradeCompoundsAntlerProcessChart.o" "TradeCompoundsAntlerProcess.uv"
		;
connectAttr "TradeCompoundsAntlerProcessChart.ofs" "TradeCompoundsAntlerProcess.fs"
		;
connectAttr "TradeCompoundsAntlerProcess.ocr" "TradeCompoundsAntlerProcessGauge.v"
		;
connectAttr "TradeCompoundsAntlerInclusionChart.o" "TradeCompoundsAntlerInclusion.uv"
		;
connectAttr "TradeCompoundsAntlerInclusionChart.ofs" "TradeCompoundsAntlerInclusion.fs"
		;
connectAttr "TradeCompoundsAntlerInclusion.ocr" "TradeCompoundsAntlerInclusionGauge.v"
		;
connectAttr "TradeCompoundsAntlerGrainLayout.o" "TradeCompoundsAntlerGrain.uv";
connectAttr "TradeCompoundsAntlerGrainLayout.ofs" "TradeCompoundsAntlerGrain.fs"
		;
connectAttr "TradeCompoundsAntlerEdgeChart.o" "TradeCompoundsAntlerEdge.uv";
connectAttr "TradeCompoundsAntlerEdgeChart.ofs" "TradeCompoundsAntlerEdge.fs";
connectAttr "TradeCompoundsAntlerEdge.ocr" "TradeCompoundsAntlerEdgeGauge.v";
connectAttr "TradeCompoundsAntlerChill0.o" "TradeCompoundsAntlerChill.i1[0]";
connectAttr "TradeCompoundsAntlerChill1.o" "TradeCompoundsAntlerChill.i1[1]";
connectAttr "TradeCompoundsAntlerBody.ocr" "TradeCompoundsAntlerChill0.i1";
connectAttr "TradeCompoundsAntlerInclusionGauge.ocr" "TradeCompoundsAntlerChill1.i1"
		;
connectAttr "TradeCompoundsAntlerChill.o1" "TradeCompoundsAntlerGas.c1r";
connectAttr "TradeCompoundsAntlerProcessGauge.ocr" "TradeCompoundsAntlerGas.c2r"
		;
connectAttr "TradeCompoundsAntlerInclusionGauge.ocr" "TradeCompoundsAntlerGas.b"
		;
connectAttr "TradeCompoundsAntlerMelt0.o" "TradeCompoundsAntlerMelt.i1[0]";
connectAttr "TradeCompoundsAntlerMelt1.o" "TradeCompoundsAntlerMelt.i1[1]";
connectAttr "TradeCompoundsAntlerMelt2.o" "TradeCompoundsAntlerMelt.i1[2]";
connectAttr "TradeCompoundsAntlerBody.ocr" "TradeCompoundsAntlerMelt0.i1";
connectAttr "TradeCompoundsAntlerProcessGauge.ocr" "TradeCompoundsAntlerMelt1.i1"
		;
connectAttr "TradeCompoundsAntlerInclusionGauge.ocr" "TradeCompoundsAntlerMelt2.i1"
		;
connectAttr "TradeCompoundsAntlerGrain.ocr" "TradeCompoundsAntlerContact.c1r";
connectAttr "TradeCompoundsAntlerEdgeGauge.ocr" "TradeCompoundsAntlerContact.c2r"
		;
connectAttr "TradeCompoundsAntlerProcessGauge.ocr" "TradeCompoundsAntlerContact.b"
		;
connectAttr "TradeCompoundsAntlerBearing0.o" "TradeCompoundsAntlerBearing.i1[0]"
		;
connectAttr "TradeCompoundsAntlerBearing1.o" "TradeCompoundsAntlerBearing.i1[1]"
		;
connectAttr "TradeCompoundsAntlerBearing2.o" "TradeCompoundsAntlerBearing.i1[2]"
		;
connectAttr "TradeCompoundsAntlerBearing3.o" "TradeCompoundsAntlerBearing.i1[3]"
		;
connectAttr "TradeCompoundsAntlerGas.opr" "TradeCompoundsAntlerBearing0.i1";
connectAttr "TradeCompoundsAntlerContact.opr" "TradeCompoundsAntlerBearing1.i1";
connectAttr "TradeCompoundsAntlerEdgeGauge.ocr" "TradeCompoundsAntlerBearing2.i1"
		;
connectAttr "TradeCompoundsAntlerInclusionGauge.ocr" "TradeCompoundsAntlerBearing3.i1"
		;
connectAttr "TradeCompoundsAntlerProfile0.o" "TradeCompoundsAntlerProfile.i1[0]"
		;
connectAttr "TradeCompoundsAntlerProfile1.o" "TradeCompoundsAntlerProfile.i1[1]"
		;
connectAttr "TradeCompoundsAntlerProfile2.o" "TradeCompoundsAntlerProfile.i1[2]"
		;
connectAttr "TradeCompoundsAntlerGas.opr" "TradeCompoundsAntlerProfile0.i1";
connectAttr "TradeCompoundsAntlerContact.opr" "TradeCompoundsAntlerProfile1.i1";
connectAttr "TradeCompoundsAntlerGrain.ocr" "TradeCompoundsAntlerProfile2.i1";
connectAttr "TradeCompoundsAntlerBodyColour0.o" "TradeCompoundsAntlerBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsAntlerBodyColour1.o" "TradeCompoundsAntlerBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsAntlerBodyColour2.o" "TradeCompoundsAntlerBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsAntlerBodyColour3.o" "TradeCompoundsAntlerBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsAntlerMelt.o1" "TradeCompoundsAntlerBodyColour0.i1";
connectAttr "TradeCompoundsAntlerProcessGauge.ocr" "TradeCompoundsAntlerBodyColour1.i1"
		;
connectAttr "TradeCompoundsAntlerContact.opr" "TradeCompoundsAntlerBodyColour2.i1"
		;
connectAttr "TradeCompoundsAntlerEdgeGauge.ocr" "TradeCompoundsAntlerBodyColour3.i1"
		;
connectAttr "TradeCompoundsAntlerBodyColour.o1" "TradeCompoundsAntlerPigment.v";
connectAttr "TradeCompoundsAntlerBearing.o1" "TradeCompoundsAntlerScatter.v";
connectAttr "TradeCompoundsAntlerPigment.oc" "TradeCompoundsAntler.subsurface_color"
		;
connectAttr "TradeCompoundsAntlerPigment.oc" "TradeCompoundsAntler.base_color";
connectAttr "TradeCompoundsAntlerScatter.ocr" "TradeCompoundsAntler.specular_roughness"
		;
connectAttr "TradeCompoundsAntlerStrike.o" "TradeCompoundsAntler.n";
connectAttr "TradeCompoundsAntlerProfile.o1" "TradeCompoundsAntlerStrike.bv";
connectAttr "TradeCompoundsAntler.out" "TradeCompoundsAntlerSG.ss";
connectAttr "TradeCompoundsAntlerBenchShape.iog" "TradeCompoundsAntlerSG.dsm" -na
		;
connectAttr "TradeCompoundsAntlerSG.msg" "materialInfo3.sg";
connectAttr "TradeCompoundsAntlerProfile.o1" "TradeCompoundsAntlerReading.i1x";
connectAttr "TradeCompoundsAntlerScatter.ocr" "TradeCompoundsAntlerReading.i1y";
connectAttr "TradeCompoundsMotherOfPearlBodyLayout.o" "TradeCompoundsMotherOfPearlBody.uv"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyLayout.ofs" "TradeCompoundsMotherOfPearlBody.fs"
		;
connectAttr "TradeCompoundsMotherOfPearlProcessLayout.o" "TradeCompoundsMotherOfPearlProcess.uv"
		;
connectAttr "TradeCompoundsMotherOfPearlProcessLayout.ofs" "TradeCompoundsMotherOfPearlProcess.fs"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusionChart.o" "TradeCompoundsMotherOfPearlInclusion.uv"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusionChart.ofs" "TradeCompoundsMotherOfPearlInclusion.fs"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusion.ocr" "TradeCompoundsMotherOfPearlInclusionGauge.v"
		;
connectAttr "TradeCompoundsMotherOfPearlGrainLayout.o" "TradeCompoundsMotherOfPearlGrain.uv"
		;
connectAttr "TradeCompoundsMotherOfPearlGrainLayout.ofs" "TradeCompoundsMotherOfPearlGrain.fs"
		;
connectAttr "TradeCompoundsMotherOfPearlEdgeChart.o" "TradeCompoundsMotherOfPearlEdge.uv"
		;
connectAttr "TradeCompoundsMotherOfPearlEdgeChart.ofs" "TradeCompoundsMotherOfPearlEdge.fs"
		;
connectAttr "TradeCompoundsMotherOfPearlEdge.ocr" "TradeCompoundsMotherOfPearlEdgeGauge.v"
		;
connectAttr "TradeCompoundsMotherOfPearlBody.ocr" "TradeCompoundsMotherOfPearlContour.v"
		;
connectAttr "TradeCompoundsMotherOfPearlContour.ocr" "TradeCompoundsMotherOfPearlPlies.c1r"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusionGauge.ocr" "TradeCompoundsMotherOfPearlPlies.c2r"
		;
connectAttr "TradeCompoundsMotherOfPearlProcess.ocr" "TradeCompoundsMotherOfPearlPlies.b"
		;
connectAttr "TradeCompoundsMotherOfPearlStack0.o" "TradeCompoundsMotherOfPearlStack.i1[0]"
		;
connectAttr "TradeCompoundsMotherOfPearlStack1.o" "TradeCompoundsMotherOfPearlStack.i1[1]"
		;
connectAttr "TradeCompoundsMotherOfPearlStack2.o" "TradeCompoundsMotherOfPearlStack.i1[2]"
		;
connectAttr "TradeCompoundsMotherOfPearlProcess.ocr" "TradeCompoundsMotherOfPearlStack0.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlContour.ocr" "TradeCompoundsMotherOfPearlStack1.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusionGauge.ocr" "TradeCompoundsMotherOfPearlStack2.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlGrain.ocr" "TradeCompoundsMotherOfPearlContact.c1r"
		;
connectAttr "TradeCompoundsMotherOfPearlEdgeGauge.ocr" "TradeCompoundsMotherOfPearlContact.c2r"
		;
connectAttr "TradeCompoundsMotherOfPearlProcess.ocr" "TradeCompoundsMotherOfPearlContact.b"
		;
connectAttr "TradeCompoundsMotherOfPearlBearing0.o" "TradeCompoundsMotherOfPearlBearing.i1[0]"
		;
connectAttr "TradeCompoundsMotherOfPearlBearing1.o" "TradeCompoundsMotherOfPearlBearing.i1[1]"
		;
connectAttr "TradeCompoundsMotherOfPearlBearing2.o" "TradeCompoundsMotherOfPearlBearing.i1[2]"
		;
connectAttr "TradeCompoundsMotherOfPearlBearing3.o" "TradeCompoundsMotherOfPearlBearing.i1[3]"
		;
connectAttr "TradeCompoundsMotherOfPearlPlies.opr" "TradeCompoundsMotherOfPearlBearing0.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlContact.opr" "TradeCompoundsMotherOfPearlBearing1.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlEdgeGauge.ocr" "TradeCompoundsMotherOfPearlBearing2.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlInclusionGauge.ocr" "TradeCompoundsMotherOfPearlBearing3.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlProfile0.o" "TradeCompoundsMotherOfPearlProfile.i1[0]"
		;
connectAttr "TradeCompoundsMotherOfPearlProfile1.o" "TradeCompoundsMotherOfPearlProfile.i1[1]"
		;
connectAttr "TradeCompoundsMotherOfPearlProfile2.o" "TradeCompoundsMotherOfPearlProfile.i1[2]"
		;
connectAttr "TradeCompoundsMotherOfPearlPlies.opr" "TradeCompoundsMotherOfPearlProfile0.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlContact.opr" "TradeCompoundsMotherOfPearlProfile1.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlGrain.ocr" "TradeCompoundsMotherOfPearlProfile2.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyColour0.o" "TradeCompoundsMotherOfPearlBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyColour1.o" "TradeCompoundsMotherOfPearlBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyColour2.o" "TradeCompoundsMotherOfPearlBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyColour3.o" "TradeCompoundsMotherOfPearlBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsMotherOfPearlStack.o1" "TradeCompoundsMotherOfPearlBodyColour0.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlProcess.ocr" "TradeCompoundsMotherOfPearlBodyColour1.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlContact.opr" "TradeCompoundsMotherOfPearlBodyColour2.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlEdgeGauge.ocr" "TradeCompoundsMotherOfPearlBodyColour3.i1"
		;
connectAttr "TradeCompoundsMotherOfPearlBodyColour.o1" "TradeCompoundsMotherOfPearlPigment.v"
		;
connectAttr "TradeCompoundsMotherOfPearlBearing.o1" "TradeCompoundsMotherOfPearlScatter.v"
		;
connectAttr "TradeCompoundsMotherOfPearlPigment.oc" "TradeCompoundsMotherOfPearl.transmission_color"
		;
connectAttr "TradeCompoundsMotherOfPearlPigment.oc" "TradeCompoundsMotherOfPearl.subsurface_color"
		;
connectAttr "TradeCompoundsMotherOfPearlPigment.oc" "TradeCompoundsMotherOfPearl.base_color"
		;
connectAttr "TradeCompoundsMotherOfPearlScatter.ocr" "TradeCompoundsMotherOfPearl.specular_roughness"
		;
connectAttr "TradeCompoundsMotherOfPearlStrike.o" "TradeCompoundsMotherOfPearl.n"
		;
connectAttr "TradeCompoundsMotherOfPearlProfile.o1" "TradeCompoundsMotherOfPearlStrike.bv"
		;
connectAttr "TradeCompoundsMotherOfPearl.out" "TradeCompoundsMotherOfPearlSG.ss"
		;
connectAttr "TradeCompoundsMotherOfPearlBenchShape.iog" "TradeCompoundsMotherOfPearlSG.dsm"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlSG.msg" "materialInfo4.sg";
connectAttr "TradeCompoundsMotherOfPearlProfile.o1" "TradeCompoundsMotherOfPearlReading.i1x"
		;
connectAttr "TradeCompoundsMotherOfPearlScatter.ocr" "TradeCompoundsMotherOfPearlReading.i1y"
		;
connectAttr "TradeCompoundsJetBodyLayout.o" "TradeCompoundsJetBody.uv";
connectAttr "TradeCompoundsJetBodyLayout.ofs" "TradeCompoundsJetBody.fs";
connectAttr "TradeCompoundsJetProcessLayout.o" "TradeCompoundsJetProcess.uv";
connectAttr "TradeCompoundsJetProcessLayout.ofs" "TradeCompoundsJetProcess.fs";
connectAttr "TradeCompoundsJetInclusionChart.o" "TradeCompoundsJetInclusion.uv";
connectAttr "TradeCompoundsJetInclusionChart.ofs" "TradeCompoundsJetInclusion.fs"
		;
connectAttr "TradeCompoundsJetInclusion.ocr" "TradeCompoundsJetInclusionGauge.v"
		;
connectAttr "TradeCompoundsJetGrainLayout.o" "TradeCompoundsJetGrain.uv";
connectAttr "TradeCompoundsJetGrainLayout.ofs" "TradeCompoundsJetGrain.fs";
connectAttr "TradeCompoundsJetEdgeChart.o" "TradeCompoundsJetEdge.uv";
connectAttr "TradeCompoundsJetEdgeChart.ofs" "TradeCompoundsJetEdge.fs";
connectAttr "TradeCompoundsJetEdge.ocr" "TradeCompoundsJetEdgeGauge.v";
connectAttr "TradeCompoundsJetProcess.ocr" "TradeCompoundsJetPolisher.v";
connectAttr "TradeCompoundsJetFacet0.o" "TradeCompoundsJetFacet.i1[0]";
connectAttr "TradeCompoundsJetFacet1.o" "TradeCompoundsJetFacet.i1[1]";
connectAttr "TradeCompoundsJetFacet2.o" "TradeCompoundsJetFacet.i1[2]";
connectAttr "TradeCompoundsJetBody.ocr" "TradeCompoundsJetFacet0.i1";
connectAttr "TradeCompoundsJetPolisher.ocr" "TradeCompoundsJetFacet1.i1";
connectAttr "TradeCompoundsJetInclusionGauge.ocr" "TradeCompoundsJetFacet2.i1";
connectAttr "TradeCompoundsJetPolisher.ocr" "TradeCompoundsJetGleam.c1r";
connectAttr "TradeCompoundsJetInclusionGauge.ocr" "TradeCompoundsJetGleam.c2r";
connectAttr "TradeCompoundsJetBody.ocr" "TradeCompoundsJetGleam.b";
connectAttr "TradeCompoundsJetGrain.ocr" "TradeCompoundsJetContact.c1r";
connectAttr "TradeCompoundsJetEdgeGauge.ocr" "TradeCompoundsJetContact.c2r";
connectAttr "TradeCompoundsJetProcess.ocr" "TradeCompoundsJetContact.b";
connectAttr "TradeCompoundsJetBearing0.o" "TradeCompoundsJetBearing.i1[0]";
connectAttr "TradeCompoundsJetBearing1.o" "TradeCompoundsJetBearing.i1[1]";
connectAttr "TradeCompoundsJetBearing2.o" "TradeCompoundsJetBearing.i1[2]";
connectAttr "TradeCompoundsJetBearing3.o" "TradeCompoundsJetBearing.i1[3]";
connectAttr "TradeCompoundsJetFacet.o1" "TradeCompoundsJetBearing0.i1";
connectAttr "TradeCompoundsJetContact.opr" "TradeCompoundsJetBearing1.i1";
connectAttr "TradeCompoundsJetEdgeGauge.ocr" "TradeCompoundsJetBearing2.i1";
connectAttr "TradeCompoundsJetInclusionGauge.ocr" "TradeCompoundsJetBearing3.i1"
		;
connectAttr "TradeCompoundsJetProfile0.o" "TradeCompoundsJetProfile.i1[0]";
connectAttr "TradeCompoundsJetProfile1.o" "TradeCompoundsJetProfile.i1[1]";
connectAttr "TradeCompoundsJetProfile2.o" "TradeCompoundsJetProfile.i1[2]";
connectAttr "TradeCompoundsJetFacet.o1" "TradeCompoundsJetProfile0.i1";
connectAttr "TradeCompoundsJetContact.opr" "TradeCompoundsJetProfile1.i1";
connectAttr "TradeCompoundsJetGrain.ocr" "TradeCompoundsJetProfile2.i1";
connectAttr "TradeCompoundsJetBodyColour0.o" "TradeCompoundsJetBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsJetBodyColour1.o" "TradeCompoundsJetBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsJetBodyColour2.o" "TradeCompoundsJetBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsJetBodyColour3.o" "TradeCompoundsJetBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsJetGleam.opr" "TradeCompoundsJetBodyColour0.i1";
connectAttr "TradeCompoundsJetProcess.ocr" "TradeCompoundsJetBodyColour1.i1";
connectAttr "TradeCompoundsJetContact.opr" "TradeCompoundsJetBodyColour2.i1";
connectAttr "TradeCompoundsJetEdgeGauge.ocr" "TradeCompoundsJetBodyColour3.i1";
connectAttr "TradeCompoundsJetBodyColour.o1" "TradeCompoundsJetPigment.v";
connectAttr "TradeCompoundsJetBearing.o1" "TradeCompoundsJetScatter.v";
connectAttr "TradeCompoundsJetPigment.oc" "TradeCompoundsJet.base_color";
connectAttr "TradeCompoundsJetScatter.ocr" "TradeCompoundsJet.specular_roughness"
		;
connectAttr "TradeCompoundsJetStrike.o" "TradeCompoundsJet.n";
connectAttr "TradeCompoundsJetProfile.o1" "TradeCompoundsJetStrike.bv";
connectAttr "TradeCompoundsJet.out" "TradeCompoundsJetSG.ss";
connectAttr "TradeCompoundsJetBenchShape.iog" "TradeCompoundsJetSG.dsm" -na;
connectAttr "TradeCompoundsJetSG.msg" "materialInfo5.sg";
connectAttr "TradeCompoundsJetProfile.o1" "TradeCompoundsJetReading.i1x";
connectAttr "TradeCompoundsJetScatter.ocr" "TradeCompoundsJetReading.i1y";
connectAttr "TradeCompoundsAmberBodyLayout.o" "TradeCompoundsAmberBody.uv";
connectAttr "TradeCompoundsAmberBodyLayout.ofs" "TradeCompoundsAmberBody.fs";
connectAttr "TradeCompoundsAmberProcessChart.o" "TradeCompoundsAmberProcess.uv";
connectAttr "TradeCompoundsAmberProcessChart.ofs" "TradeCompoundsAmberProcess.fs"
		;
connectAttr "TradeCompoundsAmberProcess.ocr" "TradeCompoundsAmberProcessGauge.v"
		;
connectAttr "TradeCompoundsAmberInclusionChart.o" "TradeCompoundsAmberInclusion.uv"
		;
connectAttr "TradeCompoundsAmberInclusionChart.ofs" "TradeCompoundsAmberInclusion.fs"
		;
connectAttr "TradeCompoundsAmberInclusion.ocr" "TradeCompoundsAmberInclusionGauge.v"
		;
connectAttr "TradeCompoundsAmberGrainChart.o" "TradeCompoundsAmberGrain.uv";
connectAttr "TradeCompoundsAmberGrainChart.ofs" "TradeCompoundsAmberGrain.fs";
connectAttr "TradeCompoundsAmberGrain.ocr" "TradeCompoundsAmberGrainGauge.v";
connectAttr "TradeCompoundsAmberEdgeChart.o" "TradeCompoundsAmberEdge.uv";
connectAttr "TradeCompoundsAmberEdgeChart.ofs" "TradeCompoundsAmberEdge.fs";
connectAttr "TradeCompoundsAmberEdge.ocr" "TradeCompoundsAmberEdgeGauge.v";
connectAttr "TradeCompoundsAmberChill0.o" "TradeCompoundsAmberChill.i1[0]";
connectAttr "TradeCompoundsAmberChill1.o" "TradeCompoundsAmberChill.i1[1]";
connectAttr "TradeCompoundsAmberBody.ocr" "TradeCompoundsAmberChill0.i1";
connectAttr "TradeCompoundsAmberInclusionGauge.ocr" "TradeCompoundsAmberChill1.i1"
		;
connectAttr "TradeCompoundsAmberChill.o1" "TradeCompoundsAmberGas.c1r";
connectAttr "TradeCompoundsAmberProcessGauge.ocr" "TradeCompoundsAmberGas.c2r";
connectAttr "TradeCompoundsAmberInclusionGauge.ocr" "TradeCompoundsAmberGas.b";
connectAttr "TradeCompoundsAmberMelt0.o" "TradeCompoundsAmberMelt.i1[0]";
connectAttr "TradeCompoundsAmberMelt1.o" "TradeCompoundsAmberMelt.i1[1]";
connectAttr "TradeCompoundsAmberMelt2.o" "TradeCompoundsAmberMelt.i1[2]";
connectAttr "TradeCompoundsAmberBody.ocr" "TradeCompoundsAmberMelt0.i1";
connectAttr "TradeCompoundsAmberProcessGauge.ocr" "TradeCompoundsAmberMelt1.i1";
connectAttr "TradeCompoundsAmberInclusionGauge.ocr" "TradeCompoundsAmberMelt2.i1"
		;
connectAttr "TradeCompoundsAmberGrainGauge.ocr" "TradeCompoundsAmberContact.c1r"
		;
connectAttr "TradeCompoundsAmberEdgeGauge.ocr" "TradeCompoundsAmberContact.c2r";
connectAttr "TradeCompoundsAmberProcessGauge.ocr" "TradeCompoundsAmberContact.b"
		;
connectAttr "TradeCompoundsAmberBearing0.o" "TradeCompoundsAmberBearing.i1[0]";
connectAttr "TradeCompoundsAmberBearing1.o" "TradeCompoundsAmberBearing.i1[1]";
connectAttr "TradeCompoundsAmberBearing2.o" "TradeCompoundsAmberBearing.i1[2]";
connectAttr "TradeCompoundsAmberBearing3.o" "TradeCompoundsAmberBearing.i1[3]";
connectAttr "TradeCompoundsAmberGas.opr" "TradeCompoundsAmberBearing0.i1";
connectAttr "TradeCompoundsAmberContact.opr" "TradeCompoundsAmberBearing1.i1";
connectAttr "TradeCompoundsAmberEdgeGauge.ocr" "TradeCompoundsAmberBearing2.i1";
connectAttr "TradeCompoundsAmberInclusionGauge.ocr" "TradeCompoundsAmberBearing3.i1"
		;
connectAttr "TradeCompoundsAmberProfile0.o" "TradeCompoundsAmberProfile.i1[0]";
connectAttr "TradeCompoundsAmberProfile1.o" "TradeCompoundsAmberProfile.i1[1]";
connectAttr "TradeCompoundsAmberProfile2.o" "TradeCompoundsAmberProfile.i1[2]";
connectAttr "TradeCompoundsAmberGas.opr" "TradeCompoundsAmberProfile0.i1";
connectAttr "TradeCompoundsAmberContact.opr" "TradeCompoundsAmberProfile1.i1";
connectAttr "TradeCompoundsAmberGrainGauge.ocr" "TradeCompoundsAmberProfile2.i1"
		;
connectAttr "TradeCompoundsAmberBodyColour0.o" "TradeCompoundsAmberBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsAmberBodyColour1.o" "TradeCompoundsAmberBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsAmberBodyColour2.o" "TradeCompoundsAmberBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsAmberBodyColour3.o" "TradeCompoundsAmberBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsAmberMelt.o1" "TradeCompoundsAmberBodyColour0.i1";
connectAttr "TradeCompoundsAmberProcessGauge.ocr" "TradeCompoundsAmberBodyColour1.i1"
		;
connectAttr "TradeCompoundsAmberContact.opr" "TradeCompoundsAmberBodyColour2.i1"
		;
connectAttr "TradeCompoundsAmberEdgeGauge.ocr" "TradeCompoundsAmberBodyColour3.i1"
		;
connectAttr "TradeCompoundsAmberBodyColour.o1" "TradeCompoundsAmberPigment.v";
connectAttr "TradeCompoundsAmberBearing.o1" "TradeCompoundsAmberScatter.v";
connectAttr "TradeCompoundsAmberPigment.oc" "TradeCompoundsAmber.transmission_color"
		;
connectAttr "TradeCompoundsAmberPigment.oc" "TradeCompoundsAmber.subsurface_color"
		;
connectAttr "TradeCompoundsAmberPigment.oc" "TradeCompoundsAmber.base_color";
connectAttr "TradeCompoundsAmberScatter.ocr" "TradeCompoundsAmber.specular_roughness"
		;
connectAttr "TradeCompoundsAmberStrike.o" "TradeCompoundsAmber.n";
connectAttr "TradeCompoundsAmberProfile.o1" "TradeCompoundsAmberStrike.bv";
connectAttr "TradeCompoundsAmber.out" "TradeCompoundsAmberSG.ss";
connectAttr "TradeCompoundsAmberBenchShape.iog" "TradeCompoundsAmberSG.dsm" -na;
connectAttr "TradeCompoundsAmberSG.msg" "materialInfo6.sg";
connectAttr "TradeCompoundsAmberProfile.o1" "TradeCompoundsAmberReading.i1x";
connectAttr "TradeCompoundsAmberScatter.ocr" "TradeCompoundsAmberReading.i1y";
connectAttr "TradeCompoundsCoralBodyLayout.o" "TradeCompoundsCoralBody.uv";
connectAttr "TradeCompoundsCoralBodyLayout.ofs" "TradeCompoundsCoralBody.fs";
connectAttr "TradeCompoundsCoralProcessLayout.o" "TradeCompoundsCoralProcess.uv"
		;
connectAttr "TradeCompoundsCoralProcessLayout.ofs" "TradeCompoundsCoralProcess.fs"
		;
connectAttr "TradeCompoundsCoralInclusionChart.o" "TradeCompoundsCoralInclusion.uv"
		;
connectAttr "TradeCompoundsCoralInclusionChart.ofs" "TradeCompoundsCoralInclusion.fs"
		;
connectAttr "TradeCompoundsCoralInclusion.ocr" "TradeCompoundsCoralInclusionGauge.v"
		;
connectAttr "TradeCompoundsCoralGrainLayout.o" "TradeCompoundsCoralGrain.uv";
connectAttr "TradeCompoundsCoralGrainLayout.ofs" "TradeCompoundsCoralGrain.fs";
connectAttr "TradeCompoundsCoralEdgeChart.o" "TradeCompoundsCoralEdge.uv";
connectAttr "TradeCompoundsCoralEdgeChart.ofs" "TradeCompoundsCoralEdge.fs";
connectAttr "TradeCompoundsCoralEdge.ocr" "TradeCompoundsCoralEdgeGauge.v";
connectAttr "TradeCompoundsCoralPores0.o" "TradeCompoundsCoralPores.i1[0]";
connectAttr "TradeCompoundsCoralPores1.o" "TradeCompoundsCoralPores.i1[1]";
connectAttr "TradeCompoundsCoralPores2.o" "TradeCompoundsCoralPores.i1[2]";
connectAttr "TradeCompoundsCoralBody.ocr" "TradeCompoundsCoralPores0.i1";
connectAttr "TradeCompoundsCoralProcess.ocr" "TradeCompoundsCoralPores1.i1";
connectAttr "TradeCompoundsCoralInclusionGauge.ocr" "TradeCompoundsCoralPores2.i1"
		;
connectAttr "TradeCompoundsCoralBody.ocr" "TradeCompoundsCoralRay.c1r";
connectAttr "TradeCompoundsCoralProcess.ocr" "TradeCompoundsCoralRay.c2r";
connectAttr "TradeCompoundsCoralInclusionGauge.ocr" "TradeCompoundsCoralRay.b";
connectAttr "TradeCompoundsCoralGrain.ocr" "TradeCompoundsCoralContact.c1r";
connectAttr "TradeCompoundsCoralEdgeGauge.ocr" "TradeCompoundsCoralContact.c2r";
connectAttr "TradeCompoundsCoralProcess.ocr" "TradeCompoundsCoralContact.b";
connectAttr "TradeCompoundsCoralBearing0.o" "TradeCompoundsCoralBearing.i1[0]";
connectAttr "TradeCompoundsCoralBearing1.o" "TradeCompoundsCoralBearing.i1[1]";
connectAttr "TradeCompoundsCoralBearing2.o" "TradeCompoundsCoralBearing.i1[2]";
connectAttr "TradeCompoundsCoralBearing3.o" "TradeCompoundsCoralBearing.i1[3]";
connectAttr "TradeCompoundsCoralPores.o1" "TradeCompoundsCoralBearing0.i1";
connectAttr "TradeCompoundsCoralContact.opr" "TradeCompoundsCoralBearing1.i1";
connectAttr "TradeCompoundsCoralEdgeGauge.ocr" "TradeCompoundsCoralBearing2.i1";
connectAttr "TradeCompoundsCoralInclusionGauge.ocr" "TradeCompoundsCoralBearing3.i1"
		;
connectAttr "TradeCompoundsCoralProfile0.o" "TradeCompoundsCoralProfile.i1[0]";
connectAttr "TradeCompoundsCoralProfile1.o" "TradeCompoundsCoralProfile.i1[1]";
connectAttr "TradeCompoundsCoralProfile2.o" "TradeCompoundsCoralProfile.i1[2]";
connectAttr "TradeCompoundsCoralPores.o1" "TradeCompoundsCoralProfile0.i1";
connectAttr "TradeCompoundsCoralContact.opr" "TradeCompoundsCoralProfile1.i1";
connectAttr "TradeCompoundsCoralGrain.ocr" "TradeCompoundsCoralProfile2.i1";
connectAttr "TradeCompoundsCoralBodyColour0.o" "TradeCompoundsCoralBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsCoralBodyColour1.o" "TradeCompoundsCoralBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsCoralBodyColour2.o" "TradeCompoundsCoralBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsCoralBodyColour3.o" "TradeCompoundsCoralBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsCoralRay.opr" "TradeCompoundsCoralBodyColour0.i1";
connectAttr "TradeCompoundsCoralProcess.ocr" "TradeCompoundsCoralBodyColour1.i1"
		;
connectAttr "TradeCompoundsCoralContact.opr" "TradeCompoundsCoralBodyColour2.i1"
		;
connectAttr "TradeCompoundsCoralEdgeGauge.ocr" "TradeCompoundsCoralBodyColour3.i1"
		;
connectAttr "TradeCompoundsCoralBodyColour.o1" "TradeCompoundsCoralPigment.v";
connectAttr "TradeCompoundsCoralBearing.o1" "TradeCompoundsCoralScatter.v";
connectAttr "TradeCompoundsCoralPigment.oc" "TradeCompoundsCoral.transmission_color"
		;
connectAttr "TradeCompoundsCoralPigment.oc" "TradeCompoundsCoral.subsurface_color"
		;
connectAttr "TradeCompoundsCoralPigment.oc" "TradeCompoundsCoral.base_color";
connectAttr "TradeCompoundsCoralScatter.ocr" "TradeCompoundsCoral.specular_roughness"
		;
connectAttr "TradeCompoundsCoralStrike.o" "TradeCompoundsCoral.n";
connectAttr "TradeCompoundsCoralProfile.o1" "TradeCompoundsCoralStrike.bv";
connectAttr "TradeCompoundsCoral.out" "TradeCompoundsCoralSG.ss";
connectAttr "TradeCompoundsCoralBenchShape.iog" "TradeCompoundsCoralSG.dsm" -na;
connectAttr "TradeCompoundsCoralSG.msg" "materialInfo7.sg";
connectAttr "TradeCompoundsCoralProfile.o1" "TradeCompoundsCoralReading.i1x";
connectAttr "TradeCompoundsCoralScatter.ocr" "TradeCompoundsCoralReading.i1y";
connectAttr "TradeCompoundsPearlBodyLayout.o" "TradeCompoundsPearlBody.uv";
connectAttr "TradeCompoundsPearlBodyLayout.ofs" "TradeCompoundsPearlBody.fs";
connectAttr "TradeCompoundsPearlProcessLayout.o" "TradeCompoundsPearlProcess.uv"
		;
connectAttr "TradeCompoundsPearlProcessLayout.ofs" "TradeCompoundsPearlProcess.fs"
		;
connectAttr "TradeCompoundsPearlInclusionChart.o" "TradeCompoundsPearlInclusion.uv"
		;
connectAttr "TradeCompoundsPearlInclusionChart.ofs" "TradeCompoundsPearlInclusion.fs"
		;
connectAttr "TradeCompoundsPearlInclusion.ocr" "TradeCompoundsPearlInclusionGauge.v"
		;
connectAttr "TradeCompoundsPearlGrainLayout.o" "TradeCompoundsPearlGrain.uv";
connectAttr "TradeCompoundsPearlGrainLayout.ofs" "TradeCompoundsPearlGrain.fs";
connectAttr "TradeCompoundsPearlEdgeChart.o" "TradeCompoundsPearlEdge.uv";
connectAttr "TradeCompoundsPearlEdgeChart.ofs" "TradeCompoundsPearlEdge.fs";
connectAttr "TradeCompoundsPearlEdge.ocr" "TradeCompoundsPearlEdgeGauge.v";
connectAttr "TradeCompoundsPearlBody.ocr" "TradeCompoundsPearlCords.c1r";
connectAttr "TradeCompoundsPearlProcess.ocr" "TradeCompoundsPearlCords.c2r";
connectAttr "TradeCompoundsPearlInclusionGauge.ocr" "TradeCompoundsPearlCords.b"
		;
connectAttr "TradeCompoundsPearlSweep0.o" "TradeCompoundsPearlSweep.i1[0]";
connectAttr "TradeCompoundsPearlSweep1.o" "TradeCompoundsPearlSweep.i1[1]";
connectAttr "TradeCompoundsPearlSweep2.o" "TradeCompoundsPearlSweep.i1[2]";
connectAttr "TradeCompoundsPearlCords.opr" "TradeCompoundsPearlSweep0.i1";
connectAttr "TradeCompoundsPearlBody.ocr" "TradeCompoundsPearlSweep1.i1";
connectAttr "TradeCompoundsPearlInclusionGauge.ocr" "TradeCompoundsPearlSweep2.i1"
		;
connectAttr "TradeCompoundsPearlGather0.o" "TradeCompoundsPearlGather.i1[0]";
connectAttr "TradeCompoundsPearlGather1.o" "TradeCompoundsPearlGather.i1[1]";
connectAttr "TradeCompoundsPearlGather2.o" "TradeCompoundsPearlGather.i1[2]";
connectAttr "TradeCompoundsPearlInclusionGauge.ocr" "TradeCompoundsPearlGather0.i1"
		;
connectAttr "TradeCompoundsPearlProcess.ocr" "TradeCompoundsPearlGather1.i1";
connectAttr "TradeCompoundsPearlBody.ocr" "TradeCompoundsPearlGather2.i1";
connectAttr "TradeCompoundsPearlGrain.ocr" "TradeCompoundsPearlContact.c1r";
connectAttr "TradeCompoundsPearlEdgeGauge.ocr" "TradeCompoundsPearlContact.c2r";
connectAttr "TradeCompoundsPearlProcess.ocr" "TradeCompoundsPearlContact.b";
connectAttr "TradeCompoundsPearlBearing0.o" "TradeCompoundsPearlBearing.i1[0]";
connectAttr "TradeCompoundsPearlBearing1.o" "TradeCompoundsPearlBearing.i1[1]";
connectAttr "TradeCompoundsPearlBearing2.o" "TradeCompoundsPearlBearing.i1[2]";
connectAttr "TradeCompoundsPearlBearing3.o" "TradeCompoundsPearlBearing.i1[3]";
connectAttr "TradeCompoundsPearlSweep.o1" "TradeCompoundsPearlBearing0.i1";
connectAttr "TradeCompoundsPearlContact.opr" "TradeCompoundsPearlBearing1.i1";
connectAttr "TradeCompoundsPearlEdgeGauge.ocr" "TradeCompoundsPearlBearing2.i1";
connectAttr "TradeCompoundsPearlInclusionGauge.ocr" "TradeCompoundsPearlBearing3.i1"
		;
connectAttr "TradeCompoundsPearlProfile0.o" "TradeCompoundsPearlProfile.i1[0]";
connectAttr "TradeCompoundsPearlProfile1.o" "TradeCompoundsPearlProfile.i1[1]";
connectAttr "TradeCompoundsPearlProfile2.o" "TradeCompoundsPearlProfile.i1[2]";
connectAttr "TradeCompoundsPearlSweep.o1" "TradeCompoundsPearlProfile0.i1";
connectAttr "TradeCompoundsPearlContact.opr" "TradeCompoundsPearlProfile1.i1";
connectAttr "TradeCompoundsPearlGrain.ocr" "TradeCompoundsPearlProfile2.i1";
connectAttr "TradeCompoundsPearlBodyColour0.o" "TradeCompoundsPearlBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsPearlBodyColour1.o" "TradeCompoundsPearlBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsPearlBodyColour2.o" "TradeCompoundsPearlBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsPearlBodyColour3.o" "TradeCompoundsPearlBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsPearlGather.o1" "TradeCompoundsPearlBodyColour0.i1";
connectAttr "TradeCompoundsPearlProcess.ocr" "TradeCompoundsPearlBodyColour1.i1"
		;
connectAttr "TradeCompoundsPearlContact.opr" "TradeCompoundsPearlBodyColour2.i1"
		;
connectAttr "TradeCompoundsPearlEdgeGauge.ocr" "TradeCompoundsPearlBodyColour3.i1"
		;
connectAttr "TradeCompoundsPearlBodyColour.o1" "TradeCompoundsPearlPigment.v";
connectAttr "TradeCompoundsPearlBearing.o1" "TradeCompoundsPearlScatter.v";
connectAttr "TradeCompoundsPearlPigment.oc" "TradeCompoundsPearl.transmission_color"
		;
connectAttr "TradeCompoundsPearlPigment.oc" "TradeCompoundsPearl.subsurface_color"
		;
connectAttr "TradeCompoundsPearlPigment.oc" "TradeCompoundsPearl.base_color";
connectAttr "TradeCompoundsPearlScatter.ocr" "TradeCompoundsPearl.specular_roughness"
		;
connectAttr "TradeCompoundsPearlStrike.o" "TradeCompoundsPearl.n";
connectAttr "TradeCompoundsPearlProfile.o1" "TradeCompoundsPearlStrike.bv";
connectAttr "TradeCompoundsPearl.out" "TradeCompoundsPearlSG.ss";
connectAttr "TradeCompoundsPearlBenchShape.iog" "TradeCompoundsPearlSG.dsm" -na;
connectAttr "TradeCompoundsPearlSG.msg" "materialInfo8.sg";
connectAttr "TradeCompoundsPearlProfile.o1" "TradeCompoundsPearlReading.i1x";
connectAttr "TradeCompoundsPearlScatter.ocr" "TradeCompoundsPearlReading.i1y";
connectAttr "TradeCompoundsTortoiseshellBodyChart.o" "TradeCompoundsTortoiseshellBody.uv"
		;
connectAttr "TradeCompoundsTortoiseshellBodyChart.ofs" "TradeCompoundsTortoiseshellBody.fs"
		;
connectAttr "TradeCompoundsTortoiseshellBody.ocr" "TradeCompoundsTortoiseshellBodyGauge.v"
		;
connectAttr "TradeCompoundsTortoiseshellProcessChart.o" "TradeCompoundsTortoiseshellProcess.uv"
		;
connectAttr "TradeCompoundsTortoiseshellProcessChart.ofs" "TradeCompoundsTortoiseshellProcess.fs"
		;
connectAttr "TradeCompoundsTortoiseshellProcess.ocr" "TradeCompoundsTortoiseshellProcessGauge.v"
		;
connectAttr "TradeCompoundsTortoiseshellInclusionChart.o" "TradeCompoundsTortoiseshellInclusion.uv"
		;
connectAttr "TradeCompoundsTortoiseshellInclusionChart.ofs" "TradeCompoundsTortoiseshellInclusion.fs"
		;
connectAttr "TradeCompoundsTortoiseshellInclusion.ocr" "TradeCompoundsTortoiseshellInclusionGauge.v"
		;
connectAttr "TradeCompoundsTortoiseshellGrainChart.o" "TradeCompoundsTortoiseshellGrain.uv"
		;
connectAttr "TradeCompoundsTortoiseshellGrainChart.ofs" "TradeCompoundsTortoiseshellGrain.fs"
		;
connectAttr "TradeCompoundsTortoiseshellGrain.ocr" "TradeCompoundsTortoiseshellGrainGauge.v"
		;
connectAttr "TradeCompoundsTortoiseshellEdgeChart.o" "TradeCompoundsTortoiseshellEdge.uv"
		;
connectAttr "TradeCompoundsTortoiseshellEdgeChart.ofs" "TradeCompoundsTortoiseshellEdge.fs"
		;
connectAttr "TradeCompoundsTortoiseshellEdge.ocr" "TradeCompoundsTortoiseshellEdgeGauge.v"
		;
connectAttr "TradeCompoundsTortoiseshellInclusionGauge.ocr" "TradeCompoundsTortoiseshellPlatelet.v"
		;
connectAttr "TradeCompoundsTortoiseshellPlatelet.ocr" "TradeCompoundsTortoiseshellFlakes.c1r"
		;
connectAttr "TradeCompoundsTortoiseshellBodyGauge.ocr" "TradeCompoundsTortoiseshellFlakes.c2r"
		;
connectAttr "TradeCompoundsTortoiseshellProcessGauge.ocr" "TradeCompoundsTortoiseshellFlakes.b"
		;
connectAttr "TradeCompoundsTortoiseshellSpecimen0.o" "TradeCompoundsTortoiseshellSpecimen.i1[0]"
		;
connectAttr "TradeCompoundsTortoiseshellSpecimen1.o" "TradeCompoundsTortoiseshellSpecimen.i1[1]"
		;
connectAttr "TradeCompoundsTortoiseshellSpecimen2.o" "TradeCompoundsTortoiseshellSpecimen.i1[2]"
		;
connectAttr "TradeCompoundsTortoiseshellPlatelet.ocr" "TradeCompoundsTortoiseshellSpecimen0.i1"
		;
connectAttr "TradeCompoundsTortoiseshellBodyGauge.ocr" "TradeCompoundsTortoiseshellSpecimen1.i1"
		;
connectAttr "TradeCompoundsTortoiseshellProcessGauge.ocr" "TradeCompoundsTortoiseshellSpecimen2.i1"
		;
connectAttr "TradeCompoundsTortoiseshellGrainGauge.ocr" "TradeCompoundsTortoiseshellContact.c1r"
		;
connectAttr "TradeCompoundsTortoiseshellEdgeGauge.ocr" "TradeCompoundsTortoiseshellContact.c2r"
		;
connectAttr "TradeCompoundsTortoiseshellProcessGauge.ocr" "TradeCompoundsTortoiseshellContact.b"
		;
connectAttr "TradeCompoundsTortoiseshellBearing0.o" "TradeCompoundsTortoiseshellBearing.i1[0]"
		;
connectAttr "TradeCompoundsTortoiseshellBearing1.o" "TradeCompoundsTortoiseshellBearing.i1[1]"
		;
connectAttr "TradeCompoundsTortoiseshellBearing2.o" "TradeCompoundsTortoiseshellBearing.i1[2]"
		;
connectAttr "TradeCompoundsTortoiseshellBearing3.o" "TradeCompoundsTortoiseshellBearing.i1[3]"
		;
connectAttr "TradeCompoundsTortoiseshellFlakes.opr" "TradeCompoundsTortoiseshellBearing0.i1"
		;
connectAttr "TradeCompoundsTortoiseshellContact.opr" "TradeCompoundsTortoiseshellBearing1.i1"
		;
connectAttr "TradeCompoundsTortoiseshellEdgeGauge.ocr" "TradeCompoundsTortoiseshellBearing2.i1"
		;
connectAttr "TradeCompoundsTortoiseshellInclusionGauge.ocr" "TradeCompoundsTortoiseshellBearing3.i1"
		;
connectAttr "TradeCompoundsTortoiseshellProfile0.o" "TradeCompoundsTortoiseshellProfile.i1[0]"
		;
connectAttr "TradeCompoundsTortoiseshellProfile1.o" "TradeCompoundsTortoiseshellProfile.i1[1]"
		;
connectAttr "TradeCompoundsTortoiseshellProfile2.o" "TradeCompoundsTortoiseshellProfile.i1[2]"
		;
connectAttr "TradeCompoundsTortoiseshellFlakes.opr" "TradeCompoundsTortoiseshellProfile0.i1"
		;
connectAttr "TradeCompoundsTortoiseshellContact.opr" "TradeCompoundsTortoiseshellProfile1.i1"
		;
connectAttr "TradeCompoundsTortoiseshellGrainGauge.ocr" "TradeCompoundsTortoiseshellProfile2.i1"
		;
connectAttr "TradeCompoundsTortoiseshellBodyColour0.o" "TradeCompoundsTortoiseshellBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsTortoiseshellBodyColour1.o" "TradeCompoundsTortoiseshellBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsTortoiseshellBodyColour2.o" "TradeCompoundsTortoiseshellBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsTortoiseshellBodyColour3.o" "TradeCompoundsTortoiseshellBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsTortoiseshellSpecimen.o1" "TradeCompoundsTortoiseshellBodyColour0.i1"
		;
connectAttr "TradeCompoundsTortoiseshellProcessGauge.ocr" "TradeCompoundsTortoiseshellBodyColour1.i1"
		;
connectAttr "TradeCompoundsTortoiseshellContact.opr" "TradeCompoundsTortoiseshellBodyColour2.i1"
		;
connectAttr "TradeCompoundsTortoiseshellEdgeGauge.ocr" "TradeCompoundsTortoiseshellBodyColour3.i1"
		;
connectAttr "TradeCompoundsTortoiseshellBodyColour.o1" "TradeCompoundsTortoiseshellPigment.v"
		;
connectAttr "TradeCompoundsTortoiseshellBearing.o1" "TradeCompoundsTortoiseshellScatter.v"
		;
connectAttr "TradeCompoundsTortoiseshellPigment.oc" "TradeCompoundsTortoiseshell.transmission_color"
		;
connectAttr "TradeCompoundsTortoiseshellPigment.oc" "TradeCompoundsTortoiseshell.subsurface_color"
		;
connectAttr "TradeCompoundsTortoiseshellPigment.oc" "TradeCompoundsTortoiseshell.base_color"
		;
connectAttr "TradeCompoundsTortoiseshellScatter.ocr" "TradeCompoundsTortoiseshell.specular_roughness"
		;
connectAttr "TradeCompoundsTortoiseshellStrike.o" "TradeCompoundsTortoiseshell.n"
		;
connectAttr "TradeCompoundsTortoiseshellProfile.o1" "TradeCompoundsTortoiseshellStrike.bv"
		;
connectAttr "TradeCompoundsTortoiseshell.out" "TradeCompoundsTortoiseshellSG.ss"
		;
connectAttr "TradeCompoundsTortoiseshellBenchShape.iog" "TradeCompoundsTortoiseshellSG.dsm"
		 -na;
connectAttr "TradeCompoundsTortoiseshellSG.msg" "materialInfo9.sg";
connectAttr "TradeCompoundsTortoiseshellProfile.o1" "TradeCompoundsTortoiseshellReading.i1x"
		;
connectAttr "TradeCompoundsTortoiseshellScatter.ocr" "TradeCompoundsTortoiseshellReading.i1y"
		;
connectAttr "TradeCompoundsIvoryBodyLayout.o" "TradeCompoundsIvoryBody.uv";
connectAttr "TradeCompoundsIvoryBodyLayout.ofs" "TradeCompoundsIvoryBody.fs";
connectAttr "TradeCompoundsIvoryProcessLayout.o" "TradeCompoundsIvoryProcess.uv"
		;
connectAttr "TradeCompoundsIvoryProcessLayout.ofs" "TradeCompoundsIvoryProcess.fs"
		;
connectAttr "TradeCompoundsIvoryInclusionChart.o" "TradeCompoundsIvoryInclusion.uv"
		;
connectAttr "TradeCompoundsIvoryInclusionChart.ofs" "TradeCompoundsIvoryInclusion.fs"
		;
connectAttr "TradeCompoundsIvoryInclusion.ocr" "TradeCompoundsIvoryInclusionGauge.v"
		;
connectAttr "TradeCompoundsIvoryGrainLayout.o" "TradeCompoundsIvoryGrain.uv";
connectAttr "TradeCompoundsIvoryGrainLayout.ofs" "TradeCompoundsIvoryGrain.fs";
connectAttr "TradeCompoundsIvoryEdgeLayout.o" "TradeCompoundsIvoryEdge.uv";
connectAttr "TradeCompoundsIvoryEdgeLayout.ofs" "TradeCompoundsIvoryEdge.fs";
connectAttr "TradeCompoundsIvoryBody.ocr" "TradeCompoundsIvoryKeyway.v";
connectAttr "TradeCompoundsIvoryDam0.o" "TradeCompoundsIvoryDam.i1[0]";
connectAttr "TradeCompoundsIvoryDam1.o" "TradeCompoundsIvoryDam.i1[1]";
connectAttr "TradeCompoundsIvoryDam2.o" "TradeCompoundsIvoryDam.i1[2]";
connectAttr "TradeCompoundsIvoryBody.ocr" "TradeCompoundsIvoryDam0.i1";
connectAttr "TradeCompoundsIvoryProcess.ocr" "TradeCompoundsIvoryDam1.i1";
connectAttr "TradeCompoundsIvoryInclusionGauge.ocr" "TradeCompoundsIvoryDam2.i1"
		;
connectAttr "TradeCompoundsIvoryProcess.ocr" "TradeCompoundsIvorySet.c1r";
connectAttr "TradeCompoundsIvoryInclusionGauge.ocr" "TradeCompoundsIvorySet.c2r"
		;
connectAttr "TradeCompoundsIvoryKeyway.ocr" "TradeCompoundsIvorySet.b";
connectAttr "TradeCompoundsIvoryGrain.ocr" "TradeCompoundsIvoryContact.c1r";
connectAttr "TradeCompoundsIvoryEdge.ocr" "TradeCompoundsIvoryContact.c2r";
connectAttr "TradeCompoundsIvoryProcess.ocr" "TradeCompoundsIvoryContact.b";
connectAttr "TradeCompoundsIvoryBearing0.o" "TradeCompoundsIvoryBearing.i1[0]";
connectAttr "TradeCompoundsIvoryBearing1.o" "TradeCompoundsIvoryBearing.i1[1]";
connectAttr "TradeCompoundsIvoryBearing2.o" "TradeCompoundsIvoryBearing.i1[2]";
connectAttr "TradeCompoundsIvoryBearing3.o" "TradeCompoundsIvoryBearing.i1[3]";
connectAttr "TradeCompoundsIvoryDam.o1" "TradeCompoundsIvoryBearing0.i1";
connectAttr "TradeCompoundsIvoryContact.opr" "TradeCompoundsIvoryBearing1.i1";
connectAttr "TradeCompoundsIvoryEdge.ocr" "TradeCompoundsIvoryBearing2.i1";
connectAttr "TradeCompoundsIvoryInclusionGauge.ocr" "TradeCompoundsIvoryBearing3.i1"
		;
connectAttr "TradeCompoundsIvoryProfile0.o" "TradeCompoundsIvoryProfile.i1[0]";
connectAttr "TradeCompoundsIvoryProfile1.o" "TradeCompoundsIvoryProfile.i1[1]";
connectAttr "TradeCompoundsIvoryProfile2.o" "TradeCompoundsIvoryProfile.i1[2]";
connectAttr "TradeCompoundsIvoryDam.o1" "TradeCompoundsIvoryProfile0.i1";
connectAttr "TradeCompoundsIvoryContact.opr" "TradeCompoundsIvoryProfile1.i1";
connectAttr "TradeCompoundsIvoryGrain.ocr" "TradeCompoundsIvoryProfile2.i1";
connectAttr "TradeCompoundsIvoryBodyColour0.o" "TradeCompoundsIvoryBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsIvoryBodyColour1.o" "TradeCompoundsIvoryBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsIvoryBodyColour2.o" "TradeCompoundsIvoryBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsIvoryBodyColour3.o" "TradeCompoundsIvoryBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsIvorySet.opr" "TradeCompoundsIvoryBodyColour0.i1";
connectAttr "TradeCompoundsIvoryProcess.ocr" "TradeCompoundsIvoryBodyColour1.i1"
		;
connectAttr "TradeCompoundsIvoryContact.opr" "TradeCompoundsIvoryBodyColour2.i1"
		;
connectAttr "TradeCompoundsIvoryEdge.ocr" "TradeCompoundsIvoryBodyColour3.i1";
connectAttr "TradeCompoundsIvoryBodyColour.o1" "TradeCompoundsIvoryPigment.v";
connectAttr "TradeCompoundsIvoryBearing.o1" "TradeCompoundsIvoryScatter.v";
connectAttr "TradeCompoundsIvoryPigment.oc" "TradeCompoundsIvory.transmission_color"
		;
connectAttr "TradeCompoundsIvoryPigment.oc" "TradeCompoundsIvory.subsurface_color"
		;
connectAttr "TradeCompoundsIvoryPigment.oc" "TradeCompoundsIvory.base_color";
connectAttr "TradeCompoundsIvoryScatter.ocr" "TradeCompoundsIvory.specular_roughness"
		;
connectAttr "TradeCompoundsIvoryStrike.o" "TradeCompoundsIvory.n";
connectAttr "TradeCompoundsIvoryProfile.o1" "TradeCompoundsIvoryStrike.bv";
connectAttr "TradeCompoundsIvory.out" "TradeCompoundsIvorySG.ss";
connectAttr "TradeCompoundsIvoryBenchShape.iog" "TradeCompoundsIvorySG.dsm" -na;
connectAttr "TradeCompoundsIvorySG.msg" "materialInfo10.sg";
connectAttr "TradeCompoundsIvoryProfile.o1" "TradeCompoundsIvoryReading.i1x";
connectAttr "TradeCompoundsIvoryScatter.ocr" "TradeCompoundsIvoryReading.i1y";
connectAttr "TradeCompoundsGutStringsBodyLayout.o" "TradeCompoundsGutStringsBody.uv"
		;
connectAttr "TradeCompoundsGutStringsBodyLayout.ofs" "TradeCompoundsGutStringsBody.fs"
		;
connectAttr "TradeCompoundsGutStringsProcessLayout.o" "TradeCompoundsGutStringsProcess.uv"
		;
connectAttr "TradeCompoundsGutStringsProcessLayout.ofs" "TradeCompoundsGutStringsProcess.fs"
		;
connectAttr "TradeCompoundsGutStringsInclusionChart.o" "TradeCompoundsGutStringsInclusion.uv"
		;
connectAttr "TradeCompoundsGutStringsInclusionChart.ofs" "TradeCompoundsGutStringsInclusion.fs"
		;
connectAttr "TradeCompoundsGutStringsInclusion.ocr" "TradeCompoundsGutStringsInclusionGauge.v"
		;
connectAttr "TradeCompoundsGutStringsGrainLayout.o" "TradeCompoundsGutStringsGrain.uv"
		;
connectAttr "TradeCompoundsGutStringsGrainLayout.ofs" "TradeCompoundsGutStringsGrain.fs"
		;
connectAttr "TradeCompoundsGutStringsEdgeLayout.o" "TradeCompoundsGutStringsEdge.uv"
		;
connectAttr "TradeCompoundsGutStringsEdgeLayout.ofs" "TradeCompoundsGutStringsEdge.fs"
		;
connectAttr "TradeCompoundsGutStringsDraw0.o" "TradeCompoundsGutStringsDraw.i1[0]"
		;
connectAttr "TradeCompoundsGutStringsDraw1.o" "TradeCompoundsGutStringsDraw.i1[1]"
		;
connectAttr "TradeCompoundsGutStringsProcess.ocr" "TradeCompoundsGutStringsDraw0.i1"
		;
connectAttr "TradeCompoundsGutStringsBody.ocr" "TradeCompoundsGutStringsDraw1.i1"
		;
connectAttr "TradeCompoundsGutStringsDraw.o1" "TradeCompoundsGutStringsRoller.c1r"
		;
connectAttr "TradeCompoundsGutStringsInclusionGauge.ocr" "TradeCompoundsGutStringsRoller.c2r"
		;
connectAttr "TradeCompoundsGutStringsBody.ocr" "TradeCompoundsGutStringsRoller.b"
		;
connectAttr "TradeCompoundsGutStringsRibbon0.o" "TradeCompoundsGutStringsRibbon.i1[0]"
		;
connectAttr "TradeCompoundsGutStringsRibbon1.o" "TradeCompoundsGutStringsRibbon.i1[1]"
		;
connectAttr "TradeCompoundsGutStringsRibbon2.o" "TradeCompoundsGutStringsRibbon.i1[2]"
		;
connectAttr "TradeCompoundsGutStringsBody.ocr" "TradeCompoundsGutStringsRibbon0.i1"
		;
connectAttr "TradeCompoundsGutStringsDraw.o1" "TradeCompoundsGutStringsRibbon1.i1"
		;
connectAttr "TradeCompoundsGutStringsInclusionGauge.ocr" "TradeCompoundsGutStringsRibbon2.i1"
		;
connectAttr "TradeCompoundsGutStringsGrain.ocr" "TradeCompoundsGutStringsContact.c1r"
		;
connectAttr "TradeCompoundsGutStringsEdge.ocr" "TradeCompoundsGutStringsContact.c2r"
		;
connectAttr "TradeCompoundsGutStringsProcess.ocr" "TradeCompoundsGutStringsContact.b"
		;
connectAttr "TradeCompoundsGutStringsBearing0.o" "TradeCompoundsGutStringsBearing.i1[0]"
		;
connectAttr "TradeCompoundsGutStringsBearing1.o" "TradeCompoundsGutStringsBearing.i1[1]"
		;
connectAttr "TradeCompoundsGutStringsBearing2.o" "TradeCompoundsGutStringsBearing.i1[2]"
		;
connectAttr "TradeCompoundsGutStringsBearing3.o" "TradeCompoundsGutStringsBearing.i1[3]"
		;
connectAttr "TradeCompoundsGutStringsRoller.opr" "TradeCompoundsGutStringsBearing0.i1"
		;
connectAttr "TradeCompoundsGutStringsContact.opr" "TradeCompoundsGutStringsBearing1.i1"
		;
connectAttr "TradeCompoundsGutStringsEdge.ocr" "TradeCompoundsGutStringsBearing2.i1"
		;
connectAttr "TradeCompoundsGutStringsInclusionGauge.ocr" "TradeCompoundsGutStringsBearing3.i1"
		;
connectAttr "TradeCompoundsGutStringsProfile0.o" "TradeCompoundsGutStringsProfile.i1[0]"
		;
connectAttr "TradeCompoundsGutStringsProfile1.o" "TradeCompoundsGutStringsProfile.i1[1]"
		;
connectAttr "TradeCompoundsGutStringsProfile2.o" "TradeCompoundsGutStringsProfile.i1[2]"
		;
connectAttr "TradeCompoundsGutStringsRoller.opr" "TradeCompoundsGutStringsProfile0.i1"
		;
connectAttr "TradeCompoundsGutStringsContact.opr" "TradeCompoundsGutStringsProfile1.i1"
		;
connectAttr "TradeCompoundsGutStringsGrain.ocr" "TradeCompoundsGutStringsProfile2.i1"
		;
connectAttr "TradeCompoundsGutStringsBodyColour0.o" "TradeCompoundsGutStringsBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsGutStringsBodyColour1.o" "TradeCompoundsGutStringsBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsGutStringsBodyColour2.o" "TradeCompoundsGutStringsBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsGutStringsBodyColour3.o" "TradeCompoundsGutStringsBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsGutStringsRibbon.o1" "TradeCompoundsGutStringsBodyColour0.i1"
		;
connectAttr "TradeCompoundsGutStringsProcess.ocr" "TradeCompoundsGutStringsBodyColour1.i1"
		;
connectAttr "TradeCompoundsGutStringsContact.opr" "TradeCompoundsGutStringsBodyColour2.i1"
		;
connectAttr "TradeCompoundsGutStringsEdge.ocr" "TradeCompoundsGutStringsBodyColour3.i1"
		;
connectAttr "TradeCompoundsGutStringsBodyColour.o1" "TradeCompoundsGutStringsPigment.v"
		;
connectAttr "TradeCompoundsGutStringsBearing.o1" "TradeCompoundsGutStringsScatter.v"
		;
connectAttr "TradeCompoundsGutStringsPigment.oc" "TradeCompoundsGutStrings.transmission_color"
		;
connectAttr "TradeCompoundsGutStringsPigment.oc" "TradeCompoundsGutStrings.subsurface_color"
		;
connectAttr "TradeCompoundsGutStringsPigment.oc" "TradeCompoundsGutStrings.base_color"
		;
connectAttr "TradeCompoundsGutStringsScatter.ocr" "TradeCompoundsGutStrings.specular_roughness"
		;
connectAttr "TradeCompoundsGutStringsStrike.o" "TradeCompoundsGutStrings.n";
connectAttr "TradeCompoundsGutStringsProfile.o1" "TradeCompoundsGutStringsStrike.bv"
		;
connectAttr "TradeCompoundsGutStrings.out" "TradeCompoundsGutStringsSG.ss";
connectAttr "TradeCompoundsGutStringsBenchShape.iog" "TradeCompoundsGutStringsSG.dsm"
		 -na;
connectAttr "TradeCompoundsGutStringsSG.msg" "materialInfo11.sg";
connectAttr "TradeCompoundsGutStringsProfile.o1" "TradeCompoundsGutStringsReading.i1x"
		;
connectAttr "TradeCompoundsGutStringsScatter.ocr" "TradeCompoundsGutStringsReading.i1y"
		;
connectAttr "TradeCompoundsNaturalRubberBodyChart.o" "TradeCompoundsNaturalRubberBody.uv"
		;
connectAttr "TradeCompoundsNaturalRubberBodyChart.ofs" "TradeCompoundsNaturalRubberBody.fs"
		;
connectAttr "TradeCompoundsNaturalRubberBody.ocr" "TradeCompoundsNaturalRubberBodyGauge.v"
		;
connectAttr "TradeCompoundsNaturalRubberProcessLayout.o" "TradeCompoundsNaturalRubberProcess.uv"
		;
connectAttr "TradeCompoundsNaturalRubberProcessLayout.ofs" "TradeCompoundsNaturalRubberProcess.fs"
		;
connectAttr "TradeCompoundsNaturalRubberInclusionChart.o" "TradeCompoundsNaturalRubberInclusion.uv"
		;
connectAttr "TradeCompoundsNaturalRubberInclusionChart.ofs" "TradeCompoundsNaturalRubberInclusion.fs"
		;
connectAttr "TradeCompoundsNaturalRubberInclusion.ocr" "TradeCompoundsNaturalRubberInclusionGauge.v"
		;
connectAttr "TradeCompoundsNaturalRubberGrainLayout.o" "TradeCompoundsNaturalRubberGrain.uv"
		;
connectAttr "TradeCompoundsNaturalRubberGrainLayout.ofs" "TradeCompoundsNaturalRubberGrain.fs"
		;
connectAttr "TradeCompoundsNaturalRubberEdgeChart.o" "TradeCompoundsNaturalRubberEdge.uv"
		;
connectAttr "TradeCompoundsNaturalRubberEdgeChart.ofs" "TradeCompoundsNaturalRubberEdge.fs"
		;
connectAttr "TradeCompoundsNaturalRubberEdge.ocr" "TradeCompoundsNaturalRubberEdgeGauge.v"
		;
connectAttr "TradeCompoundsNaturalRubberDraw0.o" "TradeCompoundsNaturalRubberDraw.i1[0]"
		;
connectAttr "TradeCompoundsNaturalRubberDraw1.o" "TradeCompoundsNaturalRubberDraw.i1[1]"
		;
connectAttr "TradeCompoundsNaturalRubberProcess.ocr" "TradeCompoundsNaturalRubberDraw0.i1"
		;
connectAttr "TradeCompoundsNaturalRubberBodyGauge.ocr" "TradeCompoundsNaturalRubberDraw1.i1"
		;
connectAttr "TradeCompoundsNaturalRubberDraw.o1" "TradeCompoundsNaturalRubberRoller.c1r"
		;
connectAttr "TradeCompoundsNaturalRubberInclusionGauge.ocr" "TradeCompoundsNaturalRubberRoller.c2r"
		;
connectAttr "TradeCompoundsNaturalRubberBodyGauge.ocr" "TradeCompoundsNaturalRubberRoller.b"
		;
connectAttr "TradeCompoundsNaturalRubberRibbon0.o" "TradeCompoundsNaturalRubberRibbon.i1[0]"
		;
connectAttr "TradeCompoundsNaturalRubberRibbon1.o" "TradeCompoundsNaturalRubberRibbon.i1[1]"
		;
connectAttr "TradeCompoundsNaturalRubberRibbon2.o" "TradeCompoundsNaturalRubberRibbon.i1[2]"
		;
connectAttr "TradeCompoundsNaturalRubberBodyGauge.ocr" "TradeCompoundsNaturalRubberRibbon0.i1"
		;
connectAttr "TradeCompoundsNaturalRubberDraw.o1" "TradeCompoundsNaturalRubberRibbon1.i1"
		;
connectAttr "TradeCompoundsNaturalRubberInclusionGauge.ocr" "TradeCompoundsNaturalRubberRibbon2.i1"
		;
connectAttr "TradeCompoundsNaturalRubberGrain.ocr" "TradeCompoundsNaturalRubberContact.c1r"
		;
connectAttr "TradeCompoundsNaturalRubberEdgeGauge.ocr" "TradeCompoundsNaturalRubberContact.c2r"
		;
connectAttr "TradeCompoundsNaturalRubberProcess.ocr" "TradeCompoundsNaturalRubberContact.b"
		;
connectAttr "TradeCompoundsNaturalRubberBearing0.o" "TradeCompoundsNaturalRubberBearing.i1[0]"
		;
connectAttr "TradeCompoundsNaturalRubberBearing1.o" "TradeCompoundsNaturalRubberBearing.i1[1]"
		;
connectAttr "TradeCompoundsNaturalRubberBearing2.o" "TradeCompoundsNaturalRubberBearing.i1[2]"
		;
connectAttr "TradeCompoundsNaturalRubberBearing3.o" "TradeCompoundsNaturalRubberBearing.i1[3]"
		;
connectAttr "TradeCompoundsNaturalRubberRoller.opr" "TradeCompoundsNaturalRubberBearing0.i1"
		;
connectAttr "TradeCompoundsNaturalRubberContact.opr" "TradeCompoundsNaturalRubberBearing1.i1"
		;
connectAttr "TradeCompoundsNaturalRubberEdgeGauge.ocr" "TradeCompoundsNaturalRubberBearing2.i1"
		;
connectAttr "TradeCompoundsNaturalRubberInclusionGauge.ocr" "TradeCompoundsNaturalRubberBearing3.i1"
		;
connectAttr "TradeCompoundsNaturalRubberProfile0.o" "TradeCompoundsNaturalRubberProfile.i1[0]"
		;
connectAttr "TradeCompoundsNaturalRubberProfile1.o" "TradeCompoundsNaturalRubberProfile.i1[1]"
		;
connectAttr "TradeCompoundsNaturalRubberProfile2.o" "TradeCompoundsNaturalRubberProfile.i1[2]"
		;
connectAttr "TradeCompoundsNaturalRubberRoller.opr" "TradeCompoundsNaturalRubberProfile0.i1"
		;
connectAttr "TradeCompoundsNaturalRubberContact.opr" "TradeCompoundsNaturalRubberProfile1.i1"
		;
connectAttr "TradeCompoundsNaturalRubberGrain.ocr" "TradeCompoundsNaturalRubberProfile2.i1"
		;
connectAttr "TradeCompoundsNaturalRubberBodyColour0.o" "TradeCompoundsNaturalRubberBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsNaturalRubberBodyColour1.o" "TradeCompoundsNaturalRubberBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsNaturalRubberBodyColour2.o" "TradeCompoundsNaturalRubberBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsNaturalRubberBodyColour3.o" "TradeCompoundsNaturalRubberBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsNaturalRubberRibbon.o1" "TradeCompoundsNaturalRubberBodyColour0.i1"
		;
connectAttr "TradeCompoundsNaturalRubberProcess.ocr" "TradeCompoundsNaturalRubberBodyColour1.i1"
		;
connectAttr "TradeCompoundsNaturalRubberContact.opr" "TradeCompoundsNaturalRubberBodyColour2.i1"
		;
connectAttr "TradeCompoundsNaturalRubberEdgeGauge.ocr" "TradeCompoundsNaturalRubberBodyColour3.i1"
		;
connectAttr "TradeCompoundsNaturalRubberBodyColour.o1" "TradeCompoundsNaturalRubberPigment.v"
		;
connectAttr "TradeCompoundsNaturalRubberBearing.o1" "TradeCompoundsNaturalRubberScatter.v"
		;
connectAttr "TradeCompoundsNaturalRubberPigment.oc" "TradeCompoundsNaturalRubber.transmission_color"
		;
connectAttr "TradeCompoundsNaturalRubberPigment.oc" "TradeCompoundsNaturalRubber.subsurface_color"
		;
connectAttr "TradeCompoundsNaturalRubberPigment.oc" "TradeCompoundsNaturalRubber.base_color"
		;
connectAttr "TradeCompoundsNaturalRubberScatter.ocr" "TradeCompoundsNaturalRubber.specular_roughness"
		;
connectAttr "TradeCompoundsNaturalRubberStrike.o" "TradeCompoundsNaturalRubber.n"
		;
connectAttr "TradeCompoundsNaturalRubberProfile.o1" "TradeCompoundsNaturalRubberStrike.bv"
		;
connectAttr "TradeCompoundsNaturalRubber.out" "TradeCompoundsNaturalRubberSG.ss"
		;
connectAttr "TradeCompoundsNaturalRubberBenchShape.iog" "TradeCompoundsNaturalRubberSG.dsm"
		 -na;
connectAttr "TradeCompoundsNaturalRubberSG.msg" "materialInfo12.sg";
connectAttr "TradeCompoundsNaturalRubberProfile.o1" "TradeCompoundsNaturalRubberReading.i1x"
		;
connectAttr "TradeCompoundsNaturalRubberScatter.ocr" "TradeCompoundsNaturalRubberReading.i1y"
		;
connectAttr "TradeCompoundsEboniteBodyLayout.o" "TradeCompoundsEboniteBody.uv";
connectAttr "TradeCompoundsEboniteBodyLayout.ofs" "TradeCompoundsEboniteBody.fs"
		;
connectAttr "TradeCompoundsEboniteProcessLayout.o" "TradeCompoundsEboniteProcess.uv"
		;
connectAttr "TradeCompoundsEboniteProcessLayout.ofs" "TradeCompoundsEboniteProcess.fs"
		;
connectAttr "TradeCompoundsEboniteInclusionChart.o" "TradeCompoundsEboniteInclusion.uv"
		;
connectAttr "TradeCompoundsEboniteInclusionChart.ofs" "TradeCompoundsEboniteInclusion.fs"
		;
connectAttr "TradeCompoundsEboniteInclusion.ocr" "TradeCompoundsEboniteInclusionGauge.v"
		;
connectAttr "TradeCompoundsEboniteGrainLayout.o" "TradeCompoundsEboniteGrain.uv"
		;
connectAttr "TradeCompoundsEboniteGrainLayout.ofs" "TradeCompoundsEboniteGrain.fs"
		;
connectAttr "TradeCompoundsEboniteEdgeChart.o" "TradeCompoundsEboniteEdge.uv";
connectAttr "TradeCompoundsEboniteEdgeChart.ofs" "TradeCompoundsEboniteEdge.fs";
connectAttr "TradeCompoundsEboniteEdge.ocr" "TradeCompoundsEboniteEdgeGauge.v";
connectAttr "TradeCompoundsEboniteProcess.ocr" "TradeCompoundsEbonitePolisher.v"
		;
connectAttr "TradeCompoundsEboniteFacet0.o" "TradeCompoundsEboniteFacet.i1[0]";
connectAttr "TradeCompoundsEboniteFacet1.o" "TradeCompoundsEboniteFacet.i1[1]";
connectAttr "TradeCompoundsEboniteFacet2.o" "TradeCompoundsEboniteFacet.i1[2]";
connectAttr "TradeCompoundsEboniteBody.ocr" "TradeCompoundsEboniteFacet0.i1";
connectAttr "TradeCompoundsEbonitePolisher.ocr" "TradeCompoundsEboniteFacet1.i1"
		;
connectAttr "TradeCompoundsEboniteInclusionGauge.ocr" "TradeCompoundsEboniteFacet2.i1"
		;
connectAttr "TradeCompoundsEbonitePolisher.ocr" "TradeCompoundsEboniteGleam.c1r"
		;
connectAttr "TradeCompoundsEboniteInclusionGauge.ocr" "TradeCompoundsEboniteGleam.c2r"
		;
connectAttr "TradeCompoundsEboniteBody.ocr" "TradeCompoundsEboniteGleam.b";
connectAttr "TradeCompoundsEboniteGrain.ocr" "TradeCompoundsEboniteContact.c1r";
connectAttr "TradeCompoundsEboniteEdgeGauge.ocr" "TradeCompoundsEboniteContact.c2r"
		;
connectAttr "TradeCompoundsEboniteProcess.ocr" "TradeCompoundsEboniteContact.b";
connectAttr "TradeCompoundsEboniteBearing0.o" "TradeCompoundsEboniteBearing.i1[0]"
		;
connectAttr "TradeCompoundsEboniteBearing1.o" "TradeCompoundsEboniteBearing.i1[1]"
		;
connectAttr "TradeCompoundsEboniteBearing2.o" "TradeCompoundsEboniteBearing.i1[2]"
		;
connectAttr "TradeCompoundsEboniteBearing3.o" "TradeCompoundsEboniteBearing.i1[3]"
		;
connectAttr "TradeCompoundsEboniteFacet.o1" "TradeCompoundsEboniteBearing0.i1";
connectAttr "TradeCompoundsEboniteContact.opr" "TradeCompoundsEboniteBearing1.i1"
		;
connectAttr "TradeCompoundsEboniteEdgeGauge.ocr" "TradeCompoundsEboniteBearing2.i1"
		;
connectAttr "TradeCompoundsEboniteInclusionGauge.ocr" "TradeCompoundsEboniteBearing3.i1"
		;
connectAttr "TradeCompoundsEboniteProfile0.o" "TradeCompoundsEboniteProfile.i1[0]"
		;
connectAttr "TradeCompoundsEboniteProfile1.o" "TradeCompoundsEboniteProfile.i1[1]"
		;
connectAttr "TradeCompoundsEboniteProfile2.o" "TradeCompoundsEboniteProfile.i1[2]"
		;
connectAttr "TradeCompoundsEboniteFacet.o1" "TradeCompoundsEboniteProfile0.i1";
connectAttr "TradeCompoundsEboniteContact.opr" "TradeCompoundsEboniteProfile1.i1"
		;
connectAttr "TradeCompoundsEboniteGrain.ocr" "TradeCompoundsEboniteProfile2.i1";
connectAttr "TradeCompoundsEboniteBodyColour0.o" "TradeCompoundsEboniteBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsEboniteBodyColour1.o" "TradeCompoundsEboniteBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsEboniteBodyColour2.o" "TradeCompoundsEboniteBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsEboniteBodyColour3.o" "TradeCompoundsEboniteBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsEboniteGleam.opr" "TradeCompoundsEboniteBodyColour0.i1"
		;
connectAttr "TradeCompoundsEboniteProcess.ocr" "TradeCompoundsEboniteBodyColour1.i1"
		;
connectAttr "TradeCompoundsEboniteContact.opr" "TradeCompoundsEboniteBodyColour2.i1"
		;
connectAttr "TradeCompoundsEboniteEdgeGauge.ocr" "TradeCompoundsEboniteBodyColour3.i1"
		;
connectAttr "TradeCompoundsEboniteBodyColour.o1" "TradeCompoundsEbonitePigment.v"
		;
connectAttr "TradeCompoundsEboniteBearing.o1" "TradeCompoundsEboniteScatter.v";
connectAttr "TradeCompoundsEbonitePigment.oc" "TradeCompoundsEbonite.base_color"
		;
connectAttr "TradeCompoundsEboniteScatter.ocr" "TradeCompoundsEbonite.specular_roughness"
		;
connectAttr "TradeCompoundsEboniteStrike.o" "TradeCompoundsEbonite.n";
connectAttr "TradeCompoundsEboniteProfile.o1" "TradeCompoundsEboniteStrike.bv";
connectAttr "TradeCompoundsEbonite.out" "TradeCompoundsEboniteSG.ss";
connectAttr "TradeCompoundsEboniteBenchShape.iog" "TradeCompoundsEboniteSG.dsm" 
		-na;
connectAttr "TradeCompoundsEboniteSG.msg" "materialInfo13.sg";
connectAttr "TradeCompoundsEboniteProfile.o1" "TradeCompoundsEboniteReading.i1x"
		;
connectAttr "TradeCompoundsEboniteScatter.ocr" "TradeCompoundsEboniteReading.i1y"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyLayout.o" "TradeCompoundsGuttaPerchaBody.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyLayout.ofs" "TradeCompoundsGuttaPerchaBody.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaProcessLayout.o" "TradeCompoundsGuttaPerchaProcess.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaProcessLayout.ofs" "TradeCompoundsGuttaPerchaProcess.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaInclusionLayout.o" "TradeCompoundsGuttaPerchaInclusion.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaInclusionLayout.ofs" "TradeCompoundsGuttaPerchaInclusion.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaGrainLayout.o" "TradeCompoundsGuttaPerchaGrain.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaGrainLayout.ofs" "TradeCompoundsGuttaPerchaGrain.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaEdgeChart.o" "TradeCompoundsGuttaPerchaEdge.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaEdgeChart.ofs" "TradeCompoundsGuttaPerchaEdge.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaEdge.ocr" "TradeCompoundsGuttaPerchaEdgeGauge.v"
		;
connectAttr "TradeCompoundsGuttaPerchaBody.ocr" "TradeCompoundsGuttaPerchaPress.v"
		;
connectAttr "TradeCompoundsGuttaPerchaImpression0.o" "TradeCompoundsGuttaPerchaImpression.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaImpression1.o" "TradeCompoundsGuttaPerchaImpression.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaImpression2.o" "TradeCompoundsGuttaPerchaImpression.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaBody.ocr" "TradeCompoundsGuttaPerchaImpression0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaProcess.ocr" "TradeCompoundsGuttaPerchaImpression1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaInclusion.ocr" "TradeCompoundsGuttaPerchaImpression2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaProcess.ocr" "TradeCompoundsGuttaPerchaVent.c1r"
		;
connectAttr "TradeCompoundsGuttaPerchaInclusion.ocr" "TradeCompoundsGuttaPerchaVent.c2r"
		;
connectAttr "TradeCompoundsGuttaPerchaPress.ocr" "TradeCompoundsGuttaPerchaVent.b"
		;
connectAttr "TradeCompoundsGuttaPerchaGrain.ocr" "TradeCompoundsGuttaPerchaContact.c1r"
		;
connectAttr "TradeCompoundsGuttaPerchaEdgeGauge.ocr" "TradeCompoundsGuttaPerchaContact.c2r"
		;
connectAttr "TradeCompoundsGuttaPerchaProcess.ocr" "TradeCompoundsGuttaPerchaContact.b"
		;
connectAttr "TradeCompoundsGuttaPerchaBearing0.o" "TradeCompoundsGuttaPerchaBearing.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaBearing1.o" "TradeCompoundsGuttaPerchaBearing.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaBearing2.o" "TradeCompoundsGuttaPerchaBearing.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaBearing3.o" "TradeCompoundsGuttaPerchaBearing.i1[3]"
		;
connectAttr "TradeCompoundsGuttaPerchaImpression.o1" "TradeCompoundsGuttaPerchaBearing0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaContact.opr" "TradeCompoundsGuttaPerchaBearing1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaEdgeGauge.ocr" "TradeCompoundsGuttaPerchaBearing2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaInclusion.ocr" "TradeCompoundsGuttaPerchaBearing3.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaProfile0.o" "TradeCompoundsGuttaPerchaProfile.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaProfile1.o" "TradeCompoundsGuttaPerchaProfile.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaProfile2.o" "TradeCompoundsGuttaPerchaProfile.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaImpression.o1" "TradeCompoundsGuttaPerchaProfile0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaContact.opr" "TradeCompoundsGuttaPerchaProfile1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaGrain.ocr" "TradeCompoundsGuttaPerchaProfile2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyColour0.o" "TradeCompoundsGuttaPerchaBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyColour1.o" "TradeCompoundsGuttaPerchaBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyColour2.o" "TradeCompoundsGuttaPerchaBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyColour3.o" "TradeCompoundsGuttaPerchaBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsGuttaPerchaVent.opr" "TradeCompoundsGuttaPerchaBodyColour0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaProcess.ocr" "TradeCompoundsGuttaPerchaBodyColour1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaContact.opr" "TradeCompoundsGuttaPerchaBodyColour2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaEdgeGauge.ocr" "TradeCompoundsGuttaPerchaBodyColour3.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaBodyColour.o1" "TradeCompoundsGuttaPerchaPigment.v"
		;
connectAttr "TradeCompoundsGuttaPerchaBearing.o1" "TradeCompoundsGuttaPerchaScatter.v"
		;
connectAttr "TradeCompoundsGuttaPerchaPigment.oc" "TradeCompoundsGuttaPercha.transmission_color"
		;
connectAttr "TradeCompoundsGuttaPerchaPigment.oc" "TradeCompoundsGuttaPercha.subsurface_color"
		;
connectAttr "TradeCompoundsGuttaPerchaPigment.oc" "TradeCompoundsGuttaPercha.base_color"
		;
connectAttr "TradeCompoundsGuttaPerchaScatter.ocr" "TradeCompoundsGuttaPercha.specular_roughness"
		;
connectAttr "TradeCompoundsGuttaPerchaStrike.o" "TradeCompoundsGuttaPercha.n";
connectAttr "TradeCompoundsGuttaPerchaProfile.o1" "TradeCompoundsGuttaPerchaStrike.bv"
		;
connectAttr "TradeCompoundsGuttaPercha.out" "TradeCompoundsGuttaPerchaSG.ss";
connectAttr "TradeCompoundsGuttaPerchaBenchShape.iog" "TradeCompoundsGuttaPerchaSG.dsm"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaSG.msg" "materialInfo14.sg";
connectAttr "TradeCompoundsGuttaPerchaProfile.o1" "TradeCompoundsGuttaPerchaReading.i1x"
		;
connectAttr "TradeCompoundsGuttaPerchaScatter.ocr" "TradeCompoundsGuttaPerchaReading.i1y"
		;
connectAttr "TradeCompoundsParkesineBodyChart.o" "TradeCompoundsParkesineBody.uv"
		;
connectAttr "TradeCompoundsParkesineBodyChart.ofs" "TradeCompoundsParkesineBody.fs"
		;
connectAttr "TradeCompoundsParkesineBody.ocr" "TradeCompoundsParkesineBodyGauge.v"
		;
connectAttr "TradeCompoundsParkesineProcessChart.o" "TradeCompoundsParkesineProcess.uv"
		;
connectAttr "TradeCompoundsParkesineProcessChart.ofs" "TradeCompoundsParkesineProcess.fs"
		;
connectAttr "TradeCompoundsParkesineProcess.ocr" "TradeCompoundsParkesineProcessGauge.v"
		;
connectAttr "TradeCompoundsParkesineInclusionLayout.o" "TradeCompoundsParkesineInclusion.uv"
		;
connectAttr "TradeCompoundsParkesineInclusionLayout.ofs" "TradeCompoundsParkesineInclusion.fs"
		;
connectAttr "TradeCompoundsParkesineGrainChart.o" "TradeCompoundsParkesineGrain.uv"
		;
connectAttr "TradeCompoundsParkesineGrainChart.ofs" "TradeCompoundsParkesineGrain.fs"
		;
connectAttr "TradeCompoundsParkesineGrain.ocr" "TradeCompoundsParkesineGrainGauge.v"
		;
connectAttr "TradeCompoundsParkesineEdgeChart.o" "TradeCompoundsParkesineEdge.uv"
		;
connectAttr "TradeCompoundsParkesineEdgeChart.ofs" "TradeCompoundsParkesineEdge.fs"
		;
connectAttr "TradeCompoundsParkesineEdge.ocr" "TradeCompoundsParkesineEdgeGauge.v"
		;
connectAttr "TradeCompoundsParkesineBodyGauge.ocr" "TradeCompoundsParkesineContour.v"
		;
connectAttr "TradeCompoundsParkesineContour.ocr" "TradeCompoundsParkesinePlies.c1r"
		;
connectAttr "TradeCompoundsParkesineInclusion.ocr" "TradeCompoundsParkesinePlies.c2r"
		;
connectAttr "TradeCompoundsParkesineProcessGauge.ocr" "TradeCompoundsParkesinePlies.b"
		;
connectAttr "TradeCompoundsParkesineStack0.o" "TradeCompoundsParkesineStack.i1[0]"
		;
connectAttr "TradeCompoundsParkesineStack1.o" "TradeCompoundsParkesineStack.i1[1]"
		;
connectAttr "TradeCompoundsParkesineStack2.o" "TradeCompoundsParkesineStack.i1[2]"
		;
connectAttr "TradeCompoundsParkesineProcessGauge.ocr" "TradeCompoundsParkesineStack0.i1"
		;
connectAttr "TradeCompoundsParkesineContour.ocr" "TradeCompoundsParkesineStack1.i1"
		;
connectAttr "TradeCompoundsParkesineInclusion.ocr" "TradeCompoundsParkesineStack2.i1"
		;
connectAttr "TradeCompoundsParkesineGrainGauge.ocr" "TradeCompoundsParkesineContact.c1r"
		;
connectAttr "TradeCompoundsParkesineEdgeGauge.ocr" "TradeCompoundsParkesineContact.c2r"
		;
connectAttr "TradeCompoundsParkesineProcessGauge.ocr" "TradeCompoundsParkesineContact.b"
		;
connectAttr "TradeCompoundsParkesineBearing0.o" "TradeCompoundsParkesineBearing.i1[0]"
		;
connectAttr "TradeCompoundsParkesineBearing1.o" "TradeCompoundsParkesineBearing.i1[1]"
		;
connectAttr "TradeCompoundsParkesineBearing2.o" "TradeCompoundsParkesineBearing.i1[2]"
		;
connectAttr "TradeCompoundsParkesineBearing3.o" "TradeCompoundsParkesineBearing.i1[3]"
		;
connectAttr "TradeCompoundsParkesinePlies.opr" "TradeCompoundsParkesineBearing0.i1"
		;
connectAttr "TradeCompoundsParkesineContact.opr" "TradeCompoundsParkesineBearing1.i1"
		;
connectAttr "TradeCompoundsParkesineEdgeGauge.ocr" "TradeCompoundsParkesineBearing2.i1"
		;
connectAttr "TradeCompoundsParkesineInclusion.ocr" "TradeCompoundsParkesineBearing3.i1"
		;
connectAttr "TradeCompoundsParkesineProfile0.o" "TradeCompoundsParkesineProfile.i1[0]"
		;
connectAttr "TradeCompoundsParkesineProfile1.o" "TradeCompoundsParkesineProfile.i1[1]"
		;
connectAttr "TradeCompoundsParkesineProfile2.o" "TradeCompoundsParkesineProfile.i1[2]"
		;
connectAttr "TradeCompoundsParkesinePlies.opr" "TradeCompoundsParkesineProfile0.i1"
		;
connectAttr "TradeCompoundsParkesineContact.opr" "TradeCompoundsParkesineProfile1.i1"
		;
connectAttr "TradeCompoundsParkesineGrainGauge.ocr" "TradeCompoundsParkesineProfile2.i1"
		;
connectAttr "TradeCompoundsParkesineBodyColour0.o" "TradeCompoundsParkesineBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsParkesineBodyColour1.o" "TradeCompoundsParkesineBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsParkesineBodyColour2.o" "TradeCompoundsParkesineBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsParkesineBodyColour3.o" "TradeCompoundsParkesineBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsParkesineStack.o1" "TradeCompoundsParkesineBodyColour0.i1"
		;
connectAttr "TradeCompoundsParkesineProcessGauge.ocr" "TradeCompoundsParkesineBodyColour1.i1"
		;
connectAttr "TradeCompoundsParkesineContact.opr" "TradeCompoundsParkesineBodyColour2.i1"
		;
connectAttr "TradeCompoundsParkesineEdgeGauge.ocr" "TradeCompoundsParkesineBodyColour3.i1"
		;
connectAttr "TradeCompoundsParkesineBodyColour.o1" "TradeCompoundsParkesinePigment.v"
		;
connectAttr "TradeCompoundsParkesineBearing.o1" "TradeCompoundsParkesineScatter.v"
		;
connectAttr "TradeCompoundsParkesinePigment.oc" "TradeCompoundsParkesine.transmission_color"
		;
connectAttr "TradeCompoundsParkesinePigment.oc" "TradeCompoundsParkesine.subsurface_color"
		;
connectAttr "TradeCompoundsParkesinePigment.oc" "TradeCompoundsParkesine.base_color"
		;
connectAttr "TradeCompoundsParkesineScatter.ocr" "TradeCompoundsParkesine.specular_roughness"
		;
connectAttr "TradeCompoundsParkesineStrike.o" "TradeCompoundsParkesine.n";
connectAttr "TradeCompoundsParkesineProfile.o1" "TradeCompoundsParkesineStrike.bv"
		;
connectAttr "TradeCompoundsParkesine.out" "TradeCompoundsParkesineSG.ss";
connectAttr "TradeCompoundsParkesineBenchShape.iog" "TradeCompoundsParkesineSG.dsm"
		 -na;
connectAttr "TradeCompoundsParkesineSG.msg" "materialInfo15.sg";
connectAttr "TradeCompoundsParkesineProfile.o1" "TradeCompoundsParkesineReading.i1x"
		;
connectAttr "TradeCompoundsParkesineScatter.ocr" "TradeCompoundsParkesineReading.i1y"
		;
connectAttr "TradeCompoundsCelluloidBodyLayout.o" "TradeCompoundsCelluloidBody.uv"
		;
connectAttr "TradeCompoundsCelluloidBodyLayout.ofs" "TradeCompoundsCelluloidBody.fs"
		;
connectAttr "TradeCompoundsCelluloidProcessLayout.o" "TradeCompoundsCelluloidProcess.uv"
		;
connectAttr "TradeCompoundsCelluloidProcessLayout.ofs" "TradeCompoundsCelluloidProcess.fs"
		;
connectAttr "TradeCompoundsCelluloidInclusionChart.o" "TradeCompoundsCelluloidInclusion.uv"
		;
connectAttr "TradeCompoundsCelluloidInclusionChart.ofs" "TradeCompoundsCelluloidInclusion.fs"
		;
connectAttr "TradeCompoundsCelluloidInclusion.ocr" "TradeCompoundsCelluloidInclusionGauge.v"
		;
connectAttr "TradeCompoundsCelluloidGrainLayout.o" "TradeCompoundsCelluloidGrain.uv"
		;
connectAttr "TradeCompoundsCelluloidGrainLayout.ofs" "TradeCompoundsCelluloidGrain.fs"
		;
connectAttr "TradeCompoundsCelluloidEdgeLayout.o" "TradeCompoundsCelluloidEdge.uv"
		;
connectAttr "TradeCompoundsCelluloidEdgeLayout.ofs" "TradeCompoundsCelluloidEdge.fs"
		;
connectAttr "TradeCompoundsCelluloidBody.ocr" "TradeCompoundsCelluloidContour.v"
		;
connectAttr "TradeCompoundsCelluloidContour.ocr" "TradeCompoundsCelluloidPlies.c1r"
		;
connectAttr "TradeCompoundsCelluloidInclusionGauge.ocr" "TradeCompoundsCelluloidPlies.c2r"
		;
connectAttr "TradeCompoundsCelluloidProcess.ocr" "TradeCompoundsCelluloidPlies.b"
		;
connectAttr "TradeCompoundsCelluloidStack0.o" "TradeCompoundsCelluloidStack.i1[0]"
		;
connectAttr "TradeCompoundsCelluloidStack1.o" "TradeCompoundsCelluloidStack.i1[1]"
		;
connectAttr "TradeCompoundsCelluloidStack2.o" "TradeCompoundsCelluloidStack.i1[2]"
		;
connectAttr "TradeCompoundsCelluloidProcess.ocr" "TradeCompoundsCelluloidStack0.i1"
		;
connectAttr "TradeCompoundsCelluloidContour.ocr" "TradeCompoundsCelluloidStack1.i1"
		;
connectAttr "TradeCompoundsCelluloidInclusionGauge.ocr" "TradeCompoundsCelluloidStack2.i1"
		;
connectAttr "TradeCompoundsCelluloidGrain.ocr" "TradeCompoundsCelluloidContact.c1r"
		;
connectAttr "TradeCompoundsCelluloidEdge.ocr" "TradeCompoundsCelluloidContact.c2r"
		;
connectAttr "TradeCompoundsCelluloidProcess.ocr" "TradeCompoundsCelluloidContact.b"
		;
connectAttr "TradeCompoundsCelluloidBearing0.o" "TradeCompoundsCelluloidBearing.i1[0]"
		;
connectAttr "TradeCompoundsCelluloidBearing1.o" "TradeCompoundsCelluloidBearing.i1[1]"
		;
connectAttr "TradeCompoundsCelluloidBearing2.o" "TradeCompoundsCelluloidBearing.i1[2]"
		;
connectAttr "TradeCompoundsCelluloidBearing3.o" "TradeCompoundsCelluloidBearing.i1[3]"
		;
connectAttr "TradeCompoundsCelluloidPlies.opr" "TradeCompoundsCelluloidBearing0.i1"
		;
connectAttr "TradeCompoundsCelluloidContact.opr" "TradeCompoundsCelluloidBearing1.i1"
		;
connectAttr "TradeCompoundsCelluloidEdge.ocr" "TradeCompoundsCelluloidBearing2.i1"
		;
connectAttr "TradeCompoundsCelluloidInclusionGauge.ocr" "TradeCompoundsCelluloidBearing3.i1"
		;
connectAttr "TradeCompoundsCelluloidProfile0.o" "TradeCompoundsCelluloidProfile.i1[0]"
		;
connectAttr "TradeCompoundsCelluloidProfile1.o" "TradeCompoundsCelluloidProfile.i1[1]"
		;
connectAttr "TradeCompoundsCelluloidProfile2.o" "TradeCompoundsCelluloidProfile.i1[2]"
		;
connectAttr "TradeCompoundsCelluloidPlies.opr" "TradeCompoundsCelluloidProfile0.i1"
		;
connectAttr "TradeCompoundsCelluloidContact.opr" "TradeCompoundsCelluloidProfile1.i1"
		;
connectAttr "TradeCompoundsCelluloidGrain.ocr" "TradeCompoundsCelluloidProfile2.i1"
		;
connectAttr "TradeCompoundsCelluloidBodyColour0.o" "TradeCompoundsCelluloidBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsCelluloidBodyColour1.o" "TradeCompoundsCelluloidBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsCelluloidBodyColour2.o" "TradeCompoundsCelluloidBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsCelluloidBodyColour3.o" "TradeCompoundsCelluloidBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsCelluloidStack.o1" "TradeCompoundsCelluloidBodyColour0.i1"
		;
connectAttr "TradeCompoundsCelluloidProcess.ocr" "TradeCompoundsCelluloidBodyColour1.i1"
		;
connectAttr "TradeCompoundsCelluloidContact.opr" "TradeCompoundsCelluloidBodyColour2.i1"
		;
connectAttr "TradeCompoundsCelluloidEdge.ocr" "TradeCompoundsCelluloidBodyColour3.i1"
		;
connectAttr "TradeCompoundsCelluloidBodyColour.o1" "TradeCompoundsCelluloidPigment.v"
		;
connectAttr "TradeCompoundsCelluloidBearing.o1" "TradeCompoundsCelluloidScatter.v"
		;
connectAttr "TradeCompoundsCelluloidPigment.oc" "TradeCompoundsCelluloid.transmission_color"
		;
connectAttr "TradeCompoundsCelluloidPigment.oc" "TradeCompoundsCelluloid.subsurface_color"
		;
connectAttr "TradeCompoundsCelluloidPigment.oc" "TradeCompoundsCelluloid.base_color"
		;
connectAttr "TradeCompoundsCelluloidScatter.ocr" "TradeCompoundsCelluloid.specular_roughness"
		;
connectAttr "TradeCompoundsCelluloidStrike.o" "TradeCompoundsCelluloid.n";
connectAttr "TradeCompoundsCelluloidProfile.o1" "TradeCompoundsCelluloidStrike.bv"
		;
connectAttr "TradeCompoundsCelluloid.out" "TradeCompoundsCelluloidSG.ss";
connectAttr "TradeCompoundsCelluloidBenchShape.iog" "TradeCompoundsCelluloidSG.dsm"
		 -na;
connectAttr "TradeCompoundsCelluloidSG.msg" "materialInfo16.sg";
connectAttr "TradeCompoundsCelluloidProfile.o1" "TradeCompoundsCelluloidReading.i1x"
		;
connectAttr "TradeCompoundsCelluloidScatter.ocr" "TradeCompoundsCelluloidReading.i1y"
		;
connectAttr "TradeCompoundsShellacMouldingBodyLayout.o" "TradeCompoundsShellacMouldingBody.uv"
		;
connectAttr "TradeCompoundsShellacMouldingBodyLayout.ofs" "TradeCompoundsShellacMouldingBody.fs"
		;
connectAttr "TradeCompoundsShellacMouldingProcessLayout.o" "TradeCompoundsShellacMouldingProcess.uv"
		;
connectAttr "TradeCompoundsShellacMouldingProcessLayout.ofs" "TradeCompoundsShellacMouldingProcess.fs"
		;
connectAttr "TradeCompoundsShellacMouldingInclusionChart.o" "TradeCompoundsShellacMouldingInclusion.uv"
		;
connectAttr "TradeCompoundsShellacMouldingInclusionChart.ofs" "TradeCompoundsShellacMouldingInclusion.fs"
		;
connectAttr "TradeCompoundsShellacMouldingInclusion.ocr" "TradeCompoundsShellacMouldingInclusionGauge.v"
		;
connectAttr "TradeCompoundsShellacMouldingGrainChart.o" "TradeCompoundsShellacMouldingGrain.uv"
		;
connectAttr "TradeCompoundsShellacMouldingGrainChart.ofs" "TradeCompoundsShellacMouldingGrain.fs"
		;
connectAttr "TradeCompoundsShellacMouldingGrain.ocr" "TradeCompoundsShellacMouldingGrainGauge.v"
		;
connectAttr "TradeCompoundsShellacMouldingEdgeChart.o" "TradeCompoundsShellacMouldingEdge.uv"
		;
connectAttr "TradeCompoundsShellacMouldingEdgeChart.ofs" "TradeCompoundsShellacMouldingEdge.fs"
		;
connectAttr "TradeCompoundsShellacMouldingEdge.ocr" "TradeCompoundsShellacMouldingEdgeGauge.v"
		;
connectAttr "TradeCompoundsShellacMouldingBody.ocr" "TradeCompoundsShellacMouldingPress.v"
		;
connectAttr "TradeCompoundsShellacMouldingImpression0.o" "TradeCompoundsShellacMouldingImpression.i1[0]"
		;
connectAttr "TradeCompoundsShellacMouldingImpression1.o" "TradeCompoundsShellacMouldingImpression.i1[1]"
		;
connectAttr "TradeCompoundsShellacMouldingImpression2.o" "TradeCompoundsShellacMouldingImpression.i1[2]"
		;
connectAttr "TradeCompoundsShellacMouldingBody.ocr" "TradeCompoundsShellacMouldingImpression0.i1"
		;
connectAttr "TradeCompoundsShellacMouldingProcess.ocr" "TradeCompoundsShellacMouldingImpression1.i1"
		;
connectAttr "TradeCompoundsShellacMouldingInclusionGauge.ocr" "TradeCompoundsShellacMouldingImpression2.i1"
		;
connectAttr "TradeCompoundsShellacMouldingProcess.ocr" "TradeCompoundsShellacMouldingVent.c1r"
		;
connectAttr "TradeCompoundsShellacMouldingInclusionGauge.ocr" "TradeCompoundsShellacMouldingVent.c2r"
		;
connectAttr "TradeCompoundsShellacMouldingPress.ocr" "TradeCompoundsShellacMouldingVent.b"
		;
connectAttr "TradeCompoundsShellacMouldingGrainGauge.ocr" "TradeCompoundsShellacMouldingContact.c1r"
		;
connectAttr "TradeCompoundsShellacMouldingEdgeGauge.ocr" "TradeCompoundsShellacMouldingContact.c2r"
		;
connectAttr "TradeCompoundsShellacMouldingProcess.ocr" "TradeCompoundsShellacMouldingContact.b"
		;
connectAttr "TradeCompoundsShellacMouldingBearing0.o" "TradeCompoundsShellacMouldingBearing.i1[0]"
		;
connectAttr "TradeCompoundsShellacMouldingBearing1.o" "TradeCompoundsShellacMouldingBearing.i1[1]"
		;
connectAttr "TradeCompoundsShellacMouldingBearing2.o" "TradeCompoundsShellacMouldingBearing.i1[2]"
		;
connectAttr "TradeCompoundsShellacMouldingBearing3.o" "TradeCompoundsShellacMouldingBearing.i1[3]"
		;
connectAttr "TradeCompoundsShellacMouldingImpression.o1" "TradeCompoundsShellacMouldingBearing0.i1"
		;
connectAttr "TradeCompoundsShellacMouldingContact.opr" "TradeCompoundsShellacMouldingBearing1.i1"
		;
connectAttr "TradeCompoundsShellacMouldingEdgeGauge.ocr" "TradeCompoundsShellacMouldingBearing2.i1"
		;
connectAttr "TradeCompoundsShellacMouldingInclusionGauge.ocr" "TradeCompoundsShellacMouldingBearing3.i1"
		;
connectAttr "TradeCompoundsShellacMouldingProfile0.o" "TradeCompoundsShellacMouldingProfile.i1[0]"
		;
connectAttr "TradeCompoundsShellacMouldingProfile1.o" "TradeCompoundsShellacMouldingProfile.i1[1]"
		;
connectAttr "TradeCompoundsShellacMouldingProfile2.o" "TradeCompoundsShellacMouldingProfile.i1[2]"
		;
connectAttr "TradeCompoundsShellacMouldingImpression.o1" "TradeCompoundsShellacMouldingProfile0.i1"
		;
connectAttr "TradeCompoundsShellacMouldingContact.opr" "TradeCompoundsShellacMouldingProfile1.i1"
		;
connectAttr "TradeCompoundsShellacMouldingGrainGauge.ocr" "TradeCompoundsShellacMouldingProfile2.i1"
		;
connectAttr "TradeCompoundsShellacMouldingBodyColour0.o" "TradeCompoundsShellacMouldingBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsShellacMouldingBodyColour1.o" "TradeCompoundsShellacMouldingBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsShellacMouldingBodyColour2.o" "TradeCompoundsShellacMouldingBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsShellacMouldingBodyColour3.o" "TradeCompoundsShellacMouldingBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsShellacMouldingVent.opr" "TradeCompoundsShellacMouldingBodyColour0.i1"
		;
connectAttr "TradeCompoundsShellacMouldingProcess.ocr" "TradeCompoundsShellacMouldingBodyColour1.i1"
		;
connectAttr "TradeCompoundsShellacMouldingContact.opr" "TradeCompoundsShellacMouldingBodyColour2.i1"
		;
connectAttr "TradeCompoundsShellacMouldingEdgeGauge.ocr" "TradeCompoundsShellacMouldingBodyColour3.i1"
		;
connectAttr "TradeCompoundsShellacMouldingBodyColour.o1" "TradeCompoundsShellacMouldingPigment.v"
		;
connectAttr "TradeCompoundsShellacMouldingBearing.o1" "TradeCompoundsShellacMouldingScatter.v"
		;
connectAttr "TradeCompoundsShellacMouldingPigment.oc" "TradeCompoundsShellacMoulding.subsurface_color"
		;
connectAttr "TradeCompoundsShellacMouldingPigment.oc" "TradeCompoundsShellacMoulding.base_color"
		;
connectAttr "TradeCompoundsShellacMouldingScatter.ocr" "TradeCompoundsShellacMoulding.specular_roughness"
		;
connectAttr "TradeCompoundsShellacMouldingStrike.o" "TradeCompoundsShellacMoulding.n"
		;
connectAttr "TradeCompoundsShellacMouldingProfile.o1" "TradeCompoundsShellacMouldingStrike.bv"
		;
connectAttr "TradeCompoundsShellacMoulding.out" "TradeCompoundsShellacMouldingSG.ss"
		;
connectAttr "TradeCompoundsShellacMouldingBenchShape.iog" "TradeCompoundsShellacMouldingSG.dsm"
		 -na;
connectAttr "TradeCompoundsShellacMouldingSG.msg" "materialInfo17.sg";
connectAttr "TradeCompoundsShellacMouldingProfile.o1" "TradeCompoundsShellacMouldingReading.i1x"
		;
connectAttr "TradeCompoundsShellacMouldingScatter.ocr" "TradeCompoundsShellacMouldingReading.i1y"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyLayout.o" "TradeCompoundsBoiledLeatherBody.uv"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyLayout.ofs" "TradeCompoundsBoiledLeatherBody.fs"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessChart.o" "TradeCompoundsBoiledLeatherProcess.uv"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessChart.ofs" "TradeCompoundsBoiledLeatherProcess.fs"
		;
connectAttr "TradeCompoundsBoiledLeatherProcess.ocr" "TradeCompoundsBoiledLeatherProcessGauge.v"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusionChart.o" "TradeCompoundsBoiledLeatherInclusion.uv"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusionChart.ofs" "TradeCompoundsBoiledLeatherInclusion.fs"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusion.ocr" "TradeCompoundsBoiledLeatherInclusionGauge.v"
		;
connectAttr "TradeCompoundsBoiledLeatherGrainChart.o" "TradeCompoundsBoiledLeatherGrain.uv"
		;
connectAttr "TradeCompoundsBoiledLeatherGrainChart.ofs" "TradeCompoundsBoiledLeatherGrain.fs"
		;
connectAttr "TradeCompoundsBoiledLeatherGrain.ocr" "TradeCompoundsBoiledLeatherGrainGauge.v"
		;
connectAttr "TradeCompoundsBoiledLeatherEdgeChart.o" "TradeCompoundsBoiledLeatherEdge.uv"
		;
connectAttr "TradeCompoundsBoiledLeatherEdgeChart.ofs" "TradeCompoundsBoiledLeatherEdge.fs"
		;
connectAttr "TradeCompoundsBoiledLeatherEdge.ocr" "TradeCompoundsBoiledLeatherEdgeGauge.v"
		;
connectAttr "TradeCompoundsBoiledLeatherBody.ocr" "TradeCompoundsBoiledLeatherPress.v"
		;
connectAttr "TradeCompoundsBoiledLeatherImpression0.o" "TradeCompoundsBoiledLeatherImpression.i1[0]"
		;
connectAttr "TradeCompoundsBoiledLeatherImpression1.o" "TradeCompoundsBoiledLeatherImpression.i1[1]"
		;
connectAttr "TradeCompoundsBoiledLeatherImpression2.o" "TradeCompoundsBoiledLeatherImpression.i1[2]"
		;
connectAttr "TradeCompoundsBoiledLeatherBody.ocr" "TradeCompoundsBoiledLeatherImpression0.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessGauge.ocr" "TradeCompoundsBoiledLeatherImpression1.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusionGauge.ocr" "TradeCompoundsBoiledLeatherImpression2.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessGauge.ocr" "TradeCompoundsBoiledLeatherVent.c1r"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusionGauge.ocr" "TradeCompoundsBoiledLeatherVent.c2r"
		;
connectAttr "TradeCompoundsBoiledLeatherPress.ocr" "TradeCompoundsBoiledLeatherVent.b"
		;
connectAttr "TradeCompoundsBoiledLeatherGrainGauge.ocr" "TradeCompoundsBoiledLeatherContact.c1r"
		;
connectAttr "TradeCompoundsBoiledLeatherEdgeGauge.ocr" "TradeCompoundsBoiledLeatherContact.c2r"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessGauge.ocr" "TradeCompoundsBoiledLeatherContact.b"
		;
connectAttr "TradeCompoundsBoiledLeatherBearing0.o" "TradeCompoundsBoiledLeatherBearing.i1[0]"
		;
connectAttr "TradeCompoundsBoiledLeatherBearing1.o" "TradeCompoundsBoiledLeatherBearing.i1[1]"
		;
connectAttr "TradeCompoundsBoiledLeatherBearing2.o" "TradeCompoundsBoiledLeatherBearing.i1[2]"
		;
connectAttr "TradeCompoundsBoiledLeatherBearing3.o" "TradeCompoundsBoiledLeatherBearing.i1[3]"
		;
connectAttr "TradeCompoundsBoiledLeatherImpression.o1" "TradeCompoundsBoiledLeatherBearing0.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherContact.opr" "TradeCompoundsBoiledLeatherBearing1.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherEdgeGauge.ocr" "TradeCompoundsBoiledLeatherBearing2.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherInclusionGauge.ocr" "TradeCompoundsBoiledLeatherBearing3.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherProfile0.o" "TradeCompoundsBoiledLeatherProfile.i1[0]"
		;
connectAttr "TradeCompoundsBoiledLeatherProfile1.o" "TradeCompoundsBoiledLeatherProfile.i1[1]"
		;
connectAttr "TradeCompoundsBoiledLeatherProfile2.o" "TradeCompoundsBoiledLeatherProfile.i1[2]"
		;
connectAttr "TradeCompoundsBoiledLeatherImpression.o1" "TradeCompoundsBoiledLeatherProfile0.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherContact.opr" "TradeCompoundsBoiledLeatherProfile1.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherGrainGauge.ocr" "TradeCompoundsBoiledLeatherProfile2.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyColour0.o" "TradeCompoundsBoiledLeatherBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyColour1.o" "TradeCompoundsBoiledLeatherBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyColour2.o" "TradeCompoundsBoiledLeatherBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyColour3.o" "TradeCompoundsBoiledLeatherBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsBoiledLeatherVent.opr" "TradeCompoundsBoiledLeatherBodyColour0.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherProcessGauge.ocr" "TradeCompoundsBoiledLeatherBodyColour1.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherContact.opr" "TradeCompoundsBoiledLeatherBodyColour2.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherEdgeGauge.ocr" "TradeCompoundsBoiledLeatherBodyColour3.i1"
		;
connectAttr "TradeCompoundsBoiledLeatherBodyColour.o1" "TradeCompoundsBoiledLeatherPigment.v"
		;
connectAttr "TradeCompoundsBoiledLeatherBearing.o1" "TradeCompoundsBoiledLeatherScatter.v"
		;
connectAttr "TradeCompoundsBoiledLeatherPigment.oc" "TradeCompoundsBoiledLeather.subsurface_color"
		;
connectAttr "TradeCompoundsBoiledLeatherPigment.oc" "TradeCompoundsBoiledLeather.base_color"
		;
connectAttr "TradeCompoundsBoiledLeatherScatter.ocr" "TradeCompoundsBoiledLeather.specular_roughness"
		;
connectAttr "TradeCompoundsBoiledLeatherStrike.o" "TradeCompoundsBoiledLeather.n"
		;
connectAttr "TradeCompoundsBoiledLeatherProfile.o1" "TradeCompoundsBoiledLeatherStrike.bv"
		;
connectAttr "TradeCompoundsBoiledLeather.out" "TradeCompoundsBoiledLeatherSG.ss"
		;
connectAttr "TradeCompoundsBoiledLeatherBenchShape.iog" "TradeCompoundsBoiledLeatherSG.dsm"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherSG.msg" "materialInfo18.sg";
connectAttr "TradeCompoundsBoiledLeatherProfile.o1" "TradeCompoundsBoiledLeatherReading.i1x"
		;
connectAttr "TradeCompoundsBoiledLeatherScatter.ocr" "TradeCompoundsBoiledLeatherReading.i1y"
		;
connectAttr "TradeCompoundsPressedCorkBodyChart.o" "TradeCompoundsPressedCorkBody.uv"
		;
connectAttr "TradeCompoundsPressedCorkBodyChart.ofs" "TradeCompoundsPressedCorkBody.fs"
		;
connectAttr "TradeCompoundsPressedCorkBody.ocr" "TradeCompoundsPressedCorkBodyGauge.v"
		;
connectAttr "TradeCompoundsPressedCorkProcessChart.o" "TradeCompoundsPressedCorkProcess.uv"
		;
connectAttr "TradeCompoundsPressedCorkProcessChart.ofs" "TradeCompoundsPressedCorkProcess.fs"
		;
connectAttr "TradeCompoundsPressedCorkProcess.ocr" "TradeCompoundsPressedCorkProcessGauge.v"
		;
connectAttr "TradeCompoundsPressedCorkInclusionChart.o" "TradeCompoundsPressedCorkInclusion.uv"
		;
connectAttr "TradeCompoundsPressedCorkInclusionChart.ofs" "TradeCompoundsPressedCorkInclusion.fs"
		;
connectAttr "TradeCompoundsPressedCorkInclusion.ocr" "TradeCompoundsPressedCorkInclusionGauge.v"
		;
connectAttr "TradeCompoundsPressedCorkGrainLayout.o" "TradeCompoundsPressedCorkGrain.uv"
		;
connectAttr "TradeCompoundsPressedCorkGrainLayout.ofs" "TradeCompoundsPressedCorkGrain.fs"
		;
connectAttr "TradeCompoundsPressedCorkEdgeChart.o" "TradeCompoundsPressedCorkEdge.uv"
		;
connectAttr "TradeCompoundsPressedCorkEdgeChart.ofs" "TradeCompoundsPressedCorkEdge.fs"
		;
connectAttr "TradeCompoundsPressedCorkEdge.ocr" "TradeCompoundsPressedCorkEdgeGauge.v"
		;
connectAttr "TradeCompoundsPressedCorkGrain.ocr" "TradeCompoundsPressedCorkGrains.c1r"
		;
connectAttr "TradeCompoundsPressedCorkInclusionGauge.ocr" "TradeCompoundsPressedCorkGrains.c2r"
		;
connectAttr "TradeCompoundsPressedCorkBodyGauge.ocr" "TradeCompoundsPressedCorkGrains.b"
		;
connectAttr "TradeCompoundsPressedCorkCompaction0.o" "TradeCompoundsPressedCorkCompaction.i1[0]"
		;
connectAttr "TradeCompoundsPressedCorkCompaction1.o" "TradeCompoundsPressedCorkCompaction.i1[1]"
		;
connectAttr "TradeCompoundsPressedCorkCompaction2.o" "TradeCompoundsPressedCorkCompaction.i1[2]"
		;
connectAttr "TradeCompoundsPressedCorkGrains.opr" "TradeCompoundsPressedCorkCompaction0.i1"
		;
connectAttr "TradeCompoundsPressedCorkProcessGauge.ocr" "TradeCompoundsPressedCorkCompaction1.i1"
		;
connectAttr "TradeCompoundsPressedCorkBodyGauge.ocr" "TradeCompoundsPressedCorkCompaction2.i1"
		;
connectAttr "TradeCompoundsPressedCorkBinder0.o" "TradeCompoundsPressedCorkBinder.i1[0]"
		;
connectAttr "TradeCompoundsPressedCorkBinder1.o" "TradeCompoundsPressedCorkBinder.i1[1]"
		;
connectAttr "TradeCompoundsPressedCorkBinder2.o" "TradeCompoundsPressedCorkBinder.i1[2]"
		;
connectAttr "TradeCompoundsPressedCorkProcessGauge.ocr" "TradeCompoundsPressedCorkBinder0.i1"
		;
connectAttr "TradeCompoundsPressedCorkBodyGauge.ocr" "TradeCompoundsPressedCorkBinder1.i1"
		;
connectAttr "TradeCompoundsPressedCorkGrains.opr" "TradeCompoundsPressedCorkBinder2.i1"
		;
connectAttr "TradeCompoundsPressedCorkGrain.ocr" "TradeCompoundsPressedCorkContact.c1r"
		;
connectAttr "TradeCompoundsPressedCorkEdgeGauge.ocr" "TradeCompoundsPressedCorkContact.c2r"
		;
connectAttr "TradeCompoundsPressedCorkProcessGauge.ocr" "TradeCompoundsPressedCorkContact.b"
		;
connectAttr "TradeCompoundsPressedCorkBearing0.o" "TradeCompoundsPressedCorkBearing.i1[0]"
		;
connectAttr "TradeCompoundsPressedCorkBearing1.o" "TradeCompoundsPressedCorkBearing.i1[1]"
		;
connectAttr "TradeCompoundsPressedCorkBearing2.o" "TradeCompoundsPressedCorkBearing.i1[2]"
		;
connectAttr "TradeCompoundsPressedCorkBearing3.o" "TradeCompoundsPressedCorkBearing.i1[3]"
		;
connectAttr "TradeCompoundsPressedCorkCompaction.o1" "TradeCompoundsPressedCorkBearing0.i1"
		;
connectAttr "TradeCompoundsPressedCorkContact.opr" "TradeCompoundsPressedCorkBearing1.i1"
		;
connectAttr "TradeCompoundsPressedCorkEdgeGauge.ocr" "TradeCompoundsPressedCorkBearing2.i1"
		;
connectAttr "TradeCompoundsPressedCorkInclusionGauge.ocr" "TradeCompoundsPressedCorkBearing3.i1"
		;
connectAttr "TradeCompoundsPressedCorkProfile0.o" "TradeCompoundsPressedCorkProfile.i1[0]"
		;
connectAttr "TradeCompoundsPressedCorkProfile1.o" "TradeCompoundsPressedCorkProfile.i1[1]"
		;
connectAttr "TradeCompoundsPressedCorkProfile2.o" "TradeCompoundsPressedCorkProfile.i1[2]"
		;
connectAttr "TradeCompoundsPressedCorkCompaction.o1" "TradeCompoundsPressedCorkProfile0.i1"
		;
connectAttr "TradeCompoundsPressedCorkContact.opr" "TradeCompoundsPressedCorkProfile1.i1"
		;
connectAttr "TradeCompoundsPressedCorkGrain.ocr" "TradeCompoundsPressedCorkProfile2.i1"
		;
connectAttr "TradeCompoundsPressedCorkBodyColour0.o" "TradeCompoundsPressedCorkBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsPressedCorkBodyColour1.o" "TradeCompoundsPressedCorkBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsPressedCorkBodyColour2.o" "TradeCompoundsPressedCorkBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsPressedCorkBodyColour3.o" "TradeCompoundsPressedCorkBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsPressedCorkBinder.o1" "TradeCompoundsPressedCorkBodyColour0.i1"
		;
connectAttr "TradeCompoundsPressedCorkProcessGauge.ocr" "TradeCompoundsPressedCorkBodyColour1.i1"
		;
connectAttr "TradeCompoundsPressedCorkContact.opr" "TradeCompoundsPressedCorkBodyColour2.i1"
		;
connectAttr "TradeCompoundsPressedCorkEdgeGauge.ocr" "TradeCompoundsPressedCorkBodyColour3.i1"
		;
connectAttr "TradeCompoundsPressedCorkBodyColour.o1" "TradeCompoundsPressedCorkPigment.v"
		;
connectAttr "TradeCompoundsPressedCorkBearing.o1" "TradeCompoundsPressedCorkScatter.v"
		;
connectAttr "TradeCompoundsPressedCorkPigment.oc" "TradeCompoundsPressedCork.subsurface_color"
		;
connectAttr "TradeCompoundsPressedCorkPigment.oc" "TradeCompoundsPressedCork.base_color"
		;
connectAttr "TradeCompoundsPressedCorkScatter.ocr" "TradeCompoundsPressedCork.specular_roughness"
		;
connectAttr "TradeCompoundsPressedCorkStrike.o" "TradeCompoundsPressedCork.n";
connectAttr "TradeCompoundsPressedCorkProfile.o1" "TradeCompoundsPressedCorkStrike.bv"
		;
connectAttr "TradeCompoundsPressedCork.out" "TradeCompoundsPressedCorkSG.ss";
connectAttr "TradeCompoundsPressedCorkBenchShape.iog" "TradeCompoundsPressedCorkSG.dsm"
		 -na;
connectAttr "TradeCompoundsPressedCorkSG.msg" "materialInfo19.sg";
connectAttr "TradeCompoundsPressedCorkProfile.o1" "TradeCompoundsPressedCorkReading.i1x"
		;
connectAttr "TradeCompoundsPressedCorkScatter.ocr" "TradeCompoundsPressedCorkReading.i1y"
		;
connectAttr "TradeCompoundsHardenedFibreBodyLayout.o" "TradeCompoundsHardenedFibreBody.uv"
		;
connectAttr "TradeCompoundsHardenedFibreBodyLayout.ofs" "TradeCompoundsHardenedFibreBody.fs"
		;
connectAttr "TradeCompoundsHardenedFibreProcessLayout.o" "TradeCompoundsHardenedFibreProcess.uv"
		;
connectAttr "TradeCompoundsHardenedFibreProcessLayout.ofs" "TradeCompoundsHardenedFibreProcess.fs"
		;
connectAttr "TradeCompoundsHardenedFibreInclusionChart.o" "TradeCompoundsHardenedFibreInclusion.uv"
		;
connectAttr "TradeCompoundsHardenedFibreInclusionChart.ofs" "TradeCompoundsHardenedFibreInclusion.fs"
		;
connectAttr "TradeCompoundsHardenedFibreInclusion.ocr" "TradeCompoundsHardenedFibreInclusionGauge.v"
		;
connectAttr "TradeCompoundsHardenedFibreGrainLayout.o" "TradeCompoundsHardenedFibreGrain.uv"
		;
connectAttr "TradeCompoundsHardenedFibreGrainLayout.ofs" "TradeCompoundsHardenedFibreGrain.fs"
		;
connectAttr "TradeCompoundsHardenedFibreEdgeChart.o" "TradeCompoundsHardenedFibreEdge.uv"
		;
connectAttr "TradeCompoundsHardenedFibreEdgeChart.ofs" "TradeCompoundsHardenedFibreEdge.fs"
		;
connectAttr "TradeCompoundsHardenedFibreEdge.ocr" "TradeCompoundsHardenedFibreEdgeGauge.v"
		;
connectAttr "TradeCompoundsHardenedFibreBody.ocr" "TradeCompoundsHardenedFibreContour.v"
		;
connectAttr "TradeCompoundsHardenedFibreContour.ocr" "TradeCompoundsHardenedFibrePlies.c1r"
		;
connectAttr "TradeCompoundsHardenedFibreInclusionGauge.ocr" "TradeCompoundsHardenedFibrePlies.c2r"
		;
connectAttr "TradeCompoundsHardenedFibreProcess.ocr" "TradeCompoundsHardenedFibrePlies.b"
		;
connectAttr "TradeCompoundsHardenedFibreStack0.o" "TradeCompoundsHardenedFibreStack.i1[0]"
		;
connectAttr "TradeCompoundsHardenedFibreStack1.o" "TradeCompoundsHardenedFibreStack.i1[1]"
		;
connectAttr "TradeCompoundsHardenedFibreStack2.o" "TradeCompoundsHardenedFibreStack.i1[2]"
		;
connectAttr "TradeCompoundsHardenedFibreProcess.ocr" "TradeCompoundsHardenedFibreStack0.i1"
		;
connectAttr "TradeCompoundsHardenedFibreContour.ocr" "TradeCompoundsHardenedFibreStack1.i1"
		;
connectAttr "TradeCompoundsHardenedFibreInclusionGauge.ocr" "TradeCompoundsHardenedFibreStack2.i1"
		;
connectAttr "TradeCompoundsHardenedFibreGrain.ocr" "TradeCompoundsHardenedFibreContact.c1r"
		;
connectAttr "TradeCompoundsHardenedFibreEdgeGauge.ocr" "TradeCompoundsHardenedFibreContact.c2r"
		;
connectAttr "TradeCompoundsHardenedFibreProcess.ocr" "TradeCompoundsHardenedFibreContact.b"
		;
connectAttr "TradeCompoundsHardenedFibreBearing0.o" "TradeCompoundsHardenedFibreBearing.i1[0]"
		;
connectAttr "TradeCompoundsHardenedFibreBearing1.o" "TradeCompoundsHardenedFibreBearing.i1[1]"
		;
connectAttr "TradeCompoundsHardenedFibreBearing2.o" "TradeCompoundsHardenedFibreBearing.i1[2]"
		;
connectAttr "TradeCompoundsHardenedFibreBearing3.o" "TradeCompoundsHardenedFibreBearing.i1[3]"
		;
connectAttr "TradeCompoundsHardenedFibrePlies.opr" "TradeCompoundsHardenedFibreBearing0.i1"
		;
connectAttr "TradeCompoundsHardenedFibreContact.opr" "TradeCompoundsHardenedFibreBearing1.i1"
		;
connectAttr "TradeCompoundsHardenedFibreEdgeGauge.ocr" "TradeCompoundsHardenedFibreBearing2.i1"
		;
connectAttr "TradeCompoundsHardenedFibreInclusionGauge.ocr" "TradeCompoundsHardenedFibreBearing3.i1"
		;
connectAttr "TradeCompoundsHardenedFibreProfile0.o" "TradeCompoundsHardenedFibreProfile.i1[0]"
		;
connectAttr "TradeCompoundsHardenedFibreProfile1.o" "TradeCompoundsHardenedFibreProfile.i1[1]"
		;
connectAttr "TradeCompoundsHardenedFibreProfile2.o" "TradeCompoundsHardenedFibreProfile.i1[2]"
		;
connectAttr "TradeCompoundsHardenedFibrePlies.opr" "TradeCompoundsHardenedFibreProfile0.i1"
		;
connectAttr "TradeCompoundsHardenedFibreContact.opr" "TradeCompoundsHardenedFibreProfile1.i1"
		;
connectAttr "TradeCompoundsHardenedFibreGrain.ocr" "TradeCompoundsHardenedFibreProfile2.i1"
		;
connectAttr "TradeCompoundsHardenedFibreBodyColour0.o" "TradeCompoundsHardenedFibreBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsHardenedFibreBodyColour1.o" "TradeCompoundsHardenedFibreBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsHardenedFibreBodyColour2.o" "TradeCompoundsHardenedFibreBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsHardenedFibreBodyColour3.o" "TradeCompoundsHardenedFibreBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsHardenedFibreStack.o1" "TradeCompoundsHardenedFibreBodyColour0.i1"
		;
connectAttr "TradeCompoundsHardenedFibreProcess.ocr" "TradeCompoundsHardenedFibreBodyColour1.i1"
		;
connectAttr "TradeCompoundsHardenedFibreContact.opr" "TradeCompoundsHardenedFibreBodyColour2.i1"
		;
connectAttr "TradeCompoundsHardenedFibreEdgeGauge.ocr" "TradeCompoundsHardenedFibreBodyColour3.i1"
		;
connectAttr "TradeCompoundsHardenedFibreBodyColour.o1" "TradeCompoundsHardenedFibrePigment.v"
		;
connectAttr "TradeCompoundsHardenedFibreBearing.o1" "TradeCompoundsHardenedFibreScatter.v"
		;
connectAttr "TradeCompoundsHardenedFibrePigment.oc" "TradeCompoundsHardenedFibre.subsurface_color"
		;
connectAttr "TradeCompoundsHardenedFibrePigment.oc" "TradeCompoundsHardenedFibre.base_color"
		;
connectAttr "TradeCompoundsHardenedFibreScatter.ocr" "TradeCompoundsHardenedFibre.specular_roughness"
		;
connectAttr "TradeCompoundsHardenedFibreStrike.o" "TradeCompoundsHardenedFibre.n"
		;
connectAttr "TradeCompoundsHardenedFibreProfile.o1" "TradeCompoundsHardenedFibreStrike.bv"
		;
connectAttr "TradeCompoundsHardenedFibre.out" "TradeCompoundsHardenedFibreSG.ss"
		;
connectAttr "TradeCompoundsHardenedFibreBenchShape.iog" "TradeCompoundsHardenedFibreSG.dsm"
		 -na;
connectAttr "TradeCompoundsHardenedFibreSG.msg" "materialInfo20.sg";
connectAttr "TradeCompoundsHardenedFibreProfile.o1" "TradeCompoundsHardenedFibreReading.i1x"
		;
connectAttr "TradeCompoundsHardenedFibreScatter.ocr" "TradeCompoundsHardenedFibreReading.i1y"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyLayout.o" "TradeCompoundsCompositionOrnamentBody.uv"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyLayout.ofs" "TradeCompoundsCompositionOrnamentBody.fs"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcessLayout.o" "TradeCompoundsCompositionOrnamentProcess.uv"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcessLayout.ofs" "TradeCompoundsCompositionOrnamentProcess.fs"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusionChart.o" "TradeCompoundsCompositionOrnamentInclusion.uv"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusionChart.ofs" "TradeCompoundsCompositionOrnamentInclusion.fs"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusion.ocr" "TradeCompoundsCompositionOrnamentInclusionGauge.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentGrainChart.o" "TradeCompoundsCompositionOrnamentGrain.uv"
		;
connectAttr "TradeCompoundsCompositionOrnamentGrainChart.ofs" "TradeCompoundsCompositionOrnamentGrain.fs"
		;
connectAttr "TradeCompoundsCompositionOrnamentGrain.ocr" "TradeCompoundsCompositionOrnamentGrainGauge.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdgeChart.o" "TradeCompoundsCompositionOrnamentEdge.uv"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdgeChart.ofs" "TradeCompoundsCompositionOrnamentEdge.fs"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdge.ocr" "TradeCompoundsCompositionOrnamentEdgeGauge.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentBody.ocr" "TradeCompoundsCompositionOrnamentPress.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentImpression0.o" "TradeCompoundsCompositionOrnamentImpression.i1[0]"
		;
connectAttr "TradeCompoundsCompositionOrnamentImpression1.o" "TradeCompoundsCompositionOrnamentImpression.i1[1]"
		;
connectAttr "TradeCompoundsCompositionOrnamentImpression2.o" "TradeCompoundsCompositionOrnamentImpression.i1[2]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBody.ocr" "TradeCompoundsCompositionOrnamentImpression0.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcess.ocr" "TradeCompoundsCompositionOrnamentImpression1.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusionGauge.ocr" "TradeCompoundsCompositionOrnamentImpression2.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcess.ocr" "TradeCompoundsCompositionOrnamentVent.c1r"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusionGauge.ocr" "TradeCompoundsCompositionOrnamentVent.c2r"
		;
connectAttr "TradeCompoundsCompositionOrnamentPress.ocr" "TradeCompoundsCompositionOrnamentVent.b"
		;
connectAttr "TradeCompoundsCompositionOrnamentGrainGauge.ocr" "TradeCompoundsCompositionOrnamentContact.c1r"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdgeGauge.ocr" "TradeCompoundsCompositionOrnamentContact.c2r"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcess.ocr" "TradeCompoundsCompositionOrnamentContact.b"
		;
connectAttr "TradeCompoundsCompositionOrnamentBearing0.o" "TradeCompoundsCompositionOrnamentBearing.i1[0]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBearing1.o" "TradeCompoundsCompositionOrnamentBearing.i1[1]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBearing2.o" "TradeCompoundsCompositionOrnamentBearing.i1[2]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBearing3.o" "TradeCompoundsCompositionOrnamentBearing.i1[3]"
		;
connectAttr "TradeCompoundsCompositionOrnamentImpression.o1" "TradeCompoundsCompositionOrnamentBearing0.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentContact.opr" "TradeCompoundsCompositionOrnamentBearing1.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdgeGauge.ocr" "TradeCompoundsCompositionOrnamentBearing2.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentInclusionGauge.ocr" "TradeCompoundsCompositionOrnamentBearing3.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentProfile0.o" "TradeCompoundsCompositionOrnamentProfile.i1[0]"
		;
connectAttr "TradeCompoundsCompositionOrnamentProfile1.o" "TradeCompoundsCompositionOrnamentProfile.i1[1]"
		;
connectAttr "TradeCompoundsCompositionOrnamentProfile2.o" "TradeCompoundsCompositionOrnamentProfile.i1[2]"
		;
connectAttr "TradeCompoundsCompositionOrnamentImpression.o1" "TradeCompoundsCompositionOrnamentProfile0.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentContact.opr" "TradeCompoundsCompositionOrnamentProfile1.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentGrainGauge.ocr" "TradeCompoundsCompositionOrnamentProfile2.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour0.o" "TradeCompoundsCompositionOrnamentBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour1.o" "TradeCompoundsCompositionOrnamentBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour2.o" "TradeCompoundsCompositionOrnamentBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour3.o" "TradeCompoundsCompositionOrnamentBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsCompositionOrnamentVent.opr" "TradeCompoundsCompositionOrnamentBodyColour0.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentProcess.ocr" "TradeCompoundsCompositionOrnamentBodyColour1.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentContact.opr" "TradeCompoundsCompositionOrnamentBodyColour2.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentEdgeGauge.ocr" "TradeCompoundsCompositionOrnamentBodyColour3.i1"
		;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour.o1" "TradeCompoundsCompositionOrnamentPigment.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentBearing.o1" "TradeCompoundsCompositionOrnamentScatter.v"
		;
connectAttr "TradeCompoundsCompositionOrnamentPigment.oc" "TradeCompoundsCompositionOrnament.subsurface_color"
		;
connectAttr "TradeCompoundsCompositionOrnamentPigment.oc" "TradeCompoundsCompositionOrnament.base_color"
		;
connectAttr "TradeCompoundsCompositionOrnamentScatter.ocr" "TradeCompoundsCompositionOrnament.specular_roughness"
		;
connectAttr "TradeCompoundsCompositionOrnamentStrike.o" "TradeCompoundsCompositionOrnament.n"
		;
connectAttr "TradeCompoundsCompositionOrnamentProfile.o1" "TradeCompoundsCompositionOrnamentStrike.bv"
		;
connectAttr "TradeCompoundsCompositionOrnament.out" "TradeCompoundsCompositionOrnamentSG.ss"
		;
connectAttr "TradeCompoundsCompositionOrnamentBenchShape.iog" "TradeCompoundsCompositionOrnamentSG.dsm"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentSG.msg" "materialInfo21.sg";
connectAttr "TradeCompoundsCompositionOrnamentProfile.o1" "TradeCompoundsCompositionOrnamentReading.i1x"
		;
connectAttr "TradeCompoundsCompositionOrnamentScatter.ocr" "TradeCompoundsCompositionOrnamentReading.i1y"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyChart.o" "TradeCompoundsMarbledVulcaniteStockBody.uv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyChart.ofs" "TradeCompoundsMarbledVulcaniteStockBody.fs"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBody.ocr" "TradeCompoundsMarbledVulcaniteStockBodyGauge.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcessLayout.o" "TradeCompoundsMarbledVulcaniteStockProcess.uv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcessLayout.ofs" "TradeCompoundsMarbledVulcaniteStockProcess.fs"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionChart.o" "TradeCompoundsMarbledVulcaniteStockInclusion.uv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionChart.ofs" "TradeCompoundsMarbledVulcaniteStockInclusion.fs"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusion.ocr" "TradeCompoundsMarbledVulcaniteStockInclusionGauge.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrainLayout.o" "TradeCompoundsMarbledVulcaniteStockGrain.uv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrainLayout.ofs" "TradeCompoundsMarbledVulcaniteStockGrain.fs"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeChart.o" "TradeCompoundsMarbledVulcaniteStockEdge.uv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeChart.ofs" "TradeCompoundsMarbledVulcaniteStockEdge.fs"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdge.ocr" "TradeCompoundsMarbledVulcaniteStockEdgeGauge.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyGauge.ocr" "TradeCompoundsMarbledVulcaniteStockContour.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockContour.ocr" "TradeCompoundsMarbledVulcaniteStockPlies.c1r"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionGauge.ocr" "TradeCompoundsMarbledVulcaniteStockPlies.c2r"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcess.ocr" "TradeCompoundsMarbledVulcaniteStockPlies.b"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack0.o" "TradeCompoundsMarbledVulcaniteStockStack.i1[0]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack1.o" "TradeCompoundsMarbledVulcaniteStockStack.i1[1]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack2.o" "TradeCompoundsMarbledVulcaniteStockStack.i1[2]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcess.ocr" "TradeCompoundsMarbledVulcaniteStockStack0.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockContour.ocr" "TradeCompoundsMarbledVulcaniteStockStack1.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionGauge.ocr" "TradeCompoundsMarbledVulcaniteStockStack2.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrain.ocr" "TradeCompoundsMarbledVulcaniteStockContact.c1r"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeGauge.ocr" "TradeCompoundsMarbledVulcaniteStockContact.c2r"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcess.ocr" "TradeCompoundsMarbledVulcaniteStockContact.b"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing0.o" "TradeCompoundsMarbledVulcaniteStockBearing.i1[0]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing1.o" "TradeCompoundsMarbledVulcaniteStockBearing.i1[1]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing2.o" "TradeCompoundsMarbledVulcaniteStockBearing.i1[2]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing3.o" "TradeCompoundsMarbledVulcaniteStockBearing.i1[3]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockPlies.opr" "TradeCompoundsMarbledVulcaniteStockBearing0.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockContact.opr" "TradeCompoundsMarbledVulcaniteStockBearing1.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeGauge.ocr" "TradeCompoundsMarbledVulcaniteStockBearing2.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionGauge.ocr" "TradeCompoundsMarbledVulcaniteStockBearing3.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile0.o" "TradeCompoundsMarbledVulcaniteStockProfile.i1[0]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile1.o" "TradeCompoundsMarbledVulcaniteStockProfile.i1[1]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile2.o" "TradeCompoundsMarbledVulcaniteStockProfile.i1[2]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockPlies.opr" "TradeCompoundsMarbledVulcaniteStockProfile0.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockContact.opr" "TradeCompoundsMarbledVulcaniteStockProfile1.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrain.ocr" "TradeCompoundsMarbledVulcaniteStockProfile2.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour0.o" "TradeCompoundsMarbledVulcaniteStockBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour1.o" "TradeCompoundsMarbledVulcaniteStockBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour2.o" "TradeCompoundsMarbledVulcaniteStockBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour3.o" "TradeCompoundsMarbledVulcaniteStockBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack.o1" "TradeCompoundsMarbledVulcaniteStockBodyColour0.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcess.ocr" "TradeCompoundsMarbledVulcaniteStockBodyColour1.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockContact.opr" "TradeCompoundsMarbledVulcaniteStockBodyColour2.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeGauge.ocr" "TradeCompoundsMarbledVulcaniteStockBodyColour3.i1"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour.o1" "TradeCompoundsMarbledVulcaniteStockPigment.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing.o1" "TradeCompoundsMarbledVulcaniteStockScatter.v"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockPigment.oc" "TradeCompoundsMarbledVulcaniteStock.base_color"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockScatter.ocr" "TradeCompoundsMarbledVulcaniteStock.specular_roughness"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockStrike.o" "TradeCompoundsMarbledVulcaniteStock.n"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile.o1" "TradeCompoundsMarbledVulcaniteStockStrike.bv"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStock.out" "TradeCompoundsMarbledVulcaniteStockSG.ss"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockBenchShape.iog" "TradeCompoundsMarbledVulcaniteStockSG.dsm"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockSG.msg" "materialInfo22.sg";
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile.o1" "TradeCompoundsMarbledVulcaniteStockReading.i1x"
		;
connectAttr "TradeCompoundsMarbledVulcaniteStockScatter.ocr" "TradeCompoundsMarbledVulcaniteStockReading.i1y"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyLayout.o" "TradeCompoundsGuttaPerchaCableJacketBody.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyLayout.ofs" "TradeCompoundsGuttaPerchaCableJacketBody.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessChart.o" "TradeCompoundsGuttaPerchaCableJacketProcess.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessChart.ofs" "TradeCompoundsGuttaPerchaCableJacketProcess.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcess.ocr" "TradeCompoundsGuttaPerchaCableJacketProcessGauge.v"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionChart.o" "TradeCompoundsGuttaPerchaCableJacketInclusion.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionChart.ofs" "TradeCompoundsGuttaPerchaCableJacketInclusion.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusion.ocr" "TradeCompoundsGuttaPerchaCableJacketInclusionGauge.v"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrainLayout.o" "TradeCompoundsGuttaPerchaCableJacketGrain.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrainLayout.ofs" "TradeCompoundsGuttaPerchaCableJacketGrain.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeChart.o" "TradeCompoundsGuttaPerchaCableJacketEdge.uv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeChart.ofs" "TradeCompoundsGuttaPerchaCableJacketEdge.fs"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdge.ocr" "TradeCompoundsGuttaPerchaCableJacketEdgeGauge.v"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw0.o" "TradeCompoundsGuttaPerchaCableJacketDraw.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw1.o" "TradeCompoundsGuttaPerchaCableJacketDraw.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketDraw0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBody.ocr" "TradeCompoundsGuttaPerchaCableJacketDraw1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw.o1" "TradeCompoundsGuttaPerchaCableJacketRoller.c1r"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketRoller.c2r"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBody.ocr" "TradeCompoundsGuttaPerchaCableJacketRoller.b"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon0.o" "TradeCompoundsGuttaPerchaCableJacketRibbon.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon1.o" "TradeCompoundsGuttaPerchaCableJacketRibbon.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon2.o" "TradeCompoundsGuttaPerchaCableJacketRibbon.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBody.ocr" "TradeCompoundsGuttaPerchaCableJacketRibbon0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw.o1" "TradeCompoundsGuttaPerchaCableJacketRibbon1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketRibbon2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrain.ocr" "TradeCompoundsGuttaPerchaCableJacketContact.c1r"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketContact.c2r"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketContact.b"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing0.o" "TradeCompoundsGuttaPerchaCableJacketBearing.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing1.o" "TradeCompoundsGuttaPerchaCableJacketBearing.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing2.o" "TradeCompoundsGuttaPerchaCableJacketBearing.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing3.o" "TradeCompoundsGuttaPerchaCableJacketBearing.i1[3]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRoller.opr" "TradeCompoundsGuttaPerchaCableJacketBearing0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketContact.opr" "TradeCompoundsGuttaPerchaCableJacketBearing1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketBearing2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketBearing3.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile0.o" "TradeCompoundsGuttaPerchaCableJacketProfile.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile1.o" "TradeCompoundsGuttaPerchaCableJacketProfile.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile2.o" "TradeCompoundsGuttaPerchaCableJacketProfile.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRoller.opr" "TradeCompoundsGuttaPerchaCableJacketProfile0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketContact.opr" "TradeCompoundsGuttaPerchaCableJacketProfile1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrain.ocr" "TradeCompoundsGuttaPerchaCableJacketProfile2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour0.o" "TradeCompoundsGuttaPerchaCableJacketBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour1.o" "TradeCompoundsGuttaPerchaCableJacketBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour2.o" "TradeCompoundsGuttaPerchaCableJacketBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour3.o" "TradeCompoundsGuttaPerchaCableJacketBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon.o1" "TradeCompoundsGuttaPerchaCableJacketBodyColour0.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketBodyColour1.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketContact.opr" "TradeCompoundsGuttaPerchaCableJacketBodyColour2.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeGauge.ocr" "TradeCompoundsGuttaPerchaCableJacketBodyColour3.i1"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour.o1" "TradeCompoundsGuttaPerchaCableJacketPigment.v"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing.o1" "TradeCompoundsGuttaPerchaCableJacketScatter.v"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketPigment.oc" "TradeCompoundsGuttaPerchaCableJacket.subsurface_color"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketPigment.oc" "TradeCompoundsGuttaPerchaCableJacket.base_color"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketScatter.ocr" "TradeCompoundsGuttaPerchaCableJacket.specular_roughness"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketStrike.o" "TradeCompoundsGuttaPerchaCableJacket.n"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile.o1" "TradeCompoundsGuttaPerchaCableJacketStrike.bv"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacket.out" "TradeCompoundsGuttaPerchaCableJacketSG.ss"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBenchShape.iog" "TradeCompoundsGuttaPerchaCableJacketSG.dsm"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketSG.msg" "materialInfo23.sg";
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile.o1" "TradeCompoundsGuttaPerchaCableJacketReading.i1x"
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketScatter.ocr" "TradeCompoundsGuttaPerchaCableJacketReading.i1y"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyLayout.o" "TradeCompoundsPressedHornCombBackBody.uv"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyLayout.ofs" "TradeCompoundsPressedHornCombBackBody.fs"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcessLayout.o" "TradeCompoundsPressedHornCombBackProcess.uv"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcessLayout.ofs" "TradeCompoundsPressedHornCombBackProcess.fs"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusionChart.o" "TradeCompoundsPressedHornCombBackInclusion.uv"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusionChart.ofs" "TradeCompoundsPressedHornCombBackInclusion.fs"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusion.ocr" "TradeCompoundsPressedHornCombBackInclusionGauge.v"
		;
connectAttr "TradeCompoundsPressedHornCombBackGrainLayout.o" "TradeCompoundsPressedHornCombBackGrain.uv"
		;
connectAttr "TradeCompoundsPressedHornCombBackGrainLayout.ofs" "TradeCompoundsPressedHornCombBackGrain.fs"
		;
connectAttr "TradeCompoundsPressedHornCombBackEdgeLayout.o" "TradeCompoundsPressedHornCombBackEdge.uv"
		;
connectAttr "TradeCompoundsPressedHornCombBackEdgeLayout.ofs" "TradeCompoundsPressedHornCombBackEdge.fs"
		;
connectAttr "TradeCompoundsPressedHornCombBackBody.ocr" "TradeCompoundsPressedHornCombBackKeyway.v"
		;
connectAttr "TradeCompoundsPressedHornCombBackDam0.o" "TradeCompoundsPressedHornCombBackDam.i1[0]"
		;
connectAttr "TradeCompoundsPressedHornCombBackDam1.o" "TradeCompoundsPressedHornCombBackDam.i1[1]"
		;
connectAttr "TradeCompoundsPressedHornCombBackDam2.o" "TradeCompoundsPressedHornCombBackDam.i1[2]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBody.ocr" "TradeCompoundsPressedHornCombBackDam0.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcess.ocr" "TradeCompoundsPressedHornCombBackDam1.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusionGauge.ocr" "TradeCompoundsPressedHornCombBackDam2.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcess.ocr" "TradeCompoundsPressedHornCombBackSet.c1r"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusionGauge.ocr" "TradeCompoundsPressedHornCombBackSet.c2r"
		;
connectAttr "TradeCompoundsPressedHornCombBackKeyway.ocr" "TradeCompoundsPressedHornCombBackSet.b"
		;
connectAttr "TradeCompoundsPressedHornCombBackGrain.ocr" "TradeCompoundsPressedHornCombBackContact.c1r"
		;
connectAttr "TradeCompoundsPressedHornCombBackEdge.ocr" "TradeCompoundsPressedHornCombBackContact.c2r"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcess.ocr" "TradeCompoundsPressedHornCombBackContact.b"
		;
connectAttr "TradeCompoundsPressedHornCombBackBearing0.o" "TradeCompoundsPressedHornCombBackBearing.i1[0]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBearing1.o" "TradeCompoundsPressedHornCombBackBearing.i1[1]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBearing2.o" "TradeCompoundsPressedHornCombBackBearing.i1[2]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBearing3.o" "TradeCompoundsPressedHornCombBackBearing.i1[3]"
		;
connectAttr "TradeCompoundsPressedHornCombBackDam.o1" "TradeCompoundsPressedHornCombBackBearing0.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackContact.opr" "TradeCompoundsPressedHornCombBackBearing1.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackEdge.ocr" "TradeCompoundsPressedHornCombBackBearing2.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackInclusionGauge.ocr" "TradeCompoundsPressedHornCombBackBearing3.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackProfile0.o" "TradeCompoundsPressedHornCombBackProfile.i1[0]"
		;
connectAttr "TradeCompoundsPressedHornCombBackProfile1.o" "TradeCompoundsPressedHornCombBackProfile.i1[1]"
		;
connectAttr "TradeCompoundsPressedHornCombBackProfile2.o" "TradeCompoundsPressedHornCombBackProfile.i1[2]"
		;
connectAttr "TradeCompoundsPressedHornCombBackDam.o1" "TradeCompoundsPressedHornCombBackProfile0.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackContact.opr" "TradeCompoundsPressedHornCombBackProfile1.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackGrain.ocr" "TradeCompoundsPressedHornCombBackProfile2.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour0.o" "TradeCompoundsPressedHornCombBackBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour1.o" "TradeCompoundsPressedHornCombBackBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour2.o" "TradeCompoundsPressedHornCombBackBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour3.o" "TradeCompoundsPressedHornCombBackBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsPressedHornCombBackSet.opr" "TradeCompoundsPressedHornCombBackBodyColour0.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackProcess.ocr" "TradeCompoundsPressedHornCombBackBodyColour1.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackContact.opr" "TradeCompoundsPressedHornCombBackBodyColour2.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackEdge.ocr" "TradeCompoundsPressedHornCombBackBodyColour3.i1"
		;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour.o1" "TradeCompoundsPressedHornCombBackPigment.v"
		;
connectAttr "TradeCompoundsPressedHornCombBackBearing.o1" "TradeCompoundsPressedHornCombBackScatter.v"
		;
connectAttr "TradeCompoundsPressedHornCombBackPigment.oc" "TradeCompoundsPressedHornCombBack.transmission_color"
		;
connectAttr "TradeCompoundsPressedHornCombBackPigment.oc" "TradeCompoundsPressedHornCombBack.subsurface_color"
		;
connectAttr "TradeCompoundsPressedHornCombBackPigment.oc" "TradeCompoundsPressedHornCombBack.base_color"
		;
connectAttr "TradeCompoundsPressedHornCombBackScatter.ocr" "TradeCompoundsPressedHornCombBack.specular_roughness"
		;
connectAttr "TradeCompoundsPressedHornCombBackStrike.o" "TradeCompoundsPressedHornCombBack.n"
		;
connectAttr "TradeCompoundsPressedHornCombBackProfile.o1" "TradeCompoundsPressedHornCombBackStrike.bv"
		;
connectAttr "TradeCompoundsPressedHornCombBack.out" "TradeCompoundsPressedHornCombBackSG.ss"
		;
connectAttr "TradeCompoundsPressedHornCombBackBenchShape.iog" "TradeCompoundsPressedHornCombBackSG.dsm"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackSG.msg" "materialInfo24.sg";
connectAttr "TradeCompoundsPressedHornCombBackProfile.o1" "TradeCompoundsPressedHornCombBackReading.i1x"
		;
connectAttr "TradeCompoundsPressedHornCombBackScatter.ocr" "TradeCompoundsPressedHornCombBackReading.i1y"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyLayout.o" "TradeCompoundsPapierMacheCarcassBody.uv"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyLayout.ofs" "TradeCompoundsPapierMacheCarcassBody.fs"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessChart.o" "TradeCompoundsPapierMacheCarcassProcess.uv"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessChart.ofs" "TradeCompoundsPapierMacheCarcassProcess.fs"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcess.ocr" "TradeCompoundsPapierMacheCarcassProcessGauge.v"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionChart.o" "TradeCompoundsPapierMacheCarcassInclusion.uv"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionChart.ofs" "TradeCompoundsPapierMacheCarcassInclusion.fs"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusion.ocr" "TradeCompoundsPapierMacheCarcassInclusionGauge.v"
		;
connectAttr "TradeCompoundsPapierMacheCarcassGrainLayout.o" "TradeCompoundsPapierMacheCarcassGrain.uv"
		;
connectAttr "TradeCompoundsPapierMacheCarcassGrainLayout.ofs" "TradeCompoundsPapierMacheCarcassGrain.fs"
		;
connectAttr "TradeCompoundsPapierMacheCarcassEdgeLayout.o" "TradeCompoundsPapierMacheCarcassEdge.uv"
		;
connectAttr "TradeCompoundsPapierMacheCarcassEdgeLayout.ofs" "TradeCompoundsPapierMacheCarcassEdge.fs"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBody.ocr" "TradeCompoundsPapierMacheCarcassContour.v"
		;
connectAttr "TradeCompoundsPapierMacheCarcassContour.ocr" "TradeCompoundsPapierMacheCarcassPlies.c1r"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionGauge.ocr" "TradeCompoundsPapierMacheCarcassPlies.c2r"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessGauge.ocr" "TradeCompoundsPapierMacheCarcassPlies.b"
		;
connectAttr "TradeCompoundsPapierMacheCarcassStack0.o" "TradeCompoundsPapierMacheCarcassStack.i1[0]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassStack1.o" "TradeCompoundsPapierMacheCarcassStack.i1[1]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassStack2.o" "TradeCompoundsPapierMacheCarcassStack.i1[2]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessGauge.ocr" "TradeCompoundsPapierMacheCarcassStack0.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassContour.ocr" "TradeCompoundsPapierMacheCarcassStack1.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionGauge.ocr" "TradeCompoundsPapierMacheCarcassStack2.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassGrain.ocr" "TradeCompoundsPapierMacheCarcassContact.c1r"
		;
connectAttr "TradeCompoundsPapierMacheCarcassEdge.ocr" "TradeCompoundsPapierMacheCarcassContact.c2r"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessGauge.ocr" "TradeCompoundsPapierMacheCarcassContact.b"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBearing0.o" "TradeCompoundsPapierMacheCarcassBearing.i1[0]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBearing1.o" "TradeCompoundsPapierMacheCarcassBearing.i1[1]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBearing2.o" "TradeCompoundsPapierMacheCarcassBearing.i1[2]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBearing3.o" "TradeCompoundsPapierMacheCarcassBearing.i1[3]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassPlies.opr" "TradeCompoundsPapierMacheCarcassBearing0.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassContact.opr" "TradeCompoundsPapierMacheCarcassBearing1.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassEdge.ocr" "TradeCompoundsPapierMacheCarcassBearing2.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionGauge.ocr" "TradeCompoundsPapierMacheCarcassBearing3.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProfile0.o" "TradeCompoundsPapierMacheCarcassProfile.i1[0]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProfile1.o" "TradeCompoundsPapierMacheCarcassProfile.i1[1]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProfile2.o" "TradeCompoundsPapierMacheCarcassProfile.i1[2]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassPlies.opr" "TradeCompoundsPapierMacheCarcassProfile0.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassContact.opr" "TradeCompoundsPapierMacheCarcassProfile1.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassGrain.ocr" "TradeCompoundsPapierMacheCarcassProfile2.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour0.o" "TradeCompoundsPapierMacheCarcassBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour1.o" "TradeCompoundsPapierMacheCarcassBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour2.o" "TradeCompoundsPapierMacheCarcassBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour3.o" "TradeCompoundsPapierMacheCarcassBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsPapierMacheCarcassStack.o1" "TradeCompoundsPapierMacheCarcassBodyColour0.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProcessGauge.ocr" "TradeCompoundsPapierMacheCarcassBodyColour1.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassContact.opr" "TradeCompoundsPapierMacheCarcassBodyColour2.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassEdge.ocr" "TradeCompoundsPapierMacheCarcassBodyColour3.i1"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour.o1" "TradeCompoundsPapierMacheCarcassPigment.v"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBearing.o1" "TradeCompoundsPapierMacheCarcassScatter.v"
		;
connectAttr "TradeCompoundsPapierMacheCarcassPigment.oc" "TradeCompoundsPapierMacheCarcass.subsurface_color"
		;
connectAttr "TradeCompoundsPapierMacheCarcassPigment.oc" "TradeCompoundsPapierMacheCarcass.base_color"
		;
connectAttr "TradeCompoundsPapierMacheCarcassScatter.ocr" "TradeCompoundsPapierMacheCarcass.specular_roughness"
		;
connectAttr "TradeCompoundsPapierMacheCarcassStrike.o" "TradeCompoundsPapierMacheCarcass.n"
		;
connectAttr "TradeCompoundsPapierMacheCarcassProfile.o1" "TradeCompoundsPapierMacheCarcassStrike.bv"
		;
connectAttr "TradeCompoundsPapierMacheCarcass.out" "TradeCompoundsPapierMacheCarcassSG.ss"
		;
connectAttr "TradeCompoundsPapierMacheCarcassBenchShape.iog" "TradeCompoundsPapierMacheCarcassSG.dsm"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassSG.msg" "materialInfo25.sg";
connectAttr "TradeCompoundsPapierMacheCarcassProfile.o1" "TradeCompoundsPapierMacheCarcassReading.i1x"
		;
connectAttr "TradeCompoundsPapierMacheCarcassScatter.ocr" "TradeCompoundsPapierMacheCarcassReading.i1y"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyChart.o" "TradeCompoundsImitationShellCelluloidBody.uv"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyChart.ofs" "TradeCompoundsImitationShellCelluloidBody.fs"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBody.ocr" "TradeCompoundsImitationShellCelluloidBodyGauge.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessChart.o" "TradeCompoundsImitationShellCelluloidProcess.uv"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessChart.ofs" "TradeCompoundsImitationShellCelluloidProcess.fs"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcess.ocr" "TradeCompoundsImitationShellCelluloidProcessGauge.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionChart.o" "TradeCompoundsImitationShellCelluloidInclusion.uv"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionChart.ofs" "TradeCompoundsImitationShellCelluloidInclusion.fs"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusion.ocr" "TradeCompoundsImitationShellCelluloidInclusionGauge.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGrainLayout.o" "TradeCompoundsImitationShellCelluloidGrain.uv"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGrainLayout.ofs" "TradeCompoundsImitationShellCelluloidGrain.fs"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeChart.o" "TradeCompoundsImitationShellCelluloidEdge.uv"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeChart.ofs" "TradeCompoundsImitationShellCelluloidEdge.fs"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdge.ocr" "TradeCompoundsImitationShellCelluloidEdgeGauge.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidChill0.o" "TradeCompoundsImitationShellCelluloidChill.i1[0]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidChill1.o" "TradeCompoundsImitationShellCelluloidChill.i1[1]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyGauge.ocr" "TradeCompoundsImitationShellCelluloidChill0.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionGauge.ocr" "TradeCompoundsImitationShellCelluloidChill1.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidChill.o1" "TradeCompoundsImitationShellCelluloidGas.c1r"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessGauge.ocr" "TradeCompoundsImitationShellCelluloidGas.c2r"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionGauge.ocr" "TradeCompoundsImitationShellCelluloidGas.b"
		;
connectAttr "TradeCompoundsImitationShellCelluloidMelt0.o" "TradeCompoundsImitationShellCelluloidMelt.i1[0]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidMelt1.o" "TradeCompoundsImitationShellCelluloidMelt.i1[1]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidMelt2.o" "TradeCompoundsImitationShellCelluloidMelt.i1[2]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyGauge.ocr" "TradeCompoundsImitationShellCelluloidMelt0.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessGauge.ocr" "TradeCompoundsImitationShellCelluloidMelt1.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionGauge.ocr" "TradeCompoundsImitationShellCelluloidMelt2.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGrain.ocr" "TradeCompoundsImitationShellCelluloidContact.c1r"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeGauge.ocr" "TradeCompoundsImitationShellCelluloidContact.c2r"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessGauge.ocr" "TradeCompoundsImitationShellCelluloidContact.b"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBearing0.o" "TradeCompoundsImitationShellCelluloidBearing.i1[0]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBearing1.o" "TradeCompoundsImitationShellCelluloidBearing.i1[1]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBearing2.o" "TradeCompoundsImitationShellCelluloidBearing.i1[2]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBearing3.o" "TradeCompoundsImitationShellCelluloidBearing.i1[3]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGas.opr" "TradeCompoundsImitationShellCelluloidBearing0.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidContact.opr" "TradeCompoundsImitationShellCelluloidBearing1.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeGauge.ocr" "TradeCompoundsImitationShellCelluloidBearing2.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionGauge.ocr" "TradeCompoundsImitationShellCelluloidBearing3.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProfile0.o" "TradeCompoundsImitationShellCelluloidProfile.i1[0]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProfile1.o" "TradeCompoundsImitationShellCelluloidProfile.i1[1]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProfile2.o" "TradeCompoundsImitationShellCelluloidProfile.i1[2]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGas.opr" "TradeCompoundsImitationShellCelluloidProfile0.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidContact.opr" "TradeCompoundsImitationShellCelluloidProfile1.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidGrain.ocr" "TradeCompoundsImitationShellCelluloidProfile2.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour0.o" "TradeCompoundsImitationShellCelluloidBodyColour.i1[0]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour1.o" "TradeCompoundsImitationShellCelluloidBodyColour.i1[1]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour2.o" "TradeCompoundsImitationShellCelluloidBodyColour.i1[2]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour3.o" "TradeCompoundsImitationShellCelluloidBodyColour.i1[3]"
		;
connectAttr "TradeCompoundsImitationShellCelluloidMelt.o1" "TradeCompoundsImitationShellCelluloidBodyColour0.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProcessGauge.ocr" "TradeCompoundsImitationShellCelluloidBodyColour1.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidContact.opr" "TradeCompoundsImitationShellCelluloidBodyColour2.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeGauge.ocr" "TradeCompoundsImitationShellCelluloidBodyColour3.i1"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour.o1" "TradeCompoundsImitationShellCelluloidPigment.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBearing.o1" "TradeCompoundsImitationShellCelluloidScatter.v"
		;
connectAttr "TradeCompoundsImitationShellCelluloidPigment.oc" "TradeCompoundsImitationShellCelluloid.transmission_color"
		;
connectAttr "TradeCompoundsImitationShellCelluloidPigment.oc" "TradeCompoundsImitationShellCelluloid.subsurface_color"
		;
connectAttr "TradeCompoundsImitationShellCelluloidPigment.oc" "TradeCompoundsImitationShellCelluloid.base_color"
		;
connectAttr "TradeCompoundsImitationShellCelluloidScatter.ocr" "TradeCompoundsImitationShellCelluloid.specular_roughness"
		;
connectAttr "TradeCompoundsImitationShellCelluloidStrike.o" "TradeCompoundsImitationShellCelluloid.n"
		;
connectAttr "TradeCompoundsImitationShellCelluloidProfile.o1" "TradeCompoundsImitationShellCelluloidStrike.bv"
		;
connectAttr "TradeCompoundsImitationShellCelluloid.out" "TradeCompoundsImitationShellCelluloidSG.ss"
		;
connectAttr "TradeCompoundsImitationShellCelluloidBenchShape.iog" "TradeCompoundsImitationShellCelluloidSG.dsm"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidSG.msg" "materialInfo26.sg";
connectAttr "TradeCompoundsImitationShellCelluloidProfile.o1" "TradeCompoundsImitationShellCelluloidReading.i1x"
		;
connectAttr "TradeCompoundsImitationShellCelluloidScatter.ocr" "TradeCompoundsImitationShellCelluloidReading.i1y"
		;
connectAttr "TradeCompoundsHornSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsBoneSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsAntlerSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsMotherOfPearlSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsJetSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsAmberSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsCoralSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsPearlSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsTortoiseshellSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsIvorySG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsGutStringsSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsNaturalRubberSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsEboniteSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsGuttaPerchaSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsParkesineSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsCelluloidSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsShellacMouldingSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsBoiledLeatherSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsPressedCorkSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsHardenedFibreSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsCompositionOrnamentSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacketSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradeCompoundsPressedHornCombBackSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsPapierMacheCarcassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeCompoundsImitationShellCelluloidSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradeCompoundsHorn.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsBone.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsAntler.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsMotherOfPearl.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsJet.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsAmber.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsCoral.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsPearl.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsTortoiseshell.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsIvory.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsGutStrings.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsNaturalRubber.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsEbonite.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsGuttaPercha.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsParkesine.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsCelluloid.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsShellacMoulding.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsBoiledLeather.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsPressedCork.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsHardenedFibre.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsCompositionOrnament.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsMarbledVulcaniteStock.msg" ":defaultShaderList1.s" -na
		;
connectAttr "TradeCompoundsGuttaPerchaCableJacket.msg" ":defaultShaderList1.s" -na
		;
connectAttr "TradeCompoundsPressedHornCombBack.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsPapierMacheCarcass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeCompoundsImitationShellCelluloid.msg" ":defaultShaderList1.s" 
		-na;
connectAttr "TradeCompoundsHornBodyChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHornInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHornGrainLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornPlies.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornStack.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornStack0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornStack1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornStack2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsHornStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsHornReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBodyChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneProcessChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsBoneInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoneGrainLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBonePores.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBonePores0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBonePores1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBonePores2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneRay.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsBoneStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsBoneReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAntlerProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerChill.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerChill0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerChill1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerMelt.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerMelt0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerMelt1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerMelt2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAntlerBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAntlerBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAntlerStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAntlerReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsMotherOfPearlBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlPlies.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlStack.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlStack0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlStack1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlStack2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsJetBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetProcessLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsJetInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsJetGrainLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetEdgeChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetFacet.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetFacet0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetFacet1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetFacet2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetGleam.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsJetStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsJetReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAmberInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsAmberGrainChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberChill.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberChill0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberChill1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberMelt.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberMelt0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberMelt1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberMelt2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsAmberBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAmberBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAmberBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAmberBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsAmberStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsAmberReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCoralInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCoralGrainLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCoralEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralPores.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralPores0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralPores1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralPores2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralRay.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCoralBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCoralBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCoralBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCoralBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCoralStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsCoralReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPearlInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPearlGrainLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsPearlEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlCords.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlSweep.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlSweep0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlSweep1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlSweep2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlGather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlGather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlGather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlGather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsPearlBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsPearlBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsPearlBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsPearlBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsPearlStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsPearlReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsTortoiseshellBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellFlakes.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsTortoiseshellReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsIvoryBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsIvoryInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsIvoryGrainLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsIvoryEdgeLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryDam.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryDam0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryDam1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryDam2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvorySet.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsIvoryBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsIvoryBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsIvoryBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsIvoryBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsIvoryStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsIvoryReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsGutStringsBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsDraw.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsGutStringsDraw0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsGutStringsDraw1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsGutStringsRoller.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsGutStringsRibbon.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsGutStringsRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGutStringsStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsGutStringsReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberDraw.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberRibbon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsNaturalRubberReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsEboniteFacet.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsEboniteFacet0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteFacet1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteFacet2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteGleam.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeCompoundsEboniteContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsEboniteStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsEboniteReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsGuttaPerchaBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaVent.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsGuttaPerchaContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesinePlies.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineStack.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineStack0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineStack1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineStack2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsParkesineBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsParkesineBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsParkesineProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsParkesineStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsParkesineReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCelluloidBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidPlies.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidStack.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidStack0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidStack1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidStack2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCelluloidBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCelluloidBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsCelluloidProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCelluloidStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeCompoundsCelluloidReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeCompoundsShellacMouldingBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsShellacMouldingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkGrains.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBinder.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBinder0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBinder1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBinder2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedCorkReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibrePlies.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreStack.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreStack0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreStack1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreStack2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsHardenedFibreReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockPlies.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockStack2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackDam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackSet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassPlies.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassStack.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassStack0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassStack1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassStack2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidGas.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidMelt.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "TradeCompoundsHornBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHornGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornContour.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHornScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneProcessGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsBoneGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBonePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoneScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsAntlerInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsAntlerGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAntlerScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsMotherOfPearlBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsMotherOfPearlProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsMotherOfPearlInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsMotherOfPearlEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsMotherOfPearlEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMotherOfPearlContour.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsMotherOfPearlPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsMotherOfPearlScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsJetBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetInclusionGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetPolisher.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsJetScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberProcessGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsAmberGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsAmberScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsCoralGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCoralScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPearlGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPearlScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsTortoiseshellBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsTortoiseshellBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsTortoiseshellProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsTortoiseshellGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsTortoiseshellEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsTortoiseshellPlatelet.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeCompoundsTortoiseshellPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsTortoiseshellScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsIvoryBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsIvoryGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryKeyway.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsIvoryScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsGutStringsInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGutStringsGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGutStringsScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsNaturalRubberBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsNaturalRubberBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsNaturalRubberProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsNaturalRubberInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsNaturalRubberInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsNaturalRubberGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsNaturalRubberEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsNaturalRubberEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsNaturalRubberPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsNaturalRubberScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsEboniteBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeCompoundsEboniteGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEbonitePolisher.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEbonitePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsEboniteScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGuttaPerchaBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGuttaPerchaProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsGuttaPerchaInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsGuttaPerchaGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGuttaPerchaEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGuttaPerchaEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsGuttaPerchaPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsGuttaPerchaPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsGuttaPerchaScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsParkesineBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesineBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsParkesineProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesineProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeCompoundsParkesineInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsParkesineGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesineGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsParkesineEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesineEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsParkesineContour.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesinePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsParkesineScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsCelluloidInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCelluloidGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidContour.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsCelluloidScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsShellacMouldingBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsShellacMouldingProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsShellacMouldingGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsShellacMouldingEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingPress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsShellacMouldingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsShellacMouldingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoiledLeatherProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsBoiledLeatherProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsBoiledLeatherGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsBoiledLeatherEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsBoiledLeatherPress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsBoiledLeatherPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsBoiledLeatherScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPressedCorkBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedCorkInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedCorkGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPressedCorkEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsPressedCorkEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsPressedCorkScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHardenedFibreBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHardenedFibreProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHardenedFibreInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsHardenedFibreInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsHardenedFibreGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHardenedFibreEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeCompoundsHardenedFibreEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsHardenedFibreContour.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHardenedFibrePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsHardenedFibreScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeCompoundsCompositionOrnamentBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentPress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsCompositionOrnamentScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockContour.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsMarbledVulcaniteStockScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsGuttaPerchaCableJacketScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackKeyway.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPressedHornCombBackScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassContour.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsPapierMacheCarcassScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeCompoundsImitationShellCelluloidScatter.msg" ":defaultTextureList1.tx"
		 -na;
// End of Compounds.ma
