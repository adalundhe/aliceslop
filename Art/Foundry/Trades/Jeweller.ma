//Maya ASCII 2027ff03 scene
//Name: Jeweller.ma
//Last modified: Tue, Dec 15, 2026 06:01:55 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "264BF919-E346-2A99-A93F-33B347481B1F";
createNode transform -s -n "persp";
	rename -uid "ECF4E245-E54F-63B3-76B9-96A115F39BC1";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "8BC9436C-804B-9027-745C-9E9C371FC2F5";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "1ACDCFDC-6E45-5AAC-FC4A-3289AF22C7B9";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "0DAC7C31-B34F-DB97-A1E2-3BBEB0E5A0E3";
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
	rename -uid "16DD4201-6F47-FE8E-7FC3-C0872AC55DD6";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "C4988527-F04F-0ACA-38E9-C0B28C5C5FCA";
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
	rename -uid "FF0667FF-2E4A-8C11-9726-9580C70A5781";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "F2CF2DAD-4F43-D11A-D84D-55A6C14813FD";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "TradeJewellerSterlingSilverBench";
	rename -uid "C7B9A952-9243-C258-2DC7-6E8EB9F107FD";
	setAttr ".t" -type "double3" 0 0.047 0 ;
createNode mesh -n "TradeJewellerSterlingSilverBenchShape" -p "TradeJewellerSterlingSilverBench";
	rename -uid "B4F54392-C345-B693-82B4-07A716001DAE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerElectroplatedSilverBench";
	rename -uid "895D862C-D045-6184-5FBC-9381A45FE6BF";
	setAttr ".t" -type "double3" 48 0.0665 0 ;
createNode mesh -n "TradeJewellerElectroplatedSilverBenchShape" -p "TradeJewellerElectroplatedSilverBench";
	rename -uid "2DFBB2BE-1C4C-3B0D-939A-1082E41879D1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerSheffieldPlateBench";
	rename -uid "6D4DC9A5-1742-E45F-D435-F19F93DCBDBD";
	setAttr ".t" -type "double3" 96 0.09 0 ;
createNode mesh -n "TradeJewellerSheffieldPlateBenchShape" -p "TradeJewellerSheffieldPlateBench";
	rename -uid "1ABE6A14-DA48-EC64-BE3E-19B99D842359";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerRolledGoldBench";
	rename -uid "A1EA75DA-D343-8C0A-03C3-9FB6C8981836";
	setAttr ".t" -type "double3" 144 0.029 0 ;
createNode mesh -n "TradeJewellerRolledGoldBenchShape" -p "TradeJewellerRolledGoldBench";
	rename -uid "5F8D74F3-064E-981C-193B-6E9FF070103C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerGoldLeafBench";
	rename -uid "F8CEF094-1340-BBE1-5BA6-2D8C058B9874";
	setAttr ".t" -type "double3" 192 0.3 0 ;
createNode mesh -n "TradeJewellerGoldLeafBenchShape" -p "TradeJewellerGoldLeafBench";
	rename -uid "879438F1-4E41-3D53-8AD0-B0BBFDC5F716";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerBronzePowderBench";
	rename -uid "A343DDDF-674E-8273-7BAB-EBA7A115C90E";
	setAttr ".t" -type "double3" 240 0.095 0 ;
createNode mesh -n "TradeJewellerBronzePowderBenchShape" -p "TradeJewellerBronzePowderBench";
	rename -uid "F868476C-4948-422E-B45D-C8B59FF164B9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerOrmoluBench";
	rename -uid "C3A11C64-8145-EF25-2738-A28F0B84913E";
	setAttr ".t" -type "double3" 0 0.37 48 ;
createNode mesh -n "TradeJewellerOrmoluBenchShape" -p "TradeJewellerOrmoluBench";
	rename -uid "529EE277-7B45-8DD1-A2F5-20B9711032CE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerEngravedBrassBench";
	rename -uid "1E51C25C-D14C-AB81-4243-F4B7C188E83A";
	setAttr ".t" -type "double3" 48 0.18 48 ;
createNode mesh -n "TradeJewellerEngravedBrassBenchShape" -p "TradeJewellerEngravedBrassBench";
	rename -uid "95A3829C-C34D-057B-FEAF-2DA2B5DD6DDE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerDamascenedSteelBench";
	rename -uid "96CBF1BA-2E47-4727-48A0-189E21F29AED";
	setAttr ".t" -type "double3" 96 0.165 48 ;
createNode mesh -n "TradeJewellerDamascenedSteelBenchShape" -p "TradeJewellerDamascenedSteelBench";
	rename -uid "1EDE673A-DC48-4ACF-BD4F-759F65B91F0C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerPolishedNickelBench";
	rename -uid "0B70BE81-BC49-7653-08A3-F2BD7F30B379";
	setAttr ".t" -type "double3" 144 0.09 48 ;
createNode mesh -n "TradeJewellerPolishedNickelBenchShape" -p "TradeJewellerPolishedNickelBench";
	rename -uid "CCBC8A9A-E548-4B84-2C8D-1781B705DDA9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerGildedCopperWireBench";
	rename -uid "69F5FBBA-E841-C2EA-DFF0-48B6B6E46C7E";
	setAttr ".t" -type "double3" 192 0.11 48 ;
createNode mesh -n "TradeJewellerGildedCopperWireBenchShape" -p "TradeJewellerGildedCopperWireBench";
	rename -uid "AB9DCA18-DE4A-1CCA-81B6-0695FEE8BAAD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerTinFoilBench";
	rename -uid "E6810FFA-A840-2F87-DD7F-F69ADDBEBC72";
	setAttr ".t" -type "double3" 240 0.002 48 ;
createNode mesh -n "TradeJewellerTinFoilBenchShape" -p "TradeJewellerTinFoilBench";
	rename -uid "BF0AC42C-104C-3F02-2035-B994EDBC386D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerSilverLeafBench";
	rename -uid "8373188D-7E45-92C3-4EA0-C3988C93DB7F";
	setAttr ".t" -type "double3" 0 0.455 96 ;
createNode mesh -n "TradeJewellerSilverLeafBenchShape" -p "TradeJewellerSilverLeafBench";
	rename -uid "4035F0C2-834B-6CB1-9D71-1EB8DCDFCDD9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerEnamelledIronBench";
	rename -uid "9F3EA782-7846-8645-17F3-D5833219D45A";
	setAttr ".t" -type "double3" 48 0.07 96 ;
createNode mesh -n "TradeJewellerEnamelledIronBenchShape" -p "TradeJewellerEnamelledIronBench";
	rename -uid "E6FFB2F5-9A4B-44D0-88BA-AB946367FF65";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerJewellersEnamelBench";
	rename -uid "42CF57BC-224D-E78F-EDA4-40B81A1EF796";
	setAttr ".t" -type "double3" 96 0.16 96 ;
createNode mesh -n "TradeJewellerJewellersEnamelBenchShape" -p "TradeJewellerJewellersEnamelBench";
	rename -uid "9714868C-DF46-DAF6-4843-D9AF9BE5B54A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerBlackedIronBench";
	rename -uid "FE7E3841-8B4E-9BE7-DBF4-8783312A44F7";
	setAttr ".t" -type "double3" 144 0.38 96 ;
createNode mesh -n "TradeJewellerBlackedIronBenchShape" -p "TradeJewellerBlackedIronBench";
	rename -uid "B093881E-4D41-B2F8-672B-808CF9A2B580";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerChampleveBroochBench";
	rename -uid "774EB506-924E-B5BD-354D-F99F13E84A16";
	setAttr ".t" -type "double3" 192 0.32 96 ;
createNode mesh -n "TradeJewellerChampleveBroochBenchShape" -p "TradeJewellerChampleveBroochBench";
	rename -uid "77CC82F4-E24E-C57F-D205-388D1C06A081";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerCloisonnePanelBench";
	rename -uid "3895AC1E-C848-8444-A387-09A12593A9C9";
	setAttr ".t" -type "double3" 240 0.22 96 ;
createNode mesh -n "TradeJewellerCloisonnePanelBenchShape" -p "TradeJewellerCloisonnePanelBench";
	rename -uid "A238C888-2B4C-25B3-2F49-AFA59339A9B5";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerEngineTurnedLocketBench";
	rename -uid "15F84315-1E40-13B7-D525-A19E2D5328C8";
	setAttr ".t" -type "double3" 0 0.0665 144 ;
createNode mesh -n "TradeJewellerEngineTurnedLocketBenchShape" -p "TradeJewellerEngineTurnedLocketBench";
	rename -uid "D54D7F1B-024A-9EB6-A56A-359317639040";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerNielloInlayBench";
	rename -uid "7E4CB198-514A-4B62-476B-449AB158F425";
	setAttr ".t" -type "double3" 48 0.155 144 ;
createNode mesh -n "TradeJewellerNielloInlayBenchShape" -p "TradeJewellerNielloInlayBench";
	rename -uid "248E5664-E841-41E4-89B6-C4982D24B782";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerRepousseBorderBench";
	rename -uid "7BB78B18-BC42-3693-0950-33B299688FFE";
	setAttr ".t" -type "double3" 96 0.0545 144 ;
createNode mesh -n "TradeJewellerRepousseBorderBenchShape" -p "TradeJewellerRepousseBorderBench";
	rename -uid "EC3AF5D6-0C42-942B-2A7E-C9B1B2568F3D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeJewellerBrightCutMourningRimBench";
	rename -uid "AA64589B-DB46-C304-3BE8-ABB48673E5B7";
	setAttr ".t" -type "double3" 144 0.12 144 ;
createNode mesh -n "TradeJewellerBrightCutMourningRimBenchShape" -p "TradeJewellerBrightCutMourningRimBench";
	rename -uid "29ED9D20-D747-1893-D759-399E3C4A4A59";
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
	rename -uid "674B56E9-A042-6F67-CDCA-5285253EB772";
	setAttr -s 24 ".lnk";
	setAttr -s 24 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "2B8064B8-4F4E-571D-4C53-4D968D229DB6";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "D6FF1E95-2C47-A4D1-F2E8-F7BDFB3445DA";
createNode displayLayerManager -n "layerManager";
	rename -uid "0AD199BE-C946-C615-4B04-00BC83CA525F";
createNode displayLayer -n "defaultLayer";
	rename -uid "DF3AADBE-874B-42DD-488D-EE8508672792";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "FB540D11-484E-BFFB-B5DC-3B915EE6A657";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "85BCDB22-1A40-8305-3735-C28114C7279C";
	setAttr ".g" yes;
createNode ramp -n "TradeJewellerSterlingSilverBody";
	rename -uid "80E306FD-ED48-8BBB-B3DE-53B74FFD3BEB";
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
createNode place2dTexture -n "TradeJewellerSterlingSilverBodyLayout";
	rename -uid "FFA89237-F94B-F026-77D1-ED8A198B1E77";
	setAttr ".re" -type "float2" 5 7 ;
	setAttr ".n" -type "float2" 0.13 0.094899997 ;
createNode ramp -n "TradeJewellerSterlingSilverProcess";
	rename -uid "F499397F-7141-22F8-7370-17ABCD9F1176";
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
createNode place2dTexture -n "TradeJewellerSterlingSilverProcessLayout";
	rename -uid "42D04FD1-E544-A16C-A253-90BA62D7BBAE";
	setAttr ".re" -type "float2" 4 6 ;
	setAttr ".n" -type "float2" 0.07 0.051100001 ;
createNode fractal -n "TradeJewellerSterlingSilverInclusion";
	rename -uid "A968FF6A-E842-D3DA-869D-EFB6CC577EEC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerSterlingSilverInclusionChart";
	rename -uid "9332E40C-B64E-B01F-224D-E4B84656D6B2";
	setAttr ".re" -type "float2" 21 39 ;
createNode ramp -n "TradeJewellerSterlingSilverInclusionGauge";
	rename -uid "32B59885-CE48-E0D6-E1DE-55A5C23C14E6";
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
createNode ramp -n "TradeJewellerSterlingSilverGrain";
	rename -uid "E71C23EE-DB4A-5EA8-3753-5388E1C680BA";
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
createNode place2dTexture -n "TradeJewellerSterlingSilverGrainLayout";
	rename -uid "DA763505-AF49-2FF7-458A-85BB1B4504EA";
	setAttr ".re" -type "float2" 97 1 ;
	setAttr ".r" -25;
	setAttr ".n" -type "float2" 0.017000001 0.01241 ;
createNode ramp -n "TradeJewellerSterlingSilverEdge";
	rename -uid "E6A17307-0D4F-75AE-F12F-5DB06AEED65D";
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
createNode place2dTexture -n "TradeJewellerSterlingSilverEdgeLayout";
	rename -uid "5845EDBF-4946-9084-4624-A8BAECE5B957";
	setAttr ".re" -type "float2" 281 1 ;
	setAttr ".r" 23;
createNode ramp -n "TradeJewellerSterlingSilverPress";
	rename -uid "755D3635-BA45-95C7-88C9-C3A01133B9B7";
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
createNode plusMinusAverage -n "TradeJewellerSterlingSilverImpression";
	rename -uid "228B03EB-284D-2739-4268-068F9E0F7038";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerSterlingSilverImpression0";
	rename -uid "724CAB15-9E4D-38AF-5D55-7D9244B9D24E";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeJewellerSterlingSilverImpression1";
	rename -uid "F85B6561-574D-798C-059B-C5A804B61A3F";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeJewellerSterlingSilverImpression2";
	rename -uid "DC04B110-2540-14BE-3179-2B85258B6E42";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeJewellerSterlingSilverVent";
	rename -uid "DC7A6BBD-5944-2ED5-B792-F8AFB1CB96AB";
createNode blendColors -n "TradeJewellerSterlingSilverContact";
	rename -uid "8C1D0F0E-D849-A354-A8BE-2BAFECB27F0A";
createNode plusMinusAverage -n "TradeJewellerSterlingSilverBearing";
	rename -uid "08828FA6-FA43-C4D2-BCE5-9696714E3E47";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSterlingSilverBearing0";
	rename -uid "901FD796-E048-E857-B453-D19A3ACB2EC7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerSterlingSilverBearing1";
	rename -uid "F268F528-954F-8D17-A5E9-D59A60BC98FD";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerSterlingSilverBearing2";
	rename -uid "1F58278E-8146-2551-7278-E5831725E4DF";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerSterlingSilverBearing3";
	rename -uid "2D4DAA3A-9D43-83DC-81EE-8E833D76A24C";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerSterlingSilverProfile";
	rename -uid "C436130E-C54E-DB42-6869-7D8DED6E4FA4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerSterlingSilverProfile0";
	rename -uid "0E08AC0D-8443-8885-EC33-B59E82E0C4EF";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerSterlingSilverProfile1";
	rename -uid "567DB935-3748-93B0-0C93-E2A15AA8E0AD";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerSterlingSilverProfile2";
	rename -uid "F94699E5-B649-BAAF-8856-0DA37C585E75";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerSterlingSilverBodyColour";
	rename -uid "678DE7E5-5747-7D15-B527-57B4149F126B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSterlingSilverBodyColour0";
	rename -uid "7B6991C4-0F4D-6CDE-8F00-348D6704359E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerSterlingSilverBodyColour1";
	rename -uid "10CCD343-2C4D-CEC6-9677-9296125EC710";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerSterlingSilverBodyColour2";
	rename -uid "7A0A5CA1-A842-D958-AA12-0CA66262A204";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerSterlingSilverBodyColour3";
	rename -uid "8EC5ADFC-4743-859F-909F-34A1942F068C";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerSterlingSilverPigment";
	rename -uid "C0CA65DF-CE48-BE24-5036-F7AADBA2EBD6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.35153261 0.33245152 0.30946892 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.67954248 0.67954248 0.66538727 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.93011087 0.91309863 0.85499263 ;
createNode ramp -n "TradeJewellerSterlingSilverScatter";
	rename -uid "81935EBA-8049-1EFF-74A7-8790EB87F596";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.28964001 0.28964001 0.28964001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.11507 0.11507 0.11507 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.067000002 0.067000002 0.067000002 ;
createNode aiStandardSurface -n "TradeJewellerSterlingSilver";
	rename -uid "5B92CB91-A647-CD65-6F4E-40B6FC76226D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.094 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.31999999284744263;
	setAttr ".metalness" 0.99800002574920654;
	setAttr ".transmission_depth" 0.094;
	setAttr ".coat_roughness" 0.078299999237060547;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Silver alloyed with copper\", \"family\": \"Decorative metalwork\", \"finish\": \"Hand burnish following the hammer\", \"heightCm\": 8.0, \"key\": \"JewellerSterlingSilver\", \"metalness\": 0.998, \"method\": \"stamp\", \"name\": \"Sterling silver\", \"palette\": [\"a09c97\", \"d7d7d5\", \"f7f5ee\"], \"reliefCm\": 0.012, \"roughMax\": 0.32, \"roughMin\": 0.067, \"source\": \"Sterling silver\", \"specularAnisotropy\": 0.32, \"specularIOR\": 1.51, \"structure\": \"Planished low facets on raised work\", \"subsurface\": 0.0, \"thicknessCm\": 0.094, \"tools\": [\"dome5x7~.13\", \"ring4x6~.07\", \"blow21x39\", \"curl97@-25~.017\", \"file281@23\"], \"transmission\": 0.0, \"widthCm\": 7.0}";
createNode bump2d -n "TradeJewellerSterlingSilverStrike";
	rename -uid "440604E4-3E4C-4801-E454-D38DA070B6FC";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeJewellerSterlingSilverSG";
	rename -uid "5A39777A-1F4C-1D08-D3C5-1285BB1F701F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "53BB8418-4D4C-C37C-B465-0EBEFE8CE510";
createNode polyCube -n "polyCube1";
	rename -uid "BA4AA0D9-264F-6535-3AD7-B8A623988EF5";
	setAttr ".w" 7;
	setAttr ".h" 0.094;
	setAttr ".d" 8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerSterlingSilverReading";
	rename -uid "8C1DB220-464B-7EFF-946D-A583329EC48E";
	setAttr ".i1" -type "float3" 0.66061085 0.18922655 1 ;
createNode ramp -n "TradeJewellerElectroplatedSilverBody";
	rename -uid "DCBD883E-9E44-FA30-CDA5-3194206E9B55";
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
createNode place2dTexture -n "TradeJewellerElectroplatedSilverBodyLayout";
	rename -uid "ABC54559-C541-8E26-317B-2A802D8D089C";
	setAttr ".re" -type "float2" 4 1 ;
createNode fractal -n "TradeJewellerElectroplatedSilverProcess";
	rename -uid "0FE9199A-E644-EE4D-8DC0-C285DBDE9AEE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerElectroplatedSilverProcessChart";
	rename -uid "00376528-5644-F246-F12B-A5923FA66D08";
	setAttr ".re" -type "float2" 5 4 ;
createNode ramp -n "TradeJewellerElectroplatedSilverProcessGauge";
	rename -uid "44E6B457-5B46-5C4E-B1A6-2D933C815F93";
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
createNode fractal -n "TradeJewellerElectroplatedSilverInclusion";
	rename -uid "F459A45E-144E-FA8D-5281-FFB7213E21CE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerElectroplatedSilverInclusionChart";
	rename -uid "B823590F-7B44-6804-E267-77BD1CC03F6C";
	setAttr ".re" -type "float2" 19 13 ;
createNode ramp -n "TradeJewellerElectroplatedSilverInclusionGauge";
	rename -uid "795C27D5-9841-2CCA-FCEA-F6866EC478F3";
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
createNode fractal -n "TradeJewellerElectroplatedSilverGrain";
	rename -uid "453D10FB-D540-C279-21CD-1EB5236DBB2B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerElectroplatedSilverGrainChart";
	rename -uid "5674DD84-8247-8314-8D21-1C9CF262E55D";
	setAttr ".re" -type "float2" 142 142 ;
createNode ramp -n "TradeJewellerElectroplatedSilverGrainGauge";
	rename -uid "AEEF32D7-3B4A-C7DC-90E8-B0AA04699970";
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
createNode fractal -n "TradeJewellerElectroplatedSilverEdge";
	rename -uid "68E516B0-7244-DACA-15DA-AAA0287D4914";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerElectroplatedSilverEdgeChart";
	rename -uid "D829243A-2146-88CB-2741-E49B7CD7C0B8";
	setAttr ".re" -type "float2" 326 326 ;
createNode ramp -n "TradeJewellerElectroplatedSilverEdgeGauge";
	rename -uid "1F5F57E2-8A48-1928-20CC-73A6649CF336";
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
createNode ramp -n "TradeJewellerElectroplatedSilverCover";
	rename -uid "39F9F8E4-554B-00E7-FA2D-41BCBF8409A8";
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
createNode plusMinusAverage -n "TradeJewellerElectroplatedSilverRaisedCoat";
	rename -uid "AEE7EFEC-8040-B597-3ABB-A39FFB53F251";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerElectroplatedSilverRaisedCoat0";
	rename -uid "27E660A7-FD47-11B9-063E-FEAC77B8FEF5";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeJewellerElectroplatedSilverRaisedCoat1";
	rename -uid "0831201B-9742-0EAF-E524-BD8CBFB286E6";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeJewellerElectroplatedSilverRaisedCoat2";
	rename -uid "CDFDF890-2F47-B470-6F72-F7AFBE91EC18";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerElectroplatedSilverRaisedCoat3";
	rename -uid "8C989B1F-B946-ABE2-5D3B-27808C63B3EC";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeJewellerElectroplatedSilverGround";
	rename -uid "58D43A2A-3C42-5C31-1656-E98B1F334F44";
createNode blendColors -n "TradeJewellerElectroplatedSilverContact";
	rename -uid "BFF97DA7-424C-F49E-501A-A8B30DBCA62A";
createNode plusMinusAverage -n "TradeJewellerElectroplatedSilverBearing";
	rename -uid "FD96B080-7144-1828-96C4-1A9B42AB5428";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerElectroplatedSilverBearing0";
	rename -uid "25E4CC76-9D4C-711C-C20F-938880F878B4";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerElectroplatedSilverBearing1";
	rename -uid "E7113C55-6347-E926-B40E-9CA1E27F6FCE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerElectroplatedSilverBearing2";
	rename -uid "2F1AC743-434A-5CBA-A04F-37B2FED3472C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerElectroplatedSilverBearing3";
	rename -uid "C6F8EEBB-5B42-FE4D-0C34-F3BD2B1005C2";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerElectroplatedSilverProfile";
	rename -uid "79E225D1-544B-8E6F-5AD8-9BA4C6B06688";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerElectroplatedSilverProfile0";
	rename -uid "40EDC5B7-3847-326A-B5E6-66AAF4F6621A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerElectroplatedSilverProfile1";
	rename -uid "37A7F715-ED4B-8F43-4CEE-979EC00F36D7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerElectroplatedSilverProfile2";
	rename -uid "BFD77E11-244A-3F96-475E-1D9DEA1975B1";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerElectroplatedSilverBodyColour";
	rename -uid "269ED628-A04D-7C58-4DF2-E68009112954";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerElectroplatedSilverBodyColour0";
	rename -uid "0B9467E6-DD4E-F766-7CCE-06B76FF1F574";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerElectroplatedSilverBodyColour1";
	rename -uid "5FFC1DA4-A540-1CA1-A096-17880D2A1EF6";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerElectroplatedSilverBodyColour2";
	rename -uid "7BDFC037-F649-6A18-D840-BF82CE0A22C4";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerElectroplatedSilverBodyColour3";
	rename -uid "B1D865F2-CA48-39A2-CB48-96B4CBD444BD";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerElectroplatedSilverPigment";
	rename -uid "E6918862-CD4A-356F-3ABD-BF8942D66499";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.19806932 0.19461784 0.21223076 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.56471151 0.57112485 0.58407843 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.85499263 0.82278574 0.77582222 ;
createNode ramp -n "TradeJewellerElectroplatedSilverScatter";
	rename -uid "E9EA1D33-6740-05A7-C9C1-63A6D9E36619";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.31772 0.31772 0.31772 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13211 0.13211 0.13211 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.081 0.081 0.081 ;
createNode aiStandardSurface -n "TradeJewellerElectroplatedSilver";
	rename -uid "7B17C4BA-7242-1C68-D16E-DEABF6DC7F68";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.133 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.27000001072883606;
	setAttr ".metalness" 0.95999997854232788;
	setAttr ".transmission_depth" 0.133;
	setAttr ".coat" 0.017000000923871994;
	setAttr ".coat_roughness" 0.089500002562999725;
	setAttr ".maker" -type "string" "{\"coat\": 0.017, \"composition\": \"Deposited silver over nickel silver\", \"family\": \"Decorative metalwork\", \"finish\": \"Buffing haze on plated ribs\", \"heightCm\": 14.0, \"key\": \"JewellerElectroplatedSilver\", \"metalness\": 0.96, \"method\": \"layer\", \"name\": \"Electroplated silver\", \"palette\": [\"7b7a7f\", \"c6c7c9\", \"eeeae4\"], \"reliefCm\": 0.017, \"roughMax\": 0.35, \"roughMin\": 0.081, \"source\": \"Electroplated silver\", \"specularAnisotropy\": 0.27, \"specularIOR\": 1.51, \"structure\": \"Granular deposit conforming to a tooled ground\", \"subsurface\": 0.0, \"thicknessCm\": 0.133, \"tools\": [\"flute4\", \"swell5x4\", \"rind19x13\", \"dust142\", \"pore326\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeJewellerElectroplatedSilverStrike";
	rename -uid "50F01C94-E842-7F5E-907E-E3A82DA7B803";
	setAttr ".bd" 0.017000000923871994;
createNode shadingEngine -n "TradeJewellerElectroplatedSilverSG";
	rename -uid "0535E924-1C42-2F23-83F7-ABBA9537344F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "FC169745-2D43-DFC1-2E52-2F87DCF45F9E";
createNode polyCube -n "polyCube2";
	rename -uid "4431D42A-E142-0CE6-0296-F2913F2BBCD5";
	setAttr ".w" 9;
	setAttr ".h" 0.133;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerElectroplatedSilverReading";
	rename -uid "6AB3253B-C247-4F80-0E56-F098077AE8DE";
	setAttr ".i1" -type "float3" 0.41706696 0.2648482 1 ;
createNode ramp -n "TradeJewellerSheffieldPlateBody";
	rename -uid "50065236-5445-D6A1-ECF9-4088841C6CFA";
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
createNode place2dTexture -n "TradeJewellerSheffieldPlateBodyLayout";
	rename -uid "30E7997C-164B-218E-D4C4-8D9E933F24A9";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeJewellerSheffieldPlateProcess";
	rename -uid "415BF84E-1346-6B53-A606-B298D866F528";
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
createNode place2dTexture -n "TradeJewellerSheffieldPlateProcessLayout";
	rename -uid "BB5A2AC8-E44E-D01A-1D24-12956734CFD1";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeJewellerSheffieldPlateInclusion";
	rename -uid "DD783DF5-9A49-233D-8591-649491CF2B40";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerSheffieldPlateInclusionChart";
	rename -uid "3B158CE5-864E-D73E-71F5-74BD914D4C3F";
	setAttr ".re" -type "float2" 6 2 ;
createNode ramp -n "TradeJewellerSheffieldPlateInclusionGauge";
	rename -uid "1B4C4004-B04E-7672-6033-B8853FD2F641";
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
createNode ramp -n "TradeJewellerSheffieldPlateGrain";
	rename -uid "F7B4B77D-1042-D089-7906-1F95DDE72ADB";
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
createNode place2dTexture -n "TradeJewellerSheffieldPlateGrainLayout";
	rename -uid "1AC1D185-7A49-5FA6-554E-9D83B805CABB";
	setAttr ".re" -type "float2" 98 1 ;
	setAttr ".n" -type "float2" 0.0070000002 0.0051099998 ;
createNode ramp -n "TradeJewellerSheffieldPlateEdge";
	rename -uid "E84DEDC9-7B49-4919-1B85-039EAE8349F6";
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
createNode place2dTexture -n "TradeJewellerSheffieldPlateEdgeLayout";
	rename -uid "E2AD42F5-F447-0FAE-06CD-3498EEC264BA";
	setAttr ".re" -type "float2" 263 1 ;
	setAttr ".r" -7;
createNode ramp -n "TradeJewellerSheffieldPlateCover";
	rename -uid "389D2946-C944-EE45-0F36-458E692FF70B";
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
createNode plusMinusAverage -n "TradeJewellerSheffieldPlateRaisedCoat";
	rename -uid "5968C35F-A34D-3B4A-8350-A8B75F29ECD1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSheffieldPlateRaisedCoat0";
	rename -uid "2FBAF317-9C4E-D887-552E-1C9CAC4DD9B3";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeJewellerSheffieldPlateRaisedCoat1";
	rename -uid "15522A0B-3347-BD5D-C106-9EB576E1863C";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeJewellerSheffieldPlateRaisedCoat2";
	rename -uid "4F1956DE-F14A-1AA8-3ACE-32A335552E85";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerSheffieldPlateRaisedCoat3";
	rename -uid "E66795EF-954B-C6A0-E195-50B3A321B1F0";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeJewellerSheffieldPlateGround";
	rename -uid "A35C3F12-2647-DCB9-413B-B99E48B600C4";
createNode blendColors -n "TradeJewellerSheffieldPlateContact";
	rename -uid "EF399615-4740-8D2A-950F-B4A2EF79EBFA";
createNode plusMinusAverage -n "TradeJewellerSheffieldPlateBearing";
	rename -uid "FBE3B537-C546-A001-E60E-7BB063F2A790";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSheffieldPlateBearing0";
	rename -uid "5C41C866-704A-ADEF-B9C5-6A9CD3C48D96";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerSheffieldPlateBearing1";
	rename -uid "E55E8FB2-5244-8291-EE7C-2C9CA113611F";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerSheffieldPlateBearing2";
	rename -uid "FD4DF412-7045-7CC7-88D5-62B6788D59A2";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerSheffieldPlateBearing3";
	rename -uid "FF3A82DE-3A40-2958-0F7C-0A81600B74FC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerSheffieldPlateProfile";
	rename -uid "FF61C67F-4B4D-0B40-6B21-25A0B45B9B3E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerSheffieldPlateProfile0";
	rename -uid "37438C29-3149-84EC-7EF5-A9AFBE3D763A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerSheffieldPlateProfile1";
	rename -uid "E39B92BA-8247-17F2-0131-3798EE9B1C76";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerSheffieldPlateProfile2";
	rename -uid "D14D9BBF-4044-1C5A-2C73-1C886F08379A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerSheffieldPlateBodyColour";
	rename -uid "8BCA98F1-694C-6CB0-4FAA-AA8209B87ADC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSheffieldPlateBodyColour0";
	rename -uid "AC30908F-0E42-C04B-7DF8-2DA283918D09";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerSheffieldPlateBodyColour1";
	rename -uid "B09F6EA5-1C48-4559-9DBD-07955BBCD7FA";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerSheffieldPlateBodyColour2";
	rename -uid "B921B56E-A54D-CFC0-B241-3DB0A929F38F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerSheffieldPlateBodyColour3";
	rename -uid "99AE0BC1-CC45-650A-7FC8-78A08D63790D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerSheffieldPlatePigment";
	rename -uid "88C99424-3F41-A4B6-C4D5-68B1723D7542";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.36130679 0.097587347 0.042311411 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.50888133 0.47932017 0.43415365 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8796224 0.838799 0.7529422 ;
createNode ramp -n "TradeJewellerSheffieldPlateScatter";
	rename -uid "7B0A2933-794C-00C9-84AC-CD95A22797D9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34843999 0.34843999 0.34843999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.16697 0.16697 0.16697 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.117 0.117 0.117 ;
createNode aiStandardSurface -n "TradeJewellerSheffieldPlate";
	rename -uid "07D316D1-D14B-A701-EF8F-AEA8AD09AC5D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.18 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.47999998927116394;
	setAttr ".metalness" 0.97000002861022949;
	setAttr ".transmission_depth" 0.18;
	setAttr ".coat" 0.02500000037252903;
	setAttr ".coat_roughness" 0.11169999837875366;
	setAttr ".maker" -type "string" "{\"coat\": 0.025, \"composition\": \"Fused silver and copper sandwich\", \"family\": \"Decorative metalwork\", \"finish\": \"Dressed edge above a warm seam\", \"heightCm\": 14.0, \"key\": \"JewellerSheffieldPlate\", \"metalness\": 0.97, \"method\": \"layer\", \"name\": \"Sheffield plate\", \"palette\": [\"a2583a\", \"bdb8b0\", \"f1ece1\"], \"reliefCm\": 0.075, \"roughMax\": 0.38, \"roughMin\": 0.117, \"source\": \"Sheffield plate\", \"specularAnisotropy\": 0.48, \"specularIOR\": 1.51, \"structure\": \"Rolled sheet with a wrapped silver bead\", \"subsurface\": 0.0, \"thicknessCm\": 0.18, \"tools\": [\"rib2\", \"lap2~.016\", \"cord6x2\", \"roll98~.007\", \"file263@-7\"], \"transmission\": 0.0, \"widthCm\": 8.0}";
createNode bump2d -n "TradeJewellerSheffieldPlateStrike";
	rename -uid "01F14A27-B54E-B855-3F85-EAA8E1CBB980";
	setAttr ".bd" 0.075000002980232239;
createNode shadingEngine -n "TradeJewellerSheffieldPlateSG";
	rename -uid "BA3E23DB-924E-5D9E-A840-8982F46C13C7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "227A264A-BB4D-9C6F-46FE-D1A42710CD41";
createNode polyCube -n "polyCube3";
	rename -uid "6526A2CC-1C43-4143-72B6-6B8FE757848B";
	setAttr ".w" 8;
	setAttr ".h" 0.18;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerSheffieldPlateReading";
	rename -uid "616E57CB-F94D-640A-BFB2-06A6B883FDB1";
	setAttr ".i1" -type "float3" 0.45130605 0.27384487 1 ;
createNode ramp -n "TradeJewellerRolledGoldBody";
	rename -uid "F426DE8B-514D-6A5C-746B-5AA49630BF86";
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
createNode place2dTexture -n "TradeJewellerRolledGoldBodyLayout";
	rename -uid "4F919844-5C46-81B9-FD52-EE805565D438";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeJewellerRolledGoldProcess";
	rename -uid "36A433E3-8A49-63F4-B698-E59CFDA4305C";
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
createNode place2dTexture -n "TradeJewellerRolledGoldProcessLayout";
	rename -uid "E1B854EF-C347-20D8-A602-56B58BC8526D";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" -4;
	setAttr ".n" -type "float2" 0.017999999 0.01314 ;
createNode fractal -n "TradeJewellerRolledGoldInclusion";
	rename -uid "51524FB8-1549-9330-2B79-B1A01FB1003E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerRolledGoldInclusionChart";
	rename -uid "85B4D105-7045-93AA-2CC1-E79C64A45E58";
	setAttr ".re" -type "float2" 26 4 ;
createNode ramp -n "TradeJewellerRolledGoldInclusionGauge";
	rename -uid "A4B526E6-CB44-3723-DFF7-9BAAB2F165B2";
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
createNode ramp -n "TradeJewellerRolledGoldGrain";
	rename -uid "36080EDB-DF40-1980-4479-B098284D51DE";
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
createNode place2dTexture -n "TradeJewellerRolledGoldGrainLayout";
	rename -uid "9243CC58-7E4B-0CE6-3B3A-6D926304467F";
	setAttr ".re" -type "float2" 152 1 ;
	setAttr ".r" 2;
createNode fractal -n "TradeJewellerRolledGoldEdge";
	rename -uid "D9A988DA-5840-95FB-8E77-27B91C70BF6D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerRolledGoldEdgeChart";
	rename -uid "EF44DE74-3C46-9CC9-EDDD-0E9620FDFD7A";
	setAttr ".re" -type "float2" 284 45 ;
createNode ramp -n "TradeJewellerRolledGoldEdgeGauge";
	rename -uid "69EC8307-7546-2782-884B-60A59AFF4A00";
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
createNode plusMinusAverage -n "TradeJewellerRolledGoldDraw";
	rename -uid "48F7930C-3340-4C21-EA73-34B6A5911933";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeJewellerRolledGoldDraw0";
	rename -uid "982DE8E2-7942-9410-BBB0-7A9C13C91744";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeJewellerRolledGoldDraw1";
	rename -uid "FAAEBCA6-0646-7F6B-951E-A1A80FA7BBE3";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeJewellerRolledGoldRoller";
	rename -uid "22C94081-6843-B41A-338D-6C91D3AC612C";
createNode plusMinusAverage -n "TradeJewellerRolledGoldRibbon";
	rename -uid "0AC2E787-E54A-34B5-5D5F-599291F268BC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerRolledGoldRibbon0";
	rename -uid "779C9CF3-E140-FCB7-466F-7CB7B44FF366";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeJewellerRolledGoldRibbon1";
	rename -uid "9A0E97E9-0945-112E-B470-CC951CB04C03";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeJewellerRolledGoldRibbon2";
	rename -uid "6367846B-204D-AF82-E210-22BE8E114697";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeJewellerRolledGoldContact";
	rename -uid "E680CC9C-E74C-8475-B2FC-3482C0E9D442";
createNode plusMinusAverage -n "TradeJewellerRolledGoldBearing";
	rename -uid "E8CD1693-7341-5CB5-3DB1-F5BC83B0F68E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerRolledGoldBearing0";
	rename -uid "DAE8B2B0-A048-34C6-DB10-618FB33F6A57";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerRolledGoldBearing1";
	rename -uid "0BEC7E5A-9845-4194-31A3-CB9A5981A230";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerRolledGoldBearing2";
	rename -uid "39CBB7CD-5D48-8F4D-0FAB-7CB96B0FC332";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerRolledGoldBearing3";
	rename -uid "93AF9823-A54B-A049-1CD4-3299049C2195";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerRolledGoldProfile";
	rename -uid "7A99577A-A549-B0F9-9FC7-34BC6482296B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerRolledGoldProfile0";
	rename -uid "D1763731-3240-0457-A6A1-7ABF6C1F7F81";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerRolledGoldProfile1";
	rename -uid "BACC3779-B142-F756-F74A-84832EC737B2";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerRolledGoldProfile2";
	rename -uid "EF0E4BB6-6149-03C8-08F6-5CBE80D2166C";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerRolledGoldBodyColour";
	rename -uid "5A15143A-C340-925E-E94E-CA8415C810D9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerRolledGoldBodyColour0";
	rename -uid "69227C76-E04E-A6CA-F728-65B7A8D9333F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerRolledGoldBodyColour1";
	rename -uid "5A2C3958-7441-AF60-6C94-FB94185F9041";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerRolledGoldBodyColour2";
	rename -uid "881353CB-CF45-1BFF-11BF-CFA5C8664A97";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerRolledGoldBodyColour3";
	rename -uid "A34DCABB-2C49-E0F9-9934-9BBF0F7FCC26";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerRolledGoldPigment";
	rename -uid "3206888F-B44B-151F-3BC5-FE8B0EAD66A2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.28744084 0.093058966 0.015996294 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.67244315 0.38132602 0.076185383 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.90466118 0.69387174 0.26225066 ;
createNode ramp -n "TradeJewellerRolledGoldScatter";
	rename -uid "6FB4E211-7D4C-745C-AA53-CAB012313F20";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.25659999 0.25659999 0.25659999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.12205 0.12205 0.12205 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.085000001 0.085000001 0.085000001 ;
createNode aiStandardSurface -n "TradeJewellerRolledGold";
	rename -uid "DD6543CA-5D42-DF84-9002-5DB1F474A424";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.058 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.62999999523162842;
	setAttr ".metalness" 0.99000000953674316;
	setAttr ".transmission_depth" 0.058;
	setAttr ".coat_roughness" 0.081699997186660767;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Gold alloy face bonded to brass\", \"family\": \"Decorative metalwork\", \"finish\": \"Soft wheel gloss\", \"heightCm\": 7.0, \"key\": \"JewellerRolledGold\", \"metalness\": 0.99, \"method\": \"pull\", \"name\": \"Rolled gold\", \"palette\": [\"925622\", \"d6a64e\", \"f4d98c\"], \"reliefCm\": 0.0049, \"roughMax\": 0.28, \"roughMin\": 0.085, \"source\": \"Rolled gold\", \"specularAnisotropy\": 0.63, \"specularIOR\": 1.5, \"structure\": \"Compression flow along ribbon stock\", \"subsurface\": 0.0, \"thicknessCm\": 0.058, \"tools\": [\"roll2\", \"fold7@-4~.018\", \"rind26x4\", \"file152@2\", \"cord284x45\"], \"transmission\": 0.0, \"widthCm\": 4.0}";
createNode bump2d -n "TradeJewellerRolledGoldStrike";
	rename -uid "2CE7AF33-0244-C7E8-8660-B986A82F9D77";
	setAttr ".bd" 0.0049000000581145287;
createNode shadingEngine -n "TradeJewellerRolledGoldSG";
	rename -uid "D1969A34-B441-8B45-0611-0F867FEDEE93";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "B98773A9-7244-B359-2B1D-3FB1A1F9941E";
createNode polyCube -n "polyCube4";
	rename -uid "420589D4-5B48-2920-3183-CD8F390E7F5E";
	setAttr ".w" 4;
	setAttr ".h" 0.058;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerRolledGoldReading";
	rename -uid "7B73F614-D841-727F-F38B-4FA056AF333F";
	setAttr ".i1" -type "float3" 0.4987976 0.19542848 1 ;
createNode ramp -n "TradeJewellerGoldLeafBody";
	rename -uid "4ECCE4F5-FA4A-7D4F-ABB1-52B6B37E4067";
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
createNode place2dTexture -n "TradeJewellerGoldLeafBodyLayout";
	rename -uid "4AC1E750-F24C-261E-EBCA-21A19E69F276";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeJewellerGoldLeafProcess";
	rename -uid "421D5109-4140-9CAF-EB93-FEBB41EA2EC5";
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
createNode place2dTexture -n "TradeJewellerGoldLeafProcessLayout";
	rename -uid "B9766C41-BE4F-BB6F-CDB0-E5A3FC8BB8F0";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode ramp -n "TradeJewellerGoldLeafInclusion";
	rename -uid "B0C5899A-A142-87C2-B0F6-2EBCC8114683";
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
createNode place2dTexture -n "TradeJewellerGoldLeafInclusionLayout";
	rename -uid "A420E98E-8345-2A9D-F4FB-A1A53ADB2619";
	setAttr ".re" -type "float2" 16 1 ;
	setAttr ".r" 33;
	setAttr ".n" -type "float2" 0.048 0.035039999 ;
createNode fractal -n "TradeJewellerGoldLeafGrain";
	rename -uid "ED1A41EA-354C-1909-2A54-33B9C76FAC92";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerGoldLeafGrainChart";
	rename -uid "785A4808-2F4E-7F36-E3DB-7BB4C5CFF83A";
	setAttr ".re" -type "float2" 99 168 ;
createNode ramp -n "TradeJewellerGoldLeafGrainGauge";
	rename -uid "197110A5-AA41-5926-98AB-F28EC9E460FD";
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
createNode fractal -n "TradeJewellerGoldLeafEdge";
	rename -uid "74E6B6F9-5A41-48DF-AF1C-AF8302169D35";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerGoldLeafEdgeChart";
	rename -uid "FED9F591-954D-6CF8-82C6-928B6DEA72B9";
	setAttr ".re" -type "float2" 311 311 ;
createNode ramp -n "TradeJewellerGoldLeafEdgeGauge";
	rename -uid "A05C70B7-1B4F-C1FF-575F-ACBE5470035D";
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
createNode ramp -n "TradeJewellerGoldLeafCover";
	rename -uid "DCC615BF-194B-D782-9631-9DA9FE855569";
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
createNode plusMinusAverage -n "TradeJewellerGoldLeafRaisedCoat";
	rename -uid "89DF9343-5F42-AA06-7D23-9999EDFCF05B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerGoldLeafRaisedCoat0";
	rename -uid "5CD710A4-DE46-E029-E44D-24A270EE2C45";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeJewellerGoldLeafRaisedCoat1";
	rename -uid "BA127952-CA43-E989-6E17-E2806ABA8871";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeJewellerGoldLeafRaisedCoat2";
	rename -uid "397D2AD8-D443-EBCC-7A38-03A538492992";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerGoldLeafRaisedCoat3";
	rename -uid "5BE77423-A341-BC08-2F79-F998F5785D46";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeJewellerGoldLeafGround";
	rename -uid "024A8437-F64B-57BE-DB41-5FADD1253755";
createNode blendColors -n "TradeJewellerGoldLeafContact";
	rename -uid "47A27630-6F4A-69D3-0268-D58BE04F14C0";
createNode plusMinusAverage -n "TradeJewellerGoldLeafBearing";
	rename -uid "B446D392-A342-B5FE-6E8F-E88BCE26028F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerGoldLeafBearing0";
	rename -uid "02F98AD7-F545-147F-F7C9-52974908CC08";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerGoldLeafBearing1";
	rename -uid "5EA0A26F-EF4B-8C5E-253F-F3830222F4F5";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerGoldLeafBearing2";
	rename -uid "8D572FAB-2C45-BBDA-E04C-A6807B6EF972";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerGoldLeafBearing3";
	rename -uid "FB6BD56E-2644-0702-48BD-3CAF67B7EDC1";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerGoldLeafProfile";
	rename -uid "31CBC7AB-ED45-15DE-63EF-AD96AFC8509C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerGoldLeafProfile0";
	rename -uid "5D16E1F4-444B-7B37-1553-839C58B6300E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerGoldLeafProfile1";
	rename -uid "B7584156-0F4F-9957-2C0D-B6876368C3AA";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerGoldLeafProfile2";
	rename -uid "F136AAAD-8548-9703-03BB-21883482845F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerGoldLeafBodyColour";
	rename -uid "E4DD6EB1-FC4C-201A-3E2D-608586C2E141";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerGoldLeafBodyColour0";
	rename -uid "928308E0-9640-27AE-2AD7-D29255A566D0";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerGoldLeafBodyColour1";
	rename -uid "5C60DF87-BC46-19B8-D80B-1EB27DA94EB7";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerGoldLeafBodyColour2";
	rename -uid "86488B43-8D4E-EE42-ADA7-3DBA8ADA19FD";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerGoldLeafBodyColour3";
	rename -uid "08620703-6547-6AD4-3A44-B580E122DE8A";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerGoldLeafPigment";
	rename -uid "17FF4801-CE41-7D66-B8F7-C9A4388EA32F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.3712377 0.10224173 0.02121901 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.78353781 0.44520119 0.064803265 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.94730651 0.74540418 0.27467731 ;
createNode ramp -n "TradeJewellerGoldLeafScatter";
	rename -uid "F9942CC4-DC49-882C-1279-1E8F80245E09";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.37799999 0.37799999 0.37799999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34571999 0.34571999 0.34571999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.16011 0.16011 0.16011 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.109 0.109 0.109 ;
createNode aiStandardSurface -n "TradeJewellerGoldLeaf";
	rename -uid "73977EC8-4E45-32BA-722A-5DA8B9F1ECAB";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.6 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.30000001192092896;
	setAttr ".metalness" 0.96399998664855957;
	setAttr ".transmission_depth" 0.6;
	setAttr ".coat_roughness" 0.10741999745368958;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Leaf over red bole and chalk\", \"family\": \"Decorative metalwork\", \"finish\": \"Agate burnish\", \"heightCm\": 16.0, \"key\": \"JewellerGoldLeaf\", \"metalness\": 0.964, \"method\": \"layer\", \"name\": \"Gold leaf\", \"palette\": [\"a45a28\", \"e5b248\", \"f9e08f\"], \"reliefCm\": 0.014, \"roughMax\": 0.378, \"roughMin\": 0.109, \"source\": \"Gold leaf\", \"specularAnisotropy\": 0.3, \"specularIOR\": 1.5, \"structure\": \"Leaf joins over small cushion wrinkles\", \"subsurface\": 0.0, \"thicknessCm\": 0.6, \"tools\": [\"lap2\", \"lap2@90~.009\", \"fold16@33~.048\", \"crazing99x168\", \"dust311\"], \"transmission\": 0.0, \"widthCm\": 16.0}";
createNode bump2d -n "TradeJewellerGoldLeafStrike";
	rename -uid "FB183DCF-6F4F-EC03-5526-8F977353D352";
	setAttr ".bd" 0.014000000432133675;
createNode shadingEngine -n "TradeJewellerGoldLeafSG";
	rename -uid "FB98129B-B648-C6AD-D18D-D2AE2415F6D1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "F511CB04-CA46-CDC4-2EE3-AA800DCF08CC";
createNode polyCube -n "polyCube5";
	rename -uid "B1238FF2-5245-2517-0CBF-F0AA68745651";
	setAttr ".w" 16;
	setAttr ".h" 0.6;
	setAttr ".d" 16;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerGoldLeafReading";
	rename -uid "30C0AB99-A641-5F47-3208-07AF4D2EEA79";
	setAttr ".i1" -type "float3" 0.54373282 0.25662524 1 ;
createNode fractal -n "TradeJewellerBronzePowderBody";
	rename -uid "75AF1B8B-A14F-4446-32CC-779B96F29760";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerBronzePowderBodyChart";
	rename -uid "DA4D43CD-4648-9FBA-3631-A9AAB78369ED";
	setAttr ".re" -type "float2" 5 3 ;
createNode ramp -n "TradeJewellerBronzePowderBodyGauge";
	rename -uid "D0ADE3E7-D840-D0DF-7D7D-8493D59E995A";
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
createNode ramp -n "TradeJewellerBronzePowderProcess";
	rename -uid "3E40127D-764F-EADA-1105-BFA6C8FE1549";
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
createNode place2dTexture -n "TradeJewellerBronzePowderProcessLayout";
	rename -uid "54896EEF-B342-7B3A-7B4D-5C923F6C50BD";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".r" -21;
	setAttr ".n" -type "float2" 0.14 0.1022 ;
createNode fractal -n "TradeJewellerBronzePowderInclusion";
	rename -uid "75A775BE-FF45-0D23-A9F5-DE9C445E7A5C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerBronzePowderInclusionChart";
	rename -uid "9F014D94-6949-A668-00BB-6187FBB01DDA";
	setAttr ".re" -type "float2" 28 24 ;
createNode ramp -n "TradeJewellerBronzePowderInclusionGauge";
	rename -uid "E1BBD00C-104D-C671-B5D0-4FA7A94D4537";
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
createNode ramp -n "TradeJewellerBronzePowderGrain";
	rename -uid "F3DA7058-EF40-749E-6B65-F5A9E32C3290";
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
createNode place2dTexture -n "TradeJewellerBronzePowderGrainLayout";
	rename -uid "90C5004F-9041-8ED4-5CFE-E2845018048A";
	setAttr ".re" -type "float2" 94 1 ;
	setAttr ".r" -26;
	setAttr ".n" -type "float2" 0.046999998 0.034309998 ;
createNode fractal -n "TradeJewellerBronzePowderEdge";
	rename -uid "FC616187-0247-FE69-F8AF-55B6BF075B08";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerBronzePowderEdgeChart";
	rename -uid "EF6D172A-A44A-A178-2C77-CDAF29CE29D0";
	setAttr ".re" -type "float2" 211 211 ;
createNode ramp -n "TradeJewellerBronzePowderEdgeGauge";
	rename -uid "09F48B0B-0F44-75E5-1A63-8EBDD0B3EC35";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[2].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.44999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[5].ep" 0.69999998807907104;
	setAttr ".cel[5].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.41 0.41 0.41 ;
createNode ramp -n "TradeJewellerBronzePowderPlatelet";
	rename -uid "CFEB351B-6D49-5AAC-37DF-7CABBFD277BC";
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
createNode blendColors -n "TradeJewellerBronzePowderFlakes";
	rename -uid "284A7D30-144A-8E51-3721-CD84001E39A1";
createNode plusMinusAverage -n "TradeJewellerBronzePowderSpecimen";
	rename -uid "BA06AC19-234F-5A5F-233E-54BCEBCBA03A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerBronzePowderSpecimen0";
	rename -uid "B68208CA-AE46-100C-380B-60A21DF5EA7E";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeJewellerBronzePowderSpecimen1";
	rename -uid "C1F8D49A-3F48-BFFB-FF2D-C993F65D54A8";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeJewellerBronzePowderSpecimen2";
	rename -uid "2FF1D8AF-D145-2C5F-AC37-299762B9AD2F";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeJewellerBronzePowderContact";
	rename -uid "42736922-1A4F-6A2E-0B5A-5196128A001D";
createNode plusMinusAverage -n "TradeJewellerBronzePowderBearing";
	rename -uid "BD69BB28-8A4A-5EDD-092E-DB8FF391CCF4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBronzePowderBearing0";
	rename -uid "A89166F5-3846-551F-7BA2-0C831253D07F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerBronzePowderBearing1";
	rename -uid "90071533-DB49-B908-BA5A-089FA89BCACD";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerBronzePowderBearing2";
	rename -uid "E1FCD184-284F-83EC-C86E-CDB2A1761047";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerBronzePowderBearing3";
	rename -uid "84C91197-BA4D-A291-A855-EAB6F8280954";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerBronzePowderProfile";
	rename -uid "ADCE7400-A747-4A77-14C9-3CB02DA3DBC9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerBronzePowderProfile0";
	rename -uid "41F583E5-D649-8F7D-5DED-D29F7DB23D16";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerBronzePowderProfile1";
	rename -uid "B755B92A-D24F-A64B-A7F4-4398C256AB53";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerBronzePowderProfile2";
	rename -uid "ED5FF58B-5C4E-5630-0764-4B81E676656C";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerBronzePowderBodyColour";
	rename -uid "CC64D893-7B48-3A24-C092-CDA8479459C7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBronzePowderBodyColour0";
	rename -uid "464EDECA-1140-BE5C-5EDE-9F90840E004B";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerBronzePowderBodyColour1";
	rename -uid "BC427AEF-7946-A90F-8850-3E9506A678DA";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerBronzePowderBodyColour2";
	rename -uid "31E1A088-AF4B-83B5-0988-4992CC69035A";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerBronzePowderBodyColour3";
	rename -uid "280E8690-FE4D-8E1F-7B11-DFAC1C57CA35";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerBronzePowderPigment";
	rename -uid "403183C4-5B4B-170C-58DE-D0B6E67AD6B5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13286832 0.038204372 0.0097212177 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.41788507 0.17144111 0.034339808 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.7011019 0.45641103 0.11697067 ;
createNode ramp -n "TradeJewellerBronzePowderScatter";
	rename -uid "787733FF-744D-3048-81FA-F9A5C2ACF318";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54171997 0.54171997 0.54171997 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.32161 0.32161 0.32161 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.26100001 0.26100001 0.26100001 ;
createNode aiStandardSurface -n "TradeJewellerBronzePowder";
	rename -uid "9A55FFA3-FA45-8556-740B-B99E9F83B87C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 4.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.19 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5299999713897705;
	setAttr ".specular_anisotropy" 0.18999999761581421;
	setAttr ".metalness" 0.79000002145767212;
	setAttr ".transmission_depth" 0.19;
	setAttr ".coat" 0.070000000298023224;
	setAttr ".coat_roughness" 0.21170000731945038;
	setAttr ".maker" -type "string" "{\"coat\": 0.07, \"composition\": \"Copper alloy platelets\", \"family\": \"Decorative metalwork\", \"finish\": \"Hand rubbed metallic dust\", \"heightCm\": 4.6, \"key\": \"JewellerBronzePowder\", \"metalness\": 0.79, \"method\": \"flake\", \"name\": \"Bronze powder\", \"palette\": [\"663719\", \"ad7334\", \"dab460\"], \"reliefCm\": 0.0073, \"roughMax\": 0.58, \"roughMin\": 0.261, \"source\": \"Bronze powder\", \"specularAnisotropy\": 0.19, \"specularIOR\": 1.53, \"structure\": \"Overlapping burnished flakes in size\", \"subsurface\": 0.0, \"thicknessCm\": 0.19, \"tools\": [\"rind5x3\", \"fold13@-21~.14\", \"fleck28x24\", \"tooth94@-26~.047\", \"slag211\"], \"transmission\": 0.0, \"widthCm\": 4.1}";
createNode bump2d -n "TradeJewellerBronzePowderStrike";
	rename -uid "F67BA686-8D4D-5DB9-5F0E-2EA0FD9613C4";
	setAttr ".bd" 0.0073000001721084118;
createNode shadingEngine -n "TradeJewellerBronzePowderSG";
	rename -uid "5ECFE92B-EA4E-6897-6680-57907C80A86E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "F4F8993F-7841-6D13-C515-1EBA7C484372";
createNode polyCube -n "polyCube6";
	rename -uid "2C55A8F1-B44D-33E1-8300-5092D23B242E";
	setAttr ".w" 4.1;
	setAttr ".h" 0.19;
	setAttr ".d" 4.6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerBronzePowderReading";
	rename -uid "F0D186DF-694B-854D-B256-3C822D694CD5";
	setAttr ".i1" -type "float3" 0.65000552 0.36582023 1 ;
createNode ramp -n "TradeJewellerOrmoluBody";
	rename -uid "5FD9D6C1-4340-5A9E-7097-50ABE45BB70E";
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
createNode place2dTexture -n "TradeJewellerOrmoluBodyLayout";
	rename -uid "BBF23F28-7B4F-2C8F-B404-32A6A15D2B4B";
	setAttr ".re" -type "float2" 3 5 ;
createNode ramp -n "TradeJewellerOrmoluProcess";
	rename -uid "0724610F-FF41-2FBC-66E4-FB89149445FC";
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
createNode place2dTexture -n "TradeJewellerOrmoluProcessLayout";
	rename -uid "611F5EC4-6A4A-4670-EC0A-20A3F2D9EC05";
	setAttr ".re" -type "float2" 3 5 ;
createNode ramp -n "TradeJewellerOrmoluInclusion";
	rename -uid "C298928B-0149-DC61-BA40-B7BA258E59F4";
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
createNode place2dTexture -n "TradeJewellerOrmoluInclusionLayout";
	rename -uid "955B4516-2E45-2A9B-220D-BAB7F84C3558";
	setAttr ".re" -type "float2" 20 34 ;
	setAttr ".n" -type "float2" 0.046999998 0.034309998 ;
createNode ramp -n "TradeJewellerOrmoluGrain";
	rename -uid "636C7352-C84F-F043-2FBF-CCB28E542042";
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
createNode place2dTexture -n "TradeJewellerOrmoluGrainLayout";
	rename -uid "E601BB4B-F141-F923-D39B-C686E25CB79F";
	setAttr ".re" -type "float2" 88 1 ;
	setAttr ".r" 47;
createNode fractal -n "TradeJewellerOrmoluEdge";
	rename -uid "0E9E72DA-1C45-812C-CD70-6286044045F0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerOrmoluEdgeChart";
	rename -uid "F5691335-8744-2D11-2782-E8AC1188B96D";
	setAttr ".re" -type "float2" 262 262 ;
createNode ramp -n "TradeJewellerOrmoluEdgeGauge";
	rename -uid "72479165-6442-302C-235B-AEA1AECEE68E";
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
createNode ramp -n "TradeJewellerOrmoluPress";
	rename -uid "CB80DEC7-EE4F-B67E-43C6-299E69F202D9";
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
createNode plusMinusAverage -n "TradeJewellerOrmoluImpression";
	rename -uid "F69A1FEF-4746-D095-401E-AAB01A44C6E9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerOrmoluImpression0";
	rename -uid "5CBB0E13-414E-5B96-C54C-BCA31F112984";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeJewellerOrmoluImpression1";
	rename -uid "A04A5C6F-9C4D-5F4C-97B7-14B31F8C57DF";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeJewellerOrmoluImpression2";
	rename -uid "5084D9AD-0B49-AB8B-CF07-FCBDE0039B88";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeJewellerOrmoluVent";
	rename -uid "FB27659B-7B42-FD23-0921-4C87FA861F47";
createNode blendColors -n "TradeJewellerOrmoluContact";
	rename -uid "BF918427-F543-D807-7B34-5B9D4F6E2FC3";
createNode plusMinusAverage -n "TradeJewellerOrmoluBearing";
	rename -uid "D78C7E7D-4347-23BE-8178-0A95BC07935C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerOrmoluBearing0";
	rename -uid "7A1262B9-2641-AD27-6AAA-B88F94005C62";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerOrmoluBearing1";
	rename -uid "371E326B-4D4C-5E3E-9FD8-49A357A61EC8";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerOrmoluBearing2";
	rename -uid "9FAE887A-1F4E-2298-DE94-D2B6F4BCEF24";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerOrmoluBearing3";
	rename -uid "3FEB6514-944A-8BA1-0A7E-0AA7A962CB3D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerOrmoluProfile";
	rename -uid "583BE3CC-A34F-E3FA-F595-AC99DDF9CF1F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerOrmoluProfile0";
	rename -uid "CB3A0E58-D847-A360-9768-C3837E6DA95D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerOrmoluProfile1";
	rename -uid "6E24D3E8-274D-79DC-A4B9-DE84A628C424";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerOrmoluProfile2";
	rename -uid "94BAA3FD-8B4F-77B2-4332-42904EC0AD00";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerOrmoluBodyColour";
	rename -uid "453B0C7E-A441-7458-C49C-DABF73E517D7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerOrmoluBodyColour0";
	rename -uid "96DF9D91-694A-1638-7D1F-E185E17DD4CE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerOrmoluBodyColour1";
	rename -uid "3F982A68-6149-7B28-7699-26AFAC0C524E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerOrmoluBodyColour2";
	rename -uid "A7C6D80F-5D48-672E-4493-3CB9A246593B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerOrmoluBodyColour3";
	rename -uid "0EA2B4F6-7C48-F80E-4AB5-4EBBAC301CD8";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerOrmoluPigment";
	rename -uid "0011C8C8-674A-8E89-8F3A-A180E00FA3AD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.27467731 0.066625938 0.010329823 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.63075715 0.28744084 0.035601314 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8796224 0.60382736 0.1682694 ;
createNode ramp -n "TradeJewellerOrmoluScatter";
	rename -uid "F77F8422-5A4E-9000-84DD-39800B720386";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.449 0.449 0.449 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.40663999 0.40663999 0.40663999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.16306999 0.16306999 0.16306999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.096000001 0.096000001 0.096000001 ;
createNode aiStandardSurface -n "TradeJewellerOrmolu";
	rename -uid "E67BC332-9E44-3B64-BF4C-13BF6B381769";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.74 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5299999713897705;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 0.74;
	setAttr ".coat" 0.035000000149011612;
	setAttr ".coat_roughness" 0.11085999757051468;
	setAttr ".maker" -type "string" "{\"coat\": 0.035, \"composition\": \"Gilt bronze\", \"family\": \"Decorative metalwork\", \"finish\": \"Alternating matt and burnished gilding\", \"heightCm\": 9.0, \"key\": \"JewellerOrmolu\", \"metalness\": 0.94, \"method\": \"stamp\", \"name\": \"Ormolu\", \"palette\": [\"8f491a\", \"d09235\", \"f1cc72\"], \"reliefCm\": 0.21, \"roughMax\": 0.449, \"roughMin\": 0.096, \"source\": \"Ormolu\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.53, \"structure\": \"Chased ground around relief bosses\", \"subsurface\": 0.0, \"thicknessCm\": 0.74, \"tools\": [\"bead3x5\", \"ring3x5\", \"pit20x34~.047\", \"hatch88@47\", \"pore262\"], \"transmission\": 0.0, \"widthCm\": 6.9}";
createNode bump2d -n "TradeJewellerOrmoluStrike";
	rename -uid "E38C1D53-CE43-34A8-C3DB-C78E1BC3F435";
	setAttr ".bd" 0.20999999344348907;
createNode shadingEngine -n "TradeJewellerOrmoluSG";
	rename -uid "C4F8281D-E444-D73F-27B1-3AA692BB3484";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "FA575C33-804E-3D0E-1FFE-6690DF8775E9";
createNode polyCube -n "polyCube7";
	rename -uid "FB745B93-F347-67A9-4E99-63A1626A6082";
	setAttr ".w" 6.9;
	setAttr ".h" 0.74;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerOrmoluReading";
	rename -uid "CF105D3A-C045-E441-88EE-448442AD12D0";
	setAttr ".i1" -type "float3" 0.31470454 0.38156128 1 ;
createNode ramp -n "TradeJewellerEngravedBrassBody";
	rename -uid "20F7C937-9146-853E-7A1B-BE84E8669DDD";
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
createNode place2dTexture -n "TradeJewellerEngravedBrassBodyLayout";
	rename -uid "0FFF0872-354A-C9A5-A930-2586980A3786";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 34;
createNode ramp -n "TradeJewellerEngravedBrassProcess";
	rename -uid "B749F1BB-EE42-5A9B-0256-6FA5DDDFF855";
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
createNode place2dTexture -n "TradeJewellerEngravedBrassProcessLayout";
	rename -uid "9C360F8A-C74F-21ED-7AC1-08AC476F162A";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".r" -42;
createNode ramp -n "TradeJewellerEngravedBrassInclusion";
	rename -uid "D81E917C-6E4D-A460-35C4-F7AE0FC8BE52";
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
createNode place2dTexture -n "TradeJewellerEngravedBrassInclusionLayout";
	rename -uid "2655E857-6048-D086-290D-00A298A66369";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradeJewellerEngravedBrassGrain";
	rename -uid "2919EC9B-064F-8AEE-DBCD-8196876D9769";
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
createNode place2dTexture -n "TradeJewellerEngravedBrassGrainLayout";
	rename -uid "DBE70994-C748-41F4-AC03-598B145B18D4";
	setAttr ".re" -type "float2" 142 1 ;
	setAttr ".r" 33;
createNode ramp -n "TradeJewellerEngravedBrassEdge";
	rename -uid "0A9018DD-BB49-A657-B570-13AA82053F15";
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
createNode place2dTexture -n "TradeJewellerEngravedBrassEdgeLayout";
	rename -uid "AC1107AB-DE43-6F28-71DA-939448C87C6D";
	setAttr ".re" -type "float2" 216 1 ;
	setAttr ".r" -42;
createNode ramp -n "TradeJewellerEngravedBrassPolisher";
	rename -uid "C546FCCF-EE4D-F97D-6ACE-BE86752CBA0E";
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
createNode plusMinusAverage -n "TradeJewellerEngravedBrassFacet";
	rename -uid "1CCA25D2-7641-913E-689C-578443638C5F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEngravedBrassFacet0";
	rename -uid "88AACE61-B449-1249-0A38-1AA8943D8899";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeJewellerEngravedBrassFacet1";
	rename -uid "929985BC-DF45-49CA-BB81-929AA4156C37";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerEngravedBrassFacet2";
	rename -uid "5412E046-194B-1D61-6207-5B89C4C840DC";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeJewellerEngravedBrassGleam";
	rename -uid "C6676820-BE42-CA40-D4EC-70A1D543DAF0";
createNode blendColors -n "TradeJewellerEngravedBrassContact";
	rename -uid "ADFF5F01-F049-5E61-752E-0EBF6EE29749";
createNode plusMinusAverage -n "TradeJewellerEngravedBrassBearing";
	rename -uid "E3B73BCE-3A4F-3644-F04C-8D8AF400A8E9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEngravedBrassBearing0";
	rename -uid "CAC56510-7A4F-7769-3E21-0CB22ACAF1D7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerEngravedBrassBearing1";
	rename -uid "5B1C527B-A64A-129A-A7F4-9FB470048477";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerEngravedBrassBearing2";
	rename -uid "8278DFB0-3441-131A-ED79-A1A8AA67D54F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerEngravedBrassBearing3";
	rename -uid "F5458C13-8B4D-FC33-9AD7-BF9619FED756";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerEngravedBrassProfile";
	rename -uid "FEDB762D-5D48-DF0E-7C28-098B05682588";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEngravedBrassProfile0";
	rename -uid "546D4E09-1A40-5C73-7194-CCB538A4880F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerEngravedBrassProfile1";
	rename -uid "05D05ECB-6246-2594-F64A-6F9F17825D0F";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerEngravedBrassProfile2";
	rename -uid "4455EF30-7147-B762-645B-A3B03B33F44A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerEngravedBrassBodyColour";
	rename -uid "61C9F190-DF4D-EFBD-2196-6BBEF25DFCD0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEngravedBrassBodyColour0";
	rename -uid "BD841538-304A-0220-6F7B-2B9E7111663E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerEngravedBrassBodyColour1";
	rename -uid "6B5C25A9-254F-14D3-432B-F1B185D82340";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerEngravedBrassBodyColour2";
	rename -uid "7D862F2A-EF49-E908-8A49-70AC95F3F57B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerEngravedBrassBodyColour3";
	rename -uid "9422D8C2-7F4D-803C-0944-BB8E7E39E5C4";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerEngravedBrassPigment";
	rename -uid "93124A0B-9F4A-6248-9735-28A99C627249";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.17464741 0.054480277 0.0097212177 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.54572445 0.29177064 0.063010015 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8796224 0.64447969 0.23455058 ;
createNode ramp -n "TradeJewellerEngravedBrassScatter";
	rename -uid "3136688E-B64F-43ED-50BC-A2BFAB77D4C1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.42028001 0.42028001 0.42028001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19189 0.19189 0.19189 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.12899999 0.12899999 0.12899999 ;
createNode aiStandardSurface -n "TradeJewellerEngravedBrass";
	rename -uid "5D77D5C3-5844-FD1A-9472-AF884B9ED2C1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.36 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.64999997615814209;
	setAttr ".metalness" 0.95499998331069946;
	setAttr ".transmission_depth" 0.36;
	setAttr ".coat" 0.054999999701976776;
	setAttr ".coat_roughness" 0.12890000641345978;
	setAttr ".maker" -type "string" "{\"coat\": 0.055, \"composition\": \"Yellow brass\", \"family\": \"Decorative metalwork\", \"finish\": \"Graver crest left polished\", \"heightCm\": 6.0, \"key\": \"JewellerEngravedBrass\", \"metalness\": 0.955, \"method\": \"cut\", \"name\": \"Engraved brass\", \"palette\": [\"744219\", \"c39347\", \"f1d285\"], \"reliefCm\": 0.039, \"roughMax\": 0.46, \"roughMin\": 0.129, \"source\": \"Engraved brass\", \"specularAnisotropy\": 0.65, \"specularIOR\": 1.51, \"structure\": \"Bright slant cuts between chased lines\", \"subsurface\": 0.0, \"thicknessCm\": 0.36, \"tools\": [\"slot8@34\", \"rib5@-42\", \"eye3x4\", \"file142@33\", \"comb216@-42\"], \"transmission\": 0.0, \"widthCm\": 5.8}";
createNode bump2d -n "TradeJewellerEngravedBrassStrike";
	rename -uid "38F08ACA-754E-3FAE-F7A4-329508A1F448";
	setAttr ".bd" 0.039000000804662704;
createNode shadingEngine -n "TradeJewellerEngravedBrassSG";
	rename -uid "AF5C4B79-4646-BDD3-86A0-E8B3FFF65F0C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "937A187F-644F-3124-EFB9-FDBA3C220664";
createNode polyCube -n "polyCube8";
	rename -uid "3B966FB7-F445-08CA-71BB-59B7C7722342";
	setAttr ".w" 5.8;
	setAttr ".h" 0.36;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerEngravedBrassReading";
	rename -uid "51BFA52F-B64D-B433-C25A-949DBEDAAB63";
	setAttr ".i1" -type "float3" 0.44516629 0.36449549 1 ;
createNode ramp -n "TradeJewellerDamascenedSteelBody";
	rename -uid "7A4B34A2-5E42-5125-6C8D-D581015CCA11";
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
createNode place2dTexture -n "TradeJewellerDamascenedSteelBodyLayout";
	rename -uid "D918FC14-A64D-4CBB-F0BC-B5A76D17EEE4";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" 38;
createNode ramp -n "TradeJewellerDamascenedSteelProcess";
	rename -uid "466BF09D-4E4C-7E85-8C6A-5995EA4F227E";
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
createNode place2dTexture -n "TradeJewellerDamascenedSteelProcessLayout";
	rename -uid "EB4D9CCE-8741-E2D1-FFEF-75BC6D046207";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" -38;
createNode fractal -n "TradeJewellerDamascenedSteelInclusion";
	rename -uid "1CCAA6FE-EC4B-0A04-1B0F-FCA0E3DF20C7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerDamascenedSteelInclusionChart";
	rename -uid "7D90A041-674C-D933-2D12-5E951B5647E1";
	setAttr ".re" -type "float2" 23 3 ;
createNode ramp -n "TradeJewellerDamascenedSteelInclusionGauge";
	rename -uid "8F160FFB-1A47-33AB-4254-A191A5C5C318";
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
createNode ramp -n "TradeJewellerDamascenedSteelGrain";
	rename -uid "3FD431F7-104E-66A3-385A-70A810F38D39";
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
createNode place2dTexture -n "TradeJewellerDamascenedSteelGrainLayout";
	rename -uid "C6CC2BEC-FD46-8ECC-AD7D-E19D7AB75F1B";
	setAttr ".re" -type "float2" 97 1 ;
	setAttr ".r" 38;
createNode ramp -n "TradeJewellerDamascenedSteelEdge";
	rename -uid "A2E22A3F-F54E-9BD0-C743-50944FD7DF56";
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
createNode place2dTexture -n "TradeJewellerDamascenedSteelEdgeLayout";
	rename -uid "DD11B2F6-CE41-2408-D2C4-47B763D2E5B0";
	setAttr ".re" -type "float2" 164 1 ;
	setAttr ".r" -38;
createNode ramp -n "TradeJewellerDamascenedSteelKeyway";
	rename -uid "E8BC931C-6D4C-7589-11AE-10B1187AB0A6";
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
createNode plusMinusAverage -n "TradeJewellerDamascenedSteelDam";
	rename -uid "17056A11-3B4A-FD75-CC94-62B4FF500CEC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerDamascenedSteelDam0";
	rename -uid "42332FD3-114D-233A-573B-6EB2918F0008";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeJewellerDamascenedSteelDam1";
	rename -uid "5301FC2C-C84C-7B6C-C4B9-C493205886F2";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerDamascenedSteelDam2";
	rename -uid "F23871CB-D54C-A99D-1516-59AE10092FE2";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeJewellerDamascenedSteelSet";
	rename -uid "60404D9E-6342-27ED-0E38-69AFD69BCA8F";
createNode blendColors -n "TradeJewellerDamascenedSteelContact";
	rename -uid "E7FCB1FF-774E-9BEC-2B21-1F90C90FDC48";
createNode plusMinusAverage -n "TradeJewellerDamascenedSteelBearing";
	rename -uid "08DDCEA7-CA4E-26BF-0BAD-27A24DA44FD3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerDamascenedSteelBearing0";
	rename -uid "3093608E-6B43-2511-0EC0-91B4C6E61502";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerDamascenedSteelBearing1";
	rename -uid "FD085730-ED4C-5AAC-8007-F18F4CB8574C";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerDamascenedSteelBearing2";
	rename -uid "2BCE4B81-B548-39C0-30EA-1B982320F69C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerDamascenedSteelBearing3";
	rename -uid "D68B47A4-6A4B-946A-3572-C1A6CD7D4F33";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerDamascenedSteelProfile";
	rename -uid "E3CE4FCA-5C4E-20ED-FA0A-D08B185BD741";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerDamascenedSteelProfile0";
	rename -uid "6E5D15FD-2049-A1D8-5745-1EBEF9EAEC1C";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerDamascenedSteelProfile1";
	rename -uid "E3689823-7041-A08E-2E13-70B12E5D6BD9";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerDamascenedSteelProfile2";
	rename -uid "8427D81D-A848-4630-8E37-A4B0F7D38B5E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerDamascenedSteelBodyColour";
	rename -uid "FB12935F-F943-F6A1-20DE-6A9D6D2C4C74";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerDamascenedSteelBodyColour0";
	rename -uid "44C0F855-9E4F-1856-E7E5-62B991CCC1F9";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerDamascenedSteelBodyColour1";
	rename -uid "141FC77B-E44D-52E4-2EBB-BC9199D7BCDB";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerDamascenedSteelBodyColour2";
	rename -uid "7294AAA1-F840-462D-5641-AA9B951A1C47";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerDamascenedSteelBodyColour3";
	rename -uid "7C7E9FB3-0048-4753-8BB8-23827307AE36";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerDamascenedSteelPigment";
	rename -uid "13E12D3A-DB40-DE61-1A7D-E6BC58046F1D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0091340588 0.012286488 0.014443844 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.070360094 0.05780543 0.039546236 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.65837485 0.41254261 0.093058966 ;
createNode ramp -n "TradeJewellerDamascenedSteelScatter";
	rename -uid "EC1C691F-C84A-C2EE-D036-5CA98EFA02F9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34556001 0.34556001 0.34556001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.14753 0.14753 0.14753 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.093000002 0.093000002 0.093000002 ;
createNode aiStandardSurface -n "TradeJewellerDamascenedSteel";
	rename -uid "9CED5E76-C34B-C198-39D4-9691C40911FD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.2 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.33 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.47999998927116394;
	setAttr ".metalness" 0.92500001192092896;
	setAttr ".transmission_depth" 0.33;
	setAttr ".coat" 0.054000001400709152;
	setAttr ".coat_roughness" 0.099699996411800385;
	setAttr ".maker" -type "string" "{\"coat\": 0.054, \"composition\": \"Gold wire let into dark steel\", \"family\": \"Decorative metalwork\", \"finish\": \"Burnished inlay\", \"heightCm\": 5.0, \"key\": \"JewellerDamascenedSteel\", \"metalness\": 0.925, \"method\": \"inlay\", \"name\": \"Damascened steel\", \"palette\": [\"181d20\", \"4b4438\", \"d4ac56\"], \"reliefCm\": 0.008, \"roughMax\": 0.38, \"roughMin\": 0.093, \"source\": \"Damascened steel\", \"specularAnisotropy\": 0.48, \"specularIOR\": 1.51, \"structure\": \"Crossed channels with light wire pressed flush\", \"subsurface\": 0.0, \"thicknessCm\": 0.33, \"tools\": [\"rib7@38\", \"wire8@-38\", \"cord23x3\", \"file97@38\", \"hatch164@-38\"], \"transmission\": 0.0, \"widthCm\": 4.2}";
createNode bump2d -n "TradeJewellerDamascenedSteelStrike";
	rename -uid "65AF7B14-8C4A-6A81-8902-7CA1D124BBA0";
	setAttr ".bd" 0.0080000003799796104;
createNode shadingEngine -n "TradeJewellerDamascenedSteelSG";
	rename -uid "517BBD28-AD4C-0143-D9F4-3383C8C44560";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "123D89C1-A945-FA3E-EA09-85B9D912002D";
createNode polyCube -n "polyCube9";
	rename -uid "4D62FFEE-0E4F-8EE1-094F-32AF1B4EA8F6";
	setAttr ".w" 4.2;
	setAttr ".h" 0.33;
	setAttr ".d" 5;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerDamascenedSteelReading";
	rename -uid "4E718BA5-974F-1D08-5BBF-5C9FAE45D79C";
	setAttr ".i1" -type "float3" 0.62488145 0.19242167 1 ;
createNode ramp -n "TradeJewellerPolishedNickelBody";
	rename -uid "B5CB0EC5-754E-CBCA-25A9-489812584CAC";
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
createNode place2dTexture -n "TradeJewellerPolishedNickelBodyLayout";
	rename -uid "CF291FDC-AB4D-5ECA-B93F-7BB13BA0A848";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 24.000000000000004;
createNode ramp -n "TradeJewellerPolishedNickelProcess";
	rename -uid "A30A00FC-3341-022B-F98B-34BBF9ABABD6";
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
createNode place2dTexture -n "TradeJewellerPolishedNickelProcessLayout";
	rename -uid "65027ACF-4E4B-8B54-1334-B68085B16422";
	setAttr ".re" -type "float2" 3 4 ;
createNode fractal -n "TradeJewellerPolishedNickelInclusion";
	rename -uid "E107DBA8-414D-06A3-6A53-3BAF14433378";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerPolishedNickelInclusionChart";
	rename -uid "1F004F82-344A-DB31-A0B3-C493FF5D1FF4";
	setAttr ".re" -type "float2" 32 28 ;
createNode ramp -n "TradeJewellerPolishedNickelInclusionGauge";
	rename -uid "8128587B-9248-215D-BB54-498573C214FD";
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
createNode ramp -n "TradeJewellerPolishedNickelGrain";
	rename -uid "F3326001-8C44-1416-32FE-809BCC496B0E";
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
createNode place2dTexture -n "TradeJewellerPolishedNickelGrainLayout";
	rename -uid "626A7D1A-BB4B-BFBA-03B0-F289F1FAF718";
	setAttr ".re" -type "float2" 141 1 ;
	setAttr ".r" 29.000000000000004;
createNode fractal -n "TradeJewellerPolishedNickelEdge";
	rename -uid "3ABD0E7F-E942-E417-B440-C98FC0DAEB52";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerPolishedNickelEdgeChart";
	rename -uid "CD06A46D-8646-FEDE-0721-A18C1E584D3F";
	setAttr ".re" -type "float2" 346 346 ;
createNode ramp -n "TradeJewellerPolishedNickelEdgeGauge";
	rename -uid "463AF5FB-9D42-6401-9B51-72AC31330040";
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
createNode ramp -n "TradeJewellerPolishedNickelPolisher";
	rename -uid "EE6812BF-E34B-0A12-9D8E-D1A8660FDDA7";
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
createNode plusMinusAverage -n "TradeJewellerPolishedNickelFacet";
	rename -uid "5F3A5D2D-F744-6D7A-B1EE-9D82EEBF670A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerPolishedNickelFacet0";
	rename -uid "CA37B15F-5949-62CC-E76F-F0BD3174DF0F";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeJewellerPolishedNickelFacet1";
	rename -uid "11FD6852-3349-C3A8-7387-0AB5BEDBFF66";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerPolishedNickelFacet2";
	rename -uid "82F28AFB-7449-08AE-352A-4AB19AE6F18D";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeJewellerPolishedNickelGleam";
	rename -uid "D6CF8CAC-5442-D1FB-81C3-559C4A0A435B";
createNode blendColors -n "TradeJewellerPolishedNickelContact";
	rename -uid "6C6F9AA1-DE4C-0D12-4DFB-65AE68A4BA76";
createNode plusMinusAverage -n "TradeJewellerPolishedNickelBearing";
	rename -uid "CF5AF920-7942-AB8C-82CF-9DB5BA4898E6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerPolishedNickelBearing0";
	rename -uid "52170D6D-8543-01E2-ED34-D79D6F92373B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerPolishedNickelBearing1";
	rename -uid "413AB4AE-1347-BAD1-BD48-3A8BB32A7962";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerPolishedNickelBearing2";
	rename -uid "1F992100-744B-65B0-CD1C-86A96E1F16F8";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerPolishedNickelBearing3";
	rename -uid "DD892A05-E741-CCFD-AE47-819710DFD318";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerPolishedNickelProfile";
	rename -uid "5BC9471D-0449-BC35-544F-0BB178D561E7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerPolishedNickelProfile0";
	rename -uid "E0D1D9BE-2C4E-4634-24C2-82BA2781087D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerPolishedNickelProfile1";
	rename -uid "1F7BE451-EF44-9C6A-BCFB-828CFB8E9B78";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerPolishedNickelProfile2";
	rename -uid "23E694F7-BE44-4925-DCB6-35BF11D06D33";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerPolishedNickelBodyColour";
	rename -uid "1FD2E2B0-4240-61C0-6787-7B9FB654DEED";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerPolishedNickelBodyColour0";
	rename -uid "ADD1D480-874D-FFCD-BDBF-C690B532809E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerPolishedNickelBodyColour1";
	rename -uid "C41901CD-AD4C-968C-EC21-4E8CE66C76CE";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerPolishedNickelBodyColour2";
	rename -uid "F1297867-B449-608F-E770-AE93B7211171";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerPolishedNickelBodyColour3";
	rename -uid "D7CAC53A-FE4D-1A57-7884-E3AED0DFEBAC";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerPolishedNickelPigment";
	rename -uid "5DD6D697-8C4A-5E0D-4164-C78B619C8CC8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.17464741 0.17788842 0.16202937 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.52099556 0.51491767 0.46778381 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.79910272 0.78353781 0.7011019 ;
createNode ramp -n "TradeJewellerPolishedNickelScatter";
	rename -uid "4F9BF9CA-D044-C1CE-9439-FBBF9F71712D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.245 0.245 0.245 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.22424001 0.22424001 0.22424001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.10487 0.10487 0.10487 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.071999997 0.071999997 0.071999997 ;
createNode aiStandardSurface -n "TradeJewellerPolishedNickel";
	rename -uid "C0AB2D9C-874F-32AC-B202-D191E143F360";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.18 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.54000002145767212;
	setAttr ".metalness" 0.98000001907348633;
	setAttr ".transmission_depth" 0.18;
	setAttr ".coat_roughness" 0.070299997925758362;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Nickel deposit on brass\", \"family\": \"Decorative metalwork\", \"finish\": \"Tripoli then fine buffs\", \"heightCm\": 9.0, \"key\": \"JewellerPolishedNickel\", \"metalness\": 0.98, \"method\": \"cut\", \"name\": \"Polished nickel\", \"palette\": [\"747570\", \"bfbeb6\", \"e7e5da\"], \"reliefCm\": 0.0031, \"roughMax\": 0.245, \"roughMin\": 0.072, \"source\": \"Polished nickel\", \"specularAnisotropy\": 0.54, \"specularIOR\": 1.51, \"structure\": \"Shallow levelling pores in deposited metal\", \"subsurface\": 0.0, \"thicknessCm\": 0.18, \"tools\": [\"fly2@24\", \"ring3x4\", \"blow32x28\", \"slot141@29\", \"dust346\"], \"transmission\": 0.0, \"widthCm\": 6.0}";
createNode bump2d -n "TradeJewellerPolishedNickelStrike";
	rename -uid "1B3F7EC2-DD45-09CB-C98A-65B1EB35A792";
	setAttr ".bd" 0.0031000000890344381;
createNode shadingEngine -n "TradeJewellerPolishedNickelSG";
	rename -uid "214CA6E7-2D41-7AEE-CE40-D88CE6CD335F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "B1FBF543-3D49-9A59-D2C0-66AAEC0F57E2";
createNode polyCube -n "polyCube10";
	rename -uid "C38F3632-0545-7B49-191A-DC9283072661";
	setAttr ".w" 6;
	setAttr ".h" 0.18;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerPolishedNickelReading";
	rename -uid "C1C3E6D9-DB46-A75F-BE97-F09DDB03234C";
	setAttr ".i1" -type "float3" 0.49061555 0.17769553 1 ;
createNode ramp -n "TradeJewellerGildedCopperWireBody";
	rename -uid "AF3665BA-8341-D8A6-0D29-2981BDB6B560";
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
createNode place2dTexture -n "TradeJewellerGildedCopperWireBodyLayout";
	rename -uid "0E0033FD-5A4F-E833-2694-DF838A860919";
	setAttr ".re" -type "float2" 11 1 ;
createNode ramp -n "TradeJewellerGildedCopperWireProcess";
	rename -uid "F85DF59F-E54D-CAA2-D335-05A4A3A92771";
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
createNode place2dTexture -n "TradeJewellerGildedCopperWireProcessLayout";
	rename -uid "1D2D0A4C-BC45-F530-6E9E-40BC64A2EDE0";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".r" 67;
createNode fractal -n "TradeJewellerGildedCopperWireInclusion";
	rename -uid "55EA2088-4A45-4EDD-327E-E6A302193137";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerGildedCopperWireInclusionChart";
	rename -uid "78C97179-2747-5D03-D466-16AFCAB8112B";
	setAttr ".re" -type "float2" 18 3 ;
createNode ramp -n "TradeJewellerGildedCopperWireInclusionGauge";
	rename -uid "2219264C-C244-C333-8273-BA8160C989F1";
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
createNode ramp -n "TradeJewellerGildedCopperWireGrain";
	rename -uid "FA45BA2E-2A42-FE1E-70CB-5887FC528B9B";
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
createNode place2dTexture -n "TradeJewellerGildedCopperWireGrainLayout";
	rename -uid "13E46A86-E44E-AA33-F45D-87BD63EDFE41";
	setAttr ".re" -type "float2" 132 1 ;
createNode ramp -n "TradeJewellerGildedCopperWireEdge";
	rename -uid "7EAAA057-5543-DD22-2E5E-9C87392E3A71";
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
createNode place2dTexture -n "TradeJewellerGildedCopperWireEdgeLayout";
	rename -uid "FF22AD1A-5445-3E90-B467-50AD02911919";
	setAttr ".re" -type "float2" 244 1 ;
	setAttr ".r" 65;
createNode plusMinusAverage -n "TradeJewellerGildedCopperWireDraw";
	rename -uid "93D80B08-8A43-7416-3287-B280B7BCBC18";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeJewellerGildedCopperWireDraw0";
	rename -uid "72D4108E-E34B-B17E-FE67-22B5770E21F5";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeJewellerGildedCopperWireDraw1";
	rename -uid "648247C1-1143-5DD0-DB0F-A8BF28B0DE20";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeJewellerGildedCopperWireRoller";
	rename -uid "3CB4C340-F448-4EDD-6753-3DA1A0234A0B";
createNode plusMinusAverage -n "TradeJewellerGildedCopperWireRibbon";
	rename -uid "A50E00A2-9442-673A-E3E5-CB9B9DB7558E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerGildedCopperWireRibbon0";
	rename -uid "73AFB89D-C349-A7A9-0242-BD87512E215F";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeJewellerGildedCopperWireRibbon1";
	rename -uid "46BBB857-D446-C056-663F-D8B2E61194DC";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeJewellerGildedCopperWireRibbon2";
	rename -uid "7EEAFACA-4D48-1B68-80BB-EF98768AB19E";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeJewellerGildedCopperWireContact";
	rename -uid "B7F72E45-1148-3F7A-38E0-ABB3531DBD76";
createNode plusMinusAverage -n "TradeJewellerGildedCopperWireBearing";
	rename -uid "6C17477A-9B44-96BF-175C-BDAE5790ED0D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerGildedCopperWireBearing0";
	rename -uid "F78A7BA9-7E46-B886-DDDC-D683DC07D44F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerGildedCopperWireBearing1";
	rename -uid "0E8013B5-7744-2C96-1B1D-F1873D4B37AA";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerGildedCopperWireBearing2";
	rename -uid "65F15AE6-404D-F2E0-B6E6-5B82FF706031";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerGildedCopperWireBearing3";
	rename -uid "8151F8D9-0447-E97A-A7D5-D79E3E6F5908";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerGildedCopperWireProfile";
	rename -uid "B33743C2-8B4E-60FA-B8F1-FFB1A80F17B6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerGildedCopperWireProfile0";
	rename -uid "690F361C-1B4F-86E8-67CD-6EA0003C13FC";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerGildedCopperWireProfile1";
	rename -uid "B39C7527-7143-6E95-3B08-ABBD2DECAF36";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerGildedCopperWireProfile2";
	rename -uid "13C6421C-044C-3801-197D-13A22EAE5DC3";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerGildedCopperWireBodyColour";
	rename -uid "85D1CEEC-B14B-BEE6-5836-2CB315443B20";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerGildedCopperWireBodyColour0";
	rename -uid "375D9E84-D14F-6CFC-ACDE-839558B7C495";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerGildedCopperWireBodyColour1";
	rename -uid "11627664-1C44-E1D3-F732-D1A9B8309B69";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerGildedCopperWireBodyColour2";
	rename -uid "642971C0-F246-9B20-BA25-C589BF6D799F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerGildedCopperWireBodyColour3";
	rename -uid "C6F219DE-D14C-14B3-AD71-B583264952F1";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerGildedCopperWirePigment";
	rename -uid "97CC7BEB-824D-6BB4-2A16-EA89E1FFEA0F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.24228112 0.05780543 0.013702083 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.67954248 0.3277781 0.039546236 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.92158186 0.61720657 0.14126329 ;
createNode ramp -n "TradeJewellerGildedCopperWireScatter";
	rename -uid "24D3C55E-B64C-E6A3-9367-75A6820EBBAF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.29251999 0.29251999 0.29251999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13451 0.13451 0.13451 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.090999998 0.090999998 0.090999998 ;
createNode aiStandardSurface -n "TradeJewellerGildedCopperWire";
	rename -uid "382D6275-1448-EE87-82F0-F2B6E8E2BED0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.22 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.68000000715255737;
	setAttr ".metalness" 0.98000001907348633;
	setAttr ".transmission_depth" 0.22;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.090300001204013824;
	setAttr ".maker" -type "string" "{\"coat\": 0.02, \"composition\": \"Gilt soft copper\", \"family\": \"Decorative metalwork\", \"finish\": \"Spiral polishing marks\", \"heightCm\": 6.0, \"key\": \"JewellerGildedCopperWire\", \"metalness\": 0.98, \"method\": \"pull\", \"name\": \"Gilded copper wire\", \"palette\": [\"87441f\", \"d79b38\", \"f6ce69\"], \"reliefCm\": 0.092, \"roughMax\": 0.32, \"roughMin\": 0.091, \"source\": \"Gilded copper wire\", \"specularAnisotropy\": 0.68, \"specularIOR\": 1.51, \"structure\": \"Round adjacent wire passes with fine draw lines\", \"subsurface\": 0.0, \"thicknessCm\": 0.22, \"tools\": [\"wire11\", \"fly14@67\", \"cord18x3\", \"rib132\", \"file244@65\"], \"transmission\": 0.0, \"widthCm\": 2.4}";
createNode bump2d -n "TradeJewellerGildedCopperWireStrike";
	rename -uid "8BA519F8-2A4D-FCFD-5243-A9ADD48854AE";
	setAttr ".bd" 0.092000000178813934;
createNode shadingEngine -n "TradeJewellerGildedCopperWireSG";
	rename -uid "7716E00B-364D-7F1E-1548-618B11F9912E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "0461373B-CB41-9632-469A-DAB5253E6672";
createNode polyCube -n "polyCube11";
	rename -uid "FEE0B82C-4348-EC4A-5DA1-2493D7712875";
	setAttr ".w" 2.4;
	setAttr ".h" 0.22;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerGildedCopperWireReading";
	rename -uid "ACFC3DED-2548-03E8-BA66-0B8A85041A24";
	setAttr ".i1" -type "float3" 0.50778365 0.23012966 1 ;
createNode ramp -n "TradeJewellerTinFoilBody";
	rename -uid "32908956-404B-0D2F-0D92-8A8E6452539F";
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
createNode place2dTexture -n "TradeJewellerTinFoilBodyLayout";
	rename -uid "6CA4AB0B-A34A-C5EC-3784-EFB843F5D5DE";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" -9;
	setAttr ".n" -type "float2" 0.07 0.051100001 ;
createNode ramp -n "TradeJewellerTinFoilProcess";
	rename -uid "E9BBF51E-8547-AF1E-1B75-1EA8F0F5A6DC";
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
createNode place2dTexture -n "TradeJewellerTinFoilProcessLayout";
	rename -uid "D189D9B4-4945-CCFE-48A5-2BAC86F5F380";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 51;
	setAttr ".n" -type "float2" 0.090000004 0.065700002 ;
createNode fractal -n "TradeJewellerTinFoilInclusion";
	rename -uid "D94933BE-BE44-8BDA-CE22-5F99E3023E36";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerTinFoilInclusionChart";
	rename -uid "D283F963-1945-7D77-312D-29837F825D8E";
	setAttr ".re" -type "float2" 24 17 ;
createNode ramp -n "TradeJewellerTinFoilInclusionGauge";
	rename -uid "D270B709-4C4F-FB60-C469-FEB19AA63507";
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
createNode ramp -n "TradeJewellerTinFoilGrain";
	rename -uid "2D6EAA1E-7D44-3426-72F1-F0929CE94185";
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
createNode place2dTexture -n "TradeJewellerTinFoilGrainLayout";
	rename -uid "A6FABFA9-B14D-854C-9AD2-49B3A1B46D9F";
	setAttr ".re" -type "float2" 107 1 ;
	setAttr ".r" 29.000000000000004;
	setAttr ".n" -type "float2" 0.014 0.01022 ;
createNode fractal -n "TradeJewellerTinFoilEdge";
	rename -uid "E50E1FBB-5D41-0D96-F00C-9B92DFC021A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerTinFoilEdgeChart";
	rename -uid "FB0602AC-894E-8DDA-0C86-9BBA4DCC8F79";
	setAttr ".re" -type "float2" 195 235 ;
createNode ramp -n "TradeJewellerTinFoilEdgeGauge";
	rename -uid "A23E7749-E241-49C2-6B27-689416070E86";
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
createNode ramp -n "TradeJewellerTinFoilContour";
	rename -uid "E6934974-1E44-DA1B-C390-3A9AE5957D87";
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
createNode blendColors -n "TradeJewellerTinFoilPlies";
	rename -uid "07B75DE2-B145-BF5C-A229-DE81F29C7FEB";
createNode plusMinusAverage -n "TradeJewellerTinFoilStack";
	rename -uid "9FCF1CD1-0E46-5253-B49B-BDA972BA44CC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerTinFoilStack0";
	rename -uid "53E54478-ED4A-1310-AF93-2AAEC2E4DA03";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeJewellerTinFoilStack1";
	rename -uid "B877F84D-A342-D7F2-D40A-69B3599E6018";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeJewellerTinFoilStack2";
	rename -uid "8AEFE7CC-5546-AEEE-CC65-B9BD47A97DF1";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeJewellerTinFoilContact";
	rename -uid "5D76CAA6-1D48-794A-2CDE-0E86AF5A558B";
createNode plusMinusAverage -n "TradeJewellerTinFoilBearing";
	rename -uid "2C80B298-5E4B-9824-91D8-8E910CB1404A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerTinFoilBearing0";
	rename -uid "F9D1992B-F440-C7B4-E2CB-9EBCE902B0D5";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerTinFoilBearing1";
	rename -uid "F847EACE-1E4B-6251-73F8-86A646007593";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerTinFoilBearing2";
	rename -uid "87505DAA-8B4D-EA00-8547-4B89D1A66274";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerTinFoilBearing3";
	rename -uid "92523632-4A4A-FC79-317D-18AF69907AA5";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerTinFoilProfile";
	rename -uid "25F7D2DB-BB4A-2E99-D26F-EF9117774A4B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerTinFoilProfile0";
	rename -uid "1D281E95-0844-7F2A-64F3-B4ABAC630B7F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerTinFoilProfile1";
	rename -uid "9ED6E1F6-EA4D-8565-44D4-1D87CBC8304B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerTinFoilProfile2";
	rename -uid "7FB21326-D240-113B-4F53-3686C9934248";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerTinFoilBodyColour";
	rename -uid "F579BA04-DF43-CCCB-E3D8-749222A6EE6E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerTinFoilBodyColour0";
	rename -uid "5126EC7A-B749-BA22-0595-DBA6A783070A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerTinFoilBodyColour1";
	rename -uid "24FFCDA5-A04C-77AE-1A8B-E7BFEBEF23E3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerTinFoilBodyColour2";
	rename -uid "16E0E9ED-9449-4815-EE75-AD80EB26F2CF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerTinFoilBodyColour3";
	rename -uid "3E741111-8744-AA47-9D93-FC8262227057";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerTinFoilPigment";
	rename -uid "39B72DA1-7C48-47D1-C816-EE800DED8D4B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13843161 0.13013647 0.13563333 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.42869049 0.43415365 0.44520119 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.72305512 0.73791039 0.69387174 ;
createNode ramp -n "TradeJewellerTinFoilScatter";
	rename -uid "B8908420-6645-78E7-9226-979EF786B822";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.49511999 0.49511999 0.49511999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.23706 0.23706 0.23706 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.16599999 0.16599999 0.16599999 ;
createNode aiStandardSurface -n "TradeJewellerTinFoil";
	rename -uid "F417D8E5-FB4A-F983-000D-E4A6090C46D8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.004 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.20999999344348907;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 0.004;
	setAttr ".coat_roughness" 0.15860000252723694;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Beaten tin\", \"family\": \"Decorative metalwork\", \"finish\": \"Soft dull silver\", \"heightCm\": 7.0, \"key\": \"JewellerTinFoil\", \"metalness\": 0.94, \"method\": \"lamina\", \"name\": \"Tin foil\", \"palette\": [\"686567\", \"afb0b2\", \"dddfd9\"], \"reliefCm\": 0.027, \"roughMax\": 0.54, \"roughMin\": 0.166, \"source\": \"Tin foil\", \"specularAnisotropy\": 0.21, \"specularIOR\": 1.52, \"structure\": \"Fold memory across crumpled facets\", \"subsurface\": 0.0, \"thicknessCm\": 0.004, \"tools\": [\"fold7@-9~.07\", \"lap4@51~.09\", \"scale24x17\", \"fold107@29~.014\", \"fleck195x235\"], \"transmission\": 0.0, \"widthCm\": 8.0}";
createNode bump2d -n "TradeJewellerTinFoilStrike";
	rename -uid "0A45107E-3D43-4F02-D04E-718296DC1551";
	setAttr ".bd" 0.027000000700354576;
createNode shadingEngine -n "TradeJewellerTinFoilSG";
	rename -uid "712492EB-5A4F-644C-4930-0593FE0EE975";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "2A7C2287-0447-AAFD-770D-1E8555DD1AA3";
createNode polyCube -n "polyCube12";
	rename -uid "434F6155-E049-3E29-7325-719B763F233D";
	setAttr ".w" 8;
	setAttr ".h" 0.004;
	setAttr ".d" 7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerTinFoilReading";
	rename -uid "3297925E-7F4E-FCEC-888C-E0B0ADD0E253";
	setAttr ".i1" -type "float3" 0.79624701 0.22565354 1 ;
createNode ramp -n "TradeJewellerSilverLeafBody";
	rename -uid "70E0C7E2-5F43-3782-4895-C0BAD390F05C";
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
createNode place2dTexture -n "TradeJewellerSilverLeafBodyLayout";
	rename -uid "9D32E7C7-7D48-7EEE-1F1C-399CF82913E8";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0040000002 0.0029200001 ;
createNode ramp -n "TradeJewellerSilverLeafProcess";
	rename -uid "DABC053D-BB45-988B-907E-3A8B41695C35";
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
createNode place2dTexture -n "TradeJewellerSilverLeafProcessLayout";
	rename -uid "D41374A0-7F4E-00A4-A1F9-EBABF326E2C3";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" -33;
	setAttr ".n" -type "float2" 0.071000002 0.051830001 ;
createNode fractal -n "TradeJewellerSilverLeafInclusion";
	rename -uid "F951037A-624D-36C2-0E67-AE862977B450";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerSilverLeafInclusionChart";
	rename -uid "3317CE7F-6341-187B-B8AE-FCB96FA88B58";
	setAttr ".re" -type "float2" 28 3 ;
createNode ramp -n "TradeJewellerSilverLeafInclusionGauge";
	rename -uid "207C4307-1844-CBBA-2D92-6A8257AF5071";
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
createNode ramp -n "TradeJewellerSilverLeafGrain";
	rename -uid "F0F7C268-C043-7F20-D515-D7AA4E6FD8E3";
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
createNode place2dTexture -n "TradeJewellerSilverLeafGrainLayout";
	rename -uid "272A6F9D-8740-CBA1-031F-95AF8B980F3B";
	setAttr ".re" -type "float2" 129 1 ;
	setAttr ".r" -21;
createNode fractal -n "TradeJewellerSilverLeafEdge";
	rename -uid "AE537024-1847-AA19-28D8-4A835328BB4F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerSilverLeafEdgeChart";
	rename -uid "3C15FF2F-394F-15A7-CE84-2BA03817091F";
	setAttr ".re" -type "float2" 263 126 ;
createNode ramp -n "TradeJewellerSilverLeafEdgeGauge";
	rename -uid "1A60E625-BC40-0063-87CD-A994F01A5147";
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
createNode ramp -n "TradeJewellerSilverLeafCover";
	rename -uid "E5EF277C-2044-4D3C-5459-AC8666D0F11B";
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
createNode plusMinusAverage -n "TradeJewellerSilverLeafRaisedCoat";
	rename -uid "BEB4A371-2544-33E0-86A5-8A9430C14FF8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSilverLeafRaisedCoat0";
	rename -uid "AC006844-4043-D41B-02DB-96A607A65D8E";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeJewellerSilverLeafRaisedCoat1";
	rename -uid "DA4BA820-7744-C60E-37AD-C4A719F22CB2";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeJewellerSilverLeafRaisedCoat2";
	rename -uid "57471293-CD4F-F090-E5B0-FEA3F48F9981";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerSilverLeafRaisedCoat3";
	rename -uid "5264E6E8-1F40-5564-B57F-6281F1D56C5E";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeJewellerSilverLeafGround";
	rename -uid "991CB387-E744-76A1-E7CD-08B26B707695";
createNode blendColors -n "TradeJewellerSilverLeafContact";
	rename -uid "F1ED85D0-764E-5B15-EFDD-599324B62DE5";
createNode plusMinusAverage -n "TradeJewellerSilverLeafBearing";
	rename -uid "72052E5B-A443-F725-36DF-0D86108B0D4B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSilverLeafBearing0";
	rename -uid "8A8304E7-034D-93F8-7580-5DA71EA1ABA8";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerSilverLeafBearing1";
	rename -uid "A5423DE3-4A49-08BC-B075-91A1B88AB21F";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerSilverLeafBearing2";
	rename -uid "53540BBE-6C4B-E345-BC5A-27B7D8F9AB92";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerSilverLeafBearing3";
	rename -uid "EAACB396-CE4D-7443-469B-36AF34798422";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerSilverLeafProfile";
	rename -uid "A248DF38-1641-256D-E7BA-4D94AD323EE3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerSilverLeafProfile0";
	rename -uid "B535A2A2-6B4A-2130-9905-8CABBB5A0F70";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerSilverLeafProfile1";
	rename -uid "0CF8C4B5-134A-1EC4-FC89-8FAACE044BC5";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerSilverLeafProfile2";
	rename -uid "62896271-A84F-1D54-6930-6B992E63FC37";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerSilverLeafBodyColour";
	rename -uid "F6C58073-DB4B-1192-53E0-7DBA68498009";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerSilverLeafBodyColour0";
	rename -uid "460215E8-4742-EBAB-345A-3689D2D2814A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerSilverLeafBodyColour1";
	rename -uid "B79C35F0-C041-4F79-8341-03B582030723";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerSilverLeafBodyColour2";
	rename -uid "6AFF2002-DA45-5E5E-955D-AD9E02BB856D";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerSilverLeafBodyColour3";
	rename -uid "5AC8006C-564B-7297-CB3A-0490CC058925";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerSilverLeafPigment";
	rename -uid "2E5BD748-754D-311E-4F20-1A8EAB69E0D5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.23839757 0.2158605 0.2158605 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55834037 0.56471151 0.52711511 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.88792312 0.90466118 0.84687322 ;
createNode ramp -n "TradeJewellerSilverLeafScatter";
	rename -uid "0E40DD3F-EA47-C2CC-7C49-C385E934B007";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.33399999 0.33399999 0.33399999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.30508 0.30508 0.30508 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13879 0.13879 0.13879 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.093000002 0.093000002 0.093000002 ;
createNode aiStandardSurface -n "TradeJewellerSilverLeaf";
	rename -uid "8E1F1586-5749-DBCA-78A9-6D8E72C99289";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.91 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.31000000238418579;
	setAttr ".metalness" 0.9100000262260437;
	setAttr ".transmission_depth" 0.91;
	setAttr ".coat" 0.37000000476837158;
	setAttr ".coat_roughness" 0.093259997665882111;
	setAttr ".maker" -type "string" "{\"coat\": 0.37, \"composition\": \"Fine silver leaf on prepared wood\", \"family\": \"Decorative metalwork\", \"finish\": \"Burnish under clear seal\", \"heightCm\": 14.0, \"key\": \"JewellerSilverLeaf\", \"metalness\": 0.91, \"method\": \"layer\", \"name\": \"Silver leaf\", \"palette\": [\"868080\", \"c5c6c0\", \"f2f4ed\"], \"reliefCm\": 0.012, \"roughMax\": 0.334, \"roughMin\": 0.093, \"source\": \"Silver leaf\", \"specularAnisotropy\": 0.31, \"specularIOR\": 1.51, \"structure\": \"Sheets over fine grain with fine raised joins\", \"subsurface\": 0.0, \"thicknessCm\": 0.91, \"tools\": [\"lap2@90~.004\", \"fold6@-33~.071\", \"cord28x3\", \"file129@-21\", \"pore263x126\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradeJewellerSilverLeafStrike";
	rename -uid "A48F7EF9-E348-DF9F-71E9-07A64BD1FDF6";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeJewellerSilverLeafSG";
	rename -uid "50CB403A-BC49-00AC-95A1-16A9E3CBF9D5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "1FE6280B-4B4B-12D4-0854-938481B4BC53";
createNode polyCube -n "polyCube13";
	rename -uid "D3E95F90-514F-F742-6DED-2D8BD62F0FD4";
	setAttr ".w" 14;
	setAttr ".h" 0.91;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerSilverLeafReading";
	rename -uid "ACA234B2-824B-D534-3348-9E97844C2FAE";
	setAttr ".i1" -type "float3" 0.56773973 0.20721948 1 ;
createNode ramp -n "TradeJewellerEnamelledIronBody";
	rename -uid "118C1C7F-0944-FCCF-CA79-DFA7B3C53218";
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
createNode place2dTexture -n "TradeJewellerEnamelledIronBodyLayout";
	rename -uid "C008DFB8-8045-ADC0-4CD2-DD9E975B9623";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeJewellerEnamelledIronProcess";
	rename -uid "96EADD88-654B-F4AE-6B58-BB910E23C473";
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
createNode place2dTexture -n "TradeJewellerEnamelledIronProcessLayout";
	rename -uid "6AD5CFC7-754D-D7B9-FE32-EAAA75903D9A";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeJewellerEnamelledIronInclusion";
	rename -uid "11947FE6-E441-55AC-1A1F-9995D457E8D6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerEnamelledIronInclusionChart";
	rename -uid "789E70E5-B944-1CF7-8E54-16AA4743020D";
	setAttr ".re" -type "float2" 22 17 ;
createNode ramp -n "TradeJewellerEnamelledIronInclusionGauge";
	rename -uid "14F86638-134A-3813-3378-BDA4F4258D15";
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
createNode fractal -n "TradeJewellerEnamelledIronGrain";
	rename -uid "E5DAF530-E74F-0B3E-0F69-BF89916CD0C1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerEnamelledIronGrainChart";
	rename -uid "9B41C85C-F24F-A5BF-7392-48BD8E94D5AC";
	setAttr ".re" -type "float2" 154 154 ;
createNode ramp -n "TradeJewellerEnamelledIronGrainGauge";
	rename -uid "466CFCF8-BC49-34C3-4A36-87B7B8CA77ED";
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
createNode fractal -n "TradeJewellerEnamelledIronEdge";
	rename -uid "46E8EDAB-F747-C533-3A19-718A514FFD37";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerEnamelledIronEdgeChart";
	rename -uid "123B85B5-9D44-654F-AF46-7384B08E5D7B";
	setAttr ".re" -type "float2" 252 252 ;
createNode ramp -n "TradeJewellerEnamelledIronEdgeGauge";
	rename -uid "8EC514DA-5747-7763-7D95-5F834004F311";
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
createNode ramp -n "TradeJewellerEnamelledIronFrit";
	rename -uid "626D278B-DF46-F4BC-4CA8-59BA9B2D1521";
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
createNode plusMinusAverage -n "TradeJewellerEnamelledIronPool";
	rename -uid "A04668FC-AB44-0561-DF71-7D96B4198069";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEnamelledIronPool0";
	rename -uid "00EBA78A-724A-B377-6175-8C8C58A759A9";
	setAttr ".i2" 0.25;
createNode multDL -n "TradeJewellerEnamelledIronPool1";
	rename -uid "683E3251-3548-B412-4659-D0BD4A094EA1";
	setAttr ".i2" 0.51;
createNode multDL -n "TradeJewellerEnamelledIronPool2";
	rename -uid "6A63A33A-1D44-A813-6B59-8B94E161B0CD";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradeJewellerEnamelledIronVitrify";
	rename -uid "E65C26DC-C54D-E1F4-0A2E-20BE7A89936C";
createNode blendColors -n "TradeJewellerEnamelledIronContact";
	rename -uid "F4249818-F241-D46E-F255-BBBAD0944118";
createNode plusMinusAverage -n "TradeJewellerEnamelledIronBearing";
	rename -uid "B709945B-094C-3718-B149-FC9972B9D337";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEnamelledIronBearing0";
	rename -uid "FAB35291-3A45-1204-A8C6-1A84605B0784";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerEnamelledIronBearing1";
	rename -uid "01427488-D14E-8341-855C-15A28B653035";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerEnamelledIronBearing2";
	rename -uid "0FC57DC6-9141-D5CD-9C67-58AAFFFCCD94";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerEnamelledIronBearing3";
	rename -uid "3AEF9336-184D-0487-5FE3-0BA8863A03DD";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerEnamelledIronProfile";
	rename -uid "F6BCAFAC-E04B-4F06-DA6F-86AB2918F343";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEnamelledIronProfile0";
	rename -uid "C466C9E3-DF46-03B8-F83E-56B0C6DC9741";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerEnamelledIronProfile1";
	rename -uid "8F5CC96B-F946-85AE-5E12-A794F5D723E6";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerEnamelledIronProfile2";
	rename -uid "BFC820AB-FA49-A911-42F6-7BBB816C5BF4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerEnamelledIronBodyColour";
	rename -uid "74582F6B-9B45-F758-4343-8CBE329C2638";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEnamelledIronBodyColour0";
	rename -uid "84896D1B-3F4C-E10F-EC2C-B9BA83B61636";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerEnamelledIronBodyColour1";
	rename -uid "312D9ED9-D745-D7EC-C47D-119A1E6A9F76";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerEnamelledIronBodyColour2";
	rename -uid "23E9740F-144B-DCA6-5FC9-9F82216B06C9";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerEnamelledIronBodyColour3";
	rename -uid "EF255927-7F47-CEAF-335E-7EB4B42D31B0";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerEnamelledIronPigment";
	rename -uid "662C98B1-0B40-8EE5-F1B4-59A53D419755";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.014443844 0.033104766 0.066625938 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.040915199 0.11697067 0.22322796 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.18782078 0.30946892 0.3277781 ;
createNode ramp -n "TradeJewellerEnamelledIronScatter";
	rename -uid "41275E9A-2846-74B0-EBD2-789C268F98B9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31299999 0.31299999 0.31299999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.28683999 0.28683999 0.28683999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13642 0.13642 0.13642 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
createNode aiStandardSurface -n "TradeJewellerEnamelledIron";
	rename -uid "7CED535F-7B49-84A9-D0D4-2CACA59F30BE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.14 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.534000039100647;
	setAttr ".specular_anisotropy" 0.029999999329447746;
	setAttr ".transmission_depth" 0.14;
	setAttr ".coat" 0.70999997854232788;
	setAttr ".coat_roughness" 0.09132000058889389;
	setAttr ".maker" -type "string" "{\"coat\": 0.71, \"composition\": \"Vitreous enamel over pressed iron\", \"family\": \"Decorative metalwork\", \"finish\": \"Gloss with pin prick voids\", \"heightCm\": 13.0, \"key\": \"JewellerEnamelledIron\", \"metalness\": 0.0, \"method\": \"fire\", \"name\": \"Enamelled iron\", \"palette\": [\"203349\", \"396082\", \"78979b\"], \"reliefCm\": 0.061, \"roughMax\": 0.313, \"roughMin\": 0.095, \"source\": \"Enamelled iron\", \"specularAnisotropy\": 0.03, \"specularIOR\": 1.534, \"structure\": \"Fired skin pooling on rolled rim\", \"subsurface\": 0.0, \"thicknessCm\": 0.14, \"tools\": [\"wire2\", \"roll7@90\", \"blow22x17\", \"pore154\", \"frost252\"], \"transmission\": 0.0, \"widthCm\": 10.0}";
createNode bump2d -n "TradeJewellerEnamelledIronStrike";
	rename -uid "4C86DF92-0342-977D-8F6F-E888783A771D";
	setAttr ".bd" 0.061000000685453415;
createNode shadingEngine -n "TradeJewellerEnamelledIronSG";
	rename -uid "865EDBB5-1A43-F464-BEE4-2CA268414AEE";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "90C49551-2F4C-A52E-23C5-96BF52DF054A";
createNode polyCube -n "polyCube14";
	rename -uid "1B0A81EC-9441-81C2-5D04-BD91A5D03234";
	setAttr ".w" 10;
	setAttr ".h" 0.14;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerEnamelledIronReading";
	rename -uid "545D6130-B542-2687-257D-878B7DE5C555";
	setAttr ".i1" -type "float3" 0.34643075 0.25409105 1 ;
createNode ramp -n "TradeJewellerJewellersEnamelBody";
	rename -uid "66DBC94B-AC42-15F9-DDA4-00BC87D230F8";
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
createNode place2dTexture -n "TradeJewellerJewellersEnamelBodyLayout";
	rename -uid "B913F40C-7544-3FB2-7CB3-8DB651F98E0F";
	setAttr ".re" -type "float2" 3 5 ;
createNode ramp -n "TradeJewellerJewellersEnamelProcess";
	rename -uid "F2DA85B8-0A4A-7299-BCFF-1990992B360B";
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
createNode place2dTexture -n "TradeJewellerJewellersEnamelProcessLayout";
	rename -uid "72D83815-B14D-A193-5138-D8A0833F5DC8";
	setAttr ".re" -type "float2" 16 1 ;
	setAttr ".r" -49;
createNode fractal -n "TradeJewellerJewellersEnamelInclusion";
	rename -uid "6F1C59D0-0344-D6C3-FACF-689FFA64F83D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerJewellersEnamelInclusionChart";
	rename -uid "33340120-5C4F-9708-6047-9384EEA4C091";
	setAttr ".re" -type "float2" 13 22 ;
createNode ramp -n "TradeJewellerJewellersEnamelInclusionGauge";
	rename -uid "CDEFC8F1-AE47-ACA0-112C-10AAFB1CB01B";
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
createNode ramp -n "TradeJewellerJewellersEnamelGrain";
	rename -uid "A96DCD9D-3A4D-CF13-972F-289668560BCC";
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
createNode place2dTexture -n "TradeJewellerJewellersEnamelGrainLayout";
	rename -uid "31C7ED39-5D40-EE37-CA69-99B133465175";
	setAttr ".re" -type "float2" 94 1 ;
	setAttr ".r" 41;
createNode fractal -n "TradeJewellerJewellersEnamelEdge";
	rename -uid "EC7BDF7F-0241-CD95-3583-92B12E7F9F0B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerJewellersEnamelEdgeChart";
	rename -uid "4F592271-254E-9EA9-6824-C59D567C0AE3";
	setAttr ".re" -type "float2" 197 197 ;
createNode ramp -n "TradeJewellerJewellersEnamelEdgeGauge";
	rename -uid "D33B1B7F-BE47-2D86-3C9C-64B1CDBD3198";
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
createNode ramp -n "TradeJewellerJewellersEnamelFrit";
	rename -uid "ACAB5AF3-AC4D-AB01-C9D9-BCB6816308BA";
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
createNode plusMinusAverage -n "TradeJewellerJewellersEnamelPool";
	rename -uid "3A1CA424-9945-A7AB-7818-D0BC6F25CF9E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerJewellersEnamelPool0";
	rename -uid "66A6B8BA-8B47-1D03-140F-FA8CFE6849DB";
	setAttr ".i2" 0.25;
createNode multDL -n "TradeJewellerJewellersEnamelPool1";
	rename -uid "0DDA5CA1-7D42-5AFF-6F47-2092FFC022C3";
	setAttr ".i2" 0.51;
createNode multDL -n "TradeJewellerJewellersEnamelPool2";
	rename -uid "55D2F48B-8949-E7B2-9651-6D883F027A89";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradeJewellerJewellersEnamelVitrify";
	rename -uid "556D2236-6A4B-8DD4-8E59-3CB962F334D0";
createNode blendColors -n "TradeJewellerJewellersEnamelContact";
	rename -uid "08635B26-E446-257D-56D3-78AE8B23D1FF";
createNode plusMinusAverage -n "TradeJewellerJewellersEnamelBearing";
	rename -uid "BE159AC2-1C44-78B9-9E4F-53B03C6FDAAA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerJewellersEnamelBearing0";
	rename -uid "71274E99-3A46-C65D-05F1-689D8DC65BE9";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerJewellersEnamelBearing1";
	rename -uid "DEC421E1-E34A-1F3B-2162-199B23D8CFCC";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerJewellersEnamelBearing2";
	rename -uid "CF8814ED-F449-B407-4480-C48CC18387A5";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerJewellersEnamelBearing3";
	rename -uid "86D32162-9643-514A-F0E3-8396B271BA60";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerJewellersEnamelProfile";
	rename -uid "61557875-D446-8662-90C0-76B70919D3E7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerJewellersEnamelProfile0";
	rename -uid "3702281F-9844-B645-4AAA-E1939D6EFCFD";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerJewellersEnamelProfile1";
	rename -uid "735CF937-9740-01D7-8D12-25943E028C87";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerJewellersEnamelProfile2";
	rename -uid "379EE3FF-9345-2D3E-6D4C-578B9B73082B";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerJewellersEnamelBodyColour";
	rename -uid "B296AAA8-0748-C6E3-7719-04B6C0F8B3AC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerJewellersEnamelBodyColour0";
	rename -uid "1D83F2A9-C34F-1802-6A8F-47BD3BDEC3EE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerJewellersEnamelBodyColour1";
	rename -uid "FB1E961C-4540-D85D-8669-FAAF07B0F22D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerJewellersEnamelBodyColour2";
	rename -uid "8F612B6F-F847-F521-AE00-06BBEB96E4F8";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerJewellersEnamelBodyColour3";
	rename -uid "DCD91CB4-9646-53B3-F90E-838511FB1272";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerJewellersEnamelPigment";
	rename -uid "73177F2F-3B4D-7303-C70E-B6B87353B558";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0036765074 0.015208514 0.042311411 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.0085681258 0.076185383 0.14412847 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.070360094 0.37626213 0.50288647 ;
createNode ramp -n "TradeJewellerJewellersEnamelScatter";
	rename -uid "9E740779-1342-0715-23D0-5B8141D48C2F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.22732 0.22732 0.22732 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.09691 0.09691 0.09691 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.061000001 0.061000001 0.061000001 ;
createNode aiStandardSurface -n "TradeJewellerJewellersEnamel";
	rename -uid "8C15EC41-1448-7688-8752-48BB73502D09";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.32 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5460000038146973;
	setAttr ".specular_anisotropy" 0.090000003576278687;
	setAttr ".metalness" 0.10999999940395355;
	setAttr ".transmission" 0.25999999046325684;
	setAttr ".transmission_depth" 0.32;
	setAttr ".subsurface" 0.064999997615814209;
	setAttr ".subsurface_scale" 0.0704;
	setAttr ".coat" 0.73000001907348633;
	setAttr ".coat_roughness" 0.06549999862909317;
	setAttr ".maker" -type "string" "{\"coat\": 0.73, \"composition\": \"Translucent blue frit over silver\", \"family\": \"Decorative metalwork\", \"finish\": \"Polished vitreous cap\", \"heightCm\": 3.8, \"key\": \"JewellerJewellersEnamel\", \"metalness\": 0.11, \"method\": \"fire\", \"name\": \"Jewellers\\u2019 enamel\", \"palette\": [\"0c213a\", \"174e6a\", \"4ba5bc\"], \"reliefCm\": 0.051, \"roughMax\": 0.25, \"roughMin\": 0.061, \"source\": \"Jewellers\\u2019 enamel\", \"specularAnisotropy\": 0.09, \"specularIOR\": 1.546, \"structure\": \"Engine turned underlay beneath fired enamel\", \"subsurface\": 0.065, \"thicknessCm\": 0.32, \"tools\": [\"eye3x5\", \"hatch16@-49\", \"blow13x22\", \"rib94@41\", \"crazing197\"], \"transmission\": 0.26, \"widthCm\": 3.1}";
createNode bump2d -n "TradeJewellerJewellersEnamelStrike";
	rename -uid "1F78DBC6-184C-1292-A64C-BE8C1558A04B";
	setAttr ".bd" 0.050999999046325684;
createNode shadingEngine -n "TradeJewellerJewellersEnamelSG";
	rename -uid "D84324A6-3942-D2A2-D553-0081A880A407";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "7A96C3ED-8443-B0A5-5FBA-B79A39C88F7C";
createNode polyCube -n "polyCube15";
	rename -uid "A245AAC0-1F49-4AFC-9605-839736BB3B82";
	setAttr ".w" 3.1;
	setAttr ".h" 0.32;
	setAttr ".d" 3.8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerJewellersEnamelReading";
	rename -uid "E3188CB3-D840-AA64-6FD6-EDA13632EAEF";
	setAttr ".i1" -type "float3" 0.63188809 0.14035922 1 ;
createNode fractal -n "TradeJewellerBlackedIronBody";
	rename -uid "C5270B83-F44A-8423-4E76-BBA741699DC0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerBlackedIronBodyChart";
	rename -uid "584FB60E-9A4B-EB28-5D59-53B200E9B1AC";
	setAttr ".re" -type "float2" 7 2 ;
createNode ramp -n "TradeJewellerBlackedIronBodyGauge";
	rename -uid "9918D427-8C46-480B-E296-9AB53B6C2F49";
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
createNode fractal -n "TradeJewellerBlackedIronProcess";
	rename -uid "0F18B352-C949-9E85-9E51-00B1376D418C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerBlackedIronProcessChart";
	rename -uid "AC651562-4945-4897-D81A-7DB2D01D14B5";
	setAttr ".re" -type "float2" 12 8 ;
createNode ramp -n "TradeJewellerBlackedIronProcessGauge";
	rename -uid "9D3FE5A7-CC4E-940D-A54D-4899EB25EC6E";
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
createNode fractal -n "TradeJewellerBlackedIronInclusion";
	rename -uid "BF9BF586-A140-0A77-4106-8B9E38B313C3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerBlackedIronInclusionChart";
	rename -uid "8EB1664A-A847-0826-0706-249283697F91";
	setAttr ".re" -type "float2" 19 25 ;
createNode ramp -n "TradeJewellerBlackedIronInclusionGauge";
	rename -uid "EA892114-F147-7281-D356-EBB271B1DFC8";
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
createNode ramp -n "TradeJewellerBlackedIronGrain";
	rename -uid "12BC531F-CA43-5098-F137-488A3745C6EC";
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
createNode place2dTexture -n "TradeJewellerBlackedIronGrainLayout";
	rename -uid "46A5F5B4-174A-0162-9E13-E5AAA8D90DD6";
	setAttr ".re" -type "float2" 103 1 ;
	setAttr ".r" -6.0000000000000009;
	setAttr ".n" -type "float2" 0.026000001 0.01898 ;
createNode fractal -n "TradeJewellerBlackedIronEdge";
	rename -uid "858AB98D-484A-D39B-6971-CFB0EA4A2F3C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerBlackedIronEdgeChart";
	rename -uid "D4A63382-F94E-0C58-F7D9-20BD72816636";
	setAttr ".re" -type "float2" 296 296 ;
createNode ramp -n "TradeJewellerBlackedIronEdgeGauge";
	rename -uid "8A17A9C6-A34F-383F-52D3-869D9BC6D14C";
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
createNode ramp -n "TradeJewellerBlackedIronCover";
	rename -uid "E52B9F93-8049-FC79-FEC9-B1B10D869428";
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
createNode plusMinusAverage -n "TradeJewellerBlackedIronRaisedCoat";
	rename -uid "E4FE0747-C746-EA41-01EC-40A8609F7709";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBlackedIronRaisedCoat0";
	rename -uid "810A6B8B-5149-995B-E627-99AC03996B34";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeJewellerBlackedIronRaisedCoat1";
	rename -uid "78AB1089-C542-B378-DBDF-10B646DAC09F";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeJewellerBlackedIronRaisedCoat2";
	rename -uid "BBA27FC5-F642-6940-7796-C6B9C7D0C678";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerBlackedIronRaisedCoat3";
	rename -uid "5FE11D9D-2A46-36D5-CA95-EE9E4FA60980";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeJewellerBlackedIronGround";
	rename -uid "AE52E256-C648-5987-9583-1CAC74FB6A5D";
createNode blendColors -n "TradeJewellerBlackedIronContact";
	rename -uid "06FF3BA7-3C4B-64B7-03EC-819734B1109A";
createNode plusMinusAverage -n "TradeJewellerBlackedIronBearing";
	rename -uid "80B775AD-BB43-9181-5234-C882CD62C43F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBlackedIronBearing0";
	rename -uid "3C2192FD-CA46-D923-D74B-568357ABDB55";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerBlackedIronBearing1";
	rename -uid "76530830-EE4D-025F-3C97-FCBA23DEDB19";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerBlackedIronBearing2";
	rename -uid "C950B793-F349-074A-DA8F-A18851A9A85D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerBlackedIronBearing3";
	rename -uid "A1AE781C-8442-EF3A-49E8-2384260B7274";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerBlackedIronProfile";
	rename -uid "D3320CB0-C646-DAEE-879F-2BBEA08F35D6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerBlackedIronProfile0";
	rename -uid "9F358BC2-8249-6F57-4D17-23A87D88863D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerBlackedIronProfile1";
	rename -uid "0B52C264-2146-563D-C1F6-02930A8A3496";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerBlackedIronProfile2";
	rename -uid "749AC6D7-ED47-DB5F-C086-C8B4F447F64E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerBlackedIronBodyColour";
	rename -uid "E8697180-FD45-8A04-36C9-EDA8FE622BBB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBlackedIronBodyColour0";
	rename -uid "4252F0BA-1F47-6354-2959-C09B28865078";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerBlackedIronBodyColour1";
	rename -uid "E3CE68BE-344B-E685-762A-3E8957E06BC8";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerBlackedIronBodyColour2";
	rename -uid "00AC3D3F-3743-763B-AC30-50AFB8BFA64B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerBlackedIronBodyColour3";
	rename -uid "307ABBA7-5E4E-4094-4C4D-8781D4430433";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerBlackedIronPigment";
	rename -uid "9E9AA8FC-1F4B-B4BE-15DA-60A8E67951CF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0043914421 0.0047769533 0.0056053917 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.022173885 0.023153367 0.024157632 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.090841711 0.093058966 0.090841711 ;
createNode ramp -n "TradeJewellerBlackedIronScatter";
	rename -uid "1248202C-774F-C741-8AD7-C8ADBD14D776";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.49632001 0.49632001 0.49632001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.24516 0.24516 0.24516 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.176 0.176 0.176 ;
createNode aiStandardSurface -n "TradeJewellerBlackedIron";
	rename -uid "23845FCC-F642-15F3-0D1A-50A11E0B84AD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.76 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6699999570846558;
	setAttr ".specular_anisotropy" 0.31999999284744263;
	setAttr ".metalness" 0.56000000238418579;
	setAttr ".transmission_depth" 0.76;
	setAttr ".coat" 0.37000000476837158;
	setAttr ".coat_roughness" 0.16359999775886536;
	setAttr ".maker" -type "string" "{\"coat\": 0.37, \"composition\": \"Darkened iron with wax finish\", \"family\": \"Decorative metalwork\", \"finish\": \"Oil rubbed on ridges\", \"heightCm\": 15.0, \"key\": \"JewellerBlackedIron\", \"metalness\": 0.56, \"method\": \"layer\", \"name\": \"Blacked iron\", \"palette\": [\"0e0f11\", \"292a2b\", \"555655\"], \"reliefCm\": 0.025, \"roughMax\": 0.54, \"roughMin\": 0.176, \"source\": \"Blacked iron\", \"specularAnisotropy\": 0.32, \"specularIOR\": 1.67, \"structure\": \"Tool cuts below an oxide skin\", \"subsurface\": 0.0, \"thicknessCm\": 0.76, \"tools\": [\"cord7x2\", \"rind12x8\", \"scale19x25\", \"comb103@-6~.026\", \"pore296\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradeJewellerBlackedIronStrike";
	rename -uid "33513D9D-4B4F-BF1B-7EC9-8D99DD6AB1D9";
	setAttr ".bd" 0.02500000037252903;
createNode shadingEngine -n "TradeJewellerBlackedIronSG";
	rename -uid "E1F5F82F-D64B-AB80-3E8F-ED91161F21FA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "92DA2852-2A4C-A60C-CC36-7CA10495069B";
createNode polyCube -n "polyCube16";
	rename -uid "B33F5FCC-BE4B-69AC-CBE8-238A7467F7DE";
	setAttr ".w" 13;
	setAttr ".h" 0.76;
	setAttr ".d" 15;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerBlackedIronReading";
	rename -uid "7A21C2A6-A147-29D6-C772-FB8B6C49D16D";
	setAttr ".i1" -type "float3" 0.58463711 0.32668427 1 ;
createNode ramp -n "TradeJewellerChampleveBroochBody";
	rename -uid "2EBEF1A7-7C41-4990-3026-329C795CC750";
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
createNode place2dTexture -n "TradeJewellerChampleveBroochBodyLayout";
	rename -uid "6287C8F9-CB4F-2A88-7465-1E9DF0C502D2";
	setAttr ".re" -type "float2" 4 6 ;
createNode ramp -n "TradeJewellerChampleveBroochProcess";
	rename -uid "5B66FEC6-224D-8DC0-23C5-FEAC6F89733A";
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
createNode place2dTexture -n "TradeJewellerChampleveBroochProcessLayout";
	rename -uid "D5409A50-E845-5849-BCD8-B49F794693BD";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".r" 43;
createNode fractal -n "TradeJewellerChampleveBroochInclusion";
	rename -uid "2382D9A7-AC41-AD47-979B-FDBC749ABCF5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerChampleveBroochInclusionChart";
	rename -uid "49F361C5-2F44-37E8-5C36-598C793D6CCD";
	setAttr ".re" -type "float2" 18 14 ;
createNode ramp -n "TradeJewellerChampleveBroochInclusionGauge";
	rename -uid "AA5E563B-BA4A-5B38-F4B6-04BEDD2058A2";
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
createNode fractal -n "TradeJewellerChampleveBroochGrain";
	rename -uid "0DDAF817-8F40-DD98-FD0A-C8BED627494B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerChampleveBroochGrainChart";
	rename -uid "73FF9D78-7D42-7CAD-F214-41AC9EA7CC75";
	setAttr ".re" -type "float2" 97 97 ;
createNode ramp -n "TradeJewellerChampleveBroochGrainGauge";
	rename -uid "EC55933B-2D4D-63A2-4993-6598E141A6B9";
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
createNode ramp -n "TradeJewellerChampleveBroochEdge";
	rename -uid "902423DF-6444-F078-6DA2-5597FF15023C";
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
createNode place2dTexture -n "TradeJewellerChampleveBroochEdgeLayout";
	rename -uid "7468EA06-0E48-3D28-C734-6CA6A548C255";
	setAttr ".re" -type "float2" 221 1 ;
	setAttr ".r" 45;
createNode ramp -n "TradeJewellerChampleveBroochKeyway";
	rename -uid "EFA71D81-E24E-54DF-E1EF-38BD40EBA1D7";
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
createNode plusMinusAverage -n "TradeJewellerChampleveBroochDam";
	rename -uid "61B1873F-E046-6408-072A-579D74174C84";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerChampleveBroochDam0";
	rename -uid "05A15312-0D4E-9C8B-96D2-8FA192F6DC16";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeJewellerChampleveBroochDam1";
	rename -uid "14FA593A-6A48-938A-37C6-CCA8F55570F7";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerChampleveBroochDam2";
	rename -uid "14BB7CBE-F647-04E1-0192-4CBB4915D1D8";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeJewellerChampleveBroochSet";
	rename -uid "D4031BE3-D84E-7184-8C91-6B8133329BB5";
createNode blendColors -n "TradeJewellerChampleveBroochContact";
	rename -uid "06334758-3848-993D-B0B6-A4B22452DAE8";
createNode plusMinusAverage -n "TradeJewellerChampleveBroochBearing";
	rename -uid "965AA96F-5948-ADF0-16F2-169FBC90D14C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerChampleveBroochBearing0";
	rename -uid "B54D3EB5-2D48-D382-B1F7-CFAF1EB3CC9B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerChampleveBroochBearing1";
	rename -uid "8FC276A9-F941-9CCE-23FF-1C9B5FFA5EE7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerChampleveBroochBearing2";
	rename -uid "D8C19018-8745-DC60-5C2B-D29F74727202";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerChampleveBroochBearing3";
	rename -uid "84913A05-B540-0952-95F1-938AB94B2251";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerChampleveBroochProfile";
	rename -uid "B7FA8989-4143-7720-60A2-3394EDFAF4D6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerChampleveBroochProfile0";
	rename -uid "49DDFC22-C447-B95E-4E0A-35AC548FE925";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerChampleveBroochProfile1";
	rename -uid "DEC44D14-8343-63BF-2734-CB888566777B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerChampleveBroochProfile2";
	rename -uid "A1812C9A-C043-46F7-974C-51B73FDA83A0";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerChampleveBroochBodyColour";
	rename -uid "47A81DB3-6047-786B-A8CB-A18D2336FFB4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerChampleveBroochBodyColour0";
	rename -uid "ADB4D748-6B4F-5BA1-BE4E-1E8AA7AF4034";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerChampleveBroochBodyColour1";
	rename -uid "D0F9DB62-EB42-86E8-60F7-8E82EAEA320B";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerChampleveBroochBodyColour2";
	rename -uid "9E1CE94F-F444-0F50-2816-559F64DB7400";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerChampleveBroochBodyColour3";
	rename -uid "9D1621A0-DC48-6F39-BC4C-AFB27A0DFB10";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerChampleveBroochPigment";
	rename -uid "6E7CFB11-0C44-FB6C-D825-6B94A684C7BD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0085681258 0.046665087 0.048171826 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.019382361 0.23455058 0.24228112 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.59061885 0.31398872 0.070360094 ;
createNode ramp -n "TradeJewellerChampleveBroochScatter";
	rename -uid "F2803A1E-0F4D-DA9E-80D0-42A9379287A7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.31400001 0.31400001 0.31400001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.28952 0.28952 0.28952 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.14876001 0.14876001 0.14876001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.11 0.11 0.11 ;
createNode aiStandardSurface -n "TradeJewellerChampleveBrooch";
	rename -uid "DF96B102-A348-72CE-2462-4AAFDDB85E83";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.3 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.64 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5499999523162842;
	setAttr ".specular_anisotropy" 0.10999999940395355;
	setAttr ".metalness" 0.23999999463558197;
	setAttr ".transmission" 0.075000002980232239;
	setAttr ".transmission_depth" 0.64;
	setAttr ".subsurface" 0.14000000059604645;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.4699999988079071;
	setAttr ".coat_roughness" 0.098959997296333313;
	setAttr ".maker" -type "string" "{\"coat\": 0.47, \"composition\": \"Opaque turquoise glass in bronze reserves\", \"family\": \"Decorative metalwork\", \"finish\": \"Stoned flush and gloss fired\", \"heightCm\": 5.0, \"key\": \"JewellerChampleveBrooch\", \"metalness\": 0.24, \"method\": \"inlay\", \"name\": \"Champlev\\u00e9 brooch\", \"palette\": [\"173d3e\", \"268587\", \"ca984b\"], \"reliefCm\": 0.074, \"roughMax\": 0.314, \"roughMin\": 0.11, \"source\": \"\", \"specularAnisotropy\": 0.11, \"specularIOR\": 1.55, \"structure\": \"Cut recesses divided by flat metal lands\", \"subsurface\": 0.14, \"thicknessCm\": 0.64, \"tools\": [\"ring4x6\", \"step5@43\", \"blow18x14\", \"crazing97\", \"file221@45\"], \"transmission\": 0.075, \"widthCm\": 4.3}";
createNode bump2d -n "TradeJewellerChampleveBroochStrike";
	rename -uid "A8883697-B54C-C395-D55C-94B4906FAA54";
	setAttr ".bd" 0.074000000953674316;
createNode shadingEngine -n "TradeJewellerChampleveBroochSG";
	rename -uid "20378DE7-6347-92DE-311F-0FBA1F6C1378";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "815F6807-1140-842E-CB3C-F390243B7853";
createNode polyCube -n "polyCube17";
	rename -uid "31FF9978-0B4E-62D6-6D41-278499B8997D";
	setAttr ".w" 4.3;
	setAttr ".h" 0.64;
	setAttr ".d" 5;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerChampleveBroochReading";
	rename -uid "C90DA342-9848-CC09-E422-55A16CB4A3FE";
	setAttr ".i1" -type "float3" 0.55119562 0.19891432 1 ;
createNode ramp -n "TradeJewellerCloisonnePanelBody";
	rename -uid "2DB6ACDF-DF44-E25E-611D-2B8B5BD3D0E4";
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
createNode place2dTexture -n "TradeJewellerCloisonnePanelBodyLayout";
	rename -uid "0B8A989F-A94C-1B71-DE69-21B865328ED6";
	setAttr ".re" -type "float2" 4 6 ;
createNode ramp -n "TradeJewellerCloisonnePanelProcess";
	rename -uid "2FEC75E6-3948-DB13-7039-2DBA61FEF997";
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
createNode place2dTexture -n "TradeJewellerCloisonnePanelProcessLayout";
	rename -uid "61EAC764-1D4E-4ACC-868E-0DBDB6D65859";
	setAttr ".re" -type "float2" 8 12 ;
createNode fractal -n "TradeJewellerCloisonnePanelInclusion";
	rename -uid "76A9B611-D34E-E833-C3A6-B6A737B44D98";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerCloisonnePanelInclusionChart";
	rename -uid "274A57B8-5349-D697-E0E8-AD8B6E39FCE4";
	setAttr ".re" -type "float2" 16 28 ;
createNode ramp -n "TradeJewellerCloisonnePanelInclusionGauge";
	rename -uid "C402B6F1-C448-8016-C6C4-32BE1F830F78";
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
createNode fractal -n "TradeJewellerCloisonnePanelGrain";
	rename -uid "38076F40-B546-7BAA-36E8-8F8AFF0BD403";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerCloisonnePanelGrainChart";
	rename -uid "E67BF899-B943-52BB-2FB3-5B96A4596CFF";
	setAttr ".re" -type "float2" 84 129 ;
createNode ramp -n "TradeJewellerCloisonnePanelGrainGauge";
	rename -uid "2728F1B4-6548-3C9A-AF7E-38A99D9C9636";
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
createNode ramp -n "TradeJewellerCloisonnePanelEdge";
	rename -uid "F2225540-9847-7CD7-AF87-DC884A8FD7D5";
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
createNode place2dTexture -n "TradeJewellerCloisonnePanelEdgeLayout";
	rename -uid "1B47B392-8F4E-51B1-6EE3-11B2A4432FF2";
	setAttr ".re" -type "float2" 232 1 ;
	setAttr ".r" 37;
createNode ramp -n "TradeJewellerCloisonnePanelKeyway";
	rename -uid "2407AF98-274F-C6DF-BC2F-649FB8D02CA6";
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
createNode plusMinusAverage -n "TradeJewellerCloisonnePanelDam";
	rename -uid "3F64CF0E-B34A-B644-30CD-45B484BF9B67";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerCloisonnePanelDam0";
	rename -uid "E2572169-744A-A541-E426-9482194994FE";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeJewellerCloisonnePanelDam1";
	rename -uid "A59E7532-764E-211C-34CF-2FA2964C36E9";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerCloisonnePanelDam2";
	rename -uid "6C259977-144A-DE5C-E39D-CD9AD17F08FB";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeJewellerCloisonnePanelSet";
	rename -uid "07D34333-1645-46D3-3D32-259BA82633F2";
createNode blendColors -n "TradeJewellerCloisonnePanelContact";
	rename -uid "4AD779F1-5A43-B8DB-B83B-B09C42524AD8";
createNode plusMinusAverage -n "TradeJewellerCloisonnePanelBearing";
	rename -uid "547DD97C-4343-8836-D296-F59F072B554F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerCloisonnePanelBearing0";
	rename -uid "46354778-6C46-27DD-CAAC-49B06C13034D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerCloisonnePanelBearing1";
	rename -uid "478BC62B-2845-7DE2-A42F-7CAAB80692D7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerCloisonnePanelBearing2";
	rename -uid "B9FCA9F9-A14A-A77E-887F-07B365FF156C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerCloisonnePanelBearing3";
	rename -uid "7B1C2219-F147-5254-1191-5BB7A15D65B9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerCloisonnePanelProfile";
	rename -uid "6213F384-DD44-65AD-4458-D593562F8E40";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerCloisonnePanelProfile0";
	rename -uid "9F490277-6B4B-646C-1A66-51B23A9E5B9A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerCloisonnePanelProfile1";
	rename -uid "D96FF830-314C-6C3B-ABDC-2EA615A0DCB3";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerCloisonnePanelProfile2";
	rename -uid "1D963A9A-C343-4956-5057-0991AA1BBD41";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerCloisonnePanelBodyColour";
	rename -uid "E3A5F084-B24E-84F4-8BEB-A29187DF3463";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerCloisonnePanelBodyColour0";
	rename -uid "274C785F-274F-C50D-138B-75B67A365E46";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerCloisonnePanelBodyColour1";
	rename -uid "A3BECCC9-9049-7508-CC41-769ACFAF5EA5";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerCloisonnePanelBodyColour2";
	rename -uid "D087C4A8-2A48-84B1-01CC-2B96E2E1CE68";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerCloisonnePanelBodyColour3";
	rename -uid "5526A193-4845-358A-A254-D797A109CEEE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerCloisonnePanelPigment";
	rename -uid "687ED81C-D24E-7B2B-8E16-10AE62FED5C3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.010960094 0.022173885 0.061246052 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.020288562 0.099898726 0.19461784 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.43965718 0.3277781 0.078187421 ;
createNode ramp -n "TradeJewellerCloisonnePanelScatter";
	rename -uid "ABEBEC04-624E-27AD-E052-749968716D1E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34599999 0.34599999 0.34599999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.31420001 0.31420001 0.31420001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13135 0.13135 0.13135 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.081 0.081 0.081 ;
createNode aiStandardSurface -n "TradeJewellerCloisonnePanel";
	rename -uid "FBFF3FC3-D148-CC6D-2CB3-3182208070A0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.44 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5379999876022339;
	setAttr ".specular_anisotropy" 0.15999999642372131;
	setAttr ".metalness" 0.17000000178813934;
	setAttr ".transmission" 0.11599999666213989;
	setAttr ".transmission_depth" 0.44;
	setAttr ".subsurface" 0.10000000149011612;
	setAttr ".subsurface_scale" 0.0968;
	setAttr ".coat" 0.61000001430511475;
	setAttr ".coat_roughness" 0.088940002024173737;
	setAttr ".maker" -type "string" "{\"coat\": 0.61, \"composition\": \"Coloured vitreous flux between standing wire cells\", \"family\": \"Decorative metalwork\", \"finish\": \"Ground enamel and raised wires\", \"heightCm\": 6.0, \"key\": \"JewellerCloisonnePanel\", \"metalness\": 0.17, \"method\": \"inlay\", \"name\": \"Cloisonn\\u00e9 panel\", \"palette\": [\"1b2946\", \"27597a\", \"b19b4f\"], \"reliefCm\": 0.062, \"roughMax\": 0.346, \"roughMin\": 0.081, \"source\": \"\", \"specularAnisotropy\": 0.16, \"specularIOR\": 1.538, \"structure\": \"Looped partitions under fused infill\", \"subsurface\": 0.1, \"thicknessCm\": 0.44, \"tools\": [\"eye4x6\", \"ring8x12\", \"rind16x28\", \"pore84x129\", \"rib232@37\"], \"transmission\": 0.116, \"widthCm\": 5.0}";
createNode bump2d -n "TradeJewellerCloisonnePanelStrike";
	rename -uid "D0A6CE14-E244-19AA-61A9-EF888D7C24B6";
	setAttr ".bd" 0.061999998986721039;
createNode shadingEngine -n "TradeJewellerCloisonnePanelSG";
	rename -uid "6C1A57D8-4843-0C1C-3F63-1BAD4E042649";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "E3FAC905-FB40-58B7-4FA7-6B8AC60ACA8F";
createNode polyCube -n "polyCube18";
	rename -uid "4D1D0949-3C41-C617-161F-B2AF9E87259A";
	setAttr ".w" 5;
	setAttr ".h" 0.44;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerCloisonnePanelReading";
	rename -uid "31C40CCC-AF4B-8CC8-5ACA-27B9E7415357";
	setAttr ".i1" -type "float3" 0.49095148 0.25909588 1 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketBody";
	rename -uid "F4D5DF2A-DB41-D988-0447-FD873EB322BE";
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
createNode place2dTexture -n "TradeJewellerEngineTurnedLocketBodyLayout";
	rename -uid "11B73DE9-7F41-C7F4-2226-7A8F4E72B8D0";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketProcess";
	rename -uid "DF4984B8-644A-1D13-B42A-AB9A185C7855";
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
createNode place2dTexture -n "TradeJewellerEngineTurnedLocketProcessLayout";
	rename -uid "A3650DAC-F449-ECFF-79C3-709CF80A923F";
	setAttr ".re" -type "float2" 8 8 ;
	setAttr ".n" -type "float2" 0.011 0.0080300001 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketInclusion";
	rename -uid "95EBDCEE-8442-F46D-425A-9BBC0374A9C0";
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
createNode place2dTexture -n "TradeJewellerEngineTurnedLocketInclusionLayout";
	rename -uid "5F7E2A78-B74D-6436-760F-069AD194D697";
	setAttr ".re" -type "float2" 19 1 ;
	setAttr ".r" 28;
	setAttr ".n" -type "float2" 0.029999999 0.0219 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketGrain";
	rename -uid "480DC054-BC43-D200-2ECD-9A883C9E9F4D";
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
createNode place2dTexture -n "TradeJewellerEngineTurnedLocketGrainLayout";
	rename -uid "ABDDA5A1-2846-9A18-3BD1-C78D7AF08572";
	setAttr ".re" -type "float2" 86 91 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketEdge";
	rename -uid "75D5E874-A247-5548-EFD2-599B9E64E539";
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
createNode place2dTexture -n "TradeJewellerEngineTurnedLocketEdgeLayout";
	rename -uid "9F87C153-6D4A-F82B-3B12-16BB5C81BCC3";
	setAttr ".re" -type "float2" 196 1 ;
	setAttr ".r" 65;
createNode blendColors -n "TradeJewellerEngineTurnedLocketCords";
	rename -uid "5D989F7D-8B48-2B27-74E7-2587843DAD21";
createNode plusMinusAverage -n "TradeJewellerEngineTurnedLocketSweep";
	rename -uid "99275209-4546-5FAC-4649-5089FB936748";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEngineTurnedLocketSweep0";
	rename -uid "8E9C5CB0-9147-5E9A-B7B4-C7803C59EF01";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeJewellerEngineTurnedLocketSweep1";
	rename -uid "730F1743-BF4B-A30D-99D6-479DEEDF3D7A";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeJewellerEngineTurnedLocketSweep2";
	rename -uid "5260AE81-DE4C-BD5A-403E-CE89E4954FCE";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeJewellerEngineTurnedLocketGather";
	rename -uid "672010B9-EC47-5ED8-EABC-77A790357DB6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEngineTurnedLocketGather0";
	rename -uid "F6679DA4-8249-AC9D-7206-17BEC97CD758";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeJewellerEngineTurnedLocketGather1";
	rename -uid "61772BB1-E549-5632-7158-249DA70FEE36";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeJewellerEngineTurnedLocketGather2";
	rename -uid "E4F3E315-6644-A3C1-CB57-3790A9E0690D";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeJewellerEngineTurnedLocketContact";
	rename -uid "9DD9C4B9-A84C-8807-9214-248EA66042C0";
createNode plusMinusAverage -n "TradeJewellerEngineTurnedLocketBearing";
	rename -uid "D2ACD81A-7D4E-798C-E399-66A2FC9E92E6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEngineTurnedLocketBearing0";
	rename -uid "43DA2D2D-2141-91BC-EB16-69B8C20C7836";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerEngineTurnedLocketBearing1";
	rename -uid "AE59970E-CA44-5F22-D561-01A6925510C4";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerEngineTurnedLocketBearing2";
	rename -uid "D47BB3E9-0042-5ACB-0B69-C4864E6380BE";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerEngineTurnedLocketBearing3";
	rename -uid "0C45E863-A144-87CE-23CB-6597720AC4ED";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerEngineTurnedLocketProfile";
	rename -uid "7F0F4599-4F4B-CC12-9649-53A28615A098";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerEngineTurnedLocketProfile0";
	rename -uid "23827049-8449-2EC7-1D94-54831727C16E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerEngineTurnedLocketProfile1";
	rename -uid "A632D3BD-9E4E-AF86-8355-FC8933D4FA9D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerEngineTurnedLocketProfile2";
	rename -uid "5B4ABD28-5747-4A18-B513-E8BE779A9B17";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerEngineTurnedLocketBodyColour";
	rename -uid "CD606905-1946-ED48-C458-7F91BD10BC9F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerEngineTurnedLocketBodyColour0";
	rename -uid "E7A5E5C6-3D4B-0B4A-06D6-43BE86CEA35F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerEngineTurnedLocketBodyColour1";
	rename -uid "B1357569-314F-BAA2-93A1-F9B35EFE1A6B";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerEngineTurnedLocketBodyColour2";
	rename -uid "594B9709-604E-CEDF-EEEC-0E99B739FE07";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerEngineTurnedLocketBodyColour3";
	rename -uid "B60553CD-AC4C-354A-2F63-DBAFD745A832";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerEngineTurnedLocketPigment";
	rename -uid "581581B2-1A40-7C1A-4CA6-68A6ACD0C0EF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.33245152 0.11193243 0.020288562 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.60382736 0.27889428 0.048171826 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.89626938 0.62396038 0.18782078 ;
createNode ramp -n "TradeJewellerEngineTurnedLocketScatter";
	rename -uid "69DACA1F-4440-E797-30AD-E5BF030E810D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.29844001 0.29844001 0.29844001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.11697 0.11697 0.11697 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.067000002 0.067000002 0.067000002 ;
createNode aiStandardSurface -n "TradeJewellerEngineTurnedLocket";
	rename -uid "31376859-3B4E-C887-EDCA-819A8E797A22";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.133 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.72000002861022949;
	setAttr ".metalness" 0.99000000953674316;
	setAttr ".transmission_depth" 0.133;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.079700000584125519;
	setAttr ".maker" -type "string" "{\"coat\": 0.02, \"composition\": \"Rose engine cut gold alloy\", \"family\": \"Decorative metalwork\", \"finish\": \"Polished arc shoulders\", \"heightCm\": 3.9, \"key\": \"JewellerEngineTurnedLocket\", \"metalness\": 0.99, \"method\": \"spin\", \"name\": \"Engine turned locket\", \"palette\": [\"9c5e27\", \"cc903e\", \"f3cf78\"], \"reliefCm\": 0.022, \"roughMax\": 0.33, \"roughMin\": 0.067, \"source\": \"\", \"specularAnisotropy\": 0.72, \"specularIOR\": 1.52, \"structure\": \"Offset spiral cuts and scallops\", \"subsurface\": 0.0, \"thicknessCm\": 0.133, \"tools\": [\"eye2x2\", \"ring8x8~.011\", \"rib19@28~.03\", \"ring86x91\", \"slot196@65\"], \"transmission\": 0.0, \"widthCm\": 3.9}";
createNode bump2d -n "TradeJewellerEngineTurnedLocketStrike";
	rename -uid "D9A95F4C-994D-821A-19D1-1486E795F05A";
	setAttr ".bd" 0.02199999988079071;
createNode shadingEngine -n "TradeJewellerEngineTurnedLocketSG";
	rename -uid "C87C2531-1448-82AF-363F-9586DA294115";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "D1B125E7-7947-F709-F504-CF9BBD18DC0A";
createNode polyCube -n "polyCube19";
	rename -uid "B1532706-2346-F438-FFC9-F693E200CA05";
	setAttr ".w" 3.9;
	setAttr ".h" 0.133;
	setAttr ".d" 3.9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerEngineTurnedLocketReading";
	rename -uid "2023D845-1C4B-AA75-DB61-69A1719039BD";
	setAttr ".i1" -type "float3" 0.47246289 0.21314815 1 ;
createNode ramp -n "TradeJewellerNielloInlayBody";
	rename -uid "15B46DD2-984A-39C5-1F6B-8B89BB083C05";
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
createNode place2dTexture -n "TradeJewellerNielloInlayBodyLayout";
	rename -uid "6A99110F-A242-1F0F-30C7-4387941DA72D";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 46;
createNode ramp -n "TradeJewellerNielloInlayProcess";
	rename -uid "64B81B42-3E4E-6F43-939C-76A0F5DBE7E0";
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
createNode place2dTexture -n "TradeJewellerNielloInlayProcessLayout";
	rename -uid "EEDF8B84-0C47-9437-8279-BEA0E143C31C";
	setAttr ".re" -type "float2" 3 5 ;
createNode fractal -n "TradeJewellerNielloInlayInclusion";
	rename -uid "760D4B55-1945-EFA5-1B36-D1A84E7E304D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerNielloInlayInclusionChart";
	rename -uid "63720E88-0740-0400-72AB-72AEE518430E";
	setAttr ".re" -type "float2" 9 16 ;
createNode ramp -n "TradeJewellerNielloInlayInclusionGauge";
	rename -uid "3327577E-BA45-3335-4D16-B1BBCA49D1D7";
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
createNode ramp -n "TradeJewellerNielloInlayGrain";
	rename -uid "CFA3DB5D-8047-06D9-F938-8CBD3FA2DA97";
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
createNode place2dTexture -n "TradeJewellerNielloInlayGrainLayout";
	rename -uid "817B852E-A14B-5ED1-AED6-9486C0C1A149";
	setAttr ".re" -type "float2" 118 1 ;
	setAttr ".r" 42;
createNode fractal -n "TradeJewellerNielloInlayEdge";
	rename -uid "D3D5961B-8641-BB8F-F9B1-A796640554E7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerNielloInlayEdgeChart";
	rename -uid "6A5C7904-DF42-29EE-9D1A-5E9C31E33644";
	setAttr ".re" -type "float2" 262 262 ;
createNode ramp -n "TradeJewellerNielloInlayEdgeGauge";
	rename -uid "7A83973F-134F-16A2-E351-12938734993C";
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
createNode ramp -n "TradeJewellerNielloInlayKeyway";
	rename -uid "57812695-3E43-5252-8D1C-909C24FD44C5";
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
createNode plusMinusAverage -n "TradeJewellerNielloInlayDam";
	rename -uid "78BD2D3F-E44D-5BA0-BA8B-E5B6F231E4DB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerNielloInlayDam0";
	rename -uid "0DC4E568-D241-7336-01F3-A0B867EBC410";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeJewellerNielloInlayDam1";
	rename -uid "7C38C2E3-F54A-8093-32A0-5AACCCAC4E7C";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeJewellerNielloInlayDam2";
	rename -uid "0DAAA7EA-0E41-F3C7-63E9-EAAEE90FE783";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeJewellerNielloInlaySet";
	rename -uid "9025DE68-E34F-28B7-4860-538DDB6C3655";
createNode blendColors -n "TradeJewellerNielloInlayContact";
	rename -uid "53D32D8E-EF46-474A-A8AC-7A803E754574";
createNode plusMinusAverage -n "TradeJewellerNielloInlayBearing";
	rename -uid "FE55BD61-2B44-3AB5-AADC-19A870CEB06B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerNielloInlayBearing0";
	rename -uid "73501998-714D-2138-2450-28902A9822D2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerNielloInlayBearing1";
	rename -uid "F0501B50-2E42-46D5-3222-A987C34E5A69";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerNielloInlayBearing2";
	rename -uid "C1A13CAC-8448-9B90-A1B1-4C976E862D02";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerNielloInlayBearing3";
	rename -uid "806D8267-AE48-C7F3-4F50-4FA5F8FC5842";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerNielloInlayProfile";
	rename -uid "378F9843-B84D-81A9-8976-2B92E90BDEDC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerNielloInlayProfile0";
	rename -uid "C497F357-E349-4495-8F1E-BB912A53EDA9";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerNielloInlayProfile1";
	rename -uid "4CCD1F1A-784A-0C37-7608-DEB6E6D86C6E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerNielloInlayProfile2";
	rename -uid "676DAF66-9842-03C8-3F43-F49CB67277DA";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerNielloInlayBodyColour";
	rename -uid "757F5BF1-224A-5C9D-CB86-04B040AAF11E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerNielloInlayBodyColour0";
	rename -uid "EC366B86-AF44-84EC-DF24-6CAA4F3AF87E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerNielloInlayBodyColour1";
	rename -uid "D433A303-6147-360A-8F03-488E93A8D0AC";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerNielloInlayBodyColour2";
	rename -uid "62061582-DA4A-1DD3-DA7A-B7AD3C95B9C6";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerNielloInlayBodyColour3";
	rename -uid "ECD40788-FE41-3703-4605-4AB88DC67B72";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerNielloInlayPigment";
	rename -uid "4E6B7E25-B542-2D7E-16B1-9DB1F8F346F5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0091340588 0.0097212177 0.012983033 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.18116425 0.18447499 0.17464741 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.63759685 0.63075715 0.58407843 ;
createNode ramp -n "TradeJewellerNielloInlayScatter";
	rename -uid "79DFA9E2-A24A-97BF-2767-C08B7E96E79E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.44356 0.44356 0.44356 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17653 0.17653 0.17653 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.103 0.103 0.103 ;
createNode aiStandardSurface -n "TradeJewellerNielloInlay";
	rename -uid "82CCC122-6948-9A6C-5DE3-8F9983929253";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.31 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.23999999463558197;
	setAttr ".metalness" 0.74000000953674316;
	setAttr ".transmission_depth" 0.31;
	setAttr ".coat" 0.070000000298023224;
	setAttr ".coat_roughness" 0.1200999990105629;
	setAttr ".maker" -type "string" "{\"coat\": 0.07, \"composition\": \"Dark fused sulphides in engraved silver\", \"family\": \"Decorative metalwork\", \"finish\": \"Satin infill with bright borders\", \"heightCm\": 6.0, \"key\": \"JewellerNielloInlay\", \"metalness\": 0.74, \"method\": \"inlay\", \"name\": \"Niello inlay\", \"palette\": [\"18191e\", \"767774\", \"d1d0c9\"], \"reliefCm\": 0.022, \"roughMax\": 0.49, \"roughMin\": 0.103, \"source\": \"\", \"specularAnisotropy\": 0.24, \"specularIOR\": 1.54, \"structure\": \"Recesses below a flat burnished field\", \"subsurface\": 0.0, \"thicknessCm\": 0.31, \"tools\": [\"hatch4@46\", \"eye3x5\", \"vein9x16\", \"file118@42\", \"dust262\"], \"transmission\": 0.0, \"widthCm\": 4.6}";
createNode bump2d -n "TradeJewellerNielloInlayStrike";
	rename -uid "0D10AE65-0C42-4B3F-264D-EFA47424B0ED";
	setAttr ".bd" 0.02199999988079071;
createNode shadingEngine -n "TradeJewellerNielloInlaySG";
	rename -uid "A2F4253F-364B-A590-38ED-63A3BB3C545F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "9716B0F6-AF4F-A1DE-27EF-9B9026579152";
createNode polyCube -n "polyCube20";
	rename -uid "F113C368-C948-C58B-B656-0F8E6A9E6C11";
	setAttr ".w" 4.6;
	setAttr ".h" 0.31;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerNielloInlayReading";
	rename -uid "9E895D39-0C4E-C8C9-8231-45A51FF307EA";
	setAttr ".i1" -type "float3" 0.5887301 0.27819687 1 ;
createNode ramp -n "TradeJewellerRepousseBorderBody";
	rename -uid "F39B51E8-4441-6B62-DC02-2FBE941004D1";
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
createNode place2dTexture -n "TradeJewellerRepousseBorderBodyLayout";
	rename -uid "BAED16E8-E34C-68CF-D093-788489027D41";
	setAttr ".re" -type "float2" 6 3 ;
createNode ramp -n "TradeJewellerRepousseBorderProcess";
	rename -uid "201AAC64-B94B-A74F-503F-28A27FBFE374";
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
createNode place2dTexture -n "TradeJewellerRepousseBorderProcessLayout";
	rename -uid "E3A1DF8C-EE4C-B51E-F272-D79580E7AC14";
	setAttr ".re" -type "float2" 6 3 ;
createNode ramp -n "TradeJewellerRepousseBorderInclusion";
	rename -uid "AFE4E4B1-FA41-9166-F8C6-EA8A4A2520F9";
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
createNode place2dTexture -n "TradeJewellerRepousseBorderInclusionLayout";
	rename -uid "6F8DD518-1E42-B7F1-0C57-C194A778F964";
	setAttr ".re" -type "float2" 33 16 ;
	setAttr ".n" -type "float2" 0.039999999 0.029200001 ;
createNode ramp -n "TradeJewellerRepousseBorderGrain";
	rename -uid "33472B8A-7C44-F1DB-D806-81BE000BA1AA";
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
createNode place2dTexture -n "TradeJewellerRepousseBorderGrainLayout";
	rename -uid "993E8CB4-2F4D-4FE1-8097-60ADDAC16A05";
	setAttr ".re" -type "float2" 132 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeJewellerRepousseBorderEdge";
	rename -uid "804A16EA-1B41-BF0B-944D-0888C1A00DFE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeJewellerRepousseBorderEdgeChart";
	rename -uid "7537D84F-3A4F-FCAF-B078-DDA09C0A75D6";
	setAttr ".re" -type "float2" 212 212 ;
createNode ramp -n "TradeJewellerRepousseBorderEdgeGauge";
	rename -uid "18F44824-734F-8C5E-73DE-8A89A98213E5";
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
createNode ramp -n "TradeJewellerRepousseBorderPress";
	rename -uid "EB6F9F82-0D4A-40A1-2D68-CBBD4B8D14F9";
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
createNode plusMinusAverage -n "TradeJewellerRepousseBorderImpression";
	rename -uid "8AC95D04-8845-E525-A324-FA9E8195D4AF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerRepousseBorderImpression0";
	rename -uid "289460CC-A14F-9B17-F4CD-F2A31078C997";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeJewellerRepousseBorderImpression1";
	rename -uid "6D4B414F-BD40-3998-CAD3-7CAD79CF2C41";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeJewellerRepousseBorderImpression2";
	rename -uid "8CEA7A91-5048-4419-0744-F6A14DEBB1B0";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeJewellerRepousseBorderVent";
	rename -uid "A84584E2-7B4C-9E00-F746-679704633E45";
createNode blendColors -n "TradeJewellerRepousseBorderContact";
	rename -uid "6BD52E32-7141-0418-8DE1-1C93BD284F21";
createNode plusMinusAverage -n "TradeJewellerRepousseBorderBearing";
	rename -uid "B122514F-484B-D4C2-FE94-B89691043B03";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerRepousseBorderBearing0";
	rename -uid "9AF6BA6A-744A-E6EB-A40B-1AA73A1C789A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerRepousseBorderBearing1";
	rename -uid "5364668A-FB42-4FE3-9C98-14B269C44095";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerRepousseBorderBearing2";
	rename -uid "3A0A7252-C646-1977-DA42-FF939F2E05DB";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerRepousseBorderBearing3";
	rename -uid "604BB4B0-EE42-5F97-F50D-3987A033EF50";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerRepousseBorderProfile";
	rename -uid "54252B3A-BB46-8FC0-6B2B-A1990C55DDE4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerRepousseBorderProfile0";
	rename -uid "5C4FF87E-DB47-D924-F008-D89E8E818926";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerRepousseBorderProfile1";
	rename -uid "1FBDE685-8C41-3A54-98E6-8886B16B0262";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerRepousseBorderProfile2";
	rename -uid "0E8F5BB9-774D-FBC3-F3E5-9B9A11DD4DFB";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerRepousseBorderBodyColour";
	rename -uid "A8DA7A9A-164B-959A-8E1D-A68166A26C4C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerRepousseBorderBodyColour0";
	rename -uid "8FC402A3-EB45-15F4-BA05-CA9CFA8EC58D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerRepousseBorderBodyColour1";
	rename -uid "A8C416B1-FC40-7BED-881C-32A4E261C85E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerRepousseBorderBodyColour2";
	rename -uid "2E51E628-9041-E616-BA5E-FE8DEBA558CD";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerRepousseBorderBodyColour3";
	rename -uid "69BD07EF-4A47-6D17-97AE-B4827183F1D0";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerRepousseBorderPigment";
	rename -uid "43193210-1347-DCCD-439E-CA93D9D9E2F2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.18447499 0.036889449 0.012286488 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.50288647 0.15592647 0.052860647 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.77582222 0.37626213 0.20507874 ;
createNode ramp -n "TradeJewellerRepousseBorderScatter";
	rename -uid "D2F920EA-EA4F-5AFB-015B-1782092D2F80";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.52100003 0.52100003 0.52100003 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.47251999 0.47251999 0.47251999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19375999 0.19375999 0.19375999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.117 0.117 0.117 ;
createNode aiStandardSurface -n "TradeJewellerRepousseBorder";
	rename -uid "4342259A-4E4C-D0D6-23EC-898EBABAF877";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.109 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".metalness" 0.9440000057220459;
	setAttr ".transmission_depth" 0.109;
	setAttr ".coat" 0.027000000700354576;
	setAttr ".coat_roughness" 0.13143999874591827;
	setAttr ".maker" -type "string" "{\"coat\": 0.027, \"composition\": \"Raised copper ornament\", \"family\": \"Decorative metalwork\", \"finish\": \"Matted recesses with polished summits\", \"heightCm\": 6.0, \"key\": \"JewellerRepousseBorder\", \"metalness\": 0.944, \"method\": \"stamp\", \"name\": \"Repouss\\u00e9 border\", \"palette\": [\"77361d\", \"bc6e41\", \"e4a57d\"], \"reliefCm\": 0.309, \"roughMax\": 0.521, \"roughMin\": 0.117, \"source\": \"\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.51, \"structure\": \"Relief driven up from the back and chased on the face\", \"subsurface\": 0.0, \"thicknessCm\": 0.109, \"tools\": [\"boss6x3\", \"ring6x3\", \"pit33x16~.04\", \"slot132@90\", \"frost212\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradeJewellerRepousseBorderStrike";
	rename -uid "82D32E87-3C41-C6A6-B374-C88209BE56DD";
	setAttr ".bd" 0.30899998545646667;
createNode shadingEngine -n "TradeJewellerRepousseBorderSG";
	rename -uid "BD132113-2544-AC03-1742-DA94EF4E0ED1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "B174C334-6240-E10F-C6B6-54AD00F9EEEB";
createNode polyCube -n "polyCube21";
	rename -uid "D072F498-084C-1F66-1733-77A627BDB95B";
	setAttr ".w" 12;
	setAttr ".h" 0.109;
	setAttr ".d" 6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerRepousseBorderReading";
	rename -uid "3DF366E4-5C4A-0DD3-E7BF-1ABF25E19330";
	setAttr ".i1" -type "float3" 0.47809216 0.33426243 1 ;
createNode ramp -n "TradeJewellerBrightCutMourningRimBody";
	rename -uid "1463CDAB-A044-375E-C788-F592C6C26FEF";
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
createNode place2dTexture -n "TradeJewellerBrightCutMourningRimBodyLayout";
	rename -uid "6A36AD02-B048-CD42-F9CF-A4A1E7273C3F";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeJewellerBrightCutMourningRimProcess";
	rename -uid "B620C3EE-804C-12CE-782C-D381191115EF";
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
createNode place2dTexture -n "TradeJewellerBrightCutMourningRimProcessLayout";
	rename -uid "3159E855-EB48-C0CA-C5E8-57B93A209137";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".r" 76;
createNode ramp -n "TradeJewellerBrightCutMourningRimInclusion";
	rename -uid "EAEB4A6E-0448-0087-241E-1A83A71319A3";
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
createNode place2dTexture -n "TradeJewellerBrightCutMourningRimInclusionLayout";
	rename -uid "58EFF631-1142-9987-8C46-D79518A8DFF1";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeJewellerBrightCutMourningRimGrain";
	rename -uid "776247F8-5143-47CD-99E0-2C807F39FA88";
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
createNode place2dTexture -n "TradeJewellerBrightCutMourningRimGrainLayout";
	rename -uid "A7300FD5-8A42-8B57-7675-97BC736C972F";
	setAttr ".re" -type "float2" 113 1 ;
	setAttr ".r" 76;
createNode fractal -n "TradeJewellerBrightCutMourningRimEdge";
	rename -uid "5D4928FA-3244-4BD8-18A9-EDA8608A02A6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeJewellerBrightCutMourningRimEdgeChart";
	rename -uid "274C909F-9645-5DCF-B554-069366287DA2";
	setAttr ".re" -type "float2" 143 205 ;
createNode ramp -n "TradeJewellerBrightCutMourningRimEdgeGauge";
	rename -uid "61F7F56B-0B4A-B5C9-2C42-80AC1535380F";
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
createNode ramp -n "TradeJewellerBrightCutMourningRimPolisher";
	rename -uid "A93FC662-2040-36FA-25C3-8BBFA34BFA06";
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
createNode plusMinusAverage -n "TradeJewellerBrightCutMourningRimFacet";
	rename -uid "654300DB-854F-9447-3FB1-879E646BF5B2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerBrightCutMourningRimFacet0";
	rename -uid "ABA2D907-3A45-B49B-459F-07A6FF7D207B";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeJewellerBrightCutMourningRimFacet1";
	rename -uid "28158990-BC42-0B27-F66B-87AA728AF823";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerBrightCutMourningRimFacet2";
	rename -uid "4D7870AE-BC4E-A376-B812-99A5C9E8CE28";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeJewellerBrightCutMourningRimGleam";
	rename -uid "4041A3ED-EF4E-E162-E9F1-19A3D133F02B";
createNode blendColors -n "TradeJewellerBrightCutMourningRimContact";
	rename -uid "6BF51B1A-1C4A-8666-F1F4-37A7035FC08A";
createNode plusMinusAverage -n "TradeJewellerBrightCutMourningRimBearing";
	rename -uid "D513B0C2-9741-8FE9-588A-05885BA36161";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBrightCutMourningRimBearing0";
	rename -uid "B8C64A1D-EF4D-C975-B719-61828A872569";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeJewellerBrightCutMourningRimBearing1";
	rename -uid "1D515E2B-FA45-37F3-FB6A-79AAF8499FC2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeJewellerBrightCutMourningRimBearing2";
	rename -uid "0795C86A-2E4F-7C2D-E924-4E9686DC596C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeJewellerBrightCutMourningRimBearing3";
	rename -uid "F20B0134-E146-B505-22D0-CA99549688BA";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeJewellerBrightCutMourningRimProfile";
	rename -uid "09C2898E-1E4A-73BB-5D48-36B78251CF52";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeJewellerBrightCutMourningRimProfile0";
	rename -uid "979E517D-3845-D111-3D13-929067DFD309";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeJewellerBrightCutMourningRimProfile1";
	rename -uid "88C8B00F-E046-84EC-24C8-548B34CC1C91";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeJewellerBrightCutMourningRimProfile2";
	rename -uid "58ADEFC5-F14D-8E05-6C0B-C180BD4A871A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeJewellerBrightCutMourningRimBodyColour";
	rename -uid "93E6EDDF-DC49-F118-46C4-BE85252EE85E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeJewellerBrightCutMourningRimBodyColour0";
	rename -uid "6451F867-244C-BA72-EB00-1CA5B9F88230";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeJewellerBrightCutMourningRimBodyColour1";
	rename -uid "93E1990E-F340-C2B9-3CFD-C09899EA33A2";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeJewellerBrightCutMourningRimBodyColour2";
	rename -uid "FC4F3079-1942-373E-4C57-F880112B286F";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeJewellerBrightCutMourningRimBodyColour3";
	rename -uid "AC662F98-184D-493D-70FA-AD891AAF36C8";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeJewellerBrightCutMourningRimPigment";
	rename -uid "8AA3BBD7-044B-E46B-5B38-8DA74F2F5D2D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0085681258 0.0091340588 0.015996294 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.28744084 0.2704978 0.2704978 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.68668532 0.69387174 0.67244315 ;
createNode ramp -n "TradeJewellerBrightCutMourningRimScatter";
	rename -uid "2C1E17A4-7445-ADE3-91FE-5E882B22837C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.472 0.472 0.472 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.43072 0.43072 0.43072 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19336 0.19336 0.19336 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.12800001 0.12800001 0.12800001 ;
createNode aiStandardSurface -n "TradeJewellerBrightCutMourningRim";
	rename -uid "E487CDCE-5848-5264-EA19-8BB38FFFD394";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.2 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.24 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.6000000238418579;
	setAttr ".specular_anisotropy" 0.67000001668930054;
	setAttr ".metalness" 0.87999999523162842;
	setAttr ".transmission_depth" 0.24;
	setAttr ".coat" 0.090000003576278687;
	setAttr ".coat_roughness" 0.13007999956607819;
	setAttr ".maker" -type "string" "{\"coat\": 0.09, \"composition\": \"Engraved darkened silver\", \"family\": \"Decorative metalwork\", \"finish\": \"Bright graver against blackened ground\", \"heightCm\": 8.0, \"key\": \"JewellerBrightCutMourningRim\", \"metalness\": 0.88, \"method\": \"cut\", \"name\": \"Bright cut mourning rim\", \"palette\": [\"171822\", \"928e8e\", \"d8d9d6\"], \"reliefCm\": 0.031, \"roughMax\": 0.472, \"roughMin\": 0.128, \"source\": \"\", \"specularAnisotropy\": 0.67, \"specularIOR\": 1.6, \"structure\": \"Alternating triangular facets around a channel\", \"subsurface\": 0.0, \"thicknessCm\": 0.24, \"tools\": [\"slot2\", \"tooth12@76\", \"curl11@90\", \"file113@76\", \"fleck143x205\"], \"transmission\": 0.0, \"widthCm\": 3.2}";
createNode bump2d -n "TradeJewellerBrightCutMourningRimStrike";
	rename -uid "669254CE-1143-4898-F6BB-969383FAB501";
	setAttr ".bd" 0.030999999493360519;
createNode shadingEngine -n "TradeJewellerBrightCutMourningRimSG";
	rename -uid "1DF57582-6D42-3F6B-4C7C-1798CE790CA9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "689EAFCA-A547-388C-80DA-B6A7D757B49C";
createNode polyCube -n "polyCube22";
	rename -uid "A04F4105-A44D-B99A-3AB2-3DB018EBFF54";
	setAttr ".w" 3.2;
	setAttr ".h" 0.24;
	setAttr ".d" 8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeJewellerBrightCutMourningRimReading";
	rename -uid "0E8EE959-F841-8024-75A4-6A9F4E6F1A7A";
	setAttr ".i1" -type "float3" 0.68875515 0.19524914 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "4BB1C21C-5F43-2587-5726-BD90D97CCA54";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "14BB9882-064E-2ACB-4536-A6BBF1BE4144";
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
	setAttr -s 24 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 28 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 609 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 212 ".tx";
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
connectAttr "polyCube1.out" "TradeJewellerSterlingSilverBenchShape.i";
connectAttr "polyCube2.out" "TradeJewellerElectroplatedSilverBenchShape.i";
connectAttr "polyCube3.out" "TradeJewellerSheffieldPlateBenchShape.i";
connectAttr "polyCube4.out" "TradeJewellerRolledGoldBenchShape.i";
connectAttr "polyCube5.out" "TradeJewellerGoldLeafBenchShape.i";
connectAttr "polyCube6.out" "TradeJewellerBronzePowderBenchShape.i";
connectAttr "polyCube7.out" "TradeJewellerOrmoluBenchShape.i";
connectAttr "polyCube8.out" "TradeJewellerEngravedBrassBenchShape.i";
connectAttr "polyCube9.out" "TradeJewellerDamascenedSteelBenchShape.i";
connectAttr "polyCube10.out" "TradeJewellerPolishedNickelBenchShape.i";
connectAttr "polyCube11.out" "TradeJewellerGildedCopperWireBenchShape.i";
connectAttr "polyCube12.out" "TradeJewellerTinFoilBenchShape.i";
connectAttr "polyCube13.out" "TradeJewellerSilverLeafBenchShape.i";
connectAttr "polyCube14.out" "TradeJewellerEnamelledIronBenchShape.i";
connectAttr "polyCube15.out" "TradeJewellerJewellersEnamelBenchShape.i";
connectAttr "polyCube16.out" "TradeJewellerBlackedIronBenchShape.i";
connectAttr "polyCube17.out" "TradeJewellerChampleveBroochBenchShape.i";
connectAttr "polyCube18.out" "TradeJewellerCloisonnePanelBenchShape.i";
connectAttr "polyCube19.out" "TradeJewellerEngineTurnedLocketBenchShape.i";
connectAttr "polyCube20.out" "TradeJewellerNielloInlayBenchShape.i";
connectAttr "polyCube21.out" "TradeJewellerRepousseBorderBenchShape.i";
connectAttr "polyCube22.out" "TradeJewellerBrightCutMourningRimBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerSterlingSilverSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerElectroplatedSilverSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerSheffieldPlateSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerRolledGoldSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerGoldLeafSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerBronzePowderSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerOrmoluSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerEngravedBrassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerDamascenedSteelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerPolishedNickelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerGildedCopperWireSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerTinFoilSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerSilverLeafSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerEnamelledIronSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerJewellersEnamelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerBlackedIronSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerChampleveBroochSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerCloisonnePanelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerEngineTurnedLocketSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerNielloInlaySG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerRepousseBorderSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeJewellerBrightCutMourningRimSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerSterlingSilverSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerElectroplatedSilverSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerSheffieldPlateSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerRolledGoldSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerGoldLeafSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerBronzePowderSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerOrmoluSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerEngravedBrassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerDamascenedSteelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerPolishedNickelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerGildedCopperWireSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerTinFoilSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerSilverLeafSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerEnamelledIronSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerJewellersEnamelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerBlackedIronSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerChampleveBroochSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerCloisonnePanelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerEngineTurnedLocketSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerNielloInlaySG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerRepousseBorderSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeJewellerBrightCutMourningRimSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "TradeJewellerSterlingSilverBodyLayout.o" "TradeJewellerSterlingSilverBody.uv"
		;
connectAttr "TradeJewellerSterlingSilverBodyLayout.ofs" "TradeJewellerSterlingSilverBody.fs"
		;
connectAttr "TradeJewellerSterlingSilverProcessLayout.o" "TradeJewellerSterlingSilverProcess.uv"
		;
connectAttr "TradeJewellerSterlingSilverProcessLayout.ofs" "TradeJewellerSterlingSilverProcess.fs"
		;
connectAttr "TradeJewellerSterlingSilverInclusionChart.o" "TradeJewellerSterlingSilverInclusion.uv"
		;
connectAttr "TradeJewellerSterlingSilverInclusionChart.ofs" "TradeJewellerSterlingSilverInclusion.fs"
		;
connectAttr "TradeJewellerSterlingSilverInclusion.ocr" "TradeJewellerSterlingSilverInclusionGauge.v"
		;
connectAttr "TradeJewellerSterlingSilverGrainLayout.o" "TradeJewellerSterlingSilverGrain.uv"
		;
connectAttr "TradeJewellerSterlingSilverGrainLayout.ofs" "TradeJewellerSterlingSilverGrain.fs"
		;
connectAttr "TradeJewellerSterlingSilverEdgeLayout.o" "TradeJewellerSterlingSilverEdge.uv"
		;
connectAttr "TradeJewellerSterlingSilverEdgeLayout.ofs" "TradeJewellerSterlingSilverEdge.fs"
		;
connectAttr "TradeJewellerSterlingSilverBody.ocr" "TradeJewellerSterlingSilverPress.v"
		;
connectAttr "TradeJewellerSterlingSilverImpression0.o" "TradeJewellerSterlingSilverImpression.i1[0]"
		;
connectAttr "TradeJewellerSterlingSilverImpression1.o" "TradeJewellerSterlingSilverImpression.i1[1]"
		;
connectAttr "TradeJewellerSterlingSilverImpression2.o" "TradeJewellerSterlingSilverImpression.i1[2]"
		;
connectAttr "TradeJewellerSterlingSilverBody.ocr" "TradeJewellerSterlingSilverImpression0.i1"
		;
connectAttr "TradeJewellerSterlingSilverProcess.ocr" "TradeJewellerSterlingSilverImpression1.i1"
		;
connectAttr "TradeJewellerSterlingSilverInclusionGauge.ocr" "TradeJewellerSterlingSilverImpression2.i1"
		;
connectAttr "TradeJewellerSterlingSilverProcess.ocr" "TradeJewellerSterlingSilverVent.c1r"
		;
connectAttr "TradeJewellerSterlingSilverInclusionGauge.ocr" "TradeJewellerSterlingSilverVent.c2r"
		;
connectAttr "TradeJewellerSterlingSilverPress.ocr" "TradeJewellerSterlingSilverVent.b"
		;
connectAttr "TradeJewellerSterlingSilverGrain.ocr" "TradeJewellerSterlingSilverContact.c1r"
		;
connectAttr "TradeJewellerSterlingSilverEdge.ocr" "TradeJewellerSterlingSilverContact.c2r"
		;
connectAttr "TradeJewellerSterlingSilverProcess.ocr" "TradeJewellerSterlingSilverContact.b"
		;
connectAttr "TradeJewellerSterlingSilverBearing0.o" "TradeJewellerSterlingSilverBearing.i1[0]"
		;
connectAttr "TradeJewellerSterlingSilverBearing1.o" "TradeJewellerSterlingSilverBearing.i1[1]"
		;
connectAttr "TradeJewellerSterlingSilverBearing2.o" "TradeJewellerSterlingSilverBearing.i1[2]"
		;
connectAttr "TradeJewellerSterlingSilverBearing3.o" "TradeJewellerSterlingSilverBearing.i1[3]"
		;
connectAttr "TradeJewellerSterlingSilverImpression.o1" "TradeJewellerSterlingSilverBearing0.i1"
		;
connectAttr "TradeJewellerSterlingSilverContact.opr" "TradeJewellerSterlingSilverBearing1.i1"
		;
connectAttr "TradeJewellerSterlingSilverEdge.ocr" "TradeJewellerSterlingSilverBearing2.i1"
		;
connectAttr "TradeJewellerSterlingSilverInclusionGauge.ocr" "TradeJewellerSterlingSilverBearing3.i1"
		;
connectAttr "TradeJewellerSterlingSilverProfile0.o" "TradeJewellerSterlingSilverProfile.i1[0]"
		;
connectAttr "TradeJewellerSterlingSilverProfile1.o" "TradeJewellerSterlingSilverProfile.i1[1]"
		;
connectAttr "TradeJewellerSterlingSilverProfile2.o" "TradeJewellerSterlingSilverProfile.i1[2]"
		;
connectAttr "TradeJewellerSterlingSilverImpression.o1" "TradeJewellerSterlingSilverProfile0.i1"
		;
connectAttr "TradeJewellerSterlingSilverContact.opr" "TradeJewellerSterlingSilverProfile1.i1"
		;
connectAttr "TradeJewellerSterlingSilverGrain.ocr" "TradeJewellerSterlingSilverProfile2.i1"
		;
connectAttr "TradeJewellerSterlingSilverBodyColour0.o" "TradeJewellerSterlingSilverBodyColour.i1[0]"
		;
connectAttr "TradeJewellerSterlingSilverBodyColour1.o" "TradeJewellerSterlingSilverBodyColour.i1[1]"
		;
connectAttr "TradeJewellerSterlingSilverBodyColour2.o" "TradeJewellerSterlingSilverBodyColour.i1[2]"
		;
connectAttr "TradeJewellerSterlingSilverBodyColour3.o" "TradeJewellerSterlingSilverBodyColour.i1[3]"
		;
connectAttr "TradeJewellerSterlingSilverVent.opr" "TradeJewellerSterlingSilverBodyColour0.i1"
		;
connectAttr "TradeJewellerSterlingSilverProcess.ocr" "TradeJewellerSterlingSilverBodyColour1.i1"
		;
connectAttr "TradeJewellerSterlingSilverContact.opr" "TradeJewellerSterlingSilverBodyColour2.i1"
		;
connectAttr "TradeJewellerSterlingSilverEdge.ocr" "TradeJewellerSterlingSilverBodyColour3.i1"
		;
connectAttr "TradeJewellerSterlingSilverBodyColour.o1" "TradeJewellerSterlingSilverPigment.v"
		;
connectAttr "TradeJewellerSterlingSilverBearing.o1" "TradeJewellerSterlingSilverScatter.v"
		;
connectAttr "TradeJewellerSterlingSilverPigment.oc" "TradeJewellerSterlingSilver.base_color"
		;
connectAttr "TradeJewellerSterlingSilverScatter.ocr" "TradeJewellerSterlingSilver.specular_roughness"
		;
connectAttr "TradeJewellerSterlingSilverStrike.o" "TradeJewellerSterlingSilver.n"
		;
connectAttr "TradeJewellerSterlingSilverProfile.o1" "TradeJewellerSterlingSilverStrike.bv"
		;
connectAttr "TradeJewellerSterlingSilver.out" "TradeJewellerSterlingSilverSG.ss"
		;
connectAttr "TradeJewellerSterlingSilverBenchShape.iog" "TradeJewellerSterlingSilverSG.dsm"
		 -na;
connectAttr "TradeJewellerSterlingSilverSG.msg" "materialInfo1.sg";
connectAttr "TradeJewellerSterlingSilverProfile.o1" "TradeJewellerSterlingSilverReading.i1x"
		;
connectAttr "TradeJewellerSterlingSilverScatter.ocr" "TradeJewellerSterlingSilverReading.i1y"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyLayout.o" "TradeJewellerElectroplatedSilverBody.uv"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyLayout.ofs" "TradeJewellerElectroplatedSilverBody.fs"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessChart.o" "TradeJewellerElectroplatedSilverProcess.uv"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessChart.ofs" "TradeJewellerElectroplatedSilverProcess.fs"
		;
connectAttr "TradeJewellerElectroplatedSilverProcess.ocr" "TradeJewellerElectroplatedSilverProcessGauge.v"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusionChart.o" "TradeJewellerElectroplatedSilverInclusion.uv"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusionChart.ofs" "TradeJewellerElectroplatedSilverInclusion.fs"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusion.ocr" "TradeJewellerElectroplatedSilverInclusionGauge.v"
		;
connectAttr "TradeJewellerElectroplatedSilverGrainChart.o" "TradeJewellerElectroplatedSilverGrain.uv"
		;
connectAttr "TradeJewellerElectroplatedSilverGrainChart.ofs" "TradeJewellerElectroplatedSilverGrain.fs"
		;
connectAttr "TradeJewellerElectroplatedSilverGrain.ocr" "TradeJewellerElectroplatedSilverGrainGauge.v"
		;
connectAttr "TradeJewellerElectroplatedSilverEdgeChart.o" "TradeJewellerElectroplatedSilverEdge.uv"
		;
connectAttr "TradeJewellerElectroplatedSilverEdgeChart.ofs" "TradeJewellerElectroplatedSilverEdge.fs"
		;
connectAttr "TradeJewellerElectroplatedSilverEdge.ocr" "TradeJewellerElectroplatedSilverEdgeGauge.v"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessGauge.ocr" "TradeJewellerElectroplatedSilverCover.v"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat0.o" "TradeJewellerElectroplatedSilverRaisedCoat.i1[0]"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat1.o" "TradeJewellerElectroplatedSilverRaisedCoat.i1[1]"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat2.o" "TradeJewellerElectroplatedSilverRaisedCoat.i1[2]"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat3.o" "TradeJewellerElectroplatedSilverRaisedCoat.i1[3]"
		;
connectAttr "TradeJewellerElectroplatedSilverBody.ocr" "TradeJewellerElectroplatedSilverRaisedCoat0.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessGauge.ocr" "TradeJewellerElectroplatedSilverRaisedCoat1.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusionGauge.ocr" "TradeJewellerElectroplatedSilverRaisedCoat2.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverCover.ocr" "TradeJewellerElectroplatedSilverRaisedCoat3.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusionGauge.ocr" "TradeJewellerElectroplatedSilverGround.c1r"
		;
connectAttr "TradeJewellerElectroplatedSilverBody.ocr" "TradeJewellerElectroplatedSilverGround.c2r"
		;
connectAttr "TradeJewellerElectroplatedSilverCover.ocr" "TradeJewellerElectroplatedSilverGround.b"
		;
connectAttr "TradeJewellerElectroplatedSilverGrainGauge.ocr" "TradeJewellerElectroplatedSilverContact.c1r"
		;
connectAttr "TradeJewellerElectroplatedSilverEdgeGauge.ocr" "TradeJewellerElectroplatedSilverContact.c2r"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessGauge.ocr" "TradeJewellerElectroplatedSilverContact.b"
		;
connectAttr "TradeJewellerElectroplatedSilverBearing0.o" "TradeJewellerElectroplatedSilverBearing.i1[0]"
		;
connectAttr "TradeJewellerElectroplatedSilverBearing1.o" "TradeJewellerElectroplatedSilverBearing.i1[1]"
		;
connectAttr "TradeJewellerElectroplatedSilverBearing2.o" "TradeJewellerElectroplatedSilverBearing.i1[2]"
		;
connectAttr "TradeJewellerElectroplatedSilverBearing3.o" "TradeJewellerElectroplatedSilverBearing.i1[3]"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat.o1" "TradeJewellerElectroplatedSilverBearing0.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverContact.opr" "TradeJewellerElectroplatedSilverBearing1.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverEdgeGauge.ocr" "TradeJewellerElectroplatedSilverBearing2.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverInclusionGauge.ocr" "TradeJewellerElectroplatedSilverBearing3.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverProfile0.o" "TradeJewellerElectroplatedSilverProfile.i1[0]"
		;
connectAttr "TradeJewellerElectroplatedSilverProfile1.o" "TradeJewellerElectroplatedSilverProfile.i1[1]"
		;
connectAttr "TradeJewellerElectroplatedSilverProfile2.o" "TradeJewellerElectroplatedSilverProfile.i1[2]"
		;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat.o1" "TradeJewellerElectroplatedSilverProfile0.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverContact.opr" "TradeJewellerElectroplatedSilverProfile1.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverGrainGauge.ocr" "TradeJewellerElectroplatedSilverProfile2.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyColour0.o" "TradeJewellerElectroplatedSilverBodyColour.i1[0]"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyColour1.o" "TradeJewellerElectroplatedSilverBodyColour.i1[1]"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyColour2.o" "TradeJewellerElectroplatedSilverBodyColour.i1[2]"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyColour3.o" "TradeJewellerElectroplatedSilverBodyColour.i1[3]"
		;
connectAttr "TradeJewellerElectroplatedSilverGround.opr" "TradeJewellerElectroplatedSilverBodyColour0.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverProcessGauge.ocr" "TradeJewellerElectroplatedSilverBodyColour1.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverContact.opr" "TradeJewellerElectroplatedSilverBodyColour2.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverEdgeGauge.ocr" "TradeJewellerElectroplatedSilverBodyColour3.i1"
		;
connectAttr "TradeJewellerElectroplatedSilverBodyColour.o1" "TradeJewellerElectroplatedSilverPigment.v"
		;
connectAttr "TradeJewellerElectroplatedSilverBearing.o1" "TradeJewellerElectroplatedSilverScatter.v"
		;
connectAttr "TradeJewellerElectroplatedSilverPigment.oc" "TradeJewellerElectroplatedSilver.base_color"
		;
connectAttr "TradeJewellerElectroplatedSilverScatter.ocr" "TradeJewellerElectroplatedSilver.specular_roughness"
		;
connectAttr "TradeJewellerElectroplatedSilverStrike.o" "TradeJewellerElectroplatedSilver.n"
		;
connectAttr "TradeJewellerElectroplatedSilverProfile.o1" "TradeJewellerElectroplatedSilverStrike.bv"
		;
connectAttr "TradeJewellerElectroplatedSilver.out" "TradeJewellerElectroplatedSilverSG.ss"
		;
connectAttr "TradeJewellerElectroplatedSilverBenchShape.iog" "TradeJewellerElectroplatedSilverSG.dsm"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverSG.msg" "materialInfo2.sg";
connectAttr "TradeJewellerElectroplatedSilverProfile.o1" "TradeJewellerElectroplatedSilverReading.i1x"
		;
connectAttr "TradeJewellerElectroplatedSilverScatter.ocr" "TradeJewellerElectroplatedSilverReading.i1y"
		;
connectAttr "TradeJewellerSheffieldPlateBodyLayout.o" "TradeJewellerSheffieldPlateBody.uv"
		;
connectAttr "TradeJewellerSheffieldPlateBodyLayout.ofs" "TradeJewellerSheffieldPlateBody.fs"
		;
connectAttr "TradeJewellerSheffieldPlateProcessLayout.o" "TradeJewellerSheffieldPlateProcess.uv"
		;
connectAttr "TradeJewellerSheffieldPlateProcessLayout.ofs" "TradeJewellerSheffieldPlateProcess.fs"
		;
connectAttr "TradeJewellerSheffieldPlateInclusionChart.o" "TradeJewellerSheffieldPlateInclusion.uv"
		;
connectAttr "TradeJewellerSheffieldPlateInclusionChart.ofs" "TradeJewellerSheffieldPlateInclusion.fs"
		;
connectAttr "TradeJewellerSheffieldPlateInclusion.ocr" "TradeJewellerSheffieldPlateInclusionGauge.v"
		;
connectAttr "TradeJewellerSheffieldPlateGrainLayout.o" "TradeJewellerSheffieldPlateGrain.uv"
		;
connectAttr "TradeJewellerSheffieldPlateGrainLayout.ofs" "TradeJewellerSheffieldPlateGrain.fs"
		;
connectAttr "TradeJewellerSheffieldPlateEdgeLayout.o" "TradeJewellerSheffieldPlateEdge.uv"
		;
connectAttr "TradeJewellerSheffieldPlateEdgeLayout.ofs" "TradeJewellerSheffieldPlateEdge.fs"
		;
connectAttr "TradeJewellerSheffieldPlateProcess.ocr" "TradeJewellerSheffieldPlateCover.v"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat0.o" "TradeJewellerSheffieldPlateRaisedCoat.i1[0]"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat1.o" "TradeJewellerSheffieldPlateRaisedCoat.i1[1]"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat2.o" "TradeJewellerSheffieldPlateRaisedCoat.i1[2]"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat3.o" "TradeJewellerSheffieldPlateRaisedCoat.i1[3]"
		;
connectAttr "TradeJewellerSheffieldPlateBody.ocr" "TradeJewellerSheffieldPlateRaisedCoat0.i1"
		;
connectAttr "TradeJewellerSheffieldPlateProcess.ocr" "TradeJewellerSheffieldPlateRaisedCoat1.i1"
		;
connectAttr "TradeJewellerSheffieldPlateInclusionGauge.ocr" "TradeJewellerSheffieldPlateRaisedCoat2.i1"
		;
connectAttr "TradeJewellerSheffieldPlateCover.ocr" "TradeJewellerSheffieldPlateRaisedCoat3.i1"
		;
connectAttr "TradeJewellerSheffieldPlateInclusionGauge.ocr" "TradeJewellerSheffieldPlateGround.c1r"
		;
connectAttr "TradeJewellerSheffieldPlateBody.ocr" "TradeJewellerSheffieldPlateGround.c2r"
		;
connectAttr "TradeJewellerSheffieldPlateCover.ocr" "TradeJewellerSheffieldPlateGround.b"
		;
connectAttr "TradeJewellerSheffieldPlateGrain.ocr" "TradeJewellerSheffieldPlateContact.c1r"
		;
connectAttr "TradeJewellerSheffieldPlateEdge.ocr" "TradeJewellerSheffieldPlateContact.c2r"
		;
connectAttr "TradeJewellerSheffieldPlateProcess.ocr" "TradeJewellerSheffieldPlateContact.b"
		;
connectAttr "TradeJewellerSheffieldPlateBearing0.o" "TradeJewellerSheffieldPlateBearing.i1[0]"
		;
connectAttr "TradeJewellerSheffieldPlateBearing1.o" "TradeJewellerSheffieldPlateBearing.i1[1]"
		;
connectAttr "TradeJewellerSheffieldPlateBearing2.o" "TradeJewellerSheffieldPlateBearing.i1[2]"
		;
connectAttr "TradeJewellerSheffieldPlateBearing3.o" "TradeJewellerSheffieldPlateBearing.i1[3]"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat.o1" "TradeJewellerSheffieldPlateBearing0.i1"
		;
connectAttr "TradeJewellerSheffieldPlateContact.opr" "TradeJewellerSheffieldPlateBearing1.i1"
		;
connectAttr "TradeJewellerSheffieldPlateEdge.ocr" "TradeJewellerSheffieldPlateBearing2.i1"
		;
connectAttr "TradeJewellerSheffieldPlateInclusionGauge.ocr" "TradeJewellerSheffieldPlateBearing3.i1"
		;
connectAttr "TradeJewellerSheffieldPlateProfile0.o" "TradeJewellerSheffieldPlateProfile.i1[0]"
		;
connectAttr "TradeJewellerSheffieldPlateProfile1.o" "TradeJewellerSheffieldPlateProfile.i1[1]"
		;
connectAttr "TradeJewellerSheffieldPlateProfile2.o" "TradeJewellerSheffieldPlateProfile.i1[2]"
		;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat.o1" "TradeJewellerSheffieldPlateProfile0.i1"
		;
connectAttr "TradeJewellerSheffieldPlateContact.opr" "TradeJewellerSheffieldPlateProfile1.i1"
		;
connectAttr "TradeJewellerSheffieldPlateGrain.ocr" "TradeJewellerSheffieldPlateProfile2.i1"
		;
connectAttr "TradeJewellerSheffieldPlateBodyColour0.o" "TradeJewellerSheffieldPlateBodyColour.i1[0]"
		;
connectAttr "TradeJewellerSheffieldPlateBodyColour1.o" "TradeJewellerSheffieldPlateBodyColour.i1[1]"
		;
connectAttr "TradeJewellerSheffieldPlateBodyColour2.o" "TradeJewellerSheffieldPlateBodyColour.i1[2]"
		;
connectAttr "TradeJewellerSheffieldPlateBodyColour3.o" "TradeJewellerSheffieldPlateBodyColour.i1[3]"
		;
connectAttr "TradeJewellerSheffieldPlateGround.opr" "TradeJewellerSheffieldPlateBodyColour0.i1"
		;
connectAttr "TradeJewellerSheffieldPlateProcess.ocr" "TradeJewellerSheffieldPlateBodyColour1.i1"
		;
connectAttr "TradeJewellerSheffieldPlateContact.opr" "TradeJewellerSheffieldPlateBodyColour2.i1"
		;
connectAttr "TradeJewellerSheffieldPlateEdge.ocr" "TradeJewellerSheffieldPlateBodyColour3.i1"
		;
connectAttr "TradeJewellerSheffieldPlateBodyColour.o1" "TradeJewellerSheffieldPlatePigment.v"
		;
connectAttr "TradeJewellerSheffieldPlateBearing.o1" "TradeJewellerSheffieldPlateScatter.v"
		;
connectAttr "TradeJewellerSheffieldPlatePigment.oc" "TradeJewellerSheffieldPlate.base_color"
		;
connectAttr "TradeJewellerSheffieldPlateScatter.ocr" "TradeJewellerSheffieldPlate.specular_roughness"
		;
connectAttr "TradeJewellerSheffieldPlateStrike.o" "TradeJewellerSheffieldPlate.n"
		;
connectAttr "TradeJewellerSheffieldPlateProfile.o1" "TradeJewellerSheffieldPlateStrike.bv"
		;
connectAttr "TradeJewellerSheffieldPlate.out" "TradeJewellerSheffieldPlateSG.ss"
		;
connectAttr "TradeJewellerSheffieldPlateBenchShape.iog" "TradeJewellerSheffieldPlateSG.dsm"
		 -na;
connectAttr "TradeJewellerSheffieldPlateSG.msg" "materialInfo3.sg";
connectAttr "TradeJewellerSheffieldPlateProfile.o1" "TradeJewellerSheffieldPlateReading.i1x"
		;
connectAttr "TradeJewellerSheffieldPlateScatter.ocr" "TradeJewellerSheffieldPlateReading.i1y"
		;
connectAttr "TradeJewellerRolledGoldBodyLayout.o" "TradeJewellerRolledGoldBody.uv"
		;
connectAttr "TradeJewellerRolledGoldBodyLayout.ofs" "TradeJewellerRolledGoldBody.fs"
		;
connectAttr "TradeJewellerRolledGoldProcessLayout.o" "TradeJewellerRolledGoldProcess.uv"
		;
connectAttr "TradeJewellerRolledGoldProcessLayout.ofs" "TradeJewellerRolledGoldProcess.fs"
		;
connectAttr "TradeJewellerRolledGoldInclusionChart.o" "TradeJewellerRolledGoldInclusion.uv"
		;
connectAttr "TradeJewellerRolledGoldInclusionChart.ofs" "TradeJewellerRolledGoldInclusion.fs"
		;
connectAttr "TradeJewellerRolledGoldInclusion.ocr" "TradeJewellerRolledGoldInclusionGauge.v"
		;
connectAttr "TradeJewellerRolledGoldGrainLayout.o" "TradeJewellerRolledGoldGrain.uv"
		;
connectAttr "TradeJewellerRolledGoldGrainLayout.ofs" "TradeJewellerRolledGoldGrain.fs"
		;
connectAttr "TradeJewellerRolledGoldEdgeChart.o" "TradeJewellerRolledGoldEdge.uv"
		;
connectAttr "TradeJewellerRolledGoldEdgeChart.ofs" "TradeJewellerRolledGoldEdge.fs"
		;
connectAttr "TradeJewellerRolledGoldEdge.ocr" "TradeJewellerRolledGoldEdgeGauge.v"
		;
connectAttr "TradeJewellerRolledGoldDraw0.o" "TradeJewellerRolledGoldDraw.i1[0]"
		;
connectAttr "TradeJewellerRolledGoldDraw1.o" "TradeJewellerRolledGoldDraw.i1[1]"
		;
connectAttr "TradeJewellerRolledGoldProcess.ocr" "TradeJewellerRolledGoldDraw0.i1"
		;
connectAttr "TradeJewellerRolledGoldBody.ocr" "TradeJewellerRolledGoldDraw1.i1";
connectAttr "TradeJewellerRolledGoldDraw.o1" "TradeJewellerRolledGoldRoller.c1r"
		;
connectAttr "TradeJewellerRolledGoldInclusionGauge.ocr" "TradeJewellerRolledGoldRoller.c2r"
		;
connectAttr "TradeJewellerRolledGoldBody.ocr" "TradeJewellerRolledGoldRoller.b";
connectAttr "TradeJewellerRolledGoldRibbon0.o" "TradeJewellerRolledGoldRibbon.i1[0]"
		;
connectAttr "TradeJewellerRolledGoldRibbon1.o" "TradeJewellerRolledGoldRibbon.i1[1]"
		;
connectAttr "TradeJewellerRolledGoldRibbon2.o" "TradeJewellerRolledGoldRibbon.i1[2]"
		;
connectAttr "TradeJewellerRolledGoldBody.ocr" "TradeJewellerRolledGoldRibbon0.i1"
		;
connectAttr "TradeJewellerRolledGoldDraw.o1" "TradeJewellerRolledGoldRibbon1.i1"
		;
connectAttr "TradeJewellerRolledGoldInclusionGauge.ocr" "TradeJewellerRolledGoldRibbon2.i1"
		;
connectAttr "TradeJewellerRolledGoldGrain.ocr" "TradeJewellerRolledGoldContact.c1r"
		;
connectAttr "TradeJewellerRolledGoldEdgeGauge.ocr" "TradeJewellerRolledGoldContact.c2r"
		;
connectAttr "TradeJewellerRolledGoldProcess.ocr" "TradeJewellerRolledGoldContact.b"
		;
connectAttr "TradeJewellerRolledGoldBearing0.o" "TradeJewellerRolledGoldBearing.i1[0]"
		;
connectAttr "TradeJewellerRolledGoldBearing1.o" "TradeJewellerRolledGoldBearing.i1[1]"
		;
connectAttr "TradeJewellerRolledGoldBearing2.o" "TradeJewellerRolledGoldBearing.i1[2]"
		;
connectAttr "TradeJewellerRolledGoldBearing3.o" "TradeJewellerRolledGoldBearing.i1[3]"
		;
connectAttr "TradeJewellerRolledGoldRoller.opr" "TradeJewellerRolledGoldBearing0.i1"
		;
connectAttr "TradeJewellerRolledGoldContact.opr" "TradeJewellerRolledGoldBearing1.i1"
		;
connectAttr "TradeJewellerRolledGoldEdgeGauge.ocr" "TradeJewellerRolledGoldBearing2.i1"
		;
connectAttr "TradeJewellerRolledGoldInclusionGauge.ocr" "TradeJewellerRolledGoldBearing3.i1"
		;
connectAttr "TradeJewellerRolledGoldProfile0.o" "TradeJewellerRolledGoldProfile.i1[0]"
		;
connectAttr "TradeJewellerRolledGoldProfile1.o" "TradeJewellerRolledGoldProfile.i1[1]"
		;
connectAttr "TradeJewellerRolledGoldProfile2.o" "TradeJewellerRolledGoldProfile.i1[2]"
		;
connectAttr "TradeJewellerRolledGoldRoller.opr" "TradeJewellerRolledGoldProfile0.i1"
		;
connectAttr "TradeJewellerRolledGoldContact.opr" "TradeJewellerRolledGoldProfile1.i1"
		;
connectAttr "TradeJewellerRolledGoldGrain.ocr" "TradeJewellerRolledGoldProfile2.i1"
		;
connectAttr "TradeJewellerRolledGoldBodyColour0.o" "TradeJewellerRolledGoldBodyColour.i1[0]"
		;
connectAttr "TradeJewellerRolledGoldBodyColour1.o" "TradeJewellerRolledGoldBodyColour.i1[1]"
		;
connectAttr "TradeJewellerRolledGoldBodyColour2.o" "TradeJewellerRolledGoldBodyColour.i1[2]"
		;
connectAttr "TradeJewellerRolledGoldBodyColour3.o" "TradeJewellerRolledGoldBodyColour.i1[3]"
		;
connectAttr "TradeJewellerRolledGoldRibbon.o1" "TradeJewellerRolledGoldBodyColour0.i1"
		;
connectAttr "TradeJewellerRolledGoldProcess.ocr" "TradeJewellerRolledGoldBodyColour1.i1"
		;
connectAttr "TradeJewellerRolledGoldContact.opr" "TradeJewellerRolledGoldBodyColour2.i1"
		;
connectAttr "TradeJewellerRolledGoldEdgeGauge.ocr" "TradeJewellerRolledGoldBodyColour3.i1"
		;
connectAttr "TradeJewellerRolledGoldBodyColour.o1" "TradeJewellerRolledGoldPigment.v"
		;
connectAttr "TradeJewellerRolledGoldBearing.o1" "TradeJewellerRolledGoldScatter.v"
		;
connectAttr "TradeJewellerRolledGoldPigment.oc" "TradeJewellerRolledGold.base_color"
		;
connectAttr "TradeJewellerRolledGoldScatter.ocr" "TradeJewellerRolledGold.specular_roughness"
		;
connectAttr "TradeJewellerRolledGoldStrike.o" "TradeJewellerRolledGold.n";
connectAttr "TradeJewellerRolledGoldProfile.o1" "TradeJewellerRolledGoldStrike.bv"
		;
connectAttr "TradeJewellerRolledGold.out" "TradeJewellerRolledGoldSG.ss";
connectAttr "TradeJewellerRolledGoldBenchShape.iog" "TradeJewellerRolledGoldSG.dsm"
		 -na;
connectAttr "TradeJewellerRolledGoldSG.msg" "materialInfo4.sg";
connectAttr "TradeJewellerRolledGoldProfile.o1" "TradeJewellerRolledGoldReading.i1x"
		;
connectAttr "TradeJewellerRolledGoldScatter.ocr" "TradeJewellerRolledGoldReading.i1y"
		;
connectAttr "TradeJewellerGoldLeafBodyLayout.o" "TradeJewellerGoldLeafBody.uv";
connectAttr "TradeJewellerGoldLeafBodyLayout.ofs" "TradeJewellerGoldLeafBody.fs"
		;
connectAttr "TradeJewellerGoldLeafProcessLayout.o" "TradeJewellerGoldLeafProcess.uv"
		;
connectAttr "TradeJewellerGoldLeafProcessLayout.ofs" "TradeJewellerGoldLeafProcess.fs"
		;
connectAttr "TradeJewellerGoldLeafInclusionLayout.o" "TradeJewellerGoldLeafInclusion.uv"
		;
connectAttr "TradeJewellerGoldLeafInclusionLayout.ofs" "TradeJewellerGoldLeafInclusion.fs"
		;
connectAttr "TradeJewellerGoldLeafGrainChart.o" "TradeJewellerGoldLeafGrain.uv";
connectAttr "TradeJewellerGoldLeafGrainChart.ofs" "TradeJewellerGoldLeafGrain.fs"
		;
connectAttr "TradeJewellerGoldLeafGrain.ocr" "TradeJewellerGoldLeafGrainGauge.v"
		;
connectAttr "TradeJewellerGoldLeafEdgeChart.o" "TradeJewellerGoldLeafEdge.uv";
connectAttr "TradeJewellerGoldLeafEdgeChart.ofs" "TradeJewellerGoldLeafEdge.fs";
connectAttr "TradeJewellerGoldLeafEdge.ocr" "TradeJewellerGoldLeafEdgeGauge.v";
connectAttr "TradeJewellerGoldLeafProcess.ocr" "TradeJewellerGoldLeafCover.v";
connectAttr "TradeJewellerGoldLeafRaisedCoat0.o" "TradeJewellerGoldLeafRaisedCoat.i1[0]"
		;
connectAttr "TradeJewellerGoldLeafRaisedCoat1.o" "TradeJewellerGoldLeafRaisedCoat.i1[1]"
		;
connectAttr "TradeJewellerGoldLeafRaisedCoat2.o" "TradeJewellerGoldLeafRaisedCoat.i1[2]"
		;
connectAttr "TradeJewellerGoldLeafRaisedCoat3.o" "TradeJewellerGoldLeafRaisedCoat.i1[3]"
		;
connectAttr "TradeJewellerGoldLeafBody.ocr" "TradeJewellerGoldLeafRaisedCoat0.i1"
		;
connectAttr "TradeJewellerGoldLeafProcess.ocr" "TradeJewellerGoldLeafRaisedCoat1.i1"
		;
connectAttr "TradeJewellerGoldLeafInclusion.ocr" "TradeJewellerGoldLeafRaisedCoat2.i1"
		;
connectAttr "TradeJewellerGoldLeafCover.ocr" "TradeJewellerGoldLeafRaisedCoat3.i1"
		;
connectAttr "TradeJewellerGoldLeafInclusion.ocr" "TradeJewellerGoldLeafGround.c1r"
		;
connectAttr "TradeJewellerGoldLeafBody.ocr" "TradeJewellerGoldLeafGround.c2r";
connectAttr "TradeJewellerGoldLeafCover.ocr" "TradeJewellerGoldLeafGround.b";
connectAttr "TradeJewellerGoldLeafGrainGauge.ocr" "TradeJewellerGoldLeafContact.c1r"
		;
connectAttr "TradeJewellerGoldLeafEdgeGauge.ocr" "TradeJewellerGoldLeafContact.c2r"
		;
connectAttr "TradeJewellerGoldLeafProcess.ocr" "TradeJewellerGoldLeafContact.b";
connectAttr "TradeJewellerGoldLeafBearing0.o" "TradeJewellerGoldLeafBearing.i1[0]"
		;
connectAttr "TradeJewellerGoldLeafBearing1.o" "TradeJewellerGoldLeafBearing.i1[1]"
		;
connectAttr "TradeJewellerGoldLeafBearing2.o" "TradeJewellerGoldLeafBearing.i1[2]"
		;
connectAttr "TradeJewellerGoldLeafBearing3.o" "TradeJewellerGoldLeafBearing.i1[3]"
		;
connectAttr "TradeJewellerGoldLeafRaisedCoat.o1" "TradeJewellerGoldLeafBearing0.i1"
		;
connectAttr "TradeJewellerGoldLeafContact.opr" "TradeJewellerGoldLeafBearing1.i1"
		;
connectAttr "TradeJewellerGoldLeafEdgeGauge.ocr" "TradeJewellerGoldLeafBearing2.i1"
		;
connectAttr "TradeJewellerGoldLeafInclusion.ocr" "TradeJewellerGoldLeafBearing3.i1"
		;
connectAttr "TradeJewellerGoldLeafProfile0.o" "TradeJewellerGoldLeafProfile.i1[0]"
		;
connectAttr "TradeJewellerGoldLeafProfile1.o" "TradeJewellerGoldLeafProfile.i1[1]"
		;
connectAttr "TradeJewellerGoldLeafProfile2.o" "TradeJewellerGoldLeafProfile.i1[2]"
		;
connectAttr "TradeJewellerGoldLeafRaisedCoat.o1" "TradeJewellerGoldLeafProfile0.i1"
		;
connectAttr "TradeJewellerGoldLeafContact.opr" "TradeJewellerGoldLeafProfile1.i1"
		;
connectAttr "TradeJewellerGoldLeafGrainGauge.ocr" "TradeJewellerGoldLeafProfile2.i1"
		;
connectAttr "TradeJewellerGoldLeafBodyColour0.o" "TradeJewellerGoldLeafBodyColour.i1[0]"
		;
connectAttr "TradeJewellerGoldLeafBodyColour1.o" "TradeJewellerGoldLeafBodyColour.i1[1]"
		;
connectAttr "TradeJewellerGoldLeafBodyColour2.o" "TradeJewellerGoldLeafBodyColour.i1[2]"
		;
connectAttr "TradeJewellerGoldLeafBodyColour3.o" "TradeJewellerGoldLeafBodyColour.i1[3]"
		;
connectAttr "TradeJewellerGoldLeafGround.opr" "TradeJewellerGoldLeafBodyColour0.i1"
		;
connectAttr "TradeJewellerGoldLeafProcess.ocr" "TradeJewellerGoldLeafBodyColour1.i1"
		;
connectAttr "TradeJewellerGoldLeafContact.opr" "TradeJewellerGoldLeafBodyColour2.i1"
		;
connectAttr "TradeJewellerGoldLeafEdgeGauge.ocr" "TradeJewellerGoldLeafBodyColour3.i1"
		;
connectAttr "TradeJewellerGoldLeafBodyColour.o1" "TradeJewellerGoldLeafPigment.v"
		;
connectAttr "TradeJewellerGoldLeafBearing.o1" "TradeJewellerGoldLeafScatter.v";
connectAttr "TradeJewellerGoldLeafPigment.oc" "TradeJewellerGoldLeaf.base_color"
		;
connectAttr "TradeJewellerGoldLeafScatter.ocr" "TradeJewellerGoldLeaf.specular_roughness"
		;
connectAttr "TradeJewellerGoldLeafStrike.o" "TradeJewellerGoldLeaf.n";
connectAttr "TradeJewellerGoldLeafProfile.o1" "TradeJewellerGoldLeafStrike.bv";
connectAttr "TradeJewellerGoldLeaf.out" "TradeJewellerGoldLeafSG.ss";
connectAttr "TradeJewellerGoldLeafBenchShape.iog" "TradeJewellerGoldLeafSG.dsm" 
		-na;
connectAttr "TradeJewellerGoldLeafSG.msg" "materialInfo5.sg";
connectAttr "TradeJewellerGoldLeafProfile.o1" "TradeJewellerGoldLeafReading.i1x"
		;
connectAttr "TradeJewellerGoldLeafScatter.ocr" "TradeJewellerGoldLeafReading.i1y"
		;
connectAttr "TradeJewellerBronzePowderBodyChart.o" "TradeJewellerBronzePowderBody.uv"
		;
connectAttr "TradeJewellerBronzePowderBodyChart.ofs" "TradeJewellerBronzePowderBody.fs"
		;
connectAttr "TradeJewellerBronzePowderBody.ocr" "TradeJewellerBronzePowderBodyGauge.v"
		;
connectAttr "TradeJewellerBronzePowderProcessLayout.o" "TradeJewellerBronzePowderProcess.uv"
		;
connectAttr "TradeJewellerBronzePowderProcessLayout.ofs" "TradeJewellerBronzePowderProcess.fs"
		;
connectAttr "TradeJewellerBronzePowderInclusionChart.o" "TradeJewellerBronzePowderInclusion.uv"
		;
connectAttr "TradeJewellerBronzePowderInclusionChart.ofs" "TradeJewellerBronzePowderInclusion.fs"
		;
connectAttr "TradeJewellerBronzePowderInclusion.ocr" "TradeJewellerBronzePowderInclusionGauge.v"
		;
connectAttr "TradeJewellerBronzePowderGrainLayout.o" "TradeJewellerBronzePowderGrain.uv"
		;
connectAttr "TradeJewellerBronzePowderGrainLayout.ofs" "TradeJewellerBronzePowderGrain.fs"
		;
connectAttr "TradeJewellerBronzePowderEdgeChart.o" "TradeJewellerBronzePowderEdge.uv"
		;
connectAttr "TradeJewellerBronzePowderEdgeChart.ofs" "TradeJewellerBronzePowderEdge.fs"
		;
connectAttr "TradeJewellerBronzePowderEdge.ocr" "TradeJewellerBronzePowderEdgeGauge.v"
		;
connectAttr "TradeJewellerBronzePowderInclusionGauge.ocr" "TradeJewellerBronzePowderPlatelet.v"
		;
connectAttr "TradeJewellerBronzePowderPlatelet.ocr" "TradeJewellerBronzePowderFlakes.c1r"
		;
connectAttr "TradeJewellerBronzePowderBodyGauge.ocr" "TradeJewellerBronzePowderFlakes.c2r"
		;
connectAttr "TradeJewellerBronzePowderProcess.ocr" "TradeJewellerBronzePowderFlakes.b"
		;
connectAttr "TradeJewellerBronzePowderSpecimen0.o" "TradeJewellerBronzePowderSpecimen.i1[0]"
		;
connectAttr "TradeJewellerBronzePowderSpecimen1.o" "TradeJewellerBronzePowderSpecimen.i1[1]"
		;
connectAttr "TradeJewellerBronzePowderSpecimen2.o" "TradeJewellerBronzePowderSpecimen.i1[2]"
		;
connectAttr "TradeJewellerBronzePowderPlatelet.ocr" "TradeJewellerBronzePowderSpecimen0.i1"
		;
connectAttr "TradeJewellerBronzePowderBodyGauge.ocr" "TradeJewellerBronzePowderSpecimen1.i1"
		;
connectAttr "TradeJewellerBronzePowderProcess.ocr" "TradeJewellerBronzePowderSpecimen2.i1"
		;
connectAttr "TradeJewellerBronzePowderGrain.ocr" "TradeJewellerBronzePowderContact.c1r"
		;
connectAttr "TradeJewellerBronzePowderEdgeGauge.ocr" "TradeJewellerBronzePowderContact.c2r"
		;
connectAttr "TradeJewellerBronzePowderProcess.ocr" "TradeJewellerBronzePowderContact.b"
		;
connectAttr "TradeJewellerBronzePowderBearing0.o" "TradeJewellerBronzePowderBearing.i1[0]"
		;
connectAttr "TradeJewellerBronzePowderBearing1.o" "TradeJewellerBronzePowderBearing.i1[1]"
		;
connectAttr "TradeJewellerBronzePowderBearing2.o" "TradeJewellerBronzePowderBearing.i1[2]"
		;
connectAttr "TradeJewellerBronzePowderBearing3.o" "TradeJewellerBronzePowderBearing.i1[3]"
		;
connectAttr "TradeJewellerBronzePowderFlakes.opr" "TradeJewellerBronzePowderBearing0.i1"
		;
connectAttr "TradeJewellerBronzePowderContact.opr" "TradeJewellerBronzePowderBearing1.i1"
		;
connectAttr "TradeJewellerBronzePowderEdgeGauge.ocr" "TradeJewellerBronzePowderBearing2.i1"
		;
connectAttr "TradeJewellerBronzePowderInclusionGauge.ocr" "TradeJewellerBronzePowderBearing3.i1"
		;
connectAttr "TradeJewellerBronzePowderProfile0.o" "TradeJewellerBronzePowderProfile.i1[0]"
		;
connectAttr "TradeJewellerBronzePowderProfile1.o" "TradeJewellerBronzePowderProfile.i1[1]"
		;
connectAttr "TradeJewellerBronzePowderProfile2.o" "TradeJewellerBronzePowderProfile.i1[2]"
		;
connectAttr "TradeJewellerBronzePowderFlakes.opr" "TradeJewellerBronzePowderProfile0.i1"
		;
connectAttr "TradeJewellerBronzePowderContact.opr" "TradeJewellerBronzePowderProfile1.i1"
		;
connectAttr "TradeJewellerBronzePowderGrain.ocr" "TradeJewellerBronzePowderProfile2.i1"
		;
connectAttr "TradeJewellerBronzePowderBodyColour0.o" "TradeJewellerBronzePowderBodyColour.i1[0]"
		;
connectAttr "TradeJewellerBronzePowderBodyColour1.o" "TradeJewellerBronzePowderBodyColour.i1[1]"
		;
connectAttr "TradeJewellerBronzePowderBodyColour2.o" "TradeJewellerBronzePowderBodyColour.i1[2]"
		;
connectAttr "TradeJewellerBronzePowderBodyColour3.o" "TradeJewellerBronzePowderBodyColour.i1[3]"
		;
connectAttr "TradeJewellerBronzePowderSpecimen.o1" "TradeJewellerBronzePowderBodyColour0.i1"
		;
connectAttr "TradeJewellerBronzePowderProcess.ocr" "TradeJewellerBronzePowderBodyColour1.i1"
		;
connectAttr "TradeJewellerBronzePowderContact.opr" "TradeJewellerBronzePowderBodyColour2.i1"
		;
connectAttr "TradeJewellerBronzePowderEdgeGauge.ocr" "TradeJewellerBronzePowderBodyColour3.i1"
		;
connectAttr "TradeJewellerBronzePowderBodyColour.o1" "TradeJewellerBronzePowderPigment.v"
		;
connectAttr "TradeJewellerBronzePowderBearing.o1" "TradeJewellerBronzePowderScatter.v"
		;
connectAttr "TradeJewellerBronzePowderPigment.oc" "TradeJewellerBronzePowder.base_color"
		;
connectAttr "TradeJewellerBronzePowderScatter.ocr" "TradeJewellerBronzePowder.specular_roughness"
		;
connectAttr "TradeJewellerBronzePowderStrike.o" "TradeJewellerBronzePowder.n";
connectAttr "TradeJewellerBronzePowderProfile.o1" "TradeJewellerBronzePowderStrike.bv"
		;
connectAttr "TradeJewellerBronzePowder.out" "TradeJewellerBronzePowderSG.ss";
connectAttr "TradeJewellerBronzePowderBenchShape.iog" "TradeJewellerBronzePowderSG.dsm"
		 -na;
connectAttr "TradeJewellerBronzePowderSG.msg" "materialInfo6.sg";
connectAttr "TradeJewellerBronzePowderProfile.o1" "TradeJewellerBronzePowderReading.i1x"
		;
connectAttr "TradeJewellerBronzePowderScatter.ocr" "TradeJewellerBronzePowderReading.i1y"
		;
connectAttr "TradeJewellerOrmoluBodyLayout.o" "TradeJewellerOrmoluBody.uv";
connectAttr "TradeJewellerOrmoluBodyLayout.ofs" "TradeJewellerOrmoluBody.fs";
connectAttr "TradeJewellerOrmoluProcessLayout.o" "TradeJewellerOrmoluProcess.uv"
		;
connectAttr "TradeJewellerOrmoluProcessLayout.ofs" "TradeJewellerOrmoluProcess.fs"
		;
connectAttr "TradeJewellerOrmoluInclusionLayout.o" "TradeJewellerOrmoluInclusion.uv"
		;
connectAttr "TradeJewellerOrmoluInclusionLayout.ofs" "TradeJewellerOrmoluInclusion.fs"
		;
connectAttr "TradeJewellerOrmoluGrainLayout.o" "TradeJewellerOrmoluGrain.uv";
connectAttr "TradeJewellerOrmoluGrainLayout.ofs" "TradeJewellerOrmoluGrain.fs";
connectAttr "TradeJewellerOrmoluEdgeChart.o" "TradeJewellerOrmoluEdge.uv";
connectAttr "TradeJewellerOrmoluEdgeChart.ofs" "TradeJewellerOrmoluEdge.fs";
connectAttr "TradeJewellerOrmoluEdge.ocr" "TradeJewellerOrmoluEdgeGauge.v";
connectAttr "TradeJewellerOrmoluBody.ocr" "TradeJewellerOrmoluPress.v";
connectAttr "TradeJewellerOrmoluImpression0.o" "TradeJewellerOrmoluImpression.i1[0]"
		;
connectAttr "TradeJewellerOrmoluImpression1.o" "TradeJewellerOrmoluImpression.i1[1]"
		;
connectAttr "TradeJewellerOrmoluImpression2.o" "TradeJewellerOrmoluImpression.i1[2]"
		;
connectAttr "TradeJewellerOrmoluBody.ocr" "TradeJewellerOrmoluImpression0.i1";
connectAttr "TradeJewellerOrmoluProcess.ocr" "TradeJewellerOrmoluImpression1.i1"
		;
connectAttr "TradeJewellerOrmoluInclusion.ocr" "TradeJewellerOrmoluImpression2.i1"
		;
connectAttr "TradeJewellerOrmoluProcess.ocr" "TradeJewellerOrmoluVent.c1r";
connectAttr "TradeJewellerOrmoluInclusion.ocr" "TradeJewellerOrmoluVent.c2r";
connectAttr "TradeJewellerOrmoluPress.ocr" "TradeJewellerOrmoluVent.b";
connectAttr "TradeJewellerOrmoluGrain.ocr" "TradeJewellerOrmoluContact.c1r";
connectAttr "TradeJewellerOrmoluEdgeGauge.ocr" "TradeJewellerOrmoluContact.c2r";
connectAttr "TradeJewellerOrmoluProcess.ocr" "TradeJewellerOrmoluContact.b";
connectAttr "TradeJewellerOrmoluBearing0.o" "TradeJewellerOrmoluBearing.i1[0]";
connectAttr "TradeJewellerOrmoluBearing1.o" "TradeJewellerOrmoluBearing.i1[1]";
connectAttr "TradeJewellerOrmoluBearing2.o" "TradeJewellerOrmoluBearing.i1[2]";
connectAttr "TradeJewellerOrmoluBearing3.o" "TradeJewellerOrmoluBearing.i1[3]";
connectAttr "TradeJewellerOrmoluImpression.o1" "TradeJewellerOrmoluBearing0.i1";
connectAttr "TradeJewellerOrmoluContact.opr" "TradeJewellerOrmoluBearing1.i1";
connectAttr "TradeJewellerOrmoluEdgeGauge.ocr" "TradeJewellerOrmoluBearing2.i1";
connectAttr "TradeJewellerOrmoluInclusion.ocr" "TradeJewellerOrmoluBearing3.i1";
connectAttr "TradeJewellerOrmoluProfile0.o" "TradeJewellerOrmoluProfile.i1[0]";
connectAttr "TradeJewellerOrmoluProfile1.o" "TradeJewellerOrmoluProfile.i1[1]";
connectAttr "TradeJewellerOrmoluProfile2.o" "TradeJewellerOrmoluProfile.i1[2]";
connectAttr "TradeJewellerOrmoluImpression.o1" "TradeJewellerOrmoluProfile0.i1";
connectAttr "TradeJewellerOrmoluContact.opr" "TradeJewellerOrmoluProfile1.i1";
connectAttr "TradeJewellerOrmoluGrain.ocr" "TradeJewellerOrmoluProfile2.i1";
connectAttr "TradeJewellerOrmoluBodyColour0.o" "TradeJewellerOrmoluBodyColour.i1[0]"
		;
connectAttr "TradeJewellerOrmoluBodyColour1.o" "TradeJewellerOrmoluBodyColour.i1[1]"
		;
connectAttr "TradeJewellerOrmoluBodyColour2.o" "TradeJewellerOrmoluBodyColour.i1[2]"
		;
connectAttr "TradeJewellerOrmoluBodyColour3.o" "TradeJewellerOrmoluBodyColour.i1[3]"
		;
connectAttr "TradeJewellerOrmoluVent.opr" "TradeJewellerOrmoluBodyColour0.i1";
connectAttr "TradeJewellerOrmoluProcess.ocr" "TradeJewellerOrmoluBodyColour1.i1"
		;
connectAttr "TradeJewellerOrmoluContact.opr" "TradeJewellerOrmoluBodyColour2.i1"
		;
connectAttr "TradeJewellerOrmoluEdgeGauge.ocr" "TradeJewellerOrmoluBodyColour3.i1"
		;
connectAttr "TradeJewellerOrmoluBodyColour.o1" "TradeJewellerOrmoluPigment.v";
connectAttr "TradeJewellerOrmoluBearing.o1" "TradeJewellerOrmoluScatter.v";
connectAttr "TradeJewellerOrmoluPigment.oc" "TradeJewellerOrmolu.base_color";
connectAttr "TradeJewellerOrmoluScatter.ocr" "TradeJewellerOrmolu.specular_roughness"
		;
connectAttr "TradeJewellerOrmoluStrike.o" "TradeJewellerOrmolu.n";
connectAttr "TradeJewellerOrmoluProfile.o1" "TradeJewellerOrmoluStrike.bv";
connectAttr "TradeJewellerOrmolu.out" "TradeJewellerOrmoluSG.ss";
connectAttr "TradeJewellerOrmoluBenchShape.iog" "TradeJewellerOrmoluSG.dsm" -na;
connectAttr "TradeJewellerOrmoluSG.msg" "materialInfo7.sg";
connectAttr "TradeJewellerOrmoluProfile.o1" "TradeJewellerOrmoluReading.i1x";
connectAttr "TradeJewellerOrmoluScatter.ocr" "TradeJewellerOrmoluReading.i1y";
connectAttr "TradeJewellerEngravedBrassBodyLayout.o" "TradeJewellerEngravedBrassBody.uv"
		;
connectAttr "TradeJewellerEngravedBrassBodyLayout.ofs" "TradeJewellerEngravedBrassBody.fs"
		;
connectAttr "TradeJewellerEngravedBrassProcessLayout.o" "TradeJewellerEngravedBrassProcess.uv"
		;
connectAttr "TradeJewellerEngravedBrassProcessLayout.ofs" "TradeJewellerEngravedBrassProcess.fs"
		;
connectAttr "TradeJewellerEngravedBrassInclusionLayout.o" "TradeJewellerEngravedBrassInclusion.uv"
		;
connectAttr "TradeJewellerEngravedBrassInclusionLayout.ofs" "TradeJewellerEngravedBrassInclusion.fs"
		;
connectAttr "TradeJewellerEngravedBrassGrainLayout.o" "TradeJewellerEngravedBrassGrain.uv"
		;
connectAttr "TradeJewellerEngravedBrassGrainLayout.ofs" "TradeJewellerEngravedBrassGrain.fs"
		;
connectAttr "TradeJewellerEngravedBrassEdgeLayout.o" "TradeJewellerEngravedBrassEdge.uv"
		;
connectAttr "TradeJewellerEngravedBrassEdgeLayout.ofs" "TradeJewellerEngravedBrassEdge.fs"
		;
connectAttr "TradeJewellerEngravedBrassProcess.ocr" "TradeJewellerEngravedBrassPolisher.v"
		;
connectAttr "TradeJewellerEngravedBrassFacet0.o" "TradeJewellerEngravedBrassFacet.i1[0]"
		;
connectAttr "TradeJewellerEngravedBrassFacet1.o" "TradeJewellerEngravedBrassFacet.i1[1]"
		;
connectAttr "TradeJewellerEngravedBrassFacet2.o" "TradeJewellerEngravedBrassFacet.i1[2]"
		;
connectAttr "TradeJewellerEngravedBrassBody.ocr" "TradeJewellerEngravedBrassFacet0.i1"
		;
connectAttr "TradeJewellerEngravedBrassPolisher.ocr" "TradeJewellerEngravedBrassFacet1.i1"
		;
connectAttr "TradeJewellerEngravedBrassInclusion.ocr" "TradeJewellerEngravedBrassFacet2.i1"
		;
connectAttr "TradeJewellerEngravedBrassPolisher.ocr" "TradeJewellerEngravedBrassGleam.c1r"
		;
connectAttr "TradeJewellerEngravedBrassInclusion.ocr" "TradeJewellerEngravedBrassGleam.c2r"
		;
connectAttr "TradeJewellerEngravedBrassBody.ocr" "TradeJewellerEngravedBrassGleam.b"
		;
connectAttr "TradeJewellerEngravedBrassGrain.ocr" "TradeJewellerEngravedBrassContact.c1r"
		;
connectAttr "TradeJewellerEngravedBrassEdge.ocr" "TradeJewellerEngravedBrassContact.c2r"
		;
connectAttr "TradeJewellerEngravedBrassProcess.ocr" "TradeJewellerEngravedBrassContact.b"
		;
connectAttr "TradeJewellerEngravedBrassBearing0.o" "TradeJewellerEngravedBrassBearing.i1[0]"
		;
connectAttr "TradeJewellerEngravedBrassBearing1.o" "TradeJewellerEngravedBrassBearing.i1[1]"
		;
connectAttr "TradeJewellerEngravedBrassBearing2.o" "TradeJewellerEngravedBrassBearing.i1[2]"
		;
connectAttr "TradeJewellerEngravedBrassBearing3.o" "TradeJewellerEngravedBrassBearing.i1[3]"
		;
connectAttr "TradeJewellerEngravedBrassFacet.o1" "TradeJewellerEngravedBrassBearing0.i1"
		;
connectAttr "TradeJewellerEngravedBrassContact.opr" "TradeJewellerEngravedBrassBearing1.i1"
		;
connectAttr "TradeJewellerEngravedBrassEdge.ocr" "TradeJewellerEngravedBrassBearing2.i1"
		;
connectAttr "TradeJewellerEngravedBrassInclusion.ocr" "TradeJewellerEngravedBrassBearing3.i1"
		;
connectAttr "TradeJewellerEngravedBrassProfile0.o" "TradeJewellerEngravedBrassProfile.i1[0]"
		;
connectAttr "TradeJewellerEngravedBrassProfile1.o" "TradeJewellerEngravedBrassProfile.i1[1]"
		;
connectAttr "TradeJewellerEngravedBrassProfile2.o" "TradeJewellerEngravedBrassProfile.i1[2]"
		;
connectAttr "TradeJewellerEngravedBrassFacet.o1" "TradeJewellerEngravedBrassProfile0.i1"
		;
connectAttr "TradeJewellerEngravedBrassContact.opr" "TradeJewellerEngravedBrassProfile1.i1"
		;
connectAttr "TradeJewellerEngravedBrassGrain.ocr" "TradeJewellerEngravedBrassProfile2.i1"
		;
connectAttr "TradeJewellerEngravedBrassBodyColour0.o" "TradeJewellerEngravedBrassBodyColour.i1[0]"
		;
connectAttr "TradeJewellerEngravedBrassBodyColour1.o" "TradeJewellerEngravedBrassBodyColour.i1[1]"
		;
connectAttr "TradeJewellerEngravedBrassBodyColour2.o" "TradeJewellerEngravedBrassBodyColour.i1[2]"
		;
connectAttr "TradeJewellerEngravedBrassBodyColour3.o" "TradeJewellerEngravedBrassBodyColour.i1[3]"
		;
connectAttr "TradeJewellerEngravedBrassGleam.opr" "TradeJewellerEngravedBrassBodyColour0.i1"
		;
connectAttr "TradeJewellerEngravedBrassProcess.ocr" "TradeJewellerEngravedBrassBodyColour1.i1"
		;
connectAttr "TradeJewellerEngravedBrassContact.opr" "TradeJewellerEngravedBrassBodyColour2.i1"
		;
connectAttr "TradeJewellerEngravedBrassEdge.ocr" "TradeJewellerEngravedBrassBodyColour3.i1"
		;
connectAttr "TradeJewellerEngravedBrassBodyColour.o1" "TradeJewellerEngravedBrassPigment.v"
		;
connectAttr "TradeJewellerEngravedBrassBearing.o1" "TradeJewellerEngravedBrassScatter.v"
		;
connectAttr "TradeJewellerEngravedBrassPigment.oc" "TradeJewellerEngravedBrass.base_color"
		;
connectAttr "TradeJewellerEngravedBrassScatter.ocr" "TradeJewellerEngravedBrass.specular_roughness"
		;
connectAttr "TradeJewellerEngravedBrassStrike.o" "TradeJewellerEngravedBrass.n";
connectAttr "TradeJewellerEngravedBrassProfile.o1" "TradeJewellerEngravedBrassStrike.bv"
		;
connectAttr "TradeJewellerEngravedBrass.out" "TradeJewellerEngravedBrassSG.ss";
connectAttr "TradeJewellerEngravedBrassBenchShape.iog" "TradeJewellerEngravedBrassSG.dsm"
		 -na;
connectAttr "TradeJewellerEngravedBrassSG.msg" "materialInfo8.sg";
connectAttr "TradeJewellerEngravedBrassProfile.o1" "TradeJewellerEngravedBrassReading.i1x"
		;
connectAttr "TradeJewellerEngravedBrassScatter.ocr" "TradeJewellerEngravedBrassReading.i1y"
		;
connectAttr "TradeJewellerDamascenedSteelBodyLayout.o" "TradeJewellerDamascenedSteelBody.uv"
		;
connectAttr "TradeJewellerDamascenedSteelBodyLayout.ofs" "TradeJewellerDamascenedSteelBody.fs"
		;
connectAttr "TradeJewellerDamascenedSteelProcessLayout.o" "TradeJewellerDamascenedSteelProcess.uv"
		;
connectAttr "TradeJewellerDamascenedSteelProcessLayout.ofs" "TradeJewellerDamascenedSteelProcess.fs"
		;
connectAttr "TradeJewellerDamascenedSteelInclusionChart.o" "TradeJewellerDamascenedSteelInclusion.uv"
		;
connectAttr "TradeJewellerDamascenedSteelInclusionChart.ofs" "TradeJewellerDamascenedSteelInclusion.fs"
		;
connectAttr "TradeJewellerDamascenedSteelInclusion.ocr" "TradeJewellerDamascenedSteelInclusionGauge.v"
		;
connectAttr "TradeJewellerDamascenedSteelGrainLayout.o" "TradeJewellerDamascenedSteelGrain.uv"
		;
connectAttr "TradeJewellerDamascenedSteelGrainLayout.ofs" "TradeJewellerDamascenedSteelGrain.fs"
		;
connectAttr "TradeJewellerDamascenedSteelEdgeLayout.o" "TradeJewellerDamascenedSteelEdge.uv"
		;
connectAttr "TradeJewellerDamascenedSteelEdgeLayout.ofs" "TradeJewellerDamascenedSteelEdge.fs"
		;
connectAttr "TradeJewellerDamascenedSteelBody.ocr" "TradeJewellerDamascenedSteelKeyway.v"
		;
connectAttr "TradeJewellerDamascenedSteelDam0.o" "TradeJewellerDamascenedSteelDam.i1[0]"
		;
connectAttr "TradeJewellerDamascenedSteelDam1.o" "TradeJewellerDamascenedSteelDam.i1[1]"
		;
connectAttr "TradeJewellerDamascenedSteelDam2.o" "TradeJewellerDamascenedSteelDam.i1[2]"
		;
connectAttr "TradeJewellerDamascenedSteelBody.ocr" "TradeJewellerDamascenedSteelDam0.i1"
		;
connectAttr "TradeJewellerDamascenedSteelProcess.ocr" "TradeJewellerDamascenedSteelDam1.i1"
		;
connectAttr "TradeJewellerDamascenedSteelInclusionGauge.ocr" "TradeJewellerDamascenedSteelDam2.i1"
		;
connectAttr "TradeJewellerDamascenedSteelProcess.ocr" "TradeJewellerDamascenedSteelSet.c1r"
		;
connectAttr "TradeJewellerDamascenedSteelInclusionGauge.ocr" "TradeJewellerDamascenedSteelSet.c2r"
		;
connectAttr "TradeJewellerDamascenedSteelKeyway.ocr" "TradeJewellerDamascenedSteelSet.b"
		;
connectAttr "TradeJewellerDamascenedSteelGrain.ocr" "TradeJewellerDamascenedSteelContact.c1r"
		;
connectAttr "TradeJewellerDamascenedSteelEdge.ocr" "TradeJewellerDamascenedSteelContact.c2r"
		;
connectAttr "TradeJewellerDamascenedSteelProcess.ocr" "TradeJewellerDamascenedSteelContact.b"
		;
connectAttr "TradeJewellerDamascenedSteelBearing0.o" "TradeJewellerDamascenedSteelBearing.i1[0]"
		;
connectAttr "TradeJewellerDamascenedSteelBearing1.o" "TradeJewellerDamascenedSteelBearing.i1[1]"
		;
connectAttr "TradeJewellerDamascenedSteelBearing2.o" "TradeJewellerDamascenedSteelBearing.i1[2]"
		;
connectAttr "TradeJewellerDamascenedSteelBearing3.o" "TradeJewellerDamascenedSteelBearing.i1[3]"
		;
connectAttr "TradeJewellerDamascenedSteelDam.o1" "TradeJewellerDamascenedSteelBearing0.i1"
		;
connectAttr "TradeJewellerDamascenedSteelContact.opr" "TradeJewellerDamascenedSteelBearing1.i1"
		;
connectAttr "TradeJewellerDamascenedSteelEdge.ocr" "TradeJewellerDamascenedSteelBearing2.i1"
		;
connectAttr "TradeJewellerDamascenedSteelInclusionGauge.ocr" "TradeJewellerDamascenedSteelBearing3.i1"
		;
connectAttr "TradeJewellerDamascenedSteelProfile0.o" "TradeJewellerDamascenedSteelProfile.i1[0]"
		;
connectAttr "TradeJewellerDamascenedSteelProfile1.o" "TradeJewellerDamascenedSteelProfile.i1[1]"
		;
connectAttr "TradeJewellerDamascenedSteelProfile2.o" "TradeJewellerDamascenedSteelProfile.i1[2]"
		;
connectAttr "TradeJewellerDamascenedSteelDam.o1" "TradeJewellerDamascenedSteelProfile0.i1"
		;
connectAttr "TradeJewellerDamascenedSteelContact.opr" "TradeJewellerDamascenedSteelProfile1.i1"
		;
connectAttr "TradeJewellerDamascenedSteelGrain.ocr" "TradeJewellerDamascenedSteelProfile2.i1"
		;
connectAttr "TradeJewellerDamascenedSteelBodyColour0.o" "TradeJewellerDamascenedSteelBodyColour.i1[0]"
		;
connectAttr "TradeJewellerDamascenedSteelBodyColour1.o" "TradeJewellerDamascenedSteelBodyColour.i1[1]"
		;
connectAttr "TradeJewellerDamascenedSteelBodyColour2.o" "TradeJewellerDamascenedSteelBodyColour.i1[2]"
		;
connectAttr "TradeJewellerDamascenedSteelBodyColour3.o" "TradeJewellerDamascenedSteelBodyColour.i1[3]"
		;
connectAttr "TradeJewellerDamascenedSteelSet.opr" "TradeJewellerDamascenedSteelBodyColour0.i1"
		;
connectAttr "TradeJewellerDamascenedSteelProcess.ocr" "TradeJewellerDamascenedSteelBodyColour1.i1"
		;
connectAttr "TradeJewellerDamascenedSteelContact.opr" "TradeJewellerDamascenedSteelBodyColour2.i1"
		;
connectAttr "TradeJewellerDamascenedSteelEdge.ocr" "TradeJewellerDamascenedSteelBodyColour3.i1"
		;
connectAttr "TradeJewellerDamascenedSteelBodyColour.o1" "TradeJewellerDamascenedSteelPigment.v"
		;
connectAttr "TradeJewellerDamascenedSteelBearing.o1" "TradeJewellerDamascenedSteelScatter.v"
		;
connectAttr "TradeJewellerDamascenedSteelPigment.oc" "TradeJewellerDamascenedSteel.base_color"
		;
connectAttr "TradeJewellerDamascenedSteelScatter.ocr" "TradeJewellerDamascenedSteel.specular_roughness"
		;
connectAttr "TradeJewellerDamascenedSteelStrike.o" "TradeJewellerDamascenedSteel.n"
		;
connectAttr "TradeJewellerDamascenedSteelProfile.o1" "TradeJewellerDamascenedSteelStrike.bv"
		;
connectAttr "TradeJewellerDamascenedSteel.out" "TradeJewellerDamascenedSteelSG.ss"
		;
connectAttr "TradeJewellerDamascenedSteelBenchShape.iog" "TradeJewellerDamascenedSteelSG.dsm"
		 -na;
connectAttr "TradeJewellerDamascenedSteelSG.msg" "materialInfo9.sg";
connectAttr "TradeJewellerDamascenedSteelProfile.o1" "TradeJewellerDamascenedSteelReading.i1x"
		;
connectAttr "TradeJewellerDamascenedSteelScatter.ocr" "TradeJewellerDamascenedSteelReading.i1y"
		;
connectAttr "TradeJewellerPolishedNickelBodyLayout.o" "TradeJewellerPolishedNickelBody.uv"
		;
connectAttr "TradeJewellerPolishedNickelBodyLayout.ofs" "TradeJewellerPolishedNickelBody.fs"
		;
connectAttr "TradeJewellerPolishedNickelProcessLayout.o" "TradeJewellerPolishedNickelProcess.uv"
		;
connectAttr "TradeJewellerPolishedNickelProcessLayout.ofs" "TradeJewellerPolishedNickelProcess.fs"
		;
connectAttr "TradeJewellerPolishedNickelInclusionChart.o" "TradeJewellerPolishedNickelInclusion.uv"
		;
connectAttr "TradeJewellerPolishedNickelInclusionChart.ofs" "TradeJewellerPolishedNickelInclusion.fs"
		;
connectAttr "TradeJewellerPolishedNickelInclusion.ocr" "TradeJewellerPolishedNickelInclusionGauge.v"
		;
connectAttr "TradeJewellerPolishedNickelGrainLayout.o" "TradeJewellerPolishedNickelGrain.uv"
		;
connectAttr "TradeJewellerPolishedNickelGrainLayout.ofs" "TradeJewellerPolishedNickelGrain.fs"
		;
connectAttr "TradeJewellerPolishedNickelEdgeChart.o" "TradeJewellerPolishedNickelEdge.uv"
		;
connectAttr "TradeJewellerPolishedNickelEdgeChart.ofs" "TradeJewellerPolishedNickelEdge.fs"
		;
connectAttr "TradeJewellerPolishedNickelEdge.ocr" "TradeJewellerPolishedNickelEdgeGauge.v"
		;
connectAttr "TradeJewellerPolishedNickelProcess.ocr" "TradeJewellerPolishedNickelPolisher.v"
		;
connectAttr "TradeJewellerPolishedNickelFacet0.o" "TradeJewellerPolishedNickelFacet.i1[0]"
		;
connectAttr "TradeJewellerPolishedNickelFacet1.o" "TradeJewellerPolishedNickelFacet.i1[1]"
		;
connectAttr "TradeJewellerPolishedNickelFacet2.o" "TradeJewellerPolishedNickelFacet.i1[2]"
		;
connectAttr "TradeJewellerPolishedNickelBody.ocr" "TradeJewellerPolishedNickelFacet0.i1"
		;
connectAttr "TradeJewellerPolishedNickelPolisher.ocr" "TradeJewellerPolishedNickelFacet1.i1"
		;
connectAttr "TradeJewellerPolishedNickelInclusionGauge.ocr" "TradeJewellerPolishedNickelFacet2.i1"
		;
connectAttr "TradeJewellerPolishedNickelPolisher.ocr" "TradeJewellerPolishedNickelGleam.c1r"
		;
connectAttr "TradeJewellerPolishedNickelInclusionGauge.ocr" "TradeJewellerPolishedNickelGleam.c2r"
		;
connectAttr "TradeJewellerPolishedNickelBody.ocr" "TradeJewellerPolishedNickelGleam.b"
		;
connectAttr "TradeJewellerPolishedNickelGrain.ocr" "TradeJewellerPolishedNickelContact.c1r"
		;
connectAttr "TradeJewellerPolishedNickelEdgeGauge.ocr" "TradeJewellerPolishedNickelContact.c2r"
		;
connectAttr "TradeJewellerPolishedNickelProcess.ocr" "TradeJewellerPolishedNickelContact.b"
		;
connectAttr "TradeJewellerPolishedNickelBearing0.o" "TradeJewellerPolishedNickelBearing.i1[0]"
		;
connectAttr "TradeJewellerPolishedNickelBearing1.o" "TradeJewellerPolishedNickelBearing.i1[1]"
		;
connectAttr "TradeJewellerPolishedNickelBearing2.o" "TradeJewellerPolishedNickelBearing.i1[2]"
		;
connectAttr "TradeJewellerPolishedNickelBearing3.o" "TradeJewellerPolishedNickelBearing.i1[3]"
		;
connectAttr "TradeJewellerPolishedNickelFacet.o1" "TradeJewellerPolishedNickelBearing0.i1"
		;
connectAttr "TradeJewellerPolishedNickelContact.opr" "TradeJewellerPolishedNickelBearing1.i1"
		;
connectAttr "TradeJewellerPolishedNickelEdgeGauge.ocr" "TradeJewellerPolishedNickelBearing2.i1"
		;
connectAttr "TradeJewellerPolishedNickelInclusionGauge.ocr" "TradeJewellerPolishedNickelBearing3.i1"
		;
connectAttr "TradeJewellerPolishedNickelProfile0.o" "TradeJewellerPolishedNickelProfile.i1[0]"
		;
connectAttr "TradeJewellerPolishedNickelProfile1.o" "TradeJewellerPolishedNickelProfile.i1[1]"
		;
connectAttr "TradeJewellerPolishedNickelProfile2.o" "TradeJewellerPolishedNickelProfile.i1[2]"
		;
connectAttr "TradeJewellerPolishedNickelFacet.o1" "TradeJewellerPolishedNickelProfile0.i1"
		;
connectAttr "TradeJewellerPolishedNickelContact.opr" "TradeJewellerPolishedNickelProfile1.i1"
		;
connectAttr "TradeJewellerPolishedNickelGrain.ocr" "TradeJewellerPolishedNickelProfile2.i1"
		;
connectAttr "TradeJewellerPolishedNickelBodyColour0.o" "TradeJewellerPolishedNickelBodyColour.i1[0]"
		;
connectAttr "TradeJewellerPolishedNickelBodyColour1.o" "TradeJewellerPolishedNickelBodyColour.i1[1]"
		;
connectAttr "TradeJewellerPolishedNickelBodyColour2.o" "TradeJewellerPolishedNickelBodyColour.i1[2]"
		;
connectAttr "TradeJewellerPolishedNickelBodyColour3.o" "TradeJewellerPolishedNickelBodyColour.i1[3]"
		;
connectAttr "TradeJewellerPolishedNickelGleam.opr" "TradeJewellerPolishedNickelBodyColour0.i1"
		;
connectAttr "TradeJewellerPolishedNickelProcess.ocr" "TradeJewellerPolishedNickelBodyColour1.i1"
		;
connectAttr "TradeJewellerPolishedNickelContact.opr" "TradeJewellerPolishedNickelBodyColour2.i1"
		;
connectAttr "TradeJewellerPolishedNickelEdgeGauge.ocr" "TradeJewellerPolishedNickelBodyColour3.i1"
		;
connectAttr "TradeJewellerPolishedNickelBodyColour.o1" "TradeJewellerPolishedNickelPigment.v"
		;
connectAttr "TradeJewellerPolishedNickelBearing.o1" "TradeJewellerPolishedNickelScatter.v"
		;
connectAttr "TradeJewellerPolishedNickelPigment.oc" "TradeJewellerPolishedNickel.base_color"
		;
connectAttr "TradeJewellerPolishedNickelScatter.ocr" "TradeJewellerPolishedNickel.specular_roughness"
		;
connectAttr "TradeJewellerPolishedNickelStrike.o" "TradeJewellerPolishedNickel.n"
		;
connectAttr "TradeJewellerPolishedNickelProfile.o1" "TradeJewellerPolishedNickelStrike.bv"
		;
connectAttr "TradeJewellerPolishedNickel.out" "TradeJewellerPolishedNickelSG.ss"
		;
connectAttr "TradeJewellerPolishedNickelBenchShape.iog" "TradeJewellerPolishedNickelSG.dsm"
		 -na;
connectAttr "TradeJewellerPolishedNickelSG.msg" "materialInfo10.sg";
connectAttr "TradeJewellerPolishedNickelProfile.o1" "TradeJewellerPolishedNickelReading.i1x"
		;
connectAttr "TradeJewellerPolishedNickelScatter.ocr" "TradeJewellerPolishedNickelReading.i1y"
		;
connectAttr "TradeJewellerGildedCopperWireBodyLayout.o" "TradeJewellerGildedCopperWireBody.uv"
		;
connectAttr "TradeJewellerGildedCopperWireBodyLayout.ofs" "TradeJewellerGildedCopperWireBody.fs"
		;
connectAttr "TradeJewellerGildedCopperWireProcessLayout.o" "TradeJewellerGildedCopperWireProcess.uv"
		;
connectAttr "TradeJewellerGildedCopperWireProcessLayout.ofs" "TradeJewellerGildedCopperWireProcess.fs"
		;
connectAttr "TradeJewellerGildedCopperWireInclusionChart.o" "TradeJewellerGildedCopperWireInclusion.uv"
		;
connectAttr "TradeJewellerGildedCopperWireInclusionChart.ofs" "TradeJewellerGildedCopperWireInclusion.fs"
		;
connectAttr "TradeJewellerGildedCopperWireInclusion.ocr" "TradeJewellerGildedCopperWireInclusionGauge.v"
		;
connectAttr "TradeJewellerGildedCopperWireGrainLayout.o" "TradeJewellerGildedCopperWireGrain.uv"
		;
connectAttr "TradeJewellerGildedCopperWireGrainLayout.ofs" "TradeJewellerGildedCopperWireGrain.fs"
		;
connectAttr "TradeJewellerGildedCopperWireEdgeLayout.o" "TradeJewellerGildedCopperWireEdge.uv"
		;
connectAttr "TradeJewellerGildedCopperWireEdgeLayout.ofs" "TradeJewellerGildedCopperWireEdge.fs"
		;
connectAttr "TradeJewellerGildedCopperWireDraw0.o" "TradeJewellerGildedCopperWireDraw.i1[0]"
		;
connectAttr "TradeJewellerGildedCopperWireDraw1.o" "TradeJewellerGildedCopperWireDraw.i1[1]"
		;
connectAttr "TradeJewellerGildedCopperWireProcess.ocr" "TradeJewellerGildedCopperWireDraw0.i1"
		;
connectAttr "TradeJewellerGildedCopperWireBody.ocr" "TradeJewellerGildedCopperWireDraw1.i1"
		;
connectAttr "TradeJewellerGildedCopperWireDraw.o1" "TradeJewellerGildedCopperWireRoller.c1r"
		;
connectAttr "TradeJewellerGildedCopperWireInclusionGauge.ocr" "TradeJewellerGildedCopperWireRoller.c2r"
		;
connectAttr "TradeJewellerGildedCopperWireBody.ocr" "TradeJewellerGildedCopperWireRoller.b"
		;
connectAttr "TradeJewellerGildedCopperWireRibbon0.o" "TradeJewellerGildedCopperWireRibbon.i1[0]"
		;
connectAttr "TradeJewellerGildedCopperWireRibbon1.o" "TradeJewellerGildedCopperWireRibbon.i1[1]"
		;
connectAttr "TradeJewellerGildedCopperWireRibbon2.o" "TradeJewellerGildedCopperWireRibbon.i1[2]"
		;
connectAttr "TradeJewellerGildedCopperWireBody.ocr" "TradeJewellerGildedCopperWireRibbon0.i1"
		;
connectAttr "TradeJewellerGildedCopperWireDraw.o1" "TradeJewellerGildedCopperWireRibbon1.i1"
		;
connectAttr "TradeJewellerGildedCopperWireInclusionGauge.ocr" "TradeJewellerGildedCopperWireRibbon2.i1"
		;
connectAttr "TradeJewellerGildedCopperWireGrain.ocr" "TradeJewellerGildedCopperWireContact.c1r"
		;
connectAttr "TradeJewellerGildedCopperWireEdge.ocr" "TradeJewellerGildedCopperWireContact.c2r"
		;
connectAttr "TradeJewellerGildedCopperWireProcess.ocr" "TradeJewellerGildedCopperWireContact.b"
		;
connectAttr "TradeJewellerGildedCopperWireBearing0.o" "TradeJewellerGildedCopperWireBearing.i1[0]"
		;
connectAttr "TradeJewellerGildedCopperWireBearing1.o" "TradeJewellerGildedCopperWireBearing.i1[1]"
		;
connectAttr "TradeJewellerGildedCopperWireBearing2.o" "TradeJewellerGildedCopperWireBearing.i1[2]"
		;
connectAttr "TradeJewellerGildedCopperWireBearing3.o" "TradeJewellerGildedCopperWireBearing.i1[3]"
		;
connectAttr "TradeJewellerGildedCopperWireRoller.opr" "TradeJewellerGildedCopperWireBearing0.i1"
		;
connectAttr "TradeJewellerGildedCopperWireContact.opr" "TradeJewellerGildedCopperWireBearing1.i1"
		;
connectAttr "TradeJewellerGildedCopperWireEdge.ocr" "TradeJewellerGildedCopperWireBearing2.i1"
		;
connectAttr "TradeJewellerGildedCopperWireInclusionGauge.ocr" "TradeJewellerGildedCopperWireBearing3.i1"
		;
connectAttr "TradeJewellerGildedCopperWireProfile0.o" "TradeJewellerGildedCopperWireProfile.i1[0]"
		;
connectAttr "TradeJewellerGildedCopperWireProfile1.o" "TradeJewellerGildedCopperWireProfile.i1[1]"
		;
connectAttr "TradeJewellerGildedCopperWireProfile2.o" "TradeJewellerGildedCopperWireProfile.i1[2]"
		;
connectAttr "TradeJewellerGildedCopperWireRoller.opr" "TradeJewellerGildedCopperWireProfile0.i1"
		;
connectAttr "TradeJewellerGildedCopperWireContact.opr" "TradeJewellerGildedCopperWireProfile1.i1"
		;
connectAttr "TradeJewellerGildedCopperWireGrain.ocr" "TradeJewellerGildedCopperWireProfile2.i1"
		;
connectAttr "TradeJewellerGildedCopperWireBodyColour0.o" "TradeJewellerGildedCopperWireBodyColour.i1[0]"
		;
connectAttr "TradeJewellerGildedCopperWireBodyColour1.o" "TradeJewellerGildedCopperWireBodyColour.i1[1]"
		;
connectAttr "TradeJewellerGildedCopperWireBodyColour2.o" "TradeJewellerGildedCopperWireBodyColour.i1[2]"
		;
connectAttr "TradeJewellerGildedCopperWireBodyColour3.o" "TradeJewellerGildedCopperWireBodyColour.i1[3]"
		;
connectAttr "TradeJewellerGildedCopperWireRibbon.o1" "TradeJewellerGildedCopperWireBodyColour0.i1"
		;
connectAttr "TradeJewellerGildedCopperWireProcess.ocr" "TradeJewellerGildedCopperWireBodyColour1.i1"
		;
connectAttr "TradeJewellerGildedCopperWireContact.opr" "TradeJewellerGildedCopperWireBodyColour2.i1"
		;
connectAttr "TradeJewellerGildedCopperWireEdge.ocr" "TradeJewellerGildedCopperWireBodyColour3.i1"
		;
connectAttr "TradeJewellerGildedCopperWireBodyColour.o1" "TradeJewellerGildedCopperWirePigment.v"
		;
connectAttr "TradeJewellerGildedCopperWireBearing.o1" "TradeJewellerGildedCopperWireScatter.v"
		;
connectAttr "TradeJewellerGildedCopperWirePigment.oc" "TradeJewellerGildedCopperWire.base_color"
		;
connectAttr "TradeJewellerGildedCopperWireScatter.ocr" "TradeJewellerGildedCopperWire.specular_roughness"
		;
connectAttr "TradeJewellerGildedCopperWireStrike.o" "TradeJewellerGildedCopperWire.n"
		;
connectAttr "TradeJewellerGildedCopperWireProfile.o1" "TradeJewellerGildedCopperWireStrike.bv"
		;
connectAttr "TradeJewellerGildedCopperWire.out" "TradeJewellerGildedCopperWireSG.ss"
		;
connectAttr "TradeJewellerGildedCopperWireBenchShape.iog" "TradeJewellerGildedCopperWireSG.dsm"
		 -na;
connectAttr "TradeJewellerGildedCopperWireSG.msg" "materialInfo11.sg";
connectAttr "TradeJewellerGildedCopperWireProfile.o1" "TradeJewellerGildedCopperWireReading.i1x"
		;
connectAttr "TradeJewellerGildedCopperWireScatter.ocr" "TradeJewellerGildedCopperWireReading.i1y"
		;
connectAttr "TradeJewellerTinFoilBodyLayout.o" "TradeJewellerTinFoilBody.uv";
connectAttr "TradeJewellerTinFoilBodyLayout.ofs" "TradeJewellerTinFoilBody.fs";
connectAttr "TradeJewellerTinFoilProcessLayout.o" "TradeJewellerTinFoilProcess.uv"
		;
connectAttr "TradeJewellerTinFoilProcessLayout.ofs" "TradeJewellerTinFoilProcess.fs"
		;
connectAttr "TradeJewellerTinFoilInclusionChart.o" "TradeJewellerTinFoilInclusion.uv"
		;
connectAttr "TradeJewellerTinFoilInclusionChart.ofs" "TradeJewellerTinFoilInclusion.fs"
		;
connectAttr "TradeJewellerTinFoilInclusion.ocr" "TradeJewellerTinFoilInclusionGauge.v"
		;
connectAttr "TradeJewellerTinFoilGrainLayout.o" "TradeJewellerTinFoilGrain.uv";
connectAttr "TradeJewellerTinFoilGrainLayout.ofs" "TradeJewellerTinFoilGrain.fs"
		;
connectAttr "TradeJewellerTinFoilEdgeChart.o" "TradeJewellerTinFoilEdge.uv";
connectAttr "TradeJewellerTinFoilEdgeChart.ofs" "TradeJewellerTinFoilEdge.fs";
connectAttr "TradeJewellerTinFoilEdge.ocr" "TradeJewellerTinFoilEdgeGauge.v";
connectAttr "TradeJewellerTinFoilBody.ocr" "TradeJewellerTinFoilContour.v";
connectAttr "TradeJewellerTinFoilContour.ocr" "TradeJewellerTinFoilPlies.c1r";
connectAttr "TradeJewellerTinFoilInclusionGauge.ocr" "TradeJewellerTinFoilPlies.c2r"
		;
connectAttr "TradeJewellerTinFoilProcess.ocr" "TradeJewellerTinFoilPlies.b";
connectAttr "TradeJewellerTinFoilStack0.o" "TradeJewellerTinFoilStack.i1[0]";
connectAttr "TradeJewellerTinFoilStack1.o" "TradeJewellerTinFoilStack.i1[1]";
connectAttr "TradeJewellerTinFoilStack2.o" "TradeJewellerTinFoilStack.i1[2]";
connectAttr "TradeJewellerTinFoilProcess.ocr" "TradeJewellerTinFoilStack0.i1";
connectAttr "TradeJewellerTinFoilContour.ocr" "TradeJewellerTinFoilStack1.i1";
connectAttr "TradeJewellerTinFoilInclusionGauge.ocr" "TradeJewellerTinFoilStack2.i1"
		;
connectAttr "TradeJewellerTinFoilGrain.ocr" "TradeJewellerTinFoilContact.c1r";
connectAttr "TradeJewellerTinFoilEdgeGauge.ocr" "TradeJewellerTinFoilContact.c2r"
		;
connectAttr "TradeJewellerTinFoilProcess.ocr" "TradeJewellerTinFoilContact.b";
connectAttr "TradeJewellerTinFoilBearing0.o" "TradeJewellerTinFoilBearing.i1[0]"
		;
connectAttr "TradeJewellerTinFoilBearing1.o" "TradeJewellerTinFoilBearing.i1[1]"
		;
connectAttr "TradeJewellerTinFoilBearing2.o" "TradeJewellerTinFoilBearing.i1[2]"
		;
connectAttr "TradeJewellerTinFoilBearing3.o" "TradeJewellerTinFoilBearing.i1[3]"
		;
connectAttr "TradeJewellerTinFoilPlies.opr" "TradeJewellerTinFoilBearing0.i1";
connectAttr "TradeJewellerTinFoilContact.opr" "TradeJewellerTinFoilBearing1.i1";
connectAttr "TradeJewellerTinFoilEdgeGauge.ocr" "TradeJewellerTinFoilBearing2.i1"
		;
connectAttr "TradeJewellerTinFoilInclusionGauge.ocr" "TradeJewellerTinFoilBearing3.i1"
		;
connectAttr "TradeJewellerTinFoilProfile0.o" "TradeJewellerTinFoilProfile.i1[0]"
		;
connectAttr "TradeJewellerTinFoilProfile1.o" "TradeJewellerTinFoilProfile.i1[1]"
		;
connectAttr "TradeJewellerTinFoilProfile2.o" "TradeJewellerTinFoilProfile.i1[2]"
		;
connectAttr "TradeJewellerTinFoilPlies.opr" "TradeJewellerTinFoilProfile0.i1";
connectAttr "TradeJewellerTinFoilContact.opr" "TradeJewellerTinFoilProfile1.i1";
connectAttr "TradeJewellerTinFoilGrain.ocr" "TradeJewellerTinFoilProfile2.i1";
connectAttr "TradeJewellerTinFoilBodyColour0.o" "TradeJewellerTinFoilBodyColour.i1[0]"
		;
connectAttr "TradeJewellerTinFoilBodyColour1.o" "TradeJewellerTinFoilBodyColour.i1[1]"
		;
connectAttr "TradeJewellerTinFoilBodyColour2.o" "TradeJewellerTinFoilBodyColour.i1[2]"
		;
connectAttr "TradeJewellerTinFoilBodyColour3.o" "TradeJewellerTinFoilBodyColour.i1[3]"
		;
connectAttr "TradeJewellerTinFoilStack.o1" "TradeJewellerTinFoilBodyColour0.i1";
connectAttr "TradeJewellerTinFoilProcess.ocr" "TradeJewellerTinFoilBodyColour1.i1"
		;
connectAttr "TradeJewellerTinFoilContact.opr" "TradeJewellerTinFoilBodyColour2.i1"
		;
connectAttr "TradeJewellerTinFoilEdgeGauge.ocr" "TradeJewellerTinFoilBodyColour3.i1"
		;
connectAttr "TradeJewellerTinFoilBodyColour.o1" "TradeJewellerTinFoilPigment.v";
connectAttr "TradeJewellerTinFoilBearing.o1" "TradeJewellerTinFoilScatter.v";
connectAttr "TradeJewellerTinFoilPigment.oc" "TradeJewellerTinFoil.base_color";
connectAttr "TradeJewellerTinFoilScatter.ocr" "TradeJewellerTinFoil.specular_roughness"
		;
connectAttr "TradeJewellerTinFoilStrike.o" "TradeJewellerTinFoil.n";
connectAttr "TradeJewellerTinFoilProfile.o1" "TradeJewellerTinFoilStrike.bv";
connectAttr "TradeJewellerTinFoil.out" "TradeJewellerTinFoilSG.ss";
connectAttr "TradeJewellerTinFoilBenchShape.iog" "TradeJewellerTinFoilSG.dsm" -na
		;
connectAttr "TradeJewellerTinFoilSG.msg" "materialInfo12.sg";
connectAttr "TradeJewellerTinFoilProfile.o1" "TradeJewellerTinFoilReading.i1x";
connectAttr "TradeJewellerTinFoilScatter.ocr" "TradeJewellerTinFoilReading.i1y";
connectAttr "TradeJewellerSilverLeafBodyLayout.o" "TradeJewellerSilverLeafBody.uv"
		;
connectAttr "TradeJewellerSilverLeafBodyLayout.ofs" "TradeJewellerSilverLeafBody.fs"
		;
connectAttr "TradeJewellerSilverLeafProcessLayout.o" "TradeJewellerSilverLeafProcess.uv"
		;
connectAttr "TradeJewellerSilverLeafProcessLayout.ofs" "TradeJewellerSilverLeafProcess.fs"
		;
connectAttr "TradeJewellerSilverLeafInclusionChart.o" "TradeJewellerSilverLeafInclusion.uv"
		;
connectAttr "TradeJewellerSilverLeafInclusionChart.ofs" "TradeJewellerSilverLeafInclusion.fs"
		;
connectAttr "TradeJewellerSilverLeafInclusion.ocr" "TradeJewellerSilverLeafInclusionGauge.v"
		;
connectAttr "TradeJewellerSilverLeafGrainLayout.o" "TradeJewellerSilverLeafGrain.uv"
		;
connectAttr "TradeJewellerSilverLeafGrainLayout.ofs" "TradeJewellerSilverLeafGrain.fs"
		;
connectAttr "TradeJewellerSilverLeafEdgeChart.o" "TradeJewellerSilverLeafEdge.uv"
		;
connectAttr "TradeJewellerSilverLeafEdgeChart.ofs" "TradeJewellerSilverLeafEdge.fs"
		;
connectAttr "TradeJewellerSilverLeafEdge.ocr" "TradeJewellerSilverLeafEdgeGauge.v"
		;
connectAttr "TradeJewellerSilverLeafProcess.ocr" "TradeJewellerSilverLeafCover.v"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat0.o" "TradeJewellerSilverLeafRaisedCoat.i1[0]"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat1.o" "TradeJewellerSilverLeafRaisedCoat.i1[1]"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat2.o" "TradeJewellerSilverLeafRaisedCoat.i1[2]"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat3.o" "TradeJewellerSilverLeafRaisedCoat.i1[3]"
		;
connectAttr "TradeJewellerSilverLeafBody.ocr" "TradeJewellerSilverLeafRaisedCoat0.i1"
		;
connectAttr "TradeJewellerSilverLeafProcess.ocr" "TradeJewellerSilverLeafRaisedCoat1.i1"
		;
connectAttr "TradeJewellerSilverLeafInclusionGauge.ocr" "TradeJewellerSilverLeafRaisedCoat2.i1"
		;
connectAttr "TradeJewellerSilverLeafCover.ocr" "TradeJewellerSilverLeafRaisedCoat3.i1"
		;
connectAttr "TradeJewellerSilverLeafInclusionGauge.ocr" "TradeJewellerSilverLeafGround.c1r"
		;
connectAttr "TradeJewellerSilverLeafBody.ocr" "TradeJewellerSilverLeafGround.c2r"
		;
connectAttr "TradeJewellerSilverLeafCover.ocr" "TradeJewellerSilverLeafGround.b"
		;
connectAttr "TradeJewellerSilverLeafGrain.ocr" "TradeJewellerSilverLeafContact.c1r"
		;
connectAttr "TradeJewellerSilverLeafEdgeGauge.ocr" "TradeJewellerSilverLeafContact.c2r"
		;
connectAttr "TradeJewellerSilverLeafProcess.ocr" "TradeJewellerSilverLeafContact.b"
		;
connectAttr "TradeJewellerSilverLeafBearing0.o" "TradeJewellerSilverLeafBearing.i1[0]"
		;
connectAttr "TradeJewellerSilverLeafBearing1.o" "TradeJewellerSilverLeafBearing.i1[1]"
		;
connectAttr "TradeJewellerSilverLeafBearing2.o" "TradeJewellerSilverLeafBearing.i1[2]"
		;
connectAttr "TradeJewellerSilverLeafBearing3.o" "TradeJewellerSilverLeafBearing.i1[3]"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat.o1" "TradeJewellerSilverLeafBearing0.i1"
		;
connectAttr "TradeJewellerSilverLeafContact.opr" "TradeJewellerSilverLeafBearing1.i1"
		;
connectAttr "TradeJewellerSilverLeafEdgeGauge.ocr" "TradeJewellerSilverLeafBearing2.i1"
		;
connectAttr "TradeJewellerSilverLeafInclusionGauge.ocr" "TradeJewellerSilverLeafBearing3.i1"
		;
connectAttr "TradeJewellerSilverLeafProfile0.o" "TradeJewellerSilverLeafProfile.i1[0]"
		;
connectAttr "TradeJewellerSilverLeafProfile1.o" "TradeJewellerSilverLeafProfile.i1[1]"
		;
connectAttr "TradeJewellerSilverLeafProfile2.o" "TradeJewellerSilverLeafProfile.i1[2]"
		;
connectAttr "TradeJewellerSilverLeafRaisedCoat.o1" "TradeJewellerSilverLeafProfile0.i1"
		;
connectAttr "TradeJewellerSilverLeafContact.opr" "TradeJewellerSilverLeafProfile1.i1"
		;
connectAttr "TradeJewellerSilverLeafGrain.ocr" "TradeJewellerSilverLeafProfile2.i1"
		;
connectAttr "TradeJewellerSilverLeafBodyColour0.o" "TradeJewellerSilverLeafBodyColour.i1[0]"
		;
connectAttr "TradeJewellerSilverLeafBodyColour1.o" "TradeJewellerSilverLeafBodyColour.i1[1]"
		;
connectAttr "TradeJewellerSilverLeafBodyColour2.o" "TradeJewellerSilverLeafBodyColour.i1[2]"
		;
connectAttr "TradeJewellerSilverLeafBodyColour3.o" "TradeJewellerSilverLeafBodyColour.i1[3]"
		;
connectAttr "TradeJewellerSilverLeafGround.opr" "TradeJewellerSilverLeafBodyColour0.i1"
		;
connectAttr "TradeJewellerSilverLeafProcess.ocr" "TradeJewellerSilverLeafBodyColour1.i1"
		;
connectAttr "TradeJewellerSilverLeafContact.opr" "TradeJewellerSilverLeafBodyColour2.i1"
		;
connectAttr "TradeJewellerSilverLeafEdgeGauge.ocr" "TradeJewellerSilverLeafBodyColour3.i1"
		;
connectAttr "TradeJewellerSilverLeafBodyColour.o1" "TradeJewellerSilverLeafPigment.v"
		;
connectAttr "TradeJewellerSilverLeafBearing.o1" "TradeJewellerSilverLeafScatter.v"
		;
connectAttr "TradeJewellerSilverLeafPigment.oc" "TradeJewellerSilverLeaf.base_color"
		;
connectAttr "TradeJewellerSilverLeafScatter.ocr" "TradeJewellerSilverLeaf.specular_roughness"
		;
connectAttr "TradeJewellerSilverLeafStrike.o" "TradeJewellerSilverLeaf.n";
connectAttr "TradeJewellerSilverLeafProfile.o1" "TradeJewellerSilverLeafStrike.bv"
		;
connectAttr "TradeJewellerSilverLeaf.out" "TradeJewellerSilverLeafSG.ss";
connectAttr "TradeJewellerSilverLeafBenchShape.iog" "TradeJewellerSilverLeafSG.dsm"
		 -na;
connectAttr "TradeJewellerSilverLeafSG.msg" "materialInfo13.sg";
connectAttr "TradeJewellerSilverLeafProfile.o1" "TradeJewellerSilverLeafReading.i1x"
		;
connectAttr "TradeJewellerSilverLeafScatter.ocr" "TradeJewellerSilverLeafReading.i1y"
		;
connectAttr "TradeJewellerEnamelledIronBodyLayout.o" "TradeJewellerEnamelledIronBody.uv"
		;
connectAttr "TradeJewellerEnamelledIronBodyLayout.ofs" "TradeJewellerEnamelledIronBody.fs"
		;
connectAttr "TradeJewellerEnamelledIronProcessLayout.o" "TradeJewellerEnamelledIronProcess.uv"
		;
connectAttr "TradeJewellerEnamelledIronProcessLayout.ofs" "TradeJewellerEnamelledIronProcess.fs"
		;
connectAttr "TradeJewellerEnamelledIronInclusionChart.o" "TradeJewellerEnamelledIronInclusion.uv"
		;
connectAttr "TradeJewellerEnamelledIronInclusionChart.ofs" "TradeJewellerEnamelledIronInclusion.fs"
		;
connectAttr "TradeJewellerEnamelledIronInclusion.ocr" "TradeJewellerEnamelledIronInclusionGauge.v"
		;
connectAttr "TradeJewellerEnamelledIronGrainChart.o" "TradeJewellerEnamelledIronGrain.uv"
		;
connectAttr "TradeJewellerEnamelledIronGrainChart.ofs" "TradeJewellerEnamelledIronGrain.fs"
		;
connectAttr "TradeJewellerEnamelledIronGrain.ocr" "TradeJewellerEnamelledIronGrainGauge.v"
		;
connectAttr "TradeJewellerEnamelledIronEdgeChart.o" "TradeJewellerEnamelledIronEdge.uv"
		;
connectAttr "TradeJewellerEnamelledIronEdgeChart.ofs" "TradeJewellerEnamelledIronEdge.fs"
		;
connectAttr "TradeJewellerEnamelledIronEdge.ocr" "TradeJewellerEnamelledIronEdgeGauge.v"
		;
connectAttr "TradeJewellerEnamelledIronInclusionGauge.ocr" "TradeJewellerEnamelledIronFrit.v"
		;
connectAttr "TradeJewellerEnamelledIronPool0.o" "TradeJewellerEnamelledIronPool.i1[0]"
		;
connectAttr "TradeJewellerEnamelledIronPool1.o" "TradeJewellerEnamelledIronPool.i1[1]"
		;
connectAttr "TradeJewellerEnamelledIronPool2.o" "TradeJewellerEnamelledIronPool.i1[2]"
		;
connectAttr "TradeJewellerEnamelledIronBody.ocr" "TradeJewellerEnamelledIronPool0.i1"
		;
connectAttr "TradeJewellerEnamelledIronProcess.ocr" "TradeJewellerEnamelledIronPool1.i1"
		;
connectAttr "TradeJewellerEnamelledIronFrit.ocr" "TradeJewellerEnamelledIronPool2.i1"
		;
connectAttr "TradeJewellerEnamelledIronBody.ocr" "TradeJewellerEnamelledIronVitrify.c1r"
		;
connectAttr "TradeJewellerEnamelledIronProcess.ocr" "TradeJewellerEnamelledIronVitrify.c2r"
		;
connectAttr "TradeJewellerEnamelledIronFrit.ocr" "TradeJewellerEnamelledIronVitrify.b"
		;
connectAttr "TradeJewellerEnamelledIronGrainGauge.ocr" "TradeJewellerEnamelledIronContact.c1r"
		;
connectAttr "TradeJewellerEnamelledIronEdgeGauge.ocr" "TradeJewellerEnamelledIronContact.c2r"
		;
connectAttr "TradeJewellerEnamelledIronProcess.ocr" "TradeJewellerEnamelledIronContact.b"
		;
connectAttr "TradeJewellerEnamelledIronBearing0.o" "TradeJewellerEnamelledIronBearing.i1[0]"
		;
connectAttr "TradeJewellerEnamelledIronBearing1.o" "TradeJewellerEnamelledIronBearing.i1[1]"
		;
connectAttr "TradeJewellerEnamelledIronBearing2.o" "TradeJewellerEnamelledIronBearing.i1[2]"
		;
connectAttr "TradeJewellerEnamelledIronBearing3.o" "TradeJewellerEnamelledIronBearing.i1[3]"
		;
connectAttr "TradeJewellerEnamelledIronPool.o1" "TradeJewellerEnamelledIronBearing0.i1"
		;
connectAttr "TradeJewellerEnamelledIronContact.opr" "TradeJewellerEnamelledIronBearing1.i1"
		;
connectAttr "TradeJewellerEnamelledIronEdgeGauge.ocr" "TradeJewellerEnamelledIronBearing2.i1"
		;
connectAttr "TradeJewellerEnamelledIronInclusionGauge.ocr" "TradeJewellerEnamelledIronBearing3.i1"
		;
connectAttr "TradeJewellerEnamelledIronProfile0.o" "TradeJewellerEnamelledIronProfile.i1[0]"
		;
connectAttr "TradeJewellerEnamelledIronProfile1.o" "TradeJewellerEnamelledIronProfile.i1[1]"
		;
connectAttr "TradeJewellerEnamelledIronProfile2.o" "TradeJewellerEnamelledIronProfile.i1[2]"
		;
connectAttr "TradeJewellerEnamelledIronPool.o1" "TradeJewellerEnamelledIronProfile0.i1"
		;
connectAttr "TradeJewellerEnamelledIronContact.opr" "TradeJewellerEnamelledIronProfile1.i1"
		;
connectAttr "TradeJewellerEnamelledIronGrainGauge.ocr" "TradeJewellerEnamelledIronProfile2.i1"
		;
connectAttr "TradeJewellerEnamelledIronBodyColour0.o" "TradeJewellerEnamelledIronBodyColour.i1[0]"
		;
connectAttr "TradeJewellerEnamelledIronBodyColour1.o" "TradeJewellerEnamelledIronBodyColour.i1[1]"
		;
connectAttr "TradeJewellerEnamelledIronBodyColour2.o" "TradeJewellerEnamelledIronBodyColour.i1[2]"
		;
connectAttr "TradeJewellerEnamelledIronBodyColour3.o" "TradeJewellerEnamelledIronBodyColour.i1[3]"
		;
connectAttr "TradeJewellerEnamelledIronVitrify.opr" "TradeJewellerEnamelledIronBodyColour0.i1"
		;
connectAttr "TradeJewellerEnamelledIronProcess.ocr" "TradeJewellerEnamelledIronBodyColour1.i1"
		;
connectAttr "TradeJewellerEnamelledIronContact.opr" "TradeJewellerEnamelledIronBodyColour2.i1"
		;
connectAttr "TradeJewellerEnamelledIronEdgeGauge.ocr" "TradeJewellerEnamelledIronBodyColour3.i1"
		;
connectAttr "TradeJewellerEnamelledIronBodyColour.o1" "TradeJewellerEnamelledIronPigment.v"
		;
connectAttr "TradeJewellerEnamelledIronBearing.o1" "TradeJewellerEnamelledIronScatter.v"
		;
connectAttr "TradeJewellerEnamelledIronPigment.oc" "TradeJewellerEnamelledIron.base_color"
		;
connectAttr "TradeJewellerEnamelledIronScatter.ocr" "TradeJewellerEnamelledIron.specular_roughness"
		;
connectAttr "TradeJewellerEnamelledIronStrike.o" "TradeJewellerEnamelledIron.n";
connectAttr "TradeJewellerEnamelledIronProfile.o1" "TradeJewellerEnamelledIronStrike.bv"
		;
connectAttr "TradeJewellerEnamelledIron.out" "TradeJewellerEnamelledIronSG.ss";
connectAttr "TradeJewellerEnamelledIronBenchShape.iog" "TradeJewellerEnamelledIronSG.dsm"
		 -na;
connectAttr "TradeJewellerEnamelledIronSG.msg" "materialInfo14.sg";
connectAttr "TradeJewellerEnamelledIronProfile.o1" "TradeJewellerEnamelledIronReading.i1x"
		;
connectAttr "TradeJewellerEnamelledIronScatter.ocr" "TradeJewellerEnamelledIronReading.i1y"
		;
connectAttr "TradeJewellerJewellersEnamelBodyLayout.o" "TradeJewellerJewellersEnamelBody.uv"
		;
connectAttr "TradeJewellerJewellersEnamelBodyLayout.ofs" "TradeJewellerJewellersEnamelBody.fs"
		;
connectAttr "TradeJewellerJewellersEnamelProcessLayout.o" "TradeJewellerJewellersEnamelProcess.uv"
		;
connectAttr "TradeJewellerJewellersEnamelProcessLayout.ofs" "TradeJewellerJewellersEnamelProcess.fs"
		;
connectAttr "TradeJewellerJewellersEnamelInclusionChart.o" "TradeJewellerJewellersEnamelInclusion.uv"
		;
connectAttr "TradeJewellerJewellersEnamelInclusionChart.ofs" "TradeJewellerJewellersEnamelInclusion.fs"
		;
connectAttr "TradeJewellerJewellersEnamelInclusion.ocr" "TradeJewellerJewellersEnamelInclusionGauge.v"
		;
connectAttr "TradeJewellerJewellersEnamelGrainLayout.o" "TradeJewellerJewellersEnamelGrain.uv"
		;
connectAttr "TradeJewellerJewellersEnamelGrainLayout.ofs" "TradeJewellerJewellersEnamelGrain.fs"
		;
connectAttr "TradeJewellerJewellersEnamelEdgeChart.o" "TradeJewellerJewellersEnamelEdge.uv"
		;
connectAttr "TradeJewellerJewellersEnamelEdgeChart.ofs" "TradeJewellerJewellersEnamelEdge.fs"
		;
connectAttr "TradeJewellerJewellersEnamelEdge.ocr" "TradeJewellerJewellersEnamelEdgeGauge.v"
		;
connectAttr "TradeJewellerJewellersEnamelInclusionGauge.ocr" "TradeJewellerJewellersEnamelFrit.v"
		;
connectAttr "TradeJewellerJewellersEnamelPool0.o" "TradeJewellerJewellersEnamelPool.i1[0]"
		;
connectAttr "TradeJewellerJewellersEnamelPool1.o" "TradeJewellerJewellersEnamelPool.i1[1]"
		;
connectAttr "TradeJewellerJewellersEnamelPool2.o" "TradeJewellerJewellersEnamelPool.i1[2]"
		;
connectAttr "TradeJewellerJewellersEnamelBody.ocr" "TradeJewellerJewellersEnamelPool0.i1"
		;
connectAttr "TradeJewellerJewellersEnamelProcess.ocr" "TradeJewellerJewellersEnamelPool1.i1"
		;
connectAttr "TradeJewellerJewellersEnamelFrit.ocr" "TradeJewellerJewellersEnamelPool2.i1"
		;
connectAttr "TradeJewellerJewellersEnamelBody.ocr" "TradeJewellerJewellersEnamelVitrify.c1r"
		;
connectAttr "TradeJewellerJewellersEnamelProcess.ocr" "TradeJewellerJewellersEnamelVitrify.c2r"
		;
connectAttr "TradeJewellerJewellersEnamelFrit.ocr" "TradeJewellerJewellersEnamelVitrify.b"
		;
connectAttr "TradeJewellerJewellersEnamelGrain.ocr" "TradeJewellerJewellersEnamelContact.c1r"
		;
connectAttr "TradeJewellerJewellersEnamelEdgeGauge.ocr" "TradeJewellerJewellersEnamelContact.c2r"
		;
connectAttr "TradeJewellerJewellersEnamelProcess.ocr" "TradeJewellerJewellersEnamelContact.b"
		;
connectAttr "TradeJewellerJewellersEnamelBearing0.o" "TradeJewellerJewellersEnamelBearing.i1[0]"
		;
connectAttr "TradeJewellerJewellersEnamelBearing1.o" "TradeJewellerJewellersEnamelBearing.i1[1]"
		;
connectAttr "TradeJewellerJewellersEnamelBearing2.o" "TradeJewellerJewellersEnamelBearing.i1[2]"
		;
connectAttr "TradeJewellerJewellersEnamelBearing3.o" "TradeJewellerJewellersEnamelBearing.i1[3]"
		;
connectAttr "TradeJewellerJewellersEnamelPool.o1" "TradeJewellerJewellersEnamelBearing0.i1"
		;
connectAttr "TradeJewellerJewellersEnamelContact.opr" "TradeJewellerJewellersEnamelBearing1.i1"
		;
connectAttr "TradeJewellerJewellersEnamelEdgeGauge.ocr" "TradeJewellerJewellersEnamelBearing2.i1"
		;
connectAttr "TradeJewellerJewellersEnamelInclusionGauge.ocr" "TradeJewellerJewellersEnamelBearing3.i1"
		;
connectAttr "TradeJewellerJewellersEnamelProfile0.o" "TradeJewellerJewellersEnamelProfile.i1[0]"
		;
connectAttr "TradeJewellerJewellersEnamelProfile1.o" "TradeJewellerJewellersEnamelProfile.i1[1]"
		;
connectAttr "TradeJewellerJewellersEnamelProfile2.o" "TradeJewellerJewellersEnamelProfile.i1[2]"
		;
connectAttr "TradeJewellerJewellersEnamelPool.o1" "TradeJewellerJewellersEnamelProfile0.i1"
		;
connectAttr "TradeJewellerJewellersEnamelContact.opr" "TradeJewellerJewellersEnamelProfile1.i1"
		;
connectAttr "TradeJewellerJewellersEnamelGrain.ocr" "TradeJewellerJewellersEnamelProfile2.i1"
		;
connectAttr "TradeJewellerJewellersEnamelBodyColour0.o" "TradeJewellerJewellersEnamelBodyColour.i1[0]"
		;
connectAttr "TradeJewellerJewellersEnamelBodyColour1.o" "TradeJewellerJewellersEnamelBodyColour.i1[1]"
		;
connectAttr "TradeJewellerJewellersEnamelBodyColour2.o" "TradeJewellerJewellersEnamelBodyColour.i1[2]"
		;
connectAttr "TradeJewellerJewellersEnamelBodyColour3.o" "TradeJewellerJewellersEnamelBodyColour.i1[3]"
		;
connectAttr "TradeJewellerJewellersEnamelVitrify.opr" "TradeJewellerJewellersEnamelBodyColour0.i1"
		;
connectAttr "TradeJewellerJewellersEnamelProcess.ocr" "TradeJewellerJewellersEnamelBodyColour1.i1"
		;
connectAttr "TradeJewellerJewellersEnamelContact.opr" "TradeJewellerJewellersEnamelBodyColour2.i1"
		;
connectAttr "TradeJewellerJewellersEnamelEdgeGauge.ocr" "TradeJewellerJewellersEnamelBodyColour3.i1"
		;
connectAttr "TradeJewellerJewellersEnamelBodyColour.o1" "TradeJewellerJewellersEnamelPigment.v"
		;
connectAttr "TradeJewellerJewellersEnamelBearing.o1" "TradeJewellerJewellersEnamelScatter.v"
		;
connectAttr "TradeJewellerJewellersEnamelPigment.oc" "TradeJewellerJewellersEnamel.transmission_color"
		;
connectAttr "TradeJewellerJewellersEnamelPigment.oc" "TradeJewellerJewellersEnamel.subsurface_color"
		;
connectAttr "TradeJewellerJewellersEnamelPigment.oc" "TradeJewellerJewellersEnamel.base_color"
		;
connectAttr "TradeJewellerJewellersEnamelScatter.ocr" "TradeJewellerJewellersEnamel.specular_roughness"
		;
connectAttr "TradeJewellerJewellersEnamelStrike.o" "TradeJewellerJewellersEnamel.n"
		;
connectAttr "TradeJewellerJewellersEnamelProfile.o1" "TradeJewellerJewellersEnamelStrike.bv"
		;
connectAttr "TradeJewellerJewellersEnamel.out" "TradeJewellerJewellersEnamelSG.ss"
		;
connectAttr "TradeJewellerJewellersEnamelBenchShape.iog" "TradeJewellerJewellersEnamelSG.dsm"
		 -na;
connectAttr "TradeJewellerJewellersEnamelSG.msg" "materialInfo15.sg";
connectAttr "TradeJewellerJewellersEnamelProfile.o1" "TradeJewellerJewellersEnamelReading.i1x"
		;
connectAttr "TradeJewellerJewellersEnamelScatter.ocr" "TradeJewellerJewellersEnamelReading.i1y"
		;
connectAttr "TradeJewellerBlackedIronBodyChart.o" "TradeJewellerBlackedIronBody.uv"
		;
connectAttr "TradeJewellerBlackedIronBodyChart.ofs" "TradeJewellerBlackedIronBody.fs"
		;
connectAttr "TradeJewellerBlackedIronBody.ocr" "TradeJewellerBlackedIronBodyGauge.v"
		;
connectAttr "TradeJewellerBlackedIronProcessChart.o" "TradeJewellerBlackedIronProcess.uv"
		;
connectAttr "TradeJewellerBlackedIronProcessChart.ofs" "TradeJewellerBlackedIronProcess.fs"
		;
connectAttr "TradeJewellerBlackedIronProcess.ocr" "TradeJewellerBlackedIronProcessGauge.v"
		;
connectAttr "TradeJewellerBlackedIronInclusionChart.o" "TradeJewellerBlackedIronInclusion.uv"
		;
connectAttr "TradeJewellerBlackedIronInclusionChart.ofs" "TradeJewellerBlackedIronInclusion.fs"
		;
connectAttr "TradeJewellerBlackedIronInclusion.ocr" "TradeJewellerBlackedIronInclusionGauge.v"
		;
connectAttr "TradeJewellerBlackedIronGrainLayout.o" "TradeJewellerBlackedIronGrain.uv"
		;
connectAttr "TradeJewellerBlackedIronGrainLayout.ofs" "TradeJewellerBlackedIronGrain.fs"
		;
connectAttr "TradeJewellerBlackedIronEdgeChart.o" "TradeJewellerBlackedIronEdge.uv"
		;
connectAttr "TradeJewellerBlackedIronEdgeChart.ofs" "TradeJewellerBlackedIronEdge.fs"
		;
connectAttr "TradeJewellerBlackedIronEdge.ocr" "TradeJewellerBlackedIronEdgeGauge.v"
		;
connectAttr "TradeJewellerBlackedIronProcessGauge.ocr" "TradeJewellerBlackedIronCover.v"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat0.o" "TradeJewellerBlackedIronRaisedCoat.i1[0]"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat1.o" "TradeJewellerBlackedIronRaisedCoat.i1[1]"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat2.o" "TradeJewellerBlackedIronRaisedCoat.i1[2]"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat3.o" "TradeJewellerBlackedIronRaisedCoat.i1[3]"
		;
connectAttr "TradeJewellerBlackedIronBodyGauge.ocr" "TradeJewellerBlackedIronRaisedCoat0.i1"
		;
connectAttr "TradeJewellerBlackedIronProcessGauge.ocr" "TradeJewellerBlackedIronRaisedCoat1.i1"
		;
connectAttr "TradeJewellerBlackedIronInclusionGauge.ocr" "TradeJewellerBlackedIronRaisedCoat2.i1"
		;
connectAttr "TradeJewellerBlackedIronCover.ocr" "TradeJewellerBlackedIronRaisedCoat3.i1"
		;
connectAttr "TradeJewellerBlackedIronInclusionGauge.ocr" "TradeJewellerBlackedIronGround.c1r"
		;
connectAttr "TradeJewellerBlackedIronBodyGauge.ocr" "TradeJewellerBlackedIronGround.c2r"
		;
connectAttr "TradeJewellerBlackedIronCover.ocr" "TradeJewellerBlackedIronGround.b"
		;
connectAttr "TradeJewellerBlackedIronGrain.ocr" "TradeJewellerBlackedIronContact.c1r"
		;
connectAttr "TradeJewellerBlackedIronEdgeGauge.ocr" "TradeJewellerBlackedIronContact.c2r"
		;
connectAttr "TradeJewellerBlackedIronProcessGauge.ocr" "TradeJewellerBlackedIronContact.b"
		;
connectAttr "TradeJewellerBlackedIronBearing0.o" "TradeJewellerBlackedIronBearing.i1[0]"
		;
connectAttr "TradeJewellerBlackedIronBearing1.o" "TradeJewellerBlackedIronBearing.i1[1]"
		;
connectAttr "TradeJewellerBlackedIronBearing2.o" "TradeJewellerBlackedIronBearing.i1[2]"
		;
connectAttr "TradeJewellerBlackedIronBearing3.o" "TradeJewellerBlackedIronBearing.i1[3]"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat.o1" "TradeJewellerBlackedIronBearing0.i1"
		;
connectAttr "TradeJewellerBlackedIronContact.opr" "TradeJewellerBlackedIronBearing1.i1"
		;
connectAttr "TradeJewellerBlackedIronEdgeGauge.ocr" "TradeJewellerBlackedIronBearing2.i1"
		;
connectAttr "TradeJewellerBlackedIronInclusionGauge.ocr" "TradeJewellerBlackedIronBearing3.i1"
		;
connectAttr "TradeJewellerBlackedIronProfile0.o" "TradeJewellerBlackedIronProfile.i1[0]"
		;
connectAttr "TradeJewellerBlackedIronProfile1.o" "TradeJewellerBlackedIronProfile.i1[1]"
		;
connectAttr "TradeJewellerBlackedIronProfile2.o" "TradeJewellerBlackedIronProfile.i1[2]"
		;
connectAttr "TradeJewellerBlackedIronRaisedCoat.o1" "TradeJewellerBlackedIronProfile0.i1"
		;
connectAttr "TradeJewellerBlackedIronContact.opr" "TradeJewellerBlackedIronProfile1.i1"
		;
connectAttr "TradeJewellerBlackedIronGrain.ocr" "TradeJewellerBlackedIronProfile2.i1"
		;
connectAttr "TradeJewellerBlackedIronBodyColour0.o" "TradeJewellerBlackedIronBodyColour.i1[0]"
		;
connectAttr "TradeJewellerBlackedIronBodyColour1.o" "TradeJewellerBlackedIronBodyColour.i1[1]"
		;
connectAttr "TradeJewellerBlackedIronBodyColour2.o" "TradeJewellerBlackedIronBodyColour.i1[2]"
		;
connectAttr "TradeJewellerBlackedIronBodyColour3.o" "TradeJewellerBlackedIronBodyColour.i1[3]"
		;
connectAttr "TradeJewellerBlackedIronGround.opr" "TradeJewellerBlackedIronBodyColour0.i1"
		;
connectAttr "TradeJewellerBlackedIronProcessGauge.ocr" "TradeJewellerBlackedIronBodyColour1.i1"
		;
connectAttr "TradeJewellerBlackedIronContact.opr" "TradeJewellerBlackedIronBodyColour2.i1"
		;
connectAttr "TradeJewellerBlackedIronEdgeGauge.ocr" "TradeJewellerBlackedIronBodyColour3.i1"
		;
connectAttr "TradeJewellerBlackedIronBodyColour.o1" "TradeJewellerBlackedIronPigment.v"
		;
connectAttr "TradeJewellerBlackedIronBearing.o1" "TradeJewellerBlackedIronScatter.v"
		;
connectAttr "TradeJewellerBlackedIronPigment.oc" "TradeJewellerBlackedIron.base_color"
		;
connectAttr "TradeJewellerBlackedIronScatter.ocr" "TradeJewellerBlackedIron.specular_roughness"
		;
connectAttr "TradeJewellerBlackedIronStrike.o" "TradeJewellerBlackedIron.n";
connectAttr "TradeJewellerBlackedIronProfile.o1" "TradeJewellerBlackedIronStrike.bv"
		;
connectAttr "TradeJewellerBlackedIron.out" "TradeJewellerBlackedIronSG.ss";
connectAttr "TradeJewellerBlackedIronBenchShape.iog" "TradeJewellerBlackedIronSG.dsm"
		 -na;
connectAttr "TradeJewellerBlackedIronSG.msg" "materialInfo16.sg";
connectAttr "TradeJewellerBlackedIronProfile.o1" "TradeJewellerBlackedIronReading.i1x"
		;
connectAttr "TradeJewellerBlackedIronScatter.ocr" "TradeJewellerBlackedIronReading.i1y"
		;
connectAttr "TradeJewellerChampleveBroochBodyLayout.o" "TradeJewellerChampleveBroochBody.uv"
		;
connectAttr "TradeJewellerChampleveBroochBodyLayout.ofs" "TradeJewellerChampleveBroochBody.fs"
		;
connectAttr "TradeJewellerChampleveBroochProcessLayout.o" "TradeJewellerChampleveBroochProcess.uv"
		;
connectAttr "TradeJewellerChampleveBroochProcessLayout.ofs" "TradeJewellerChampleveBroochProcess.fs"
		;
connectAttr "TradeJewellerChampleveBroochInclusionChart.o" "TradeJewellerChampleveBroochInclusion.uv"
		;
connectAttr "TradeJewellerChampleveBroochInclusionChart.ofs" "TradeJewellerChampleveBroochInclusion.fs"
		;
connectAttr "TradeJewellerChampleveBroochInclusion.ocr" "TradeJewellerChampleveBroochInclusionGauge.v"
		;
connectAttr "TradeJewellerChampleveBroochGrainChart.o" "TradeJewellerChampleveBroochGrain.uv"
		;
connectAttr "TradeJewellerChampleveBroochGrainChart.ofs" "TradeJewellerChampleveBroochGrain.fs"
		;
connectAttr "TradeJewellerChampleveBroochGrain.ocr" "TradeJewellerChampleveBroochGrainGauge.v"
		;
connectAttr "TradeJewellerChampleveBroochEdgeLayout.o" "TradeJewellerChampleveBroochEdge.uv"
		;
connectAttr "TradeJewellerChampleveBroochEdgeLayout.ofs" "TradeJewellerChampleveBroochEdge.fs"
		;
connectAttr "TradeJewellerChampleveBroochBody.ocr" "TradeJewellerChampleveBroochKeyway.v"
		;
connectAttr "TradeJewellerChampleveBroochDam0.o" "TradeJewellerChampleveBroochDam.i1[0]"
		;
connectAttr "TradeJewellerChampleveBroochDam1.o" "TradeJewellerChampleveBroochDam.i1[1]"
		;
connectAttr "TradeJewellerChampleveBroochDam2.o" "TradeJewellerChampleveBroochDam.i1[2]"
		;
connectAttr "TradeJewellerChampleveBroochBody.ocr" "TradeJewellerChampleveBroochDam0.i1"
		;
connectAttr "TradeJewellerChampleveBroochProcess.ocr" "TradeJewellerChampleveBroochDam1.i1"
		;
connectAttr "TradeJewellerChampleveBroochInclusionGauge.ocr" "TradeJewellerChampleveBroochDam2.i1"
		;
connectAttr "TradeJewellerChampleveBroochProcess.ocr" "TradeJewellerChampleveBroochSet.c1r"
		;
connectAttr "TradeJewellerChampleveBroochInclusionGauge.ocr" "TradeJewellerChampleveBroochSet.c2r"
		;
connectAttr "TradeJewellerChampleveBroochKeyway.ocr" "TradeJewellerChampleveBroochSet.b"
		;
connectAttr "TradeJewellerChampleveBroochGrainGauge.ocr" "TradeJewellerChampleveBroochContact.c1r"
		;
connectAttr "TradeJewellerChampleveBroochEdge.ocr" "TradeJewellerChampleveBroochContact.c2r"
		;
connectAttr "TradeJewellerChampleveBroochProcess.ocr" "TradeJewellerChampleveBroochContact.b"
		;
connectAttr "TradeJewellerChampleveBroochBearing0.o" "TradeJewellerChampleveBroochBearing.i1[0]"
		;
connectAttr "TradeJewellerChampleveBroochBearing1.o" "TradeJewellerChampleveBroochBearing.i1[1]"
		;
connectAttr "TradeJewellerChampleveBroochBearing2.o" "TradeJewellerChampleveBroochBearing.i1[2]"
		;
connectAttr "TradeJewellerChampleveBroochBearing3.o" "TradeJewellerChampleveBroochBearing.i1[3]"
		;
connectAttr "TradeJewellerChampleveBroochDam.o1" "TradeJewellerChampleveBroochBearing0.i1"
		;
connectAttr "TradeJewellerChampleveBroochContact.opr" "TradeJewellerChampleveBroochBearing1.i1"
		;
connectAttr "TradeJewellerChampleveBroochEdge.ocr" "TradeJewellerChampleveBroochBearing2.i1"
		;
connectAttr "TradeJewellerChampleveBroochInclusionGauge.ocr" "TradeJewellerChampleveBroochBearing3.i1"
		;
connectAttr "TradeJewellerChampleveBroochProfile0.o" "TradeJewellerChampleveBroochProfile.i1[0]"
		;
connectAttr "TradeJewellerChampleveBroochProfile1.o" "TradeJewellerChampleveBroochProfile.i1[1]"
		;
connectAttr "TradeJewellerChampleveBroochProfile2.o" "TradeJewellerChampleveBroochProfile.i1[2]"
		;
connectAttr "TradeJewellerChampleveBroochDam.o1" "TradeJewellerChampleveBroochProfile0.i1"
		;
connectAttr "TradeJewellerChampleveBroochContact.opr" "TradeJewellerChampleveBroochProfile1.i1"
		;
connectAttr "TradeJewellerChampleveBroochGrainGauge.ocr" "TradeJewellerChampleveBroochProfile2.i1"
		;
connectAttr "TradeJewellerChampleveBroochBodyColour0.o" "TradeJewellerChampleveBroochBodyColour.i1[0]"
		;
connectAttr "TradeJewellerChampleveBroochBodyColour1.o" "TradeJewellerChampleveBroochBodyColour.i1[1]"
		;
connectAttr "TradeJewellerChampleveBroochBodyColour2.o" "TradeJewellerChampleveBroochBodyColour.i1[2]"
		;
connectAttr "TradeJewellerChampleveBroochBodyColour3.o" "TradeJewellerChampleveBroochBodyColour.i1[3]"
		;
connectAttr "TradeJewellerChampleveBroochSet.opr" "TradeJewellerChampleveBroochBodyColour0.i1"
		;
connectAttr "TradeJewellerChampleveBroochProcess.ocr" "TradeJewellerChampleveBroochBodyColour1.i1"
		;
connectAttr "TradeJewellerChampleveBroochContact.opr" "TradeJewellerChampleveBroochBodyColour2.i1"
		;
connectAttr "TradeJewellerChampleveBroochEdge.ocr" "TradeJewellerChampleveBroochBodyColour3.i1"
		;
connectAttr "TradeJewellerChampleveBroochBodyColour.o1" "TradeJewellerChampleveBroochPigment.v"
		;
connectAttr "TradeJewellerChampleveBroochBearing.o1" "TradeJewellerChampleveBroochScatter.v"
		;
connectAttr "TradeJewellerChampleveBroochPigment.oc" "TradeJewellerChampleveBrooch.transmission_color"
		;
connectAttr "TradeJewellerChampleveBroochPigment.oc" "TradeJewellerChampleveBrooch.subsurface_color"
		;
connectAttr "TradeJewellerChampleveBroochPigment.oc" "TradeJewellerChampleveBrooch.base_color"
		;
connectAttr "TradeJewellerChampleveBroochScatter.ocr" "TradeJewellerChampleveBrooch.specular_roughness"
		;
connectAttr "TradeJewellerChampleveBroochStrike.o" "TradeJewellerChampleveBrooch.n"
		;
connectAttr "TradeJewellerChampleveBroochProfile.o1" "TradeJewellerChampleveBroochStrike.bv"
		;
connectAttr "TradeJewellerChampleveBrooch.out" "TradeJewellerChampleveBroochSG.ss"
		;
connectAttr "TradeJewellerChampleveBroochBenchShape.iog" "TradeJewellerChampleveBroochSG.dsm"
		 -na;
connectAttr "TradeJewellerChampleveBroochSG.msg" "materialInfo17.sg";
connectAttr "TradeJewellerChampleveBroochProfile.o1" "TradeJewellerChampleveBroochReading.i1x"
		;
connectAttr "TradeJewellerChampleveBroochScatter.ocr" "TradeJewellerChampleveBroochReading.i1y"
		;
connectAttr "TradeJewellerCloisonnePanelBodyLayout.o" "TradeJewellerCloisonnePanelBody.uv"
		;
connectAttr "TradeJewellerCloisonnePanelBodyLayout.ofs" "TradeJewellerCloisonnePanelBody.fs"
		;
connectAttr "TradeJewellerCloisonnePanelProcessLayout.o" "TradeJewellerCloisonnePanelProcess.uv"
		;
connectAttr "TradeJewellerCloisonnePanelProcessLayout.ofs" "TradeJewellerCloisonnePanelProcess.fs"
		;
connectAttr "TradeJewellerCloisonnePanelInclusionChart.o" "TradeJewellerCloisonnePanelInclusion.uv"
		;
connectAttr "TradeJewellerCloisonnePanelInclusionChart.ofs" "TradeJewellerCloisonnePanelInclusion.fs"
		;
connectAttr "TradeJewellerCloisonnePanelInclusion.ocr" "TradeJewellerCloisonnePanelInclusionGauge.v"
		;
connectAttr "TradeJewellerCloisonnePanelGrainChart.o" "TradeJewellerCloisonnePanelGrain.uv"
		;
connectAttr "TradeJewellerCloisonnePanelGrainChart.ofs" "TradeJewellerCloisonnePanelGrain.fs"
		;
connectAttr "TradeJewellerCloisonnePanelGrain.ocr" "TradeJewellerCloisonnePanelGrainGauge.v"
		;
connectAttr "TradeJewellerCloisonnePanelEdgeLayout.o" "TradeJewellerCloisonnePanelEdge.uv"
		;
connectAttr "TradeJewellerCloisonnePanelEdgeLayout.ofs" "TradeJewellerCloisonnePanelEdge.fs"
		;
connectAttr "TradeJewellerCloisonnePanelBody.ocr" "TradeJewellerCloisonnePanelKeyway.v"
		;
connectAttr "TradeJewellerCloisonnePanelDam0.o" "TradeJewellerCloisonnePanelDam.i1[0]"
		;
connectAttr "TradeJewellerCloisonnePanelDam1.o" "TradeJewellerCloisonnePanelDam.i1[1]"
		;
connectAttr "TradeJewellerCloisonnePanelDam2.o" "TradeJewellerCloisonnePanelDam.i1[2]"
		;
connectAttr "TradeJewellerCloisonnePanelBody.ocr" "TradeJewellerCloisonnePanelDam0.i1"
		;
connectAttr "TradeJewellerCloisonnePanelProcess.ocr" "TradeJewellerCloisonnePanelDam1.i1"
		;
connectAttr "TradeJewellerCloisonnePanelInclusionGauge.ocr" "TradeJewellerCloisonnePanelDam2.i1"
		;
connectAttr "TradeJewellerCloisonnePanelProcess.ocr" "TradeJewellerCloisonnePanelSet.c1r"
		;
connectAttr "TradeJewellerCloisonnePanelInclusionGauge.ocr" "TradeJewellerCloisonnePanelSet.c2r"
		;
connectAttr "TradeJewellerCloisonnePanelKeyway.ocr" "TradeJewellerCloisonnePanelSet.b"
		;
connectAttr "TradeJewellerCloisonnePanelGrainGauge.ocr" "TradeJewellerCloisonnePanelContact.c1r"
		;
connectAttr "TradeJewellerCloisonnePanelEdge.ocr" "TradeJewellerCloisonnePanelContact.c2r"
		;
connectAttr "TradeJewellerCloisonnePanelProcess.ocr" "TradeJewellerCloisonnePanelContact.b"
		;
connectAttr "TradeJewellerCloisonnePanelBearing0.o" "TradeJewellerCloisonnePanelBearing.i1[0]"
		;
connectAttr "TradeJewellerCloisonnePanelBearing1.o" "TradeJewellerCloisonnePanelBearing.i1[1]"
		;
connectAttr "TradeJewellerCloisonnePanelBearing2.o" "TradeJewellerCloisonnePanelBearing.i1[2]"
		;
connectAttr "TradeJewellerCloisonnePanelBearing3.o" "TradeJewellerCloisonnePanelBearing.i1[3]"
		;
connectAttr "TradeJewellerCloisonnePanelDam.o1" "TradeJewellerCloisonnePanelBearing0.i1"
		;
connectAttr "TradeJewellerCloisonnePanelContact.opr" "TradeJewellerCloisonnePanelBearing1.i1"
		;
connectAttr "TradeJewellerCloisonnePanelEdge.ocr" "TradeJewellerCloisonnePanelBearing2.i1"
		;
connectAttr "TradeJewellerCloisonnePanelInclusionGauge.ocr" "TradeJewellerCloisonnePanelBearing3.i1"
		;
connectAttr "TradeJewellerCloisonnePanelProfile0.o" "TradeJewellerCloisonnePanelProfile.i1[0]"
		;
connectAttr "TradeJewellerCloisonnePanelProfile1.o" "TradeJewellerCloisonnePanelProfile.i1[1]"
		;
connectAttr "TradeJewellerCloisonnePanelProfile2.o" "TradeJewellerCloisonnePanelProfile.i1[2]"
		;
connectAttr "TradeJewellerCloisonnePanelDam.o1" "TradeJewellerCloisonnePanelProfile0.i1"
		;
connectAttr "TradeJewellerCloisonnePanelContact.opr" "TradeJewellerCloisonnePanelProfile1.i1"
		;
connectAttr "TradeJewellerCloisonnePanelGrainGauge.ocr" "TradeJewellerCloisonnePanelProfile2.i1"
		;
connectAttr "TradeJewellerCloisonnePanelBodyColour0.o" "TradeJewellerCloisonnePanelBodyColour.i1[0]"
		;
connectAttr "TradeJewellerCloisonnePanelBodyColour1.o" "TradeJewellerCloisonnePanelBodyColour.i1[1]"
		;
connectAttr "TradeJewellerCloisonnePanelBodyColour2.o" "TradeJewellerCloisonnePanelBodyColour.i1[2]"
		;
connectAttr "TradeJewellerCloisonnePanelBodyColour3.o" "TradeJewellerCloisonnePanelBodyColour.i1[3]"
		;
connectAttr "TradeJewellerCloisonnePanelSet.opr" "TradeJewellerCloisonnePanelBodyColour0.i1"
		;
connectAttr "TradeJewellerCloisonnePanelProcess.ocr" "TradeJewellerCloisonnePanelBodyColour1.i1"
		;
connectAttr "TradeJewellerCloisonnePanelContact.opr" "TradeJewellerCloisonnePanelBodyColour2.i1"
		;
connectAttr "TradeJewellerCloisonnePanelEdge.ocr" "TradeJewellerCloisonnePanelBodyColour3.i1"
		;
connectAttr "TradeJewellerCloisonnePanelBodyColour.o1" "TradeJewellerCloisonnePanelPigment.v"
		;
connectAttr "TradeJewellerCloisonnePanelBearing.o1" "TradeJewellerCloisonnePanelScatter.v"
		;
connectAttr "TradeJewellerCloisonnePanelPigment.oc" "TradeJewellerCloisonnePanel.transmission_color"
		;
connectAttr "TradeJewellerCloisonnePanelPigment.oc" "TradeJewellerCloisonnePanel.subsurface_color"
		;
connectAttr "TradeJewellerCloisonnePanelPigment.oc" "TradeJewellerCloisonnePanel.base_color"
		;
connectAttr "TradeJewellerCloisonnePanelScatter.ocr" "TradeJewellerCloisonnePanel.specular_roughness"
		;
connectAttr "TradeJewellerCloisonnePanelStrike.o" "TradeJewellerCloisonnePanel.n"
		;
connectAttr "TradeJewellerCloisonnePanelProfile.o1" "TradeJewellerCloisonnePanelStrike.bv"
		;
connectAttr "TradeJewellerCloisonnePanel.out" "TradeJewellerCloisonnePanelSG.ss"
		;
connectAttr "TradeJewellerCloisonnePanelBenchShape.iog" "TradeJewellerCloisonnePanelSG.dsm"
		 -na;
connectAttr "TradeJewellerCloisonnePanelSG.msg" "materialInfo18.sg";
connectAttr "TradeJewellerCloisonnePanelProfile.o1" "TradeJewellerCloisonnePanelReading.i1x"
		;
connectAttr "TradeJewellerCloisonnePanelScatter.ocr" "TradeJewellerCloisonnePanelReading.i1y"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyLayout.o" "TradeJewellerEngineTurnedLocketBody.uv"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyLayout.ofs" "TradeJewellerEngineTurnedLocketBody.fs"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcessLayout.o" "TradeJewellerEngineTurnedLocketProcess.uv"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcessLayout.ofs" "TradeJewellerEngineTurnedLocketProcess.fs"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusionLayout.o" "TradeJewellerEngineTurnedLocketInclusion.uv"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusionLayout.ofs" "TradeJewellerEngineTurnedLocketInclusion.fs"
		;
connectAttr "TradeJewellerEngineTurnedLocketGrainLayout.o" "TradeJewellerEngineTurnedLocketGrain.uv"
		;
connectAttr "TradeJewellerEngineTurnedLocketGrainLayout.ofs" "TradeJewellerEngineTurnedLocketGrain.fs"
		;
connectAttr "TradeJewellerEngineTurnedLocketEdgeLayout.o" "TradeJewellerEngineTurnedLocketEdge.uv"
		;
connectAttr "TradeJewellerEngineTurnedLocketEdgeLayout.ofs" "TradeJewellerEngineTurnedLocketEdge.fs"
		;
connectAttr "TradeJewellerEngineTurnedLocketBody.ocr" "TradeJewellerEngineTurnedLocketCords.c1r"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcess.ocr" "TradeJewellerEngineTurnedLocketCords.c2r"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusion.ocr" "TradeJewellerEngineTurnedLocketCords.b"
		;
connectAttr "TradeJewellerEngineTurnedLocketSweep0.o" "TradeJewellerEngineTurnedLocketSweep.i1[0]"
		;
connectAttr "TradeJewellerEngineTurnedLocketSweep1.o" "TradeJewellerEngineTurnedLocketSweep.i1[1]"
		;
connectAttr "TradeJewellerEngineTurnedLocketSweep2.o" "TradeJewellerEngineTurnedLocketSweep.i1[2]"
		;
connectAttr "TradeJewellerEngineTurnedLocketCords.opr" "TradeJewellerEngineTurnedLocketSweep0.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketBody.ocr" "TradeJewellerEngineTurnedLocketSweep1.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusion.ocr" "TradeJewellerEngineTurnedLocketSweep2.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketGather0.o" "TradeJewellerEngineTurnedLocketGather.i1[0]"
		;
connectAttr "TradeJewellerEngineTurnedLocketGather1.o" "TradeJewellerEngineTurnedLocketGather.i1[1]"
		;
connectAttr "TradeJewellerEngineTurnedLocketGather2.o" "TradeJewellerEngineTurnedLocketGather.i1[2]"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusion.ocr" "TradeJewellerEngineTurnedLocketGather0.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcess.ocr" "TradeJewellerEngineTurnedLocketGather1.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketBody.ocr" "TradeJewellerEngineTurnedLocketGather2.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketGrain.ocr" "TradeJewellerEngineTurnedLocketContact.c1r"
		;
connectAttr "TradeJewellerEngineTurnedLocketEdge.ocr" "TradeJewellerEngineTurnedLocketContact.c2r"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcess.ocr" "TradeJewellerEngineTurnedLocketContact.b"
		;
connectAttr "TradeJewellerEngineTurnedLocketBearing0.o" "TradeJewellerEngineTurnedLocketBearing.i1[0]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBearing1.o" "TradeJewellerEngineTurnedLocketBearing.i1[1]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBearing2.o" "TradeJewellerEngineTurnedLocketBearing.i1[2]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBearing3.o" "TradeJewellerEngineTurnedLocketBearing.i1[3]"
		;
connectAttr "TradeJewellerEngineTurnedLocketSweep.o1" "TradeJewellerEngineTurnedLocketBearing0.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketContact.opr" "TradeJewellerEngineTurnedLocketBearing1.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketEdge.ocr" "TradeJewellerEngineTurnedLocketBearing2.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketInclusion.ocr" "TradeJewellerEngineTurnedLocketBearing3.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketProfile0.o" "TradeJewellerEngineTurnedLocketProfile.i1[0]"
		;
connectAttr "TradeJewellerEngineTurnedLocketProfile1.o" "TradeJewellerEngineTurnedLocketProfile.i1[1]"
		;
connectAttr "TradeJewellerEngineTurnedLocketProfile2.o" "TradeJewellerEngineTurnedLocketProfile.i1[2]"
		;
connectAttr "TradeJewellerEngineTurnedLocketSweep.o1" "TradeJewellerEngineTurnedLocketProfile0.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketContact.opr" "TradeJewellerEngineTurnedLocketProfile1.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketGrain.ocr" "TradeJewellerEngineTurnedLocketProfile2.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour0.o" "TradeJewellerEngineTurnedLocketBodyColour.i1[0]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour1.o" "TradeJewellerEngineTurnedLocketBodyColour.i1[1]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour2.o" "TradeJewellerEngineTurnedLocketBodyColour.i1[2]"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour3.o" "TradeJewellerEngineTurnedLocketBodyColour.i1[3]"
		;
connectAttr "TradeJewellerEngineTurnedLocketGather.o1" "TradeJewellerEngineTurnedLocketBodyColour0.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketProcess.ocr" "TradeJewellerEngineTurnedLocketBodyColour1.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketContact.opr" "TradeJewellerEngineTurnedLocketBodyColour2.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketEdge.ocr" "TradeJewellerEngineTurnedLocketBodyColour3.i1"
		;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour.o1" "TradeJewellerEngineTurnedLocketPigment.v"
		;
connectAttr "TradeJewellerEngineTurnedLocketBearing.o1" "TradeJewellerEngineTurnedLocketScatter.v"
		;
connectAttr "TradeJewellerEngineTurnedLocketPigment.oc" "TradeJewellerEngineTurnedLocket.base_color"
		;
connectAttr "TradeJewellerEngineTurnedLocketScatter.ocr" "TradeJewellerEngineTurnedLocket.specular_roughness"
		;
connectAttr "TradeJewellerEngineTurnedLocketStrike.o" "TradeJewellerEngineTurnedLocket.n"
		;
connectAttr "TradeJewellerEngineTurnedLocketProfile.o1" "TradeJewellerEngineTurnedLocketStrike.bv"
		;
connectAttr "TradeJewellerEngineTurnedLocket.out" "TradeJewellerEngineTurnedLocketSG.ss"
		;
connectAttr "TradeJewellerEngineTurnedLocketBenchShape.iog" "TradeJewellerEngineTurnedLocketSG.dsm"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketSG.msg" "materialInfo19.sg";
connectAttr "TradeJewellerEngineTurnedLocketProfile.o1" "TradeJewellerEngineTurnedLocketReading.i1x"
		;
connectAttr "TradeJewellerEngineTurnedLocketScatter.ocr" "TradeJewellerEngineTurnedLocketReading.i1y"
		;
connectAttr "TradeJewellerNielloInlayBodyLayout.o" "TradeJewellerNielloInlayBody.uv"
		;
connectAttr "TradeJewellerNielloInlayBodyLayout.ofs" "TradeJewellerNielloInlayBody.fs"
		;
connectAttr "TradeJewellerNielloInlayProcessLayout.o" "TradeJewellerNielloInlayProcess.uv"
		;
connectAttr "TradeJewellerNielloInlayProcessLayout.ofs" "TradeJewellerNielloInlayProcess.fs"
		;
connectAttr "TradeJewellerNielloInlayInclusionChart.o" "TradeJewellerNielloInlayInclusion.uv"
		;
connectAttr "TradeJewellerNielloInlayInclusionChart.ofs" "TradeJewellerNielloInlayInclusion.fs"
		;
connectAttr "TradeJewellerNielloInlayInclusion.ocr" "TradeJewellerNielloInlayInclusionGauge.v"
		;
connectAttr "TradeJewellerNielloInlayGrainLayout.o" "TradeJewellerNielloInlayGrain.uv"
		;
connectAttr "TradeJewellerNielloInlayGrainLayout.ofs" "TradeJewellerNielloInlayGrain.fs"
		;
connectAttr "TradeJewellerNielloInlayEdgeChart.o" "TradeJewellerNielloInlayEdge.uv"
		;
connectAttr "TradeJewellerNielloInlayEdgeChart.ofs" "TradeJewellerNielloInlayEdge.fs"
		;
connectAttr "TradeJewellerNielloInlayEdge.ocr" "TradeJewellerNielloInlayEdgeGauge.v"
		;
connectAttr "TradeJewellerNielloInlayBody.ocr" "TradeJewellerNielloInlayKeyway.v"
		;
connectAttr "TradeJewellerNielloInlayDam0.o" "TradeJewellerNielloInlayDam.i1[0]"
		;
connectAttr "TradeJewellerNielloInlayDam1.o" "TradeJewellerNielloInlayDam.i1[1]"
		;
connectAttr "TradeJewellerNielloInlayDam2.o" "TradeJewellerNielloInlayDam.i1[2]"
		;
connectAttr "TradeJewellerNielloInlayBody.ocr" "TradeJewellerNielloInlayDam0.i1"
		;
connectAttr "TradeJewellerNielloInlayProcess.ocr" "TradeJewellerNielloInlayDam1.i1"
		;
connectAttr "TradeJewellerNielloInlayInclusionGauge.ocr" "TradeJewellerNielloInlayDam2.i1"
		;
connectAttr "TradeJewellerNielloInlayProcess.ocr" "TradeJewellerNielloInlaySet.c1r"
		;
connectAttr "TradeJewellerNielloInlayInclusionGauge.ocr" "TradeJewellerNielloInlaySet.c2r"
		;
connectAttr "TradeJewellerNielloInlayKeyway.ocr" "TradeJewellerNielloInlaySet.b"
		;
connectAttr "TradeJewellerNielloInlayGrain.ocr" "TradeJewellerNielloInlayContact.c1r"
		;
connectAttr "TradeJewellerNielloInlayEdgeGauge.ocr" "TradeJewellerNielloInlayContact.c2r"
		;
connectAttr "TradeJewellerNielloInlayProcess.ocr" "TradeJewellerNielloInlayContact.b"
		;
connectAttr "TradeJewellerNielloInlayBearing0.o" "TradeJewellerNielloInlayBearing.i1[0]"
		;
connectAttr "TradeJewellerNielloInlayBearing1.o" "TradeJewellerNielloInlayBearing.i1[1]"
		;
connectAttr "TradeJewellerNielloInlayBearing2.o" "TradeJewellerNielloInlayBearing.i1[2]"
		;
connectAttr "TradeJewellerNielloInlayBearing3.o" "TradeJewellerNielloInlayBearing.i1[3]"
		;
connectAttr "TradeJewellerNielloInlayDam.o1" "TradeJewellerNielloInlayBearing0.i1"
		;
connectAttr "TradeJewellerNielloInlayContact.opr" "TradeJewellerNielloInlayBearing1.i1"
		;
connectAttr "TradeJewellerNielloInlayEdgeGauge.ocr" "TradeJewellerNielloInlayBearing2.i1"
		;
connectAttr "TradeJewellerNielloInlayInclusionGauge.ocr" "TradeJewellerNielloInlayBearing3.i1"
		;
connectAttr "TradeJewellerNielloInlayProfile0.o" "TradeJewellerNielloInlayProfile.i1[0]"
		;
connectAttr "TradeJewellerNielloInlayProfile1.o" "TradeJewellerNielloInlayProfile.i1[1]"
		;
connectAttr "TradeJewellerNielloInlayProfile2.o" "TradeJewellerNielloInlayProfile.i1[2]"
		;
connectAttr "TradeJewellerNielloInlayDam.o1" "TradeJewellerNielloInlayProfile0.i1"
		;
connectAttr "TradeJewellerNielloInlayContact.opr" "TradeJewellerNielloInlayProfile1.i1"
		;
connectAttr "TradeJewellerNielloInlayGrain.ocr" "TradeJewellerNielloInlayProfile2.i1"
		;
connectAttr "TradeJewellerNielloInlayBodyColour0.o" "TradeJewellerNielloInlayBodyColour.i1[0]"
		;
connectAttr "TradeJewellerNielloInlayBodyColour1.o" "TradeJewellerNielloInlayBodyColour.i1[1]"
		;
connectAttr "TradeJewellerNielloInlayBodyColour2.o" "TradeJewellerNielloInlayBodyColour.i1[2]"
		;
connectAttr "TradeJewellerNielloInlayBodyColour3.o" "TradeJewellerNielloInlayBodyColour.i1[3]"
		;
connectAttr "TradeJewellerNielloInlaySet.opr" "TradeJewellerNielloInlayBodyColour0.i1"
		;
connectAttr "TradeJewellerNielloInlayProcess.ocr" "TradeJewellerNielloInlayBodyColour1.i1"
		;
connectAttr "TradeJewellerNielloInlayContact.opr" "TradeJewellerNielloInlayBodyColour2.i1"
		;
connectAttr "TradeJewellerNielloInlayEdgeGauge.ocr" "TradeJewellerNielloInlayBodyColour3.i1"
		;
connectAttr "TradeJewellerNielloInlayBodyColour.o1" "TradeJewellerNielloInlayPigment.v"
		;
connectAttr "TradeJewellerNielloInlayBearing.o1" "TradeJewellerNielloInlayScatter.v"
		;
connectAttr "TradeJewellerNielloInlayPigment.oc" "TradeJewellerNielloInlay.base_color"
		;
connectAttr "TradeJewellerNielloInlayScatter.ocr" "TradeJewellerNielloInlay.specular_roughness"
		;
connectAttr "TradeJewellerNielloInlayStrike.o" "TradeJewellerNielloInlay.n";
connectAttr "TradeJewellerNielloInlayProfile.o1" "TradeJewellerNielloInlayStrike.bv"
		;
connectAttr "TradeJewellerNielloInlay.out" "TradeJewellerNielloInlaySG.ss";
connectAttr "TradeJewellerNielloInlayBenchShape.iog" "TradeJewellerNielloInlaySG.dsm"
		 -na;
connectAttr "TradeJewellerNielloInlaySG.msg" "materialInfo20.sg";
connectAttr "TradeJewellerNielloInlayProfile.o1" "TradeJewellerNielloInlayReading.i1x"
		;
connectAttr "TradeJewellerNielloInlayScatter.ocr" "TradeJewellerNielloInlayReading.i1y"
		;
connectAttr "TradeJewellerRepousseBorderBodyLayout.o" "TradeJewellerRepousseBorderBody.uv"
		;
connectAttr "TradeJewellerRepousseBorderBodyLayout.ofs" "TradeJewellerRepousseBorderBody.fs"
		;
connectAttr "TradeJewellerRepousseBorderProcessLayout.o" "TradeJewellerRepousseBorderProcess.uv"
		;
connectAttr "TradeJewellerRepousseBorderProcessLayout.ofs" "TradeJewellerRepousseBorderProcess.fs"
		;
connectAttr "TradeJewellerRepousseBorderInclusionLayout.o" "TradeJewellerRepousseBorderInclusion.uv"
		;
connectAttr "TradeJewellerRepousseBorderInclusionLayout.ofs" "TradeJewellerRepousseBorderInclusion.fs"
		;
connectAttr "TradeJewellerRepousseBorderGrainLayout.o" "TradeJewellerRepousseBorderGrain.uv"
		;
connectAttr "TradeJewellerRepousseBorderGrainLayout.ofs" "TradeJewellerRepousseBorderGrain.fs"
		;
connectAttr "TradeJewellerRepousseBorderEdgeChart.o" "TradeJewellerRepousseBorderEdge.uv"
		;
connectAttr "TradeJewellerRepousseBorderEdgeChart.ofs" "TradeJewellerRepousseBorderEdge.fs"
		;
connectAttr "TradeJewellerRepousseBorderEdge.ocr" "TradeJewellerRepousseBorderEdgeGauge.v"
		;
connectAttr "TradeJewellerRepousseBorderBody.ocr" "TradeJewellerRepousseBorderPress.v"
		;
connectAttr "TradeJewellerRepousseBorderImpression0.o" "TradeJewellerRepousseBorderImpression.i1[0]"
		;
connectAttr "TradeJewellerRepousseBorderImpression1.o" "TradeJewellerRepousseBorderImpression.i1[1]"
		;
connectAttr "TradeJewellerRepousseBorderImpression2.o" "TradeJewellerRepousseBorderImpression.i1[2]"
		;
connectAttr "TradeJewellerRepousseBorderBody.ocr" "TradeJewellerRepousseBorderImpression0.i1"
		;
connectAttr "TradeJewellerRepousseBorderProcess.ocr" "TradeJewellerRepousseBorderImpression1.i1"
		;
connectAttr "TradeJewellerRepousseBorderInclusion.ocr" "TradeJewellerRepousseBorderImpression2.i1"
		;
connectAttr "TradeJewellerRepousseBorderProcess.ocr" "TradeJewellerRepousseBorderVent.c1r"
		;
connectAttr "TradeJewellerRepousseBorderInclusion.ocr" "TradeJewellerRepousseBorderVent.c2r"
		;
connectAttr "TradeJewellerRepousseBorderPress.ocr" "TradeJewellerRepousseBorderVent.b"
		;
connectAttr "TradeJewellerRepousseBorderGrain.ocr" "TradeJewellerRepousseBorderContact.c1r"
		;
connectAttr "TradeJewellerRepousseBorderEdgeGauge.ocr" "TradeJewellerRepousseBorderContact.c2r"
		;
connectAttr "TradeJewellerRepousseBorderProcess.ocr" "TradeJewellerRepousseBorderContact.b"
		;
connectAttr "TradeJewellerRepousseBorderBearing0.o" "TradeJewellerRepousseBorderBearing.i1[0]"
		;
connectAttr "TradeJewellerRepousseBorderBearing1.o" "TradeJewellerRepousseBorderBearing.i1[1]"
		;
connectAttr "TradeJewellerRepousseBorderBearing2.o" "TradeJewellerRepousseBorderBearing.i1[2]"
		;
connectAttr "TradeJewellerRepousseBorderBearing3.o" "TradeJewellerRepousseBorderBearing.i1[3]"
		;
connectAttr "TradeJewellerRepousseBorderImpression.o1" "TradeJewellerRepousseBorderBearing0.i1"
		;
connectAttr "TradeJewellerRepousseBorderContact.opr" "TradeJewellerRepousseBorderBearing1.i1"
		;
connectAttr "TradeJewellerRepousseBorderEdgeGauge.ocr" "TradeJewellerRepousseBorderBearing2.i1"
		;
connectAttr "TradeJewellerRepousseBorderInclusion.ocr" "TradeJewellerRepousseBorderBearing3.i1"
		;
connectAttr "TradeJewellerRepousseBorderProfile0.o" "TradeJewellerRepousseBorderProfile.i1[0]"
		;
connectAttr "TradeJewellerRepousseBorderProfile1.o" "TradeJewellerRepousseBorderProfile.i1[1]"
		;
connectAttr "TradeJewellerRepousseBorderProfile2.o" "TradeJewellerRepousseBorderProfile.i1[2]"
		;
connectAttr "TradeJewellerRepousseBorderImpression.o1" "TradeJewellerRepousseBorderProfile0.i1"
		;
connectAttr "TradeJewellerRepousseBorderContact.opr" "TradeJewellerRepousseBorderProfile1.i1"
		;
connectAttr "TradeJewellerRepousseBorderGrain.ocr" "TradeJewellerRepousseBorderProfile2.i1"
		;
connectAttr "TradeJewellerRepousseBorderBodyColour0.o" "TradeJewellerRepousseBorderBodyColour.i1[0]"
		;
connectAttr "TradeJewellerRepousseBorderBodyColour1.o" "TradeJewellerRepousseBorderBodyColour.i1[1]"
		;
connectAttr "TradeJewellerRepousseBorderBodyColour2.o" "TradeJewellerRepousseBorderBodyColour.i1[2]"
		;
connectAttr "TradeJewellerRepousseBorderBodyColour3.o" "TradeJewellerRepousseBorderBodyColour.i1[3]"
		;
connectAttr "TradeJewellerRepousseBorderVent.opr" "TradeJewellerRepousseBorderBodyColour0.i1"
		;
connectAttr "TradeJewellerRepousseBorderProcess.ocr" "TradeJewellerRepousseBorderBodyColour1.i1"
		;
connectAttr "TradeJewellerRepousseBorderContact.opr" "TradeJewellerRepousseBorderBodyColour2.i1"
		;
connectAttr "TradeJewellerRepousseBorderEdgeGauge.ocr" "TradeJewellerRepousseBorderBodyColour3.i1"
		;
connectAttr "TradeJewellerRepousseBorderBodyColour.o1" "TradeJewellerRepousseBorderPigment.v"
		;
connectAttr "TradeJewellerRepousseBorderBearing.o1" "TradeJewellerRepousseBorderScatter.v"
		;
connectAttr "TradeJewellerRepousseBorderPigment.oc" "TradeJewellerRepousseBorder.base_color"
		;
connectAttr "TradeJewellerRepousseBorderScatter.ocr" "TradeJewellerRepousseBorder.specular_roughness"
		;
connectAttr "TradeJewellerRepousseBorderStrike.o" "TradeJewellerRepousseBorder.n"
		;
connectAttr "TradeJewellerRepousseBorderProfile.o1" "TradeJewellerRepousseBorderStrike.bv"
		;
connectAttr "TradeJewellerRepousseBorder.out" "TradeJewellerRepousseBorderSG.ss"
		;
connectAttr "TradeJewellerRepousseBorderBenchShape.iog" "TradeJewellerRepousseBorderSG.dsm"
		 -na;
connectAttr "TradeJewellerRepousseBorderSG.msg" "materialInfo21.sg";
connectAttr "TradeJewellerRepousseBorderProfile.o1" "TradeJewellerRepousseBorderReading.i1x"
		;
connectAttr "TradeJewellerRepousseBorderScatter.ocr" "TradeJewellerRepousseBorderReading.i1y"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyLayout.o" "TradeJewellerBrightCutMourningRimBody.uv"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyLayout.ofs" "TradeJewellerBrightCutMourningRimBody.fs"
		;
connectAttr "TradeJewellerBrightCutMourningRimProcessLayout.o" "TradeJewellerBrightCutMourningRimProcess.uv"
		;
connectAttr "TradeJewellerBrightCutMourningRimProcessLayout.ofs" "TradeJewellerBrightCutMourningRimProcess.fs"
		;
connectAttr "TradeJewellerBrightCutMourningRimInclusionLayout.o" "TradeJewellerBrightCutMourningRimInclusion.uv"
		;
connectAttr "TradeJewellerBrightCutMourningRimInclusionLayout.ofs" "TradeJewellerBrightCutMourningRimInclusion.fs"
		;
connectAttr "TradeJewellerBrightCutMourningRimGrainLayout.o" "TradeJewellerBrightCutMourningRimGrain.uv"
		;
connectAttr "TradeJewellerBrightCutMourningRimGrainLayout.ofs" "TradeJewellerBrightCutMourningRimGrain.fs"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdgeChart.o" "TradeJewellerBrightCutMourningRimEdge.uv"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdgeChart.ofs" "TradeJewellerBrightCutMourningRimEdge.fs"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdge.ocr" "TradeJewellerBrightCutMourningRimEdgeGauge.v"
		;
connectAttr "TradeJewellerBrightCutMourningRimProcess.ocr" "TradeJewellerBrightCutMourningRimPolisher.v"
		;
connectAttr "TradeJewellerBrightCutMourningRimFacet0.o" "TradeJewellerBrightCutMourningRimFacet.i1[0]"
		;
connectAttr "TradeJewellerBrightCutMourningRimFacet1.o" "TradeJewellerBrightCutMourningRimFacet.i1[1]"
		;
connectAttr "TradeJewellerBrightCutMourningRimFacet2.o" "TradeJewellerBrightCutMourningRimFacet.i1[2]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBody.ocr" "TradeJewellerBrightCutMourningRimFacet0.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimPolisher.ocr" "TradeJewellerBrightCutMourningRimFacet1.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimInclusion.ocr" "TradeJewellerBrightCutMourningRimFacet2.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimPolisher.ocr" "TradeJewellerBrightCutMourningRimGleam.c1r"
		;
connectAttr "TradeJewellerBrightCutMourningRimInclusion.ocr" "TradeJewellerBrightCutMourningRimGleam.c2r"
		;
connectAttr "TradeJewellerBrightCutMourningRimBody.ocr" "TradeJewellerBrightCutMourningRimGleam.b"
		;
connectAttr "TradeJewellerBrightCutMourningRimGrain.ocr" "TradeJewellerBrightCutMourningRimContact.c1r"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdgeGauge.ocr" "TradeJewellerBrightCutMourningRimContact.c2r"
		;
connectAttr "TradeJewellerBrightCutMourningRimProcess.ocr" "TradeJewellerBrightCutMourningRimContact.b"
		;
connectAttr "TradeJewellerBrightCutMourningRimBearing0.o" "TradeJewellerBrightCutMourningRimBearing.i1[0]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBearing1.o" "TradeJewellerBrightCutMourningRimBearing.i1[1]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBearing2.o" "TradeJewellerBrightCutMourningRimBearing.i1[2]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBearing3.o" "TradeJewellerBrightCutMourningRimBearing.i1[3]"
		;
connectAttr "TradeJewellerBrightCutMourningRimFacet.o1" "TradeJewellerBrightCutMourningRimBearing0.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimContact.opr" "TradeJewellerBrightCutMourningRimBearing1.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdgeGauge.ocr" "TradeJewellerBrightCutMourningRimBearing2.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimInclusion.ocr" "TradeJewellerBrightCutMourningRimBearing3.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimProfile0.o" "TradeJewellerBrightCutMourningRimProfile.i1[0]"
		;
connectAttr "TradeJewellerBrightCutMourningRimProfile1.o" "TradeJewellerBrightCutMourningRimProfile.i1[1]"
		;
connectAttr "TradeJewellerBrightCutMourningRimProfile2.o" "TradeJewellerBrightCutMourningRimProfile.i1[2]"
		;
connectAttr "TradeJewellerBrightCutMourningRimFacet.o1" "TradeJewellerBrightCutMourningRimProfile0.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimContact.opr" "TradeJewellerBrightCutMourningRimProfile1.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimGrain.ocr" "TradeJewellerBrightCutMourningRimProfile2.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour0.o" "TradeJewellerBrightCutMourningRimBodyColour.i1[0]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour1.o" "TradeJewellerBrightCutMourningRimBodyColour.i1[1]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour2.o" "TradeJewellerBrightCutMourningRimBodyColour.i1[2]"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour3.o" "TradeJewellerBrightCutMourningRimBodyColour.i1[3]"
		;
connectAttr "TradeJewellerBrightCutMourningRimGleam.opr" "TradeJewellerBrightCutMourningRimBodyColour0.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimProcess.ocr" "TradeJewellerBrightCutMourningRimBodyColour1.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimContact.opr" "TradeJewellerBrightCutMourningRimBodyColour2.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimEdgeGauge.ocr" "TradeJewellerBrightCutMourningRimBodyColour3.i1"
		;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour.o1" "TradeJewellerBrightCutMourningRimPigment.v"
		;
connectAttr "TradeJewellerBrightCutMourningRimBearing.o1" "TradeJewellerBrightCutMourningRimScatter.v"
		;
connectAttr "TradeJewellerBrightCutMourningRimPigment.oc" "TradeJewellerBrightCutMourningRim.base_color"
		;
connectAttr "TradeJewellerBrightCutMourningRimScatter.ocr" "TradeJewellerBrightCutMourningRim.specular_roughness"
		;
connectAttr "TradeJewellerBrightCutMourningRimStrike.o" "TradeJewellerBrightCutMourningRim.n"
		;
connectAttr "TradeJewellerBrightCutMourningRimProfile.o1" "TradeJewellerBrightCutMourningRimStrike.bv"
		;
connectAttr "TradeJewellerBrightCutMourningRim.out" "TradeJewellerBrightCutMourningRimSG.ss"
		;
connectAttr "TradeJewellerBrightCutMourningRimBenchShape.iog" "TradeJewellerBrightCutMourningRimSG.dsm"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimSG.msg" "materialInfo22.sg";
connectAttr "TradeJewellerBrightCutMourningRimProfile.o1" "TradeJewellerBrightCutMourningRimReading.i1x"
		;
connectAttr "TradeJewellerBrightCutMourningRimScatter.ocr" "TradeJewellerBrightCutMourningRimReading.i1y"
		;
connectAttr "TradeJewellerSterlingSilverSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerElectroplatedSilverSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerSheffieldPlateSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerRolledGoldSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerGoldLeafSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerBronzePowderSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerOrmoluSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerEngravedBrassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerDamascenedSteelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerPolishedNickelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerGildedCopperWireSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerTinFoilSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerSilverLeafSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerEnamelledIronSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerJewellersEnamelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerBlackedIronSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerChampleveBroochSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerCloisonnePanelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerEngineTurnedLocketSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerNielloInlaySG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerRepousseBorderSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerBrightCutMourningRimSG.pa" ":renderPartition.st" -na;
connectAttr "TradeJewellerSterlingSilver.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerElectroplatedSilver.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerSheffieldPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerRolledGold.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerGoldLeaf.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerBronzePowder.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerOrmolu.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerEngravedBrass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerDamascenedSteel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerPolishedNickel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerGildedCopperWire.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerTinFoil.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerSilverLeaf.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerEnamelledIron.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerJewellersEnamel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerBlackedIron.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerChampleveBrooch.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerCloisonnePanel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerEngineTurnedLocket.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerNielloInlay.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerRepousseBorder.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerBrightCutMourningRim.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeJewellerSterlingSilverBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSterlingSilverReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverGround.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateGround.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSheffieldPlateReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldDraw.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldDraw0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldDraw1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldRibbon0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldRibbon1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldRibbon2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerRolledGoldProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRolledGoldStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerRolledGoldReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerGoldLeafBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerGoldLeafRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGoldLeafStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerGoldLeafReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerBronzePowderBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderFlakes.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBronzePowderReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerOrmoluBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerOrmoluInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerOrmoluGrainLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluVent.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerOrmoluContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerOrmoluBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerOrmoluBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerOrmoluProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerOrmoluBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerOrmoluStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerOrmoluReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerEngravedBrassBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngravedBrassReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelDam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelSet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerDamascenedSteelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerPolishedNickelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireDraw.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireRibbon.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireRibbon0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireRibbon1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireRibbon2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerGildedCopperWireReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerTinFoilProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilPlies.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilStack.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilStack0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilStack1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilStack2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerTinFoilBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerTinFoilBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerTinFoilStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeJewellerTinFoilReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerSilverLeafBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerSilverLeafContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerSilverLeafBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerSilverLeafBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerSilverLeafProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerSilverLeafStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerSilverLeafReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerEnamelledIronBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronPool.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerEnamelledIronPool0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronPool1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronPool2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronVitrify.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEnamelledIronReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelPool.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelPool0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelPool1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelPool2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelVitrify.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerJewellersEnamelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronGround.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerBlackedIronContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBlackedIronStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerBlackedIronReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochDam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochSet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerChampleveBroochReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelDam.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerCloisonnePanelDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelSet.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerCloisonnePanelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerCloisonnePanelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketCords.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketSweep.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketSweep0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketSweep1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketSweep2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGather.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGather0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGather1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGather2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayDam.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerNielloInlayDam0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerNielloInlayDam1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerNielloInlayDam2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerNielloInlaySet.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeJewellerNielloInlayContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerNielloInlayStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeJewellerNielloInlayReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerRepousseBorderReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "TradeJewellerSterlingSilverBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSterlingSilverProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSterlingSilverInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSterlingSilverInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSterlingSilverGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSterlingSilverEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSterlingSilverPress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSterlingSilverPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSterlingSilverScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerElectroplatedSilverBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverCover.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerElectroplatedSilverScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSheffieldPlateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSheffieldPlateProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSheffieldPlateInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSheffieldPlateInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSheffieldPlateGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSheffieldPlateEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSheffieldPlateCover.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSheffieldPlatePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSheffieldPlateScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRolledGoldBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRolledGoldProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRolledGoldInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRolledGoldInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerRolledGoldGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRolledGoldEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRolledGoldEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRolledGoldPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRolledGoldScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerGoldLeafScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBronzePowderBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBronzePowderBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBronzePowderGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBronzePowderEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBronzePowderEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderPlatelet.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBronzePowderScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerOrmoluBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerOrmoluScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEngravedBrassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEngravedBrassProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEngravedBrassInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerEngravedBrassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEngravedBrassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEngravedBrassPolisher.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEngravedBrassPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEngravedBrassScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerDamascenedSteelBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerDamascenedSteelProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerDamascenedSteelInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerDamascenedSteelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerDamascenedSteelGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerDamascenedSteelEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerDamascenedSteelKeyway.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerDamascenedSteelPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerDamascenedSteelScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerPolishedNickelBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerPolishedNickelProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerPolishedNickelInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerPolishedNickelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerPolishedNickelGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerPolishedNickelEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerPolishedNickelEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerPolishedNickelPolisher.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerPolishedNickelPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerPolishedNickelScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerGildedCopperWireBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerGildedCopperWireProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerGildedCopperWireInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerGildedCopperWireInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerGildedCopperWireGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerGildedCopperWireEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerGildedCopperWirePigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerGildedCopperWireScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerTinFoilBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerTinFoilGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilContour.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerTinFoilScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSilverLeafInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerSilverLeafGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerSilverLeafCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerSilverLeafScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEnamelledIronBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEnamelledIronProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEnamelledIronInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerEnamelledIronInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEnamelledIronGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEnamelledIronGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEnamelledIronEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEnamelledIronEdgeGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerEnamelledIronFrit.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerEnamelledIronPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEnamelledIronScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerJewellersEnamelBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerJewellersEnamelProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerJewellersEnamelInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerJewellersEnamelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerJewellersEnamelGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerJewellersEnamelEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerJewellersEnamelEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerJewellersEnamelFrit.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerJewellersEnamelPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerJewellersEnamelScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerBlackedIronBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBlackedIronProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBlackedIronInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBlackedIronInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBlackedIronGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBlackedIronCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerBlackedIronScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerChampleveBroochBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerChampleveBroochProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerChampleveBroochInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerChampleveBroochInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerChampleveBroochGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerChampleveBroochGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerChampleveBroochEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerChampleveBroochKeyway.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerChampleveBroochPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerChampleveBroochScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerCloisonnePanelBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerCloisonnePanelProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerCloisonnePanelInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerCloisonnePanelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerCloisonnePanelGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerCloisonnePanelGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerCloisonnePanelEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerCloisonnePanelKeyway.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerCloisonnePanelPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerCloisonnePanelScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerEngineTurnedLocketBody.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerEngineTurnedLocketProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketEdge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeJewellerEngineTurnedLocketPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerEngineTurnedLocketScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerNielloInlayBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerNielloInlayInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerNielloInlayGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerNielloInlayKeyway.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerNielloInlayScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRepousseBorderBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRepousseBorderProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRepousseBorderInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerRepousseBorderGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRepousseBorderEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeJewellerRepousseBorderEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerRepousseBorderPress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRepousseBorderPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerRepousseBorderScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeJewellerBrightCutMourningRimBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimPolisher.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeJewellerBrightCutMourningRimScatter.msg" ":defaultTextureList1.tx"
		 -na;
// End of Jeweller.ma
