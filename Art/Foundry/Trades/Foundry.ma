//Maya ASCII 2027ff03 scene
//Name: Foundry.ma
//Last modified: Tue, Dec 15, 2026 06:01:52 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "254BED76-3745-2322-09F7-6ABDF192EF43";
createNode transform -s -n "persp";
	rename -uid "989A7587-1540-8C72-46CF-4A9BD62D49E1";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "E7E74AE7-4342-73EA-B116-07AE31495F15";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "A078A47C-D241-B95C-9272-1AB9A926C203";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "ED97A4DB-994A-A0DC-B526-A7B8F8D632A0";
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
	rename -uid "7A53625C-2E43-EDAC-67F3-B3B90CF6BCBD";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "8D9EB58A-3D48-E1D0-7771-A8A10BB108D7";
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
	rename -uid "E8A6A294-634F-2A68-FABD-D4BEEE05A01F";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "3C3B381A-2B48-5405-C59A-16BD59C2AC0C";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "TradeFoundryWroughtIronBench";
	rename -uid "2903FC1D-6F4E-0F3D-78DA-8BBCC043FE12";
	setAttr ".t" -type "double3" 0 0.6 0 ;
createNode mesh -n "TradeFoundryWroughtIronBenchShape" -p "TradeFoundryWroughtIronBench";
	rename -uid "CEFC515C-E240-70FE-BAEB-68A5D4E3CE55";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryMildSteelBench";
	rename -uid "835FE222-C742-4A3B-3634-41ADA00E448A";
	setAttr ".t" -type "double3" 48 0.37 0 ;
createNode mesh -n "TradeFoundryMildSteelBenchShape" -p "TradeFoundryMildSteelBench";
	rename -uid "693DDDB7-5E49-0CF2-490A-278E6BD9BE11";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryCrucibleSteelBench";
	rename -uid "A7FD7FEF-9E41-C207-6E22-FF98ADEA8D05";
	setAttr ".t" -type "double3" 96 0.48 0 ;
createNode mesh -n "TradeFoundryCrucibleSteelBenchShape" -p "TradeFoundryCrucibleSteelBench";
	rename -uid "925432D7-4F45-A6F8-ADFD-779A36736790";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryHardenedSpringSteelBench";
	rename -uid "371F0E77-704A-C1D4-A946-80831EE76C72";
	setAttr ".t" -type "double3" 144 0.085 0 ;
createNode mesh -n "TradeFoundryHardenedSpringSteelBenchShape" -p "TradeFoundryHardenedSpringSteelBench";
	rename -uid "89C15E40-0E42-ADB8-6572-B7842135B463";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryGalvanisedIronBench";
	rename -uid "53BC0C3E-0544-5D9F-72AB-A8B8ED2B2E95";
	setAttr ".t" -type "double3" 192 0.0415 0 ;
createNode mesh -n "TradeFoundryGalvanisedIronBenchShape" -p "TradeFoundryGalvanisedIronBench";
	rename -uid "E21196E3-834C-E366-23A7-6EAC9F84955D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryTinplateBench";
	rename -uid "551CF707-634E-0001-BA09-63BEB874156B";
	setAttr ".t" -type "double3" 240 0.017 0 ;
createNode mesh -n "TradeFoundryTinplateBenchShape" -p "TradeFoundryTinplateBench";
	rename -uid "6719DC2F-B142-E550-8682-85B6E109E5A8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryCorrugatedGalvanisedSheetBench";
	rename -uid "74408E1F-344A-52D2-3817-92BBF1BE32E1";
	setAttr ".t" -type "double3" 0 0.0465 48 ;
createNode mesh -n "TradeFoundryCorrugatedGalvanisedSheetBenchShape" -p "TradeFoundryCorrugatedGalvanisedSheetBench";
	rename -uid "A14AF625-FC49-1100-E60A-7A9A7BC65858";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryTinnedCopperBench";
	rename -uid "6F1A6A74-064F-C1AE-83FC-F0949F17096C";
	setAttr ".t" -type "double3" 48 0.0775 48 ;
createNode mesh -n "TradeFoundryTinnedCopperBenchShape" -p "TradeFoundryTinnedCopperBench";
	rename -uid "468FC119-1840-D47E-DAF7-6DB5EB7D00AE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryRolledZincBench";
	rename -uid "733DAB5B-474F-C740-449E-27BD3308130D";
	setAttr ".t" -type "double3" 96 0.0445 48 ;
createNode mesh -n "TradeFoundryRolledZincBenchShape" -p "TradeFoundryRolledZincBench";
	rename -uid "A38B331F-954F-8329-0BAC-D6AF78444FA7";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryLeadFlashingBench";
	rename -uid "47156982-A343-87C7-69BC-D4AF003DD87E";
	setAttr ".t" -type "double3" 144 0.1225 48 ;
createNode mesh -n "TradeFoundryLeadFlashingBenchShape" -p "TradeFoundryLeadFlashingBench";
	rename -uid "B07D3386-124D-FD91-2A9F-32A95CFFA9D3";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryLeadCameBench";
	rename -uid "6355E884-1F4E-E732-344F-11B7A023E5BD";
	setAttr ".t" -type "double3" 192 0.325 48 ;
createNode mesh -n "TradeFoundryLeadCameBenchShape" -p "TradeFoundryLeadCameBench";
	rename -uid "9A8A5502-C846-A3E6-A5EA-B7A97AB0753F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryCopperSheetBench";
	rename -uid "04356DB9-3048-4748-0ACC-A4BBA1188AD2";
	setAttr ".t" -type "double3" 240 0.051 48 ;
createNode mesh -n "TradeFoundryCopperSheetBenchShape" -p "TradeFoundryCopperSheetBench";
	rename -uid "8AED14CA-6349-B1B1-A269-7F847499224A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryBrassBench";
	rename -uid "C3ABF113-2F42-637F-FEBF-5B9D0B4426D9";
	setAttr ".t" -type "double3" 0 0.21 96 ;
createNode mesh -n "TradeFoundryBrassBenchShape" -p "TradeFoundryBrassBench";
	rename -uid "BBBDB2DB-844C-B4CC-8A01-84AFFC56DCE9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryGunmetalBronzeBench";
	rename -uid "3227A352-8141-CF33-32A9-4BAEEB8F7A71";
	setAttr ".t" -type "double3" 48 0.65 96 ;
createNode mesh -n "TradeFoundryGunmetalBronzeBenchShape" -p "TradeFoundryGunmetalBronzeBench";
	rename -uid "BFB8C91D-784E-C9FE-47C5-D4924764F6E9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryBellBronzeBench";
	rename -uid "7A3CFDA4-6449-A973-02C5-86B7556EAF7B";
	setAttr ".t" -type "double3" 96 1.75 96 ;
createNode mesh -n "TradeFoundryBellBronzeBenchShape" -p "TradeFoundryBellBronzeBench";
	rename -uid "292DA6AC-6549-1627-7DA2-C1BB47C40429";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryNickelSilverBench";
	rename -uid "8A932AFE-D849-DAB4-39AB-1292EFED7159";
	setAttr ".t" -type "double3" 144 0.0455 96 ;
createNode mesh -n "TradeFoundryNickelSilverBenchShape" -p "TradeFoundryNickelSilverBench";
	rename -uid "E36A72E3-F949-EBB7-E605-0790E31C1E7C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryPewterBench";
	rename -uid "2B6905B6-F24A-3AD1-FB05-59AF3CB98FE4";
	setAttr ".t" -type "double3" 192 0.14 96 ;
createNode mesh -n "TradeFoundryPewterBenchShape" -p "TradeFoundryPewterBench";
	rename -uid "32B58375-224D-6D0A-4FE0-53B6ED8B03FF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryBritanniaMetalBench";
	rename -uid "63BAFCA5-BF42-11E3-19A3-D2854C646D6C";
	setAttr ".t" -type "double3" 240 0.065 96 ;
createNode mesh -n "TradeFoundryBritanniaMetalBenchShape" -p "TradeFoundryBritanniaMetalBench";
	rename -uid "461948D7-264D-0F15-6569-D39D6BA16362";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundrySolderBench";
	rename -uid "BB38050C-084D-5280-07E4-46A1E50ABAD5";
	setAttr ".t" -type "double3" 0 0.19 144 ;
createNode mesh -n "TradeFoundrySolderBenchShape" -p "TradeFoundrySolderBench";
	rename -uid "006DFB30-DF40-124E-4BDA-FF9A37BEB41B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryGraphiteBench";
	rename -uid "32339691-F14A-E398-7861-469723D337AB";
	setAttr ".t" -type "double3" 48 0.315 144 ;
createNode mesh -n "TradeFoundryGraphiteBenchShape" -p "TradeFoundryGraphiteBench";
	rename -uid "5F535779-C84F-C1D2-8CB0-45BDCA8E7453";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryBlackleadStovePolishBench";
	rename -uid "250C31EF-F249-AE94-34A0-CBB44CF4A8E4";
	setAttr ".t" -type "double3" 96 0.36 144 ;
createNode mesh -n "TradeFoundryBlackleadStovePolishBenchShape" -p "TradeFoundryBlackleadStovePolishBench";
	rename -uid "9855945A-4F46-6951-3AC4-BEB9F7DA10EE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryCoalClinkerBench";
	rename -uid "286D3341-4E47-D7FA-4C31-DE84D1668678";
	setAttr ".t" -type "double3" 144 1.3 144 ;
createNode mesh -n "TradeFoundryCoalClinkerBenchShape" -p "TradeFoundryCoalClinkerBench";
	rename -uid "58FA5EDD-8749-C599-AFE1-0FBC54FD26A9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryForgeScaleBench";
	rename -uid "8D93E8E5-C445-D857-6A92-65A24C2AF3E8";
	setAttr ".t" -type "double3" 192 0.065 144 ;
createNode mesh -n "TradeFoundryForgeScaleBenchShape" -p "TradeFoundryForgeScaleBench";
	rename -uid "1617A14E-A844-C257-2DC4-DB8864322717";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryIronFilingsBench";
	rename -uid "17DF94EE-7045-46B9-62A6-85A1EF6FB2D8";
	setAttr ".t" -type "double3" 240 0.16 144 ;
createNode mesh -n "TradeFoundryIronFilingsBenchShape" -p "TradeFoundryIronFilingsBench";
	rename -uid "8BF08FED-D64A-65C9-7A23-9BA0FA39725E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryVerdigrisBench";
	rename -uid "DF845680-FA42-BDC2-BA12-29BEFF9D1A60";
	setAttr ".t" -type "double3" 0 0.24 192 ;
createNode mesh -n "TradeFoundryVerdigrisBenchShape" -p "TradeFoundryVerdigrisBench";
	rename -uid "AADB619E-2346-668E-3E24-5B877405103C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryCopperOxideBench";
	rename -uid "C2251597-A240-D962-8D84-A8A1D16370FD";
	setAttr ".t" -type "double3" 48 0.105 192 ;
createNode mesh -n "TradeFoundryCopperOxideBenchShape" -p "TradeFoundryCopperOxideBench";
	rename -uid "F78B12E0-0E47-E85F-E0ED-879F193DCAFF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryZincBloomBench";
	rename -uid "7A85D2D1-3B44-A2B9-D8D9-239E5565966C";
	setAttr ".t" -type "double3" 96 0.0475 192 ;
createNode mesh -n "TradeFoundryZincBloomBenchShape" -p "TradeFoundryZincBloomBench";
	rename -uid "9DAF2A60-C04A-BE4F-BEEE-02A15E8754F1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryLeadPatinaBench";
	rename -uid "75E651F2-7443-5C81-46CE-63B6630556E4";
	setAttr ".t" -type "double3" 144 0.102 192 ;
createNode mesh -n "TradeFoundryLeadPatinaBenchShape" -p "TradeFoundryLeadPatinaBench";
	rename -uid "4E7A7077-6543-93BD-7927-4F8E14C1345C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundrySandCastGreyIronBench";
	rename -uid "1C6028C3-7149-B30F-7FDB-9D970F316A45";
	setAttr ".t" -type "double3" 192 0.95 192 ;
createNode mesh -n "TradeFoundrySandCastGreyIronBenchShape" -p "TradeFoundrySandCastGreyIronBench";
	rename -uid "0CE3AB49-D849-7AAE-2610-91BFD1BEC0BF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryPatternedTreadPlateBench";
	rename -uid "98BB2A21-7A49-E066-0D4A-38AD0512159F";
	setAttr ".t" -type "double3" 240 0.42 192 ;
createNode mesh -n "TradeFoundryPatternedTreadPlateBenchShape" -p "TradeFoundryPatternedTreadPlateBench";
	rename -uid "0F24F66A-1F45-549D-9042-FD8B02F5CE9A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryColdRivetHeadBench";
	rename -uid "4E6572B4-0741-E44B-2FB2-0DB7518777CC";
	setAttr ".t" -type "double3" 0 0.47 240 ;
createNode mesh -n "TradeFoundryColdRivetHeadBenchShape" -p "TradeFoundryColdRivetHeadBench";
	rename -uid "85958DEC-664E-0585-C76D-ACB0C237DB2E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryWheelTurnedPhosphorBronzeBench";
	rename -uid "8DB2AE50-724A-FC9A-0973-A2AE63E26E03";
	setAttr ".t" -type "double3" 48 0.33 240 ;
createNode mesh -n "TradeFoundryWheelTurnedPhosphorBronzeBenchShape" -p "TradeFoundryWheelTurnedPhosphorBronzeBench";
	rename -uid "C1AB1473-714B-876C-DE16-0398D6C323B2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradeFoundryLozengeEmbossedZincBench";
	rename -uid "42E4C0A0-864B-9C85-B2B8-AE890FE23C8E";
	setAttr ".t" -type "double3" 96 0.095 240 ;
createNode mesh -n "TradeFoundryLozengeEmbossedZincBenchShape" -p "TradeFoundryLozengeEmbossedZincBench";
	rename -uid "D331F742-5646-767E-D3D7-089C4CEE7D30";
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
	rename -uid "7E4B2B06-1441-8682-E1F8-0CA5E55CC0DF";
	setAttr -s 35 ".lnk";
	setAttr -s 35 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "2D263C82-1A4E-82B1-1920-379B1FBDDFDE";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "FFC5541B-814F-021B-E3F6-59905D0D5766";
createNode displayLayerManager -n "layerManager";
	rename -uid "906F72CE-6442-17F8-6BA4-4C8DFC436C49";
createNode displayLayer -n "defaultLayer";
	rename -uid "FBA37BBC-B04B-E55B-0B1D-C3A2B66B3BAC";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "60C38DF0-234D-5F1B-6481-A594A064F61D";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "93344863-C440-BF0A-DCC4-878CC0CAEB92";
	setAttr ".g" yes;
createNode fractal -n "TradeFoundryWroughtIronBody";
	rename -uid "5F98003E-5B4E-D37C-51A1-4CAA06FBEBFB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryWroughtIronBodyChart";
	rename -uid "246FD958-DA4C-5094-DBEA-E98D2B8A0DC1";
	setAttr ".re" -type "float2" 2 5 ;
createNode ramp -n "TradeFoundryWroughtIronBodyGauge";
	rename -uid "EBD77162-1944-C025-C6F0-83A0C0AD3641";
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
createNode fractal -n "TradeFoundryWroughtIronProcess";
	rename -uid "B31839EA-6C45-114D-405F-C18831793D7A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryWroughtIronProcessChart";
	rename -uid "131E023F-3E41-DD9A-C3CD-139E62005CD7";
	setAttr ".re" -type "float2" 19 2 ;
	setAttr ".r" -4;
createNode ramp -n "TradeFoundryWroughtIronProcessGauge";
	rename -uid "E7BEBB37-2641-7175-AA16-6DA9D2C0AA11";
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
createNode fractal -n "TradeFoundryWroughtIronInclusion";
	rename -uid "F3DB5769-9045-3349-ECC7-798C6E6BC6BF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryWroughtIronInclusionChart";
	rename -uid "7E1EEB93-0E48-3EF3-C781-9881BA277486";
	setAttr ".re" -type "float2" 43 7 ;
createNode ramp -n "TradeFoundryWroughtIronInclusionGauge";
	rename -uid "B2F1D8D4-B44B-5CF8-CADF-4D976AEF29A4";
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
createNode ramp -n "TradeFoundryWroughtIronGrain";
	rename -uid "861009C3-1C4D-4D6A-9F14-57B735AE58DE";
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
createNode place2dTexture -n "TradeFoundryWroughtIronGrainLayout";
	rename -uid "63E40FFC-A24A-52BD-BC79-5DA4237EBB79";
	setAttr ".re" -type "float2" 153 1 ;
	setAttr ".n" -type "float2" 0.016000001 0.01168 ;
createNode fractal -n "TradeFoundryWroughtIronEdge";
	rename -uid "CE2C87B5-F14A-BCF6-1556-52B2B68A71FF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryWroughtIronEdgeChart";
	rename -uid "1D388B4E-9748-06EA-0AC5-519336A41659";
	setAttr ".re" -type "float2" 348 36 ;
createNode ramp -n "TradeFoundryWroughtIronEdgeGauge";
	rename -uid "E6007DA8-EF45-81EB-F9ED-13A41AC2831F";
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
createNode plusMinusAverage -n "TradeFoundryWroughtIronPores";
	rename -uid "4C10EF8F-1643-5106-1937-AD986B670F42";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryWroughtIronPores0";
	rename -uid "60A5C242-1142-9156-784A-60B7E2FCB5FD";
	setAttr ".i2" 0.35;
createNode multDL -n "TradeFoundryWroughtIronPores1";
	rename -uid "36A1A392-194D-D46D-4AD3-E98BCDC29C90";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeFoundryWroughtIronPores2";
	rename -uid "6513E302-7748-7AA2-DF08-42941EAE0C63";
	setAttr ".i2" 0.38;
createNode blendColors -n "TradeFoundryWroughtIronRay";
	rename -uid "BC6D42D4-0548-DFC0-D998-5B8C1AAA4B1D";
createNode blendColors -n "TradeFoundryWroughtIronContact";
	rename -uid "D7F7E673-9A47-9438-ADE7-4C8397F3FB59";
createNode plusMinusAverage -n "TradeFoundryWroughtIronBearing";
	rename -uid "0E122CAC-BB4D-5A57-20D1-97B8DCD5EFCD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryWroughtIronBearing0";
	rename -uid "F20113B3-5A47-6A63-1842-8F8B6DC82829";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryWroughtIronBearing1";
	rename -uid "2F0A13AF-BB49-C50C-856A-4AB1F5CDB216";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryWroughtIronBearing2";
	rename -uid "DC6EB30C-7147-502B-47DB-A9B9BCED1A23";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryWroughtIronBearing3";
	rename -uid "6B51F8D6-E64C-3121-034A-D6B29A7C17E9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryWroughtIronProfile";
	rename -uid "7BF5A05B-AE46-393F-84EF-5EB3D801A759";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryWroughtIronProfile0";
	rename -uid "20D7AFD0-564F-9AE6-A864-86812F55F421";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryWroughtIronProfile1";
	rename -uid "F853AB1C-A243-F813-7220-0EBB69923C2C";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryWroughtIronProfile2";
	rename -uid "8E59A80B-1248-EE45-8745-17B1111EC618";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryWroughtIronBodyColour";
	rename -uid "015FF743-C344-37EF-B5DA-3FBAC849D674";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryWroughtIronBodyColour0";
	rename -uid "EF38D24D-4F40-1299-5522-83AEC9C2225D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryWroughtIronBodyColour1";
	rename -uid "AD44D060-C24D-4DDC-9993-C6AB219A8B68";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryWroughtIronBodyColour2";
	rename -uid "2B3D4CFE-7144-28F0-A3D6-B49D7B374EEF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryWroughtIronBodyColour3";
	rename -uid "35E8E983-CC49-7417-E897-AE86F5247E6D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryWroughtIronPigment";
	rename -uid "792920AD-8A4F-C31A-BAAF-6A90D4637074";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.054480277 0.052860647 0.049706567 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.23455058 0.2195262 0.19120169 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.48514995 0.51491767 0.48514995 ;
createNode ramp -n "TradeFoundryWroughtIronScatter";
	rename -uid "6F031B7F-AC4F-1080-074C-0AB5F5090D0B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.63200003 0.63200003 0.63200003 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.35600001 0.35600001 0.35600001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
createNode aiStandardSurface -n "TradeFoundryWroughtIron";
	rename -uid "1F4D6514-3248-D6D8-C382-D99C7DF4B42D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.2 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.559999942779541;
	setAttr ".specular_anisotropy" 0.50999999046325684;
	setAttr ".metalness" 0.86000001430511475;
	setAttr ".transmission_depth" 1.2;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".coat_roughness" 0.23520000278949738;
	setAttr ".maker" -type "string" "{\"coat\": 0.01, \"composition\": \"Puddled iron with elongated slag\", \"family\": \"Foundries and engineering\", \"finish\": \"Hammer planished\", \"heightCm\": 18.0, \"key\": \"FoundryWroughtIron\", \"metalness\": 0.86, \"method\": \"grain\", \"name\": \"Wrought iron\", \"palette\": [\"42413f\", \"858179\", \"b9beb9\"], \"reliefCm\": 0.067, \"roughMax\": 0.68, \"roughMin\": 0.28, \"source\": \"Wrought iron\", \"specularAnisotropy\": 0.51, \"specularIOR\": 1.56, \"structure\": \"Long scarfed fibres along the bar\", \"subsurface\": 0.0, \"thicknessCm\": 1.2, \"tools\": [\"rind2x5\", \"cord19x2@-4\", \"slag43x7\", \"fold153~.016\", \"vein348x36\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeFoundryWroughtIronStrike";
	rename -uid "F14FF079-B744-5AC9-AE69-75A6FE8BEFB0";
	setAttr ".bd" 0.067000001668930054;
createNode shadingEngine -n "TradeFoundryWroughtIronSG";
	rename -uid "193789AE-1847-482C-54F0-90A2EAC38CCB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "EF6F5205-6C43-0E01-5874-E59E3FB2D15C";
createNode polyCube -n "polyCube1";
	rename -uid "1C9D7767-C641-912E-9E66-C3B2E4616721";
	setAttr ".w" 9;
	setAttr ".h" 1.2;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryWroughtIronReading";
	rename -uid "8928C0BC-BF44-2483-2587-BABB1EE9BE38";
	setAttr ".i1" -type "float3" 0.48244235 0.50039041 1 ;
createNode fractal -n "TradeFoundryMildSteelBody";
	rename -uid "C837BD84-D943-4E8C-41A9-C88FA86DEBCA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryMildSteelBodyChart";
	rename -uid "1C0BD3C4-1945-A6D5-4331-8FAF92A2F3D9";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "TradeFoundryMildSteelBodyGauge";
	rename -uid "ACF49E11-454C-DBA9-23C9-EA922E807BC8";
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
createNode ramp -n "TradeFoundryMildSteelProcess";
	rename -uid "E62A42D0-5A46-F7FC-4176-ABA37E2594B0";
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
createNode place2dTexture -n "TradeFoundryMildSteelProcessLayout";
	rename -uid "A0EF1768-6E43-DA9C-8A0E-598F127EECB1";
	setAttr ".re" -type "float2" 22 1 ;
	setAttr ".n" -type "float2" 0.024 0.017519999 ;
createNode fractal -n "TradeFoundryMildSteelInclusion";
	rename -uid "C638B1E0-574E-96AC-6B21-FC9DCFB453CB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryMildSteelInclusionChart";
	rename -uid "EEC631A4-8E4B-989C-6220-D69320B97809";
	setAttr ".re" -type "float2" 32 5 ;
createNode ramp -n "TradeFoundryMildSteelInclusionGauge";
	rename -uid "783A5737-294E-73FE-D37E-B2A506B0377A";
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
createNode ramp -n "TradeFoundryMildSteelGrain";
	rename -uid "F868116B-C841-2052-0973-049A09E938EA";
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
createNode place2dTexture -n "TradeFoundryMildSteelGrainLayout";
	rename -uid "6D915123-EA40-6402-1DF9-23B75E049A81";
	setAttr ".re" -type "float2" 187 1 ;
	setAttr ".n" -type "float2" 0.0049999999 0.0036500001 ;
createNode fractal -n "TradeFoundryMildSteelEdge";
	rename -uid "28D178B8-7642-548F-7E43-0C9DBFD4D53D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryMildSteelEdgeChart";
	rename -uid "B4F83A74-5F47-5B34-5098-E48DDAE714BC";
	setAttr ".re" -type "float2" 352 28 ;
createNode ramp -n "TradeFoundryMildSteelEdgeGauge";
	rename -uid "2D2B66C0-224F-C22D-38A4-2DA4800824E0";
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
createNode plusMinusAverage -n "TradeFoundryMildSteelDraw";
	rename -uid "9555FA92-A643-B38E-A32E-22B5B835A2BD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryMildSteelDraw0";
	rename -uid "B93282F5-044A-329F-06F0-79979CF6D37B";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeFoundryMildSteelDraw1";
	rename -uid "559AA7E7-7044-405E-8C1F-6DB5F08C99BB";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeFoundryMildSteelRoller";
	rename -uid "42AD7E29-EE4E-4473-B1AD-D1BBD77C0FA2";
createNode plusMinusAverage -n "TradeFoundryMildSteelRibbon";
	rename -uid "1D2CEFE3-914E-BE1C-7961-EEAA6AAB4F30";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryMildSteelRibbon0";
	rename -uid "D03867D7-5E46-0520-DAC7-09A52D3B55B6";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeFoundryMildSteelRibbon1";
	rename -uid "CCA46493-A447-F97A-969A-89AA764EC5AA";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryMildSteelRibbon2";
	rename -uid "FE80915A-F34A-FDA7-536A-548CECD73A1B";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeFoundryMildSteelContact";
	rename -uid "38AC3BDE-714F-0BE9-2C47-B181E63C059C";
createNode plusMinusAverage -n "TradeFoundryMildSteelBearing";
	rename -uid "6598C294-AF43-3794-4FFC-159E8B6FBF68";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryMildSteelBearing0";
	rename -uid "BAC2A917-E441-1B48-2A53-CAAE935A6BFD";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryMildSteelBearing1";
	rename -uid "5BE10D5A-9842-D5E1-DAFF-08B652849243";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryMildSteelBearing2";
	rename -uid "00FC951B-8545-CABD-1EDA-B8AFAD63A38D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryMildSteelBearing3";
	rename -uid "BCD87772-D749-DB14-4A12-0D99D95B6E06";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryMildSteelProfile";
	rename -uid "3D2B63CA-A84E-7AE9-5486-8595B4B0110A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryMildSteelProfile0";
	rename -uid "1B8247A3-E348-A0A4-3A1A-50A01ABFF6EA";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryMildSteelProfile1";
	rename -uid "038951C6-3340-9EF4-3AC0-E0AAE72B75A1";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryMildSteelProfile2";
	rename -uid "6796C828-ED40-AD7D-835B-BA962C28B8B4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryMildSteelBodyColour";
	rename -uid "B63BE29E-2642-4A90-878F-219E186490CC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryMildSteelBodyColour0";
	rename -uid "25BB7DDC-4545-9E91-7B5D-828CBE50A1DE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryMildSteelBodyColour1";
	rename -uid "FD6822F3-E447-4857-2F9A-14B22A63D59D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryMildSteelBodyColour2";
	rename -uid "FB196963-5B4F-2161-C85E-A897A9A7D333";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryMildSteelBodyColour3";
	rename -uid "76279BEB-8845-80C1-8AD3-81B7FD0CC14C";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryMildSteelPigment";
	rename -uid "08E1A679-C047-B9BB-7ADB-64AC25746F99";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.072271854 0.086500458 0.099898726 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.29613826 0.33716363 0.3712377 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.53947949 0.57112485 0.60382736 ;
createNode ramp -n "TradeFoundryMildSteelScatter";
	rename -uid "3550BB11-CA4E-DEC6-9BE7-55B6858A5E89";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.45640001 0.45640001 0.45640001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.26320001 0.26320001 0.26320001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
createNode aiStandardSurface -n "TradeFoundryMildSteel";
	rename -uid "3962EA2B-3548-499A-4E1A-648C1D175F33";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 27 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.74 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.70999997854232788;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 0.74;
	setAttr ".coat_roughness" 0.17360000312328339;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Low carbon steel plate\", \"family\": \"Foundries and engineering\", \"finish\": \"Descaled and brushed\", \"heightCm\": 27.0, \"key\": \"FoundryMildSteel\", \"metalness\": 0.94, \"method\": \"pull\", \"name\": \"Mild steel\", \"palette\": [\"4c5359\", \"949da4\", \"c2c7cc\"], \"reliefCm\": 0.019, \"roughMax\": 0.49, \"roughMin\": 0.21, \"source\": \"Mild steel\", \"specularAnisotropy\": 0.71, \"specularIOR\": 1.51, \"structure\": \"Rolling tracks crossing a mill skin\", \"subsurface\": 0.0, \"thicknessCm\": 0.74, \"tools\": [\"swell4x1\", \"roll22~.024\", \"scale32x5\", \"file187~.005\", \"cord352x28\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradeFoundryMildSteelStrike";
	rename -uid "0ED219AB-2D4E-AF67-BC01-FDA45FD44321";
	setAttr ".bd" 0.018999999389052391;
createNode shadingEngine -n "TradeFoundryMildSteelSG";
	rename -uid "1C3D7919-7C49-F3A8-CB53-F58F2393C4D4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "C3A2AE29-B44F-5090-8CF8-7A9DD1714C80";
createNode polyCube -n "polyCube2";
	rename -uid "8471AC3E-5D4F-E18D-E299-EB8A9A3F0E26";
	setAttr ".w" 14;
	setAttr ".h" 0.74;
	setAttr ".d" 27;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryMildSteelReading";
	rename -uid "7FC1173D-A34D-5428-1A19-90A3140BFFC6";
	setAttr ".i1" -type "float3" 0.64263791 0.28455794 1 ;
createNode ramp -n "TradeFoundryCrucibleSteelBody";
	rename -uid "B922B8EF-264D-DF93-A85B-328CFB6A5A94";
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
createNode place2dTexture -n "TradeFoundryCrucibleSteelBodyLayout";
	rename -uid "020BC22C-CC43-3CF3-7FBE-EFB869AF0DA2";
	setAttr ".re" -type "float2" 2 3 ;
createNode ramp -n "TradeFoundryCrucibleSteelProcess";
	rename -uid "59255DEC-7D44-3A56-8641-5DA9F0724DAE";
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
createNode place2dTexture -n "TradeFoundryCrucibleSteelProcessLayout";
	rename -uid "0EA24914-D44E-64F2-2358-FF81454BA788";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 29.000000000000004;
	setAttr ".n" -type "float2" 0.017000001 0.01241 ;
createNode fractal -n "TradeFoundryCrucibleSteelInclusion";
	rename -uid "FE7FAEB7-2246-B6D4-A761-D3809EAA5E05";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCrucibleSteelInclusionChart";
	rename -uid "6F15AD21-434F-97F0-1CBC-F4B044F6FA3C";
	setAttr ".re" -type "float2" 31 23 ;
createNode ramp -n "TradeFoundryCrucibleSteelInclusionGauge";
	rename -uid "50A06ABF-D043-EAB9-6E46-A5B3FB409589";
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
createNode ramp -n "TradeFoundryCrucibleSteelGrain";
	rename -uid "0AB0C9BC-E44C-C365-339C-72BD7608C791";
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
createNode place2dTexture -n "TradeFoundryCrucibleSteelGrainLayout";
	rename -uid "58A9D350-ED48-13C2-AF1E-CCB3371D3D73";
	setAttr ".re" -type "float2" 86 91 ;
createNode ramp -n "TradeFoundryCrucibleSteelEdge";
	rename -uid "84938449-1741-FF18-E79F-828978DFCFB3";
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
createNode place2dTexture -n "TradeFoundryCrucibleSteelEdgeLayout";
	rename -uid "ABFFB9B4-F646-CDCF-028A-CDA51254A101";
	setAttr ".re" -type "float2" 266 1 ;
	setAttr ".r" 11;
createNode ramp -n "TradeFoundryCrucibleSteelPolisher";
	rename -uid "609AA157-794D-6945-F155-9C9B6E034F81";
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
createNode plusMinusAverage -n "TradeFoundryCrucibleSteelFacet";
	rename -uid "4C942BE0-9148-7743-F905-E88B7A4F99D9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCrucibleSteelFacet0";
	rename -uid "06BF41EB-2C4C-A59C-56B1-C1ABBC7F5670";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeFoundryCrucibleSteelFacet1";
	rename -uid "947FB02D-B349-1373-433A-6A981BA74044";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCrucibleSteelFacet2";
	rename -uid "3B7B3528-384C-B440-C34C-DD9656814AD9";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeFoundryCrucibleSteelGleam";
	rename -uid "FA52A49D-1A4A-234B-4893-BDA5D86B52D6";
createNode blendColors -n "TradeFoundryCrucibleSteelContact";
	rename -uid "9289EA45-BF42-C6AA-DDC7-AAB8B44B3412";
createNode plusMinusAverage -n "TradeFoundryCrucibleSteelBearing";
	rename -uid "B0CB0648-1D44-DB8B-CFD4-D882A16AFE27";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCrucibleSteelBearing0";
	rename -uid "09AFCF46-394E-B878-E3C7-A599CD79BB84";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryCrucibleSteelBearing1";
	rename -uid "88E08845-A741-9039-7282-98ABA72DA500";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCrucibleSteelBearing2";
	rename -uid "6C93009B-2949-89C4-5EC5-BF9670437A80";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryCrucibleSteelBearing3";
	rename -uid "D34EF719-7B45-B892-C03F-4984C95205F9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryCrucibleSteelProfile";
	rename -uid "2FAFFA59-FC40-DA6B-C52D-DEB7FE168F4C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCrucibleSteelProfile0";
	rename -uid "22E39DA9-234E-9E45-7BBE-9DB00E259F43";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryCrucibleSteelProfile1";
	rename -uid "0999D101-9B4C-FFDB-BAD6-7ABFC80902D4";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryCrucibleSteelProfile2";
	rename -uid "31F7EA67-9744-7D9E-B6F1-699886067255";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryCrucibleSteelBodyColour";
	rename -uid "1A2DE74C-CC4F-3484-94C8-B0AEEE866138";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCrucibleSteelBodyColour0";
	rename -uid "085D7D57-324B-1B30-2B99-C8ACE1CFD271";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryCrucibleSteelBodyColour1";
	rename -uid "272E2E8F-BE44-1277-386E-78ABFE7FCB48";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryCrucibleSteelBodyColour2";
	rename -uid "B22CF0D7-774E-77D7-65EB-8193B5B7C310";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryCrucibleSteelBodyColour3";
	rename -uid "F7DC1B7A-6148-8DB7-8E5F-EBA5CF8D0FB0";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryCrucibleSteelPigment";
	rename -uid "3AC7D160-924A-051F-D284-ABB0F91DE80E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13286832 0.12477182 0.13286832 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.48514995 0.46778381 0.44520119 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.73046076 0.72305512 0.7011019 ;
createNode ramp -n "TradeFoundryCrucibleSteelScatter";
	rename -uid "C87E09C7-CC45-F314-588C-21BC4D305338";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.32047999 0.32047999 0.32047999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.15074 0.15074 0.15074 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.104 0.104 0.104 ;
createNode aiStandardSurface -n "TradeFoundryCrucibleSteel";
	rename -uid "C24E3724-9346-3967-EE17-AEB686622368";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.96 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.52999997138977051;
	setAttr ".metalness" 0.99000000953674316;
	setAttr ".transmission_depth" 0.96;
	setAttr ".coat_roughness" 0.10100000351667404;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Remelted steel stock\", \"family\": \"Foundries and engineering\", \"finish\": \"Flat lapped\", \"heightCm\": 12.0, \"key\": \"FoundryCrucibleSteel\", \"metalness\": 0.99, \"method\": \"cut\", \"name\": \"Crucible steel\", \"palette\": [\"666366\", \"b9b6b2\", \"deddda\"], \"reliefCm\": 0.0064, \"roughMax\": 0.35, \"roughMin\": 0.104, \"source\": \"Crucible steel\", \"specularAnisotropy\": 0.53, \"specularIOR\": 1.52, \"structure\": \"Cast skin dressed by a broad wheel\", \"subsurface\": 0.0, \"thicknessCm\": 0.96, \"tools\": [\"ring2x3\", \"fly8@29~.017\", \"fleck31x23\", \"ring86x91\", \"file266@11\"], \"transmission\": 0.0, \"widthCm\": 9.4}";
createNode bump2d -n "TradeFoundryCrucibleSteelStrike";
	rename -uid "E8DF8571-9544-5137-4CFD-AE88C6FC9145";
	setAttr ".bd" 0.006399999838322401;
createNode shadingEngine -n "TradeFoundryCrucibleSteelSG";
	rename -uid "4D73CF1A-A24E-FC05-98C6-EFAA17413251";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "6BC97E8F-FF46-FD4F-F3B2-E3A6E2F60C27";
createNode polyCube -n "polyCube3";
	rename -uid "B2A5DEB9-944D-2472-5B05-D589AF25189C";
	setAttr ".w" 9.4;
	setAttr ".h" 0.96;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryCrucibleSteelReading";
	rename -uid "E1EF1AD1-234D-A6F3-3B8D-9BB4C56860C7";
	setAttr ".i1" -type "float3" 0.4887237 0.23243302 1 ;
createNode fractal -n "TradeFoundryHardenedSpringSteelBody";
	rename -uid "2EC7B1B0-0445-BE76-3C7A-5F9FC1AB3BA3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryHardenedSpringSteelBodyChart";
	rename -uid "03114E61-2243-7C53-302C-259C76FD1D7F";
	setAttr ".re" -type "float2" 3 1 ;
createNode ramp -n "TradeFoundryHardenedSpringSteelBodyGauge";
	rename -uid "76F8216F-2A4B-23FB-74D8-A9B13C8FC1AB";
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
createNode fractal -n "TradeFoundryHardenedSpringSteelProcess";
	rename -uid "426B94EE-A44D-63AE-CD7D-1A8A8726417C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryHardenedSpringSteelProcessChart";
	rename -uid "3BE94E5B-6048-06C1-C3D6-C7ACF7C0B202";
	setAttr ".re" -type "float2" 28 3 ;
createNode ramp -n "TradeFoundryHardenedSpringSteelProcessGauge";
	rename -uid "E6A54752-1F4F-E4D4-3020-D5938F460731";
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
createNode fractal -n "TradeFoundryHardenedSpringSteelInclusion";
	rename -uid "C7470CA9-0247-0E8C-DD9B-49A80FBEE610";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryHardenedSpringSteelInclusionChart";
	rename -uid "487218E8-C24C-B15D-D63F-70A1A9AA9E18";
	setAttr ".re" -type "float2" 19 4 ;
createNode ramp -n "TradeFoundryHardenedSpringSteelInclusionGauge";
	rename -uid "E7E501EA-E94C-557C-4980-DA84598C49A2";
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
createNode ramp -n "TradeFoundryHardenedSpringSteelGrain";
	rename -uid "CEC108F0-A24A-9D74-0EBC-F6943796A8DA";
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
createNode place2dTexture -n "TradeFoundryHardenedSpringSteelGrainLayout";
	rename -uid "4D6F729A-474C-E020-C979-1B8C75530AED";
	setAttr ".re" -type "float2" 163 1 ;
	setAttr ".n" -type "float2" 0.0020000001 0.0014600001 ;
createNode ramp -n "TradeFoundryHardenedSpringSteelEdge";
	rename -uid "92B38934-064C-AE99-4982-CD9FA9D8D117";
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
createNode place2dTexture -n "TradeFoundryHardenedSpringSteelEdgeLayout";
	rename -uid "4656C762-C643-4376-D51E-46964B4E81D3";
	setAttr ".re" -type "float2" 319 1 ;
	setAttr ".r" 3.0000000000000004;
createNode ramp -n "TradeFoundryHardenedSpringSteelCover";
	rename -uid "F14D75BA-7243-2719-C8FD-539DA8582335";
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
createNode plusMinusAverage -n "TradeFoundryHardenedSpringSteelRaisedCoat";
	rename -uid "BDC3A066-3040-DEE6-65E9-1C833399CC86";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryHardenedSpringSteelRaisedCoat0";
	rename -uid "5D56F984-5547-9401-AF8B-1DAE03304087";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryHardenedSpringSteelRaisedCoat1";
	rename -uid "86FEB60F-9041-18DB-0B8B-4FA19AC3E5CC";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeFoundryHardenedSpringSteelRaisedCoat2";
	rename -uid "6707D2B8-D448-13B3-7384-259125724A67";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeFoundryHardenedSpringSteelRaisedCoat3";
	rename -uid "9ED765C5-FF4D-5310-F5D1-24BFD8AA086F";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeFoundryHardenedSpringSteelGround";
	rename -uid "B2C840AA-2A46-B784-3E32-D2809EA53BBF";
createNode blendColors -n "TradeFoundryHardenedSpringSteelContact";
	rename -uid "566C606E-E74F-5A95-41CA-A5AA25ECE807";
createNode plusMinusAverage -n "TradeFoundryHardenedSpringSteelBearing";
	rename -uid "B437E5A8-C741-7061-A3B4-32AF79F9CCA5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryHardenedSpringSteelBearing0";
	rename -uid "CEE0F58A-B54F-4F8F-B664-968CFF2AC54A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryHardenedSpringSteelBearing1";
	rename -uid "48727E30-324F-E47A-C696-338B92702FD9";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryHardenedSpringSteelBearing2";
	rename -uid "A042EB40-3546-BBA4-9759-D1AB1D0D4B82";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryHardenedSpringSteelBearing3";
	rename -uid "B24AA82E-BB4B-6A6A-AFF9-828EFCBFF062";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryHardenedSpringSteelProfile";
	rename -uid "C817ADC5-5A49-67D6-8ECD-6BB3FC7FE2A9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryHardenedSpringSteelProfile0";
	rename -uid "94AA3A32-6940-4FFD-310D-0382138D8C2B";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryHardenedSpringSteelProfile1";
	rename -uid "065CB7CA-AF4C-7BAC-C41F-D39BE4E0EFFD";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryHardenedSpringSteelProfile2";
	rename -uid "92C096CF-994B-2C7B-2DC3-43A55CF1C36F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryHardenedSpringSteelBodyColour";
	rename -uid "0FD464B5-C845-B733-79AC-E38081B70B03";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryHardenedSpringSteelBodyColour0";
	rename -uid "61BA2BD1-4441-6A96-8959-DF9CED79B2F6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryHardenedSpringSteelBodyColour1";
	rename -uid "BDDBA7BA-5342-6470-948D-22804989B701";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryHardenedSpringSteelBodyColour2";
	rename -uid "022FA3DF-C645-B169-72E4-26ABFA182CD3";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryHardenedSpringSteelBodyColour3";
	rename -uid "F437AB8B-D04F-4E48-36AE-0FAC4D8CEFA9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryHardenedSpringSteelPigment";
	rename -uid "2D5ACEDD-7A42-F964-F905-E4AC8F937FB8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0097212177 0.017641954 0.035601314 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.059511237 0.095307469 0.18116425 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.25415209 0.28314874 0.40724021 ;
createNode ramp -n "TradeFoundryHardenedSpringSteelScatter";
	rename -uid "F7965460-8842-2884-B7D1-3E866D30C7E2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.35879999 0.35879999 0.35879999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.1794 0.1794 0.1794 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
createNode aiStandardSurface -n "TradeFoundryHardenedSpringSteel";
	rename -uid "81040640-2748-09F4-056B-86A004854EA8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.17 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.7100000381469727;
	setAttr ".specular_anisotropy" 0.79000002145767212;
	setAttr ".metalness" 0.87000000476837158;
	setAttr ".transmission_depth" 0.17;
	setAttr ".coat" 0.25999999046325684;
	setAttr ".coat_roughness" 0.11959999799728394;
	setAttr ".maker" -type "string" "{\"coat\": 0.26, \"composition\": \"Tempered high carbon strip\", \"family\": \"Foundries and engineering\", \"finish\": \"Longitudinal emery polish\", \"heightCm\": 12.0, \"key\": \"FoundryHardenedSpringSteel\", \"metalness\": 0.87, \"method\": \"layer\", \"name\": \"Hardened spring steel\", \"palette\": [\"192435\", \"455776\", \"8a91ab\"], \"reliefCm\": 0.0037, \"roughMax\": 0.39, \"roughMin\": 0.13, \"source\": \"Hardened spring steel\", \"specularAnisotropy\": 0.79, \"specularIOR\": 1.71, \"structure\": \"Tight drawing lines beneath an oxide bloom\", \"subsurface\": 0.0, \"thicknessCm\": 0.17, \"tools\": [\"swell3x1\", \"cord28x3\", \"vein19x4\", \"comb163~.002\", \"file319@3\"], \"transmission\": 0.0, \"widthCm\": 4.1}";
createNode bump2d -n "TradeFoundryHardenedSpringSteelStrike";
	rename -uid "DB6117EE-B24C-AABF-35D0-0F91A26A69BD";
	setAttr ".bd" 0.0037000000011175871;
createNode shadingEngine -n "TradeFoundryHardenedSpringSteelSG";
	rename -uid "942EDE1E-AD40-2A3A-67BA-7C85C1239D4B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "3588164D-0145-E408-8D45-EA9196EAD806";
createNode polyCube -n "polyCube4";
	rename -uid "962D075D-CC46-767A-6664-9AB5C00831F7";
	setAttr ".w" 4.1;
	setAttr ".h" 0.17;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryHardenedSpringSteelReading";
	rename -uid "D53BBAB7-6A40-390D-3042-0CA21DCF4335";
	setAttr ".i1" -type "float3" 0.60383457 0.2123193 1 ;
createNode fractal -n "TradeFoundryGalvanisedIronBody";
	rename -uid "B3708FB7-CF4D-6B1B-4719-098135BA0C30";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGalvanisedIronBodyChart";
	rename -uid "7B9F65A6-9240-087D-AFD7-61B7FA7E7709";
	setAttr ".re" -type "float2" 4 5 ;
createNode ramp -n "TradeFoundryGalvanisedIronBodyGauge";
	rename -uid "AFF16009-1B4D-5D97-C584-E6938DA59056";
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
createNode fractal -n "TradeFoundryGalvanisedIronProcess";
	rename -uid "C9ABB63E-F340-C786-12BC-4DA4C6F4A3B2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryGalvanisedIronProcessChart";
	rename -uid "939D1332-7B43-A641-7BAD-0BAE1119D9E7";
	setAttr ".re" -type "float2" 13 9 ;
createNode ramp -n "TradeFoundryGalvanisedIronProcessGauge";
	rename -uid "44FD3491-6248-4B56-1901-78BFE05BA58D";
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
createNode fractal -n "TradeFoundryGalvanisedIronInclusion";
	rename -uid "95DB969A-2D4B-F102-B58C-B8BF22F9135A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGalvanisedIronInclusionChart";
	rename -uid "9917C838-0142-364C-4A31-E9BE485D5656";
	setAttr ".re" -type "float2" 24 19 ;
createNode ramp -n "TradeFoundryGalvanisedIronInclusionGauge";
	rename -uid "937322FC-A540-C55B-11C7-64B071738042";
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
createNode ramp -n "TradeFoundryGalvanisedIronGrain";
	rename -uid "FA8C819E-6743-A391-8BCD-E39BF9DF9581";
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
createNode place2dTexture -n "TradeFoundryGalvanisedIronGrainLayout";
	rename -uid "47FC3491-7B4A-1C69-3021-6EB12C6691B3";
	setAttr ".re" -type "float2" 87 1 ;
	setAttr ".r" 27;
createNode fractal -n "TradeFoundryGalvanisedIronEdge";
	rename -uid "30DF9EFC-C044-33B9-4FC4-048E13FC0D81";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGalvanisedIronEdgeChart";
	rename -uid "D45BD0D5-C942-9D66-D656-C785BB8FB822";
	setAttr ".re" -type "float2" 207 98 ;
createNode ramp -n "TradeFoundryGalvanisedIronEdgeGauge";
	rename -uid "0EF6FC6B-6E4E-7589-E6B0-0DA48C05577C";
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
createNode ramp -n "TradeFoundryGalvanisedIronPlatelet";
	rename -uid "A4C601DA-0947-49DD-806D-2BB944225D59";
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
createNode blendColors -n "TradeFoundryGalvanisedIronFlakes";
	rename -uid "C70DC1B0-C347-7816-2485-FAA07F68CB44";
createNode plusMinusAverage -n "TradeFoundryGalvanisedIronSpecimen";
	rename -uid "091962F9-744C-AAEA-AAB0-398E4E3CE447";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGalvanisedIronSpecimen0";
	rename -uid "0FE7C56A-2B4C-DD82-28AA-1987EC8617CE";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeFoundryGalvanisedIronSpecimen1";
	rename -uid "4A8A1538-B446-0F71-E74D-B2B1F2B91B2E";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeFoundryGalvanisedIronSpecimen2";
	rename -uid "80A786D7-674C-7931-6BFE-6098B11A9928";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeFoundryGalvanisedIronContact";
	rename -uid "970F305C-5F4E-10BB-635A-729F194E094A";
createNode plusMinusAverage -n "TradeFoundryGalvanisedIronBearing";
	rename -uid "95CA5E9E-AE43-9178-619F-76818E711F12";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGalvanisedIronBearing0";
	rename -uid "9D4B688A-DB43-8C06-09E0-338396A1DE7E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryGalvanisedIronBearing1";
	rename -uid "50994719-5D4E-856D-5E55-5B94338BF2DE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryGalvanisedIronBearing2";
	rename -uid "5D9AD14D-F342-7942-CC54-DE87A8F78335";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryGalvanisedIronBearing3";
	rename -uid "60B8A4F9-3B4A-2CB0-841C-428AE69102A7";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryGalvanisedIronProfile";
	rename -uid "18D26545-1A46-22DC-E6FA-5BB3C7A66AB3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGalvanisedIronProfile0";
	rename -uid "324A6743-2645-E117-0536-EE8D69373C5F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryGalvanisedIronProfile1";
	rename -uid "3AB198C9-E746-0657-305B-AABAC5D73FD1";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryGalvanisedIronProfile2";
	rename -uid "B9177A59-A346-DEBC-BBA8-EA9BD417CA30";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryGalvanisedIronBodyColour";
	rename -uid "81EE88A0-6445-2130-38A4-75A80FF98529";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGalvanisedIronBodyColour0";
	rename -uid "115A5611-4C40-0A4D-266F-D4B4602C9493";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryGalvanisedIronBodyColour1";
	rename -uid "AC15342D-8147-5115-68B8-94BBD3095D0C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryGalvanisedIronBodyColour2";
	rename -uid "D3107DE3-AF4A-3590-B977-3E87D870E2C8";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryGalvanisedIronBodyColour3";
	rename -uid "AC89F0F7-3544-9504-4D8C-CEBF26E69D65";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryGalvanisedIronPigment";
	rename -uid "45FD2C7C-AC4D-F27E-2F9C-E093D0D8BD20";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.11697067 0.14995979 0.18447499 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.35153261 0.42326766 0.45078579 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.71569347 0.76815116 0.74540418 ;
createNode ramp -n "TradeFoundryGalvanisedIronScatter";
	rename -uid "1359EB2F-6C4D-3CE7-132F-88841D91E416";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.4752 0.4752 0.4752 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.27509999 0.27509999 0.27509999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
createNode aiStandardSurface -n "TradeFoundryGalvanisedIron";
	rename -uid "960FAC52-4944-9050-AC8F-43BF7845C35A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.083 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4900000095367432;
	setAttr ".specular_anisotropy" 0.2199999988079071;
	setAttr ".metalness" 0.81000000238418579;
	setAttr ".transmission_depth" 0.083;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.18140000104904175;
	setAttr ".maker" -type "string" "{\"coat\": 0.08, \"composition\": \"Thin zinc over iron\", \"family\": \"Foundries and engineering\", \"finish\": \"Bright bath skin\", \"heightCm\": 15.0, \"key\": \"FoundryGalvanisedIron\", \"metalness\": 0.81, \"method\": \"flake\", \"name\": \"Galvanised iron\", \"palette\": [\"606c77\", \"a0aeb3\", \"dce3e0\"], \"reliefCm\": 0.016, \"roughMax\": 0.51, \"roughMin\": 0.22, \"source\": \"Galvanised iron\", \"specularAnisotropy\": 0.22, \"specularIOR\": 1.49, \"structure\": \"Spangle islands grow into each other\", \"subsurface\": 0.0, \"thicknessCm\": 0.083, \"tools\": [\"fleck4x5\", \"rind13x9\", \"scale24x19\", \"tooth87@27\", \"fleck207x98\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradeFoundryGalvanisedIronStrike";
	rename -uid "DA9F2205-BF4B-4798-6C18-84ACAFA48C33";
	setAttr ".bd" 0.016000000759959221;
createNode shadingEngine -n "TradeFoundryGalvanisedIronSG";
	rename -uid "2B96DD6E-5440-7F1E-006B-19A66251D3F1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "811B5F20-FB41-FD42-E34F-F2BA68F8A3EB";
createNode polyCube -n "polyCube5";
	rename -uid "A0176FF8-304E-6448-8592-D5BDBBB1749D";
	setAttr ".w" 13;
	setAttr ".h" 0.083;
	setAttr ".d" 15;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryGalvanisedIronReading";
	rename -uid "9E58A107-D742-66BF-0EAC-B288539D7664";
	setAttr ".i1" -type "float3" 0.65231019 0.27420855 1 ;
createNode ramp -n "TradeFoundryTinplateBody";
	rename -uid "C9F6D975-7442-4A7F-3B2C-44A9A2D8B5D2";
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
createNode place2dTexture -n "TradeFoundryTinplateBodyLayout";
	rename -uid "79D584B7-C442-DF38-1F46-DC9136A81113";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeFoundryTinplateProcess";
	rename -uid "1F3F5714-CA4C-CA66-40C1-EE8FB8BE8403";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryTinplateProcessChart";
	rename -uid "6114E66D-B942-82A1-C551-0B8824DD8CA5";
	setAttr ".re" -type "float2" 6 27 ;
createNode ramp -n "TradeFoundryTinplateProcessGauge";
	rename -uid "AD177F15-CC4C-1B65-2CF1-5D8E757E8868";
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
createNode fractal -n "TradeFoundryTinplateInclusion";
	rename -uid "1D095F93-024D-3960-B125-F7BC6ED28208";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryTinplateInclusionChart";
	rename -uid "20FAA0E0-4347-0BDF-BCF4-2985348548C0";
	setAttr ".re" -type "float2" 17 17 ;
createNode ramp -n "TradeFoundryTinplateInclusionGauge";
	rename -uid "67D10F2B-0140-E3E1-C949-A09DC64736A2";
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
createNode ramp -n "TradeFoundryTinplateGrain";
	rename -uid "1643272D-AE4C-2E48-D44A-EF8579C81434";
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
createNode place2dTexture -n "TradeFoundryTinplateGrainLayout";
	rename -uid "5CEBE9EB-F445-9C5E-744A-6CAEA2F64A85";
	setAttr ".re" -type "float2" 94 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode fractal -n "TradeFoundryTinplateEdge";
	rename -uid "B78BDDE4-CC4F-0925-B1BA-FE8261CF37FF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryTinplateEdgeChart";
	rename -uid "F6B4AFAA-1841-4898-9658-2C82E07EB3CD";
	setAttr ".re" -type "float2" 315 142 ;
createNode ramp -n "TradeFoundryTinplateEdgeGauge";
	rename -uid "BD103C7C-744A-0626-076E-EBAC448EE1BE";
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
createNode ramp -n "TradeFoundryTinplateCover";
	rename -uid "CD27FEA4-AF48-A393-28D8-C58D109206CA";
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
createNode plusMinusAverage -n "TradeFoundryTinplateRaisedCoat";
	rename -uid "0B2C992E-B046-A46C-1D67-ADB1898420BC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinplateRaisedCoat0";
	rename -uid "A8CEBCB5-084C-6034-F4F1-32AD6560CDBD";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryTinplateRaisedCoat1";
	rename -uid "DCE623D2-9347-3D47-079A-2C822A71AAFC";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeFoundryTinplateRaisedCoat2";
	rename -uid "5774970C-8246-9E44-EA68-BC92417E9398";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeFoundryTinplateRaisedCoat3";
	rename -uid "B4B692B9-6D49-9065-565D-C28F158D3B61";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeFoundryTinplateGround";
	rename -uid "96B40717-EE4E-7540-9E94-14885E756DC9";
createNode blendColors -n "TradeFoundryTinplateContact";
	rename -uid "CD8C524D-2F42-9D9A-5BCF-06BC23077B97";
createNode plusMinusAverage -n "TradeFoundryTinplateBearing";
	rename -uid "D49A73C3-AF46-213F-FFC7-E39BEBF91D57";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinplateBearing0";
	rename -uid "0E7C1287-A449-17F7-5578-92B89231D3B6";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryTinplateBearing1";
	rename -uid "20D7739A-A449-D26A-642D-EC994E096063";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryTinplateBearing2";
	rename -uid "5C8E3ABC-C04A-22D2-3C56-F8A8AD3F0029";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryTinplateBearing3";
	rename -uid "E2359AB7-6045-A36E-9319-008CF9A25735";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryTinplateProfile";
	rename -uid "98196CA0-684B-123D-07E3-D0895B4590FB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryTinplateProfile0";
	rename -uid "785139F0-7241-0D5E-B105-4DAB6A2E1AD3";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryTinplateProfile1";
	rename -uid "D3212C43-9949-4104-8F08-6C86F25D89D6";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryTinplateProfile2";
	rename -uid "128A4984-9B43-16B6-188D-FAB15ECD773D";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryTinplateBodyColour";
	rename -uid "F2E19AE5-C54B-CDA5-7797-A9B86534FB2A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinplateBodyColour0";
	rename -uid "0F963C8F-0345-B5E4-6D69-4580D7E207A1";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryTinplateBodyColour1";
	rename -uid "17F00DE2-2047-D057-CBCB-2385C36B66D4";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryTinplateBodyColour2";
	rename -uid "194F84FD-2A48-F790-7ABE-B08B1C952F71";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryTinplateBodyColour3";
	rename -uid "9C28483F-2240-63DB-FD74-8C9BC85D3477";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryTinplatePigment";
	rename -uid "02A6723F-FD4A-3B88-8377-3BA055BA7161";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.18116425 0.19120169 0.20863687 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.52099556 0.56471151 0.57758045 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.7529422 0.76815116 0.73791039 ;
createNode ramp -n "TradeFoundryTinplateScatter";
	rename -uid "6B290461-D54A-4F96-62A4-77BAA985B216";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34119999 0.34119999 0.34119999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17560001 0.17560001 0.17560001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
createNode aiStandardSurface -n "TradeFoundryTinplate";
	rename -uid "F898127B-A14D-4E49-4FF9-D5BE251A6FC6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.034 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.47999998927116394;
	setAttr ".metalness" 0.87999999523162842;
	setAttr ".transmission_depth" 0.034;
	setAttr ".coat" 0.090000003576278687;
	setAttr ".coat_roughness" 0.11680000275373459;
	setAttr ".maker" -type "string" "{\"coat\": 0.09, \"composition\": \"Tinned low carbon steel sheet\", \"family\": \"Foundries and engineering\", \"finish\": \"Buffed silvery skin\", \"heightCm\": 12.0, \"key\": \"FoundryTinplate\", \"metalness\": 0.88, \"method\": \"layer\", \"name\": \"Tinplate\", \"palette\": [\"76797e\", \"bfc6c8\", \"e1e3df\"], \"reliefCm\": 0.0047, \"roughMax\": 0.37, \"roughMin\": 0.13, \"source\": \"Tinplate\", \"specularAnisotropy\": 0.48, \"specularIOR\": 1.52, \"structure\": \"Wiped coat over rolled streaks\", \"subsurface\": 0.0, \"thicknessCm\": 0.034, \"tools\": [\"lap3@90\", \"cord6x27\", \"blow17\", \"fold94@90~.009\", \"pore315x142\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradeFoundryTinplateStrike";
	rename -uid "7216335D-1E4F-A08A-D7F9-008EC8CA5C3A";
	setAttr ".bd" 0.0046999999321997166;
createNode shadingEngine -n "TradeFoundryTinplateSG";
	rename -uid "FD830430-224A-7DBB-AB5E-68A384E57AAB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "8C439DA2-7641-53BB-1724-9CA77C7C5CE3";
createNode polyCube -n "polyCube6";
	rename -uid "FA69E735-7348-321C-985E-7FA2C2E22FB8";
	setAttr ".w" 12;
	setAttr ".h" 0.034;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryTinplateReading";
	rename -uid "379B23AD-BD41-7276-59C7-34B22C69B325";
	setAttr ".i1" -type "float3" 0.57711667 0.24072716 1 ;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetBody";
	rename -uid "5D5C67A9-0341-2312-DC8E-F18FA9B65035";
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
createNode place2dTexture -n "TradeFoundryCorrugatedGalvanisedSheetBodyLayout";
	rename -uid "AAD5CA31-844C-2BF3-FDF7-228444204C09";
	setAttr ".re" -type "float2" 5 1 ;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetProcess";
	rename -uid "50EBABEB-9841-AD5A-F632-4EBE194E1EA0";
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
createNode place2dTexture -n "TradeFoundryCorrugatedGalvanisedSheetProcessLayout";
	rename -uid "941DCE52-0649-7CB3-9861-899317348F64";
	setAttr ".re" -type "float2" 18 1 ;
	setAttr ".n" -type "float2" 0.0049999999 0.0036500001 ;
createNode fractal -n "TradeFoundryCorrugatedGalvanisedSheetInclusion";
	rename -uid "9F0EFACA-BA4B-2C2E-EE80-EEAF64416AA7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCorrugatedGalvanisedSheetInclusionChart";
	rename -uid "AF391407-9348-5F34-F03D-8A9DB31DA019";
	setAttr ".re" -type "float2" 28 35 ;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge";
	rename -uid "160BBC25-C643-2C58-20CD-2D9CBABEE4CE";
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
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetGrain";
	rename -uid "FDDA1B43-4F4C-5858-DCE0-608121172B8A";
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
createNode place2dTexture -n "TradeFoundryCorrugatedGalvanisedSheetGrainLayout";
	rename -uid "09E97E72-A34D-0B26-E40C-5C8D87FD7B4A";
	setAttr ".re" -type "float2" 167 1 ;
	setAttr ".r" -2;
createNode fractal -n "TradeFoundryCorrugatedGalvanisedSheetEdge";
	rename -uid "53DE687D-C34A-A7E4-842F-5FAA975BE4AB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCorrugatedGalvanisedSheetEdgeChart";
	rename -uid "8202E49F-A247-ABD5-940C-A3BD67351B0F";
	setAttr ".re" -type "float2" 318 245 ;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge";
	rename -uid "942C7255-EC4C-3C70-8764-749D1F980687";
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
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetPress";
	rename -uid "20C8E671-244F-944F-237D-7AB96280789B";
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
createNode plusMinusAverage -n "TradeFoundryCorrugatedGalvanisedSheetImpression";
	rename -uid "0F084EAC-D349-E575-629A-33AD90B5A9B5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetImpression0";
	rename -uid "06E3AE12-EC48-F7D6-F240-A4AE493AC219";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetImpression1";
	rename -uid "3AF8AC63-174A-EB59-5BDD-6DA2B43A74E5";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetImpression2";
	rename -uid "EFE14F42-F448-739C-D9DA-7B8DB65C7DBC";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeFoundryCorrugatedGalvanisedSheetVent";
	rename -uid "8B3BE4FA-6C45-100B-9A87-5B91CE7B680C";
createNode blendColors -n "TradeFoundryCorrugatedGalvanisedSheetContact";
	rename -uid "D0B1CECD-A640-B90A-837A-65823D580CF5";
createNode plusMinusAverage -n "TradeFoundryCorrugatedGalvanisedSheetBearing";
	rename -uid "B3F711BA-4B4A-B527-B895-6280EC222E81";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBearing0";
	rename -uid "BFA0954E-624E-2E4C-4A1E-3EB88EF67EDF";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBearing1";
	rename -uid "9CAE1CB9-8A47-28EB-6221-919C77C2D1B7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBearing2";
	rename -uid "E81C30DF-1245-73E0-10C2-0BAD43A7EB6B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBearing3";
	rename -uid "B09CC6C9-1246-A6BA-E678-C388DBE39BF0";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryCorrugatedGalvanisedSheetProfile";
	rename -uid "7FCCAF43-E34A-F241-A1D6-2A81E8A77567";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetProfile0";
	rename -uid "F4F905CF-0D47-38ED-2BD2-F6A752470AE5";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetProfile1";
	rename -uid "B10EECAA-0544-452F-E595-8A962459B692";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetProfile2";
	rename -uid "4EA6659C-3E4B-CD22-B424-E3BE169095BD";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryCorrugatedGalvanisedSheetBodyColour";
	rename -uid "40BE6FD8-D940-E735-328A-668C68595EC4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBodyColour0";
	rename -uid "00C6D0DB-9E48-9DCB-5243-B49E6BC96C28";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBodyColour1";
	rename -uid "C8ACF8DF-EB49-FDA1-6BBF-E899CE779EA8";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBodyColour2";
	rename -uid "B22C03D4-F040-331E-C813-B1AAC8F8D034";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryCorrugatedGalvanisedSheetBodyColour3";
	rename -uid "DE349EAF-154C-A98E-6E19-87AED304CD1B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetPigment";
	rename -uid "A7A09DB9-6447-9948-3519-D6A1B336F776";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.059511237 0.088655584 0.11953843 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.24620132 0.30498731 0.33716363 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.60382736 0.65140563 0.65140563 ;
createNode ramp -n "TradeFoundryCorrugatedGalvanisedSheetScatter";
	rename -uid "3D0745C6-554C-D7BE-39AF-1DBB427E6A73";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.52999997 0.52999997 0.52999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.49592 0.49592 0.49592 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.29995999 0.29995999 0.29995999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.24600001 0.24600001 0.24600001 ;
createNode aiStandardSurface -n "TradeFoundryCorrugatedGalvanisedSheet";
	rename -uid "77C80524-524A-A356-E03A-B3A92E414AAD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 38.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 27 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.093 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5119999647140503;
	setAttr ".specular_anisotropy" 0.43000000715255737;
	setAttr ".metalness" 0.81999999284744263;
	setAttr ".transmission_depth" 0.093;
	setAttr ".coat" 0.070000000298023224;
	setAttr ".coat_roughness" 0.19720000028610229;
	setAttr ".maker" -type "string" "{\"coat\": 0.07, \"composition\": \"Corrugated zinc coated iron\", \"family\": \"Foundries and engineering\", \"finish\": \"Fine roller seams and cooling spangle\", \"heightCm\": 27.0, \"key\": \"FoundryCorrugatedGalvanisedSheet\", \"metalness\": 0.82, \"method\": \"stamp\", \"name\": \"Corrugated galvanised sheet\", \"palette\": [\"455461\", \"88969d\", \"ccd3d3\"], \"reliefCm\": 1.86, \"roughMax\": 0.53, \"roughMin\": 0.246, \"source\": \"Corrugated galvanised sheet\", \"specularAnisotropy\": 0.43, \"specularIOR\": 1.512, \"structure\": \"Rounded troughs across a continuous sheet\", \"subsurface\": 0.0, \"thicknessCm\": 0.093, \"tools\": [\"flute5\", \"roll18~.005\", \"scale28x35\", \"file167@-2\", \"fleck318x245\"], \"transmission\": 0.0, \"widthCm\": 38.1}";
createNode bump2d -n "TradeFoundryCorrugatedGalvanisedSheetStrike";
	rename -uid "D053C268-8148-2426-2795-EFB22D1C79B5";
	setAttr ".bd" 1.8600000143051147;
createNode shadingEngine -n "TradeFoundryCorrugatedGalvanisedSheetSG";
	rename -uid "79EBC6CB-2740-A470-513A-3285860A9B0E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "707887EA-1745-A7FA-6C66-A3A735BF28BE";
createNode polyCube -n "polyCube7";
	rename -uid "9E298CA4-B94C-1CC5-8A88-719004A94249";
	setAttr ".w" 38.1;
	setAttr ".h" 0.093;
	setAttr ".d" 27;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryCorrugatedGalvanisedSheetReading";
	rename -uid "996E8B7A-0340-376A-46DB-38BA703F988E";
	setAttr ".i1" -type "float3" 0.33867046 0.38931412 1 ;
createNode ramp -n "TradeFoundryTinnedCopperBody";
	rename -uid "C65B5F15-1642-5F71-DF07-C29E68C35E7C";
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
createNode place2dTexture -n "TradeFoundryTinnedCopperBodyLayout";
	rename -uid "6F1879B0-A043-11D0-EBA4-3287C0DABF22";
	setAttr ".re" -type "float2" 4 7 ;
	setAttr ".n" -type "float2" 0.061000001 0.044530001 ;
createNode ramp -n "TradeFoundryTinnedCopperProcess";
	rename -uid "FF686E78-5942-DA5F-CE42-1DAD887F0960";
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
createNode place2dTexture -n "TradeFoundryTinnedCopperProcessLayout";
	rename -uid "613A47E2-8E40-1FE3-3590-0BB6731DB4FC";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".r" -22;
	setAttr ".n" -type "float2" 0.088 0.064240001 ;
createNode fractal -n "TradeFoundryTinnedCopperInclusion";
	rename -uid "2A201261-C945-CAE1-F5FE-57B5194783C5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryTinnedCopperInclusionChart";
	rename -uid "81B77578-A043-800B-24AD-88AFA0EC5E21";
	setAttr ".re" -type "float2" 24 12 ;
createNode ramp -n "TradeFoundryTinnedCopperInclusionGauge";
	rename -uid "9DCD24FF-2D46-5839-90F9-0E919354109C";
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
createNode ramp -n "TradeFoundryTinnedCopperGrain";
	rename -uid "53FEF29D-0344-7C6A-E6E4-A0842B4A370E";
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
createNode place2dTexture -n "TradeFoundryTinnedCopperGrainLayout";
	rename -uid "A016DBB1-1F4A-BAA1-4203-E1800D1AD069";
	setAttr ".re" -type "float2" 108 1 ;
	setAttr ".r" -22;
	setAttr ".n" -type "float2" 0.027000001 0.019710001 ;
createNode fractal -n "TradeFoundryTinnedCopperEdge";
	rename -uid "7EA22455-D04C-C2DC-6C10-EEBD695D37FE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryTinnedCopperEdgeChart";
	rename -uid "2957F73F-1D44-31C8-CD41-52A6B85A9265";
	setAttr ".re" -type "float2" 243 243 ;
createNode ramp -n "TradeFoundryTinnedCopperEdgeGauge";
	rename -uid "4E51CB2F-1A4D-B9AD-ED44-59BA1737CD7B";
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
createNode ramp -n "TradeFoundryTinnedCopperCover";
	rename -uid "FE5FBE11-BC44-A2A7-74B0-3DA312E1DEFC";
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
createNode plusMinusAverage -n "TradeFoundryTinnedCopperRaisedCoat";
	rename -uid "13913C16-0048-9EA1-25E2-4A802C393EA9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinnedCopperRaisedCoat0";
	rename -uid "F8066DDC-414C-55CF-9F4D-92A6333986D3";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryTinnedCopperRaisedCoat1";
	rename -uid "9DCAE17D-8649-9EA2-C61E-7DB9D8BE3664";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeFoundryTinnedCopperRaisedCoat2";
	rename -uid "49EEE076-1C4E-6960-13F5-F08F253EB2FB";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeFoundryTinnedCopperRaisedCoat3";
	rename -uid "79B327E5-D74F-9B19-90AB-42958D0F6A6F";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeFoundryTinnedCopperGround";
	rename -uid "0BCAEB1F-C24B-1F34-04FE-2886E65482E6";
createNode blendColors -n "TradeFoundryTinnedCopperContact";
	rename -uid "F839BED3-984A-B185-D4AA-2F9556592434";
createNode plusMinusAverage -n "TradeFoundryTinnedCopperBearing";
	rename -uid "F9D6AD6B-EA41-4E4C-269B-2FA6E8A2C9F7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinnedCopperBearing0";
	rename -uid "BAD3F640-5F4B-CACD-8375-269420377D03";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryTinnedCopperBearing1";
	rename -uid "0EFB16CD-7E41-7170-A147-D5A950F8867F";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryTinnedCopperBearing2";
	rename -uid "7A4A0CBB-8D43-EFF8-2548-939C494221A7";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryTinnedCopperBearing3";
	rename -uid "E1A5BF00-244C-9B99-A09E-9CBF9B94DEE6";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryTinnedCopperProfile";
	rename -uid "8CCB2750-064C-2067-3EDD-4A89AD7A8735";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryTinnedCopperProfile0";
	rename -uid "DB846DEE-F344-FC24-5D72-3EB2E7160568";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryTinnedCopperProfile1";
	rename -uid "2AD5602F-F64D-D9BB-0941-BD96939667B2";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryTinnedCopperProfile2";
	rename -uid "279BC124-AD41-50D4-6811-BE827FBFE73B";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryTinnedCopperBodyColour";
	rename -uid "423AF532-B346-5EB4-1D68-5D82AE81CC60";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryTinnedCopperBodyColour0";
	rename -uid "A31DEE58-9A4C-2858-5E4D-15957E024B21";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryTinnedCopperBodyColour1";
	rename -uid "BA63B62C-E248-F327-F56F-C7A71CBAA9CA";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryTinnedCopperBodyColour2";
	rename -uid "6E8CB848-3D41-373E-7345-CC9843655D17";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryTinnedCopperBodyColour3";
	rename -uid "1E495D16-5444-6796-4198-8F8EBC61FD97";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryTinnedCopperPigment";
	rename -uid "3C2952D0-644B-CD89-B85A-8589425DCDC7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.2663556 0.08021982 0.052860647 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.54572445 0.50288647 0.43965718 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74540418 0.73046076 0.65837485 ;
createNode ramp -n "TradeFoundryTinnedCopperScatter";
	rename -uid "CAEE2CE7-5740-8A95-8E43-1F98DCAABAF4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.5104 0.5104 0.5104 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.2827 0.2827 0.2827 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
createNode aiStandardSurface -n "TradeFoundryTinnedCopper";
	rename -uid "5E5E5C3F-5642-7BA4-21C2-8B9CF04BAD7A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.155 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.37000000476837158;
	setAttr ".metalness" 0.8399999737739563;
	setAttr ".transmission_depth" 0.155;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.18700000643730164;
	setAttr ".maker" -type "string" "{\"coat\": 0.08, \"composition\": \"Copper plate with a tin lining\", \"family\": \"Foundries and engineering\", \"finish\": \"Satin wipe\", \"heightCm\": 12.0, \"key\": \"FoundryTinnedCopper\", \"metalness\": 0.84, \"method\": \"layer\", \"name\": \"Tinned copper\", \"palette\": [\"8d5041\", \"c3bcb1\", \"e0ded4\"], \"reliefCm\": 0.018, \"roughMax\": 0.55, \"roughMin\": 0.22, \"source\": \"Tinned copper\", \"specularAnisotropy\": 0.37, \"specularIOR\": 1.54, \"structure\": \"Lapped wiping strokes over hammered stock\", \"subsurface\": 0.0, \"thicknessCm\": 0.155, \"tools\": [\"dome4x7~.061\", \"lap7@-22~.088\", \"blow24x12\", \"comb108@-22~.027\", \"pore243\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeFoundryTinnedCopperStrike";
	rename -uid "E78B1B54-5341-75C9-0736-189C649D0280";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "TradeFoundryTinnedCopperSG";
	rename -uid "D4E6BFF7-1046-8E6D-7A0F-4D940E17B7B8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "824C8656-524E-44B4-51CD-208064607A94";
createNode polyCube -n "polyCube8";
	rename -uid "ACA34DAE-C34F-9E8B-D485-198E0135C99D";
	setAttr ".w" 9;
	setAttr ".h" 0.155;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryTinnedCopperReading";
	rename -uid "3C2AF80D-194F-0FEC-6402-B182B6340ADE";
	setAttr ".i1" -type "float3" 0.52587414 0.39139587 1 ;
createNode fractal -n "TradeFoundryRolledZincBody";
	rename -uid "3157CFB8-1B47-4237-12D7-B5A14699E947";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryRolledZincBodyChart";
	rename -uid "476898C1-9945-2D09-BA19-E4BCDB9B25D7";
	setAttr ".re" -type "float2" 3 11 ;
createNode ramp -n "TradeFoundryRolledZincBodyGauge";
	rename -uid "E7F5F3D2-A841-67D3-30F1-269FD03EFD49";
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
createNode ramp -n "TradeFoundryRolledZincProcess";
	rename -uid "3D063F49-6A49-5268-536B-7CB39CB276E2";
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
createNode place2dTexture -n "TradeFoundryRolledZincProcessLayout";
	rename -uid "92C797FD-1A41-96C1-C385-F398C17A7151";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".n" -type "float2" 0.027000001 0.019710001 ;
createNode fractal -n "TradeFoundryRolledZincInclusion";
	rename -uid "8D49A25B-9542-D634-4522-E6BFB04A0555";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryRolledZincInclusionChart";
	rename -uid "11428564-6F4B-0B88-D07A-B98FD9C6E013";
	setAttr ".re" -type "float2" 41 9 ;
createNode ramp -n "TradeFoundryRolledZincInclusionGauge";
	rename -uid "5540EC02-E94A-9AB5-C8DC-D78D33AA19D7";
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
createNode ramp -n "TradeFoundryRolledZincGrain";
	rename -uid "C9329878-0745-D36B-883A-628AC02C9DC2";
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
createNode place2dTexture -n "TradeFoundryRolledZincGrainLayout";
	rename -uid "EACC044A-E64B-038B-5333-20AC8E8DBDC8";
	setAttr ".re" -type "float2" 116 1 ;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode fractal -n "TradeFoundryRolledZincEdge";
	rename -uid "798F8AAA-7843-68F5-D9CE-279AAA9A9E54";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryRolledZincEdgeChart";
	rename -uid "314ABF1C-FA41-E728-5ABC-599C1BDC331C";
	setAttr ".re" -type "float2" 246 78 ;
createNode ramp -n "TradeFoundryRolledZincEdgeGauge";
	rename -uid "C73AC864-6845-2B97-C0E7-2D9C3FA6BB72";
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
createNode plusMinusAverage -n "TradeFoundryRolledZincDraw";
	rename -uid "ED8F4247-524D-377E-DB36-36847BAC408D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryRolledZincDraw0";
	rename -uid "3333D081-5A4E-4BC3-CE9A-E78F12941AFE";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeFoundryRolledZincDraw1";
	rename -uid "0407565E-DA4F-4705-6A63-60AF82AFC175";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeFoundryRolledZincRoller";
	rename -uid "8AF79F90-4743-25AD-3267-99AA5B63F567";
createNode plusMinusAverage -n "TradeFoundryRolledZincRibbon";
	rename -uid "9531B418-7649-A65A-93AA-1AB622CD37C4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryRolledZincRibbon0";
	rename -uid "4F30887D-CF4A-AC85-E77F-3CBBE74C26F7";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeFoundryRolledZincRibbon1";
	rename -uid "CFB7D9ED-8040-C048-8335-89966B9543D9";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryRolledZincRibbon2";
	rename -uid "50E0C424-7641-35CE-4FF2-77B519247999";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeFoundryRolledZincContact";
	rename -uid "6C5F8DF3-AE40-72FD-702E-7596DF33E724";
createNode plusMinusAverage -n "TradeFoundryRolledZincBearing";
	rename -uid "3FE07BD6-B640-CBEE-420E-049990DC9FE6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryRolledZincBearing0";
	rename -uid "CD906A10-2B4B-4221-BC8E-94BF2D507109";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryRolledZincBearing1";
	rename -uid "3A7BC173-E741-4F9A-FAD9-D4908610B869";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryRolledZincBearing2";
	rename -uid "21F27AEE-6F45-5AF3-423B-00922CBFE03E";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryRolledZincBearing3";
	rename -uid "C6F88119-E54A-E60F-2716-5392365E11EA";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryRolledZincProfile";
	rename -uid "6ADA21A9-D040-F2C2-A85E-81A73FF5B75C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryRolledZincProfile0";
	rename -uid "53BF40AD-7F4D-BB2A-1F58-FBB873A0433C";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryRolledZincProfile1";
	rename -uid "3CEF0DE0-8941-15D2-0063-3F9C9FA44C79";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryRolledZincProfile2";
	rename -uid "3C51C776-3C46-AACE-1D2E-3BBE70D9EF11";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryRolledZincBodyColour";
	rename -uid "D44ECB31-044A-861F-739D-FC98C3FC001B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryRolledZincBodyColour0";
	rename -uid "18A6E4D7-9341-5F6D-8065-1FABA548628B";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryRolledZincBodyColour1";
	rename -uid "5F6B02E6-0848-2002-72FD-0B9BFF981E8A";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryRolledZincBodyColour2";
	rename -uid "AC944F87-0C47-308C-1970-35942E47E9FF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryRolledZincBodyColour3";
	rename -uid "C09022BD-3A40-80EF-7731-EF836C39AB4B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryRolledZincPigment";
	rename -uid "A224D303-D847-46D9-83CE-EA9BFCFC377E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.11697067 0.14412847 0.18116425 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.32314321 0.38642943 0.40724021 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.62396038 0.65837485 0.64447969 ;
createNode ramp -n "TradeFoundryRolledZincScatter";
	rename -uid "E690732E-E842-06F2-6C17-16A593B26ED8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.5176 0.5176 0.5176 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.33129999 0.33129999 0.33129999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
createNode aiStandardSurface -n "TradeFoundryRolledZinc";
	rename -uid "153C850C-C541-A709-9721-9F987B11D91A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.089 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.54000002145767212;
	setAttr ".metalness" 0.81999999284744263;
	setAttr ".transmission_depth" 0.089;
	setAttr ".coat_roughness" 0.21699999272823334;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Zinc sheet\", \"family\": \"Foundries and engineering\", \"finish\": \"Satin draw\", \"heightCm\": 19.0, \"key\": \"FoundryRolledZinc\", \"metalness\": 0.82, \"method\": \"pull\", \"name\": \"Rolled zinc\", \"palette\": [\"606a76\", \"9aa7ab\", \"cfd4d2\"], \"reliefCm\": 0.009, \"roughMax\": 0.55, \"roughMin\": 0.28, \"source\": \"Rolled zinc\", \"specularAnisotropy\": 0.54, \"specularIOR\": 1.51, \"structure\": \"Mill compression and flattened edge lines\", \"subsurface\": 0.0, \"thicknessCm\": 0.089, \"tools\": [\"swell3x11\", \"hatch8~.027\", \"fleck41x9\", \"rib116~.009\", \"vein246x78\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradeFoundryRolledZincStrike";
	rename -uid "3F3E3C42-5B49-9580-96C0-58A9D2983A0C";
	setAttr ".bd" 0.008999999612569809;
createNode shadingEngine -n "TradeFoundryRolledZincSG";
	rename -uid "97586895-3B41-BCEE-47A4-C4B8E70E38EA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "80BFC2C6-EC40-E25D-24C9-708BF3A41A92";
createNode polyCube -n "polyCube9";
	rename -uid "6B78FC9E-5E44-0288-6A54-09AAACC1CEA5";
	setAttr ".w" 11;
	setAttr ".h" 0.089;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryRolledZincReading";
	rename -uid "434C5FEC-D443-BD89-3C93-DDBBC4FE1F7A";
	setAttr ".i1" -type "float3" 0.45256999 0.44894141 1 ;
createNode ramp -n "TradeFoundryLeadFlashingBody";
	rename -uid "9A93EFDE-0F41-D5B8-65DE-40A965F67CF0";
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
createNode place2dTexture -n "TradeFoundryLeadFlashingBodyLayout";
	rename -uid "59F76332-D447-421B-466C-D6BC761C7827";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.059 0.04307 ;
createNode ramp -n "TradeFoundryLeadFlashingProcess";
	rename -uid "F2AC4147-F245-AC5A-9FCC-7A95F2E3C093";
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
createNode place2dTexture -n "TradeFoundryLeadFlashingProcessLayout";
	rename -uid "A7B98306-CF4C-D67D-0D96-C0AE84E535EF";
	setAttr ".re" -type "float2" 5 7 ;
	setAttr ".n" -type "float2" 0.19 0.13869999 ;
createNode fractal -n "TradeFoundryLeadFlashingInclusion";
	rename -uid "37D3F1AA-1846-D27B-C5E1-92B8A20E8D3B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryLeadFlashingInclusionChart";
	rename -uid "4FFF00EA-5D45-2EC5-10D0-078DBAFBF7DB";
	setAttr ".re" -type "float2" 9 2 ;
createNode ramp -n "TradeFoundryLeadFlashingInclusionGauge";
	rename -uid "C311691C-4D48-3DAA-DCC0-FA9EB4B110CF";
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
createNode ramp -n "TradeFoundryLeadFlashingGrain";
	rename -uid "63E2A397-7B45-E437-9391-52A8CA89DA99";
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
createNode place2dTexture -n "TradeFoundryLeadFlashingGrainLayout";
	rename -uid "EC9B20EE-424F-8CE7-0BC4-838F0AAF308D";
	setAttr ".re" -type "float2" 147 1 ;
	setAttr ".n" -type "float2" 0.023 0.016790001 ;
createNode fractal -n "TradeFoundryLeadFlashingEdge";
	rename -uid "E998D47C-8C44-8C29-7950-0DAA6FA6D574";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryLeadFlashingEdgeChart";
	rename -uid "ACD0F65D-9149-3675-B506-3B9019230813";
	setAttr ".re" -type "float2" 207 185 ;
createNode ramp -n "TradeFoundryLeadFlashingEdgeGauge";
	rename -uid "141B6532-BA42-0445-91C5-319A01E60765";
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
createNode ramp -n "TradeFoundryLeadFlashingPress";
	rename -uid "7E620667-0547-C951-C282-DDA2BF123147";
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
createNode plusMinusAverage -n "TradeFoundryLeadFlashingImpression";
	rename -uid "CF032163-DB42-1974-39B7-6FB53E8D0E1C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLeadFlashingImpression0";
	rename -uid "DB3C700F-6A44-A211-6FD6-A5B662341082";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeFoundryLeadFlashingImpression1";
	rename -uid "39DBE80F-5D49-CE32-18DC-AE8981F35641";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeFoundryLeadFlashingImpression2";
	rename -uid "5765878A-FE47-4921-9F3A-FEBBA5D5CE64";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeFoundryLeadFlashingVent";
	rename -uid "9CA2223C-F24E-CF81-0B64-3EB240E422FC";
createNode blendColors -n "TradeFoundryLeadFlashingContact";
	rename -uid "90B554EF-0049-10B7-B300-B08ED4C75A24";
createNode plusMinusAverage -n "TradeFoundryLeadFlashingBearing";
	rename -uid "92B18499-5442-1BEC-2011-098F6907C2F4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadFlashingBearing0";
	rename -uid "A2327506-FE48-CCD6-5193-DDB38DDF66EA";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryLeadFlashingBearing1";
	rename -uid "5D3CFEA7-6342-1E54-2B1F-4F97588711FF";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryLeadFlashingBearing2";
	rename -uid "2384EB63-414F-E7E6-7E6A-A58FA9B13864";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryLeadFlashingBearing3";
	rename -uid "AA5839A3-B248-39D0-3D63-46B227A1F97D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryLeadFlashingProfile";
	rename -uid "BBE50E74-F146-BCFA-E197-D6A8A6D8F33D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLeadFlashingProfile0";
	rename -uid "129D499C-3641-91D0-5488-EDB082D84DCB";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryLeadFlashingProfile1";
	rename -uid "F8364372-BF46-3E25-2448-99949C1BB96E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryLeadFlashingProfile2";
	rename -uid "68A6A47B-D042-308C-9600-F9938135BC77";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryLeadFlashingBodyColour";
	rename -uid "294F6117-AD49-7B74-583A-1FB023AC29E0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadFlashingBodyColour0";
	rename -uid "FB2BF97F-C24F-B8D5-0EE3-02A280A47949";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryLeadFlashingBodyColour1";
	rename -uid "E9BE1F73-1040-933A-2D83-4EA52E394F86";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryLeadFlashingBodyColour2";
	rename -uid "567E707D-3F4E-30DF-1E53-C59F39630750";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryLeadFlashingBodyColour3";
	rename -uid "0D5329E8-8542-3ED1-A09F-E296FF616412";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryLeadFlashingPigment";
	rename -uid "1F512A9A-FA40-ECA9-8E56-528B903959DF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.056128491 0.061246052 0.088655584 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.20863687 0.23074006 0.29177064 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.40724021 0.45078579 0.45078579 ;
createNode ramp -n "TradeFoundryLeadFlashingScatter";
	rename -uid "D9BD4ABB-624B-D385-7DC6-33A3E3CB2EE5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.61159998 0.61159998 0.61159998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.3908 0.3908 0.3908 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode aiStandardSurface -n "TradeFoundryLeadFlashing";
	rename -uid "A77D85E3-624C-BBFE-3DD7-5F9F6191901F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 25 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.245 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5800000429153442;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".metalness" 0.63999998569488525;
	setAttr ".transmission_depth" 0.245;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.25600001215934753;
	setAttr ".maker" -type "string" "{\"coat\": 0.04, \"composition\": \"Milled lead roof strip\", \"family\": \"Foundries and engineering\", \"finish\": \"Burnished high spots\", \"heightCm\": 19.0, \"key\": \"FoundryLeadFlashing\", \"metalness\": 0.64, \"method\": \"stamp\", \"name\": \"Lead flashing\", \"palette\": [\"434654\", \"7e8493\", \"abb3b3\"], \"reliefCm\": 0.125, \"roughMax\": 0.65, \"roughMin\": 0.33, \"source\": \"Lead flashing\", \"specularAnisotropy\": 0.29, \"specularIOR\": 1.58, \"structure\": \"Soft dressed folds and broad bossing\", \"subsurface\": 0.0, \"thicknessCm\": 0.245, \"tools\": [\"fold3~.059\", \"dome5x7~.19\", \"cord9x2\", \"curl147~.023\", \"scale207x185\"], \"transmission\": 0.0, \"widthCm\": 25.0}";
createNode bump2d -n "TradeFoundryLeadFlashingStrike";
	rename -uid "C4B10EE6-4742-4EB8-48CA-A89466AF0FFC";
	setAttr ".bd" 0.125;
createNode shadingEngine -n "TradeFoundryLeadFlashingSG";
	rename -uid "BF171A9D-2449-DEE6-E131-729AFAA9EE7A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "82F51DCB-F843-7D8A-45AC-DB920818FBDE";
createNode polyCube -n "polyCube10";
	rename -uid "0F7E7DE5-DC43-CCC0-062E-FB9770851BE5";
	setAttr ".w" 25;
	setAttr ".h" 0.245;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryLeadFlashingReading";
	rename -uid "1086A51F-C34A-C8B7-339A-EE8D9DB80C20";
	setAttr ".i1" -type "float3" 0.68474162 0.39079395 1 ;
createNode ramp -n "TradeFoundryLeadCameBody";
	rename -uid "9999D27E-B74F-7223-8780-2BBECAA05767";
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
createNode place2dTexture -n "TradeFoundryLeadCameBodyLayout";
	rename -uid "3DBB2751-7642-0ADA-1C98-A1A10DC54DA8";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradeFoundryLeadCameProcess";
	rename -uid "A6FE81B8-5E4E-12C9-05DB-4DAFC764D816";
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
createNode place2dTexture -n "TradeFoundryLeadCameProcessLayout";
	rename -uid "99D15472-3247-645E-C50B-42A627872A50";
createNode fractal -n "TradeFoundryLeadCameInclusion";
	rename -uid "558C1550-6C4D-4B55-1F2E-CF91E83F24B1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryLeadCameInclusionChart";
	rename -uid "257EFED7-2C46-4238-A1D2-C5BBD22795E8";
	setAttr ".re" -type "float2" 6 2 ;
createNode ramp -n "TradeFoundryLeadCameInclusionGauge";
	rename -uid "47EA06C7-DE46-7853-0089-83B0B972D83F";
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
createNode ramp -n "TradeFoundryLeadCameGrain";
	rename -uid "9AA5BCAA-FE48-3812-58D9-3E915EAEDE2B";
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
createNode place2dTexture -n "TradeFoundryLeadCameGrainLayout";
	rename -uid "8FA9F2E8-EB40-672D-5C10-C48DAD4736A3";
	setAttr ".re" -type "float2" 72 1 ;
	setAttr ".n" -type "float2" 0.003 0.0021899999 ;
createNode fractal -n "TradeFoundryLeadCameEdge";
	rename -uid "D347F7F3-6642-BD87-3583-79A22B6277D7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryLeadCameEdgeChart";
	rename -uid "65761923-ED4E-E8F0-3690-E994C6CF17B4";
	setAttr ".re" -type "float2" 86 269 ;
createNode ramp -n "TradeFoundryLeadCameEdgeGauge";
	rename -uid "A891617D-DA4B-66CE-2D84-0B8C49F6D0A0";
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
createNode plusMinusAverage -n "TradeFoundryLeadCameDraw";
	rename -uid "071094CD-3F4A-BA43-C809-2E8A62725C5A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryLeadCameDraw0";
	rename -uid "14152C64-3043-9425-2B2E-688355E80803";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeFoundryLeadCameDraw1";
	rename -uid "2AFF2A9E-9941-FD63-2213-458C2C1961D3";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeFoundryLeadCameRoller";
	rename -uid "18E5BCFD-1A4E-7F1A-DE11-14866F717C48";
createNode plusMinusAverage -n "TradeFoundryLeadCameRibbon";
	rename -uid "2D8111EC-6C4B-212D-C19A-C3A36D9935CC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLeadCameRibbon0";
	rename -uid "F60E8EC1-B044-5960-1CD4-559A706C0E61";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeFoundryLeadCameRibbon1";
	rename -uid "07CB3FE5-BB45-5B44-BE74-BAA53C7E6E8C";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryLeadCameRibbon2";
	rename -uid "6AC1E559-B745-2289-3CCC-78BF06302063";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeFoundryLeadCameContact";
	rename -uid "CCB72B44-024B-EA67-E377-6487A5C30A32";
createNode plusMinusAverage -n "TradeFoundryLeadCameBearing";
	rename -uid "F3C0FDFB-554B-21FD-BF31-7482AB82F008";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadCameBearing0";
	rename -uid "3B5EFA0E-A74B-E2BC-3DE8-1B998CC55646";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryLeadCameBearing1";
	rename -uid "E436EF4E-6B4F-F97D-90BA-3BA82ECAD997";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryLeadCameBearing2";
	rename -uid "6A28F5DC-E345-1D2F-2ACD-EEB610166166";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryLeadCameBearing3";
	rename -uid "E8902CDE-C64F-5A26-BAFF-E89DBC8A0054";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryLeadCameProfile";
	rename -uid "E11AAC09-0D41-F9D0-46C1-289DD74AE3F5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLeadCameProfile0";
	rename -uid "2C10385D-5D46-B32A-F652-7CA123491741";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryLeadCameProfile1";
	rename -uid "26F4F59F-7740-7645-CB65-858692055173";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryLeadCameProfile2";
	rename -uid "1F7D442B-6844-2DCD-7EF3-408A146329B1";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryLeadCameBodyColour";
	rename -uid "1D753A4B-8043-696A-3B55-AC85319B7F7B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadCameBodyColour0";
	rename -uid "0EBF7422-0D44-3205-A1B2-EE82AA6C0B64";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryLeadCameBodyColour1";
	rename -uid "DA480E1A-9043-A2E5-024F-2196A38C1170";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryLeadCameBodyColour2";
	rename -uid "A4A6DCEB-7842-4C15-9FAD-BDA85D289CAE";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryLeadCameBodyColour3";
	rename -uid "5B1D0AB3-8841-B3B1-5B45-C59FEF26A08D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryLeadCamePigment";
	rename -uid "A3A42CCD-604B-9377-DA9D-8C961CC7BA26";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.023153367 0.022173885 0.034339808 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.12743768 0.14995979 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.3662526 0.36130679 0.32314321 ;
createNode ramp -n "TradeFoundryLeadCameScatter";
	rename -uid "1752F560-2D45-C8BA-1C89-C29C713AD910";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.5528 0.5528 0.5528 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.3389 0.3389 0.3389 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
createNode aiStandardSurface -n "TradeFoundryLeadCame";
	rename -uid "8A88304A-D743-23F3-D4DF-4A94F6251AF5";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.55 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.65 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.559999942779541;
	setAttr ".specular_anisotropy" 0.5899999737739563;
	setAttr ".metalness" 0.72000002861022949;
	setAttr ".transmission_depth" 0.65;
	setAttr ".coat" 0.11999999731779099;
	setAttr ".coat_roughness" 0.22259999811649323;
	setAttr ".maker" -type "string" "{\"coat\": 0.12, \"composition\": \"Grooved window lead\", \"family\": \"Foundries and engineering\", \"finish\": \"Tallow rubbed extrusion\", \"heightCm\": 13.0, \"key\": \"FoundryLeadCame\", \"metalness\": 0.72, \"method\": \"pull\", \"name\": \"Lead came\", \"palette\": [\"2a2934\", \"62646c\", \"a3a29a\"], \"reliefCm\": 0.083, \"roughMax\": 0.59, \"roughMin\": 0.28, \"source\": \"Lead came\", \"specularAnisotropy\": 0.59, \"specularIOR\": 1.56, \"structure\": \"Twin rounded flanges around a flat heart\", \"subsurface\": 0.0, \"thicknessCm\": 0.65, \"tools\": [\"wire2\", \"slot1\", \"cord6x2\", \"file72~.003\", \"pore86x269\"], \"transmission\": 0.0, \"widthCm\": 1.55}";
createNode bump2d -n "TradeFoundryLeadCameStrike";
	rename -uid "CBB53865-8646-390F-0E2A-B2ADD9FE5AA8";
	setAttr ".bd" 0.082999996840953827;
createNode shadingEngine -n "TradeFoundryLeadCameSG";
	rename -uid "1C0CF033-0242-064D-22BE-09AEE9CD8019";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "8BD65CDF-A24A-DA71-5084-CEAB1B5D73A5";
createNode polyCube -n "polyCube11";
	rename -uid "1DCEED6D-1446-5A7D-F1B7-96B23C446745";
	setAttr ".w" 1.55;
	setAttr ".h" 0.65;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryLeadCameReading";
	rename -uid "7A7AA33F-BB42-BDA3-F1AB-0F86D6319141";
	setAttr ".i1" -type "float3" 0.58882833 0.41378397 1 ;
createNode fractal -n "TradeFoundryCopperSheetBody";
	rename -uid "92D7D654-EA42-1986-74CD-A5997B2FF0D4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCopperSheetBodyChart";
	rename -uid "0B1F1915-9B4D-5B2D-C8D2-03B15CE887CE";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "TradeFoundryCopperSheetBodyGauge";
	rename -uid "53126FB5-7348-DC4B-1B69-D69F6D23DA84";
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
createNode ramp -n "TradeFoundryCopperSheetProcess";
	rename -uid "1C8CA15A-0E44-DCF1-153F-15B87F6CEC24";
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
createNode place2dTexture -n "TradeFoundryCopperSheetProcessLayout";
	rename -uid "CA3F1297-BC43-23D6-124F-F58407A54825";
	setAttr ".re" -type "float2" 18 1 ;
	setAttr ".n" -type "float2" 0.025 0.01825 ;
createNode fractal -n "TradeFoundryCopperSheetInclusion";
	rename -uid "9FA9352E-E541-37BE-B9D2-EFA1B2D86C10";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCopperSheetInclusionChart";
	rename -uid "1409E788-6547-FB8A-C74B-4BBC65A47CB6";
	setAttr ".re" -type "float2" 31 6 ;
createNode ramp -n "TradeFoundryCopperSheetInclusionGauge";
	rename -uid "D584DE46-4646-9FA0-482E-FEB142447CC9";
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
createNode ramp -n "TradeFoundryCopperSheetGrain";
	rename -uid "8C0CA837-1B4F-F8C0-F131-469EA451CDAB";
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
createNode place2dTexture -n "TradeFoundryCopperSheetGrainLayout";
	rename -uid "BADEC61C-BC4D-418F-0A8A-7E9D7DAE09AB";
	setAttr ".re" -type "float2" 233 1 ;
	setAttr ".n" -type "float2" 0.0049999999 0.0036500001 ;
createNode fractal -n "TradeFoundryCopperSheetEdge";
	rename -uid "4033DD6D-7F4B-BC23-D6D6-97A9DBA5F439";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCopperSheetEdgeChart";
	rename -uid "DAE2DE3F-264E-5C1E-D7B9-75BF42EDF9B0";
	setAttr ".re" -type "float2" 353 98 ;
createNode ramp -n "TradeFoundryCopperSheetEdgeGauge";
	rename -uid "DD916988-E34A-B78A-274F-928B5C53AFCC";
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
createNode plusMinusAverage -n "TradeFoundryCopperSheetDraw";
	rename -uid "22147828-574A-8AF2-A7FC-71A1384E00B3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryCopperSheetDraw0";
	rename -uid "8872C88C-2C47-419B-0218-0EB0A709EA4B";
	setAttr ".i2" 0.69;
createNode multDL -n "TradeFoundryCopperSheetDraw1";
	rename -uid "09AD2261-B442-8B1A-E2B8-93B6F6345AA8";
	setAttr ".i2" 0.31;
createNode blendColors -n "TradeFoundryCopperSheetRoller";
	rename -uid "FDF1A9AD-F54D-1D5F-2416-64871A9C1C94";
createNode plusMinusAverage -n "TradeFoundryCopperSheetRibbon";
	rename -uid "3278242E-4641-B9A2-A184-60AFA0B3CC31";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCopperSheetRibbon0";
	rename -uid "85C9BC2B-0140-3E97-6DF2-6CB4F8206627";
	setAttr ".i2" 0.44;
createNode multDL -n "TradeFoundryCopperSheetRibbon1";
	rename -uid "17DABA1C-CE4D-2F1F-8084-C0AE84961AC7";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryCopperSheetRibbon2";
	rename -uid "4E24468D-5E4E-00A8-F692-7D82B32C0E81";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradeFoundryCopperSheetContact";
	rename -uid "9E2D3386-454B-0957-1C70-4E93FCA5CCB9";
createNode plusMinusAverage -n "TradeFoundryCopperSheetBearing";
	rename -uid "8928CB88-B340-EE6A-69F9-0B862E2A988E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCopperSheetBearing0";
	rename -uid "05F8DBA3-124C-638E-E550-1380401D55E7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryCopperSheetBearing1";
	rename -uid "D6FD5E4A-6F4D-CB77-AD84-E6BB0776C322";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCopperSheetBearing2";
	rename -uid "B696A36A-8440-A1BF-2C2D-94B76537B21F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryCopperSheetBearing3";
	rename -uid "51194DF7-6642-E08C-DF98-A4AF9CC98996";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryCopperSheetProfile";
	rename -uid "D9432900-EB4F-0859-C265-3D8337BC9BEC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCopperSheetProfile0";
	rename -uid "180F6CBD-5742-2E88-5D5D-49A4BCF851C9";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryCopperSheetProfile1";
	rename -uid "A9B6A729-354B-299F-CD71-82B22624E006";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryCopperSheetProfile2";
	rename -uid "8F409754-5946-4033-08FC-D6A8E37566E2";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryCopperSheetBodyColour";
	rename -uid "CD2229D1-9D4B-7590-A810-CDB8FA8B49CE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCopperSheetBodyColour0";
	rename -uid "55749B11-5A43-10B7-FA98-12A422CCF516";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryCopperSheetBodyColour1";
	rename -uid "706C1F70-F34F-A280-DFE1-CCAB26077ED5";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryCopperSheetBodyColour2";
	rename -uid "67550D2F-2F46-5BA3-B204-32983AD33B16";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryCopperSheetBodyColour3";
	rename -uid "6323365D-8A42-4B42-FB6A-51802F422EE9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryCopperSheetPigment";
	rename -uid "CB09A16C-EE46-012C-E241-F48FA94CACEE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.24620132 0.045186203 0.022173885 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.62396038 0.2195262 0.11193243 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.93011087 0.50888133 0.29613826 ;
createNode ramp -n "TradeFoundryCopperSheetScatter";
	rename -uid "D6CCE0FA-6C49-5957-D840-1B9B9BDE635A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.43200001 0.43200001 0.43200001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.40248001 0.40248001 0.40248001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.23274 0.23274 0.23274 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.186 0.186 0.186 ;
createNode aiStandardSurface -n "TradeFoundryCopperSheet";
	rename -uid "89D2869D-314C-A48F-9C61-BF837BDCF8E1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.102 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.64999997615814209;
	setAttr ".metalness" 0.98000001907348633;
	setAttr ".transmission_depth" 0.102;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.15347999334335327;
	setAttr ".maker" -type "string" "{\"coat\": 0.02, \"composition\": \"Rolled tough pitch copper\", \"family\": \"Foundries and engineering\", \"finish\": \"Clean mill satin\", \"heightCm\": 21.0, \"key\": \"FoundryCopperSheet\", \"metalness\": 0.98, \"method\": \"pull\", \"name\": \"Copper sheet\", \"palette\": [\"883c29\", \"cf815e\", \"f7bd94\"], \"reliefCm\": 0.012, \"roughMax\": 0.432, \"roughMin\": 0.186, \"source\": \"Copper sheet\", \"specularAnisotropy\": 0.65, \"specularIOR\": 1.51, \"structure\": \"Subdued bands interrupted by pressure marks\", \"subsurface\": 0.0, \"thicknessCm\": 0.102, \"tools\": [\"swell4x2\", \"curl18~.025\", \"rind31x6\", \"file233~.005\", \"pore353x98\"], \"transmission\": 0.0, \"widthCm\": 15.0}";
createNode bump2d -n "TradeFoundryCopperSheetStrike";
	rename -uid "71F6B866-8F42-20D1-FC61-DBA1439716AA";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeFoundryCopperSheetSG";
	rename -uid "2520445B-D945-B759-5F2D-DC83B5B90B52";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "E67AFEE9-154D-EAAA-D3CB-5FB0C6120541";
createNode polyCube -n "polyCube12";
	rename -uid "39AD4F7E-7346-6ED0-9C68-E7B6C246A3A6";
	setAttr ".w" 15;
	setAttr ".h" 0.102;
	setAttr ".d" 21;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryCopperSheetReading";
	rename -uid "1DC980AF-4444-C8DD-23D5-A89DDD1FBF6F";
	setAttr ".i1" -type "float3" 0.52058637 0.32119226 1 ;
createNode ramp -n "TradeFoundryBrassBody";
	rename -uid "26507E7C-2F4E-7D9E-FE06-91AB9DA62802";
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
createNode place2dTexture -n "TradeFoundryBrassBodyLayout";
	rename -uid "0C1DFB48-BA40-2680-7786-5AB70D3CC88E";
createNode ramp -n "TradeFoundryBrassProcess";
	rename -uid "D53C5BBE-614D-9E6C-565D-96B676AD7C13";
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
createNode place2dTexture -n "TradeFoundryBrassProcessLayout";
	rename -uid "CA71046C-1A40-473E-B6F7-848121747C8A";
	setAttr ".re" -type "float2" 7 7 ;
createNode fractal -n "TradeFoundryBrassInclusion";
	rename -uid "13DB94E1-924D-57C7-3845-9EA1895ABAEA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryBrassInclusionChart";
	rename -uid "FBEA9CC3-AC47-9F85-B718-20A4CB508877";
	setAttr ".re" -type "float2" 24 21 ;
createNode ramp -n "TradeFoundryBrassInclusionGauge";
	rename -uid "3F808F02-2D4A-16A3-1CCC-C88EE750B824";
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
createNode ramp -n "TradeFoundryBrassGrain";
	rename -uid "3477F9EE-E540-4C01-EC3F-D69C5FD6B4DD";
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
createNode place2dTexture -n "TradeFoundryBrassGrainLayout";
	rename -uid "22D623D1-234A-080B-B6B3-5891AD737C50";
	setAttr ".re" -type "float2" 121 121 ;
createNode ramp -n "TradeFoundryBrassEdge";
	rename -uid "2E475D6A-044A-C746-3B6F-5191C775AED2";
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
createNode place2dTexture -n "TradeFoundryBrassEdgeLayout";
	rename -uid "45FDAEEB-2E4D-2678-7407-6A8B02CA7A1C";
	setAttr ".re" -type "float2" 263 1 ;
	setAttr ".r" 38;
createNode blendColors -n "TradeFoundryBrassCords";
	rename -uid "BFF534C1-B34C-DB66-5B33-A58D390B140A";
createNode plusMinusAverage -n "TradeFoundryBrassSweep";
	rename -uid "3B475796-704D-7EB0-3C9F-5AB4DDC726D4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBrassSweep0";
	rename -uid "4763E405-4548-5332-BD8C-7E90BA05C538";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundryBrassSweep1";
	rename -uid "DF90A686-464D-6F12-278E-59BEF3119EA3";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeFoundryBrassSweep2";
	rename -uid "4A0BBE14-824B-43B5-197D-CC8C523890B9";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeFoundryBrassGather";
	rename -uid "F035C744-4947-C4E7-74B6-279069E9B9FF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBrassGather0";
	rename -uid "6A01E7CB-B046-71EA-843E-5C88F768E033";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeFoundryBrassGather1";
	rename -uid "8AEB9F0C-4A4B-D720-9F0F-549327C54EC9";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeFoundryBrassGather2";
	rename -uid "656957B3-FB47-AEFA-CA44-559ABD20E4C1";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeFoundryBrassContact";
	rename -uid "1A3B72D2-DB40-FC04-8C9C-8880E5C9A274";
createNode plusMinusAverage -n "TradeFoundryBrassBearing";
	rename -uid "693F684B-3E45-0FC8-6D65-229F4090930A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBrassBearing0";
	rename -uid "F057B016-2D43-6085-FCA8-8FA939CD52DA";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryBrassBearing1";
	rename -uid "D183306A-0447-0443-C86C-9C9B0EBEC659";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryBrassBearing2";
	rename -uid "12FFE2F2-7042-7C4D-FD31-CC926387BD63";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryBrassBearing3";
	rename -uid "ED9B77C1-B741-D5CD-816A-6685C09FF605";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryBrassProfile";
	rename -uid "CC231095-484E-5375-C215-0C9F270FB4D0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBrassProfile0";
	rename -uid "6915E8F8-BE41-E3E5-21FC-C8B5A1064B5E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryBrassProfile1";
	rename -uid "2CE8A278-2D40-6875-05D7-E58E5D25FB13";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryBrassProfile2";
	rename -uid "3DA00952-5343-53A1-316A-C3B9C4618352";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryBrassBodyColour";
	rename -uid "B95B5998-734B-D75A-0833-EDA4A5025781";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBrassBodyColour0";
	rename -uid "9AD89020-7D4A-E963-FBDB-BCA2E6C4E81B";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryBrassBodyColour1";
	rename -uid "4D6FE3D8-DF40-92C4-9A85-33A1D2BE4B41";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryBrassBodyColour2";
	rename -uid "F24B9D65-824C-62C5-56AF-7EABA8D8E5AA";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryBrassBodyColour3";
	rename -uid "55F72C0A-954F-D732-77E4-9EB59762124E";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryBrassPigment";
	rename -uid "42B0835C-ED4D-0E76-A638-E6A8E8D8119B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.29177064 0.11697067 0.012983033 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.71569347 0.45641103 0.11953843 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.93868572 0.70837575 0.30054379 ;
createNode ramp -n "TradeFoundryBrassScatter";
	rename -uid "F72B1061-1647-CE9D-688A-71B692AB9242";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.375 0.375 0.375 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.34740001 0.34740001 0.34740001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18870001 0.18870001 0.18870001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.145 0.145 0.145 ;
createNode aiStandardSurface -n "TradeFoundryBrass";
	rename -uid "42119122-954B-E4B1-7658-55865F22A907";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.42 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.68999999761581421;
	setAttr ".metalness" 0.97000002861022949;
	setAttr ".transmission_depth" 0.42;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.125;
	setAttr ".maker" -type "string" "{\"coat\": 0.02, \"composition\": \"Copper zinc alloy stock\", \"family\": \"Foundries and engineering\", \"finish\": \"Wheel burnished\", \"heightCm\": 7.4, \"key\": \"FoundryBrass\", \"metalness\": 0.97, \"method\": \"spin\", \"name\": \"Brass\", \"palette\": [\"93601e\", \"dcb461\", \"f8db95\"], \"reliefCm\": 0.006, \"roughMax\": 0.375, \"roughMin\": 0.145, \"source\": \"Brass\", \"specularAnisotropy\": 0.69, \"specularIOR\": 1.51, \"structure\": \"Concentric turning feed and recut shoulder\", \"subsurface\": 0.0, \"thicknessCm\": 0.42, \"tools\": [\"ring1x1\", \"eye7x7\", \"cord24x21\", \"ring121x121\", \"file263@38\"], \"transmission\": 0.0, \"widthCm\": 7.4}";
createNode bump2d -n "TradeFoundryBrassStrike";
	rename -uid "A1966DCC-4648-DF62-312A-1BA0FA857352";
	setAttr ".bd" 0.0060000000521540642;
createNode shadingEngine -n "TradeFoundryBrassSG";
	rename -uid "1CFC8A84-314F-EC7D-EE84-4E960A0BB60E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "ACD14CC5-4243-E230-8120-2384DE5575B5";
createNode polyCube -n "polyCube13";
	rename -uid "8C2289FE-E242-30AD-3EF7-2F96FCF59FC5";
	setAttr ".w" 7.4;
	setAttr ".h" 0.42;
	setAttr ".d" 7.4;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryBrassReading";
	rename -uid "809E0A56-8443-3460-968E-4CAAACE331E8";
	setAttr ".i1" -type "float3" 0.50372934 0.2420567 1 ;
createNode ramp -n "TradeFoundryGunmetalBronzeBody";
	rename -uid "134A02C4-8E46-DF48-7A9B-7FB45DB884E3";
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
createNode place2dTexture -n "TradeFoundryGunmetalBronzeBodyLayout";
	rename -uid "9AF865D7-0C45-A2AA-4F6F-99AFBE4C4842";
	setAttr ".r" 90;
createNode fractal -n "TradeFoundryGunmetalBronzeProcess";
	rename -uid "B77DA56F-7F4D-07C4-774D-9597180484F6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryGunmetalBronzeProcessChart";
	rename -uid "0FA5776F-174E-5ACD-8138-AB8C90BBF712";
	setAttr ".re" -type "float2" 11 11 ;
createNode ramp -n "TradeFoundryGunmetalBronzeProcessGauge";
	rename -uid "12EA52D5-6347-944F-D9E0-14AFA89FB6BF";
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
createNode fractal -n "TradeFoundryGunmetalBronzeInclusion";
	rename -uid "64825DF6-F94B-CAA4-B4A9-92BE427AB2EE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryGunmetalBronzeInclusionChart";
	rename -uid "0146562C-234E-C180-4685-15B14D4C91FA";
	setAttr ".re" -type "float2" 27 31 ;
createNode ramp -n "TradeFoundryGunmetalBronzeInclusionGauge";
	rename -uid "813D2AAE-1C44-0AC8-3DC3-F69A8BD36B6B";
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
createNode fractal -n "TradeFoundryGunmetalBronzeGrain";
	rename -uid "DDC2B88C-BA4D-262A-559C-B2B4A8B24F3C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGunmetalBronzeGrainChart";
	rename -uid "83C94E2D-3744-24E5-F38E-689DEAFD50EF";
	setAttr ".re" -type "float2" 125 125 ;
createNode ramp -n "TradeFoundryGunmetalBronzeGrainGauge";
	rename -uid "658C4005-A54B-4F89-BEA4-CD8C018389B2";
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
createNode fractal -n "TradeFoundryGunmetalBronzeEdge";
	rename -uid "03CA0077-B44F-9E65-2438-3CBCCFEC329E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryGunmetalBronzeEdgeChart";
	rename -uid "505B2213-004F-1A8F-C69C-FAAA4A7E9B89";
	setAttr ".re" -type "float2" 276 276 ;
createNode ramp -n "TradeFoundryGunmetalBronzeEdgeGauge";
	rename -uid "5FA82D0F-C747-BA92-1F49-2BA28C9C9092";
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
createNode plusMinusAverage -n "TradeFoundryGunmetalBronzeChill";
	rename -uid "A7BB8856-6F44-C4F1-3599-42BFC32FFC34";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryGunmetalBronzeChill0";
	rename -uid "7655A7DA-4644-4559-48F5-B8A6B5EE8768";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeFoundryGunmetalBronzeChill1";
	rename -uid "BECF9860-8F4E-A75C-495D-28911B1F6D5A";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeFoundryGunmetalBronzeGas";
	rename -uid "28001180-9D4C-90A1-14DA-B1A69121F0C5";
createNode plusMinusAverage -n "TradeFoundryGunmetalBronzeMelt";
	rename -uid "8277E37D-2B42-34C4-71DF-B3ACDDF4EF54";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGunmetalBronzeMelt0";
	rename -uid "7C53DF26-3444-18B0-68D6-A08EC5DA551F";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundryGunmetalBronzeMelt1";
	rename -uid "DF224E4C-5341-8A24-56E3-AA93C066AC36";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundryGunmetalBronzeMelt2";
	rename -uid "C98B0643-E84C-A043-FE55-4A80B551BE52";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeFoundryGunmetalBronzeContact";
	rename -uid "F2C045CC-914F-FB77-AB0F-95BD2D2F5BE6";
createNode plusMinusAverage -n "TradeFoundryGunmetalBronzeBearing";
	rename -uid "4D89BABF-1E47-1395-BA0F-7298080D9032";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGunmetalBronzeBearing0";
	rename -uid "8F28F527-0140-C9A2-86A0-679DE8861BAB";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryGunmetalBronzeBearing1";
	rename -uid "1DBBCD90-594F-357F-D116-E49735A88EF7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryGunmetalBronzeBearing2";
	rename -uid "217867B3-2C43-5375-039E-5CB92F085846";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryGunmetalBronzeBearing3";
	rename -uid "DAC4C386-354A-8102-0CCD-048C85DFE5A9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryGunmetalBronzeProfile";
	rename -uid "992E0B6D-2C41-EB2A-BD13-13A845B368BB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGunmetalBronzeProfile0";
	rename -uid "26723604-4A46-6408-F56E-19AC5531E945";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryGunmetalBronzeProfile1";
	rename -uid "B24990C2-994A-47BC-0E68-F08811CE361E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryGunmetalBronzeProfile2";
	rename -uid "D750B776-2440-DBA3-25AC-2C88FC47EF78";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryGunmetalBronzeBodyColour";
	rename -uid "490F65FD-8B45-09CC-A462-73A429A60E3C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGunmetalBronzeBodyColour0";
	rename -uid "65B80B0B-0C45-AEBF-1E1F-BA8FF6FC1660";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryGunmetalBronzeBodyColour1";
	rename -uid "8E8A678C-A942-5633-6AEC-F49BB07702B3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryGunmetalBronzeBodyColour2";
	rename -uid "F05C95B1-234F-760B-2294-80B33E2B583A";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryGunmetalBronzeBodyColour3";
	rename -uid "E971D7F5-0D40-66A2-F4F9-71BE92CD73A4";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryGunmetalBronzePigment";
	rename -uid "FE1FFC5B-2846-ED43-121E-4588C570E338";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.036889449 0.024157632 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.30946892 0.12477182 0.068478167 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.59720176 0.33245152 0.14126329 ;
createNode ramp -n "TradeFoundryGunmetalBronzeScatter";
	rename -uid "9FCA52E7-0043-A379-842A-74B4D276858C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.6092 0.6092 0.6092 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.37459999 0.37459999 0.37459999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.31 0.31 0.31 ;
createNode aiStandardSurface -n "TradeFoundryGunmetalBronze";
	rename -uid "1D5EE60E-D54B-B681-7F5F-BFB6E1E4436D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.3 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.15000000596046448;
	setAttr ".metalness" 0.81000000238418579;
	setAttr ".transmission_depth" 1.3;
	setAttr ".coat_roughness" 0.2460000067949295;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Copper tin zinc casting\", \"family\": \"Foundries and engineering\", \"finish\": \"Fettled cast skin\", \"heightCm\": 15.0, \"key\": \"FoundryGunmetalBronze\", \"metalness\": 0.81, \"method\": \"pour\", \"name\": \"Gunmetal bronze\", \"palette\": [\"52362b\", \"97634a\", \"cb9c69\"], \"reliefCm\": 0.051, \"roughMax\": 0.65, \"roughMin\": 0.31, \"source\": \"Gunmetal bronze\", \"specularAnisotropy\": 0.15, \"specularIOR\": 1.54, \"structure\": \"Parted sand mould with vent specks\", \"subsurface\": 0.0, \"thicknessCm\": 1.3, \"tools\": [\"lap1@90\", \"rind11\", \"pore27x31\", \"slag125\", \"frost276\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradeFoundryGunmetalBronzeStrike";
	rename -uid "EBB8FD0E-884D-D816-FDCA-3FA538BA9DF9";
	setAttr ".bd" 0.050999999046325684;
createNode shadingEngine -n "TradeFoundryGunmetalBronzeSG";
	rename -uid "7D5B1689-504D-E0FF-FB87-EBBD80BEBBCB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "10E53978-4F46-FE9B-DAA0-33AA021CBD6A";
createNode polyCube -n "polyCube14";
	rename -uid "57D84292-B341-7062-5A51-EC81072E5FC3";
	setAttr ".w" 13;
	setAttr ".h" 1.3;
	setAttr ".d" 15;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryGunmetalBronzeReading";
	rename -uid "71DDE5AF-5B48-F787-4BD3-619F5B11800F";
	setAttr ".i1" -type "float3" 0.52109516 0.48801678 1 ;
createNode ramp -n "TradeFoundryBellBronzeBody";
	rename -uid "75E2274B-5D42-88A5-5582-16B290BC1FFD";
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
createNode place2dTexture -n "TradeFoundryBellBronzeBodyLayout";
	rename -uid "D7146A36-7D41-4586-4AED-04A8F5003633";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryBellBronzeProcess";
	rename -uid "62D83CDE-014B-1078-1AF5-15B15870647D";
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
createNode place2dTexture -n "TradeFoundryBellBronzeProcessLayout";
	rename -uid "B39B9434-4E40-1014-06E9-3597ED5BD13A";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0070000002 0.0051099998 ;
createNode fractal -n "TradeFoundryBellBronzeInclusion";
	rename -uid "33FA0D91-0542-4514-0539-359FA4EE505A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryBellBronzeInclusionChart";
	rename -uid "7557B80E-3147-773C-84BF-E0AA437B50F9";
	setAttr ".re" -type "float2" 16 29 ;
createNode ramp -n "TradeFoundryBellBronzeInclusionGauge";
	rename -uid "643551BD-FE4C-4B24-0256-9EAA38EF6EBE";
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
createNode ramp -n "TradeFoundryBellBronzeGrain";
	rename -uid "44346CA2-DC49-B2A0-4507-AB89C7929532";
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
createNode place2dTexture -n "TradeFoundryBellBronzeGrainLayout";
	rename -uid "05754BD8-1C41-D30C-18A2-34860842BE93";
	setAttr ".re" -type "float2" 193 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeFoundryBellBronzeEdge";
	rename -uid "7B49755C-1441-4C56-7D72-FF8CECFA2995";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryBellBronzeEdgeChart";
	rename -uid "8F48B479-7341-786A-0FD9-BE88B1EDF8DB";
	setAttr ".re" -type "float2" 286 238 ;
createNode ramp -n "TradeFoundryBellBronzeEdgeGauge";
	rename -uid "B92E0534-7542-8514-22F4-C0B64BF054F7";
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
createNode ramp -n "TradeFoundryBellBronzePress";
	rename -uid "7ABB298D-C145-839C-220B-28AC08305305";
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
createNode plusMinusAverage -n "TradeFoundryBellBronzeImpression";
	rename -uid "5A6834FC-354A-66F1-9892-D682FA35593C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBellBronzeImpression0";
	rename -uid "1E43426B-0042-4B04-4AF6-4F818045B978";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeFoundryBellBronzeImpression1";
	rename -uid "1C4C6F3F-3F48-D6B4-DB07-1C984DE88B4B";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeFoundryBellBronzeImpression2";
	rename -uid "ACF4441C-4F45-B463-BE93-EDB66FBC06D1";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeFoundryBellBronzeVent";
	rename -uid "0601D1C0-5C49-4CCA-DD17-9D9BF9C60DCE";
createNode blendColors -n "TradeFoundryBellBronzeContact";
	rename -uid "AA2B7CE7-3348-4052-BDDF-4896C152F7AC";
createNode plusMinusAverage -n "TradeFoundryBellBronzeBearing";
	rename -uid "05B74986-B848-9CE3-D7EB-EC8C0CD65C32";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBellBronzeBearing0";
	rename -uid "7D721C5D-204B-A82B-37AD-6D9C5BF1D54A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryBellBronzeBearing1";
	rename -uid "3D9F0C51-EB4B-C282-8F7E-7B948410AA56";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryBellBronzeBearing2";
	rename -uid "582131F0-C14C-23C7-A1B9-BA819346F75D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryBellBronzeBearing3";
	rename -uid "926EDAD0-0F4A-12FF-A1DE-E88B3375F422";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryBellBronzeProfile";
	rename -uid "C5E29B88-A04B-95DA-4428-DCB97FC0F5D1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBellBronzeProfile0";
	rename -uid "F54D5F6C-794F-26DA-E1C8-9BB44232BD2B";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryBellBronzeProfile1";
	rename -uid "30D06E2E-D641-857F-DB01-369AC931A493";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryBellBronzeProfile2";
	rename -uid "C6E40E06-B644-EEFD-764C-A6A45D7F0811";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryBellBronzeBodyColour";
	rename -uid "F58BCBDF-7447-54BF-25EE-1B87F076D103";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBellBronzeBodyColour0";
	rename -uid "01FF03B9-7846-E667-F88D-DE8F6BA92E04";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryBellBronzeBodyColour1";
	rename -uid "07233E07-6444-D88A-37A1-808761F04644";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryBellBronzeBodyColour2";
	rename -uid "A6F13033-CA40-1FFF-D47A-D890A8D98EED";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryBellBronzeBodyColour3";
	rename -uid "580E2DC8-4F46-5BF4-8636-039B717DE805";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryBellBronzePigment";
	rename -uid "FA4766D8-1442-E461-9C53-27B74FD0FDDE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13286832 0.084376208 0.043735031 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.52099556 0.35153261 0.14995979 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.81484658 0.57758045 0.23455058 ;
createNode ramp -n "TradeFoundryBellBronzeScatter";
	rename -uid "73A42B88-BD47-6F23-07EF-06BF7AB4D304";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.50160003 0.50160003 0.50160003 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.28080001 0.28080001 0.28080001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
createNode aiStandardSurface -n "TradeFoundryBellBronze";
	rename -uid "3946C681-D64B-EEE8-1C46-55A538DB3CCE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 23 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 3.5 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.40999999642372131;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 3.5;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.18559999763965607;
	setAttr ".maker" -type "string" "{\"coat\": 0.04, \"composition\": \"High tin bronze\", \"family\": \"Foundries and engineering\", \"finish\": \"Chased ribs and turned high spots\", \"heightCm\": 23.0, \"key\": \"FoundryBellBronze\", \"metalness\": 0.94, \"method\": \"stamp\", \"name\": \"Bell bronze\", \"palette\": [\"66523b\", \"bfa06c\", \"e9c885\"], \"reliefCm\": 0.148, \"roughMax\": 0.54, \"roughMin\": 0.22, \"source\": \"Bell bronze\", \"specularAnisotropy\": 0.41, \"specularIOR\": 1.52, \"structure\": \"Turned horizontal bands above a fired loam impression\", \"subsurface\": 0.0, \"thicknessCm\": 3.5, \"tools\": [\"rib3@90\", \"fly8@90~.007\", \"rind16x29\", \"file193@90\", \"pore286x238\"], \"transmission\": 0.0, \"widthCm\": 18.0}";
createNode bump2d -n "TradeFoundryBellBronzeStrike";
	rename -uid "1C69837D-754E-6DBF-AC7D-35AB533F993A";
	setAttr ".bd" 0.14800000190734863;
createNode shadingEngine -n "TradeFoundryBellBronzeSG";
	rename -uid "2E8F4847-4B4B-63D1-54B1-3986E3523832";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "2AA8C75F-9745-3101-712A-8285C46E750D";
createNode polyCube -n "polyCube15";
	rename -uid "C8EB2B0A-4E4A-D727-8DC6-29ACA2C85126";
	setAttr ".w" 18;
	setAttr ".h" 3.5;
	setAttr ".d" 23;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryBellBronzeReading";
	rename -uid "68521CE1-B444-C5B5-2E15-2ABCF1AAFA07";
	setAttr ".i1" -type "float3" 0.27309683 0.47393835 1 ;
createNode fractal -n "TradeFoundryNickelSilverBody";
	rename -uid "B174A51B-B246-53B8-0A28-9EB61C31B4A9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryNickelSilverBodyChart";
	rename -uid "3E3E1307-3E49-D197-2B30-BE91F3BC68ED";
	setAttr ".re" -type "float2" 3 6 ;
createNode ramp -n "TradeFoundryNickelSilverBodyGauge";
	rename -uid "FBE38C27-BC43-22E1-D093-979A39458433";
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
createNode ramp -n "TradeFoundryNickelSilverProcess";
	rename -uid "5E1D5B61-2246-EF7E-06F6-6F8BF7BCE098";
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
createNode place2dTexture -n "TradeFoundryNickelSilverProcessLayout";
	rename -uid "521238A2-A14E-B085-3D61-56A3118926FD";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" -17;
createNode fractal -n "TradeFoundryNickelSilverInclusion";
	rename -uid "920E2E6E-334C-824D-251C-E897E52DE828";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryNickelSilverInclusionChart";
	rename -uid "4F1BE4F6-154A-C0B2-827C-4482BF819037";
	setAttr ".re" -type "float2" 22 4 ;
createNode ramp -n "TradeFoundryNickelSilverInclusionGauge";
	rename -uid "1772EAA8-8F4A-9516-59C7-8D924FD97038";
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
createNode ramp -n "TradeFoundryNickelSilverGrain";
	rename -uid "83B5BF6B-B042-3138-0D13-75901BE0545F";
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
createNode place2dTexture -n "TradeFoundryNickelSilverGrainLayout";
	rename -uid "F7DFB6A1-C947-F150-1743-E6949759B966";
	setAttr ".re" -type "float2" 154 1 ;
	setAttr ".r" 14;
createNode ramp -n "TradeFoundryNickelSilverEdge";
	rename -uid "0EF5AFE5-F741-193F-79D1-EB8AAA32FD2B";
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
createNode place2dTexture -n "TradeFoundryNickelSilverEdgeLayout";
	rename -uid "06850D54-4649-7056-D08D-BB8F68D8E74B";
	setAttr ".re" -type "float2" 246 1 ;
	setAttr ".r" -32;
createNode ramp -n "TradeFoundryNickelSilverPolisher";
	rename -uid "1765CAEC-A244-2308-2591-06BACE1AFF92";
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
createNode plusMinusAverage -n "TradeFoundryNickelSilverFacet";
	rename -uid "0397396C-614C-EE4F-9235-43A808966CD9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryNickelSilverFacet0";
	rename -uid "7843A9B0-2B47-35C6-9911-81ACC2F924B0";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeFoundryNickelSilverFacet1";
	rename -uid "1B8598DE-B148-E8EF-A298-FAB4BBA7C1A2";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryNickelSilverFacet2";
	rename -uid "89315E84-9E47-5677-BA60-C29DB76993F5";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeFoundryNickelSilverGleam";
	rename -uid "1750AD16-2049-6E9C-1B20-BA8DD419FF60";
createNode blendColors -n "TradeFoundryNickelSilverContact";
	rename -uid "1A3DCF42-924E-6B3C-7C7B-4E964BDA4A0D";
createNode plusMinusAverage -n "TradeFoundryNickelSilverBearing";
	rename -uid "3FD36C8A-8A40-358A-F3D7-B2B7A7153E8D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryNickelSilverBearing0";
	rename -uid "07D50EA2-6348-1471-8305-39A8A70288C9";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryNickelSilverBearing1";
	rename -uid "6A1CA813-C049-0A77-E1AD-C3A6014AF0AA";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryNickelSilverBearing2";
	rename -uid "D2C3D5F2-4C49-7C4F-0D1E-568722C1E296";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryNickelSilverBearing3";
	rename -uid "AE209805-5D4D-1220-EAC4-27A60A3CD02B";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryNickelSilverProfile";
	rename -uid "6FCD04D4-DD47-800C-7882-429C745FDA08";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryNickelSilverProfile0";
	rename -uid "2D2B7E7B-284F-31BE-94F1-4AB507627850";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryNickelSilverProfile1";
	rename -uid "52C9ED75-6043-6200-AE73-EEA5030FCAC7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryNickelSilverProfile2";
	rename -uid "C883D35F-894A-A9B7-8B73-0EAC312EC476";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryNickelSilverBodyColour";
	rename -uid "6FA6E30F-3043-3E79-0DE4-009C39D1CBBF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryNickelSilverBodyColour0";
	rename -uid "EF77F143-5F4F-EBDF-A816-7583744CA7F4";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryNickelSilverBodyColour1";
	rename -uid "202752B1-0B44-E0D2-2E32-1A98EEEAB70E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryNickelSilverBodyColour2";
	rename -uid "6DB5996C-F242-7F6C-3585-92B6128C23FE";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryNickelSilverBodyColour3";
	rename -uid "A8CC0550-2B4C-91BC-D0EA-2C84AAB85E67";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryNickelSilverPigment";
	rename -uid "27664781-0E4B-1DA3-5C80-38AC93D0A6DA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13843161 0.13286832 0.13013647 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.49693298 0.50888133 0.48514995 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.76052451 0.73791039 0.70837575 ;
createNode ramp -n "TradeFoundryNickelSilverScatter";
	rename -uid "48D28597-2C44-EDFB-6E00-01A270D6CA88";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.3048 0.3048 0.3048 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.15989999 0.15989999 0.15989999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.12 0.12 0.12 ;
createNode aiStandardSurface -n "TradeFoundryNickelSilver";
	rename -uid "7CB73DC1-CF49-1ED0-DF9D-93A698578945";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.091 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.46000000834465027;
	setAttr ".metalness" 0.95999997854232788;
	setAttr ".transmission_depth" 0.091;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".coat_roughness" 0.10620000213384628;
	setAttr ".maker" -type "string" "{\"coat\": 0.01, \"composition\": \"Copper nickel zinc sheet\", \"family\": \"Foundries and engineering\", \"finish\": \"Buffing felt with fine diagonal drag\", \"heightCm\": 12.0, \"key\": \"FoundryNickelSilver\", \"metalness\": 0.96, \"method\": \"cut\", \"name\": \"Nickel silver\", \"palette\": [\"686665\", \"bbbdb9\", \"e2dfdb\"], \"reliefCm\": 0.0033, \"roughMax\": 0.33, \"roughMin\": 0.12, \"source\": \"Nickel silver\", \"specularAnisotropy\": 0.46, \"specularIOR\": 1.51, \"structure\": \"Cross-drawn pale alloy stock\", \"subsurface\": 0.0, \"thicknessCm\": 0.091, \"tools\": [\"swell3x6\", \"roll11@-17\", \"cord22x4\", \"file154@14\", \"fold246@-32\"], \"transmission\": 0.0, \"widthCm\": 8.0}";
createNode bump2d -n "TradeFoundryNickelSilverStrike";
	rename -uid "6FF88E02-F445-0F37-C3BA-EEA640928C40";
	setAttr ".bd" 0.0032999999821186066;
createNode shadingEngine -n "TradeFoundryNickelSilverSG";
	rename -uid "04A88F15-E642-5658-CBFB-ABA4E992C858";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "E941C053-2141-AF21-2EC2-C59276C3956D";
createNode polyCube -n "polyCube16";
	rename -uid "C8320B15-1549-F32F-2A28-6CA058271C4D";
	setAttr ".w" 8;
	setAttr ".h" 0.091;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryNickelSilverReading";
	rename -uid "CF0D4364-BF47-9375-6B6A-1D8F5C0D392E";
	setAttr ".i1" -type "float3" 0.52709424 0.20170826 1 ;
createNode ramp -n "TradeFoundryPewterBody";
	rename -uid "C219F2B5-0541-5360-929B-EFB67EC0D32F";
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
createNode place2dTexture -n "TradeFoundryPewterBodyLayout";
	rename -uid "42E19379-CC4B-A85B-8C97-ADAFD5371C60";
	setAttr ".re" -type "float2" 2 1 ;
createNode fractal -n "TradeFoundryPewterProcess";
	rename -uid "3DDE5D55-6741-C1B1-143A-6F8E7F4FCDD1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryPewterProcessChart";
	rename -uid "E19C5DD0-3249-0C1E-EA31-9081C25C95C2";
	setAttr ".re" -type "float2" 7 3 ;
createNode ramp -n "TradeFoundryPewterProcessGauge";
	rename -uid "9338054C-7A46-D0B3-616C-8D914E938B63";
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
createNode fractal -n "TradeFoundryPewterInclusion";
	rename -uid "2710F1C6-9A4E-E8A2-D1DA-828A3E766CAD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryPewterInclusionChart";
	rename -uid "2662F11F-F240-BF37-818B-89BCA0C7CD95";
	setAttr ".re" -type "float2" 19 14 ;
createNode ramp -n "TradeFoundryPewterInclusionGauge";
	rename -uid "AEA0CB0B-FE4D-D4EF-3EC2-6E9CB46077DF";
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
createNode fractal -n "TradeFoundryPewterGrain";
	rename -uid "CF5DAC15-5740-0DE5-8BF8-009A5D314507";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryPewterGrainChart";
	rename -uid "284D49B1-324F-E557-36FB-049FAA0D4D99";
	setAttr ".re" -type "float2" 125 98 ;
createNode ramp -n "TradeFoundryPewterGrainGauge";
	rename -uid "8A9B0AE1-7847-3FE2-3F29-A587F21EB265";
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
createNode ramp -n "TradeFoundryPewterEdge";
	rename -uid "94A5FA27-A945-3FD7-08CF-BA8C12959FA0";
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
createNode place2dTexture -n "TradeFoundryPewterEdgeLayout";
	rename -uid "8D0B8E9B-4043-3843-807B-DEA90B69B9E3";
	setAttr ".re" -type "float2" 158 186 ;
	setAttr ".n" -type "float2" 0.17 0.1241 ;
createNode plusMinusAverage -n "TradeFoundryPewterChill";
	rename -uid "F3A5B49E-2349-6758-74B5-409F37C0C3E7";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryPewterChill0";
	rename -uid "1BCC86F0-5347-F19C-914E-A198653FB7B2";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeFoundryPewterChill1";
	rename -uid "5C999A69-5A4D-50CF-2B5D-869944938AEB";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeFoundryPewterGas";
	rename -uid "0E9FEA00-3840-F4D1-A646-03A4B69D5799";
createNode plusMinusAverage -n "TradeFoundryPewterMelt";
	rename -uid "A8F4FAA6-5E4D-B5B0-F064-AB9AA8002189";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryPewterMelt0";
	rename -uid "58475CF9-2747-C478-7A3F-ED90BC11B934";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundryPewterMelt1";
	rename -uid "FF56249C-284E-F293-B2DB-018FD1673D2E";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundryPewterMelt2";
	rename -uid "D00ABDAE-5D44-AFE1-F354-E88389A861E3";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeFoundryPewterContact";
	rename -uid "62403CFF-9A42-0C6F-4E91-788C2385E1EE";
createNode plusMinusAverage -n "TradeFoundryPewterBearing";
	rename -uid "6F1EE082-1247-9EF5-9FC0-8193E2C9000B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryPewterBearing0";
	rename -uid "E0F00480-D84D-E5E6-5A3E-53943EBD6B6D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryPewterBearing1";
	rename -uid "64C48E8E-974C-A5C3-EE5B-AD886C717BE7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryPewterBearing2";
	rename -uid "29EDFC22-B34A-CED1-7612-3FB45E2F5295";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryPewterBearing3";
	rename -uid "5761CFA6-334B-6224-199B-07BDE9520EE3";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryPewterProfile";
	rename -uid "72F3F27A-214E-518F-9562-31A3F264EF36";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryPewterProfile0";
	rename -uid "5381FA8B-0B42-12EB-B4BA-ADA0201B5624";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryPewterProfile1";
	rename -uid "A0D1FD6C-C145-E0C5-DCAF-D8A02756A345";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryPewterProfile2";
	rename -uid "206E1494-614B-4F6E-400A-90BB036A4C31";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryPewterBodyColour";
	rename -uid "79011A4D-AF49-A502-5F32-3B88949F55E5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryPewterBodyColour0";
	rename -uid "BA126969-B64F-F3C7-00EF-EFB2975DE764";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryPewterBodyColour1";
	rename -uid "939D9471-184D-78A8-0CE6-54B1E1B4D8FC";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryPewterBodyColour2";
	rename -uid "44098251-784B-80F2-4EED-1DB8477F4028";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryPewterBodyColour3";
	rename -uid "E8ED4606-2542-B9A1-0CB3-8EB39653458D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryPewterPigment";
	rename -uid "E40B0E24-9643-222C-0532-6D9CDA572E21";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13286832 0.12213878 0.11953843 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.3662526 0.36130679 0.33716363 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.56471151 0.57112485 0.56471151 ;
createNode ramp -n "TradeFoundryPewterScatter";
	rename -uid "0D16C1F1-6641-AE35-FC04-67B78410D1AF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.5528 0.5528 0.5528 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.3389 0.3389 0.3389 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.28 0.28 0.28 ;
createNode aiStandardSurface -n "TradeFoundryPewter";
	rename -uid "27C10E77-F443-B344-A12B-688768C1DD3F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.28 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.23000000417232513;
	setAttr ".metalness" 0.82999998331069946;
	setAttr ".transmission_depth" 0.28;
	setAttr ".coat_roughness" 0.22259999811649323;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Tin rich cast ware\", \"family\": \"Foundries and engineering\", \"finish\": \"Scoured satin\", \"heightCm\": 9.0, \"key\": \"FoundryPewter\", \"metalness\": 0.83, \"method\": \"pour\", \"name\": \"Pewter\", \"palette\": [\"666261\", \"a3a29d\", \"c6c7c6\"], \"reliefCm\": 0.029, \"roughMax\": 0.59, \"roughMin\": 0.28, \"source\": \"Pewter\", \"specularAnisotropy\": 0.23, \"specularIOR\": 1.52, \"structure\": \"Poured walls and root of mould seam\", \"subsurface\": 0.0, \"thicknessCm\": 0.28, \"tools\": [\"lap2\", \"swell7x3\", \"blow19x14\", \"frost125x98\", \"pit158x186~.17\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeFoundryPewterStrike";
	rename -uid "9DC5CE12-194E-5E80-30FD-0EAB206A7C3F";
	setAttr ".bd" 0.028999999165534973;
createNode shadingEngine -n "TradeFoundryPewterSG";
	rename -uid "AD01C28B-4B44-B10F-BDCB-EDB10171CE42";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "C8AD107E-1D41-E7EC-7219-41A4D81091B1";
createNode polyCube -n "polyCube17";
	rename -uid "7A2F1E51-B340-49AA-3451-2DBB1CFA2746";
	setAttr ".w" 9;
	setAttr ".h" 0.28;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryPewterReading";
	rename -uid "AAF78DE5-494F-0B16-EC89-E49D70198FA2";
	setAttr ".i1" -type "float3" 0.5045771 0.42458922 1 ;
createNode ramp -n "TradeFoundryBritanniaMetalBody";
	rename -uid "772D6A82-0B4C-BD0B-092A-7CA38857D503";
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
createNode place2dTexture -n "TradeFoundryBritanniaMetalBodyLayout";
	rename -uid "2CE3B5E2-F24A-BFA1-22ED-1BB2A4765A55";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryBritanniaMetalProcess";
	rename -uid "F66A0176-E243-222E-CF1D-01AB4FE9F750";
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
createNode place2dTexture -n "TradeFoundryBritanniaMetalProcessLayout";
	rename -uid "35BCB84A-7645-C29D-428E-64924BD8268A";
	setAttr ".re" -type "float2" 16 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0080000004 0.0058400002 ;
createNode fractal -n "TradeFoundryBritanniaMetalInclusion";
	rename -uid "52404EE1-C542-9926-A91F-9D936E8D8EE5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryBritanniaMetalInclusionChart";
	rename -uid "C9FD7F27-9E4A-8D24-F29F-7196DBCD1727";
	setAttr ".re" -type "float2" 2 26 ;
createNode ramp -n "TradeFoundryBritanniaMetalInclusionGauge";
	rename -uid "140C0DA4-AA42-55D9-3DBE-8E915EFAFF74";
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
createNode ramp -n "TradeFoundryBritanniaMetalGrain";
	rename -uid "CB174DF0-A54C-2D98-5F9D-BCA0A9570F52";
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
createNode place2dTexture -n "TradeFoundryBritanniaMetalGrainLayout";
	rename -uid "5B53313E-1649-5EAE-6201-DE936EFFC8ED";
	setAttr ".re" -type "float2" 137 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryBritanniaMetalEdge";
	rename -uid "00819558-4646-3B3F-26B6-5099B4E417EC";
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
createNode place2dTexture -n "TradeFoundryBritanniaMetalEdgeLayout";
	rename -uid "ED10DDF9-6641-5503-D9F6-25BF14F8CB4E";
	setAttr ".re" -type "float2" 291 1 ;
	setAttr ".r" 87;
	setAttr ".n" -type "float2" 0.0049999999 0.0036500001 ;
createNode blendColors -n "TradeFoundryBritanniaMetalCords";
	rename -uid "DA6BACDD-7D4E-7CBB-335F-1EAAFA2365D7";
createNode plusMinusAverage -n "TradeFoundryBritanniaMetalSweep";
	rename -uid "C0C964F0-8A4A-E7F4-35F8-F89FE382478A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBritanniaMetalSweep0";
	rename -uid "62DECBEB-7D46-1C6C-283E-D0B4AC9E059C";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundryBritanniaMetalSweep1";
	rename -uid "A112C319-D44E-70E2-F5DB-58A8A5CA7F3F";
	setAttr ".i2" 0.39;
createNode multDL -n "TradeFoundryBritanniaMetalSweep2";
	rename -uid "E7466941-8A4F-A36B-D3C8-B5961739C9BA";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradeFoundryBritanniaMetalGather";
	rename -uid "0C7267B9-F94A-E867-9560-3D9E2E576ECD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBritanniaMetalGather0";
	rename -uid "F7DBB14F-7B4B-8000-138A-8BA9C7203973";
	setAttr ".i2" 0.52;
createNode multDL -n "TradeFoundryBritanniaMetalGather1";
	rename -uid "3620F497-2E44-6B05-C0C0-8DB55EE003EF";
	setAttr ".i2" 0.27;
createNode multDL -n "TradeFoundryBritanniaMetalGather2";
	rename -uid "68711B53-3245-A604-6D54-6F9F26AF7BF0";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradeFoundryBritanniaMetalContact";
	rename -uid "A33B734D-CB4D-71DD-C717-7A93F5DFCFC5";
createNode plusMinusAverage -n "TradeFoundryBritanniaMetalBearing";
	rename -uid "35778F90-F54C-7F66-A754-698CE9C4C124";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBritanniaMetalBearing0";
	rename -uid "3AD80FF6-BB47-AE88-F609-7883C1713758";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryBritanniaMetalBearing1";
	rename -uid "787A19E6-D84F-CDB8-0E45-0F8B809F22C5";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryBritanniaMetalBearing2";
	rename -uid "3696CAB4-0B4A-9F7F-CB78-8B885F21E9EC";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryBritanniaMetalBearing3";
	rename -uid "991DE279-2F4B-73CF-352E-AC907314A3CC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryBritanniaMetalProfile";
	rename -uid "845E8640-7342-B734-3DA7-74B883BA0EDA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBritanniaMetalProfile0";
	rename -uid "A629D3DF-FB42-70CF-F7D1-E0B5386A8084";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryBritanniaMetalProfile1";
	rename -uid "00ECD1AA-A642-788A-CE57-F780B01E5F1A";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryBritanniaMetalProfile2";
	rename -uid "43674278-3C47-6050-9DBB-A3B84F45CCD6";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryBritanniaMetalBodyColour";
	rename -uid "C8A5165C-9E44-9F9D-134F-8CA6FF4703FC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBritanniaMetalBodyColour0";
	rename -uid "34F57F3E-D94D-425E-39DF-93819422247E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryBritanniaMetalBodyColour1";
	rename -uid "D756FE0D-4945-0653-D3E3-0A811B72A8DA";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryBritanniaMetalBodyColour2";
	rename -uid "BCFDFA3F-214A-0076-C6A1-3DA8B7EC5E69";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryBritanniaMetalBodyColour3";
	rename -uid "D4EEDF8C-4C44-3256-0E63-4F8FC695597C";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryBritanniaMetalPigment";
	rename -uid "03627873-FC40-9120-02E7-A9A6B223E417";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.2195262 0.20863687 0.19120169 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.51491767 0.50288647 0.47353148 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.71569347 0.73046076 0.66538727 ;
createNode ramp -n "TradeFoundryBritanniaMetalScatter";
	rename -uid "876E32D6-B240-971A-F90A-80A2EEDDCAC1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.41600001 0.41600001 0.41600001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.38528001 0.38528001 0.38528001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.20863999 0.20863999 0.20863999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
createNode aiStandardSurface -n "TradeFoundryBritanniaMetal";
	rename -uid "98169DA8-A048-D66F-C203-A59795275506";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.13 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.56999999284744263;
	setAttr ".metalness" 0.93000000715255737;
	setAttr ".transmission_depth" 0.13;
	setAttr ".coat" 0.02500000037252903;
	setAttr ".coat_roughness" 0.13823999464511871;
	setAttr ".maker" -type "string" "{\"coat\": 0.025, \"composition\": \"Tin antimony copper alloy\", \"family\": \"Foundries and engineering\", \"finish\": \"Burnished with slightly rippled shoulder\", \"heightCm\": 14.0, \"key\": \"FoundryBritanniaMetal\", \"metalness\": 0.93, \"method\": \"spin\", \"name\": \"Britannia metal\", \"palette\": [\"817e79\", \"bebcb7\", \"dcded5\"], \"reliefCm\": 0.012, \"roughMax\": 0.416, \"roughMin\": 0.16, \"source\": \"Britannia metal\", \"specularAnisotropy\": 0.57, \"specularIOR\": 1.51, \"structure\": \"Spun white metal on a former\", \"subsurface\": 0.0, \"thicknessCm\": 0.13, \"tools\": [\"fly6@90\", \"roll16@90~.008\", \"cord2x26\", \"file137@90\", \"comb291@87~.005\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradeFoundryBritanniaMetalStrike";
	rename -uid "47291AA3-2548-0F83-784A-CC928626276C";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeFoundryBritanniaMetalSG";
	rename -uid "7FC66619-6B4C-59C3-DE34-539FE2B2D1E8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "E0F0687F-384B-AA7D-6FC9-47B88DFCCB02";
createNode polyCube -n "polyCube18";
	rename -uid "3050A1AD-0E4D-F743-CD05-BBB01185BB5C";
	setAttr ".w" 11;
	setAttr ".h" 0.13;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryBritanniaMetalReading";
	rename -uid "B2B29CA0-DA4C-CF7F-E3D4-A7AE1CA505B5";
	setAttr ".i1" -type "float3" 0.31334499 0.35805076 1 ;
createNode ramp -n "TradeFoundrySolderBody";
	rename -uid "9B4F3CD5-0947-9D97-F747-F3A0C1E2FB3F";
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
createNode place2dTexture -n "TradeFoundrySolderBodyLayout";
	rename -uid "82768DED-1E49-270A-B3F9-66AFA209A8BE";
	setAttr ".n" -type "float2" 0.030999999 0.02263 ;
createNode ramp -n "TradeFoundrySolderProcess";
	rename -uid "DF08E3FC-D244-AA6E-259F-2EB2ACB39E61";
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
createNode place2dTexture -n "TradeFoundrySolderProcessLayout";
	rename -uid "863B862C-C54C-1E12-3DC7-46907FBA80BF";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.037999999 0.02774 ;
createNode fractal -n "TradeFoundrySolderInclusion";
	rename -uid "BCE8B8A7-CF48-93C2-2991-C4977B69085A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundrySolderInclusionChart";
	rename -uid "5B9231B7-DB42-AE5E-5EBB-249E7BF2C8FF";
	setAttr ".re" -type "float2" 11 36 ;
createNode ramp -n "TradeFoundrySolderInclusionGauge";
	rename -uid "D9920A42-C748-F6F1-84C1-32B6EA12BBDC";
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
createNode fractal -n "TradeFoundrySolderGrain";
	rename -uid "3B369D7B-5842-31F1-6D33-52A0112CDF02";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundrySolderGrainChart";
	rename -uid "ADD5711C-C74E-35E2-4DA3-4C875C414A5E";
	setAttr ".re" -type "float2" 64 139 ;
createNode ramp -n "TradeFoundrySolderGrainGauge";
	rename -uid "D57160A2-6343-CE19-0FED-35A159F199F9";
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
createNode fractal -n "TradeFoundrySolderEdge";
	rename -uid "C8D8CC49-D74B-5C2C-862B-C39B3E4AB3F0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundrySolderEdgeChart";
	rename -uid "4ADAF480-1A4D-97CD-1847-56A1DA5F5614";
	setAttr ".re" -type "float2" 173 268 ;
createNode ramp -n "TradeFoundrySolderEdgeGauge";
	rename -uid "32100378-D145-F70B-5E16-8EB628BECC3C";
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
createNode plusMinusAverage -n "TradeFoundrySolderChill";
	rename -uid "4721304F-AF47-0A50-83BF-02A1399EEA2A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundrySolderChill0";
	rename -uid "421AD2CC-074C-F106-ADAD-3787CCBCBDCD";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeFoundrySolderChill1";
	rename -uid "AA93CDA9-384E-8B9D-8D01-97B61A6DDDB8";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeFoundrySolderGas";
	rename -uid "46E96252-FA48-1FA5-2016-A7A53EFA5FEF";
createNode plusMinusAverage -n "TradeFoundrySolderMelt";
	rename -uid "3542840D-6B4B-8C11-96EC-5F8433532B5C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundrySolderMelt0";
	rename -uid "9272C732-8348-281E-9403-DDBA0528F6D4";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundrySolderMelt1";
	rename -uid "176C6E0C-3D43-B2F8-29DD-C99020996E26";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundrySolderMelt2";
	rename -uid "5A15244D-BB4A-CB4C-79B7-49BEFAD49030";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeFoundrySolderContact";
	rename -uid "71F99F03-CC46-6A7F-A7AE-B99D035DCF01";
createNode plusMinusAverage -n "TradeFoundrySolderBearing";
	rename -uid "3D4FB29E-A447-B41D-84C5-D6B27F9FD732";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundrySolderBearing0";
	rename -uid "5806166B-9F48-9ED8-C093-8A8C4C66CC35";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundrySolderBearing1";
	rename -uid "7AA6B023-3845-F6A3-DAD5-12AF1DF8A2A1";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundrySolderBearing2";
	rename -uid "92599A8D-9242-813E-8041-30AD800082B7";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundrySolderBearing3";
	rename -uid "C287F468-0447-1DFB-18C1-5A9957EFEFE8";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundrySolderProfile";
	rename -uid "A22BD80A-5D49-EE58-2825-549CA4012BAE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundrySolderProfile0";
	rename -uid "C8CB8471-084B-1026-7AFF-58AD466E09AD";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundrySolderProfile1";
	rename -uid "B9D49602-6B4E-7177-2CBA-9895EA1FCB72";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundrySolderProfile2";
	rename -uid "E32DB625-8641-CF1E-5F68-4B8B1CD7F611";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundrySolderBodyColour";
	rename -uid "7D0129F1-8349-AA74-5493-CBA3B01EE5D0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundrySolderBodyColour0";
	rename -uid "1282F075-9B4D-9E96-5641-5191B3EE62EA";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundrySolderBodyColour1";
	rename -uid "1359E8E8-7A42-19E2-E75F-74837ABB958C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundrySolderBodyColour2";
	rename -uid "25996DF3-634D-0EDA-11F9-BABF6B7F35AD";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundrySolderBodyColour3";
	rename -uid "2BF0A3D9-9242-709D-46CF-499ECE45F4BB";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundrySolderPigment";
	rename -uid "28427F83-9142-4C8F-CB7D-578E1C481711";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.093058966 0.082282707 0.10461649 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.32314321 0.3277781 0.36130679 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.57758045 0.59061885 0.56471151 ;
createNode ramp -n "TradeFoundrySolderScatter";
	rename -uid "C7BFD7E0-CD41-C259-0ADD-13B57A328336";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.51099998 0.51099998 0.51099998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.28674999 0.28674999 0.28674999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.22499999 0.22499999 0.22499999 ;
createNode aiStandardSurface -n "TradeFoundrySolder";
	rename -uid "4CCC4C02-7946-8822-11FF-85A1DE9E12D9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.38 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.20999999344348907;
	setAttr ".metalness" 0.8399999737739563;
	setAttr ".transmission_depth" 0.38;
	setAttr ".coat_roughness" 0.18950000405311584;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Tin lead joint stock\", \"family\": \"Foundries and engineering\", \"finish\": \"Cooled meniscus\", \"heightCm\": 13.0, \"key\": \"FoundrySolder\", \"metalness\": 0.84, \"method\": \"pour\", \"name\": \"Solder\", \"palette\": [\"56515b\", \"9a9ba2\", \"c8cac6\"], \"reliefCm\": 0.218, \"roughMax\": 0.55, \"roughMin\": 0.225, \"source\": \"Solder\", \"specularAnisotropy\": 0.21, \"specularIOR\": 1.5, \"structure\": \"Puddled seam with a convex bead and melt front\", \"subsurface\": 0.0, \"thicknessCm\": 0.38, \"tools\": [\"wire1~.031\", \"curl13@90~.038\", \"blow11x36\", \"rind64x139\", \"scale173x268\"], \"transmission\": 0.0, \"widthCm\": 3.7}";
createNode bump2d -n "TradeFoundrySolderStrike";
	rename -uid "99268691-7149-E17A-9617-BC8384540D12";
	setAttr ".bd" 0.21799999475479126;
createNode shadingEngine -n "TradeFoundrySolderSG";
	rename -uid "3F5B56DA-4743-A67E-FB2C-4399D3B389D8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "95A2CCB2-1647-1220-F1D3-0EBA419B5A95";
createNode polyCube -n "polyCube19";
	rename -uid "6BF39D43-AF41-8137-3750-56804DF0E5BF";
	setAttr ".w" 3.7;
	setAttr ".h" 0.38;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundrySolderReading";
	rename -uid "72800E2D-944A-3655-7C39-C1A47CDDCF9F";
	setAttr ".i1" -type "float3" 0.4270328 0.41119987 1 ;
createNode fractal -n "TradeFoundryGraphiteBody";
	rename -uid "DC47F0FA-834D-4336-E667-D1A8CBE9CD41";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGraphiteBodyChart";
	rename -uid "5599A05E-3949-A3BC-D596-2D908196104A";
	setAttr ".re" -type "float2" 3 8 ;
	setAttr ".r" 23;
createNode ramp -n "TradeFoundryGraphiteBodyGauge";
	rename -uid "869C36A3-E24A-0671-DDDC-C197AA4F3743";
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
createNode fractal -n "TradeFoundryGraphiteProcess";
	rename -uid "963F7D13-914D-2B80-81B2-2FB5799ECDCC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGraphiteProcessChart";
	rename -uid "A8F1F008-FB48-65A8-39C8-218DFDC2DA0B";
	setAttr ".re" -type "float2" 11 5 ;
	setAttr ".r" -12.000000000000002;
createNode ramp -n "TradeFoundryGraphiteProcessGauge";
	rename -uid "B73587A1-154F-61E8-E989-3EAB99CBF689";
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
createNode fractal -n "TradeFoundryGraphiteInclusion";
	rename -uid "167B9CD9-2746-8FD5-342F-3391ECFAD0D0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGraphiteInclusionChart";
	rename -uid "6B1765C7-3A4C-FC8F-2CCF-E2ADB540EB0C";
	setAttr ".re" -type "float2" 18 9 ;
	setAttr ".r" 24.000000000000004;
createNode ramp -n "TradeFoundryGraphiteInclusionGauge";
	rename -uid "9AB27C86-4F43-2E2E-6021-4AB16456877D";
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
createNode ramp -n "TradeFoundryGraphiteGrain";
	rename -uid "971C4B93-3D40-9066-183C-AB9515D38098";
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
createNode place2dTexture -n "TradeFoundryGraphiteGrainLayout";
	rename -uid "4EAC8081-214B-161D-BB06-66983556A7DB";
	setAttr ".re" -type "float2" 117 1 ;
	setAttr ".r" 23;
	setAttr ".n" -type "float2" 0.039000001 0.02847 ;
createNode fractal -n "TradeFoundryGraphiteEdge";
	rename -uid "42C72660-A347-B26E-D484-F6B65A08AF08";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryGraphiteEdgeChart";
	rename -uid "F8129ACA-674D-4516-548D-FC9149308357";
	setAttr ".re" -type "float2" 215 114 ;
createNode ramp -n "TradeFoundryGraphiteEdgeGauge";
	rename -uid "91C521B4-884A-0C73-892F-67A31D17612C";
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
createNode ramp -n "TradeFoundryGraphiteContour";
	rename -uid "E6F3ACE1-964D-5323-0DB6-618D073F81FE";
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
createNode blendColors -n "TradeFoundryGraphitePlies";
	rename -uid "8CE4E5FA-5748-5D6F-3AA8-D48CDBD78354";
createNode plusMinusAverage -n "TradeFoundryGraphiteStack";
	rename -uid "349E7857-3045-972E-3405-5DBA87BB0C4C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGraphiteStack0";
	rename -uid "0A9620E4-B646-1302-987D-2AA8E4A0B5C5";
	setAttr ".i2" 0.36;
createNode multDL -n "TradeFoundryGraphiteStack1";
	rename -uid "A3565263-764B-9101-6FCD-968E8C4133E6";
	setAttr ".i2" 0.5;
createNode multDL -n "TradeFoundryGraphiteStack2";
	rename -uid "1ECAB643-2C4A-258D-57D1-6C8D8B5A6486";
	setAttr ".i2" 0.14;
createNode blendColors -n "TradeFoundryGraphiteContact";
	rename -uid "295A7FD5-394A-9C58-C7B3-F4A0F17AFF32";
createNode plusMinusAverage -n "TradeFoundryGraphiteBearing";
	rename -uid "B80EE1F8-8949-0271-8860-CF9A6D6954C7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGraphiteBearing0";
	rename -uid "C0FEF8A3-754B-D02B-78DD-AC8C79FFFEFC";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryGraphiteBearing1";
	rename -uid "2C5B9AC6-0044-9D40-9FC6-74A28BACCBDD";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryGraphiteBearing2";
	rename -uid "20D4BBCF-F544-EFA8-B25A-E18FC02B8DFC";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryGraphiteBearing3";
	rename -uid "7876B52B-2244-89BF-AC6F-9DB2F30FE686";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryGraphiteProfile";
	rename -uid "5EA653F7-8542-11F8-CF71-A7A5DEAC9136";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryGraphiteProfile0";
	rename -uid "FE40C33B-4D4F-E150-B5B7-6D943C4F03A2";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryGraphiteProfile1";
	rename -uid "78295F23-C34F-230F-58AD-08A88DF2A1A5";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryGraphiteProfile2";
	rename -uid "25AD7974-B44D-7498-F640-A78A7199A788";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryGraphiteBodyColour";
	rename -uid "57C603F1-6049-45A0-99DA-CEB89D502DD6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryGraphiteBodyColour0";
	rename -uid "442446F3-184C-1ED8-C4E4-1C933F43B073";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryGraphiteBodyColour1";
	rename -uid "0DB0520B-D040-48ED-744E-26A487D09BC3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryGraphiteBodyColour2";
	rename -uid "017BEC05-3844-85F2-4EC9-04945D495797";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryGraphiteBodyColour3";
	rename -uid "7F495298-6F4B-0A70-030D-01806969DCD9";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryGraphitePigment";
	rename -uid "04A3C2B6-DD47-BF33-E4AC-14ABFF97CB8E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0065120906 0.0080231931 0.014443844 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.048171826 0.05780543 0.076185383 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.17144111 0.18782078 0.23074006 ;
createNode ramp -n "TradeFoundryGraphiteScatter";
	rename -uid "E6A03E86-414E-70CF-95AE-DF8E93CE1DB0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.52135998 0.52135998 0.52135998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.29918 0.29918 0.29918 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.23800001 0.23800001 0.23800001 ;
createNode aiStandardSurface -n "TradeFoundryGraphite";
	rename -uid "62BC4BB5-BB46-5A11-1EA6-94A857318015";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.63 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.7599999904632568;
	setAttr ".specular_anisotropy" 0.49000000953674316;
	setAttr ".metalness" 0.50999999046325684;
	setAttr ".transmission_depth" 0.63;
	setAttr ".coat" 0.14000000059604645;
	setAttr ".coat_roughness" 0.19740000367164612;
	setAttr ".maker" -type "string" "{\"coat\": 0.14, \"composition\": \"Crystalline carbon\", \"family\": \"Foundries and engineering\", \"finish\": \"Rubbed metallic sheen\", \"heightCm\": 7.8, \"key\": \"FoundryGraphite\", \"metalness\": 0.51, \"method\": \"lamina\", \"name\": \"Graphite\", \"palette\": [\"131620\", \"3e444e\", \"737884\"], \"reliefCm\": 0.022, \"roughMax\": 0.56, \"roughMin\": 0.238, \"source\": \"Graphite\", \"specularAnisotropy\": 0.49, \"specularIOR\": 1.76, \"structure\": \"Flaky cleavage sheets and soft bedding\", \"subsurface\": 0.0, \"thicknessCm\": 0.63, \"tools\": [\"cord3x8@23\", \"slag11x5@-12\", \"scale18x9@24\", \"fold117@23~.039\", \"fleck215x114\"], \"transmission\": 0.0, \"widthCm\": 6.8}";
createNode bump2d -n "TradeFoundryGraphiteStrike";
	rename -uid "E976DFA0-2644-BEEA-7186-9CA257AD8B9D";
	setAttr ".bd" 0.02199999988079071;
createNode shadingEngine -n "TradeFoundryGraphiteSG";
	rename -uid "0C2AC5B6-934D-CBB8-7A75-8DAFEBD67DC1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "E7B77D7C-0F4F-FB41-5CF2-6893253737FF";
createNode polyCube -n "polyCube20";
	rename -uid "3F08DA39-8740-4C19-D4CA-65957E08A6E4";
	setAttr ".w" 6.8;
	setAttr ".h" 0.63;
	setAttr ".d" 7.8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryGraphiteReading";
	rename -uid "DB3C00FE-764C-4724-5773-699E38B33397";
	setAttr ".i1" -type "float3" 0.55257601 0.32176775 1 ;
createNode ramp -n "TradeFoundryBlackleadStovePolishBody";
	rename -uid "21EE876B-2C4C-3900-5C14-18AA1BED0D6D";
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
createNode place2dTexture -n "TradeFoundryBlackleadStovePolishBodyLayout";
	rename -uid "1013F6F6-F342-BB22-05A5-118889BD4886";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".n" -type "float2" 0.054000001 0.039420001 ;
createNode ramp -n "TradeFoundryBlackleadStovePolishProcess";
	rename -uid "68EDCF4F-6344-FC90-8A5E-0287D1B938B0";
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
createNode place2dTexture -n "TradeFoundryBlackleadStovePolishProcessLayout";
	rename -uid "C1AD2859-FA47-0C43-9208-20B094E9797F";
	setAttr ".re" -type "float2" 10 1 ;
	setAttr ".r" -42;
	setAttr ".n" -type "float2" 0.063000001 0.045990001 ;
createNode fractal -n "TradeFoundryBlackleadStovePolishInclusion";
	rename -uid "89B4F479-1F42-5345-3E91-BB82D235C6AD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryBlackleadStovePolishInclusionChart";
	rename -uid "839DBF8D-DC4B-9D28-214C-4081A0A98313";
	setAttr ".re" -type "float2" 27 26 ;
createNode ramp -n "TradeFoundryBlackleadStovePolishInclusionGauge";
	rename -uid "2F2F0847-A548-AB9C-B85B-A88B0F481DB7";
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
createNode ramp -n "TradeFoundryBlackleadStovePolishGrain";
	rename -uid "E2FFEEE1-734E-1E0A-B534-D7813D0FFD71";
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
createNode place2dTexture -n "TradeFoundryBlackleadStovePolishGrainLayout";
	rename -uid "AD34B39D-2345-BB1B-CA4A-7282AB983BE3";
	setAttr ".re" -type "float2" 116 1 ;
	setAttr ".r" -40;
	setAttr ".n" -type "float2" 0.035 0.02555 ;
createNode fractal -n "TradeFoundryBlackleadStovePolishEdge";
	rename -uid "CBDAA7CE-C848-AB89-ABEB-DF8F484E9B9C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryBlackleadStovePolishEdgeChart";
	rename -uid "D2584855-5449-AFBE-8AA4-D3AEE8F37314";
	setAttr ".re" -type "float2" 287 287 ;
createNode ramp -n "TradeFoundryBlackleadStovePolishEdgeGauge";
	rename -uid "B6E3C2F1-B74D-5287-5B2E-7F84BAB988DB";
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
createNode blendColors -n "TradeFoundryBlackleadStovePolishCarry";
	rename -uid "D672A882-844C-3F54-4426-F0AE89EDF591";
createNode plusMinusAverage -n "TradeFoundryBlackleadStovePolishBristles";
	rename -uid "B1524498-A241-AD6C-F01F-859BAC659852";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBlackleadStovePolishBristles0";
	rename -uid "20230B88-3840-55F3-A7F0-719ED8D8DB80";
	setAttr ".i2" 0.54;
createNode multDL -n "TradeFoundryBlackleadStovePolishBristles1";
	rename -uid "7DB0973F-A148-028C-4670-CC95555E38E8";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundryBlackleadStovePolishBristles2";
	rename -uid "6F627E50-634E-7DDA-7E85-C4917A8C5F14";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradeFoundryBlackleadStovePolishGlaze";
	rename -uid "1757F62F-4946-C722-AC08-9D905A2D0A96";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryBlackleadStovePolishGlaze0";
	rename -uid "A75AFCC2-5149-0B4D-D629-49ACF04670AC";
	setAttr ".i2" 0.75;
createNode multDL -n "TradeFoundryBlackleadStovePolishGlaze1";
	rename -uid "9D8C616D-F94A-0110-8049-11B68055857A";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeFoundryBlackleadStovePolishContact";
	rename -uid "3A897D54-D444-CF49-EFB6-03A4F380051B";
createNode plusMinusAverage -n "TradeFoundryBlackleadStovePolishBearing";
	rename -uid "8DCA50E3-EF40-679D-0FE3-0A942F84B70B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBlackleadStovePolishBearing0";
	rename -uid "985256F9-3942-917F-91EB-46845EB2E1F1";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryBlackleadStovePolishBearing1";
	rename -uid "18F636AF-7B45-2FA6-631E-5BB473892A35";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryBlackleadStovePolishBearing2";
	rename -uid "B6EA2885-3F4F-14D0-FEE8-AD9CF6814D6B";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryBlackleadStovePolishBearing3";
	rename -uid "C107CBC2-8D45-732D-8CE2-96B7ABBBD68C";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryBlackleadStovePolishProfile";
	rename -uid "43AECAB2-2146-6BD0-9387-298C92CABBC5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryBlackleadStovePolishProfile0";
	rename -uid "F678AC92-A74F-1800-0ED3-428CC1433211";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryBlackleadStovePolishProfile1";
	rename -uid "D3516688-AC4A-F982-2AF5-1F8764AAED9B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryBlackleadStovePolishProfile2";
	rename -uid "CEA71F85-5943-B735-9448-3A82FCC1A2DA";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryBlackleadStovePolishBodyColour";
	rename -uid "9668D6F2-B84E-1672-FD33-8AA61D0118C3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryBlackleadStovePolishBodyColour0";
	rename -uid "8EF0C2DA-5048-DF14-06F5-F9A1A5819BB4";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryBlackleadStovePolishBodyColour1";
	rename -uid "EDD2FE72-AB49-C6DD-C7AA-B3ABF163E2A7";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryBlackleadStovePolishBodyColour2";
	rename -uid "845E0F52-514A-AD22-A184-03BA3DCFDFAE";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryBlackleadStovePolishBodyColour3";
	rename -uid "42D2C19B-AE44-E174-28C6-EBA8B3F0A716";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryBlackleadStovePolishPigment";
	rename -uid "6B989ABD-FB4A-0517-F469-6687D28538CD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0018211619 0.0021246888 0.0033465358 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.015996294 0.019382361 0.029556835 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.10946171 0.12477182 0.15292615 ;
createNode ramp -n "TradeFoundryBlackleadStovePolishScatter";
	rename -uid "D0F1B942-5748-CA8D-5B30-5E88216E0823";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.53600001 0.53600001 0.53600001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.49088001 0.49088001 0.49088001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.23143999 0.23143999 0.23143999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
createNode aiStandardSurface -n "TradeFoundryBlackleadStovePolish";
	rename -uid "781F069D-5742-748F-2E05-019AFDEF2748";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.72 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.31000000238418579;
	setAttr ".metalness" 0.4699999988079071;
	setAttr ".transmission_depth" 0.72;
	setAttr ".coat" 0.34999999403953552;
	setAttr ".coat_roughness" 0.15503999590873718;
	setAttr ".maker" -type "string" "{\"coat\": 0.35, \"composition\": \"Graphite in a polishing binder\", \"family\": \"Foundries and engineering\", \"finish\": \"Burnished stove black\", \"heightCm\": 14.0, \"key\": \"FoundryBlackleadStovePolish\", \"metalness\": 0.47, \"method\": \"wash\", \"name\": \"Blacklead stove polish\", \"palette\": [\"06070b\", \"222630\", \"5d636d\"], \"reliefCm\": 0.034, \"roughMax\": 0.536, \"roughMin\": 0.16, \"source\": \"Blacklead stove polish\", \"specularAnisotropy\": 0.31, \"specularIOR\": 1.54, \"structure\": \"Pad swirls over sand-cast iron\", \"subsurface\": 0.0, \"thicknessCm\": 0.72, \"tools\": [\"ring3x4~.054\", \"roll10@-42~.063\", \"pore27x26\", \"curl116@-40~.035\", \"fleck287\"], \"transmission\": 0.0, \"widthCm\": 15.0}";
createNode bump2d -n "TradeFoundryBlackleadStovePolishStrike";
	rename -uid "8A58F3CA-7645-C180-FE03-74B0DDAB5FA5";
	setAttr ".bd" 0.034000001847743988;
createNode shadingEngine -n "TradeFoundryBlackleadStovePolishSG";
	rename -uid "3734E3D0-4440-41FC-5F3E-35A0EE1D7446";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "42291218-0444-07B0-339C-5C9D4BC10506";
createNode polyCube -n "polyCube21";
	rename -uid "C43F0CC3-CC49-F832-7B8C-67AC11BAD5DA";
	setAttr ".w" 15;
	setAttr ".h" 0.72;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryBlackleadStovePolishReading";
	rename -uid "A189F405-9F4E-2423-56F5-49A19EF9B60D";
	setAttr ".i1" -type "float3" 0.67837238 0.22954698 1 ;
createNode fractal -n "TradeFoundryCoalClinkerBody";
	rename -uid "984248B0-F441-A2BA-57D9-F08D193DFC6A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCoalClinkerBodyChart";
	rename -uid "953695CF-9F4A-210D-456F-6AB63487BF46";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradeFoundryCoalClinkerBodyGauge";
	rename -uid "448E212A-4645-58B2-9621-2BA54C7094D9";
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
createNode fractal -n "TradeFoundryCoalClinkerProcess";
	rename -uid "4B0006DD-7948-845C-00D4-27ADFBD42A37";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCoalClinkerProcessChart";
	rename -uid "BDF04318-D44F-35CD-8046-17B8EC02C275";
	setAttr ".re" -type "float2" 8 9 ;
createNode ramp -n "TradeFoundryCoalClinkerProcessGauge";
	rename -uid "8F5976FE-4C43-0F63-1B01-6E92D42C33E2";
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
createNode fractal -n "TradeFoundryCoalClinkerInclusion";
	rename -uid "FFFBCCCA-1D42-2E9C-0BB1-44B88D9EDDF0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCoalClinkerInclusionChart";
	rename -uid "0286707B-7043-4B83-44E4-6383E4262831";
	setAttr ".re" -type "float2" 15 15 ;
createNode ramp -n "TradeFoundryCoalClinkerInclusionGauge";
	rename -uid "CA0ECF8A-EA4A-D1A0-58EB-4586FC9B0801";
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
createNode ramp -n "TradeFoundryCoalClinkerGrain";
	rename -uid "737EF75C-8F42-08D0-B9AB-EDA3BD37BDEF";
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
createNode place2dTexture -n "TradeFoundryCoalClinkerGrainLayout";
	rename -uid "F7D63B11-4A43-DACA-A361-3CA8A617A1F9";
	setAttr ".re" -type "float2" 85 68 ;
	setAttr ".n" -type "float2" 0.19 0.13869999 ;
createNode fractal -n "TradeFoundryCoalClinkerEdge";
	rename -uid "34C06C9E-6449-E512-58EF-E1998AD37DB6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCoalClinkerEdgeChart";
	rename -uid "1458BF2D-AF40-B437-4209-49B17E3722F7";
	setAttr ".re" -type "float2" 128 128 ;
createNode ramp -n "TradeFoundryCoalClinkerEdgeGauge";
	rename -uid "A283D61D-AB49-EB3C-A290-75A1B08CD759";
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
createNode plusMinusAverage -n "TradeFoundryCoalClinkerChill";
	rename -uid "79DA3C4C-A846-9367-7159-C08B0082BDDC";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundryCoalClinkerChill0";
	rename -uid "37DE1EA7-BF42-773C-1622-BCB4305C95C9";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeFoundryCoalClinkerChill1";
	rename -uid "36F68CDF-B044-5509-E9AD-3A9347E2A513";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeFoundryCoalClinkerGas";
	rename -uid "B4B87800-5D40-EF2F-6917-E8B23B96AE95";
createNode plusMinusAverage -n "TradeFoundryCoalClinkerMelt";
	rename -uid "D534AC77-914C-7012-E0CD-5DBA80508DE8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCoalClinkerMelt0";
	rename -uid "E702468F-F946-F04C-ADDC-6699E8BF71D1";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundryCoalClinkerMelt1";
	rename -uid "C72A069D-F548-5DAE-33A1-25A89D203A6D";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundryCoalClinkerMelt2";
	rename -uid "51D3CC2E-EF48-02FA-5413-80A0234164E7";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeFoundryCoalClinkerContact";
	rename -uid "B56539A2-C345-B524-D209-95B109223699";
createNode plusMinusAverage -n "TradeFoundryCoalClinkerBearing";
	rename -uid "BB2AB515-7E43-FA95-7F2C-F0961BF92999";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCoalClinkerBearing0";
	rename -uid "6BD04AD5-5B4A-72D2-2F2F-1BA8BD63CF14";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryCoalClinkerBearing1";
	rename -uid "AA05F04E-344E-5832-C207-839354850DBB";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCoalClinkerBearing2";
	rename -uid "CF86B9D9-E34B-BF48-D726-B0834F96725D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryCoalClinkerBearing3";
	rename -uid "70E0B51A-1540-FCF3-F406-B0AB46F49A7F";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryCoalClinkerProfile";
	rename -uid "8B28D040-E248-0C36-1638-F98F4DE5AA21";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCoalClinkerProfile0";
	rename -uid "9832D2CE-1E44-9B7D-D7BE-14944531FA85";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryCoalClinkerProfile1";
	rename -uid "6342BE48-214B-3E02-284F-3AAC6D99F5C3";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryCoalClinkerProfile2";
	rename -uid "5EBC985A-A141-36E0-BD84-D3A32603645D";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryCoalClinkerBodyColour";
	rename -uid "6A54279C-534E-C0E5-C337-9A996851C74F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCoalClinkerBodyColour0";
	rename -uid "4F34604F-F748-3CC4-A324-56B2E9EAE8D6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryCoalClinkerBodyColour1";
	rename -uid "AFCEE208-7C4F-BF9E-A8AA-2EAB155C7F58";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryCoalClinkerBodyColour2";
	rename -uid "87B62C43-0B4B-F709-C92E-82BF9DDDB0AE";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryCoalClinkerBodyColour3";
	rename -uid "F4A66498-0B44-A546-9122-52BDE7226E1F";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryCoalClinkerPigment";
	rename -uid "A0E49505-6947-1356-E4D1-928D7AB55CC9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.006048833 0.004024717 0.006048833 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.068478167 0.040915199 0.031896032 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.31854677 0.18447499 0.12213878 ;
createNode ramp -n "TradeFoundryCoalClinkerScatter";
	rename -uid "DBED14F0-3B40-38D3-CD48-CB9B5ABB7C8E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88499999 0.88499999 0.88499999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.82884002 0.82884002 0.82884002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.50591999 0.50591999 0.50591999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.417 0.417 0.417 ;
createNode aiStandardSurface -n "TradeFoundryCoalClinker";
	rename -uid "5AC372D7-D646-4FAC-9F5E-909BE18C78F7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.6 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5700000524520874;
	setAttr ".specular_anisotropy" 0.029999999329447746;
	setAttr ".metalness" 0.078000001609325409;
	setAttr ".transmission_depth" 2.6;
	setAttr ".coat" 0.11999999731779099;
	setAttr ".coat_roughness" 0.33239999413490295;
	setAttr ".maker" -type "string" "{\"coat\": 0.12, \"composition\": \"Fused ash with glassy inclusions\", \"family\": \"Foundries and engineering\", \"finish\": \"Vitrified and friable patches\", \"heightCm\": 11.0, \"key\": \"FoundryCoalClinker\", \"metalness\": 0.078, \"method\": \"pour\", \"name\": \"Coal clinker\", \"palette\": [\"120d12\", \"4a3932\", \"997762\"], \"reliefCm\": 0.64, \"roughMax\": 0.885, \"roughMin\": 0.417, \"source\": \"Coal clinker\", \"specularAnisotropy\": 0.03, \"specularIOR\": 1.57, \"structure\": \"Vesicular cavities in a broken crust\", \"subsurface\": 0.0, \"thicknessCm\": 2.6, \"tools\": [\"rind3x4\", \"scale8x9\", \"blow15\", \"pit85x68~.19\", \"slag128\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradeFoundryCoalClinkerStrike";
	rename -uid "6290918E-7942-4EBD-3B4B-33BB33C1CC10";
	setAttr ".bd" 0.63999998569488525;
createNode shadingEngine -n "TradeFoundryCoalClinkerSG";
	rename -uid "DDC7756B-0C43-58F8-6E85-26ADFF09587D";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "7F316EC4-D149-009D-7D99-F8842B201049";
createNode polyCube -n "polyCube22";
	rename -uid "3717073E-E74B-5D88-D750-FD90318FEF78";
	setAttr ".w" 11;
	setAttr ".h" 2.6;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryCoalClinkerReading";
	rename -uid "13136693-4546-0DF4-E937-4A8F5352F4A8";
	setAttr ".i1" -type "float3" 0.59370112 0.60436594 1 ;
createNode fractal -n "TradeFoundryForgeScaleBody";
	rename -uid "7906CBE9-A043-63BD-FF9A-6180AD8A4AB8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryForgeScaleBodyChart";
	rename -uid "1194FA2A-384B-8B5E-0030-13AA89355205";
	setAttr ".re" -type "float2" 3 7 ;
createNode ramp -n "TradeFoundryForgeScaleBodyGauge";
	rename -uid "917E871B-814B-744E-C861-8B8A2608AE91";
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
createNode ramp -n "TradeFoundryForgeScaleProcess";
	rename -uid "4CD8D32C-6949-0A5A-80C9-84B4B28985AD";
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
createNode place2dTexture -n "TradeFoundryForgeScaleProcessLayout";
	rename -uid "E67CEFD7-EC4E-E236-DC1B-8583669EA3D2";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 32;
	setAttr ".n" -type "float2" 0.083999999 0.061319999 ;
createNode fractal -n "TradeFoundryForgeScaleInclusion";
	rename -uid "602BD095-E04B-6E8B-F9E1-6685675850B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryForgeScaleInclusionChart";
	rename -uid "4127D705-8D42-6B82-CBB9-8691EA462906";
	setAttr ".re" -type "float2" 20 13 ;
createNode ramp -n "TradeFoundryForgeScaleInclusionGauge";
	rename -uid "13151691-2A46-6E9D-6DF1-D9BE08BADB7D";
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
createNode fractal -n "TradeFoundryForgeScaleGrain";
	rename -uid "371DF618-9D49-F030-45B0-8FAB0658B94E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryForgeScaleGrainChart";
	rename -uid "7B84A93A-CE40-09F9-9647-A8BCB38CCC53";
	setAttr ".re" -type "float2" 86 57 ;
createNode ramp -n "TradeFoundryForgeScaleGrainGauge";
	rename -uid "2FB72934-6F40-077D-D9FD-63982BF1D7B4";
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
createNode fractal -n "TradeFoundryForgeScaleEdge";
	rename -uid "CADB59DA-0D45-9ECC-CBD9-5BBDC97FB363";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryForgeScaleEdgeChart";
	rename -uid "ABA5DCC9-264B-2D4C-F0A9-41AE54BE2949";
	setAttr ".re" -type "float2" 182 182 ;
createNode ramp -n "TradeFoundryForgeScaleEdgeGauge";
	rename -uid "95082C6C-274B-8FCE-D40D-85868E5A9E6F";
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
createNode ramp -n "TradeFoundryForgeScalePlatelet";
	rename -uid "C1D0B28B-8447-E2C7-9358-33B9C796C2B7";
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
createNode blendColors -n "TradeFoundryForgeScaleFlakes";
	rename -uid "37C40613-C341-80B8-27C3-85AD50036297";
createNode plusMinusAverage -n "TradeFoundryForgeScaleSpecimen";
	rename -uid "21FE5ECF-0B43-67EE-A9E9-D9842B0383C0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryForgeScaleSpecimen0";
	rename -uid "D970AD12-BA46-4748-7FC6-1DBB21757C83";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeFoundryForgeScaleSpecimen1";
	rename -uid "B90DFD93-C748-EC81-6009-10BDC89A2A3B";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeFoundryForgeScaleSpecimen2";
	rename -uid "180F6439-B245-28AD-CB52-5B89440BF38B";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeFoundryForgeScaleContact";
	rename -uid "E7ECF33F-DE4A-4500-7693-C6B9AB8C95A7";
createNode plusMinusAverage -n "TradeFoundryForgeScaleBearing";
	rename -uid "112514DC-E34E-E8C8-A109-46B3AC9C6D1E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryForgeScaleBearing0";
	rename -uid "D2E741A0-1D48-0365-06BD-8B8D1239DB94";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryForgeScaleBearing1";
	rename -uid "513E31C6-7942-BEF0-8BA1-34B0175F60BC";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryForgeScaleBearing2";
	rename -uid "9170D418-FB4F-D529-D6D1-6CAD27127609";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryForgeScaleBearing3";
	rename -uid "37DF9E76-0746-568D-38E4-76A0D68F0555";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryForgeScaleProfile";
	rename -uid "C1338090-9841-1FD6-8ED9-75AF04834DF3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryForgeScaleProfile0";
	rename -uid "2BA4F523-5F40-DE14-F2C1-7D9E4E110798";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryForgeScaleProfile1";
	rename -uid "52F50162-AD40-F6FD-D920-3B8E24C7176D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryForgeScaleProfile2";
	rename -uid "FBBD7316-794E-5678-581A-B2AEE7B11660";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryForgeScaleBodyColour";
	rename -uid "DD627E27-5845-EBCF-050F-1D853A63E8E0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryForgeScaleBodyColour0";
	rename -uid "6689056E-8347-F427-ACB7-BE894AA6AF0A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryForgeScaleBodyColour1";
	rename -uid "7E4390D2-594D-A59E-43E3-32B5E8999E31";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryForgeScaleBodyColour2";
	rename -uid "5B1BAA00-F948-912A-D1A5-7EAB18AC2EC4";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryForgeScaleBodyColour3";
	rename -uid "E73BB73D-7E44-EDFD-3CC4-1584720C89E2";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryForgeScalePigment";
	rename -uid "FD7ACEBE-1041-88DA-C359-2891E47D5D29";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0051815165 0.0056053917 0.010329823 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.040915199 0.040915199 0.061246052 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.18782078 0.095307469 0.05780543 ;
createNode ramp -n "TradeFoundryForgeScaleScatter";
	rename -uid "A2C1F50B-6C4D-7756-3B62-FFADAADF592B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.71799999 0.71799999 0.71799999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.66904002 0.66904002 0.66904002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.38751999 0.38751999 0.38751999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.31 0.31 0.31 ;
createNode aiStandardSurface -n "TradeFoundryForgeScale";
	rename -uid "A15503DE-8E4A-0609-EADB-F097CAE0C49D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.5 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.13 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.7400000095367432;
	setAttr ".specular_anisotropy" 0.2199999988079071;
	setAttr ".metalness" 0.37999999523162842;
	setAttr ".transmission_depth" 0.13;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.25551998615264893;
	setAttr ".maker" -type "string" "{\"coat\": 0.17, \"composition\": \"Layered iron oxides\", \"family\": \"Foundries and engineering\", \"finish\": \"Vitreous faces and dull torn rims\", \"heightCm\": 7.1, \"key\": \"FoundryForgeScale\", \"metalness\": 0.38, \"method\": \"flake\", \"name\": \"Forge scale\", \"palette\": [\"10111a\", \"393946\", \"785744\"], \"reliefCm\": 0.076, \"roughMax\": 0.718, \"roughMin\": 0.31, \"source\": \"Forge scale\", \"specularAnisotropy\": 0.22, \"specularIOR\": 1.74, \"structure\": \"Curling thin oxide sheets\", \"subsurface\": 0.0, \"thicknessCm\": 0.13, \"tools\": [\"vein3x7\", \"fold9@32~.084\", \"scale20x13\", \"crazing86x57\", \"fleck182\"], \"transmission\": 0.0, \"widthCm\": 6.5}";
createNode bump2d -n "TradeFoundryForgeScaleStrike";
	rename -uid "2C62CB0A-7246-EB09-87FA-BDAB1082043A";
	setAttr ".bd" 0.075999997556209564;
createNode shadingEngine -n "TradeFoundryForgeScaleSG";
	rename -uid "C6E2EE3D-8C4D-310E-2E29-10AF0C50ACE0";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "5E063112-EB4C-0621-A0A9-8AA63AAB50DF";
createNode polyCube -n "polyCube23";
	rename -uid "6A0D7D4D-F94C-FB5B-46EE-D990D4A362EA";
	setAttr ".w" 6.5;
	setAttr ".h" 0.13;
	setAttr ".d" 7.1;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryForgeScaleReading";
	rename -uid "A362F332-334D-B986-F0C4-67AE2621A4FD";
	setAttr ".i1" -type "float3" 0.74360925 0.38251254 1 ;
createNode ramp -n "TradeFoundryIronFilingsBody";
	rename -uid "94CAA919-A449-C45D-C34C-78BFD31C5F09";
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
createNode place2dTexture -n "TradeFoundryIronFilingsBodyLayout";
	rename -uid "7F6396AE-794D-E032-5C52-2C806FCC16D0";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".r" -28;
	setAttr ".n" -type "float2" 0.090000004 0.065700002 ;
createNode ramp -n "TradeFoundryIronFilingsProcess";
	rename -uid "9F9D87C9-6740-396B-F3D6-2998DDD711C2";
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
createNode place2dTexture -n "TradeFoundryIronFilingsProcessLayout";
	rename -uid "A3885ED9-5C4B-E971-06D8-29A487BA0CD0";
	setAttr ".re" -type "float2" 6 13 ;
	setAttr ".n" -type "float2" 0.057999998 0.042339999 ;
createNode fractal -n "TradeFoundryIronFilingsInclusion";
	rename -uid "8CFACB7A-A641-BBF6-FF0C-28B6DCE28BB3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryIronFilingsInclusionChart";
	rename -uid "FB49554F-9D40-F6FD-5D26-43B1EC2E21C0";
	setAttr ".re" -type "float2" 18 7 ;
	setAttr ".r" 37;
createNode ramp -n "TradeFoundryIronFilingsInclusionGauge";
	rename -uid "58D10673-2444-3762-CB6B-21B31C940A39";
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
createNode ramp -n "TradeFoundryIronFilingsGrain";
	rename -uid "AF5BA832-F54D-5F67-2C8C-FD951BCA469D";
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
createNode place2dTexture -n "TradeFoundryIronFilingsGrainLayout";
	rename -uid "2C726C14-3846-93BC-28CE-19A099D23F21";
	setAttr ".re" -type "float2" 88 1 ;
	setAttr ".r" -29.000000000000004;
createNode ramp -n "TradeFoundryIronFilingsEdge";
	rename -uid "39B1366B-FA44-669F-F993-D9B6107A1770";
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
createNode place2dTexture -n "TradeFoundryIronFilingsEdgeLayout";
	rename -uid "E1E6BFA2-CC4C-0D96-46DC-A0B257AD12DB";
	setAttr ".re" -type "float2" 197 1 ;
	setAttr ".r" 39;
createNode ramp -n "TradeFoundryIronFilingsPlatelet";
	rename -uid "BD67AD08-0A44-152C-E992-139D0483C5A2";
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
createNode blendColors -n "TradeFoundryIronFilingsFlakes";
	rename -uid "25B47B48-D44A-9A96-E2AE-FF925DCAA1E5";
createNode plusMinusAverage -n "TradeFoundryIronFilingsSpecimen";
	rename -uid "338AAA8C-F348-1BFC-79A0-319275E23431";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryIronFilingsSpecimen0";
	rename -uid "62FD38A2-6640-3D55-3BAE-7583E5C07517";
	setAttr ".i2" 0.55;
createNode multDL -n "TradeFoundryIronFilingsSpecimen1";
	rename -uid "2C3C517E-6D43-D79B-CCC9-E7AD6C032943";
	setAttr ".i2" 0.2;
createNode multDL -n "TradeFoundryIronFilingsSpecimen2";
	rename -uid "624BB496-F041-82B6-28A5-FDA9B616C6E2";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeFoundryIronFilingsContact";
	rename -uid "6C791A10-464A-FE32-3451-7AB69EF63083";
createNode plusMinusAverage -n "TradeFoundryIronFilingsBearing";
	rename -uid "CF507CE1-9740-B920-ECDC-F39ACC26D3CF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryIronFilingsBearing0";
	rename -uid "703DC685-6742-2A9F-DEBE-B485A924CC19";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryIronFilingsBearing1";
	rename -uid "EF6CA856-8A45-90A6-6181-49936E9D9C39";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryIronFilingsBearing2";
	rename -uid "58169F45-2E47-5065-0A94-E9A89F5A96CB";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryIronFilingsBearing3";
	rename -uid "141FE217-3541-D69B-8183-98B8CDF613A9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryIronFilingsProfile";
	rename -uid "B60A626D-B646-FF1B-D1E2-8C8B9F54CD20";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryIronFilingsProfile0";
	rename -uid "64D06050-184D-B204-67FB-B5BF3C6C11BC";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryIronFilingsProfile1";
	rename -uid "7E45448F-DC4A-763C-9366-05A9F834FA5F";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryIronFilingsProfile2";
	rename -uid "08CC3392-7B4D-B3E1-4C99-AF9714AAD966";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryIronFilingsBodyColour";
	rename -uid "F8ECF62A-FB4A-EC96-6BF0-5383ABF40133";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryIronFilingsBodyColour0";
	rename -uid "15A73F1F-E841-F560-4BA8-18AE981A8FF9";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryIronFilingsBodyColour1";
	rename -uid "8DB5C4C4-854D-9B20-8587-C2BB79FE59E9";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryIronFilingsBodyColour2";
	rename -uid "27585586-8B4F-849E-3BBB-9A81D19C911C";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryIronFilingsBodyColour3";
	rename -uid "E386E4F6-E047-346A-800B-84884B46D9F2";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryIronFilingsPigment";
	rename -uid "DFC53BD6-BF41-1479-57B5-D680FFBC9124";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.019382361 0.015996294 0.016807375 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.14702727 0.13286832 0.12477182 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.53327638 0.55834037 0.57758045 ;
createNode ramp -n "TradeFoundryIronFilingsScatter";
	rename -uid "8A9F9E82-8E42-3DAD-B56B-1BBC23F64BCB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.54439998 0.54439998 0.54439998 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.28220001 0.28220001 0.28220001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
createNode aiStandardSurface -n "TradeFoundryIronFilings";
	rename -uid "7E977BAB-8C46-4EAA-6423-EC96E7743E7B";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.1 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.32 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.43000000715255737;
	setAttr ".metalness" 0.8399999737739563;
	setAttr ".transmission_depth" 0.32;
	setAttr ".coat_roughness" 0.18760000169277191;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Tool-cut ferrous chips\", \"family\": \"Foundries and engineering\", \"finish\": \"Bright cut faces and dark undercuts\", \"heightCm\": 3.6, \"key\": \"FoundryIronFilings\", \"metalness\": 0.84, \"method\": \"flake\", \"name\": \"Iron filings\", \"palette\": [\"262223\", \"6b6663\", \"c1c5c8\"], \"reliefCm\": 0.124, \"roughMax\": 0.59, \"roughMin\": 0.21, \"source\": \"Iron filings\", \"specularAnisotropy\": 0.43, \"specularIOR\": 1.51, \"structure\": \"Intersecting curved chip arcs\", \"subsurface\": 0.0, \"thicknessCm\": 0.32, \"tools\": [\"comb13@-28~.09\", \"eye6x13~.058\", \"slag18x7@37\", \"hatch88@-29\", \"file197@39\"], \"transmission\": 0.0, \"widthCm\": 3.1}";
createNode bump2d -n "TradeFoundryIronFilingsStrike";
	rename -uid "5F2D032C-954C-74D7-36C8-7BB50BF90B7C";
	setAttr ".bd" 0.12399999797344208;
createNode shadingEngine -n "TradeFoundryIronFilingsSG";
	rename -uid "9F81A493-DB4A-88B0-F71E-8E9A85378826";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "7A9B1CFD-6749-1B55-BB2B-1EBC3B14E8FC";
createNode polyCube -n "polyCube24";
	rename -uid "F8612503-794F-C8B4-C846-61AC4CDC6E1C";
	setAttr ".w" 3.1;
	setAttr ".h" 0.32;
	setAttr ".d" 3.6;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryIronFilingsReading";
	rename -uid "9A008660-D042-7087-DD38-8CBA35A5F431";
	setAttr ".i1" -type "float3" 0.34369335 0.47801989 1 ;
createNode fractal -n "TradeFoundryVerdigrisBody";
	rename -uid "5F5DAF90-4844-AE20-4269-C3A8F234EEFF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryVerdigrisBodyChart";
	rename -uid "2FA61FBD-CF40-ACDF-5746-3195D6E74204";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradeFoundryVerdigrisBodyGauge";
	rename -uid "A10133CF-294D-78A7-DCFC-E5AD8A751F89";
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
createNode fractal -n "TradeFoundryVerdigrisProcess";
	rename -uid "084F1079-4145-0764-4904-B1902038B18B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryVerdigrisProcessChart";
	rename -uid "8879DFA4-2649-7065-E763-248381D28D8B";
	setAttr ".re" -type "float2" 11 7 ;
createNode ramp -n "TradeFoundryVerdigrisProcessGauge";
	rename -uid "1A67C349-5745-2E41-28DC-1CB6E05B1261";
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
createNode fractal -n "TradeFoundryVerdigrisInclusion";
	rename -uid "EC43969B-D14D-0D5C-6681-8B82AE4D6E47";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryVerdigrisInclusionChart";
	rename -uid "C19FD709-044C-6861-6917-D98E3D26D829";
	setAttr ".re" -type "float2" 23 35 ;
createNode ramp -n "TradeFoundryVerdigrisInclusionGauge";
	rename -uid "E09F859E-8647-EF3B-0B10-F6B488A7AC97";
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
createNode fractal -n "TradeFoundryVerdigrisGrain";
	rename -uid "1731CC8A-E349-9FC5-FA9C-C98759211393";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryVerdigrisGrainChart";
	rename -uid "45FCF198-5A4F-B0A9-CA24-50AA1375005A";
	setAttr ".re" -type "float2" 127 127 ;
createNode ramp -n "TradeFoundryVerdigrisGrainGauge";
	rename -uid "9BD4D2FB-D942-CB0A-AA1A-B7A782727D22";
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
createNode fractal -n "TradeFoundryVerdigrisEdge";
	rename -uid "893D96E2-5445-8022-AEDC-2B887E59E8E9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryVerdigrisEdgeChart";
	rename -uid "C8FBA4BD-0F4A-9228-1EA4-77AC66D02F5F";
	setAttr ".re" -type "float2" 211 211 ;
createNode ramp -n "TradeFoundryVerdigrisEdgeGauge";
	rename -uid "BF3353D0-C142-DA76-F44A-669B9BFDEC0D";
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
createNode blendColors -n "TradeFoundryVerdigrisGrains";
	rename -uid "A413283D-2140-45F4-830B-02BE61BD6422";
createNode plusMinusAverage -n "TradeFoundryVerdigrisCompaction";
	rename -uid "79CEFE1A-AB45-3DAA-1370-EBAC5ADE7B1E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryVerdigrisCompaction0";
	rename -uid "A2B9EC07-8145-9ECB-6257-C19314489013";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryVerdigrisCompaction1";
	rename -uid "74FF0DA7-EC4B-B44D-F6D6-8BB075AB3209";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryVerdigrisCompaction2";
	rename -uid "51BEF0DF-3842-6D7B-A905-69B0B7A7E9CF";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradeFoundryVerdigrisBinder";
	rename -uid "DEBCD554-C84D-3D1C-D4B3-B2A2DF224CC6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryVerdigrisBinder0";
	rename -uid "5790101A-DE4F-10BF-01C8-FFAF57A2E642";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryVerdigrisBinder1";
	rename -uid "DB879598-D34B-9DE7-2C27-8B9EE30639A6";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryVerdigrisBinder2";
	rename -uid "FBA7CCD0-7545-79D5-4695-B49F5A960AE8";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradeFoundryVerdigrisContact";
	rename -uid "220C6784-AD40-965D-022F-9D92BCA5D868";
createNode plusMinusAverage -n "TradeFoundryVerdigrisBearing";
	rename -uid "74708788-6143-1BFA-42FE-44B1B9148193";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryVerdigrisBearing0";
	rename -uid "7343CD8F-BE4F-BEBE-F2A0-A9A730BF4B72";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryVerdigrisBearing1";
	rename -uid "2AEB25D4-B54E-65BB-FB41-93A5AE758CEF";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryVerdigrisBearing2";
	rename -uid "2D7F3D6E-DD42-79A6-33CB-E2BD1D054829";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryVerdigrisBearing3";
	rename -uid "84DF418B-184D-817E-3324-0AAC713EEF53";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryVerdigrisProfile";
	rename -uid "7088A074-7245-F94D-A14E-CCAA141A88FA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryVerdigrisProfile0";
	rename -uid "A1E37B52-F744-1C68-77A0-40BB8BA991FA";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryVerdigrisProfile1";
	rename -uid "86F76C3F-E34B-3850-6351-F0ACFDCAC857";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryVerdigrisProfile2";
	rename -uid "61625759-8346-6320-1A73-1692D6649B78";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryVerdigrisBodyColour";
	rename -uid "53AC8FAF-114A-5186-8EE2-0682D5E26AC6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryVerdigrisBodyColour0";
	rename -uid "F20F38F6-404F-B077-5715-9087E3818A69";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryVerdigrisBodyColour1";
	rename -uid "6BFDCF6E-024B-ECD1-8843-84867A575F22";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryVerdigrisBodyColour2";
	rename -uid "2C055446-8343-AD8A-1093-6BBD1DABA88C";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryVerdigrisBodyColour3";
	rename -uid "A122362E-A24A-7FDF-78D2-9895449BA766";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryVerdigrisPigment";
	rename -uid "C8DA56F8-9448-5700-00DF-E6A0996F7639";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0085681258 0.05780543 0.049706567 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.048171826 0.23074006 0.16513219 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.2704978 0.46778381 0.3277781 ;
createNode ramp -n "TradeFoundryVerdigrisScatter";
	rename -uid "57C68367-A547-0814-3235-958BA0E04119";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.84299999 0.84299999 0.84299999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.80423999 0.80423999 0.80423999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.58137 0.58137 0.58137 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode aiStandardSurface -n "TradeFoundryVerdigris";
	rename -uid "6C295FEE-8740-6311-FF1C-23BD60F77EC3";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.4 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.48 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.039999999105930328;
	setAttr ".metalness" 0.054999999701976776;
	setAttr ".transmission_depth" 0.48;
	setAttr ".coat_roughness" 0.37801998853683472;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Copper corrosion product reference\", \"family\": \"Foundries and engineering\", \"finish\": \"Chalky pustules above darker islands\", \"heightCm\": 9.0, \"key\": \"FoundryVerdigris\", \"metalness\": 0.055, \"method\": \"powder\", \"name\": \"Verdigris\", \"palette\": [\"17443f\", \"3e8471\", \"8eb69b\"], \"reliefCm\": 0.052, \"roughMax\": 0.843, \"roughMin\": 0.52, \"source\": \"Verdigris\", \"specularAnisotropy\": 0.04, \"specularIOR\": 1.52, \"structure\": \"Recessed blue green accretions on copper\", \"subsurface\": 0.0, \"thicknessCm\": 0.48, \"tools\": [\"vein3x4\", \"fleck11x7\", \"rind23x35\", \"pore127\", \"scale211\"], \"transmission\": 0.0, \"widthCm\": 7.4}";
createNode bump2d -n "TradeFoundryVerdigrisStrike";
	rename -uid "A9F8FD25-1C47-6A87-557B-6FA5013DA60B";
	setAttr ".bd" 0.052000001072883606;
createNode shadingEngine -n "TradeFoundryVerdigrisSG";
	rename -uid "2D07134A-E24A-1DBC-E39E-6696AE4A29C5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "7741F4A5-9E4F-6864-3E9B-FFAEC1867F4F";
createNode polyCube -n "polyCube25";
	rename -uid "353C0ABF-0846-AA77-703D-FE92A868A60D";
	setAttr ".w" 7.4;
	setAttr ".h" 0.48;
	setAttr ".d" 9;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryVerdigrisReading";
	rename -uid "98F25E58-874D-789A-BE9C-64857F9028EE";
	setAttr ".i1" -type "float3" 0.55874288 0.65207016 1 ;
createNode fractal -n "TradeFoundryCopperOxideBody";
	rename -uid "AF330FE4-A346-1219-3BCF-DCB6B1D1DB15";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCopperOxideBodyChart";
	rename -uid "C61DEB8B-6C45-B955-D719-1A88281757DF";
	setAttr ".re" -type "float2" 6 3 ;
createNode ramp -n "TradeFoundryCopperOxideBodyGauge";
	rename -uid "BB8943D8-4649-5740-0164-ECA63F68F4B3";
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
createNode fractal -n "TradeFoundryCopperOxideProcess";
	rename -uid "E1B75EFD-2F47-D3F6-EAD3-BFBEA302190C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCopperOxideProcessChart";
	rename -uid "0580FEEE-1140-E05B-3C96-BFB971F83E31";
	setAttr ".re" -type "float2" 19 4 ;
createNode ramp -n "TradeFoundryCopperOxideProcessGauge";
	rename -uid "6238ECE5-EF42-740E-FCD8-1DB9FB202654";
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
createNode fractal -n "TradeFoundryCopperOxideInclusion";
	rename -uid "64C1A976-2541-8755-A40A-BCB6D6D40035";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCopperOxideInclusionChart";
	rename -uid "1E8B06CC-A346-3802-F379-7C98131D6E54";
	setAttr ".re" -type "float2" 14 29 ;
createNode ramp -n "TradeFoundryCopperOxideInclusionGauge";
	rename -uid "F0EF81E4-754E-C77B-733C-1CBF87A8ED6A";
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
createNode fractal -n "TradeFoundryCopperOxideGrain";
	rename -uid "B9F414B2-BC43-B1BC-CBAE-5E8134E50320";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryCopperOxideGrainChart";
	rename -uid "181BF564-EF4C-E572-037B-DAAC3167147F";
	setAttr ".re" -type "float2" 93 65 ;
createNode ramp -n "TradeFoundryCopperOxideGrainGauge";
	rename -uid "AE2B9588-D84D-0BD6-4A1F-50B3BB32BA74";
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
createNode fractal -n "TradeFoundryCopperOxideEdge";
	rename -uid "434371B7-D643-AD09-920F-238701774646";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryCopperOxideEdgeChart";
	rename -uid "B830D2E7-3C47-AA0B-B36A-098D2161A76E";
	setAttr ".re" -type "float2" 234 234 ;
createNode ramp -n "TradeFoundryCopperOxideEdgeGauge";
	rename -uid "76F6F091-B549-3C4A-D94E-599EBE8A7B05";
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
createNode ramp -n "TradeFoundryCopperOxideFrit";
	rename -uid "1D555826-AC42-060B-A6A6-B39A00C06730";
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
createNode plusMinusAverage -n "TradeFoundryCopperOxidePool";
	rename -uid "EE9163DD-9F4C-8E10-2BF5-B6906E8ADF90";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCopperOxidePool0";
	rename -uid "2F4418A7-3148-E9E5-F463-7499B259E938";
	setAttr ".i2" 0.25;
createNode multDL -n "TradeFoundryCopperOxidePool1";
	rename -uid "214AA998-E94A-2BEC-75FC-2F8B59150D8B";
	setAttr ".i2" 0.51;
createNode multDL -n "TradeFoundryCopperOxidePool2";
	rename -uid "F09A625B-BB45-85F3-A824-A09BAB8B9FFA";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradeFoundryCopperOxideVitrify";
	rename -uid "849A1640-E742-B14B-F031-61BFD65832AA";
createNode blendColors -n "TradeFoundryCopperOxideContact";
	rename -uid "CC589F8D-A243-8864-816A-D181C6A2D05C";
createNode plusMinusAverage -n "TradeFoundryCopperOxideBearing";
	rename -uid "25196430-544C-420A-644E-53B94F726EB3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCopperOxideBearing0";
	rename -uid "C6FBE4F6-2542-1227-4F99-EAA914DD7BD8";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryCopperOxideBearing1";
	rename -uid "854B3224-E447-4AB4-665D-639365535681";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryCopperOxideBearing2";
	rename -uid "89194582-274B-3DFD-2479-A2872C0B5226";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryCopperOxideBearing3";
	rename -uid "161EAC80-6843-CA03-37CD-E097D87BB844";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryCopperOxideProfile";
	rename -uid "A294706C-1F44-1BAD-D709-74BB4431A68A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryCopperOxideProfile0";
	rename -uid "47496D7C-F640-2CFF-584E-57A8C5F7BA62";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryCopperOxideProfile1";
	rename -uid "91404609-E445-2950-F06E-A187CB1DF79C";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryCopperOxideProfile2";
	rename -uid "1D111F36-1C4E-3BFB-4E6E-ED8C961C75A6";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryCopperOxideBodyColour";
	rename -uid "0F0BB334-B54E-E21D-6570-6FB4D9DD4011";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryCopperOxideBodyColour0";
	rename -uid "01CCFF54-764E-7F1A-2B75-A9A2DC2FCDA8";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryCopperOxideBodyColour1";
	rename -uid "D248034D-D44E-7421-E7F6-39AC228CD82C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryCopperOxideBodyColour2";
	rename -uid "7A4C37A1-4C44-C2FD-8AED-BC9D4D14AA95";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryCopperOxideBodyColour3";
	rename -uid "F6E83FC5-AE44-47E3-E135-78A1179B5CF2";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryCopperOxidePigment";
	rename -uid "37CF7A90-2343-E794-4543-C3B756449B4E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.024157632 0.0074990322 0.0091340588 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.13843161 0.033104766 0.019382361 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.33245152 0.074213572 0.02842604 ;
createNode ramp -n "TradeFoundryCopperOxideScatter";
	rename -uid "CC886055-DE40-92D1-0E83-0F9EAE80F79D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.68099999 0.68099999 0.68099999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.63888001 0.63888001 0.63888001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.39669001 0.39669001 0.39669001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode aiStandardSurface -n "TradeFoundryCopperOxide";
	rename -uid "E96B4084-0042-70CB-6573-ED8D4FC2DD3E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.21 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.7300000190734863;
	setAttr ".specular_anisotropy" 0.25999999046325684;
	setAttr ".metalness" 0.27000001072883606;
	setAttr ".transmission_depth" 0.21;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.26034000515937805;
	setAttr ".maker" -type "string" "{\"coat\": 0.04, \"composition\": \"Cuprous and cupric surface reference\", \"family\": \"Foundries and engineering\", \"finish\": \"Darkening red brown crust\", \"heightCm\": 8.0, \"key\": \"FoundryCopperOxide\", \"metalness\": 0.27, \"method\": \"fire\", \"name\": \"Copper oxide\", \"palette\": [\"2b1518\", \"683326\", \"9c4d2f\"], \"reliefCm\": 0.023, \"roughMax\": 0.681, \"roughMin\": 0.33, \"source\": \"Copper oxide\", \"specularAnisotropy\": 0.26, \"specularIOR\": 1.73, \"structure\": \"Compact oxide following rolled copper\", \"subsurface\": 0.0, \"thicknessCm\": 0.21, \"tools\": [\"swell6x3\", \"cord19x4\", \"scale14x29\", \"vein93x65\", \"pore234\"], \"transmission\": 0.0, \"widthCm\": 8.0}";
createNode bump2d -n "TradeFoundryCopperOxideStrike";
	rename -uid "7F483CD6-0F47-088D-39B3-A7AF890DA3D9";
	setAttr ".bd" 0.023000000044703484;
createNode shadingEngine -n "TradeFoundryCopperOxideSG";
	rename -uid "24996BE9-5C45-5E70-ED2A-7D9E39159BE1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo26";
	rename -uid "9D3C1C5D-AE4C-BACC-A519-5AA02F1839D5";
createNode polyCube -n "polyCube26";
	rename -uid "7AE398E9-F24F-0CF6-D470-EC8C7C16B99C";
	setAttr ".w" 8;
	setAttr ".h" 0.21;
	setAttr ".d" 8;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryCopperOxideReading";
	rename -uid "1CE9AA8E-D54C-12FC-D059-60AE1ED4A766";
	setAttr ".i1" -type "float3" 0.61159837 0.4508543 1 ;
createNode fractal -n "TradeFoundryZincBloomBody";
	rename -uid "C2188F7C-3D4C-9E1C-E3ED-71B4AAE83FD4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryZincBloomBodyChart";
	rename -uid "7E50A5B3-5745-1D77-C982-63BD850D4FE6";
	setAttr ".re" -type "float2" 6 4 ;
createNode ramp -n "TradeFoundryZincBloomBodyGauge";
	rename -uid "74CACF0A-604C-95E9-AFA7-9A9893FE392E";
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
createNode fractal -n "TradeFoundryZincBloomProcess";
	rename -uid "018D7F32-274E-8ED3-04EC-F39DA703A046";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryZincBloomProcessChart";
	rename -uid "A5DB2964-F545-B22B-0638-AF9AE154E491";
	setAttr ".re" -type "float2" 15 11 ;
createNode ramp -n "TradeFoundryZincBloomProcessGauge";
	rename -uid "0461E089-CC40-034C-A3A7-29A03CB918FA";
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
createNode fractal -n "TradeFoundryZincBloomInclusion";
	rename -uid "8A5528BF-A340-FDCC-11ED-44B5DFE23C91";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryZincBloomInclusionChart";
	rename -uid "07237B8B-0041-B7DA-6085-F0A8C45A89B8";
	setAttr ".re" -type "float2" 21 28 ;
createNode ramp -n "TradeFoundryZincBloomInclusionGauge";
	rename -uid "AC2476A8-6745-A2B3-824B-DDBEACD53F1B";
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
createNode fractal -n "TradeFoundryZincBloomGrain";
	rename -uid "A5531628-B448-264F-5AD6-27AFE43C3D1A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryZincBloomGrainChart";
	rename -uid "3AA2430B-1E45-E8C3-3B57-5FB7BC45E679";
	setAttr ".re" -type "float2" 98 98 ;
createNode ramp -n "TradeFoundryZincBloomGrainGauge";
	rename -uid "4585C341-334F-625B-C34E-FA811895A7C8";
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
createNode fractal -n "TradeFoundryZincBloomEdge";
	rename -uid "AE4F9D3C-4447-0082-2C49-40BA0ED7738C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryZincBloomEdgeChart";
	rename -uid "D0EB4186-A849-C10E-6E16-C583CB784B43";
	setAttr ".re" -type "float2" 245 245 ;
createNode ramp -n "TradeFoundryZincBloomEdgeGauge";
	rename -uid "867007C2-0F47-EE4D-09DF-B0B9F8E4534D";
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
createNode blendColors -n "TradeFoundryZincBloomGrains";
	rename -uid "29DBFE99-C844-4412-CE5D-49BF986BCA2E";
createNode plusMinusAverage -n "TradeFoundryZincBloomCompaction";
	rename -uid "FAD81286-544D-C154-DDE0-5A840CC49CD8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryZincBloomCompaction0";
	rename -uid "58C7A963-5D4A-2640-A98A-32A9F003EB0A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryZincBloomCompaction1";
	rename -uid "03F3DE00-574B-0209-DAD4-669556B1755E";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryZincBloomCompaction2";
	rename -uid "1175BBB8-DF44-A478-8BB3-8EA5C89263CF";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradeFoundryZincBloomBinder";
	rename -uid "3385C42E-4B42-0B3C-9FF5-558836FF87C2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryZincBloomBinder0";
	rename -uid "FD8AB6BF-1E44-5231-905D-34AB52CCE477";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryZincBloomBinder1";
	rename -uid "53FCB0CE-394B-8369-0114-318125671C53";
	setAttr ".i2" 0.38;
createNode multDL -n "TradeFoundryZincBloomBinder2";
	rename -uid "0F86A2BD-1042-59EA-3D57-59BC9DFCB93D";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradeFoundryZincBloomContact";
	rename -uid "21019677-D849-3CFB-9CA9-7DA0E9BB49A5";
createNode plusMinusAverage -n "TradeFoundryZincBloomBearing";
	rename -uid "1D8A38C9-E54E-06CC-E2B7-09B63DE4FA54";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryZincBloomBearing0";
	rename -uid "23A665C6-5740-0452-595A-0C9C152EE6FE";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryZincBloomBearing1";
	rename -uid "9BEC47CC-F74F-4917-B11A-3C9F9B4B643C";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryZincBloomBearing2";
	rename -uid "E31DAD3D-9A4B-F344-8712-84AB4AE1ECC9";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryZincBloomBearing3";
	rename -uid "E08EA3AF-2544-DD51-9FCE-DE9C538F488E";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryZincBloomProfile";
	rename -uid "1AB9E114-4A42-D84C-15F9-9F959D629E8F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryZincBloomProfile0";
	rename -uid "5383C1B7-4E43-6719-D35C-7D9F591D3F62";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryZincBloomProfile1";
	rename -uid "140BEC89-ED44-6407-66C8-C090B4C2A3D5";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryZincBloomProfile2";
	rename -uid "64335C29-C344-D712-E02B-DEA56D75C29E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryZincBloomBodyColour";
	rename -uid "9203F971-4B40-AEDD-D22B-D8BEF9489B51";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryZincBloomBodyColour0";
	rename -uid "67C2B5A0-ED43-8EB0-A5C0-27A9EF1DE2C9";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryZincBloomBodyColour1";
	rename -uid "D5CEF211-0949-12CF-DC07-E0B03FA2FF08";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryZincBloomBodyColour2";
	rename -uid "990976FA-694C-DEF5-94EA-A58D0CCBEAB8";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryZincBloomBodyColour3";
	rename -uid "4AC7E24B-C841-574E-3BEF-B980BE91A11D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryZincBloomPigment";
	rename -uid "18990EF9-5B49-5C27-D932-7CB5871699DF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.15896083 0.19120169 0.19461784 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.41254261 0.45641103 0.42869049 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.67244315 0.66538727 0.56471151 ;
createNode ramp -n "TradeFoundryZincBloomScatter";
	rename -uid "1A19CF62-CE46-BC1A-BD5D-A0987B3C8559";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.82520002 0.82520002 0.82520002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.62510002 0.62510002 0.62510002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
createNode aiStandardSurface -n "TradeFoundryZincBloom";
	rename -uid "C452F55F-2046-6997-6158-82BAA33C5967";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.095 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4800000190734863;
	setAttr ".specular_anisotropy" 0.05000000074505806;
	setAttr ".metalness" 0.10000000149011612;
	setAttr ".transmission_depth" 0.095;
	setAttr ".coat_roughness" 0.40540000796318054;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Zinc weathering deposit reference\", \"family\": \"Foundries and engineering\", \"finish\": \"Pale matt powder\", \"heightCm\": 14.0, \"key\": \"FoundryZincBloom\", \"metalness\": 0.1, \"method\": \"powder\", \"name\": \"Zinc bloom\", \"palette\": [\"6f797a\", \"acb4af\", \"d6d5c6\"], \"reliefCm\": 0.026, \"roughMax\": 0.86, \"roughMin\": 0.57, \"source\": \"Zinc bloom\", \"specularAnisotropy\": 0.05, \"specularIOR\": 1.48, \"structure\": \"Crystalline haze over earlier spangles\", \"subsurface\": 0.0, \"thicknessCm\": 0.095, \"tools\": [\"fleck6x4\", \"rind15x11\", \"scale21x28\", \"frost98\", \"pore245\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradeFoundryZincBloomStrike";
	rename -uid "C7FFE2A5-B14E-4126-A034-E1BD1044D6E4";
	setAttr ".bd" 0.026000000536441803;
createNode shadingEngine -n "TradeFoundryZincBloomSG";
	rename -uid "25926EFC-2747-9471-4683-0F94FAAB3682";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo27";
	rename -uid "5EE42B3F-7C4E-F929-C8F2-1494D829DBF9";
createNode polyCube -n "polyCube27";
	rename -uid "F7C8A657-DC43-36C9-A7CA-4FB04912BDAC";
	setAttr ".w" 12;
	setAttr ".h" 0.095;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryZincBloomReading";
	rename -uid "FC73D4BC-5241-7477-4193-82AF63130083";
	setAttr ".i1" -type "float3" 0.55081302 0.69698966 1 ;
createNode fractal -n "TradeFoundryLeadPatinaBody";
	rename -uid "6CA3CE54-6C4D-97FE-C572-DB8E03239BA1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryLeadPatinaBodyChart";
	rename -uid "68D84931-534B-458E-C6A6-86ADC4FD1835";
	setAttr ".re" -type "float2" 5 2 ;
createNode ramp -n "TradeFoundryLeadPatinaBodyGauge";
	rename -uid "9859B5F6-8442-1308-C8C4-FFA56A5BCEEE";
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
createNode fractal -n "TradeFoundryLeadPatinaProcess";
	rename -uid "7B04C733-044A-32C4-2269-7792C5496D3B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryLeadPatinaProcessChart";
	rename -uid "D6E147FD-3D4D-3079-52D3-9D874B426421";
	setAttr ".re" -type "float2" 12 5 ;
createNode ramp -n "TradeFoundryLeadPatinaProcessGauge";
	rename -uid "B0B380EE-7940-A6F7-EB9A-A190C1CA2E55";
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
createNode ramp -n "TradeFoundryLeadPatinaInclusion";
	rename -uid "8752E4A3-CF41-15A6-9131-02B8CA4F3182";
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
createNode place2dTexture -n "TradeFoundryLeadPatinaInclusionLayout";
	rename -uid "5B20D978-5747-4B3C-4DF2-8F8CADB26BBC";
	setAttr ".re" -type "float2" 23 1 ;
	setAttr ".r" 34;
	setAttr ".n" -type "float2" 0.041000001 0.029929999 ;
createNode fractal -n "TradeFoundryLeadPatinaGrain";
	rename -uid "5EB567F4-E343-D3C8-9396-56910A74D0D3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryLeadPatinaGrainChart";
	rename -uid "359E0DE5-DB46-E8ED-886E-688BD307123C";
	setAttr ".re" -type "float2" 121 79 ;
createNode ramp -n "TradeFoundryLeadPatinaGrainGauge";
	rename -uid "9F17359D-9F47-CBD6-6D87-7F8A2E464353";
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
createNode fractal -n "TradeFoundryLeadPatinaEdge";
	rename -uid "021FF88C-1E47-BB70-DEF6-D6AF030F04D3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryLeadPatinaEdgeChart";
	rename -uid "2A39E006-1D48-E212-B2D0-95BD170DB153";
	setAttr ".re" -type "float2" 242 242 ;
createNode ramp -n "TradeFoundryLeadPatinaEdgeGauge";
	rename -uid "84011F2A-1A4B-7E12-CF48-0081D15ACFC7";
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
createNode ramp -n "TradeFoundryLeadPatinaCover";
	rename -uid "64A57F7E-B34B-D386-054C-7D812F00513B";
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
createNode plusMinusAverage -n "TradeFoundryLeadPatinaRaisedCoat";
	rename -uid "80CAE84A-B84D-E9DE-C1C0-B68ECA617A63";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadPatinaRaisedCoat0";
	rename -uid "EF811F51-4E44-5521-804B-47BA5BF35A0A";
	setAttr ".i2" 0.34;
createNode multDL -n "TradeFoundryLeadPatinaRaisedCoat1";
	rename -uid "C14BD59A-814D-4A9D-CA33-E5A4EEDE049E";
	setAttr ".i2" 0.22;
createNode multDL -n "TradeFoundryLeadPatinaRaisedCoat2";
	rename -uid "F11D54EB-524B-9ABA-7A48-E19E644B6D25";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeFoundryLeadPatinaRaisedCoat3";
	rename -uid "27BCE188-1840-4480-EDE2-FF92B70AA040";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradeFoundryLeadPatinaGround";
	rename -uid "D007B460-2C4B-B5A3-DEDC-7C8F153E4AA6";
createNode blendColors -n "TradeFoundryLeadPatinaContact";
	rename -uid "D680E2F5-0346-A210-CD01-41A4529B573E";
createNode plusMinusAverage -n "TradeFoundryLeadPatinaBearing";
	rename -uid "AC1B6149-3F44-EEE4-2629-1F9DF4F20C55";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadPatinaBearing0";
	rename -uid "C6C9C99C-254D-EF2E-77A2-D8881638012F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryLeadPatinaBearing1";
	rename -uid "DCF06528-094A-0618-7101-6E94E261B627";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryLeadPatinaBearing2";
	rename -uid "FC3703E3-6E4C-E907-BBA3-37A7E5D96154";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryLeadPatinaBearing3";
	rename -uid "470D67F9-DC4F-2EA7-0EFD-B8A077A395AB";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryLeadPatinaProfile";
	rename -uid "5D1520F3-1C40-6F1F-917C-20BFD1A921DD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLeadPatinaProfile0";
	rename -uid "55FD571C-F543-58F5-A9DB-7D9221671E43";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryLeadPatinaProfile1";
	rename -uid "31ADD781-964B-E8AC-68B2-89951DDACB22";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryLeadPatinaProfile2";
	rename -uid "F6A44123-8646-0A6C-E82B-DFAB4C570A6B";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryLeadPatinaBodyColour";
	rename -uid "3221B66F-D84D-99C0-691A-BE88F9BD720E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLeadPatinaBodyColour0";
	rename -uid "81A8578A-BC4E-D609-007C-40B213361272";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryLeadPatinaBodyColour1";
	rename -uid "10CEE4F6-DE49-3D3D-F267-7DB344A986C3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryLeadPatinaBodyColour2";
	rename -uid "3029CCB9-814F-9884-0B4E-59998CB56A4C";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryLeadPatinaBodyColour3";
	rename -uid "D9A1BC59-0844-46B2-A280-22A37A757323";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryLeadPatinaPigment";
	rename -uid "FB780CE9-B149-28C3-F855-5AA7F78621AB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.05780543 0.066625938 0.090841711 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.17464741 0.20155625 0.26225066 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.37626213 0.43415365 0.47932017 ;
createNode ramp -n "TradeFoundryLeadPatinaScatter";
	rename -uid "091BAC0F-5241-6B4A-F009-DDA6E730B905";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.67040002 0.67040002 0.67040002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.4427 0.4427 0.4427 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.38 0.38 0.38 ;
createNode aiStandardSurface -n "TradeFoundryLeadPatina";
	rename -uid "70CEB3DC-684C-10D2-6F02-26900CEF00A9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.204 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5800000429153442;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".metalness" 0.31999999284744263;
	setAttr ".transmission_depth" 0.204;
	setAttr ".coat_roughness" 0.28940001130104065;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Lead carbonate surface reference\", \"family\": \"Foundries and engineering\", \"finish\": \"Dull grey rain skin\", \"heightCm\": 22.0, \"key\": \"FoundryLeadPatina\", \"metalness\": 0.32, \"method\": \"layer\", \"name\": \"Lead patina\", \"palette\": [\"444955\", \"747c8c\", \"a5b0b8\"], \"reliefCm\": 0.012, \"roughMax\": 0.71, \"roughMin\": 0.38, \"source\": \"Lead patina\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.58, \"structure\": \"Mottled stable film on roof sheet\", \"subsurface\": 0.0, \"thicknessCm\": 0.204, \"tools\": [\"swell5x2\", \"rind12x5\", \"fold23@34~.041\", \"crazing121x79\", \"dust242\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradeFoundryLeadPatinaStrike";
	rename -uid "0E5AAEBA-2B4A-6ECF-34FC-669CF0E5CBC5";
	setAttr ".bd" 0.012000000104308128;
createNode shadingEngine -n "TradeFoundryLeadPatinaSG";
	rename -uid "F8193CC0-D249-9ADA-2A6C-48B93314AC7F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo28";
	rename -uid "A9C678C5-424B-9F5E-FA51-C5BD5A51F109";
createNode polyCube -n "polyCube28";
	rename -uid "23AFD3F2-6944-409B-BFD9-DAAF942DFDE7";
	setAttr ".w" 14;
	setAttr ".h" 0.204;
	setAttr ".d" 22;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryLeadPatinaReading";
	rename -uid "37C852D7-8A4C-C493-0B4D-A89E1814A25D";
	setAttr ".i1" -type "float3" 0.52704304 0.56648523 1 ;
createNode ramp -n "TradeFoundrySandCastGreyIronBody";
	rename -uid "FC7FC785-8A4D-D06C-CE4D-688A42FF3054";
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
createNode place2dTexture -n "TradeFoundrySandCastGreyIronBodyLayout";
	rename -uid "DB9D00A9-714F-CB7C-40B6-5691721B0EC5";
	setAttr ".n" -type "float2" 0.012 0.0087599996 ;
createNode fractal -n "TradeFoundrySandCastGreyIronProcess";
	rename -uid "794BD500-F641-3541-A9E9-B3A1C013DF65";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundrySandCastGreyIronProcessChart";
	rename -uid "42191FE4-0F42-EB27-6462-099E06ECBED7";
	setAttr ".re" -type "float2" 9 14 ;
createNode ramp -n "TradeFoundrySandCastGreyIronProcessGauge";
	rename -uid "0023494B-7143-7C0D-B23B-CBB91B40E2DA";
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
createNode fractal -n "TradeFoundrySandCastGreyIronInclusion";
	rename -uid "21E5E073-0349-31D8-88CC-F69197A936CD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundrySandCastGreyIronInclusionChart";
	rename -uid "85F919E1-AA49-BA99-C6D9-56A14C4EBA6D";
	setAttr ".re" -type "float2" 39 33 ;
createNode ramp -n "TradeFoundrySandCastGreyIronInclusionGauge";
	rename -uid "C1BAAAC8-A741-5B29-2196-AB8E1E3A6D34";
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
createNode fractal -n "TradeFoundrySandCastGreyIronGrain";
	rename -uid "2C4FB529-E74E-F1FE-D909-D3B1CFBEED7E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundrySandCastGreyIronGrainChart";
	rename -uid "F04EE897-3043-29C2-8651-C0966198C533";
	setAttr ".re" -type "float2" 116 133 ;
createNode ramp -n "TradeFoundrySandCastGreyIronGrainGauge";
	rename -uid "9AD45138-914F-081F-7FE9-C69E56C0FADD";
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
createNode fractal -n "TradeFoundrySandCastGreyIronEdge";
	rename -uid "DE26288C-F444-67CB-6D51-3EA5E9A8AC9C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundrySandCastGreyIronEdgeChart";
	rename -uid "B94DF56D-7A4F-1B9A-3A6D-B6BC27A35A86";
	setAttr ".re" -type "float2" 334 334 ;
createNode ramp -n "TradeFoundrySandCastGreyIronEdgeGauge";
	rename -uid "6BAD9129-0348-557B-D665-30B24BD31DF5";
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
createNode plusMinusAverage -n "TradeFoundrySandCastGreyIronChill";
	rename -uid "1CE172E0-5B47-F478-E8AF-7682AC65FF6E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradeFoundrySandCastGreyIronChill0";
	rename -uid "05694434-314C-0F9B-708A-E4B355831842";
	setAttr ".i2" 0.63;
createNode multDL -n "TradeFoundrySandCastGreyIronChill1";
	rename -uid "3627B136-B249-2C11-D38F-9983A89FEEC0";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradeFoundrySandCastGreyIronGas";
	rename -uid "16F6CCE7-8A4B-29BE-FAE1-8CB6E35B77F4";
createNode plusMinusAverage -n "TradeFoundrySandCastGreyIronMelt";
	rename -uid "70849476-584B-03E2-399A-2F82B72E747D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundrySandCastGreyIronMelt0";
	rename -uid "E0717E78-A04C-7E1F-E76F-98AAB96B2FB7";
	setAttr ".i2" 0.46;
createNode multDL -n "TradeFoundrySandCastGreyIronMelt1";
	rename -uid "A58EC3CA-5F40-B96F-F8D5-F180473EE1DE";
	setAttr ".i2" 0.26;
createNode multDL -n "TradeFoundrySandCastGreyIronMelt2";
	rename -uid "E6A8D860-554C-7E33-6DE7-3BA3398FB8F1";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradeFoundrySandCastGreyIronContact";
	rename -uid "15D97000-284B-EEA0-40AE-B6B5B48DE1E7";
createNode plusMinusAverage -n "TradeFoundrySandCastGreyIronBearing";
	rename -uid "E52FF725-E442-5823-DD02-DE8C6DB71A7E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundrySandCastGreyIronBearing0";
	rename -uid "E690E059-0445-1C43-84CE-9781CBCC3130";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundrySandCastGreyIronBearing1";
	rename -uid "0A33C781-854B-E9F3-8322-D4B4BCBE6D64";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundrySandCastGreyIronBearing2";
	rename -uid "2E544027-5E49-5CF8-15E7-1F8F15165038";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundrySandCastGreyIronBearing3";
	rename -uid "8B453B4D-474A-90AE-D849-4BBB2FD491A7";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundrySandCastGreyIronProfile";
	rename -uid "22A1A5EA-3348-CC9B-16A1-A88F13CAA518";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundrySandCastGreyIronProfile0";
	rename -uid "14D30E91-C847-3DE0-BCE1-81BBC47017D0";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundrySandCastGreyIronProfile1";
	rename -uid "522D5D62-F34C-B426-F9E5-61B83A13CA29";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundrySandCastGreyIronProfile2";
	rename -uid "B214681E-004D-A0BC-4269-32828D0606B4";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundrySandCastGreyIronBodyColour";
	rename -uid "FA011395-674A-FFE4-26A6-7596034469EB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundrySandCastGreyIronBodyColour0";
	rename -uid "9B12598B-A74B-5D42-1720-26852D36D34E";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundrySandCastGreyIronBodyColour1";
	rename -uid "25927917-2F4C-3A73-95FE-F2AFFE40DAB6";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundrySandCastGreyIronBodyColour2";
	rename -uid "75BECE09-9441-B069-6D23-6C8E129FF969";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundrySandCastGreyIronBodyColour3";
	rename -uid "9213BF0A-104D-1435-8E19-C0A3EE16772B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundrySandCastGreyIronPigment";
	rename -uid "A50A3936-0F46-16C0-6E5D-8292AB9DE7BF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.016807375 0.015208514 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.11953843 0.11443537 0.10702311 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.28744084 0.2663556 0.22696587 ;
createNode ramp -n "TradeFoundrySandCastGreyIronScatter";
	rename -uid "4D5ACA13-FF49-9740-220B-93849CE1FDDA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.67919999 0.67919999 0.67919999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.44459999 0.44459999 0.44459999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.38 0.38 0.38 ;
createNode aiStandardSurface -n "TradeFoundrySandCastGreyIron";
	rename -uid "BA8F097B-A847-FF7C-E32B-74BB8E13683D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.9 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5499999523162842;
	setAttr ".specular_anisotropy" 0.11999999731779099;
	setAttr ".metalness" 0.67000001668930054;
	setAttr ".transmission_depth" 1.9;
	setAttr ".coat_roughness" 0.29080000519752502;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Iron and flake graphite\", \"family\": \"Foundries and engineering\", \"finish\": \"As cast with fettled ridge\", \"heightCm\": 21.0, \"key\": \"FoundrySandCastGreyIron\", \"metalness\": 0.67, \"method\": \"pour\", \"name\": \"Sand-cast grey iron\", \"palette\": [\"242321\", \"615f5c\", \"928d83\"], \"reliefCm\": 0.079, \"roughMax\": 0.72, \"roughMin\": 0.38, \"source\": \"\", \"specularAnisotropy\": 0.12, \"specularIOR\": 1.55, \"structure\": \"Green sand impression divided by a mould seam\", \"subsurface\": 0.0, \"thicknessCm\": 1.9, \"tools\": [\"lap1~.012\", \"rind9x14\", \"pore39x33\", \"slag116x133\", \"frost334\"], \"transmission\": 0.0, \"widthCm\": 18.0}";
createNode bump2d -n "TradeFoundrySandCastGreyIronStrike";
	rename -uid "90A0D58A-D746-EAF7-8036-07A8538B7573";
	setAttr ".bd" 0.079000003635883331;
createNode shadingEngine -n "TradeFoundrySandCastGreyIronSG";
	rename -uid "5DE93842-FA45-7E7C-4EA9-0A802758963F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo29";
	rename -uid "B92BFC50-794D-9DD2-263E-6BAF79073AEB";
createNode polyCube -n "polyCube29";
	rename -uid "6299F1F3-7842-7F33-F3A1-9295E6A007A4";
	setAttr ".w" 18;
	setAttr ".h" 1.9;
	setAttr ".d" 21;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundrySandCastGreyIronReading";
	rename -uid "28C0F8D1-AA4B-CC90-423F-F38287B9316C";
	setAttr ".i1" -type "float3" 0.51182443 0.56200135 1 ;
createNode ramp -n "TradeFoundryPatternedTreadPlateBody";
	rename -uid "2C8DCDE0-064E-EAC0-015B-6989B05F9A80";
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
createNode place2dTexture -n "TradeFoundryPatternedTreadPlateBodyLayout";
	rename -uid "18F3E71F-364C-B90B-2C93-1A8AA60DF141";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" 45;
createNode ramp -n "TradeFoundryPatternedTreadPlateProcess";
	rename -uid "8340E78B-A84D-172C-17C6-DDB47E64DCF9";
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
createNode place2dTexture -n "TradeFoundryPatternedTreadPlateProcessLayout";
	rename -uid "D194271E-4C47-4414-910D-45BC29F975C5";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" -45;
createNode fractal -n "TradeFoundryPatternedTreadPlateInclusion";
	rename -uid "C8F2E2C1-8F4C-A7FD-C0BE-8F9A6DFEEBC2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryPatternedTreadPlateInclusionChart";
	rename -uid "59EE0034-E747-AD14-F609-18927931E2D1";
	setAttr ".re" -type "float2" 14 32 ;
createNode ramp -n "TradeFoundryPatternedTreadPlateInclusionGauge";
	rename -uid "41CFE12C-0A4E-5BF6-C451-099ABC1790EB";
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
createNode ramp -n "TradeFoundryPatternedTreadPlateGrain";
	rename -uid "50CB2CE4-8C46-7677-4C82-00804EE350C6";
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
createNode place2dTexture -n "TradeFoundryPatternedTreadPlateGrainLayout";
	rename -uid "79187FBC-714E-8868-C8AF-6CB832987D07";
	setAttr ".re" -type "float2" 152 1 ;
	setAttr ".r" 45;
createNode fractal -n "TradeFoundryPatternedTreadPlateEdge";
	rename -uid "38AC4876-3745-E724-9EB1-5FAB0C21AE04";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryPatternedTreadPlateEdgeChart";
	rename -uid "79FA0856-454F-4E2C-EFB8-F2BAB6A5E3A2";
	setAttr ".re" -type "float2" 223 52 ;
createNode ramp -n "TradeFoundryPatternedTreadPlateEdgeGauge";
	rename -uid "452ABAC6-9C44-EE67-4810-C59FE9FA835A";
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
createNode ramp -n "TradeFoundryPatternedTreadPlatePress";
	rename -uid "3337935A-6441-26F0-A05E-EB836D55383B";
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
createNode plusMinusAverage -n "TradeFoundryPatternedTreadPlateImpression";
	rename -uid "CD3AA605-2946-1D35-F0EF-D49034AD38C6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryPatternedTreadPlateImpression0";
	rename -uid "CC612213-884E-EA64-7D9D-6BA0D0BEC68D";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeFoundryPatternedTreadPlateImpression1";
	rename -uid "21C9FCCA-D547-DFB3-F4E4-32B36D0EEDC4";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeFoundryPatternedTreadPlateImpression2";
	rename -uid "3A6B603A-A448-E6BB-AE3C-62B12446AD12";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeFoundryPatternedTreadPlateVent";
	rename -uid "4AD61B1C-744A-F070-6CC4-63BBF0BCC880";
createNode blendColors -n "TradeFoundryPatternedTreadPlateContact";
	rename -uid "6BDC728C-FC44-16FB-420B-558B02B04398";
createNode plusMinusAverage -n "TradeFoundryPatternedTreadPlateBearing";
	rename -uid "3A812E87-D041-A4A2-ED82-ECA29A8EE8F1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryPatternedTreadPlateBearing0";
	rename -uid "EECDFA5A-0142-8F52-5CE1-659E5971BB82";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryPatternedTreadPlateBearing1";
	rename -uid "068951F5-0442-DD1B-1DE7-22BBCB6AB63B";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryPatternedTreadPlateBearing2";
	rename -uid "8A7D777D-6747-81CC-8EAF-14A9C72D72D8";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryPatternedTreadPlateBearing3";
	rename -uid "2D725C11-7D4A-03EC-ED6D-E0B8E6161B43";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryPatternedTreadPlateProfile";
	rename -uid "FE5AB300-3F4C-3AEC-74C8-F4B0CECFA2A3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryPatternedTreadPlateProfile0";
	rename -uid "5DD2F3B2-EA4B-5BC5-8F16-86AF00E65D8B";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryPatternedTreadPlateProfile1";
	rename -uid "67625D5D-A142-195B-E554-38AA92F9412C";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryPatternedTreadPlateProfile2";
	rename -uid "2CF5F02C-E843-D4B9-35B9-C9BC55C0E334";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryPatternedTreadPlateBodyColour";
	rename -uid "FAE18573-184D-1610-2999-B887620F4797";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryPatternedTreadPlateBodyColour0";
	rename -uid "8D51132D-3348-4CBA-11F3-74807BB0120F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryPatternedTreadPlateBodyColour1";
	rename -uid "C0C42163-CE4E-D39C-897D-14A551932CAC";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryPatternedTreadPlateBodyColour2";
	rename -uid "D2B097CE-3640-78E4-9426-9CAFDEAB19D6";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryPatternedTreadPlateBodyColour3";
	rename -uid "5783876C-3A4D-F59F-B5A2-6D94967543BD";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryPatternedTreadPlatePigment";
	rename -uid "083CC170-1749-B7AE-BD6F-7CB10A37C304";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.042311411 0.048171826 0.056128491 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.17464741 0.19806932 0.22322796 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.42326766 0.43965718 0.46207699 ;
createNode ramp -n "TradeFoundryPatternedTreadPlateScatter";
	rename -uid "F37600DB-6341-1CBE-15C2-A781A4CD87C0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.59079999 0.59079999 0.59079999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.30790001 0.30790001 0.30790001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.23 0.23 0.23 ;
createNode aiStandardSurface -n "TradeFoundryPatternedTreadPlate";
	rename -uid "D70F49AC-7149-B57B-D4FA-C4883D56CB85";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.84 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.37999999523162842;
	setAttr ".metalness" 0.87000000476837158;
	setAttr ".transmission_depth" 0.84;
	setAttr ".coat" 0.029999999329447746;
	setAttr ".coat_roughness" 0.2046000063419342;
	setAttr ".maker" -type "string" "{\"coat\": 0.03, \"composition\": \"Rolled steel floor plate\", \"family\": \"Foundries and engineering\", \"finish\": \"Work polished tread tops\", \"heightCm\": 18.0, \"key\": \"FoundryPatternedTreadPlate\", \"metalness\": 0.87, \"method\": \"stamp\", \"name\": \"Patterned tread plate\", \"palette\": [\"3a3e43\", \"747b82\", \"aeb1b5\"], \"reliefCm\": 0.3, \"roughMax\": 0.64, \"roughMin\": 0.23, \"source\": \"\", \"specularAnisotropy\": 0.38, \"specularIOR\": 1.51, \"structure\": \"Raised chequer lands with opposing feeds\", \"subsurface\": 0.0, \"thicknessCm\": 0.84, \"tools\": [\"rib6@45\", \"rib6@-45\", \"scale14x32\", \"file152@45\", \"cord223x52\"], \"transmission\": 0.0, \"widthCm\": 18.0}";
createNode bump2d -n "TradeFoundryPatternedTreadPlateStrike";
	rename -uid "5E8A0220-1844-6E97-6B5C-AEB5DCCDD1A0";
	setAttr ".bd" 0.30000001192092896;
createNode shadingEngine -n "TradeFoundryPatternedTreadPlateSG";
	rename -uid "4603D75B-4D4E-D026-00B0-6D959B8E9A6B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo30";
	rename -uid "5544A908-6346-C3F9-FDFA-BEBA216CE0C3";
createNode polyCube -n "polyCube30";
	rename -uid "8F4A9C12-514E-1E0F-5FA9-4BA9E446E32C";
	setAttr ".w" 18;
	setAttr ".h" 0.84;
	setAttr ".d" 18;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryPatternedTreadPlateReading";
	rename -uid "7529BC5B-9948-3800-8389-B0AEE99A9469";
	setAttr ".i1" -type "float3" 0.75006849 0.30723381 1 ;
createNode ramp -n "TradeFoundryColdRivetHeadBody";
	rename -uid "5DC3A9AF-9648-EF5C-4B86-1D9DB107B9F7";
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
createNode place2dTexture -n "TradeFoundryColdRivetHeadBodyLayout";
	rename -uid "C294FAA1-CF46-A823-4ADD-03A2E9554A92";
createNode ramp -n "TradeFoundryColdRivetHeadProcess";
	rename -uid "696B4644-264D-3DDF-7836-2DB6FA041C5C";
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
createNode place2dTexture -n "TradeFoundryColdRivetHeadProcessLayout";
	rename -uid "AFF9D053-7745-44E9-B925-F49B9E65B940";
createNode fractal -n "TradeFoundryColdRivetHeadInclusion";
	rename -uid "C99CBB75-FC42-2055-FE2D-068A2A4FA66C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryColdRivetHeadInclusionChart";
	rename -uid "1B7B2AC4-7F4F-309D-308A-9EBED0581752";
	setAttr ".re" -type "float2" 11 8 ;
createNode ramp -n "TradeFoundryColdRivetHeadInclusionGauge";
	rename -uid "A08A16F5-8348-0D63-D023-7B8F5FEDBFD9";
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
createNode fractal -n "TradeFoundryColdRivetHeadGrain";
	rename -uid "9BE8CF48-2540-19D0-01EC-6FAAE4ED0AC0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryColdRivetHeadGrainChart";
	rename -uid "B68F1651-154F-3619-32D7-318A04F4002A";
	setAttr ".re" -type "float2" 84 62 ;
createNode ramp -n "TradeFoundryColdRivetHeadGrainGauge";
	rename -uid "9D6E1C2B-E943-5029-2915-87A9B14A122A";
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
createNode fractal -n "TradeFoundryColdRivetHeadEdge";
	rename -uid "F3A3B915-CD46-BF1A-07CE-5080EFA7158B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradeFoundryColdRivetHeadEdgeChart";
	rename -uid "9CA96D5C-AF43-57F2-FFF9-CBA1386B5183";
	setAttr ".re" -type "float2" 165 165 ;
createNode ramp -n "TradeFoundryColdRivetHeadEdgeGauge";
	rename -uid "278D9841-6949-02CD-7282-36A5EF01BE74";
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
createNode ramp -n "TradeFoundryColdRivetHeadPress";
	rename -uid "DE91A235-9D4B-1955-9D2D-D1909E669CEC";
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
createNode plusMinusAverage -n "TradeFoundryColdRivetHeadImpression";
	rename -uid "87D329BC-8E4A-2AF5-8618-BD93F07391C3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryColdRivetHeadImpression0";
	rename -uid "435E6B01-204F-E36B-1A1F-238D594CEC1C";
	setAttr ".i2" 0.73;
createNode multDL -n "TradeFoundryColdRivetHeadImpression1";
	rename -uid "54137931-B24F-AA20-D484-928335CA8B37";
	setAttr ".i2" 0.19;
createNode multDL -n "TradeFoundryColdRivetHeadImpression2";
	rename -uid "7EA65019-D441-6BE5-A958-80BBA2A9E141";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradeFoundryColdRivetHeadVent";
	rename -uid "D8BF473A-D34E-3559-0149-A583488073E9";
createNode blendColors -n "TradeFoundryColdRivetHeadContact";
	rename -uid "FBA8DAE7-B142-0A7D-7C90-D18460E034FE";
createNode plusMinusAverage -n "TradeFoundryColdRivetHeadBearing";
	rename -uid "86A937C8-3F41-F8C3-F19A-768C755A06A5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryColdRivetHeadBearing0";
	rename -uid "ED255AAD-5343-5975-A902-F89B09304557";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryColdRivetHeadBearing1";
	rename -uid "3588A424-814F-8375-1DBD-35B849E0C061";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryColdRivetHeadBearing2";
	rename -uid "8697FBB7-8B47-4952-0F0D-F2B36A2E37E0";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryColdRivetHeadBearing3";
	rename -uid "7B72C889-7C4A-C64F-2367-0EB059A96D17";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryColdRivetHeadProfile";
	rename -uid "4BC1AB8A-0746-2CAF-B13A-939E258ECDBD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryColdRivetHeadProfile0";
	rename -uid "C56F9AF6-BE41-6B91-F107-10B656E68733";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryColdRivetHeadProfile1";
	rename -uid "A636052F-0A4E-CB07-E419-E09AF7F2108B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryColdRivetHeadProfile2";
	rename -uid "0284E862-1641-E933-D24F-D69BBEAFB088";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryColdRivetHeadBodyColour";
	rename -uid "A78D3723-D64B-E001-4759-49B3FD1E7E75";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryColdRivetHeadBodyColour0";
	rename -uid "671ED414-974C-5587-004F-E297E76B1857";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryColdRivetHeadBodyColour1";
	rename -uid "6DB7B6F5-C44A-9DC3-D94C-A98EADD5423E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryColdRivetHeadBodyColour2";
	rename -uid "350D66DC-F847-2A15-7760-2B895B31BAF2";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryColdRivetHeadBodyColour3";
	rename -uid "15D65B45-CD43-E4E7-C3BC-678F19F9A8B4";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryColdRivetHeadPigment";
	rename -uid "76AAA6FB-964E-163E-FC78-9BAEA96AEEC9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.029556835 0.023153367 0.020288562 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.13013647 0.093058966 0.074213572 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.37626213 0.30054379 0.23839757 ;
createNode ramp -n "TradeFoundryColdRivetHeadScatter";
	rename -uid "6D6DFFA8-1748-FE79-2A92-FBA2669A41B1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.5564 0.5564 0.5564 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.36320001 0.36320001 0.36320001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.31 0.31 0.31 ;
createNode aiStandardSurface -n "TradeFoundryColdRivetHead";
	rename -uid "1BEB5F12-864C-2D6E-429A-72AE9236F456";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.94 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5399999618530273;
	setAttr ".specular_anisotropy" 0.17000000178813934;
	setAttr ".metalness" 0.80000001192092896;
	setAttr ".transmission_depth" 0.94;
	setAttr ".coat_roughness" 0.23759999871253967;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Upset iron\", \"family\": \"Foundries and engineering\", \"finish\": \"Set hammer ring and scale\", \"heightCm\": 3.7, \"key\": \"FoundryColdRivetHead\", \"metalness\": 0.8, \"method\": \"stamp\", \"name\": \"Cold rivet head\", \"palette\": [\"302a27\", \"65564d\", \"a59586\"], \"reliefCm\": 0.59, \"roughMax\": 0.59, \"roughMin\": 0.31, \"source\": \"\", \"specularAnisotropy\": 0.17, \"specularIOR\": 1.54, \"structure\": \"Radial draw around a domed fastener\", \"subsurface\": 0.0, \"thicknessCm\": 0.94, \"tools\": [\"dome1\", \"boss1\", \"scale11x8\", \"vein84x62\", \"dust165\"], \"transmission\": 0.0, \"widthCm\": 3.7}";
createNode bump2d -n "TradeFoundryColdRivetHeadStrike";
	rename -uid "DE414A77-0F4C-6FEF-733A-E4BB067D255A";
	setAttr ".bd" 0.5899999737739563;
createNode shadingEngine -n "TradeFoundryColdRivetHeadSG";
	rename -uid "51534220-E844-C186-DCFF-54923E5C5871";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo31";
	rename -uid "1188484E-D749-138F-5D0F-62BFBE37EA0F";
createNode polyCube -n "polyCube31";
	rename -uid "F83C3D4B-E340-DE71-10BC-74AC3BD99650";
	setAttr ".w" 3.7;
	setAttr ".h" 0.94;
	setAttr ".d" 3.7;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryColdRivetHeadReading";
	rename -uid "3FA5A072-7142-D902-574E-97B9BD5DB11F";
	setAttr ".i1" -type "float3" 0.34372199 0.5113939 1 ;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeBody";
	rename -uid "55C7173B-5E4F-C182-9C9B-6CA763DBC0AB";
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
createNode place2dTexture -n "TradeFoundryWheelTurnedPhosphorBronzeBodyLayout";
	rename -uid "FD93415A-D840-6E3D-8C9A-BDB990654ED0";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeProcess";
	rename -uid "CE4F509C-8846-48DC-D9A8-5C91A686A3F7";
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
createNode place2dTexture -n "TradeFoundryWheelTurnedPhosphorBronzeProcessLayout";
	rename -uid "EB8F7787-AD4B-8AEF-2898-48ABF22661AC";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".r" 90;
createNode fractal -n "TradeFoundryWheelTurnedPhosphorBronzeInclusion";
	rename -uid "A090B470-8048-E0D6-F72E-74B6B066814E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradeFoundryWheelTurnedPhosphorBronzeInclusionChart";
	rename -uid "FB5E9F58-A34D-3C54-8070-0393614C55C0";
	setAttr ".re" -type "float2" 6 25 ;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge";
	rename -uid "F2372BCC-D342-9F89-2B58-24BF3FF1B159";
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
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeGrain";
	rename -uid "F893D148-D340-3593-8E2E-5A9C6AC5BAD5";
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
createNode place2dTexture -n "TradeFoundryWheelTurnedPhosphorBronzeGrainLayout";
	rename -uid "44217258-8849-9EC3-68E1-108280EAED77";
	setAttr ".re" -type "float2" 178 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeEdge";
	rename -uid "D8782495-7C47-5905-AA6B-2D8F8499649E";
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
createNode place2dTexture -n "TradeFoundryWheelTurnedPhosphorBronzeEdgeLayout";
	rename -uid "4DF8BE0B-7045-BB5B-0BCE-74B12D8D1C03";
	setAttr ".re" -type "float2" 281 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzePolisher";
	rename -uid "E70B342E-4441-DC3E-E82F-8699575BA1DE";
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
createNode plusMinusAverage -n "TradeFoundryWheelTurnedPhosphorBronzeFacet";
	rename -uid "C9471263-FE4F-237F-CD51-C291DDFFAE2F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeFacet0";
	rename -uid "9D39A20A-3245-0E07-7A5E-ACB21A3C3469";
	setAttr ".i2" 0.66;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeFacet1";
	rename -uid "BBFE7AB8-944B-B155-BE8A-EDA5AFAF3F6D";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeFacet2";
	rename -uid "50F6F8D5-F940-25BC-94BB-DA958CF5A8BE";
	setAttr ".i2" 0.06;
createNode blendColors -n "TradeFoundryWheelTurnedPhosphorBronzeGleam";
	rename -uid "EC90B5D4-D049-C4D3-83B7-72986EB21C61";
createNode blendColors -n "TradeFoundryWheelTurnedPhosphorBronzeContact";
	rename -uid "05CF803F-7F4B-9A9B-5B80-46ACF09D57AA";
createNode plusMinusAverage -n "TradeFoundryWheelTurnedPhosphorBronzeBearing";
	rename -uid "C36F3EAA-E244-A0A2-E86F-7F831A651CD0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBearing0";
	rename -uid "EF16B776-AF41-8F41-A1E9-3EB585F5034E";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBearing1";
	rename -uid "E1AA503C-B441-8C40-47B1-6A888434C524";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBearing2";
	rename -uid "62B4EE94-3045-2D24-BA22-48A289C021E4";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBearing3";
	rename -uid "160ACE0C-9347-DD79-762C-B3865E1813DD";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryWheelTurnedPhosphorBronzeProfile";
	rename -uid "B9911D1A-7844-353C-58A7-A5A457E7BD3E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeProfile0";
	rename -uid "2A92C8D0-B54C-3391-E075-54A46345CA1E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeProfile1";
	rename -uid "002B2F7A-B04B-7F3F-ECB1-3EA0B34ABCF4";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeProfile2";
	rename -uid "CDD0836E-844C-5E54-9929-58B2C5C1135E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryWheelTurnedPhosphorBronzeBodyColour";
	rename -uid "A2BEFFE0-D349-7080-00D0-30BE2F5AECEB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBodyColour0";
	rename -uid "A98F205D-7348-D081-0DB2-A9B60CE33EC7";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBodyColour1";
	rename -uid "5E570920-9444-2141-4211-CC83E32C48F9";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBodyColour2";
	rename -uid "7D407335-3A4E-35B4-3BC4-CEA490D740BD";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryWheelTurnedPhosphorBronzeBodyColour3";
	rename -uid "21B7DA4E-244C-4EDE-2474-789EA820C036";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzePigment";
	rename -uid "F05C7C07-DD4E-9C05-E79A-5CB34B2A4835";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.22322796 0.063010015 0.034339808 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.55834037 0.25015828 0.12213878 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.78353781 0.46778381 0.2158605 ;
createNode ramp -n "TradeFoundryWheelTurnedPhosphorBronzeScatter";
	rename -uid "1DA10BEC-864D-3342-2ABF-F0A517CBF3FC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.30803999 0.30803999 0.30803999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18177 0.18177 0.18177 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.147 0.147 0.147 ;
createNode aiStandardSurface -n "TradeFoundryWheelTurnedPhosphorBronze";
	rename -uid "4682E70E-2040-B883-F6BE-62B6AC0CC4D0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.66 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.74000000953674316;
	setAttr ".metalness" 0.93999999761581421;
	setAttr ".transmission_depth" 0.66;
	setAttr ".coat" 0.05000000074505806;
	setAttr ".coat_roughness" 0.11969999969005585;
	setAttr ".maker" -type "string" "{\"coat\": 0.05, \"composition\": \"Copper tin phosphorus bearing material\", \"family\": \"Foundries and engineering\", \"finish\": \"Lapped bearing surface\", \"heightCm\": 11.0, \"key\": \"FoundryWheelTurnedPhosphorBronze\", \"metalness\": 0.94, \"method\": \"cut\", \"name\": \"Wheel-turned phosphor bronze\", \"palette\": [\"824734\", \"c58962\", \"e5b680\"], \"reliefCm\": 0.047, \"roughMax\": 0.33, \"roughMin\": 0.147, \"source\": \"\", \"specularAnisotropy\": 0.74, \"specularIOR\": 1.51, \"structure\": \"Close feed marks and wider lubricant groove\", \"subsurface\": 0.0, \"thicknessCm\": 0.66, \"tools\": [\"slot3@90\", \"fly13@90\", \"cord6x25\", \"tooth178@90\", \"file281@90\"], \"transmission\": 0.0, \"widthCm\": 7.6}";
createNode bump2d -n "TradeFoundryWheelTurnedPhosphorBronzeStrike";
	rename -uid "583A06C1-284D-E6D8-EBC5-E6B925AF77AD";
	setAttr ".bd" 0.046999998390674591;
createNode shadingEngine -n "TradeFoundryWheelTurnedPhosphorBronzeSG";
	rename -uid "2256046D-E946-B3CF-32DB-66B9C274A5D3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo32";
	rename -uid "9BB6720E-AF4F-B218-B6FC-49805BF3815B";
createNode polyCube -n "polyCube32";
	rename -uid "333AFF2E-C64A-D015-2F26-64A9A4236C12";
	setAttr ".w" 7.6;
	setAttr ".h" 0.66;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryWheelTurnedPhosphorBronzeReading";
	rename -uid "961E1832-F643-4E7B-A784-4A84D4117487";
	setAttr ".i1" -type "float3" 0.52270132 0.228274 1 ;
createNode ramp -n "TradeFoundryLozengeEmbossedZincBody";
	rename -uid "9DFB3649-D543-5B0E-5BE2-259081581745";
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
createNode place2dTexture -n "TradeFoundryLozengeEmbossedZincBodyLayout";
	rename -uid "D0284B27-CF4A-D871-2EA7-D0B20B034AA4";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" 29.999999999999996;
createNode ramp -n "TradeFoundryLozengeEmbossedZincProcess";
	rename -uid "C23CAB8C-7240-7367-FA7E-2AA8B40D0AF8";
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
createNode place2dTexture -n "TradeFoundryLozengeEmbossedZincProcessLayout";
	rename -uid "229BFEFE-2849-6A91-B298-B9B4899AEC4D";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".r" -29.999999999999996;
createNode ramp -n "TradeFoundryLozengeEmbossedZincInclusion";
	rename -uid "8775470E-C545-ACB1-0A75-46BDC112D876";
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
createNode place2dTexture -n "TradeFoundryLozengeEmbossedZincInclusionLayout";
	rename -uid "470538D2-424E-E636-3B91-ABA108E0FD38";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradeFoundryLozengeEmbossedZincGrain";
	rename -uid "BAFA1152-5941-D1D5-8E32-D799EE518B88";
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
createNode place2dTexture -n "TradeFoundryLozengeEmbossedZincGrainLayout";
	rename -uid "CDF4710B-F443-ECED-2350-CD8BD5DCB8DF";
	setAttr ".re" -type "float2" 153 1 ;
	setAttr ".r" 29.999999999999996;
createNode ramp -n "TradeFoundryLozengeEmbossedZincEdge";
	rename -uid "2F930087-2745-7460-4E51-8EA342E74022";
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
createNode place2dTexture -n "TradeFoundryLozengeEmbossedZincEdgeLayout";
	rename -uid "ADF8F80B-8B47-F2DF-3890-8CB1474FC997";
	setAttr ".re" -type "float2" 234 1 ;
	setAttr ".r" -29.999999999999996;
createNode ramp -n "TradeFoundryLozengeEmbossedZincKeyway";
	rename -uid "14081161-8A4F-57F2-C64A-55BD595716C9";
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
createNode plusMinusAverage -n "TradeFoundryLozengeEmbossedZincDam";
	rename -uid "FE0F61CD-9844-0FB9-A6D3-A2AEC1D15355";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLozengeEmbossedZincDam0";
	rename -uid "2FB92CE5-5343-E4D3-F4DF-3AB3ED3981C7";
	setAttr ".i2" 0.43;
createNode multDL -n "TradeFoundryLozengeEmbossedZincDam1";
	rename -uid "575E6C70-1F47-FF9A-6B5D-BA8D36C47AD9";
	setAttr ".i2" 0.32;
createNode multDL -n "TradeFoundryLozengeEmbossedZincDam2";
	rename -uid "72E42751-804F-67A5-A2A1-149263F36AFE";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradeFoundryLozengeEmbossedZincSet";
	rename -uid "DFD61E64-B842-FE21-69C3-9085223C2F2E";
createNode blendColors -n "TradeFoundryLozengeEmbossedZincContact";
	rename -uid "31F22755-B745-CB3C-80E6-B0ACAA69F286";
createNode plusMinusAverage -n "TradeFoundryLozengeEmbossedZincBearing";
	rename -uid "6180A36B-6E45-DE4C-2B72-2C93C80F02A6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLozengeEmbossedZincBearing0";
	rename -uid "9F250841-4F46-85EE-04D8-1F837338A6CF";
	setAttr ".i2" 0.42;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBearing1";
	rename -uid "32327BFB-D040-7A48-C9C3-508D4D273E09";
	setAttr ".i2" 0.28;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBearing2";
	rename -uid "C75C645E-9F4A-477A-BA09-5496A3A1A559";
	setAttr ".i2" 0.17;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBearing3";
	rename -uid "ED26F0BB-5847-CC33-1D06-FB949B30642D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradeFoundryLozengeEmbossedZincProfile";
	rename -uid "325869AD-F348-5A13-2E70-D69D68C0EF10";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradeFoundryLozengeEmbossedZincProfile0";
	rename -uid "D818FA8A-9747-5D1A-6AD9-009E9B341BC1";
	setAttr ".i2" 0.76;
createNode multDL -n "TradeFoundryLozengeEmbossedZincProfile1";
	rename -uid "C0C5821B-C443-AD39-3B0B-D9AD4E0CF669";
	setAttr ".i2" 0.16;
createNode multDL -n "TradeFoundryLozengeEmbossedZincProfile2";
	rename -uid "8C0C7075-724D-27DF-68DA-5CA8B47454E5";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradeFoundryLozengeEmbossedZincBodyColour";
	rename -uid "B42661D0-0E49-52C2-FB43-C393B00AC400";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradeFoundryLozengeEmbossedZincBodyColour0";
	rename -uid "38DF9672-A44E-EBB7-FC5A-449A5B0EAD5D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBodyColour1";
	rename -uid "FD8A5391-8F49-C949-B0E0-1CBDD50E5A53";
	setAttr ".i2" 0.15;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBodyColour2";
	rename -uid "0D5BB67A-CF42-5B0E-EC3F-019FEC6773FF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradeFoundryLozengeEmbossedZincBodyColour3";
	rename -uid "58C911F2-BB4E-13C2-72C3-448D11CD0FF7";
	setAttr ".i2" 0.06;
createNode ramp -n "TradeFoundryLozengeEmbossedZincPigment";
	rename -uid "EDA3E3DC-3E4E-1D08-AE3A-908D3C10A801";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.034339808 0.034339808 0.034339808 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.22322796 0.24228112 0.24228112 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.56471151 0.50888133 ;
createNode ramp -n "TradeFoundryLozengeEmbossedZincScatter";
	rename -uid "17A3076D-4B43-9B16-5FB0-E1AEF3B22616";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.52920002 0.52920002 0.52920002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.29460001 0.29460001 0.29460001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.23 0.23 0.23 ;
createNode aiStandardSurface -n "TradeFoundryLozengeEmbossedZinc";
	rename -uid "B776679D-5849-448E-198D-6E9FF82A0E44";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.19 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.34000000357627869;
	setAttr ".metalness" 0.93000000715255737;
	setAttr ".transmission_depth" 0.19;
	setAttr ".coat_roughness" 0.19480000436306;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Rolled zinc frieze\", \"family\": \"Foundries and engineering\", \"finish\": \"Crisp die marks\", \"heightCm\": 13.0, \"key\": \"FoundryLozengeEmbossedZinc\", \"metalness\": 0.93, \"method\": \"inlay\", \"name\": \"Lozenge embossed zinc\", \"palette\": [\"343434\", \"828787\", \"c3c6bd\"], \"reliefCm\": 0.156, \"roughMax\": 0.57, \"roughMin\": 0.23, \"source\": \"\", \"specularAnisotropy\": 0.34, \"specularIOR\": 1.5, \"structure\": \"Undercut diamonds under a narrow bead\", \"subsurface\": 0.0, \"thicknessCm\": 0.19, \"tools\": [\"tooth6@30\", \"tooth6@-30\", \"step9@90\", \"comb153@30\", \"file234@-30\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradeFoundryLozengeEmbossedZincStrike";
	rename -uid "A9FDFA12-D446-E989-3907-828FE8C41D46";
	setAttr ".bd" 0.15600000321865082;
createNode shadingEngine -n "TradeFoundryLozengeEmbossedZincSG";
	rename -uid "D3345716-AD41-B3C9-CA86-0791445DA453";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo33";
	rename -uid "937C4130-4F4D-33B7-0509-1190BF1DD1E8";
createNode polyCube -n "polyCube33";
	rename -uid "C83EE019-794A-2AB3-5D69-1E83F86729F4";
	setAttr ".w" 9;
	setAttr ".h" 0.19;
	setAttr ".d" 13;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradeFoundryLozengeEmbossedZincReading";
	rename -uid "B9A4E5CA-F540-70F1-7A93-B39131AC9C3F";
	setAttr ".i1" -type "float3" 0.43474811 0.51011986 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "E6ED1948-0D43-3CF9-DDD5-65BF6CBE6E87";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "8C3822CF-D64C-34AF-8C48-D3B2551E4F0C";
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
	setAttr -s 35 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 39 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 941 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 341 ".tx";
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
connectAttr "polyCube1.out" "TradeFoundryWroughtIronBenchShape.i";
connectAttr "polyCube2.out" "TradeFoundryMildSteelBenchShape.i";
connectAttr "polyCube3.out" "TradeFoundryCrucibleSteelBenchShape.i";
connectAttr "polyCube4.out" "TradeFoundryHardenedSpringSteelBenchShape.i";
connectAttr "polyCube5.out" "TradeFoundryGalvanisedIronBenchShape.i";
connectAttr "polyCube6.out" "TradeFoundryTinplateBenchShape.i";
connectAttr "polyCube7.out" "TradeFoundryCorrugatedGalvanisedSheetBenchShape.i";
connectAttr "polyCube8.out" "TradeFoundryTinnedCopperBenchShape.i";
connectAttr "polyCube9.out" "TradeFoundryRolledZincBenchShape.i";
connectAttr "polyCube10.out" "TradeFoundryLeadFlashingBenchShape.i";
connectAttr "polyCube11.out" "TradeFoundryLeadCameBenchShape.i";
connectAttr "polyCube12.out" "TradeFoundryCopperSheetBenchShape.i";
connectAttr "polyCube13.out" "TradeFoundryBrassBenchShape.i";
connectAttr "polyCube14.out" "TradeFoundryGunmetalBronzeBenchShape.i";
connectAttr "polyCube15.out" "TradeFoundryBellBronzeBenchShape.i";
connectAttr "polyCube16.out" "TradeFoundryNickelSilverBenchShape.i";
connectAttr "polyCube17.out" "TradeFoundryPewterBenchShape.i";
connectAttr "polyCube18.out" "TradeFoundryBritanniaMetalBenchShape.i";
connectAttr "polyCube19.out" "TradeFoundrySolderBenchShape.i";
connectAttr "polyCube20.out" "TradeFoundryGraphiteBenchShape.i";
connectAttr "polyCube21.out" "TradeFoundryBlackleadStovePolishBenchShape.i";
connectAttr "polyCube22.out" "TradeFoundryCoalClinkerBenchShape.i";
connectAttr "polyCube23.out" "TradeFoundryForgeScaleBenchShape.i";
connectAttr "polyCube24.out" "TradeFoundryIronFilingsBenchShape.i";
connectAttr "polyCube25.out" "TradeFoundryVerdigrisBenchShape.i";
connectAttr "polyCube26.out" "TradeFoundryCopperOxideBenchShape.i";
connectAttr "polyCube27.out" "TradeFoundryZincBloomBenchShape.i";
connectAttr "polyCube28.out" "TradeFoundryLeadPatinaBenchShape.i";
connectAttr "polyCube29.out" "TradeFoundrySandCastGreyIronBenchShape.i";
connectAttr "polyCube30.out" "TradeFoundryPatternedTreadPlateBenchShape.i";
connectAttr "polyCube31.out" "TradeFoundryColdRivetHeadBenchShape.i";
connectAttr "polyCube32.out" "TradeFoundryWheelTurnedPhosphorBronzeBenchShape.i"
		;
connectAttr "polyCube33.out" "TradeFoundryLozengeEmbossedZincBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryWroughtIronSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryMildSteelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryCrucibleSteelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryHardenedSpringSteelSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryGalvanisedIronSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryTinplateSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryCorrugatedGalvanisedSheetSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryTinnedCopperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryRolledZincSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryLeadFlashingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryLeadCameSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryCopperSheetSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryBrassSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryGunmetalBronzeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryBellBronzeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryNickelSilverSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryPewterSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryBritanniaMetalSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundrySolderSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryGraphiteSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryBlackleadStovePolishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryCoalClinkerSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryForgeScaleSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryIronFilingsSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryVerdigrisSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryCopperOxideSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryZincBloomSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryLeadPatinaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundrySandCastGreyIronSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryPatternedTreadPlateSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryColdRivetHeadSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryWheelTurnedPhosphorBronzeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradeFoundryLozengeEmbossedZincSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryWroughtIronSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryMildSteelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryCrucibleSteelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryHardenedSpringSteelSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryGalvanisedIronSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryTinplateSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryCorrugatedGalvanisedSheetSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryTinnedCopperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryRolledZincSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryLeadFlashingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryLeadCameSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryCopperSheetSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryBrassSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryGunmetalBronzeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryBellBronzeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryNickelSilverSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryPewterSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryBritanniaMetalSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundrySolderSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryGraphiteSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryBlackleadStovePolishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryCoalClinkerSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryForgeScaleSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryIronFilingsSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryVerdigrisSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryCopperOxideSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryZincBloomSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryLeadPatinaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundrySandCastGreyIronSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryPatternedTreadPlateSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryColdRivetHeadSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryWheelTurnedPhosphorBronzeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradeFoundryLozengeEmbossedZincSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "TradeFoundryWroughtIronBodyChart.o" "TradeFoundryWroughtIronBody.uv"
		;
connectAttr "TradeFoundryWroughtIronBodyChart.ofs" "TradeFoundryWroughtIronBody.fs"
		;
connectAttr "TradeFoundryWroughtIronBody.ocr" "TradeFoundryWroughtIronBodyGauge.v"
		;
connectAttr "TradeFoundryWroughtIronProcessChart.o" "TradeFoundryWroughtIronProcess.uv"
		;
connectAttr "TradeFoundryWroughtIronProcessChart.ofs" "TradeFoundryWroughtIronProcess.fs"
		;
connectAttr "TradeFoundryWroughtIronProcess.ocr" "TradeFoundryWroughtIronProcessGauge.v"
		;
connectAttr "TradeFoundryWroughtIronInclusionChart.o" "TradeFoundryWroughtIronInclusion.uv"
		;
connectAttr "TradeFoundryWroughtIronInclusionChart.ofs" "TradeFoundryWroughtIronInclusion.fs"
		;
connectAttr "TradeFoundryWroughtIronInclusion.ocr" "TradeFoundryWroughtIronInclusionGauge.v"
		;
connectAttr "TradeFoundryWroughtIronGrainLayout.o" "TradeFoundryWroughtIronGrain.uv"
		;
connectAttr "TradeFoundryWroughtIronGrainLayout.ofs" "TradeFoundryWroughtIronGrain.fs"
		;
connectAttr "TradeFoundryWroughtIronEdgeChart.o" "TradeFoundryWroughtIronEdge.uv"
		;
connectAttr "TradeFoundryWroughtIronEdgeChart.ofs" "TradeFoundryWroughtIronEdge.fs"
		;
connectAttr "TradeFoundryWroughtIronEdge.ocr" "TradeFoundryWroughtIronEdgeGauge.v"
		;
connectAttr "TradeFoundryWroughtIronPores0.o" "TradeFoundryWroughtIronPores.i1[0]"
		;
connectAttr "TradeFoundryWroughtIronPores1.o" "TradeFoundryWroughtIronPores.i1[1]"
		;
connectAttr "TradeFoundryWroughtIronPores2.o" "TradeFoundryWroughtIronPores.i1[2]"
		;
connectAttr "TradeFoundryWroughtIronBodyGauge.ocr" "TradeFoundryWroughtIronPores0.i1"
		;
connectAttr "TradeFoundryWroughtIronProcessGauge.ocr" "TradeFoundryWroughtIronPores1.i1"
		;
connectAttr "TradeFoundryWroughtIronInclusionGauge.ocr" "TradeFoundryWroughtIronPores2.i1"
		;
connectAttr "TradeFoundryWroughtIronBodyGauge.ocr" "TradeFoundryWroughtIronRay.c1r"
		;
connectAttr "TradeFoundryWroughtIronProcessGauge.ocr" "TradeFoundryWroughtIronRay.c2r"
		;
connectAttr "TradeFoundryWroughtIronInclusionGauge.ocr" "TradeFoundryWroughtIronRay.b"
		;
connectAttr "TradeFoundryWroughtIronGrain.ocr" "TradeFoundryWroughtIronContact.c1r"
		;
connectAttr "TradeFoundryWroughtIronEdgeGauge.ocr" "TradeFoundryWroughtIronContact.c2r"
		;
connectAttr "TradeFoundryWroughtIronProcessGauge.ocr" "TradeFoundryWroughtIronContact.b"
		;
connectAttr "TradeFoundryWroughtIronBearing0.o" "TradeFoundryWroughtIronBearing.i1[0]"
		;
connectAttr "TradeFoundryWroughtIronBearing1.o" "TradeFoundryWroughtIronBearing.i1[1]"
		;
connectAttr "TradeFoundryWroughtIronBearing2.o" "TradeFoundryWroughtIronBearing.i1[2]"
		;
connectAttr "TradeFoundryWroughtIronBearing3.o" "TradeFoundryWroughtIronBearing.i1[3]"
		;
connectAttr "TradeFoundryWroughtIronPores.o1" "TradeFoundryWroughtIronBearing0.i1"
		;
connectAttr "TradeFoundryWroughtIronContact.opr" "TradeFoundryWroughtIronBearing1.i1"
		;
connectAttr "TradeFoundryWroughtIronEdgeGauge.ocr" "TradeFoundryWroughtIronBearing2.i1"
		;
connectAttr "TradeFoundryWroughtIronInclusionGauge.ocr" "TradeFoundryWroughtIronBearing3.i1"
		;
connectAttr "TradeFoundryWroughtIronProfile0.o" "TradeFoundryWroughtIronProfile.i1[0]"
		;
connectAttr "TradeFoundryWroughtIronProfile1.o" "TradeFoundryWroughtIronProfile.i1[1]"
		;
connectAttr "TradeFoundryWroughtIronProfile2.o" "TradeFoundryWroughtIronProfile.i1[2]"
		;
connectAttr "TradeFoundryWroughtIronPores.o1" "TradeFoundryWroughtIronProfile0.i1"
		;
connectAttr "TradeFoundryWroughtIronContact.opr" "TradeFoundryWroughtIronProfile1.i1"
		;
connectAttr "TradeFoundryWroughtIronGrain.ocr" "TradeFoundryWroughtIronProfile2.i1"
		;
connectAttr "TradeFoundryWroughtIronBodyColour0.o" "TradeFoundryWroughtIronBodyColour.i1[0]"
		;
connectAttr "TradeFoundryWroughtIronBodyColour1.o" "TradeFoundryWroughtIronBodyColour.i1[1]"
		;
connectAttr "TradeFoundryWroughtIronBodyColour2.o" "TradeFoundryWroughtIronBodyColour.i1[2]"
		;
connectAttr "TradeFoundryWroughtIronBodyColour3.o" "TradeFoundryWroughtIronBodyColour.i1[3]"
		;
connectAttr "TradeFoundryWroughtIronRay.opr" "TradeFoundryWroughtIronBodyColour0.i1"
		;
connectAttr "TradeFoundryWroughtIronProcessGauge.ocr" "TradeFoundryWroughtIronBodyColour1.i1"
		;
connectAttr "TradeFoundryWroughtIronContact.opr" "TradeFoundryWroughtIronBodyColour2.i1"
		;
connectAttr "TradeFoundryWroughtIronEdgeGauge.ocr" "TradeFoundryWroughtIronBodyColour3.i1"
		;
connectAttr "TradeFoundryWroughtIronBodyColour.o1" "TradeFoundryWroughtIronPigment.v"
		;
connectAttr "TradeFoundryWroughtIronBearing.o1" "TradeFoundryWroughtIronScatter.v"
		;
connectAttr "TradeFoundryWroughtIronPigment.oc" "TradeFoundryWroughtIron.base_color"
		;
connectAttr "TradeFoundryWroughtIronScatter.ocr" "TradeFoundryWroughtIron.specular_roughness"
		;
connectAttr "TradeFoundryWroughtIronStrike.o" "TradeFoundryWroughtIron.n";
connectAttr "TradeFoundryWroughtIronProfile.o1" "TradeFoundryWroughtIronStrike.bv"
		;
connectAttr "TradeFoundryWroughtIron.out" "TradeFoundryWroughtIronSG.ss";
connectAttr "TradeFoundryWroughtIronBenchShape.iog" "TradeFoundryWroughtIronSG.dsm"
		 -na;
connectAttr "TradeFoundryWroughtIronSG.msg" "materialInfo1.sg";
connectAttr "TradeFoundryWroughtIronProfile.o1" "TradeFoundryWroughtIronReading.i1x"
		;
connectAttr "TradeFoundryWroughtIronScatter.ocr" "TradeFoundryWroughtIronReading.i1y"
		;
connectAttr "TradeFoundryMildSteelBodyChart.o" "TradeFoundryMildSteelBody.uv";
connectAttr "TradeFoundryMildSteelBodyChart.ofs" "TradeFoundryMildSteelBody.fs";
connectAttr "TradeFoundryMildSteelBody.ocr" "TradeFoundryMildSteelBodyGauge.v";
connectAttr "TradeFoundryMildSteelProcessLayout.o" "TradeFoundryMildSteelProcess.uv"
		;
connectAttr "TradeFoundryMildSteelProcessLayout.ofs" "TradeFoundryMildSteelProcess.fs"
		;
connectAttr "TradeFoundryMildSteelInclusionChart.o" "TradeFoundryMildSteelInclusion.uv"
		;
connectAttr "TradeFoundryMildSteelInclusionChart.ofs" "TradeFoundryMildSteelInclusion.fs"
		;
connectAttr "TradeFoundryMildSteelInclusion.ocr" "TradeFoundryMildSteelInclusionGauge.v"
		;
connectAttr "TradeFoundryMildSteelGrainLayout.o" "TradeFoundryMildSteelGrain.uv"
		;
connectAttr "TradeFoundryMildSteelGrainLayout.ofs" "TradeFoundryMildSteelGrain.fs"
		;
connectAttr "TradeFoundryMildSteelEdgeChart.o" "TradeFoundryMildSteelEdge.uv";
connectAttr "TradeFoundryMildSteelEdgeChart.ofs" "TradeFoundryMildSteelEdge.fs";
connectAttr "TradeFoundryMildSteelEdge.ocr" "TradeFoundryMildSteelEdgeGauge.v";
connectAttr "TradeFoundryMildSteelDraw0.o" "TradeFoundryMildSteelDraw.i1[0]";
connectAttr "TradeFoundryMildSteelDraw1.o" "TradeFoundryMildSteelDraw.i1[1]";
connectAttr "TradeFoundryMildSteelProcess.ocr" "TradeFoundryMildSteelDraw0.i1";
connectAttr "TradeFoundryMildSteelBodyGauge.ocr" "TradeFoundryMildSteelDraw1.i1"
		;
connectAttr "TradeFoundryMildSteelDraw.o1" "TradeFoundryMildSteelRoller.c1r";
connectAttr "TradeFoundryMildSteelInclusionGauge.ocr" "TradeFoundryMildSteelRoller.c2r"
		;
connectAttr "TradeFoundryMildSteelBodyGauge.ocr" "TradeFoundryMildSteelRoller.b"
		;
connectAttr "TradeFoundryMildSteelRibbon0.o" "TradeFoundryMildSteelRibbon.i1[0]"
		;
connectAttr "TradeFoundryMildSteelRibbon1.o" "TradeFoundryMildSteelRibbon.i1[1]"
		;
connectAttr "TradeFoundryMildSteelRibbon2.o" "TradeFoundryMildSteelRibbon.i1[2]"
		;
connectAttr "TradeFoundryMildSteelBodyGauge.ocr" "TradeFoundryMildSteelRibbon0.i1"
		;
connectAttr "TradeFoundryMildSteelDraw.o1" "TradeFoundryMildSteelRibbon1.i1";
connectAttr "TradeFoundryMildSteelInclusionGauge.ocr" "TradeFoundryMildSteelRibbon2.i1"
		;
connectAttr "TradeFoundryMildSteelGrain.ocr" "TradeFoundryMildSteelContact.c1r";
connectAttr "TradeFoundryMildSteelEdgeGauge.ocr" "TradeFoundryMildSteelContact.c2r"
		;
connectAttr "TradeFoundryMildSteelProcess.ocr" "TradeFoundryMildSteelContact.b";
connectAttr "TradeFoundryMildSteelBearing0.o" "TradeFoundryMildSteelBearing.i1[0]"
		;
connectAttr "TradeFoundryMildSteelBearing1.o" "TradeFoundryMildSteelBearing.i1[1]"
		;
connectAttr "TradeFoundryMildSteelBearing2.o" "TradeFoundryMildSteelBearing.i1[2]"
		;
connectAttr "TradeFoundryMildSteelBearing3.o" "TradeFoundryMildSteelBearing.i1[3]"
		;
connectAttr "TradeFoundryMildSteelRoller.opr" "TradeFoundryMildSteelBearing0.i1"
		;
connectAttr "TradeFoundryMildSteelContact.opr" "TradeFoundryMildSteelBearing1.i1"
		;
connectAttr "TradeFoundryMildSteelEdgeGauge.ocr" "TradeFoundryMildSteelBearing2.i1"
		;
connectAttr "TradeFoundryMildSteelInclusionGauge.ocr" "TradeFoundryMildSteelBearing3.i1"
		;
connectAttr "TradeFoundryMildSteelProfile0.o" "TradeFoundryMildSteelProfile.i1[0]"
		;
connectAttr "TradeFoundryMildSteelProfile1.o" "TradeFoundryMildSteelProfile.i1[1]"
		;
connectAttr "TradeFoundryMildSteelProfile2.o" "TradeFoundryMildSteelProfile.i1[2]"
		;
connectAttr "TradeFoundryMildSteelRoller.opr" "TradeFoundryMildSteelProfile0.i1"
		;
connectAttr "TradeFoundryMildSteelContact.opr" "TradeFoundryMildSteelProfile1.i1"
		;
connectAttr "TradeFoundryMildSteelGrain.ocr" "TradeFoundryMildSteelProfile2.i1";
connectAttr "TradeFoundryMildSteelBodyColour0.o" "TradeFoundryMildSteelBodyColour.i1[0]"
		;
connectAttr "TradeFoundryMildSteelBodyColour1.o" "TradeFoundryMildSteelBodyColour.i1[1]"
		;
connectAttr "TradeFoundryMildSteelBodyColour2.o" "TradeFoundryMildSteelBodyColour.i1[2]"
		;
connectAttr "TradeFoundryMildSteelBodyColour3.o" "TradeFoundryMildSteelBodyColour.i1[3]"
		;
connectAttr "TradeFoundryMildSteelRibbon.o1" "TradeFoundryMildSteelBodyColour0.i1"
		;
connectAttr "TradeFoundryMildSteelProcess.ocr" "TradeFoundryMildSteelBodyColour1.i1"
		;
connectAttr "TradeFoundryMildSteelContact.opr" "TradeFoundryMildSteelBodyColour2.i1"
		;
connectAttr "TradeFoundryMildSteelEdgeGauge.ocr" "TradeFoundryMildSteelBodyColour3.i1"
		;
connectAttr "TradeFoundryMildSteelBodyColour.o1" "TradeFoundryMildSteelPigment.v"
		;
connectAttr "TradeFoundryMildSteelBearing.o1" "TradeFoundryMildSteelScatter.v";
connectAttr "TradeFoundryMildSteelPigment.oc" "TradeFoundryMildSteel.base_color"
		;
connectAttr "TradeFoundryMildSteelScatter.ocr" "TradeFoundryMildSteel.specular_roughness"
		;
connectAttr "TradeFoundryMildSteelStrike.o" "TradeFoundryMildSteel.n";
connectAttr "TradeFoundryMildSteelProfile.o1" "TradeFoundryMildSteelStrike.bv";
connectAttr "TradeFoundryMildSteel.out" "TradeFoundryMildSteelSG.ss";
connectAttr "TradeFoundryMildSteelBenchShape.iog" "TradeFoundryMildSteelSG.dsm" 
		-na;
connectAttr "TradeFoundryMildSteelSG.msg" "materialInfo2.sg";
connectAttr "TradeFoundryMildSteelProfile.o1" "TradeFoundryMildSteelReading.i1x"
		;
connectAttr "TradeFoundryMildSteelScatter.ocr" "TradeFoundryMildSteelReading.i1y"
		;
connectAttr "TradeFoundryCrucibleSteelBodyLayout.o" "TradeFoundryCrucibleSteelBody.uv"
		;
connectAttr "TradeFoundryCrucibleSteelBodyLayout.ofs" "TradeFoundryCrucibleSteelBody.fs"
		;
connectAttr "TradeFoundryCrucibleSteelProcessLayout.o" "TradeFoundryCrucibleSteelProcess.uv"
		;
connectAttr "TradeFoundryCrucibleSteelProcessLayout.ofs" "TradeFoundryCrucibleSteelProcess.fs"
		;
connectAttr "TradeFoundryCrucibleSteelInclusionChart.o" "TradeFoundryCrucibleSteelInclusion.uv"
		;
connectAttr "TradeFoundryCrucibleSteelInclusionChart.ofs" "TradeFoundryCrucibleSteelInclusion.fs"
		;
connectAttr "TradeFoundryCrucibleSteelInclusion.ocr" "TradeFoundryCrucibleSteelInclusionGauge.v"
		;
connectAttr "TradeFoundryCrucibleSteelGrainLayout.o" "TradeFoundryCrucibleSteelGrain.uv"
		;
connectAttr "TradeFoundryCrucibleSteelGrainLayout.ofs" "TradeFoundryCrucibleSteelGrain.fs"
		;
connectAttr "TradeFoundryCrucibleSteelEdgeLayout.o" "TradeFoundryCrucibleSteelEdge.uv"
		;
connectAttr "TradeFoundryCrucibleSteelEdgeLayout.ofs" "TradeFoundryCrucibleSteelEdge.fs"
		;
connectAttr "TradeFoundryCrucibleSteelProcess.ocr" "TradeFoundryCrucibleSteelPolisher.v"
		;
connectAttr "TradeFoundryCrucibleSteelFacet0.o" "TradeFoundryCrucibleSteelFacet.i1[0]"
		;
connectAttr "TradeFoundryCrucibleSteelFacet1.o" "TradeFoundryCrucibleSteelFacet.i1[1]"
		;
connectAttr "TradeFoundryCrucibleSteelFacet2.o" "TradeFoundryCrucibleSteelFacet.i1[2]"
		;
connectAttr "TradeFoundryCrucibleSteelBody.ocr" "TradeFoundryCrucibleSteelFacet0.i1"
		;
connectAttr "TradeFoundryCrucibleSteelPolisher.ocr" "TradeFoundryCrucibleSteelFacet1.i1"
		;
connectAttr "TradeFoundryCrucibleSteelInclusionGauge.ocr" "TradeFoundryCrucibleSteelFacet2.i1"
		;
connectAttr "TradeFoundryCrucibleSteelPolisher.ocr" "TradeFoundryCrucibleSteelGleam.c1r"
		;
connectAttr "TradeFoundryCrucibleSteelInclusionGauge.ocr" "TradeFoundryCrucibleSteelGleam.c2r"
		;
connectAttr "TradeFoundryCrucibleSteelBody.ocr" "TradeFoundryCrucibleSteelGleam.b"
		;
connectAttr "TradeFoundryCrucibleSteelGrain.ocr" "TradeFoundryCrucibleSteelContact.c1r"
		;
connectAttr "TradeFoundryCrucibleSteelEdge.ocr" "TradeFoundryCrucibleSteelContact.c2r"
		;
connectAttr "TradeFoundryCrucibleSteelProcess.ocr" "TradeFoundryCrucibleSteelContact.b"
		;
connectAttr "TradeFoundryCrucibleSteelBearing0.o" "TradeFoundryCrucibleSteelBearing.i1[0]"
		;
connectAttr "TradeFoundryCrucibleSteelBearing1.o" "TradeFoundryCrucibleSteelBearing.i1[1]"
		;
connectAttr "TradeFoundryCrucibleSteelBearing2.o" "TradeFoundryCrucibleSteelBearing.i1[2]"
		;
connectAttr "TradeFoundryCrucibleSteelBearing3.o" "TradeFoundryCrucibleSteelBearing.i1[3]"
		;
connectAttr "TradeFoundryCrucibleSteelFacet.o1" "TradeFoundryCrucibleSteelBearing0.i1"
		;
connectAttr "TradeFoundryCrucibleSteelContact.opr" "TradeFoundryCrucibleSteelBearing1.i1"
		;
connectAttr "TradeFoundryCrucibleSteelEdge.ocr" "TradeFoundryCrucibleSteelBearing2.i1"
		;
connectAttr "TradeFoundryCrucibleSteelInclusionGauge.ocr" "TradeFoundryCrucibleSteelBearing3.i1"
		;
connectAttr "TradeFoundryCrucibleSteelProfile0.o" "TradeFoundryCrucibleSteelProfile.i1[0]"
		;
connectAttr "TradeFoundryCrucibleSteelProfile1.o" "TradeFoundryCrucibleSteelProfile.i1[1]"
		;
connectAttr "TradeFoundryCrucibleSteelProfile2.o" "TradeFoundryCrucibleSteelProfile.i1[2]"
		;
connectAttr "TradeFoundryCrucibleSteelFacet.o1" "TradeFoundryCrucibleSteelProfile0.i1"
		;
connectAttr "TradeFoundryCrucibleSteelContact.opr" "TradeFoundryCrucibleSteelProfile1.i1"
		;
connectAttr "TradeFoundryCrucibleSteelGrain.ocr" "TradeFoundryCrucibleSteelProfile2.i1"
		;
connectAttr "TradeFoundryCrucibleSteelBodyColour0.o" "TradeFoundryCrucibleSteelBodyColour.i1[0]"
		;
connectAttr "TradeFoundryCrucibleSteelBodyColour1.o" "TradeFoundryCrucibleSteelBodyColour.i1[1]"
		;
connectAttr "TradeFoundryCrucibleSteelBodyColour2.o" "TradeFoundryCrucibleSteelBodyColour.i1[2]"
		;
connectAttr "TradeFoundryCrucibleSteelBodyColour3.o" "TradeFoundryCrucibleSteelBodyColour.i1[3]"
		;
connectAttr "TradeFoundryCrucibleSteelGleam.opr" "TradeFoundryCrucibleSteelBodyColour0.i1"
		;
connectAttr "TradeFoundryCrucibleSteelProcess.ocr" "TradeFoundryCrucibleSteelBodyColour1.i1"
		;
connectAttr "TradeFoundryCrucibleSteelContact.opr" "TradeFoundryCrucibleSteelBodyColour2.i1"
		;
connectAttr "TradeFoundryCrucibleSteelEdge.ocr" "TradeFoundryCrucibleSteelBodyColour3.i1"
		;
connectAttr "TradeFoundryCrucibleSteelBodyColour.o1" "TradeFoundryCrucibleSteelPigment.v"
		;
connectAttr "TradeFoundryCrucibleSteelBearing.o1" "TradeFoundryCrucibleSteelScatter.v"
		;
connectAttr "TradeFoundryCrucibleSteelPigment.oc" "TradeFoundryCrucibleSteel.base_color"
		;
connectAttr "TradeFoundryCrucibleSteelScatter.ocr" "TradeFoundryCrucibleSteel.specular_roughness"
		;
connectAttr "TradeFoundryCrucibleSteelStrike.o" "TradeFoundryCrucibleSteel.n";
connectAttr "TradeFoundryCrucibleSteelProfile.o1" "TradeFoundryCrucibleSteelStrike.bv"
		;
connectAttr "TradeFoundryCrucibleSteel.out" "TradeFoundryCrucibleSteelSG.ss";
connectAttr "TradeFoundryCrucibleSteelBenchShape.iog" "TradeFoundryCrucibleSteelSG.dsm"
		 -na;
connectAttr "TradeFoundryCrucibleSteelSG.msg" "materialInfo3.sg";
connectAttr "TradeFoundryCrucibleSteelProfile.o1" "TradeFoundryCrucibleSteelReading.i1x"
		;
connectAttr "TradeFoundryCrucibleSteelScatter.ocr" "TradeFoundryCrucibleSteelReading.i1y"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyChart.o" "TradeFoundryHardenedSpringSteelBody.uv"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyChart.ofs" "TradeFoundryHardenedSpringSteelBody.fs"
		;
connectAttr "TradeFoundryHardenedSpringSteelBody.ocr" "TradeFoundryHardenedSpringSteelBodyGauge.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessChart.o" "TradeFoundryHardenedSpringSteelProcess.uv"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessChart.ofs" "TradeFoundryHardenedSpringSteelProcess.fs"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcess.ocr" "TradeFoundryHardenedSpringSteelProcessGauge.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusionChart.o" "TradeFoundryHardenedSpringSteelInclusion.uv"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusionChart.ofs" "TradeFoundryHardenedSpringSteelInclusion.fs"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusion.ocr" "TradeFoundryHardenedSpringSteelInclusionGauge.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelGrainLayout.o" "TradeFoundryHardenedSpringSteelGrain.uv"
		;
connectAttr "TradeFoundryHardenedSpringSteelGrainLayout.ofs" "TradeFoundryHardenedSpringSteelGrain.fs"
		;
connectAttr "TradeFoundryHardenedSpringSteelEdgeLayout.o" "TradeFoundryHardenedSpringSteelEdge.uv"
		;
connectAttr "TradeFoundryHardenedSpringSteelEdgeLayout.ofs" "TradeFoundryHardenedSpringSteelEdge.fs"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessGauge.ocr" "TradeFoundryHardenedSpringSteelCover.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat0.o" "TradeFoundryHardenedSpringSteelRaisedCoat.i1[0]"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat1.o" "TradeFoundryHardenedSpringSteelRaisedCoat.i1[1]"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat2.o" "TradeFoundryHardenedSpringSteelRaisedCoat.i1[2]"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat3.o" "TradeFoundryHardenedSpringSteelRaisedCoat.i1[3]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyGauge.ocr" "TradeFoundryHardenedSpringSteelRaisedCoat0.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessGauge.ocr" "TradeFoundryHardenedSpringSteelRaisedCoat1.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusionGauge.ocr" "TradeFoundryHardenedSpringSteelRaisedCoat2.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelCover.ocr" "TradeFoundryHardenedSpringSteelRaisedCoat3.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusionGauge.ocr" "TradeFoundryHardenedSpringSteelGround.c1r"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyGauge.ocr" "TradeFoundryHardenedSpringSteelGround.c2r"
		;
connectAttr "TradeFoundryHardenedSpringSteelCover.ocr" "TradeFoundryHardenedSpringSteelGround.b"
		;
connectAttr "TradeFoundryHardenedSpringSteelGrain.ocr" "TradeFoundryHardenedSpringSteelContact.c1r"
		;
connectAttr "TradeFoundryHardenedSpringSteelEdge.ocr" "TradeFoundryHardenedSpringSteelContact.c2r"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessGauge.ocr" "TradeFoundryHardenedSpringSteelContact.b"
		;
connectAttr "TradeFoundryHardenedSpringSteelBearing0.o" "TradeFoundryHardenedSpringSteelBearing.i1[0]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBearing1.o" "TradeFoundryHardenedSpringSteelBearing.i1[1]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBearing2.o" "TradeFoundryHardenedSpringSteelBearing.i1[2]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBearing3.o" "TradeFoundryHardenedSpringSteelBearing.i1[3]"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat.o1" "TradeFoundryHardenedSpringSteelBearing0.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelContact.opr" "TradeFoundryHardenedSpringSteelBearing1.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelEdge.ocr" "TradeFoundryHardenedSpringSteelBearing2.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelInclusionGauge.ocr" "TradeFoundryHardenedSpringSteelBearing3.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelProfile0.o" "TradeFoundryHardenedSpringSteelProfile.i1[0]"
		;
connectAttr "TradeFoundryHardenedSpringSteelProfile1.o" "TradeFoundryHardenedSpringSteelProfile.i1[1]"
		;
connectAttr "TradeFoundryHardenedSpringSteelProfile2.o" "TradeFoundryHardenedSpringSteelProfile.i1[2]"
		;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat.o1" "TradeFoundryHardenedSpringSteelProfile0.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelContact.opr" "TradeFoundryHardenedSpringSteelProfile1.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelGrain.ocr" "TradeFoundryHardenedSpringSteelProfile2.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour0.o" "TradeFoundryHardenedSpringSteelBodyColour.i1[0]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour1.o" "TradeFoundryHardenedSpringSteelBodyColour.i1[1]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour2.o" "TradeFoundryHardenedSpringSteelBodyColour.i1[2]"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour3.o" "TradeFoundryHardenedSpringSteelBodyColour.i1[3]"
		;
connectAttr "TradeFoundryHardenedSpringSteelGround.opr" "TradeFoundryHardenedSpringSteelBodyColour0.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelProcessGauge.ocr" "TradeFoundryHardenedSpringSteelBodyColour1.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelContact.opr" "TradeFoundryHardenedSpringSteelBodyColour2.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelEdge.ocr" "TradeFoundryHardenedSpringSteelBodyColour3.i1"
		;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour.o1" "TradeFoundryHardenedSpringSteelPigment.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelBearing.o1" "TradeFoundryHardenedSpringSteelScatter.v"
		;
connectAttr "TradeFoundryHardenedSpringSteelPigment.oc" "TradeFoundryHardenedSpringSteel.base_color"
		;
connectAttr "TradeFoundryHardenedSpringSteelScatter.ocr" "TradeFoundryHardenedSpringSteel.specular_roughness"
		;
connectAttr "TradeFoundryHardenedSpringSteelStrike.o" "TradeFoundryHardenedSpringSteel.n"
		;
connectAttr "TradeFoundryHardenedSpringSteelProfile.o1" "TradeFoundryHardenedSpringSteelStrike.bv"
		;
connectAttr "TradeFoundryHardenedSpringSteel.out" "TradeFoundryHardenedSpringSteelSG.ss"
		;
connectAttr "TradeFoundryHardenedSpringSteelBenchShape.iog" "TradeFoundryHardenedSpringSteelSG.dsm"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelSG.msg" "materialInfo4.sg";
connectAttr "TradeFoundryHardenedSpringSteelProfile.o1" "TradeFoundryHardenedSpringSteelReading.i1x"
		;
connectAttr "TradeFoundryHardenedSpringSteelScatter.ocr" "TradeFoundryHardenedSpringSteelReading.i1y"
		;
connectAttr "TradeFoundryGalvanisedIronBodyChart.o" "TradeFoundryGalvanisedIronBody.uv"
		;
connectAttr "TradeFoundryGalvanisedIronBodyChart.ofs" "TradeFoundryGalvanisedIronBody.fs"
		;
connectAttr "TradeFoundryGalvanisedIronBody.ocr" "TradeFoundryGalvanisedIronBodyGauge.v"
		;
connectAttr "TradeFoundryGalvanisedIronProcessChart.o" "TradeFoundryGalvanisedIronProcess.uv"
		;
connectAttr "TradeFoundryGalvanisedIronProcessChart.ofs" "TradeFoundryGalvanisedIronProcess.fs"
		;
connectAttr "TradeFoundryGalvanisedIronProcess.ocr" "TradeFoundryGalvanisedIronProcessGauge.v"
		;
connectAttr "TradeFoundryGalvanisedIronInclusionChart.o" "TradeFoundryGalvanisedIronInclusion.uv"
		;
connectAttr "TradeFoundryGalvanisedIronInclusionChart.ofs" "TradeFoundryGalvanisedIronInclusion.fs"
		;
connectAttr "TradeFoundryGalvanisedIronInclusion.ocr" "TradeFoundryGalvanisedIronInclusionGauge.v"
		;
connectAttr "TradeFoundryGalvanisedIronGrainLayout.o" "TradeFoundryGalvanisedIronGrain.uv"
		;
connectAttr "TradeFoundryGalvanisedIronGrainLayout.ofs" "TradeFoundryGalvanisedIronGrain.fs"
		;
connectAttr "TradeFoundryGalvanisedIronEdgeChart.o" "TradeFoundryGalvanisedIronEdge.uv"
		;
connectAttr "TradeFoundryGalvanisedIronEdgeChart.ofs" "TradeFoundryGalvanisedIronEdge.fs"
		;
connectAttr "TradeFoundryGalvanisedIronEdge.ocr" "TradeFoundryGalvanisedIronEdgeGauge.v"
		;
connectAttr "TradeFoundryGalvanisedIronInclusionGauge.ocr" "TradeFoundryGalvanisedIronPlatelet.v"
		;
connectAttr "TradeFoundryGalvanisedIronPlatelet.ocr" "TradeFoundryGalvanisedIronFlakes.c1r"
		;
connectAttr "TradeFoundryGalvanisedIronBodyGauge.ocr" "TradeFoundryGalvanisedIronFlakes.c2r"
		;
connectAttr "TradeFoundryGalvanisedIronProcessGauge.ocr" "TradeFoundryGalvanisedIronFlakes.b"
		;
connectAttr "TradeFoundryGalvanisedIronSpecimen0.o" "TradeFoundryGalvanisedIronSpecimen.i1[0]"
		;
connectAttr "TradeFoundryGalvanisedIronSpecimen1.o" "TradeFoundryGalvanisedIronSpecimen.i1[1]"
		;
connectAttr "TradeFoundryGalvanisedIronSpecimen2.o" "TradeFoundryGalvanisedIronSpecimen.i1[2]"
		;
connectAttr "TradeFoundryGalvanisedIronPlatelet.ocr" "TradeFoundryGalvanisedIronSpecimen0.i1"
		;
connectAttr "TradeFoundryGalvanisedIronBodyGauge.ocr" "TradeFoundryGalvanisedIronSpecimen1.i1"
		;
connectAttr "TradeFoundryGalvanisedIronProcessGauge.ocr" "TradeFoundryGalvanisedIronSpecimen2.i1"
		;
connectAttr "TradeFoundryGalvanisedIronGrain.ocr" "TradeFoundryGalvanisedIronContact.c1r"
		;
connectAttr "TradeFoundryGalvanisedIronEdgeGauge.ocr" "TradeFoundryGalvanisedIronContact.c2r"
		;
connectAttr "TradeFoundryGalvanisedIronProcessGauge.ocr" "TradeFoundryGalvanisedIronContact.b"
		;
connectAttr "TradeFoundryGalvanisedIronBearing0.o" "TradeFoundryGalvanisedIronBearing.i1[0]"
		;
connectAttr "TradeFoundryGalvanisedIronBearing1.o" "TradeFoundryGalvanisedIronBearing.i1[1]"
		;
connectAttr "TradeFoundryGalvanisedIronBearing2.o" "TradeFoundryGalvanisedIronBearing.i1[2]"
		;
connectAttr "TradeFoundryGalvanisedIronBearing3.o" "TradeFoundryGalvanisedIronBearing.i1[3]"
		;
connectAttr "TradeFoundryGalvanisedIronFlakes.opr" "TradeFoundryGalvanisedIronBearing0.i1"
		;
connectAttr "TradeFoundryGalvanisedIronContact.opr" "TradeFoundryGalvanisedIronBearing1.i1"
		;
connectAttr "TradeFoundryGalvanisedIronEdgeGauge.ocr" "TradeFoundryGalvanisedIronBearing2.i1"
		;
connectAttr "TradeFoundryGalvanisedIronInclusionGauge.ocr" "TradeFoundryGalvanisedIronBearing3.i1"
		;
connectAttr "TradeFoundryGalvanisedIronProfile0.o" "TradeFoundryGalvanisedIronProfile.i1[0]"
		;
connectAttr "TradeFoundryGalvanisedIronProfile1.o" "TradeFoundryGalvanisedIronProfile.i1[1]"
		;
connectAttr "TradeFoundryGalvanisedIronProfile2.o" "TradeFoundryGalvanisedIronProfile.i1[2]"
		;
connectAttr "TradeFoundryGalvanisedIronFlakes.opr" "TradeFoundryGalvanisedIronProfile0.i1"
		;
connectAttr "TradeFoundryGalvanisedIronContact.opr" "TradeFoundryGalvanisedIronProfile1.i1"
		;
connectAttr "TradeFoundryGalvanisedIronGrain.ocr" "TradeFoundryGalvanisedIronProfile2.i1"
		;
connectAttr "TradeFoundryGalvanisedIronBodyColour0.o" "TradeFoundryGalvanisedIronBodyColour.i1[0]"
		;
connectAttr "TradeFoundryGalvanisedIronBodyColour1.o" "TradeFoundryGalvanisedIronBodyColour.i1[1]"
		;
connectAttr "TradeFoundryGalvanisedIronBodyColour2.o" "TradeFoundryGalvanisedIronBodyColour.i1[2]"
		;
connectAttr "TradeFoundryGalvanisedIronBodyColour3.o" "TradeFoundryGalvanisedIronBodyColour.i1[3]"
		;
connectAttr "TradeFoundryGalvanisedIronSpecimen.o1" "TradeFoundryGalvanisedIronBodyColour0.i1"
		;
connectAttr "TradeFoundryGalvanisedIronProcessGauge.ocr" "TradeFoundryGalvanisedIronBodyColour1.i1"
		;
connectAttr "TradeFoundryGalvanisedIronContact.opr" "TradeFoundryGalvanisedIronBodyColour2.i1"
		;
connectAttr "TradeFoundryGalvanisedIronEdgeGauge.ocr" "TradeFoundryGalvanisedIronBodyColour3.i1"
		;
connectAttr "TradeFoundryGalvanisedIronBodyColour.o1" "TradeFoundryGalvanisedIronPigment.v"
		;
connectAttr "TradeFoundryGalvanisedIronBearing.o1" "TradeFoundryGalvanisedIronScatter.v"
		;
connectAttr "TradeFoundryGalvanisedIronPigment.oc" "TradeFoundryGalvanisedIron.base_color"
		;
connectAttr "TradeFoundryGalvanisedIronScatter.ocr" "TradeFoundryGalvanisedIron.specular_roughness"
		;
connectAttr "TradeFoundryGalvanisedIronStrike.o" "TradeFoundryGalvanisedIron.n";
connectAttr "TradeFoundryGalvanisedIronProfile.o1" "TradeFoundryGalvanisedIronStrike.bv"
		;
connectAttr "TradeFoundryGalvanisedIron.out" "TradeFoundryGalvanisedIronSG.ss";
connectAttr "TradeFoundryGalvanisedIronBenchShape.iog" "TradeFoundryGalvanisedIronSG.dsm"
		 -na;
connectAttr "TradeFoundryGalvanisedIronSG.msg" "materialInfo5.sg";
connectAttr "TradeFoundryGalvanisedIronProfile.o1" "TradeFoundryGalvanisedIronReading.i1x"
		;
connectAttr "TradeFoundryGalvanisedIronScatter.ocr" "TradeFoundryGalvanisedIronReading.i1y"
		;
connectAttr "TradeFoundryTinplateBodyLayout.o" "TradeFoundryTinplateBody.uv";
connectAttr "TradeFoundryTinplateBodyLayout.ofs" "TradeFoundryTinplateBody.fs";
connectAttr "TradeFoundryTinplateProcessChart.o" "TradeFoundryTinplateProcess.uv"
		;
connectAttr "TradeFoundryTinplateProcessChart.ofs" "TradeFoundryTinplateProcess.fs"
		;
connectAttr "TradeFoundryTinplateProcess.ocr" "TradeFoundryTinplateProcessGauge.v"
		;
connectAttr "TradeFoundryTinplateInclusionChart.o" "TradeFoundryTinplateInclusion.uv"
		;
connectAttr "TradeFoundryTinplateInclusionChart.ofs" "TradeFoundryTinplateInclusion.fs"
		;
connectAttr "TradeFoundryTinplateInclusion.ocr" "TradeFoundryTinplateInclusionGauge.v"
		;
connectAttr "TradeFoundryTinplateGrainLayout.o" "TradeFoundryTinplateGrain.uv";
connectAttr "TradeFoundryTinplateGrainLayout.ofs" "TradeFoundryTinplateGrain.fs"
		;
connectAttr "TradeFoundryTinplateEdgeChart.o" "TradeFoundryTinplateEdge.uv";
connectAttr "TradeFoundryTinplateEdgeChart.ofs" "TradeFoundryTinplateEdge.fs";
connectAttr "TradeFoundryTinplateEdge.ocr" "TradeFoundryTinplateEdgeGauge.v";
connectAttr "TradeFoundryTinplateProcessGauge.ocr" "TradeFoundryTinplateCover.v"
		;
connectAttr "TradeFoundryTinplateRaisedCoat0.o" "TradeFoundryTinplateRaisedCoat.i1[0]"
		;
connectAttr "TradeFoundryTinplateRaisedCoat1.o" "TradeFoundryTinplateRaisedCoat.i1[1]"
		;
connectAttr "TradeFoundryTinplateRaisedCoat2.o" "TradeFoundryTinplateRaisedCoat.i1[2]"
		;
connectAttr "TradeFoundryTinplateRaisedCoat3.o" "TradeFoundryTinplateRaisedCoat.i1[3]"
		;
connectAttr "TradeFoundryTinplateBody.ocr" "TradeFoundryTinplateRaisedCoat0.i1";
connectAttr "TradeFoundryTinplateProcessGauge.ocr" "TradeFoundryTinplateRaisedCoat1.i1"
		;
connectAttr "TradeFoundryTinplateInclusionGauge.ocr" "TradeFoundryTinplateRaisedCoat2.i1"
		;
connectAttr "TradeFoundryTinplateCover.ocr" "TradeFoundryTinplateRaisedCoat3.i1"
		;
connectAttr "TradeFoundryTinplateInclusionGauge.ocr" "TradeFoundryTinplateGround.c1r"
		;
connectAttr "TradeFoundryTinplateBody.ocr" "TradeFoundryTinplateGround.c2r";
connectAttr "TradeFoundryTinplateCover.ocr" "TradeFoundryTinplateGround.b";
connectAttr "TradeFoundryTinplateGrain.ocr" "TradeFoundryTinplateContact.c1r";
connectAttr "TradeFoundryTinplateEdgeGauge.ocr" "TradeFoundryTinplateContact.c2r"
		;
connectAttr "TradeFoundryTinplateProcessGauge.ocr" "TradeFoundryTinplateContact.b"
		;
connectAttr "TradeFoundryTinplateBearing0.o" "TradeFoundryTinplateBearing.i1[0]"
		;
connectAttr "TradeFoundryTinplateBearing1.o" "TradeFoundryTinplateBearing.i1[1]"
		;
connectAttr "TradeFoundryTinplateBearing2.o" "TradeFoundryTinplateBearing.i1[2]"
		;
connectAttr "TradeFoundryTinplateBearing3.o" "TradeFoundryTinplateBearing.i1[3]"
		;
connectAttr "TradeFoundryTinplateRaisedCoat.o1" "TradeFoundryTinplateBearing0.i1"
		;
connectAttr "TradeFoundryTinplateContact.opr" "TradeFoundryTinplateBearing1.i1";
connectAttr "TradeFoundryTinplateEdgeGauge.ocr" "TradeFoundryTinplateBearing2.i1"
		;
connectAttr "TradeFoundryTinplateInclusionGauge.ocr" "TradeFoundryTinplateBearing3.i1"
		;
connectAttr "TradeFoundryTinplateProfile0.o" "TradeFoundryTinplateProfile.i1[0]"
		;
connectAttr "TradeFoundryTinplateProfile1.o" "TradeFoundryTinplateProfile.i1[1]"
		;
connectAttr "TradeFoundryTinplateProfile2.o" "TradeFoundryTinplateProfile.i1[2]"
		;
connectAttr "TradeFoundryTinplateRaisedCoat.o1" "TradeFoundryTinplateProfile0.i1"
		;
connectAttr "TradeFoundryTinplateContact.opr" "TradeFoundryTinplateProfile1.i1";
connectAttr "TradeFoundryTinplateGrain.ocr" "TradeFoundryTinplateProfile2.i1";
connectAttr "TradeFoundryTinplateBodyColour0.o" "TradeFoundryTinplateBodyColour.i1[0]"
		;
connectAttr "TradeFoundryTinplateBodyColour1.o" "TradeFoundryTinplateBodyColour.i1[1]"
		;
connectAttr "TradeFoundryTinplateBodyColour2.o" "TradeFoundryTinplateBodyColour.i1[2]"
		;
connectAttr "TradeFoundryTinplateBodyColour3.o" "TradeFoundryTinplateBodyColour.i1[3]"
		;
connectAttr "TradeFoundryTinplateGround.opr" "TradeFoundryTinplateBodyColour0.i1"
		;
connectAttr "TradeFoundryTinplateProcessGauge.ocr" "TradeFoundryTinplateBodyColour1.i1"
		;
connectAttr "TradeFoundryTinplateContact.opr" "TradeFoundryTinplateBodyColour2.i1"
		;
connectAttr "TradeFoundryTinplateEdgeGauge.ocr" "TradeFoundryTinplateBodyColour3.i1"
		;
connectAttr "TradeFoundryTinplateBodyColour.o1" "TradeFoundryTinplatePigment.v";
connectAttr "TradeFoundryTinplateBearing.o1" "TradeFoundryTinplateScatter.v";
connectAttr "TradeFoundryTinplatePigment.oc" "TradeFoundryTinplate.base_color";
connectAttr "TradeFoundryTinplateScatter.ocr" "TradeFoundryTinplate.specular_roughness"
		;
connectAttr "TradeFoundryTinplateStrike.o" "TradeFoundryTinplate.n";
connectAttr "TradeFoundryTinplateProfile.o1" "TradeFoundryTinplateStrike.bv";
connectAttr "TradeFoundryTinplate.out" "TradeFoundryTinplateSG.ss";
connectAttr "TradeFoundryTinplateBenchShape.iog" "TradeFoundryTinplateSG.dsm" -na
		;
connectAttr "TradeFoundryTinplateSG.msg" "materialInfo6.sg";
connectAttr "TradeFoundryTinplateProfile.o1" "TradeFoundryTinplateReading.i1x";
connectAttr "TradeFoundryTinplateScatter.ocr" "TradeFoundryTinplateReading.i1y";
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyLayout.o" "TradeFoundryCorrugatedGalvanisedSheetBody.uv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyLayout.ofs" "TradeFoundryCorrugatedGalvanisedSheetBody.fs"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcessLayout.o" "TradeFoundryCorrugatedGalvanisedSheetProcess.uv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcessLayout.ofs" "TradeFoundryCorrugatedGalvanisedSheetProcess.fs"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionChart.o" "TradeFoundryCorrugatedGalvanisedSheetInclusion.uv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionChart.ofs" "TradeFoundryCorrugatedGalvanisedSheetInclusion.fs"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusion.ocr" "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge.v"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrainLayout.o" "TradeFoundryCorrugatedGalvanisedSheetGrain.uv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrainLayout.ofs" "TradeFoundryCorrugatedGalvanisedSheetGrain.fs"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeChart.o" "TradeFoundryCorrugatedGalvanisedSheetEdge.uv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeChart.ofs" "TradeFoundryCorrugatedGalvanisedSheetEdge.fs"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdge.ocr" "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge.v"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBody.ocr" "TradeFoundryCorrugatedGalvanisedSheetPress.v"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression0.o" "TradeFoundryCorrugatedGalvanisedSheetImpression.i1[0]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression1.o" "TradeFoundryCorrugatedGalvanisedSheetImpression.i1[1]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression2.o" "TradeFoundryCorrugatedGalvanisedSheetImpression.i1[2]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBody.ocr" "TradeFoundryCorrugatedGalvanisedSheetImpression0.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcess.ocr" "TradeFoundryCorrugatedGalvanisedSheetImpression1.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetImpression2.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcess.ocr" "TradeFoundryCorrugatedGalvanisedSheetVent.c1r"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetVent.c2r"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetPress.ocr" "TradeFoundryCorrugatedGalvanisedSheetVent.b"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrain.ocr" "TradeFoundryCorrugatedGalvanisedSheetContact.c1r"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetContact.c2r"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcess.ocr" "TradeFoundryCorrugatedGalvanisedSheetContact.b"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing0.o" "TradeFoundryCorrugatedGalvanisedSheetBearing.i1[0]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing1.o" "TradeFoundryCorrugatedGalvanisedSheetBearing.i1[1]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing2.o" "TradeFoundryCorrugatedGalvanisedSheetBearing.i1[2]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing3.o" "TradeFoundryCorrugatedGalvanisedSheetBearing.i1[3]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression.o1" "TradeFoundryCorrugatedGalvanisedSheetBearing0.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetContact.opr" "TradeFoundryCorrugatedGalvanisedSheetBearing1.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetBearing2.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetBearing3.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile0.o" "TradeFoundryCorrugatedGalvanisedSheetProfile.i1[0]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile1.o" "TradeFoundryCorrugatedGalvanisedSheetProfile.i1[1]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile2.o" "TradeFoundryCorrugatedGalvanisedSheetProfile.i1[2]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression.o1" "TradeFoundryCorrugatedGalvanisedSheetProfile0.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetContact.opr" "TradeFoundryCorrugatedGalvanisedSheetProfile1.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrain.ocr" "TradeFoundryCorrugatedGalvanisedSheetProfile2.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour0.o" "TradeFoundryCorrugatedGalvanisedSheetBodyColour.i1[0]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour1.o" "TradeFoundryCorrugatedGalvanisedSheetBodyColour.i1[1]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour2.o" "TradeFoundryCorrugatedGalvanisedSheetBodyColour.i1[2]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour3.o" "TradeFoundryCorrugatedGalvanisedSheetBodyColour.i1[3]"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetVent.opr" "TradeFoundryCorrugatedGalvanisedSheetBodyColour0.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcess.ocr" "TradeFoundryCorrugatedGalvanisedSheetBodyColour1.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetContact.opr" "TradeFoundryCorrugatedGalvanisedSheetBodyColour2.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge.ocr" "TradeFoundryCorrugatedGalvanisedSheetBodyColour3.i1"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour.o1" "TradeFoundryCorrugatedGalvanisedSheetPigment.v"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing.o1" "TradeFoundryCorrugatedGalvanisedSheetScatter.v"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetPigment.oc" "TradeFoundryCorrugatedGalvanisedSheet.base_color"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetScatter.ocr" "TradeFoundryCorrugatedGalvanisedSheet.specular_roughness"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetStrike.o" "TradeFoundryCorrugatedGalvanisedSheet.n"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile.o1" "TradeFoundryCorrugatedGalvanisedSheetStrike.bv"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheet.out" "TradeFoundryCorrugatedGalvanisedSheetSG.ss"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBenchShape.iog" "TradeFoundryCorrugatedGalvanisedSheetSG.dsm"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetSG.msg" "materialInfo7.sg";
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile.o1" "TradeFoundryCorrugatedGalvanisedSheetReading.i1x"
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetScatter.ocr" "TradeFoundryCorrugatedGalvanisedSheetReading.i1y"
		;
connectAttr "TradeFoundryTinnedCopperBodyLayout.o" "TradeFoundryTinnedCopperBody.uv"
		;
connectAttr "TradeFoundryTinnedCopperBodyLayout.ofs" "TradeFoundryTinnedCopperBody.fs"
		;
connectAttr "TradeFoundryTinnedCopperProcessLayout.o" "TradeFoundryTinnedCopperProcess.uv"
		;
connectAttr "TradeFoundryTinnedCopperProcessLayout.ofs" "TradeFoundryTinnedCopperProcess.fs"
		;
connectAttr "TradeFoundryTinnedCopperInclusionChart.o" "TradeFoundryTinnedCopperInclusion.uv"
		;
connectAttr "TradeFoundryTinnedCopperInclusionChart.ofs" "TradeFoundryTinnedCopperInclusion.fs"
		;
connectAttr "TradeFoundryTinnedCopperInclusion.ocr" "TradeFoundryTinnedCopperInclusionGauge.v"
		;
connectAttr "TradeFoundryTinnedCopperGrainLayout.o" "TradeFoundryTinnedCopperGrain.uv"
		;
connectAttr "TradeFoundryTinnedCopperGrainLayout.ofs" "TradeFoundryTinnedCopperGrain.fs"
		;
connectAttr "TradeFoundryTinnedCopperEdgeChart.o" "TradeFoundryTinnedCopperEdge.uv"
		;
connectAttr "TradeFoundryTinnedCopperEdgeChart.ofs" "TradeFoundryTinnedCopperEdge.fs"
		;
connectAttr "TradeFoundryTinnedCopperEdge.ocr" "TradeFoundryTinnedCopperEdgeGauge.v"
		;
connectAttr "TradeFoundryTinnedCopperProcess.ocr" "TradeFoundryTinnedCopperCover.v"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat0.o" "TradeFoundryTinnedCopperRaisedCoat.i1[0]"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat1.o" "TradeFoundryTinnedCopperRaisedCoat.i1[1]"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat2.o" "TradeFoundryTinnedCopperRaisedCoat.i1[2]"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat3.o" "TradeFoundryTinnedCopperRaisedCoat.i1[3]"
		;
connectAttr "TradeFoundryTinnedCopperBody.ocr" "TradeFoundryTinnedCopperRaisedCoat0.i1"
		;
connectAttr "TradeFoundryTinnedCopperProcess.ocr" "TradeFoundryTinnedCopperRaisedCoat1.i1"
		;
connectAttr "TradeFoundryTinnedCopperInclusionGauge.ocr" "TradeFoundryTinnedCopperRaisedCoat2.i1"
		;
connectAttr "TradeFoundryTinnedCopperCover.ocr" "TradeFoundryTinnedCopperRaisedCoat3.i1"
		;
connectAttr "TradeFoundryTinnedCopperInclusionGauge.ocr" "TradeFoundryTinnedCopperGround.c1r"
		;
connectAttr "TradeFoundryTinnedCopperBody.ocr" "TradeFoundryTinnedCopperGround.c2r"
		;
connectAttr "TradeFoundryTinnedCopperCover.ocr" "TradeFoundryTinnedCopperGround.b"
		;
connectAttr "TradeFoundryTinnedCopperGrain.ocr" "TradeFoundryTinnedCopperContact.c1r"
		;
connectAttr "TradeFoundryTinnedCopperEdgeGauge.ocr" "TradeFoundryTinnedCopperContact.c2r"
		;
connectAttr "TradeFoundryTinnedCopperProcess.ocr" "TradeFoundryTinnedCopperContact.b"
		;
connectAttr "TradeFoundryTinnedCopperBearing0.o" "TradeFoundryTinnedCopperBearing.i1[0]"
		;
connectAttr "TradeFoundryTinnedCopperBearing1.o" "TradeFoundryTinnedCopperBearing.i1[1]"
		;
connectAttr "TradeFoundryTinnedCopperBearing2.o" "TradeFoundryTinnedCopperBearing.i1[2]"
		;
connectAttr "TradeFoundryTinnedCopperBearing3.o" "TradeFoundryTinnedCopperBearing.i1[3]"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat.o1" "TradeFoundryTinnedCopperBearing0.i1"
		;
connectAttr "TradeFoundryTinnedCopperContact.opr" "TradeFoundryTinnedCopperBearing1.i1"
		;
connectAttr "TradeFoundryTinnedCopperEdgeGauge.ocr" "TradeFoundryTinnedCopperBearing2.i1"
		;
connectAttr "TradeFoundryTinnedCopperInclusionGauge.ocr" "TradeFoundryTinnedCopperBearing3.i1"
		;
connectAttr "TradeFoundryTinnedCopperProfile0.o" "TradeFoundryTinnedCopperProfile.i1[0]"
		;
connectAttr "TradeFoundryTinnedCopperProfile1.o" "TradeFoundryTinnedCopperProfile.i1[1]"
		;
connectAttr "TradeFoundryTinnedCopperProfile2.o" "TradeFoundryTinnedCopperProfile.i1[2]"
		;
connectAttr "TradeFoundryTinnedCopperRaisedCoat.o1" "TradeFoundryTinnedCopperProfile0.i1"
		;
connectAttr "TradeFoundryTinnedCopperContact.opr" "TradeFoundryTinnedCopperProfile1.i1"
		;
connectAttr "TradeFoundryTinnedCopperGrain.ocr" "TradeFoundryTinnedCopperProfile2.i1"
		;
connectAttr "TradeFoundryTinnedCopperBodyColour0.o" "TradeFoundryTinnedCopperBodyColour.i1[0]"
		;
connectAttr "TradeFoundryTinnedCopperBodyColour1.o" "TradeFoundryTinnedCopperBodyColour.i1[1]"
		;
connectAttr "TradeFoundryTinnedCopperBodyColour2.o" "TradeFoundryTinnedCopperBodyColour.i1[2]"
		;
connectAttr "TradeFoundryTinnedCopperBodyColour3.o" "TradeFoundryTinnedCopperBodyColour.i1[3]"
		;
connectAttr "TradeFoundryTinnedCopperGround.opr" "TradeFoundryTinnedCopperBodyColour0.i1"
		;
connectAttr "TradeFoundryTinnedCopperProcess.ocr" "TradeFoundryTinnedCopperBodyColour1.i1"
		;
connectAttr "TradeFoundryTinnedCopperContact.opr" "TradeFoundryTinnedCopperBodyColour2.i1"
		;
connectAttr "TradeFoundryTinnedCopperEdgeGauge.ocr" "TradeFoundryTinnedCopperBodyColour3.i1"
		;
connectAttr "TradeFoundryTinnedCopperBodyColour.o1" "TradeFoundryTinnedCopperPigment.v"
		;
connectAttr "TradeFoundryTinnedCopperBearing.o1" "TradeFoundryTinnedCopperScatter.v"
		;
connectAttr "TradeFoundryTinnedCopperPigment.oc" "TradeFoundryTinnedCopper.base_color"
		;
connectAttr "TradeFoundryTinnedCopperScatter.ocr" "TradeFoundryTinnedCopper.specular_roughness"
		;
connectAttr "TradeFoundryTinnedCopperStrike.o" "TradeFoundryTinnedCopper.n";
connectAttr "TradeFoundryTinnedCopperProfile.o1" "TradeFoundryTinnedCopperStrike.bv"
		;
connectAttr "TradeFoundryTinnedCopper.out" "TradeFoundryTinnedCopperSG.ss";
connectAttr "TradeFoundryTinnedCopperBenchShape.iog" "TradeFoundryTinnedCopperSG.dsm"
		 -na;
connectAttr "TradeFoundryTinnedCopperSG.msg" "materialInfo8.sg";
connectAttr "TradeFoundryTinnedCopperProfile.o1" "TradeFoundryTinnedCopperReading.i1x"
		;
connectAttr "TradeFoundryTinnedCopperScatter.ocr" "TradeFoundryTinnedCopperReading.i1y"
		;
connectAttr "TradeFoundryRolledZincBodyChart.o" "TradeFoundryRolledZincBody.uv";
connectAttr "TradeFoundryRolledZincBodyChart.ofs" "TradeFoundryRolledZincBody.fs"
		;
connectAttr "TradeFoundryRolledZincBody.ocr" "TradeFoundryRolledZincBodyGauge.v"
		;
connectAttr "TradeFoundryRolledZincProcessLayout.o" "TradeFoundryRolledZincProcess.uv"
		;
connectAttr "TradeFoundryRolledZincProcessLayout.ofs" "TradeFoundryRolledZincProcess.fs"
		;
connectAttr "TradeFoundryRolledZincInclusionChart.o" "TradeFoundryRolledZincInclusion.uv"
		;
connectAttr "TradeFoundryRolledZincInclusionChart.ofs" "TradeFoundryRolledZincInclusion.fs"
		;
connectAttr "TradeFoundryRolledZincInclusion.ocr" "TradeFoundryRolledZincInclusionGauge.v"
		;
connectAttr "TradeFoundryRolledZincGrainLayout.o" "TradeFoundryRolledZincGrain.uv"
		;
connectAttr "TradeFoundryRolledZincGrainLayout.ofs" "TradeFoundryRolledZincGrain.fs"
		;
connectAttr "TradeFoundryRolledZincEdgeChart.o" "TradeFoundryRolledZincEdge.uv";
connectAttr "TradeFoundryRolledZincEdgeChart.ofs" "TradeFoundryRolledZincEdge.fs"
		;
connectAttr "TradeFoundryRolledZincEdge.ocr" "TradeFoundryRolledZincEdgeGauge.v"
		;
connectAttr "TradeFoundryRolledZincDraw0.o" "TradeFoundryRolledZincDraw.i1[0]";
connectAttr "TradeFoundryRolledZincDraw1.o" "TradeFoundryRolledZincDraw.i1[1]";
connectAttr "TradeFoundryRolledZincProcess.ocr" "TradeFoundryRolledZincDraw0.i1"
		;
connectAttr "TradeFoundryRolledZincBodyGauge.ocr" "TradeFoundryRolledZincDraw1.i1"
		;
connectAttr "TradeFoundryRolledZincDraw.o1" "TradeFoundryRolledZincRoller.c1r";
connectAttr "TradeFoundryRolledZincInclusionGauge.ocr" "TradeFoundryRolledZincRoller.c2r"
		;
connectAttr "TradeFoundryRolledZincBodyGauge.ocr" "TradeFoundryRolledZincRoller.b"
		;
connectAttr "TradeFoundryRolledZincRibbon0.o" "TradeFoundryRolledZincRibbon.i1[0]"
		;
connectAttr "TradeFoundryRolledZincRibbon1.o" "TradeFoundryRolledZincRibbon.i1[1]"
		;
connectAttr "TradeFoundryRolledZincRibbon2.o" "TradeFoundryRolledZincRibbon.i1[2]"
		;
connectAttr "TradeFoundryRolledZincBodyGauge.ocr" "TradeFoundryRolledZincRibbon0.i1"
		;
connectAttr "TradeFoundryRolledZincDraw.o1" "TradeFoundryRolledZincRibbon1.i1";
connectAttr "TradeFoundryRolledZincInclusionGauge.ocr" "TradeFoundryRolledZincRibbon2.i1"
		;
connectAttr "TradeFoundryRolledZincGrain.ocr" "TradeFoundryRolledZincContact.c1r"
		;
connectAttr "TradeFoundryRolledZincEdgeGauge.ocr" "TradeFoundryRolledZincContact.c2r"
		;
connectAttr "TradeFoundryRolledZincProcess.ocr" "TradeFoundryRolledZincContact.b"
		;
connectAttr "TradeFoundryRolledZincBearing0.o" "TradeFoundryRolledZincBearing.i1[0]"
		;
connectAttr "TradeFoundryRolledZincBearing1.o" "TradeFoundryRolledZincBearing.i1[1]"
		;
connectAttr "TradeFoundryRolledZincBearing2.o" "TradeFoundryRolledZincBearing.i1[2]"
		;
connectAttr "TradeFoundryRolledZincBearing3.o" "TradeFoundryRolledZincBearing.i1[3]"
		;
connectAttr "TradeFoundryRolledZincRoller.opr" "TradeFoundryRolledZincBearing0.i1"
		;
connectAttr "TradeFoundryRolledZincContact.opr" "TradeFoundryRolledZincBearing1.i1"
		;
connectAttr "TradeFoundryRolledZincEdgeGauge.ocr" "TradeFoundryRolledZincBearing2.i1"
		;
connectAttr "TradeFoundryRolledZincInclusionGauge.ocr" "TradeFoundryRolledZincBearing3.i1"
		;
connectAttr "TradeFoundryRolledZincProfile0.o" "TradeFoundryRolledZincProfile.i1[0]"
		;
connectAttr "TradeFoundryRolledZincProfile1.o" "TradeFoundryRolledZincProfile.i1[1]"
		;
connectAttr "TradeFoundryRolledZincProfile2.o" "TradeFoundryRolledZincProfile.i1[2]"
		;
connectAttr "TradeFoundryRolledZincRoller.opr" "TradeFoundryRolledZincProfile0.i1"
		;
connectAttr "TradeFoundryRolledZincContact.opr" "TradeFoundryRolledZincProfile1.i1"
		;
connectAttr "TradeFoundryRolledZincGrain.ocr" "TradeFoundryRolledZincProfile2.i1"
		;
connectAttr "TradeFoundryRolledZincBodyColour0.o" "TradeFoundryRolledZincBodyColour.i1[0]"
		;
connectAttr "TradeFoundryRolledZincBodyColour1.o" "TradeFoundryRolledZincBodyColour.i1[1]"
		;
connectAttr "TradeFoundryRolledZincBodyColour2.o" "TradeFoundryRolledZincBodyColour.i1[2]"
		;
connectAttr "TradeFoundryRolledZincBodyColour3.o" "TradeFoundryRolledZincBodyColour.i1[3]"
		;
connectAttr "TradeFoundryRolledZincRibbon.o1" "TradeFoundryRolledZincBodyColour0.i1"
		;
connectAttr "TradeFoundryRolledZincProcess.ocr" "TradeFoundryRolledZincBodyColour1.i1"
		;
connectAttr "TradeFoundryRolledZincContact.opr" "TradeFoundryRolledZincBodyColour2.i1"
		;
connectAttr "TradeFoundryRolledZincEdgeGauge.ocr" "TradeFoundryRolledZincBodyColour3.i1"
		;
connectAttr "TradeFoundryRolledZincBodyColour.o1" "TradeFoundryRolledZincPigment.v"
		;
connectAttr "TradeFoundryRolledZincBearing.o1" "TradeFoundryRolledZincScatter.v"
		;
connectAttr "TradeFoundryRolledZincPigment.oc" "TradeFoundryRolledZinc.base_color"
		;
connectAttr "TradeFoundryRolledZincScatter.ocr" "TradeFoundryRolledZinc.specular_roughness"
		;
connectAttr "TradeFoundryRolledZincStrike.o" "TradeFoundryRolledZinc.n";
connectAttr "TradeFoundryRolledZincProfile.o1" "TradeFoundryRolledZincStrike.bv"
		;
connectAttr "TradeFoundryRolledZinc.out" "TradeFoundryRolledZincSG.ss";
connectAttr "TradeFoundryRolledZincBenchShape.iog" "TradeFoundryRolledZincSG.dsm"
		 -na;
connectAttr "TradeFoundryRolledZincSG.msg" "materialInfo9.sg";
connectAttr "TradeFoundryRolledZincProfile.o1" "TradeFoundryRolledZincReading.i1x"
		;
connectAttr "TradeFoundryRolledZincScatter.ocr" "TradeFoundryRolledZincReading.i1y"
		;
connectAttr "TradeFoundryLeadFlashingBodyLayout.o" "TradeFoundryLeadFlashingBody.uv"
		;
connectAttr "TradeFoundryLeadFlashingBodyLayout.ofs" "TradeFoundryLeadFlashingBody.fs"
		;
connectAttr "TradeFoundryLeadFlashingProcessLayout.o" "TradeFoundryLeadFlashingProcess.uv"
		;
connectAttr "TradeFoundryLeadFlashingProcessLayout.ofs" "TradeFoundryLeadFlashingProcess.fs"
		;
connectAttr "TradeFoundryLeadFlashingInclusionChart.o" "TradeFoundryLeadFlashingInclusion.uv"
		;
connectAttr "TradeFoundryLeadFlashingInclusionChart.ofs" "TradeFoundryLeadFlashingInclusion.fs"
		;
connectAttr "TradeFoundryLeadFlashingInclusion.ocr" "TradeFoundryLeadFlashingInclusionGauge.v"
		;
connectAttr "TradeFoundryLeadFlashingGrainLayout.o" "TradeFoundryLeadFlashingGrain.uv"
		;
connectAttr "TradeFoundryLeadFlashingGrainLayout.ofs" "TradeFoundryLeadFlashingGrain.fs"
		;
connectAttr "TradeFoundryLeadFlashingEdgeChart.o" "TradeFoundryLeadFlashingEdge.uv"
		;
connectAttr "TradeFoundryLeadFlashingEdgeChart.ofs" "TradeFoundryLeadFlashingEdge.fs"
		;
connectAttr "TradeFoundryLeadFlashingEdge.ocr" "TradeFoundryLeadFlashingEdgeGauge.v"
		;
connectAttr "TradeFoundryLeadFlashingBody.ocr" "TradeFoundryLeadFlashingPress.v"
		;
connectAttr "TradeFoundryLeadFlashingImpression0.o" "TradeFoundryLeadFlashingImpression.i1[0]"
		;
connectAttr "TradeFoundryLeadFlashingImpression1.o" "TradeFoundryLeadFlashingImpression.i1[1]"
		;
connectAttr "TradeFoundryLeadFlashingImpression2.o" "TradeFoundryLeadFlashingImpression.i1[2]"
		;
connectAttr "TradeFoundryLeadFlashingBody.ocr" "TradeFoundryLeadFlashingImpression0.i1"
		;
connectAttr "TradeFoundryLeadFlashingProcess.ocr" "TradeFoundryLeadFlashingImpression1.i1"
		;
connectAttr "TradeFoundryLeadFlashingInclusionGauge.ocr" "TradeFoundryLeadFlashingImpression2.i1"
		;
connectAttr "TradeFoundryLeadFlashingProcess.ocr" "TradeFoundryLeadFlashingVent.c1r"
		;
connectAttr "TradeFoundryLeadFlashingInclusionGauge.ocr" "TradeFoundryLeadFlashingVent.c2r"
		;
connectAttr "TradeFoundryLeadFlashingPress.ocr" "TradeFoundryLeadFlashingVent.b"
		;
connectAttr "TradeFoundryLeadFlashingGrain.ocr" "TradeFoundryLeadFlashingContact.c1r"
		;
connectAttr "TradeFoundryLeadFlashingEdgeGauge.ocr" "TradeFoundryLeadFlashingContact.c2r"
		;
connectAttr "TradeFoundryLeadFlashingProcess.ocr" "TradeFoundryLeadFlashingContact.b"
		;
connectAttr "TradeFoundryLeadFlashingBearing0.o" "TradeFoundryLeadFlashingBearing.i1[0]"
		;
connectAttr "TradeFoundryLeadFlashingBearing1.o" "TradeFoundryLeadFlashingBearing.i1[1]"
		;
connectAttr "TradeFoundryLeadFlashingBearing2.o" "TradeFoundryLeadFlashingBearing.i1[2]"
		;
connectAttr "TradeFoundryLeadFlashingBearing3.o" "TradeFoundryLeadFlashingBearing.i1[3]"
		;
connectAttr "TradeFoundryLeadFlashingImpression.o1" "TradeFoundryLeadFlashingBearing0.i1"
		;
connectAttr "TradeFoundryLeadFlashingContact.opr" "TradeFoundryLeadFlashingBearing1.i1"
		;
connectAttr "TradeFoundryLeadFlashingEdgeGauge.ocr" "TradeFoundryLeadFlashingBearing2.i1"
		;
connectAttr "TradeFoundryLeadFlashingInclusionGauge.ocr" "TradeFoundryLeadFlashingBearing3.i1"
		;
connectAttr "TradeFoundryLeadFlashingProfile0.o" "TradeFoundryLeadFlashingProfile.i1[0]"
		;
connectAttr "TradeFoundryLeadFlashingProfile1.o" "TradeFoundryLeadFlashingProfile.i1[1]"
		;
connectAttr "TradeFoundryLeadFlashingProfile2.o" "TradeFoundryLeadFlashingProfile.i1[2]"
		;
connectAttr "TradeFoundryLeadFlashingImpression.o1" "TradeFoundryLeadFlashingProfile0.i1"
		;
connectAttr "TradeFoundryLeadFlashingContact.opr" "TradeFoundryLeadFlashingProfile1.i1"
		;
connectAttr "TradeFoundryLeadFlashingGrain.ocr" "TradeFoundryLeadFlashingProfile2.i1"
		;
connectAttr "TradeFoundryLeadFlashingBodyColour0.o" "TradeFoundryLeadFlashingBodyColour.i1[0]"
		;
connectAttr "TradeFoundryLeadFlashingBodyColour1.o" "TradeFoundryLeadFlashingBodyColour.i1[1]"
		;
connectAttr "TradeFoundryLeadFlashingBodyColour2.o" "TradeFoundryLeadFlashingBodyColour.i1[2]"
		;
connectAttr "TradeFoundryLeadFlashingBodyColour3.o" "TradeFoundryLeadFlashingBodyColour.i1[3]"
		;
connectAttr "TradeFoundryLeadFlashingVent.opr" "TradeFoundryLeadFlashingBodyColour0.i1"
		;
connectAttr "TradeFoundryLeadFlashingProcess.ocr" "TradeFoundryLeadFlashingBodyColour1.i1"
		;
connectAttr "TradeFoundryLeadFlashingContact.opr" "TradeFoundryLeadFlashingBodyColour2.i1"
		;
connectAttr "TradeFoundryLeadFlashingEdgeGauge.ocr" "TradeFoundryLeadFlashingBodyColour3.i1"
		;
connectAttr "TradeFoundryLeadFlashingBodyColour.o1" "TradeFoundryLeadFlashingPigment.v"
		;
connectAttr "TradeFoundryLeadFlashingBearing.o1" "TradeFoundryLeadFlashingScatter.v"
		;
connectAttr "TradeFoundryLeadFlashingPigment.oc" "TradeFoundryLeadFlashing.base_color"
		;
connectAttr "TradeFoundryLeadFlashingScatter.ocr" "TradeFoundryLeadFlashing.specular_roughness"
		;
connectAttr "TradeFoundryLeadFlashingStrike.o" "TradeFoundryLeadFlashing.n";
connectAttr "TradeFoundryLeadFlashingProfile.o1" "TradeFoundryLeadFlashingStrike.bv"
		;
connectAttr "TradeFoundryLeadFlashing.out" "TradeFoundryLeadFlashingSG.ss";
connectAttr "TradeFoundryLeadFlashingBenchShape.iog" "TradeFoundryLeadFlashingSG.dsm"
		 -na;
connectAttr "TradeFoundryLeadFlashingSG.msg" "materialInfo10.sg";
connectAttr "TradeFoundryLeadFlashingProfile.o1" "TradeFoundryLeadFlashingReading.i1x"
		;
connectAttr "TradeFoundryLeadFlashingScatter.ocr" "TradeFoundryLeadFlashingReading.i1y"
		;
connectAttr "TradeFoundryLeadCameBodyLayout.o" "TradeFoundryLeadCameBody.uv";
connectAttr "TradeFoundryLeadCameBodyLayout.ofs" "TradeFoundryLeadCameBody.fs";
connectAttr "TradeFoundryLeadCameProcessLayout.o" "TradeFoundryLeadCameProcess.uv"
		;
connectAttr "TradeFoundryLeadCameProcessLayout.ofs" "TradeFoundryLeadCameProcess.fs"
		;
connectAttr "TradeFoundryLeadCameInclusionChart.o" "TradeFoundryLeadCameInclusion.uv"
		;
connectAttr "TradeFoundryLeadCameInclusionChart.ofs" "TradeFoundryLeadCameInclusion.fs"
		;
connectAttr "TradeFoundryLeadCameInclusion.ocr" "TradeFoundryLeadCameInclusionGauge.v"
		;
connectAttr "TradeFoundryLeadCameGrainLayout.o" "TradeFoundryLeadCameGrain.uv";
connectAttr "TradeFoundryLeadCameGrainLayout.ofs" "TradeFoundryLeadCameGrain.fs"
		;
connectAttr "TradeFoundryLeadCameEdgeChart.o" "TradeFoundryLeadCameEdge.uv";
connectAttr "TradeFoundryLeadCameEdgeChart.ofs" "TradeFoundryLeadCameEdge.fs";
connectAttr "TradeFoundryLeadCameEdge.ocr" "TradeFoundryLeadCameEdgeGauge.v";
connectAttr "TradeFoundryLeadCameDraw0.o" "TradeFoundryLeadCameDraw.i1[0]";
connectAttr "TradeFoundryLeadCameDraw1.o" "TradeFoundryLeadCameDraw.i1[1]";
connectAttr "TradeFoundryLeadCameProcess.ocr" "TradeFoundryLeadCameDraw0.i1";
connectAttr "TradeFoundryLeadCameBody.ocr" "TradeFoundryLeadCameDraw1.i1";
connectAttr "TradeFoundryLeadCameDraw.o1" "TradeFoundryLeadCameRoller.c1r";
connectAttr "TradeFoundryLeadCameInclusionGauge.ocr" "TradeFoundryLeadCameRoller.c2r"
		;
connectAttr "TradeFoundryLeadCameBody.ocr" "TradeFoundryLeadCameRoller.b";
connectAttr "TradeFoundryLeadCameRibbon0.o" "TradeFoundryLeadCameRibbon.i1[0]";
connectAttr "TradeFoundryLeadCameRibbon1.o" "TradeFoundryLeadCameRibbon.i1[1]";
connectAttr "TradeFoundryLeadCameRibbon2.o" "TradeFoundryLeadCameRibbon.i1[2]";
connectAttr "TradeFoundryLeadCameBody.ocr" "TradeFoundryLeadCameRibbon0.i1";
connectAttr "TradeFoundryLeadCameDraw.o1" "TradeFoundryLeadCameRibbon1.i1";
connectAttr "TradeFoundryLeadCameInclusionGauge.ocr" "TradeFoundryLeadCameRibbon2.i1"
		;
connectAttr "TradeFoundryLeadCameGrain.ocr" "TradeFoundryLeadCameContact.c1r";
connectAttr "TradeFoundryLeadCameEdgeGauge.ocr" "TradeFoundryLeadCameContact.c2r"
		;
connectAttr "TradeFoundryLeadCameProcess.ocr" "TradeFoundryLeadCameContact.b";
connectAttr "TradeFoundryLeadCameBearing0.o" "TradeFoundryLeadCameBearing.i1[0]"
		;
connectAttr "TradeFoundryLeadCameBearing1.o" "TradeFoundryLeadCameBearing.i1[1]"
		;
connectAttr "TradeFoundryLeadCameBearing2.o" "TradeFoundryLeadCameBearing.i1[2]"
		;
connectAttr "TradeFoundryLeadCameBearing3.o" "TradeFoundryLeadCameBearing.i1[3]"
		;
connectAttr "TradeFoundryLeadCameRoller.opr" "TradeFoundryLeadCameBearing0.i1";
connectAttr "TradeFoundryLeadCameContact.opr" "TradeFoundryLeadCameBearing1.i1";
connectAttr "TradeFoundryLeadCameEdgeGauge.ocr" "TradeFoundryLeadCameBearing2.i1"
		;
connectAttr "TradeFoundryLeadCameInclusionGauge.ocr" "TradeFoundryLeadCameBearing3.i1"
		;
connectAttr "TradeFoundryLeadCameProfile0.o" "TradeFoundryLeadCameProfile.i1[0]"
		;
connectAttr "TradeFoundryLeadCameProfile1.o" "TradeFoundryLeadCameProfile.i1[1]"
		;
connectAttr "TradeFoundryLeadCameProfile2.o" "TradeFoundryLeadCameProfile.i1[2]"
		;
connectAttr "TradeFoundryLeadCameRoller.opr" "TradeFoundryLeadCameProfile0.i1";
connectAttr "TradeFoundryLeadCameContact.opr" "TradeFoundryLeadCameProfile1.i1";
connectAttr "TradeFoundryLeadCameGrain.ocr" "TradeFoundryLeadCameProfile2.i1";
connectAttr "TradeFoundryLeadCameBodyColour0.o" "TradeFoundryLeadCameBodyColour.i1[0]"
		;
connectAttr "TradeFoundryLeadCameBodyColour1.o" "TradeFoundryLeadCameBodyColour.i1[1]"
		;
connectAttr "TradeFoundryLeadCameBodyColour2.o" "TradeFoundryLeadCameBodyColour.i1[2]"
		;
connectAttr "TradeFoundryLeadCameBodyColour3.o" "TradeFoundryLeadCameBodyColour.i1[3]"
		;
connectAttr "TradeFoundryLeadCameRibbon.o1" "TradeFoundryLeadCameBodyColour0.i1"
		;
connectAttr "TradeFoundryLeadCameProcess.ocr" "TradeFoundryLeadCameBodyColour1.i1"
		;
connectAttr "TradeFoundryLeadCameContact.opr" "TradeFoundryLeadCameBodyColour2.i1"
		;
connectAttr "TradeFoundryLeadCameEdgeGauge.ocr" "TradeFoundryLeadCameBodyColour3.i1"
		;
connectAttr "TradeFoundryLeadCameBodyColour.o1" "TradeFoundryLeadCamePigment.v";
connectAttr "TradeFoundryLeadCameBearing.o1" "TradeFoundryLeadCameScatter.v";
connectAttr "TradeFoundryLeadCamePigment.oc" "TradeFoundryLeadCame.base_color";
connectAttr "TradeFoundryLeadCameScatter.ocr" "TradeFoundryLeadCame.specular_roughness"
		;
connectAttr "TradeFoundryLeadCameStrike.o" "TradeFoundryLeadCame.n";
connectAttr "TradeFoundryLeadCameProfile.o1" "TradeFoundryLeadCameStrike.bv";
connectAttr "TradeFoundryLeadCame.out" "TradeFoundryLeadCameSG.ss";
connectAttr "TradeFoundryLeadCameBenchShape.iog" "TradeFoundryLeadCameSG.dsm" -na
		;
connectAttr "TradeFoundryLeadCameSG.msg" "materialInfo11.sg";
connectAttr "TradeFoundryLeadCameProfile.o1" "TradeFoundryLeadCameReading.i1x";
connectAttr "TradeFoundryLeadCameScatter.ocr" "TradeFoundryLeadCameReading.i1y";
connectAttr "TradeFoundryCopperSheetBodyChart.o" "TradeFoundryCopperSheetBody.uv"
		;
connectAttr "TradeFoundryCopperSheetBodyChart.ofs" "TradeFoundryCopperSheetBody.fs"
		;
connectAttr "TradeFoundryCopperSheetBody.ocr" "TradeFoundryCopperSheetBodyGauge.v"
		;
connectAttr "TradeFoundryCopperSheetProcessLayout.o" "TradeFoundryCopperSheetProcess.uv"
		;
connectAttr "TradeFoundryCopperSheetProcessLayout.ofs" "TradeFoundryCopperSheetProcess.fs"
		;
connectAttr "TradeFoundryCopperSheetInclusionChart.o" "TradeFoundryCopperSheetInclusion.uv"
		;
connectAttr "TradeFoundryCopperSheetInclusionChart.ofs" "TradeFoundryCopperSheetInclusion.fs"
		;
connectAttr "TradeFoundryCopperSheetInclusion.ocr" "TradeFoundryCopperSheetInclusionGauge.v"
		;
connectAttr "TradeFoundryCopperSheetGrainLayout.o" "TradeFoundryCopperSheetGrain.uv"
		;
connectAttr "TradeFoundryCopperSheetGrainLayout.ofs" "TradeFoundryCopperSheetGrain.fs"
		;
connectAttr "TradeFoundryCopperSheetEdgeChart.o" "TradeFoundryCopperSheetEdge.uv"
		;
connectAttr "TradeFoundryCopperSheetEdgeChart.ofs" "TradeFoundryCopperSheetEdge.fs"
		;
connectAttr "TradeFoundryCopperSheetEdge.ocr" "TradeFoundryCopperSheetEdgeGauge.v"
		;
connectAttr "TradeFoundryCopperSheetDraw0.o" "TradeFoundryCopperSheetDraw.i1[0]"
		;
connectAttr "TradeFoundryCopperSheetDraw1.o" "TradeFoundryCopperSheetDraw.i1[1]"
		;
connectAttr "TradeFoundryCopperSheetProcess.ocr" "TradeFoundryCopperSheetDraw0.i1"
		;
connectAttr "TradeFoundryCopperSheetBodyGauge.ocr" "TradeFoundryCopperSheetDraw1.i1"
		;
connectAttr "TradeFoundryCopperSheetDraw.o1" "TradeFoundryCopperSheetRoller.c1r"
		;
connectAttr "TradeFoundryCopperSheetInclusionGauge.ocr" "TradeFoundryCopperSheetRoller.c2r"
		;
connectAttr "TradeFoundryCopperSheetBodyGauge.ocr" "TradeFoundryCopperSheetRoller.b"
		;
connectAttr "TradeFoundryCopperSheetRibbon0.o" "TradeFoundryCopperSheetRibbon.i1[0]"
		;
connectAttr "TradeFoundryCopperSheetRibbon1.o" "TradeFoundryCopperSheetRibbon.i1[1]"
		;
connectAttr "TradeFoundryCopperSheetRibbon2.o" "TradeFoundryCopperSheetRibbon.i1[2]"
		;
connectAttr "TradeFoundryCopperSheetBodyGauge.ocr" "TradeFoundryCopperSheetRibbon0.i1"
		;
connectAttr "TradeFoundryCopperSheetDraw.o1" "TradeFoundryCopperSheetRibbon1.i1"
		;
connectAttr "TradeFoundryCopperSheetInclusionGauge.ocr" "TradeFoundryCopperSheetRibbon2.i1"
		;
connectAttr "TradeFoundryCopperSheetGrain.ocr" "TradeFoundryCopperSheetContact.c1r"
		;
connectAttr "TradeFoundryCopperSheetEdgeGauge.ocr" "TradeFoundryCopperSheetContact.c2r"
		;
connectAttr "TradeFoundryCopperSheetProcess.ocr" "TradeFoundryCopperSheetContact.b"
		;
connectAttr "TradeFoundryCopperSheetBearing0.o" "TradeFoundryCopperSheetBearing.i1[0]"
		;
connectAttr "TradeFoundryCopperSheetBearing1.o" "TradeFoundryCopperSheetBearing.i1[1]"
		;
connectAttr "TradeFoundryCopperSheetBearing2.o" "TradeFoundryCopperSheetBearing.i1[2]"
		;
connectAttr "TradeFoundryCopperSheetBearing3.o" "TradeFoundryCopperSheetBearing.i1[3]"
		;
connectAttr "TradeFoundryCopperSheetRoller.opr" "TradeFoundryCopperSheetBearing0.i1"
		;
connectAttr "TradeFoundryCopperSheetContact.opr" "TradeFoundryCopperSheetBearing1.i1"
		;
connectAttr "TradeFoundryCopperSheetEdgeGauge.ocr" "TradeFoundryCopperSheetBearing2.i1"
		;
connectAttr "TradeFoundryCopperSheetInclusionGauge.ocr" "TradeFoundryCopperSheetBearing3.i1"
		;
connectAttr "TradeFoundryCopperSheetProfile0.o" "TradeFoundryCopperSheetProfile.i1[0]"
		;
connectAttr "TradeFoundryCopperSheetProfile1.o" "TradeFoundryCopperSheetProfile.i1[1]"
		;
connectAttr "TradeFoundryCopperSheetProfile2.o" "TradeFoundryCopperSheetProfile.i1[2]"
		;
connectAttr "TradeFoundryCopperSheetRoller.opr" "TradeFoundryCopperSheetProfile0.i1"
		;
connectAttr "TradeFoundryCopperSheetContact.opr" "TradeFoundryCopperSheetProfile1.i1"
		;
connectAttr "TradeFoundryCopperSheetGrain.ocr" "TradeFoundryCopperSheetProfile2.i1"
		;
connectAttr "TradeFoundryCopperSheetBodyColour0.o" "TradeFoundryCopperSheetBodyColour.i1[0]"
		;
connectAttr "TradeFoundryCopperSheetBodyColour1.o" "TradeFoundryCopperSheetBodyColour.i1[1]"
		;
connectAttr "TradeFoundryCopperSheetBodyColour2.o" "TradeFoundryCopperSheetBodyColour.i1[2]"
		;
connectAttr "TradeFoundryCopperSheetBodyColour3.o" "TradeFoundryCopperSheetBodyColour.i1[3]"
		;
connectAttr "TradeFoundryCopperSheetRibbon.o1" "TradeFoundryCopperSheetBodyColour0.i1"
		;
connectAttr "TradeFoundryCopperSheetProcess.ocr" "TradeFoundryCopperSheetBodyColour1.i1"
		;
connectAttr "TradeFoundryCopperSheetContact.opr" "TradeFoundryCopperSheetBodyColour2.i1"
		;
connectAttr "TradeFoundryCopperSheetEdgeGauge.ocr" "TradeFoundryCopperSheetBodyColour3.i1"
		;
connectAttr "TradeFoundryCopperSheetBodyColour.o1" "TradeFoundryCopperSheetPigment.v"
		;
connectAttr "TradeFoundryCopperSheetBearing.o1" "TradeFoundryCopperSheetScatter.v"
		;
connectAttr "TradeFoundryCopperSheetPigment.oc" "TradeFoundryCopperSheet.base_color"
		;
connectAttr "TradeFoundryCopperSheetScatter.ocr" "TradeFoundryCopperSheet.specular_roughness"
		;
connectAttr "TradeFoundryCopperSheetStrike.o" "TradeFoundryCopperSheet.n";
connectAttr "TradeFoundryCopperSheetProfile.o1" "TradeFoundryCopperSheetStrike.bv"
		;
connectAttr "TradeFoundryCopperSheet.out" "TradeFoundryCopperSheetSG.ss";
connectAttr "TradeFoundryCopperSheetBenchShape.iog" "TradeFoundryCopperSheetSG.dsm"
		 -na;
connectAttr "TradeFoundryCopperSheetSG.msg" "materialInfo12.sg";
connectAttr "TradeFoundryCopperSheetProfile.o1" "TradeFoundryCopperSheetReading.i1x"
		;
connectAttr "TradeFoundryCopperSheetScatter.ocr" "TradeFoundryCopperSheetReading.i1y"
		;
connectAttr "TradeFoundryBrassBodyLayout.o" "TradeFoundryBrassBody.uv";
connectAttr "TradeFoundryBrassBodyLayout.ofs" "TradeFoundryBrassBody.fs";
connectAttr "TradeFoundryBrassProcessLayout.o" "TradeFoundryBrassProcess.uv";
connectAttr "TradeFoundryBrassProcessLayout.ofs" "TradeFoundryBrassProcess.fs";
connectAttr "TradeFoundryBrassInclusionChart.o" "TradeFoundryBrassInclusion.uv";
connectAttr "TradeFoundryBrassInclusionChart.ofs" "TradeFoundryBrassInclusion.fs"
		;
connectAttr "TradeFoundryBrassInclusion.ocr" "TradeFoundryBrassInclusionGauge.v"
		;
connectAttr "TradeFoundryBrassGrainLayout.o" "TradeFoundryBrassGrain.uv";
connectAttr "TradeFoundryBrassGrainLayout.ofs" "TradeFoundryBrassGrain.fs";
connectAttr "TradeFoundryBrassEdgeLayout.o" "TradeFoundryBrassEdge.uv";
connectAttr "TradeFoundryBrassEdgeLayout.ofs" "TradeFoundryBrassEdge.fs";
connectAttr "TradeFoundryBrassBody.ocr" "TradeFoundryBrassCords.c1r";
connectAttr "TradeFoundryBrassProcess.ocr" "TradeFoundryBrassCords.c2r";
connectAttr "TradeFoundryBrassInclusionGauge.ocr" "TradeFoundryBrassCords.b";
connectAttr "TradeFoundryBrassSweep0.o" "TradeFoundryBrassSweep.i1[0]";
connectAttr "TradeFoundryBrassSweep1.o" "TradeFoundryBrassSweep.i1[1]";
connectAttr "TradeFoundryBrassSweep2.o" "TradeFoundryBrassSweep.i1[2]";
connectAttr "TradeFoundryBrassCords.opr" "TradeFoundryBrassSweep0.i1";
connectAttr "TradeFoundryBrassBody.ocr" "TradeFoundryBrassSweep1.i1";
connectAttr "TradeFoundryBrassInclusionGauge.ocr" "TradeFoundryBrassSweep2.i1";
connectAttr "TradeFoundryBrassGather0.o" "TradeFoundryBrassGather.i1[0]";
connectAttr "TradeFoundryBrassGather1.o" "TradeFoundryBrassGather.i1[1]";
connectAttr "TradeFoundryBrassGather2.o" "TradeFoundryBrassGather.i1[2]";
connectAttr "TradeFoundryBrassInclusionGauge.ocr" "TradeFoundryBrassGather0.i1";
connectAttr "TradeFoundryBrassProcess.ocr" "TradeFoundryBrassGather1.i1";
connectAttr "TradeFoundryBrassBody.ocr" "TradeFoundryBrassGather2.i1";
connectAttr "TradeFoundryBrassGrain.ocr" "TradeFoundryBrassContact.c1r";
connectAttr "TradeFoundryBrassEdge.ocr" "TradeFoundryBrassContact.c2r";
connectAttr "TradeFoundryBrassProcess.ocr" "TradeFoundryBrassContact.b";
connectAttr "TradeFoundryBrassBearing0.o" "TradeFoundryBrassBearing.i1[0]";
connectAttr "TradeFoundryBrassBearing1.o" "TradeFoundryBrassBearing.i1[1]";
connectAttr "TradeFoundryBrassBearing2.o" "TradeFoundryBrassBearing.i1[2]";
connectAttr "TradeFoundryBrassBearing3.o" "TradeFoundryBrassBearing.i1[3]";
connectAttr "TradeFoundryBrassSweep.o1" "TradeFoundryBrassBearing0.i1";
connectAttr "TradeFoundryBrassContact.opr" "TradeFoundryBrassBearing1.i1";
connectAttr "TradeFoundryBrassEdge.ocr" "TradeFoundryBrassBearing2.i1";
connectAttr "TradeFoundryBrassInclusionGauge.ocr" "TradeFoundryBrassBearing3.i1"
		;
connectAttr "TradeFoundryBrassProfile0.o" "TradeFoundryBrassProfile.i1[0]";
connectAttr "TradeFoundryBrassProfile1.o" "TradeFoundryBrassProfile.i1[1]";
connectAttr "TradeFoundryBrassProfile2.o" "TradeFoundryBrassProfile.i1[2]";
connectAttr "TradeFoundryBrassSweep.o1" "TradeFoundryBrassProfile0.i1";
connectAttr "TradeFoundryBrassContact.opr" "TradeFoundryBrassProfile1.i1";
connectAttr "TradeFoundryBrassGrain.ocr" "TradeFoundryBrassProfile2.i1";
connectAttr "TradeFoundryBrassBodyColour0.o" "TradeFoundryBrassBodyColour.i1[0]"
		;
connectAttr "TradeFoundryBrassBodyColour1.o" "TradeFoundryBrassBodyColour.i1[1]"
		;
connectAttr "TradeFoundryBrassBodyColour2.o" "TradeFoundryBrassBodyColour.i1[2]"
		;
connectAttr "TradeFoundryBrassBodyColour3.o" "TradeFoundryBrassBodyColour.i1[3]"
		;
connectAttr "TradeFoundryBrassGather.o1" "TradeFoundryBrassBodyColour0.i1";
connectAttr "TradeFoundryBrassProcess.ocr" "TradeFoundryBrassBodyColour1.i1";
connectAttr "TradeFoundryBrassContact.opr" "TradeFoundryBrassBodyColour2.i1";
connectAttr "TradeFoundryBrassEdge.ocr" "TradeFoundryBrassBodyColour3.i1";
connectAttr "TradeFoundryBrassBodyColour.o1" "TradeFoundryBrassPigment.v";
connectAttr "TradeFoundryBrassBearing.o1" "TradeFoundryBrassScatter.v";
connectAttr "TradeFoundryBrassPigment.oc" "TradeFoundryBrass.base_color";
connectAttr "TradeFoundryBrassScatter.ocr" "TradeFoundryBrass.specular_roughness"
		;
connectAttr "TradeFoundryBrassStrike.o" "TradeFoundryBrass.n";
connectAttr "TradeFoundryBrassProfile.o1" "TradeFoundryBrassStrike.bv";
connectAttr "TradeFoundryBrass.out" "TradeFoundryBrassSG.ss";
connectAttr "TradeFoundryBrassBenchShape.iog" "TradeFoundryBrassSG.dsm" -na;
connectAttr "TradeFoundryBrassSG.msg" "materialInfo13.sg";
connectAttr "TradeFoundryBrassProfile.o1" "TradeFoundryBrassReading.i1x";
connectAttr "TradeFoundryBrassScatter.ocr" "TradeFoundryBrassReading.i1y";
connectAttr "TradeFoundryGunmetalBronzeBodyLayout.o" "TradeFoundryGunmetalBronzeBody.uv"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyLayout.ofs" "TradeFoundryGunmetalBronzeBody.fs"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessChart.o" "TradeFoundryGunmetalBronzeProcess.uv"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessChart.ofs" "TradeFoundryGunmetalBronzeProcess.fs"
		;
connectAttr "TradeFoundryGunmetalBronzeProcess.ocr" "TradeFoundryGunmetalBronzeProcessGauge.v"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionChart.o" "TradeFoundryGunmetalBronzeInclusion.uv"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionChart.ofs" "TradeFoundryGunmetalBronzeInclusion.fs"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusion.ocr" "TradeFoundryGunmetalBronzeInclusionGauge.v"
		;
connectAttr "TradeFoundryGunmetalBronzeGrainChart.o" "TradeFoundryGunmetalBronzeGrain.uv"
		;
connectAttr "TradeFoundryGunmetalBronzeGrainChart.ofs" "TradeFoundryGunmetalBronzeGrain.fs"
		;
connectAttr "TradeFoundryGunmetalBronzeGrain.ocr" "TradeFoundryGunmetalBronzeGrainGauge.v"
		;
connectAttr "TradeFoundryGunmetalBronzeEdgeChart.o" "TradeFoundryGunmetalBronzeEdge.uv"
		;
connectAttr "TradeFoundryGunmetalBronzeEdgeChart.ofs" "TradeFoundryGunmetalBronzeEdge.fs"
		;
connectAttr "TradeFoundryGunmetalBronzeEdge.ocr" "TradeFoundryGunmetalBronzeEdgeGauge.v"
		;
connectAttr "TradeFoundryGunmetalBronzeChill0.o" "TradeFoundryGunmetalBronzeChill.i1[0]"
		;
connectAttr "TradeFoundryGunmetalBronzeChill1.o" "TradeFoundryGunmetalBronzeChill.i1[1]"
		;
connectAttr "TradeFoundryGunmetalBronzeBody.ocr" "TradeFoundryGunmetalBronzeChill0.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionGauge.ocr" "TradeFoundryGunmetalBronzeChill1.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeChill.o1" "TradeFoundryGunmetalBronzeGas.c1r"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessGauge.ocr" "TradeFoundryGunmetalBronzeGas.c2r"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionGauge.ocr" "TradeFoundryGunmetalBronzeGas.b"
		;
connectAttr "TradeFoundryGunmetalBronzeMelt0.o" "TradeFoundryGunmetalBronzeMelt.i1[0]"
		;
connectAttr "TradeFoundryGunmetalBronzeMelt1.o" "TradeFoundryGunmetalBronzeMelt.i1[1]"
		;
connectAttr "TradeFoundryGunmetalBronzeMelt2.o" "TradeFoundryGunmetalBronzeMelt.i1[2]"
		;
connectAttr "TradeFoundryGunmetalBronzeBody.ocr" "TradeFoundryGunmetalBronzeMelt0.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessGauge.ocr" "TradeFoundryGunmetalBronzeMelt1.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionGauge.ocr" "TradeFoundryGunmetalBronzeMelt2.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeGrainGauge.ocr" "TradeFoundryGunmetalBronzeContact.c1r"
		;
connectAttr "TradeFoundryGunmetalBronzeEdgeGauge.ocr" "TradeFoundryGunmetalBronzeContact.c2r"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessGauge.ocr" "TradeFoundryGunmetalBronzeContact.b"
		;
connectAttr "TradeFoundryGunmetalBronzeBearing0.o" "TradeFoundryGunmetalBronzeBearing.i1[0]"
		;
connectAttr "TradeFoundryGunmetalBronzeBearing1.o" "TradeFoundryGunmetalBronzeBearing.i1[1]"
		;
connectAttr "TradeFoundryGunmetalBronzeBearing2.o" "TradeFoundryGunmetalBronzeBearing.i1[2]"
		;
connectAttr "TradeFoundryGunmetalBronzeBearing3.o" "TradeFoundryGunmetalBronzeBearing.i1[3]"
		;
connectAttr "TradeFoundryGunmetalBronzeGas.opr" "TradeFoundryGunmetalBronzeBearing0.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeContact.opr" "TradeFoundryGunmetalBronzeBearing1.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeEdgeGauge.ocr" "TradeFoundryGunmetalBronzeBearing2.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeInclusionGauge.ocr" "TradeFoundryGunmetalBronzeBearing3.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeProfile0.o" "TradeFoundryGunmetalBronzeProfile.i1[0]"
		;
connectAttr "TradeFoundryGunmetalBronzeProfile1.o" "TradeFoundryGunmetalBronzeProfile.i1[1]"
		;
connectAttr "TradeFoundryGunmetalBronzeProfile2.o" "TradeFoundryGunmetalBronzeProfile.i1[2]"
		;
connectAttr "TradeFoundryGunmetalBronzeGas.opr" "TradeFoundryGunmetalBronzeProfile0.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeContact.opr" "TradeFoundryGunmetalBronzeProfile1.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeGrainGauge.ocr" "TradeFoundryGunmetalBronzeProfile2.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyColour0.o" "TradeFoundryGunmetalBronzeBodyColour.i1[0]"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyColour1.o" "TradeFoundryGunmetalBronzeBodyColour.i1[1]"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyColour2.o" "TradeFoundryGunmetalBronzeBodyColour.i1[2]"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyColour3.o" "TradeFoundryGunmetalBronzeBodyColour.i1[3]"
		;
connectAttr "TradeFoundryGunmetalBronzeMelt.o1" "TradeFoundryGunmetalBronzeBodyColour0.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeProcessGauge.ocr" "TradeFoundryGunmetalBronzeBodyColour1.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeContact.opr" "TradeFoundryGunmetalBronzeBodyColour2.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeEdgeGauge.ocr" "TradeFoundryGunmetalBronzeBodyColour3.i1"
		;
connectAttr "TradeFoundryGunmetalBronzeBodyColour.o1" "TradeFoundryGunmetalBronzePigment.v"
		;
connectAttr "TradeFoundryGunmetalBronzeBearing.o1" "TradeFoundryGunmetalBronzeScatter.v"
		;
connectAttr "TradeFoundryGunmetalBronzePigment.oc" "TradeFoundryGunmetalBronze.base_color"
		;
connectAttr "TradeFoundryGunmetalBronzeScatter.ocr" "TradeFoundryGunmetalBronze.specular_roughness"
		;
connectAttr "TradeFoundryGunmetalBronzeStrike.o" "TradeFoundryGunmetalBronze.n";
connectAttr "TradeFoundryGunmetalBronzeProfile.o1" "TradeFoundryGunmetalBronzeStrike.bv"
		;
connectAttr "TradeFoundryGunmetalBronze.out" "TradeFoundryGunmetalBronzeSG.ss";
connectAttr "TradeFoundryGunmetalBronzeBenchShape.iog" "TradeFoundryGunmetalBronzeSG.dsm"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeSG.msg" "materialInfo14.sg";
connectAttr "TradeFoundryGunmetalBronzeProfile.o1" "TradeFoundryGunmetalBronzeReading.i1x"
		;
connectAttr "TradeFoundryGunmetalBronzeScatter.ocr" "TradeFoundryGunmetalBronzeReading.i1y"
		;
connectAttr "TradeFoundryBellBronzeBodyLayout.o" "TradeFoundryBellBronzeBody.uv"
		;
connectAttr "TradeFoundryBellBronzeBodyLayout.ofs" "TradeFoundryBellBronzeBody.fs"
		;
connectAttr "TradeFoundryBellBronzeProcessLayout.o" "TradeFoundryBellBronzeProcess.uv"
		;
connectAttr "TradeFoundryBellBronzeProcessLayout.ofs" "TradeFoundryBellBronzeProcess.fs"
		;
connectAttr "TradeFoundryBellBronzeInclusionChart.o" "TradeFoundryBellBronzeInclusion.uv"
		;
connectAttr "TradeFoundryBellBronzeInclusionChart.ofs" "TradeFoundryBellBronzeInclusion.fs"
		;
connectAttr "TradeFoundryBellBronzeInclusion.ocr" "TradeFoundryBellBronzeInclusionGauge.v"
		;
connectAttr "TradeFoundryBellBronzeGrainLayout.o" "TradeFoundryBellBronzeGrain.uv"
		;
connectAttr "TradeFoundryBellBronzeGrainLayout.ofs" "TradeFoundryBellBronzeGrain.fs"
		;
connectAttr "TradeFoundryBellBronzeEdgeChart.o" "TradeFoundryBellBronzeEdge.uv";
connectAttr "TradeFoundryBellBronzeEdgeChart.ofs" "TradeFoundryBellBronzeEdge.fs"
		;
connectAttr "TradeFoundryBellBronzeEdge.ocr" "TradeFoundryBellBronzeEdgeGauge.v"
		;
connectAttr "TradeFoundryBellBronzeBody.ocr" "TradeFoundryBellBronzePress.v";
connectAttr "TradeFoundryBellBronzeImpression0.o" "TradeFoundryBellBronzeImpression.i1[0]"
		;
connectAttr "TradeFoundryBellBronzeImpression1.o" "TradeFoundryBellBronzeImpression.i1[1]"
		;
connectAttr "TradeFoundryBellBronzeImpression2.o" "TradeFoundryBellBronzeImpression.i1[2]"
		;
connectAttr "TradeFoundryBellBronzeBody.ocr" "TradeFoundryBellBronzeImpression0.i1"
		;
connectAttr "TradeFoundryBellBronzeProcess.ocr" "TradeFoundryBellBronzeImpression1.i1"
		;
connectAttr "TradeFoundryBellBronzeInclusionGauge.ocr" "TradeFoundryBellBronzeImpression2.i1"
		;
connectAttr "TradeFoundryBellBronzeProcess.ocr" "TradeFoundryBellBronzeVent.c1r"
		;
connectAttr "TradeFoundryBellBronzeInclusionGauge.ocr" "TradeFoundryBellBronzeVent.c2r"
		;
connectAttr "TradeFoundryBellBronzePress.ocr" "TradeFoundryBellBronzeVent.b";
connectAttr "TradeFoundryBellBronzeGrain.ocr" "TradeFoundryBellBronzeContact.c1r"
		;
connectAttr "TradeFoundryBellBronzeEdgeGauge.ocr" "TradeFoundryBellBronzeContact.c2r"
		;
connectAttr "TradeFoundryBellBronzeProcess.ocr" "TradeFoundryBellBronzeContact.b"
		;
connectAttr "TradeFoundryBellBronzeBearing0.o" "TradeFoundryBellBronzeBearing.i1[0]"
		;
connectAttr "TradeFoundryBellBronzeBearing1.o" "TradeFoundryBellBronzeBearing.i1[1]"
		;
connectAttr "TradeFoundryBellBronzeBearing2.o" "TradeFoundryBellBronzeBearing.i1[2]"
		;
connectAttr "TradeFoundryBellBronzeBearing3.o" "TradeFoundryBellBronzeBearing.i1[3]"
		;
connectAttr "TradeFoundryBellBronzeImpression.o1" "TradeFoundryBellBronzeBearing0.i1"
		;
connectAttr "TradeFoundryBellBronzeContact.opr" "TradeFoundryBellBronzeBearing1.i1"
		;
connectAttr "TradeFoundryBellBronzeEdgeGauge.ocr" "TradeFoundryBellBronzeBearing2.i1"
		;
connectAttr "TradeFoundryBellBronzeInclusionGauge.ocr" "TradeFoundryBellBronzeBearing3.i1"
		;
connectAttr "TradeFoundryBellBronzeProfile0.o" "TradeFoundryBellBronzeProfile.i1[0]"
		;
connectAttr "TradeFoundryBellBronzeProfile1.o" "TradeFoundryBellBronzeProfile.i1[1]"
		;
connectAttr "TradeFoundryBellBronzeProfile2.o" "TradeFoundryBellBronzeProfile.i1[2]"
		;
connectAttr "TradeFoundryBellBronzeImpression.o1" "TradeFoundryBellBronzeProfile0.i1"
		;
connectAttr "TradeFoundryBellBronzeContact.opr" "TradeFoundryBellBronzeProfile1.i1"
		;
connectAttr "TradeFoundryBellBronzeGrain.ocr" "TradeFoundryBellBronzeProfile2.i1"
		;
connectAttr "TradeFoundryBellBronzeBodyColour0.o" "TradeFoundryBellBronzeBodyColour.i1[0]"
		;
connectAttr "TradeFoundryBellBronzeBodyColour1.o" "TradeFoundryBellBronzeBodyColour.i1[1]"
		;
connectAttr "TradeFoundryBellBronzeBodyColour2.o" "TradeFoundryBellBronzeBodyColour.i1[2]"
		;
connectAttr "TradeFoundryBellBronzeBodyColour3.o" "TradeFoundryBellBronzeBodyColour.i1[3]"
		;
connectAttr "TradeFoundryBellBronzeVent.opr" "TradeFoundryBellBronzeBodyColour0.i1"
		;
connectAttr "TradeFoundryBellBronzeProcess.ocr" "TradeFoundryBellBronzeBodyColour1.i1"
		;
connectAttr "TradeFoundryBellBronzeContact.opr" "TradeFoundryBellBronzeBodyColour2.i1"
		;
connectAttr "TradeFoundryBellBronzeEdgeGauge.ocr" "TradeFoundryBellBronzeBodyColour3.i1"
		;
connectAttr "TradeFoundryBellBronzeBodyColour.o1" "TradeFoundryBellBronzePigment.v"
		;
connectAttr "TradeFoundryBellBronzeBearing.o1" "TradeFoundryBellBronzeScatter.v"
		;
connectAttr "TradeFoundryBellBronzePigment.oc" "TradeFoundryBellBronze.base_color"
		;
connectAttr "TradeFoundryBellBronzeScatter.ocr" "TradeFoundryBellBronze.specular_roughness"
		;
connectAttr "TradeFoundryBellBronzeStrike.o" "TradeFoundryBellBronze.n";
connectAttr "TradeFoundryBellBronzeProfile.o1" "TradeFoundryBellBronzeStrike.bv"
		;
connectAttr "TradeFoundryBellBronze.out" "TradeFoundryBellBronzeSG.ss";
connectAttr "TradeFoundryBellBronzeBenchShape.iog" "TradeFoundryBellBronzeSG.dsm"
		 -na;
connectAttr "TradeFoundryBellBronzeSG.msg" "materialInfo15.sg";
connectAttr "TradeFoundryBellBronzeProfile.o1" "TradeFoundryBellBronzeReading.i1x"
		;
connectAttr "TradeFoundryBellBronzeScatter.ocr" "TradeFoundryBellBronzeReading.i1y"
		;
connectAttr "TradeFoundryNickelSilverBodyChart.o" "TradeFoundryNickelSilverBody.uv"
		;
connectAttr "TradeFoundryNickelSilverBodyChart.ofs" "TradeFoundryNickelSilverBody.fs"
		;
connectAttr "TradeFoundryNickelSilverBody.ocr" "TradeFoundryNickelSilverBodyGauge.v"
		;
connectAttr "TradeFoundryNickelSilverProcessLayout.o" "TradeFoundryNickelSilverProcess.uv"
		;
connectAttr "TradeFoundryNickelSilverProcessLayout.ofs" "TradeFoundryNickelSilverProcess.fs"
		;
connectAttr "TradeFoundryNickelSilverInclusionChart.o" "TradeFoundryNickelSilverInclusion.uv"
		;
connectAttr "TradeFoundryNickelSilverInclusionChart.ofs" "TradeFoundryNickelSilverInclusion.fs"
		;
connectAttr "TradeFoundryNickelSilverInclusion.ocr" "TradeFoundryNickelSilverInclusionGauge.v"
		;
connectAttr "TradeFoundryNickelSilverGrainLayout.o" "TradeFoundryNickelSilverGrain.uv"
		;
connectAttr "TradeFoundryNickelSilverGrainLayout.ofs" "TradeFoundryNickelSilverGrain.fs"
		;
connectAttr "TradeFoundryNickelSilverEdgeLayout.o" "TradeFoundryNickelSilverEdge.uv"
		;
connectAttr "TradeFoundryNickelSilverEdgeLayout.ofs" "TradeFoundryNickelSilverEdge.fs"
		;
connectAttr "TradeFoundryNickelSilverProcess.ocr" "TradeFoundryNickelSilverPolisher.v"
		;
connectAttr "TradeFoundryNickelSilverFacet0.o" "TradeFoundryNickelSilverFacet.i1[0]"
		;
connectAttr "TradeFoundryNickelSilverFacet1.o" "TradeFoundryNickelSilverFacet.i1[1]"
		;
connectAttr "TradeFoundryNickelSilverFacet2.o" "TradeFoundryNickelSilverFacet.i1[2]"
		;
connectAttr "TradeFoundryNickelSilverBodyGauge.ocr" "TradeFoundryNickelSilverFacet0.i1"
		;
connectAttr "TradeFoundryNickelSilverPolisher.ocr" "TradeFoundryNickelSilverFacet1.i1"
		;
connectAttr "TradeFoundryNickelSilverInclusionGauge.ocr" "TradeFoundryNickelSilverFacet2.i1"
		;
connectAttr "TradeFoundryNickelSilverPolisher.ocr" "TradeFoundryNickelSilverGleam.c1r"
		;
connectAttr "TradeFoundryNickelSilverInclusionGauge.ocr" "TradeFoundryNickelSilverGleam.c2r"
		;
connectAttr "TradeFoundryNickelSilverBodyGauge.ocr" "TradeFoundryNickelSilverGleam.b"
		;
connectAttr "TradeFoundryNickelSilverGrain.ocr" "TradeFoundryNickelSilverContact.c1r"
		;
connectAttr "TradeFoundryNickelSilverEdge.ocr" "TradeFoundryNickelSilverContact.c2r"
		;
connectAttr "TradeFoundryNickelSilverProcess.ocr" "TradeFoundryNickelSilverContact.b"
		;
connectAttr "TradeFoundryNickelSilverBearing0.o" "TradeFoundryNickelSilverBearing.i1[0]"
		;
connectAttr "TradeFoundryNickelSilverBearing1.o" "TradeFoundryNickelSilverBearing.i1[1]"
		;
connectAttr "TradeFoundryNickelSilverBearing2.o" "TradeFoundryNickelSilverBearing.i1[2]"
		;
connectAttr "TradeFoundryNickelSilverBearing3.o" "TradeFoundryNickelSilverBearing.i1[3]"
		;
connectAttr "TradeFoundryNickelSilverFacet.o1" "TradeFoundryNickelSilverBearing0.i1"
		;
connectAttr "TradeFoundryNickelSilverContact.opr" "TradeFoundryNickelSilverBearing1.i1"
		;
connectAttr "TradeFoundryNickelSilverEdge.ocr" "TradeFoundryNickelSilverBearing2.i1"
		;
connectAttr "TradeFoundryNickelSilverInclusionGauge.ocr" "TradeFoundryNickelSilverBearing3.i1"
		;
connectAttr "TradeFoundryNickelSilverProfile0.o" "TradeFoundryNickelSilverProfile.i1[0]"
		;
connectAttr "TradeFoundryNickelSilverProfile1.o" "TradeFoundryNickelSilverProfile.i1[1]"
		;
connectAttr "TradeFoundryNickelSilverProfile2.o" "TradeFoundryNickelSilverProfile.i1[2]"
		;
connectAttr "TradeFoundryNickelSilverFacet.o1" "TradeFoundryNickelSilverProfile0.i1"
		;
connectAttr "TradeFoundryNickelSilverContact.opr" "TradeFoundryNickelSilverProfile1.i1"
		;
connectAttr "TradeFoundryNickelSilverGrain.ocr" "TradeFoundryNickelSilverProfile2.i1"
		;
connectAttr "TradeFoundryNickelSilverBodyColour0.o" "TradeFoundryNickelSilverBodyColour.i1[0]"
		;
connectAttr "TradeFoundryNickelSilverBodyColour1.o" "TradeFoundryNickelSilverBodyColour.i1[1]"
		;
connectAttr "TradeFoundryNickelSilverBodyColour2.o" "TradeFoundryNickelSilverBodyColour.i1[2]"
		;
connectAttr "TradeFoundryNickelSilverBodyColour3.o" "TradeFoundryNickelSilverBodyColour.i1[3]"
		;
connectAttr "TradeFoundryNickelSilverGleam.opr" "TradeFoundryNickelSilverBodyColour0.i1"
		;
connectAttr "TradeFoundryNickelSilverProcess.ocr" "TradeFoundryNickelSilverBodyColour1.i1"
		;
connectAttr "TradeFoundryNickelSilverContact.opr" "TradeFoundryNickelSilverBodyColour2.i1"
		;
connectAttr "TradeFoundryNickelSilverEdge.ocr" "TradeFoundryNickelSilverBodyColour3.i1"
		;
connectAttr "TradeFoundryNickelSilverBodyColour.o1" "TradeFoundryNickelSilverPigment.v"
		;
connectAttr "TradeFoundryNickelSilverBearing.o1" "TradeFoundryNickelSilverScatter.v"
		;
connectAttr "TradeFoundryNickelSilverPigment.oc" "TradeFoundryNickelSilver.base_color"
		;
connectAttr "TradeFoundryNickelSilverScatter.ocr" "TradeFoundryNickelSilver.specular_roughness"
		;
connectAttr "TradeFoundryNickelSilverStrike.o" "TradeFoundryNickelSilver.n";
connectAttr "TradeFoundryNickelSilverProfile.o1" "TradeFoundryNickelSilverStrike.bv"
		;
connectAttr "TradeFoundryNickelSilver.out" "TradeFoundryNickelSilverSG.ss";
connectAttr "TradeFoundryNickelSilverBenchShape.iog" "TradeFoundryNickelSilverSG.dsm"
		 -na;
connectAttr "TradeFoundryNickelSilverSG.msg" "materialInfo16.sg";
connectAttr "TradeFoundryNickelSilverProfile.o1" "TradeFoundryNickelSilverReading.i1x"
		;
connectAttr "TradeFoundryNickelSilverScatter.ocr" "TradeFoundryNickelSilverReading.i1y"
		;
connectAttr "TradeFoundryPewterBodyLayout.o" "TradeFoundryPewterBody.uv";
connectAttr "TradeFoundryPewterBodyLayout.ofs" "TradeFoundryPewterBody.fs";
connectAttr "TradeFoundryPewterProcessChart.o" "TradeFoundryPewterProcess.uv";
connectAttr "TradeFoundryPewterProcessChart.ofs" "TradeFoundryPewterProcess.fs";
connectAttr "TradeFoundryPewterProcess.ocr" "TradeFoundryPewterProcessGauge.v";
connectAttr "TradeFoundryPewterInclusionChart.o" "TradeFoundryPewterInclusion.uv"
		;
connectAttr "TradeFoundryPewterInclusionChart.ofs" "TradeFoundryPewterInclusion.fs"
		;
connectAttr "TradeFoundryPewterInclusion.ocr" "TradeFoundryPewterInclusionGauge.v"
		;
connectAttr "TradeFoundryPewterGrainChart.o" "TradeFoundryPewterGrain.uv";
connectAttr "TradeFoundryPewterGrainChart.ofs" "TradeFoundryPewterGrain.fs";
connectAttr "TradeFoundryPewterGrain.ocr" "TradeFoundryPewterGrainGauge.v";
connectAttr "TradeFoundryPewterEdgeLayout.o" "TradeFoundryPewterEdge.uv";
connectAttr "TradeFoundryPewterEdgeLayout.ofs" "TradeFoundryPewterEdge.fs";
connectAttr "TradeFoundryPewterChill0.o" "TradeFoundryPewterChill.i1[0]";
connectAttr "TradeFoundryPewterChill1.o" "TradeFoundryPewterChill.i1[1]";
connectAttr "TradeFoundryPewterBody.ocr" "TradeFoundryPewterChill0.i1";
connectAttr "TradeFoundryPewterInclusionGauge.ocr" "TradeFoundryPewterChill1.i1"
		;
connectAttr "TradeFoundryPewterChill.o1" "TradeFoundryPewterGas.c1r";
connectAttr "TradeFoundryPewterProcessGauge.ocr" "TradeFoundryPewterGas.c2r";
connectAttr "TradeFoundryPewterInclusionGauge.ocr" "TradeFoundryPewterGas.b";
connectAttr "TradeFoundryPewterMelt0.o" "TradeFoundryPewterMelt.i1[0]";
connectAttr "TradeFoundryPewterMelt1.o" "TradeFoundryPewterMelt.i1[1]";
connectAttr "TradeFoundryPewterMelt2.o" "TradeFoundryPewterMelt.i1[2]";
connectAttr "TradeFoundryPewterBody.ocr" "TradeFoundryPewterMelt0.i1";
connectAttr "TradeFoundryPewterProcessGauge.ocr" "TradeFoundryPewterMelt1.i1";
connectAttr "TradeFoundryPewterInclusionGauge.ocr" "TradeFoundryPewterMelt2.i1";
connectAttr "TradeFoundryPewterGrainGauge.ocr" "TradeFoundryPewterContact.c1r";
connectAttr "TradeFoundryPewterEdge.ocr" "TradeFoundryPewterContact.c2r";
connectAttr "TradeFoundryPewterProcessGauge.ocr" "TradeFoundryPewterContact.b";
connectAttr "TradeFoundryPewterBearing0.o" "TradeFoundryPewterBearing.i1[0]";
connectAttr "TradeFoundryPewterBearing1.o" "TradeFoundryPewterBearing.i1[1]";
connectAttr "TradeFoundryPewterBearing2.o" "TradeFoundryPewterBearing.i1[2]";
connectAttr "TradeFoundryPewterBearing3.o" "TradeFoundryPewterBearing.i1[3]";
connectAttr "TradeFoundryPewterGas.opr" "TradeFoundryPewterBearing0.i1";
connectAttr "TradeFoundryPewterContact.opr" "TradeFoundryPewterBearing1.i1";
connectAttr "TradeFoundryPewterEdge.ocr" "TradeFoundryPewterBearing2.i1";
connectAttr "TradeFoundryPewterInclusionGauge.ocr" "TradeFoundryPewterBearing3.i1"
		;
connectAttr "TradeFoundryPewterProfile0.o" "TradeFoundryPewterProfile.i1[0]";
connectAttr "TradeFoundryPewterProfile1.o" "TradeFoundryPewterProfile.i1[1]";
connectAttr "TradeFoundryPewterProfile2.o" "TradeFoundryPewterProfile.i1[2]";
connectAttr "TradeFoundryPewterGas.opr" "TradeFoundryPewterProfile0.i1";
connectAttr "TradeFoundryPewterContact.opr" "TradeFoundryPewterProfile1.i1";
connectAttr "TradeFoundryPewterGrainGauge.ocr" "TradeFoundryPewterProfile2.i1";
connectAttr "TradeFoundryPewterBodyColour0.o" "TradeFoundryPewterBodyColour.i1[0]"
		;
connectAttr "TradeFoundryPewterBodyColour1.o" "TradeFoundryPewterBodyColour.i1[1]"
		;
connectAttr "TradeFoundryPewterBodyColour2.o" "TradeFoundryPewterBodyColour.i1[2]"
		;
connectAttr "TradeFoundryPewterBodyColour3.o" "TradeFoundryPewterBodyColour.i1[3]"
		;
connectAttr "TradeFoundryPewterMelt.o1" "TradeFoundryPewterBodyColour0.i1";
connectAttr "TradeFoundryPewterProcessGauge.ocr" "TradeFoundryPewterBodyColour1.i1"
		;
connectAttr "TradeFoundryPewterContact.opr" "TradeFoundryPewterBodyColour2.i1";
connectAttr "TradeFoundryPewterEdge.ocr" "TradeFoundryPewterBodyColour3.i1";
connectAttr "TradeFoundryPewterBodyColour.o1" "TradeFoundryPewterPigment.v";
connectAttr "TradeFoundryPewterBearing.o1" "TradeFoundryPewterScatter.v";
connectAttr "TradeFoundryPewterPigment.oc" "TradeFoundryPewter.base_color";
connectAttr "TradeFoundryPewterScatter.ocr" "TradeFoundryPewter.specular_roughness"
		;
connectAttr "TradeFoundryPewterStrike.o" "TradeFoundryPewter.n";
connectAttr "TradeFoundryPewterProfile.o1" "TradeFoundryPewterStrike.bv";
connectAttr "TradeFoundryPewter.out" "TradeFoundryPewterSG.ss";
connectAttr "TradeFoundryPewterBenchShape.iog" "TradeFoundryPewterSG.dsm" -na;
connectAttr "TradeFoundryPewterSG.msg" "materialInfo17.sg";
connectAttr "TradeFoundryPewterProfile.o1" "TradeFoundryPewterReading.i1x";
connectAttr "TradeFoundryPewterScatter.ocr" "TradeFoundryPewterReading.i1y";
connectAttr "TradeFoundryBritanniaMetalBodyLayout.o" "TradeFoundryBritanniaMetalBody.uv"
		;
connectAttr "TradeFoundryBritanniaMetalBodyLayout.ofs" "TradeFoundryBritanniaMetalBody.fs"
		;
connectAttr "TradeFoundryBritanniaMetalProcessLayout.o" "TradeFoundryBritanniaMetalProcess.uv"
		;
connectAttr "TradeFoundryBritanniaMetalProcessLayout.ofs" "TradeFoundryBritanniaMetalProcess.fs"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionChart.o" "TradeFoundryBritanniaMetalInclusion.uv"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionChart.ofs" "TradeFoundryBritanniaMetalInclusion.fs"
		;
connectAttr "TradeFoundryBritanniaMetalInclusion.ocr" "TradeFoundryBritanniaMetalInclusionGauge.v"
		;
connectAttr "TradeFoundryBritanniaMetalGrainLayout.o" "TradeFoundryBritanniaMetalGrain.uv"
		;
connectAttr "TradeFoundryBritanniaMetalGrainLayout.ofs" "TradeFoundryBritanniaMetalGrain.fs"
		;
connectAttr "TradeFoundryBritanniaMetalEdgeLayout.o" "TradeFoundryBritanniaMetalEdge.uv"
		;
connectAttr "TradeFoundryBritanniaMetalEdgeLayout.ofs" "TradeFoundryBritanniaMetalEdge.fs"
		;
connectAttr "TradeFoundryBritanniaMetalBody.ocr" "TradeFoundryBritanniaMetalCords.c1r"
		;
connectAttr "TradeFoundryBritanniaMetalProcess.ocr" "TradeFoundryBritanniaMetalCords.c2r"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionGauge.ocr" "TradeFoundryBritanniaMetalCords.b"
		;
connectAttr "TradeFoundryBritanniaMetalSweep0.o" "TradeFoundryBritanniaMetalSweep.i1[0]"
		;
connectAttr "TradeFoundryBritanniaMetalSweep1.o" "TradeFoundryBritanniaMetalSweep.i1[1]"
		;
connectAttr "TradeFoundryBritanniaMetalSweep2.o" "TradeFoundryBritanniaMetalSweep.i1[2]"
		;
connectAttr "TradeFoundryBritanniaMetalCords.opr" "TradeFoundryBritanniaMetalSweep0.i1"
		;
connectAttr "TradeFoundryBritanniaMetalBody.ocr" "TradeFoundryBritanniaMetalSweep1.i1"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionGauge.ocr" "TradeFoundryBritanniaMetalSweep2.i1"
		;
connectAttr "TradeFoundryBritanniaMetalGather0.o" "TradeFoundryBritanniaMetalGather.i1[0]"
		;
connectAttr "TradeFoundryBritanniaMetalGather1.o" "TradeFoundryBritanniaMetalGather.i1[1]"
		;
connectAttr "TradeFoundryBritanniaMetalGather2.o" "TradeFoundryBritanniaMetalGather.i1[2]"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionGauge.ocr" "TradeFoundryBritanniaMetalGather0.i1"
		;
connectAttr "TradeFoundryBritanniaMetalProcess.ocr" "TradeFoundryBritanniaMetalGather1.i1"
		;
connectAttr "TradeFoundryBritanniaMetalBody.ocr" "TradeFoundryBritanniaMetalGather2.i1"
		;
connectAttr "TradeFoundryBritanniaMetalGrain.ocr" "TradeFoundryBritanniaMetalContact.c1r"
		;
connectAttr "TradeFoundryBritanniaMetalEdge.ocr" "TradeFoundryBritanniaMetalContact.c2r"
		;
connectAttr "TradeFoundryBritanniaMetalProcess.ocr" "TradeFoundryBritanniaMetalContact.b"
		;
connectAttr "TradeFoundryBritanniaMetalBearing0.o" "TradeFoundryBritanniaMetalBearing.i1[0]"
		;
connectAttr "TradeFoundryBritanniaMetalBearing1.o" "TradeFoundryBritanniaMetalBearing.i1[1]"
		;
connectAttr "TradeFoundryBritanniaMetalBearing2.o" "TradeFoundryBritanniaMetalBearing.i1[2]"
		;
connectAttr "TradeFoundryBritanniaMetalBearing3.o" "TradeFoundryBritanniaMetalBearing.i1[3]"
		;
connectAttr "TradeFoundryBritanniaMetalSweep.o1" "TradeFoundryBritanniaMetalBearing0.i1"
		;
connectAttr "TradeFoundryBritanniaMetalContact.opr" "TradeFoundryBritanniaMetalBearing1.i1"
		;
connectAttr "TradeFoundryBritanniaMetalEdge.ocr" "TradeFoundryBritanniaMetalBearing2.i1"
		;
connectAttr "TradeFoundryBritanniaMetalInclusionGauge.ocr" "TradeFoundryBritanniaMetalBearing3.i1"
		;
connectAttr "TradeFoundryBritanniaMetalProfile0.o" "TradeFoundryBritanniaMetalProfile.i1[0]"
		;
connectAttr "TradeFoundryBritanniaMetalProfile1.o" "TradeFoundryBritanniaMetalProfile.i1[1]"
		;
connectAttr "TradeFoundryBritanniaMetalProfile2.o" "TradeFoundryBritanniaMetalProfile.i1[2]"
		;
connectAttr "TradeFoundryBritanniaMetalSweep.o1" "TradeFoundryBritanniaMetalProfile0.i1"
		;
connectAttr "TradeFoundryBritanniaMetalContact.opr" "TradeFoundryBritanniaMetalProfile1.i1"
		;
connectAttr "TradeFoundryBritanniaMetalGrain.ocr" "TradeFoundryBritanniaMetalProfile2.i1"
		;
connectAttr "TradeFoundryBritanniaMetalBodyColour0.o" "TradeFoundryBritanniaMetalBodyColour.i1[0]"
		;
connectAttr "TradeFoundryBritanniaMetalBodyColour1.o" "TradeFoundryBritanniaMetalBodyColour.i1[1]"
		;
connectAttr "TradeFoundryBritanniaMetalBodyColour2.o" "TradeFoundryBritanniaMetalBodyColour.i1[2]"
		;
connectAttr "TradeFoundryBritanniaMetalBodyColour3.o" "TradeFoundryBritanniaMetalBodyColour.i1[3]"
		;
connectAttr "TradeFoundryBritanniaMetalGather.o1" "TradeFoundryBritanniaMetalBodyColour0.i1"
		;
connectAttr "TradeFoundryBritanniaMetalProcess.ocr" "TradeFoundryBritanniaMetalBodyColour1.i1"
		;
connectAttr "TradeFoundryBritanniaMetalContact.opr" "TradeFoundryBritanniaMetalBodyColour2.i1"
		;
connectAttr "TradeFoundryBritanniaMetalEdge.ocr" "TradeFoundryBritanniaMetalBodyColour3.i1"
		;
connectAttr "TradeFoundryBritanniaMetalBodyColour.o1" "TradeFoundryBritanniaMetalPigment.v"
		;
connectAttr "TradeFoundryBritanniaMetalBearing.o1" "TradeFoundryBritanniaMetalScatter.v"
		;
connectAttr "TradeFoundryBritanniaMetalPigment.oc" "TradeFoundryBritanniaMetal.base_color"
		;
connectAttr "TradeFoundryBritanniaMetalScatter.ocr" "TradeFoundryBritanniaMetal.specular_roughness"
		;
connectAttr "TradeFoundryBritanniaMetalStrike.o" "TradeFoundryBritanniaMetal.n";
connectAttr "TradeFoundryBritanniaMetalProfile.o1" "TradeFoundryBritanniaMetalStrike.bv"
		;
connectAttr "TradeFoundryBritanniaMetal.out" "TradeFoundryBritanniaMetalSG.ss";
connectAttr "TradeFoundryBritanniaMetalBenchShape.iog" "TradeFoundryBritanniaMetalSG.dsm"
		 -na;
connectAttr "TradeFoundryBritanniaMetalSG.msg" "materialInfo18.sg";
connectAttr "TradeFoundryBritanniaMetalProfile.o1" "TradeFoundryBritanniaMetalReading.i1x"
		;
connectAttr "TradeFoundryBritanniaMetalScatter.ocr" "TradeFoundryBritanniaMetalReading.i1y"
		;
connectAttr "TradeFoundrySolderBodyLayout.o" "TradeFoundrySolderBody.uv";
connectAttr "TradeFoundrySolderBodyLayout.ofs" "TradeFoundrySolderBody.fs";
connectAttr "TradeFoundrySolderProcessLayout.o" "TradeFoundrySolderProcess.uv";
connectAttr "TradeFoundrySolderProcessLayout.ofs" "TradeFoundrySolderProcess.fs"
		;
connectAttr "TradeFoundrySolderInclusionChart.o" "TradeFoundrySolderInclusion.uv"
		;
connectAttr "TradeFoundrySolderInclusionChart.ofs" "TradeFoundrySolderInclusion.fs"
		;
connectAttr "TradeFoundrySolderInclusion.ocr" "TradeFoundrySolderInclusionGauge.v"
		;
connectAttr "TradeFoundrySolderGrainChart.o" "TradeFoundrySolderGrain.uv";
connectAttr "TradeFoundrySolderGrainChart.ofs" "TradeFoundrySolderGrain.fs";
connectAttr "TradeFoundrySolderGrain.ocr" "TradeFoundrySolderGrainGauge.v";
connectAttr "TradeFoundrySolderEdgeChart.o" "TradeFoundrySolderEdge.uv";
connectAttr "TradeFoundrySolderEdgeChart.ofs" "TradeFoundrySolderEdge.fs";
connectAttr "TradeFoundrySolderEdge.ocr" "TradeFoundrySolderEdgeGauge.v";
connectAttr "TradeFoundrySolderChill0.o" "TradeFoundrySolderChill.i1[0]";
connectAttr "TradeFoundrySolderChill1.o" "TradeFoundrySolderChill.i1[1]";
connectAttr "TradeFoundrySolderBody.ocr" "TradeFoundrySolderChill0.i1";
connectAttr "TradeFoundrySolderInclusionGauge.ocr" "TradeFoundrySolderChill1.i1"
		;
connectAttr "TradeFoundrySolderChill.o1" "TradeFoundrySolderGas.c1r";
connectAttr "TradeFoundrySolderProcess.ocr" "TradeFoundrySolderGas.c2r";
connectAttr "TradeFoundrySolderInclusionGauge.ocr" "TradeFoundrySolderGas.b";
connectAttr "TradeFoundrySolderMelt0.o" "TradeFoundrySolderMelt.i1[0]";
connectAttr "TradeFoundrySolderMelt1.o" "TradeFoundrySolderMelt.i1[1]";
connectAttr "TradeFoundrySolderMelt2.o" "TradeFoundrySolderMelt.i1[2]";
connectAttr "TradeFoundrySolderBody.ocr" "TradeFoundrySolderMelt0.i1";
connectAttr "TradeFoundrySolderProcess.ocr" "TradeFoundrySolderMelt1.i1";
connectAttr "TradeFoundrySolderInclusionGauge.ocr" "TradeFoundrySolderMelt2.i1";
connectAttr "TradeFoundrySolderGrainGauge.ocr" "TradeFoundrySolderContact.c1r";
connectAttr "TradeFoundrySolderEdgeGauge.ocr" "TradeFoundrySolderContact.c2r";
connectAttr "TradeFoundrySolderProcess.ocr" "TradeFoundrySolderContact.b";
connectAttr "TradeFoundrySolderBearing0.o" "TradeFoundrySolderBearing.i1[0]";
connectAttr "TradeFoundrySolderBearing1.o" "TradeFoundrySolderBearing.i1[1]";
connectAttr "TradeFoundrySolderBearing2.o" "TradeFoundrySolderBearing.i1[2]";
connectAttr "TradeFoundrySolderBearing3.o" "TradeFoundrySolderBearing.i1[3]";
connectAttr "TradeFoundrySolderGas.opr" "TradeFoundrySolderBearing0.i1";
connectAttr "TradeFoundrySolderContact.opr" "TradeFoundrySolderBearing1.i1";
connectAttr "TradeFoundrySolderEdgeGauge.ocr" "TradeFoundrySolderBearing2.i1";
connectAttr "TradeFoundrySolderInclusionGauge.ocr" "TradeFoundrySolderBearing3.i1"
		;
connectAttr "TradeFoundrySolderProfile0.o" "TradeFoundrySolderProfile.i1[0]";
connectAttr "TradeFoundrySolderProfile1.o" "TradeFoundrySolderProfile.i1[1]";
connectAttr "TradeFoundrySolderProfile2.o" "TradeFoundrySolderProfile.i1[2]";
connectAttr "TradeFoundrySolderGas.opr" "TradeFoundrySolderProfile0.i1";
connectAttr "TradeFoundrySolderContact.opr" "TradeFoundrySolderProfile1.i1";
connectAttr "TradeFoundrySolderGrainGauge.ocr" "TradeFoundrySolderProfile2.i1";
connectAttr "TradeFoundrySolderBodyColour0.o" "TradeFoundrySolderBodyColour.i1[0]"
		;
connectAttr "TradeFoundrySolderBodyColour1.o" "TradeFoundrySolderBodyColour.i1[1]"
		;
connectAttr "TradeFoundrySolderBodyColour2.o" "TradeFoundrySolderBodyColour.i1[2]"
		;
connectAttr "TradeFoundrySolderBodyColour3.o" "TradeFoundrySolderBodyColour.i1[3]"
		;
connectAttr "TradeFoundrySolderMelt.o1" "TradeFoundrySolderBodyColour0.i1";
connectAttr "TradeFoundrySolderProcess.ocr" "TradeFoundrySolderBodyColour1.i1";
connectAttr "TradeFoundrySolderContact.opr" "TradeFoundrySolderBodyColour2.i1";
connectAttr "TradeFoundrySolderEdgeGauge.ocr" "TradeFoundrySolderBodyColour3.i1"
		;
connectAttr "TradeFoundrySolderBodyColour.o1" "TradeFoundrySolderPigment.v";
connectAttr "TradeFoundrySolderBearing.o1" "TradeFoundrySolderScatter.v";
connectAttr "TradeFoundrySolderPigment.oc" "TradeFoundrySolder.base_color";
connectAttr "TradeFoundrySolderScatter.ocr" "TradeFoundrySolder.specular_roughness"
		;
connectAttr "TradeFoundrySolderStrike.o" "TradeFoundrySolder.n";
connectAttr "TradeFoundrySolderProfile.o1" "TradeFoundrySolderStrike.bv";
connectAttr "TradeFoundrySolder.out" "TradeFoundrySolderSG.ss";
connectAttr "TradeFoundrySolderBenchShape.iog" "TradeFoundrySolderSG.dsm" -na;
connectAttr "TradeFoundrySolderSG.msg" "materialInfo19.sg";
connectAttr "TradeFoundrySolderProfile.o1" "TradeFoundrySolderReading.i1x";
connectAttr "TradeFoundrySolderScatter.ocr" "TradeFoundrySolderReading.i1y";
connectAttr "TradeFoundryGraphiteBodyChart.o" "TradeFoundryGraphiteBody.uv";
connectAttr "TradeFoundryGraphiteBodyChart.ofs" "TradeFoundryGraphiteBody.fs";
connectAttr "TradeFoundryGraphiteBody.ocr" "TradeFoundryGraphiteBodyGauge.v";
connectAttr "TradeFoundryGraphiteProcessChart.o" "TradeFoundryGraphiteProcess.uv"
		;
connectAttr "TradeFoundryGraphiteProcessChart.ofs" "TradeFoundryGraphiteProcess.fs"
		;
connectAttr "TradeFoundryGraphiteProcess.ocr" "TradeFoundryGraphiteProcessGauge.v"
		;
connectAttr "TradeFoundryGraphiteInclusionChart.o" "TradeFoundryGraphiteInclusion.uv"
		;
connectAttr "TradeFoundryGraphiteInclusionChart.ofs" "TradeFoundryGraphiteInclusion.fs"
		;
connectAttr "TradeFoundryGraphiteInclusion.ocr" "TradeFoundryGraphiteInclusionGauge.v"
		;
connectAttr "TradeFoundryGraphiteGrainLayout.o" "TradeFoundryGraphiteGrain.uv";
connectAttr "TradeFoundryGraphiteGrainLayout.ofs" "TradeFoundryGraphiteGrain.fs"
		;
connectAttr "TradeFoundryGraphiteEdgeChart.o" "TradeFoundryGraphiteEdge.uv";
connectAttr "TradeFoundryGraphiteEdgeChart.ofs" "TradeFoundryGraphiteEdge.fs";
connectAttr "TradeFoundryGraphiteEdge.ocr" "TradeFoundryGraphiteEdgeGauge.v";
connectAttr "TradeFoundryGraphiteBodyGauge.ocr" "TradeFoundryGraphiteContour.v";
connectAttr "TradeFoundryGraphiteContour.ocr" "TradeFoundryGraphitePlies.c1r";
connectAttr "TradeFoundryGraphiteInclusionGauge.ocr" "TradeFoundryGraphitePlies.c2r"
		;
connectAttr "TradeFoundryGraphiteProcessGauge.ocr" "TradeFoundryGraphitePlies.b"
		;
connectAttr "TradeFoundryGraphiteStack0.o" "TradeFoundryGraphiteStack.i1[0]";
connectAttr "TradeFoundryGraphiteStack1.o" "TradeFoundryGraphiteStack.i1[1]";
connectAttr "TradeFoundryGraphiteStack2.o" "TradeFoundryGraphiteStack.i1[2]";
connectAttr "TradeFoundryGraphiteProcessGauge.ocr" "TradeFoundryGraphiteStack0.i1"
		;
connectAttr "TradeFoundryGraphiteContour.ocr" "TradeFoundryGraphiteStack1.i1";
connectAttr "TradeFoundryGraphiteInclusionGauge.ocr" "TradeFoundryGraphiteStack2.i1"
		;
connectAttr "TradeFoundryGraphiteGrain.ocr" "TradeFoundryGraphiteContact.c1r";
connectAttr "TradeFoundryGraphiteEdgeGauge.ocr" "TradeFoundryGraphiteContact.c2r"
		;
connectAttr "TradeFoundryGraphiteProcessGauge.ocr" "TradeFoundryGraphiteContact.b"
		;
connectAttr "TradeFoundryGraphiteBearing0.o" "TradeFoundryGraphiteBearing.i1[0]"
		;
connectAttr "TradeFoundryGraphiteBearing1.o" "TradeFoundryGraphiteBearing.i1[1]"
		;
connectAttr "TradeFoundryGraphiteBearing2.o" "TradeFoundryGraphiteBearing.i1[2]"
		;
connectAttr "TradeFoundryGraphiteBearing3.o" "TradeFoundryGraphiteBearing.i1[3]"
		;
connectAttr "TradeFoundryGraphitePlies.opr" "TradeFoundryGraphiteBearing0.i1";
connectAttr "TradeFoundryGraphiteContact.opr" "TradeFoundryGraphiteBearing1.i1";
connectAttr "TradeFoundryGraphiteEdgeGauge.ocr" "TradeFoundryGraphiteBearing2.i1"
		;
connectAttr "TradeFoundryGraphiteInclusionGauge.ocr" "TradeFoundryGraphiteBearing3.i1"
		;
connectAttr "TradeFoundryGraphiteProfile0.o" "TradeFoundryGraphiteProfile.i1[0]"
		;
connectAttr "TradeFoundryGraphiteProfile1.o" "TradeFoundryGraphiteProfile.i1[1]"
		;
connectAttr "TradeFoundryGraphiteProfile2.o" "TradeFoundryGraphiteProfile.i1[2]"
		;
connectAttr "TradeFoundryGraphitePlies.opr" "TradeFoundryGraphiteProfile0.i1";
connectAttr "TradeFoundryGraphiteContact.opr" "TradeFoundryGraphiteProfile1.i1";
connectAttr "TradeFoundryGraphiteGrain.ocr" "TradeFoundryGraphiteProfile2.i1";
connectAttr "TradeFoundryGraphiteBodyColour0.o" "TradeFoundryGraphiteBodyColour.i1[0]"
		;
connectAttr "TradeFoundryGraphiteBodyColour1.o" "TradeFoundryGraphiteBodyColour.i1[1]"
		;
connectAttr "TradeFoundryGraphiteBodyColour2.o" "TradeFoundryGraphiteBodyColour.i1[2]"
		;
connectAttr "TradeFoundryGraphiteBodyColour3.o" "TradeFoundryGraphiteBodyColour.i1[3]"
		;
connectAttr "TradeFoundryGraphiteStack.o1" "TradeFoundryGraphiteBodyColour0.i1";
connectAttr "TradeFoundryGraphiteProcessGauge.ocr" "TradeFoundryGraphiteBodyColour1.i1"
		;
connectAttr "TradeFoundryGraphiteContact.opr" "TradeFoundryGraphiteBodyColour2.i1"
		;
connectAttr "TradeFoundryGraphiteEdgeGauge.ocr" "TradeFoundryGraphiteBodyColour3.i1"
		;
connectAttr "TradeFoundryGraphiteBodyColour.o1" "TradeFoundryGraphitePigment.v";
connectAttr "TradeFoundryGraphiteBearing.o1" "TradeFoundryGraphiteScatter.v";
connectAttr "TradeFoundryGraphitePigment.oc" "TradeFoundryGraphite.base_color";
connectAttr "TradeFoundryGraphiteScatter.ocr" "TradeFoundryGraphite.specular_roughness"
		;
connectAttr "TradeFoundryGraphiteStrike.o" "TradeFoundryGraphite.n";
connectAttr "TradeFoundryGraphiteProfile.o1" "TradeFoundryGraphiteStrike.bv";
connectAttr "TradeFoundryGraphite.out" "TradeFoundryGraphiteSG.ss";
connectAttr "TradeFoundryGraphiteBenchShape.iog" "TradeFoundryGraphiteSG.dsm" -na
		;
connectAttr "TradeFoundryGraphiteSG.msg" "materialInfo20.sg";
connectAttr "TradeFoundryGraphiteProfile.o1" "TradeFoundryGraphiteReading.i1x";
connectAttr "TradeFoundryGraphiteScatter.ocr" "TradeFoundryGraphiteReading.i1y";
connectAttr "TradeFoundryBlackleadStovePolishBodyLayout.o" "TradeFoundryBlackleadStovePolishBody.uv"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyLayout.ofs" "TradeFoundryBlackleadStovePolishBody.fs"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcessLayout.o" "TradeFoundryBlackleadStovePolishProcess.uv"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcessLayout.ofs" "TradeFoundryBlackleadStovePolishProcess.fs"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusionChart.o" "TradeFoundryBlackleadStovePolishInclusion.uv"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusionChart.ofs" "TradeFoundryBlackleadStovePolishInclusion.fs"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusion.ocr" "TradeFoundryBlackleadStovePolishInclusionGauge.v"
		;
connectAttr "TradeFoundryBlackleadStovePolishGrainLayout.o" "TradeFoundryBlackleadStovePolishGrain.uv"
		;
connectAttr "TradeFoundryBlackleadStovePolishGrainLayout.ofs" "TradeFoundryBlackleadStovePolishGrain.fs"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdgeChart.o" "TradeFoundryBlackleadStovePolishEdge.uv"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdgeChart.ofs" "TradeFoundryBlackleadStovePolishEdge.fs"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdge.ocr" "TradeFoundryBlackleadStovePolishEdgeGauge.v"
		;
connectAttr "TradeFoundryBlackleadStovePolishBody.ocr" "TradeFoundryBlackleadStovePolishCarry.c1r"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusionGauge.ocr" "TradeFoundryBlackleadStovePolishCarry.c2r"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcess.ocr" "TradeFoundryBlackleadStovePolishCarry.b"
		;
connectAttr "TradeFoundryBlackleadStovePolishBristles0.o" "TradeFoundryBlackleadStovePolishBristles.i1[0]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBristles1.o" "TradeFoundryBlackleadStovePolishBristles.i1[1]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBristles2.o" "TradeFoundryBlackleadStovePolishBristles.i1[2]"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcess.ocr" "TradeFoundryBlackleadStovePolishBristles0.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishCarry.opr" "TradeFoundryBlackleadStovePolishBristles1.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusionGauge.ocr" "TradeFoundryBlackleadStovePolishBristles2.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishGlaze0.o" "TradeFoundryBlackleadStovePolishGlaze.i1[0]"
		;
connectAttr "TradeFoundryBlackleadStovePolishGlaze1.o" "TradeFoundryBlackleadStovePolishGlaze.i1[1]"
		;
connectAttr "TradeFoundryBlackleadStovePolishCarry.opr" "TradeFoundryBlackleadStovePolishGlaze0.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishBody.ocr" "TradeFoundryBlackleadStovePolishGlaze1.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishGrain.ocr" "TradeFoundryBlackleadStovePolishContact.c1r"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdgeGauge.ocr" "TradeFoundryBlackleadStovePolishContact.c2r"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcess.ocr" "TradeFoundryBlackleadStovePolishContact.b"
		;
connectAttr "TradeFoundryBlackleadStovePolishBearing0.o" "TradeFoundryBlackleadStovePolishBearing.i1[0]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBearing1.o" "TradeFoundryBlackleadStovePolishBearing.i1[1]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBearing2.o" "TradeFoundryBlackleadStovePolishBearing.i1[2]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBearing3.o" "TradeFoundryBlackleadStovePolishBearing.i1[3]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBristles.o1" "TradeFoundryBlackleadStovePolishBearing0.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishContact.opr" "TradeFoundryBlackleadStovePolishBearing1.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdgeGauge.ocr" "TradeFoundryBlackleadStovePolishBearing2.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishInclusionGauge.ocr" "TradeFoundryBlackleadStovePolishBearing3.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishProfile0.o" "TradeFoundryBlackleadStovePolishProfile.i1[0]"
		;
connectAttr "TradeFoundryBlackleadStovePolishProfile1.o" "TradeFoundryBlackleadStovePolishProfile.i1[1]"
		;
connectAttr "TradeFoundryBlackleadStovePolishProfile2.o" "TradeFoundryBlackleadStovePolishProfile.i1[2]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBristles.o1" "TradeFoundryBlackleadStovePolishProfile0.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishContact.opr" "TradeFoundryBlackleadStovePolishProfile1.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishGrain.ocr" "TradeFoundryBlackleadStovePolishProfile2.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour0.o" "TradeFoundryBlackleadStovePolishBodyColour.i1[0]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour1.o" "TradeFoundryBlackleadStovePolishBodyColour.i1[1]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour2.o" "TradeFoundryBlackleadStovePolishBodyColour.i1[2]"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour3.o" "TradeFoundryBlackleadStovePolishBodyColour.i1[3]"
		;
connectAttr "TradeFoundryBlackleadStovePolishGlaze.o1" "TradeFoundryBlackleadStovePolishBodyColour0.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishProcess.ocr" "TradeFoundryBlackleadStovePolishBodyColour1.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishContact.opr" "TradeFoundryBlackleadStovePolishBodyColour2.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishEdgeGauge.ocr" "TradeFoundryBlackleadStovePolishBodyColour3.i1"
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour.o1" "TradeFoundryBlackleadStovePolishPigment.v"
		;
connectAttr "TradeFoundryBlackleadStovePolishBearing.o1" "TradeFoundryBlackleadStovePolishScatter.v"
		;
connectAttr "TradeFoundryBlackleadStovePolishPigment.oc" "TradeFoundryBlackleadStovePolish.base_color"
		;
connectAttr "TradeFoundryBlackleadStovePolishScatter.ocr" "TradeFoundryBlackleadStovePolish.specular_roughness"
		;
connectAttr "TradeFoundryBlackleadStovePolishStrike.o" "TradeFoundryBlackleadStovePolish.n"
		;
connectAttr "TradeFoundryBlackleadStovePolishProfile.o1" "TradeFoundryBlackleadStovePolishStrike.bv"
		;
connectAttr "TradeFoundryBlackleadStovePolish.out" "TradeFoundryBlackleadStovePolishSG.ss"
		;
connectAttr "TradeFoundryBlackleadStovePolishBenchShape.iog" "TradeFoundryBlackleadStovePolishSG.dsm"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishSG.msg" "materialInfo21.sg";
connectAttr "TradeFoundryBlackleadStovePolishProfile.o1" "TradeFoundryBlackleadStovePolishReading.i1x"
		;
connectAttr "TradeFoundryBlackleadStovePolishScatter.ocr" "TradeFoundryBlackleadStovePolishReading.i1y"
		;
connectAttr "TradeFoundryCoalClinkerBodyChart.o" "TradeFoundryCoalClinkerBody.uv"
		;
connectAttr "TradeFoundryCoalClinkerBodyChart.ofs" "TradeFoundryCoalClinkerBody.fs"
		;
connectAttr "TradeFoundryCoalClinkerBody.ocr" "TradeFoundryCoalClinkerBodyGauge.v"
		;
connectAttr "TradeFoundryCoalClinkerProcessChart.o" "TradeFoundryCoalClinkerProcess.uv"
		;
connectAttr "TradeFoundryCoalClinkerProcessChart.ofs" "TradeFoundryCoalClinkerProcess.fs"
		;
connectAttr "TradeFoundryCoalClinkerProcess.ocr" "TradeFoundryCoalClinkerProcessGauge.v"
		;
connectAttr "TradeFoundryCoalClinkerInclusionChart.o" "TradeFoundryCoalClinkerInclusion.uv"
		;
connectAttr "TradeFoundryCoalClinkerInclusionChart.ofs" "TradeFoundryCoalClinkerInclusion.fs"
		;
connectAttr "TradeFoundryCoalClinkerInclusion.ocr" "TradeFoundryCoalClinkerInclusionGauge.v"
		;
connectAttr "TradeFoundryCoalClinkerGrainLayout.o" "TradeFoundryCoalClinkerGrain.uv"
		;
connectAttr "TradeFoundryCoalClinkerGrainLayout.ofs" "TradeFoundryCoalClinkerGrain.fs"
		;
connectAttr "TradeFoundryCoalClinkerEdgeChart.o" "TradeFoundryCoalClinkerEdge.uv"
		;
connectAttr "TradeFoundryCoalClinkerEdgeChart.ofs" "TradeFoundryCoalClinkerEdge.fs"
		;
connectAttr "TradeFoundryCoalClinkerEdge.ocr" "TradeFoundryCoalClinkerEdgeGauge.v"
		;
connectAttr "TradeFoundryCoalClinkerChill0.o" "TradeFoundryCoalClinkerChill.i1[0]"
		;
connectAttr "TradeFoundryCoalClinkerChill1.o" "TradeFoundryCoalClinkerChill.i1[1]"
		;
connectAttr "TradeFoundryCoalClinkerBodyGauge.ocr" "TradeFoundryCoalClinkerChill0.i1"
		;
connectAttr "TradeFoundryCoalClinkerInclusionGauge.ocr" "TradeFoundryCoalClinkerChill1.i1"
		;
connectAttr "TradeFoundryCoalClinkerChill.o1" "TradeFoundryCoalClinkerGas.c1r";
connectAttr "TradeFoundryCoalClinkerProcessGauge.ocr" "TradeFoundryCoalClinkerGas.c2r"
		;
connectAttr "TradeFoundryCoalClinkerInclusionGauge.ocr" "TradeFoundryCoalClinkerGas.b"
		;
connectAttr "TradeFoundryCoalClinkerMelt0.o" "TradeFoundryCoalClinkerMelt.i1[0]"
		;
connectAttr "TradeFoundryCoalClinkerMelt1.o" "TradeFoundryCoalClinkerMelt.i1[1]"
		;
connectAttr "TradeFoundryCoalClinkerMelt2.o" "TradeFoundryCoalClinkerMelt.i1[2]"
		;
connectAttr "TradeFoundryCoalClinkerBodyGauge.ocr" "TradeFoundryCoalClinkerMelt0.i1"
		;
connectAttr "TradeFoundryCoalClinkerProcessGauge.ocr" "TradeFoundryCoalClinkerMelt1.i1"
		;
connectAttr "TradeFoundryCoalClinkerInclusionGauge.ocr" "TradeFoundryCoalClinkerMelt2.i1"
		;
connectAttr "TradeFoundryCoalClinkerGrain.ocr" "TradeFoundryCoalClinkerContact.c1r"
		;
connectAttr "TradeFoundryCoalClinkerEdgeGauge.ocr" "TradeFoundryCoalClinkerContact.c2r"
		;
connectAttr "TradeFoundryCoalClinkerProcessGauge.ocr" "TradeFoundryCoalClinkerContact.b"
		;
connectAttr "TradeFoundryCoalClinkerBearing0.o" "TradeFoundryCoalClinkerBearing.i1[0]"
		;
connectAttr "TradeFoundryCoalClinkerBearing1.o" "TradeFoundryCoalClinkerBearing.i1[1]"
		;
connectAttr "TradeFoundryCoalClinkerBearing2.o" "TradeFoundryCoalClinkerBearing.i1[2]"
		;
connectAttr "TradeFoundryCoalClinkerBearing3.o" "TradeFoundryCoalClinkerBearing.i1[3]"
		;
connectAttr "TradeFoundryCoalClinkerGas.opr" "TradeFoundryCoalClinkerBearing0.i1"
		;
connectAttr "TradeFoundryCoalClinkerContact.opr" "TradeFoundryCoalClinkerBearing1.i1"
		;
connectAttr "TradeFoundryCoalClinkerEdgeGauge.ocr" "TradeFoundryCoalClinkerBearing2.i1"
		;
connectAttr "TradeFoundryCoalClinkerInclusionGauge.ocr" "TradeFoundryCoalClinkerBearing3.i1"
		;
connectAttr "TradeFoundryCoalClinkerProfile0.o" "TradeFoundryCoalClinkerProfile.i1[0]"
		;
connectAttr "TradeFoundryCoalClinkerProfile1.o" "TradeFoundryCoalClinkerProfile.i1[1]"
		;
connectAttr "TradeFoundryCoalClinkerProfile2.o" "TradeFoundryCoalClinkerProfile.i1[2]"
		;
connectAttr "TradeFoundryCoalClinkerGas.opr" "TradeFoundryCoalClinkerProfile0.i1"
		;
connectAttr "TradeFoundryCoalClinkerContact.opr" "TradeFoundryCoalClinkerProfile1.i1"
		;
connectAttr "TradeFoundryCoalClinkerGrain.ocr" "TradeFoundryCoalClinkerProfile2.i1"
		;
connectAttr "TradeFoundryCoalClinkerBodyColour0.o" "TradeFoundryCoalClinkerBodyColour.i1[0]"
		;
connectAttr "TradeFoundryCoalClinkerBodyColour1.o" "TradeFoundryCoalClinkerBodyColour.i1[1]"
		;
connectAttr "TradeFoundryCoalClinkerBodyColour2.o" "TradeFoundryCoalClinkerBodyColour.i1[2]"
		;
connectAttr "TradeFoundryCoalClinkerBodyColour3.o" "TradeFoundryCoalClinkerBodyColour.i1[3]"
		;
connectAttr "TradeFoundryCoalClinkerMelt.o1" "TradeFoundryCoalClinkerBodyColour0.i1"
		;
connectAttr "TradeFoundryCoalClinkerProcessGauge.ocr" "TradeFoundryCoalClinkerBodyColour1.i1"
		;
connectAttr "TradeFoundryCoalClinkerContact.opr" "TradeFoundryCoalClinkerBodyColour2.i1"
		;
connectAttr "TradeFoundryCoalClinkerEdgeGauge.ocr" "TradeFoundryCoalClinkerBodyColour3.i1"
		;
connectAttr "TradeFoundryCoalClinkerBodyColour.o1" "TradeFoundryCoalClinkerPigment.v"
		;
connectAttr "TradeFoundryCoalClinkerBearing.o1" "TradeFoundryCoalClinkerScatter.v"
		;
connectAttr "TradeFoundryCoalClinkerPigment.oc" "TradeFoundryCoalClinker.base_color"
		;
connectAttr "TradeFoundryCoalClinkerScatter.ocr" "TradeFoundryCoalClinker.specular_roughness"
		;
connectAttr "TradeFoundryCoalClinkerStrike.o" "TradeFoundryCoalClinker.n";
connectAttr "TradeFoundryCoalClinkerProfile.o1" "TradeFoundryCoalClinkerStrike.bv"
		;
connectAttr "TradeFoundryCoalClinker.out" "TradeFoundryCoalClinkerSG.ss";
connectAttr "TradeFoundryCoalClinkerBenchShape.iog" "TradeFoundryCoalClinkerSG.dsm"
		 -na;
connectAttr "TradeFoundryCoalClinkerSG.msg" "materialInfo22.sg";
connectAttr "TradeFoundryCoalClinkerProfile.o1" "TradeFoundryCoalClinkerReading.i1x"
		;
connectAttr "TradeFoundryCoalClinkerScatter.ocr" "TradeFoundryCoalClinkerReading.i1y"
		;
connectAttr "TradeFoundryForgeScaleBodyChart.o" "TradeFoundryForgeScaleBody.uv";
connectAttr "TradeFoundryForgeScaleBodyChart.ofs" "TradeFoundryForgeScaleBody.fs"
		;
connectAttr "TradeFoundryForgeScaleBody.ocr" "TradeFoundryForgeScaleBodyGauge.v"
		;
connectAttr "TradeFoundryForgeScaleProcessLayout.o" "TradeFoundryForgeScaleProcess.uv"
		;
connectAttr "TradeFoundryForgeScaleProcessLayout.ofs" "TradeFoundryForgeScaleProcess.fs"
		;
connectAttr "TradeFoundryForgeScaleInclusionChart.o" "TradeFoundryForgeScaleInclusion.uv"
		;
connectAttr "TradeFoundryForgeScaleInclusionChart.ofs" "TradeFoundryForgeScaleInclusion.fs"
		;
connectAttr "TradeFoundryForgeScaleInclusion.ocr" "TradeFoundryForgeScaleInclusionGauge.v"
		;
connectAttr "TradeFoundryForgeScaleGrainChart.o" "TradeFoundryForgeScaleGrain.uv"
		;
connectAttr "TradeFoundryForgeScaleGrainChart.ofs" "TradeFoundryForgeScaleGrain.fs"
		;
connectAttr "TradeFoundryForgeScaleGrain.ocr" "TradeFoundryForgeScaleGrainGauge.v"
		;
connectAttr "TradeFoundryForgeScaleEdgeChart.o" "TradeFoundryForgeScaleEdge.uv";
connectAttr "TradeFoundryForgeScaleEdgeChart.ofs" "TradeFoundryForgeScaleEdge.fs"
		;
connectAttr "TradeFoundryForgeScaleEdge.ocr" "TradeFoundryForgeScaleEdgeGauge.v"
		;
connectAttr "TradeFoundryForgeScaleInclusionGauge.ocr" "TradeFoundryForgeScalePlatelet.v"
		;
connectAttr "TradeFoundryForgeScalePlatelet.ocr" "TradeFoundryForgeScaleFlakes.c1r"
		;
connectAttr "TradeFoundryForgeScaleBodyGauge.ocr" "TradeFoundryForgeScaleFlakes.c2r"
		;
connectAttr "TradeFoundryForgeScaleProcess.ocr" "TradeFoundryForgeScaleFlakes.b"
		;
connectAttr "TradeFoundryForgeScaleSpecimen0.o" "TradeFoundryForgeScaleSpecimen.i1[0]"
		;
connectAttr "TradeFoundryForgeScaleSpecimen1.o" "TradeFoundryForgeScaleSpecimen.i1[1]"
		;
connectAttr "TradeFoundryForgeScaleSpecimen2.o" "TradeFoundryForgeScaleSpecimen.i1[2]"
		;
connectAttr "TradeFoundryForgeScalePlatelet.ocr" "TradeFoundryForgeScaleSpecimen0.i1"
		;
connectAttr "TradeFoundryForgeScaleBodyGauge.ocr" "TradeFoundryForgeScaleSpecimen1.i1"
		;
connectAttr "TradeFoundryForgeScaleProcess.ocr" "TradeFoundryForgeScaleSpecimen2.i1"
		;
connectAttr "TradeFoundryForgeScaleGrainGauge.ocr" "TradeFoundryForgeScaleContact.c1r"
		;
connectAttr "TradeFoundryForgeScaleEdgeGauge.ocr" "TradeFoundryForgeScaleContact.c2r"
		;
connectAttr "TradeFoundryForgeScaleProcess.ocr" "TradeFoundryForgeScaleContact.b"
		;
connectAttr "TradeFoundryForgeScaleBearing0.o" "TradeFoundryForgeScaleBearing.i1[0]"
		;
connectAttr "TradeFoundryForgeScaleBearing1.o" "TradeFoundryForgeScaleBearing.i1[1]"
		;
connectAttr "TradeFoundryForgeScaleBearing2.o" "TradeFoundryForgeScaleBearing.i1[2]"
		;
connectAttr "TradeFoundryForgeScaleBearing3.o" "TradeFoundryForgeScaleBearing.i1[3]"
		;
connectAttr "TradeFoundryForgeScaleFlakes.opr" "TradeFoundryForgeScaleBearing0.i1"
		;
connectAttr "TradeFoundryForgeScaleContact.opr" "TradeFoundryForgeScaleBearing1.i1"
		;
connectAttr "TradeFoundryForgeScaleEdgeGauge.ocr" "TradeFoundryForgeScaleBearing2.i1"
		;
connectAttr "TradeFoundryForgeScaleInclusionGauge.ocr" "TradeFoundryForgeScaleBearing3.i1"
		;
connectAttr "TradeFoundryForgeScaleProfile0.o" "TradeFoundryForgeScaleProfile.i1[0]"
		;
connectAttr "TradeFoundryForgeScaleProfile1.o" "TradeFoundryForgeScaleProfile.i1[1]"
		;
connectAttr "TradeFoundryForgeScaleProfile2.o" "TradeFoundryForgeScaleProfile.i1[2]"
		;
connectAttr "TradeFoundryForgeScaleFlakes.opr" "TradeFoundryForgeScaleProfile0.i1"
		;
connectAttr "TradeFoundryForgeScaleContact.opr" "TradeFoundryForgeScaleProfile1.i1"
		;
connectAttr "TradeFoundryForgeScaleGrainGauge.ocr" "TradeFoundryForgeScaleProfile2.i1"
		;
connectAttr "TradeFoundryForgeScaleBodyColour0.o" "TradeFoundryForgeScaleBodyColour.i1[0]"
		;
connectAttr "TradeFoundryForgeScaleBodyColour1.o" "TradeFoundryForgeScaleBodyColour.i1[1]"
		;
connectAttr "TradeFoundryForgeScaleBodyColour2.o" "TradeFoundryForgeScaleBodyColour.i1[2]"
		;
connectAttr "TradeFoundryForgeScaleBodyColour3.o" "TradeFoundryForgeScaleBodyColour.i1[3]"
		;
connectAttr "TradeFoundryForgeScaleSpecimen.o1" "TradeFoundryForgeScaleBodyColour0.i1"
		;
connectAttr "TradeFoundryForgeScaleProcess.ocr" "TradeFoundryForgeScaleBodyColour1.i1"
		;
connectAttr "TradeFoundryForgeScaleContact.opr" "TradeFoundryForgeScaleBodyColour2.i1"
		;
connectAttr "TradeFoundryForgeScaleEdgeGauge.ocr" "TradeFoundryForgeScaleBodyColour3.i1"
		;
connectAttr "TradeFoundryForgeScaleBodyColour.o1" "TradeFoundryForgeScalePigment.v"
		;
connectAttr "TradeFoundryForgeScaleBearing.o1" "TradeFoundryForgeScaleScatter.v"
		;
connectAttr "TradeFoundryForgeScalePigment.oc" "TradeFoundryForgeScale.base_color"
		;
connectAttr "TradeFoundryForgeScaleScatter.ocr" "TradeFoundryForgeScale.specular_roughness"
		;
connectAttr "TradeFoundryForgeScaleStrike.o" "TradeFoundryForgeScale.n";
connectAttr "TradeFoundryForgeScaleProfile.o1" "TradeFoundryForgeScaleStrike.bv"
		;
connectAttr "TradeFoundryForgeScale.out" "TradeFoundryForgeScaleSG.ss";
connectAttr "TradeFoundryForgeScaleBenchShape.iog" "TradeFoundryForgeScaleSG.dsm"
		 -na;
connectAttr "TradeFoundryForgeScaleSG.msg" "materialInfo23.sg";
connectAttr "TradeFoundryForgeScaleProfile.o1" "TradeFoundryForgeScaleReading.i1x"
		;
connectAttr "TradeFoundryForgeScaleScatter.ocr" "TradeFoundryForgeScaleReading.i1y"
		;
connectAttr "TradeFoundryIronFilingsBodyLayout.o" "TradeFoundryIronFilingsBody.uv"
		;
connectAttr "TradeFoundryIronFilingsBodyLayout.ofs" "TradeFoundryIronFilingsBody.fs"
		;
connectAttr "TradeFoundryIronFilingsProcessLayout.o" "TradeFoundryIronFilingsProcess.uv"
		;
connectAttr "TradeFoundryIronFilingsProcessLayout.ofs" "TradeFoundryIronFilingsProcess.fs"
		;
connectAttr "TradeFoundryIronFilingsInclusionChart.o" "TradeFoundryIronFilingsInclusion.uv"
		;
connectAttr "TradeFoundryIronFilingsInclusionChart.ofs" "TradeFoundryIronFilingsInclusion.fs"
		;
connectAttr "TradeFoundryIronFilingsInclusion.ocr" "TradeFoundryIronFilingsInclusionGauge.v"
		;
connectAttr "TradeFoundryIronFilingsGrainLayout.o" "TradeFoundryIronFilingsGrain.uv"
		;
connectAttr "TradeFoundryIronFilingsGrainLayout.ofs" "TradeFoundryIronFilingsGrain.fs"
		;
connectAttr "TradeFoundryIronFilingsEdgeLayout.o" "TradeFoundryIronFilingsEdge.uv"
		;
connectAttr "TradeFoundryIronFilingsEdgeLayout.ofs" "TradeFoundryIronFilingsEdge.fs"
		;
connectAttr "TradeFoundryIronFilingsInclusionGauge.ocr" "TradeFoundryIronFilingsPlatelet.v"
		;
connectAttr "TradeFoundryIronFilingsPlatelet.ocr" "TradeFoundryIronFilingsFlakes.c1r"
		;
connectAttr "TradeFoundryIronFilingsBody.ocr" "TradeFoundryIronFilingsFlakes.c2r"
		;
connectAttr "TradeFoundryIronFilingsProcess.ocr" "TradeFoundryIronFilingsFlakes.b"
		;
connectAttr "TradeFoundryIronFilingsSpecimen0.o" "TradeFoundryIronFilingsSpecimen.i1[0]"
		;
connectAttr "TradeFoundryIronFilingsSpecimen1.o" "TradeFoundryIronFilingsSpecimen.i1[1]"
		;
connectAttr "TradeFoundryIronFilingsSpecimen2.o" "TradeFoundryIronFilingsSpecimen.i1[2]"
		;
connectAttr "TradeFoundryIronFilingsPlatelet.ocr" "TradeFoundryIronFilingsSpecimen0.i1"
		;
connectAttr "TradeFoundryIronFilingsBody.ocr" "TradeFoundryIronFilingsSpecimen1.i1"
		;
connectAttr "TradeFoundryIronFilingsProcess.ocr" "TradeFoundryIronFilingsSpecimen2.i1"
		;
connectAttr "TradeFoundryIronFilingsGrain.ocr" "TradeFoundryIronFilingsContact.c1r"
		;
connectAttr "TradeFoundryIronFilingsEdge.ocr" "TradeFoundryIronFilingsContact.c2r"
		;
connectAttr "TradeFoundryIronFilingsProcess.ocr" "TradeFoundryIronFilingsContact.b"
		;
connectAttr "TradeFoundryIronFilingsBearing0.o" "TradeFoundryIronFilingsBearing.i1[0]"
		;
connectAttr "TradeFoundryIronFilingsBearing1.o" "TradeFoundryIronFilingsBearing.i1[1]"
		;
connectAttr "TradeFoundryIronFilingsBearing2.o" "TradeFoundryIronFilingsBearing.i1[2]"
		;
connectAttr "TradeFoundryIronFilingsBearing3.o" "TradeFoundryIronFilingsBearing.i1[3]"
		;
connectAttr "TradeFoundryIronFilingsFlakes.opr" "TradeFoundryIronFilingsBearing0.i1"
		;
connectAttr "TradeFoundryIronFilingsContact.opr" "TradeFoundryIronFilingsBearing1.i1"
		;
connectAttr "TradeFoundryIronFilingsEdge.ocr" "TradeFoundryIronFilingsBearing2.i1"
		;
connectAttr "TradeFoundryIronFilingsInclusionGauge.ocr" "TradeFoundryIronFilingsBearing3.i1"
		;
connectAttr "TradeFoundryIronFilingsProfile0.o" "TradeFoundryIronFilingsProfile.i1[0]"
		;
connectAttr "TradeFoundryIronFilingsProfile1.o" "TradeFoundryIronFilingsProfile.i1[1]"
		;
connectAttr "TradeFoundryIronFilingsProfile2.o" "TradeFoundryIronFilingsProfile.i1[2]"
		;
connectAttr "TradeFoundryIronFilingsFlakes.opr" "TradeFoundryIronFilingsProfile0.i1"
		;
connectAttr "TradeFoundryIronFilingsContact.opr" "TradeFoundryIronFilingsProfile1.i1"
		;
connectAttr "TradeFoundryIronFilingsGrain.ocr" "TradeFoundryIronFilingsProfile2.i1"
		;
connectAttr "TradeFoundryIronFilingsBodyColour0.o" "TradeFoundryIronFilingsBodyColour.i1[0]"
		;
connectAttr "TradeFoundryIronFilingsBodyColour1.o" "TradeFoundryIronFilingsBodyColour.i1[1]"
		;
connectAttr "TradeFoundryIronFilingsBodyColour2.o" "TradeFoundryIronFilingsBodyColour.i1[2]"
		;
connectAttr "TradeFoundryIronFilingsBodyColour3.o" "TradeFoundryIronFilingsBodyColour.i1[3]"
		;
connectAttr "TradeFoundryIronFilingsSpecimen.o1" "TradeFoundryIronFilingsBodyColour0.i1"
		;
connectAttr "TradeFoundryIronFilingsProcess.ocr" "TradeFoundryIronFilingsBodyColour1.i1"
		;
connectAttr "TradeFoundryIronFilingsContact.opr" "TradeFoundryIronFilingsBodyColour2.i1"
		;
connectAttr "TradeFoundryIronFilingsEdge.ocr" "TradeFoundryIronFilingsBodyColour3.i1"
		;
connectAttr "TradeFoundryIronFilingsBodyColour.o1" "TradeFoundryIronFilingsPigment.v"
		;
connectAttr "TradeFoundryIronFilingsBearing.o1" "TradeFoundryIronFilingsScatter.v"
		;
connectAttr "TradeFoundryIronFilingsPigment.oc" "TradeFoundryIronFilings.base_color"
		;
connectAttr "TradeFoundryIronFilingsScatter.ocr" "TradeFoundryIronFilings.specular_roughness"
		;
connectAttr "TradeFoundryIronFilingsStrike.o" "TradeFoundryIronFilings.n";
connectAttr "TradeFoundryIronFilingsProfile.o1" "TradeFoundryIronFilingsStrike.bv"
		;
connectAttr "TradeFoundryIronFilings.out" "TradeFoundryIronFilingsSG.ss";
connectAttr "TradeFoundryIronFilingsBenchShape.iog" "TradeFoundryIronFilingsSG.dsm"
		 -na;
connectAttr "TradeFoundryIronFilingsSG.msg" "materialInfo24.sg";
connectAttr "TradeFoundryIronFilingsProfile.o1" "TradeFoundryIronFilingsReading.i1x"
		;
connectAttr "TradeFoundryIronFilingsScatter.ocr" "TradeFoundryIronFilingsReading.i1y"
		;
connectAttr "TradeFoundryVerdigrisBodyChart.o" "TradeFoundryVerdigrisBody.uv";
connectAttr "TradeFoundryVerdigrisBodyChart.ofs" "TradeFoundryVerdigrisBody.fs";
connectAttr "TradeFoundryVerdigrisBody.ocr" "TradeFoundryVerdigrisBodyGauge.v";
connectAttr "TradeFoundryVerdigrisProcessChart.o" "TradeFoundryVerdigrisProcess.uv"
		;
connectAttr "TradeFoundryVerdigrisProcessChart.ofs" "TradeFoundryVerdigrisProcess.fs"
		;
connectAttr "TradeFoundryVerdigrisProcess.ocr" "TradeFoundryVerdigrisProcessGauge.v"
		;
connectAttr "TradeFoundryVerdigrisInclusionChart.o" "TradeFoundryVerdigrisInclusion.uv"
		;
connectAttr "TradeFoundryVerdigrisInclusionChart.ofs" "TradeFoundryVerdigrisInclusion.fs"
		;
connectAttr "TradeFoundryVerdigrisInclusion.ocr" "TradeFoundryVerdigrisInclusionGauge.v"
		;
connectAttr "TradeFoundryVerdigrisGrainChart.o" "TradeFoundryVerdigrisGrain.uv";
connectAttr "TradeFoundryVerdigrisGrainChart.ofs" "TradeFoundryVerdigrisGrain.fs"
		;
connectAttr "TradeFoundryVerdigrisGrain.ocr" "TradeFoundryVerdigrisGrainGauge.v"
		;
connectAttr "TradeFoundryVerdigrisEdgeChart.o" "TradeFoundryVerdigrisEdge.uv";
connectAttr "TradeFoundryVerdigrisEdgeChart.ofs" "TradeFoundryVerdigrisEdge.fs";
connectAttr "TradeFoundryVerdigrisEdge.ocr" "TradeFoundryVerdigrisEdgeGauge.v";
connectAttr "TradeFoundryVerdigrisGrainGauge.ocr" "TradeFoundryVerdigrisGrains.c1r"
		;
connectAttr "TradeFoundryVerdigrisInclusionGauge.ocr" "TradeFoundryVerdigrisGrains.c2r"
		;
connectAttr "TradeFoundryVerdigrisBodyGauge.ocr" "TradeFoundryVerdigrisGrains.b"
		;
connectAttr "TradeFoundryVerdigrisCompaction0.o" "TradeFoundryVerdigrisCompaction.i1[0]"
		;
connectAttr "TradeFoundryVerdigrisCompaction1.o" "TradeFoundryVerdigrisCompaction.i1[1]"
		;
connectAttr "TradeFoundryVerdigrisCompaction2.o" "TradeFoundryVerdigrisCompaction.i1[2]"
		;
connectAttr "TradeFoundryVerdigrisGrains.opr" "TradeFoundryVerdigrisCompaction0.i1"
		;
connectAttr "TradeFoundryVerdigrisProcessGauge.ocr" "TradeFoundryVerdigrisCompaction1.i1"
		;
connectAttr "TradeFoundryVerdigrisBodyGauge.ocr" "TradeFoundryVerdigrisCompaction2.i1"
		;
connectAttr "TradeFoundryVerdigrisBinder0.o" "TradeFoundryVerdigrisBinder.i1[0]"
		;
connectAttr "TradeFoundryVerdigrisBinder1.o" "TradeFoundryVerdigrisBinder.i1[1]"
		;
connectAttr "TradeFoundryVerdigrisBinder2.o" "TradeFoundryVerdigrisBinder.i1[2]"
		;
connectAttr "TradeFoundryVerdigrisProcessGauge.ocr" "TradeFoundryVerdigrisBinder0.i1"
		;
connectAttr "TradeFoundryVerdigrisBodyGauge.ocr" "TradeFoundryVerdigrisBinder1.i1"
		;
connectAttr "TradeFoundryVerdigrisGrains.opr" "TradeFoundryVerdigrisBinder2.i1";
connectAttr "TradeFoundryVerdigrisGrainGauge.ocr" "TradeFoundryVerdigrisContact.c1r"
		;
connectAttr "TradeFoundryVerdigrisEdgeGauge.ocr" "TradeFoundryVerdigrisContact.c2r"
		;
connectAttr "TradeFoundryVerdigrisProcessGauge.ocr" "TradeFoundryVerdigrisContact.b"
		;
connectAttr "TradeFoundryVerdigrisBearing0.o" "TradeFoundryVerdigrisBearing.i1[0]"
		;
connectAttr "TradeFoundryVerdigrisBearing1.o" "TradeFoundryVerdigrisBearing.i1[1]"
		;
connectAttr "TradeFoundryVerdigrisBearing2.o" "TradeFoundryVerdigrisBearing.i1[2]"
		;
connectAttr "TradeFoundryVerdigrisBearing3.o" "TradeFoundryVerdigrisBearing.i1[3]"
		;
connectAttr "TradeFoundryVerdigrisCompaction.o1" "TradeFoundryVerdigrisBearing0.i1"
		;
connectAttr "TradeFoundryVerdigrisContact.opr" "TradeFoundryVerdigrisBearing1.i1"
		;
connectAttr "TradeFoundryVerdigrisEdgeGauge.ocr" "TradeFoundryVerdigrisBearing2.i1"
		;
connectAttr "TradeFoundryVerdigrisInclusionGauge.ocr" "TradeFoundryVerdigrisBearing3.i1"
		;
connectAttr "TradeFoundryVerdigrisProfile0.o" "TradeFoundryVerdigrisProfile.i1[0]"
		;
connectAttr "TradeFoundryVerdigrisProfile1.o" "TradeFoundryVerdigrisProfile.i1[1]"
		;
connectAttr "TradeFoundryVerdigrisProfile2.o" "TradeFoundryVerdigrisProfile.i1[2]"
		;
connectAttr "TradeFoundryVerdigrisCompaction.o1" "TradeFoundryVerdigrisProfile0.i1"
		;
connectAttr "TradeFoundryVerdigrisContact.opr" "TradeFoundryVerdigrisProfile1.i1"
		;
connectAttr "TradeFoundryVerdigrisGrainGauge.ocr" "TradeFoundryVerdigrisProfile2.i1"
		;
connectAttr "TradeFoundryVerdigrisBodyColour0.o" "TradeFoundryVerdigrisBodyColour.i1[0]"
		;
connectAttr "TradeFoundryVerdigrisBodyColour1.o" "TradeFoundryVerdigrisBodyColour.i1[1]"
		;
connectAttr "TradeFoundryVerdigrisBodyColour2.o" "TradeFoundryVerdigrisBodyColour.i1[2]"
		;
connectAttr "TradeFoundryVerdigrisBodyColour3.o" "TradeFoundryVerdigrisBodyColour.i1[3]"
		;
connectAttr "TradeFoundryVerdigrisBinder.o1" "TradeFoundryVerdigrisBodyColour0.i1"
		;
connectAttr "TradeFoundryVerdigrisProcessGauge.ocr" "TradeFoundryVerdigrisBodyColour1.i1"
		;
connectAttr "TradeFoundryVerdigrisContact.opr" "TradeFoundryVerdigrisBodyColour2.i1"
		;
connectAttr "TradeFoundryVerdigrisEdgeGauge.ocr" "TradeFoundryVerdigrisBodyColour3.i1"
		;
connectAttr "TradeFoundryVerdigrisBodyColour.o1" "TradeFoundryVerdigrisPigment.v"
		;
connectAttr "TradeFoundryVerdigrisBearing.o1" "TradeFoundryVerdigrisScatter.v";
connectAttr "TradeFoundryVerdigrisPigment.oc" "TradeFoundryVerdigris.base_color"
		;
connectAttr "TradeFoundryVerdigrisScatter.ocr" "TradeFoundryVerdigris.specular_roughness"
		;
connectAttr "TradeFoundryVerdigrisStrike.o" "TradeFoundryVerdigris.n";
connectAttr "TradeFoundryVerdigrisProfile.o1" "TradeFoundryVerdigrisStrike.bv";
connectAttr "TradeFoundryVerdigris.out" "TradeFoundryVerdigrisSG.ss";
connectAttr "TradeFoundryVerdigrisBenchShape.iog" "TradeFoundryVerdigrisSG.dsm" 
		-na;
connectAttr "TradeFoundryVerdigrisSG.msg" "materialInfo25.sg";
connectAttr "TradeFoundryVerdigrisProfile.o1" "TradeFoundryVerdigrisReading.i1x"
		;
connectAttr "TradeFoundryVerdigrisScatter.ocr" "TradeFoundryVerdigrisReading.i1y"
		;
connectAttr "TradeFoundryCopperOxideBodyChart.o" "TradeFoundryCopperOxideBody.uv"
		;
connectAttr "TradeFoundryCopperOxideBodyChart.ofs" "TradeFoundryCopperOxideBody.fs"
		;
connectAttr "TradeFoundryCopperOxideBody.ocr" "TradeFoundryCopperOxideBodyGauge.v"
		;
connectAttr "TradeFoundryCopperOxideProcessChart.o" "TradeFoundryCopperOxideProcess.uv"
		;
connectAttr "TradeFoundryCopperOxideProcessChart.ofs" "TradeFoundryCopperOxideProcess.fs"
		;
connectAttr "TradeFoundryCopperOxideProcess.ocr" "TradeFoundryCopperOxideProcessGauge.v"
		;
connectAttr "TradeFoundryCopperOxideInclusionChart.o" "TradeFoundryCopperOxideInclusion.uv"
		;
connectAttr "TradeFoundryCopperOxideInclusionChart.ofs" "TradeFoundryCopperOxideInclusion.fs"
		;
connectAttr "TradeFoundryCopperOxideInclusion.ocr" "TradeFoundryCopperOxideInclusionGauge.v"
		;
connectAttr "TradeFoundryCopperOxideGrainChart.o" "TradeFoundryCopperOxideGrain.uv"
		;
connectAttr "TradeFoundryCopperOxideGrainChart.ofs" "TradeFoundryCopperOxideGrain.fs"
		;
connectAttr "TradeFoundryCopperOxideGrain.ocr" "TradeFoundryCopperOxideGrainGauge.v"
		;
connectAttr "TradeFoundryCopperOxideEdgeChart.o" "TradeFoundryCopperOxideEdge.uv"
		;
connectAttr "TradeFoundryCopperOxideEdgeChart.ofs" "TradeFoundryCopperOxideEdge.fs"
		;
connectAttr "TradeFoundryCopperOxideEdge.ocr" "TradeFoundryCopperOxideEdgeGauge.v"
		;
connectAttr "TradeFoundryCopperOxideInclusionGauge.ocr" "TradeFoundryCopperOxideFrit.v"
		;
connectAttr "TradeFoundryCopperOxidePool0.o" "TradeFoundryCopperOxidePool.i1[0]"
		;
connectAttr "TradeFoundryCopperOxidePool1.o" "TradeFoundryCopperOxidePool.i1[1]"
		;
connectAttr "TradeFoundryCopperOxidePool2.o" "TradeFoundryCopperOxidePool.i1[2]"
		;
connectAttr "TradeFoundryCopperOxideBodyGauge.ocr" "TradeFoundryCopperOxidePool0.i1"
		;
connectAttr "TradeFoundryCopperOxideProcessGauge.ocr" "TradeFoundryCopperOxidePool1.i1"
		;
connectAttr "TradeFoundryCopperOxideFrit.ocr" "TradeFoundryCopperOxidePool2.i1";
connectAttr "TradeFoundryCopperOxideBodyGauge.ocr" "TradeFoundryCopperOxideVitrify.c1r"
		;
connectAttr "TradeFoundryCopperOxideProcessGauge.ocr" "TradeFoundryCopperOxideVitrify.c2r"
		;
connectAttr "TradeFoundryCopperOxideFrit.ocr" "TradeFoundryCopperOxideVitrify.b"
		;
connectAttr "TradeFoundryCopperOxideGrainGauge.ocr" "TradeFoundryCopperOxideContact.c1r"
		;
connectAttr "TradeFoundryCopperOxideEdgeGauge.ocr" "TradeFoundryCopperOxideContact.c2r"
		;
connectAttr "TradeFoundryCopperOxideProcessGauge.ocr" "TradeFoundryCopperOxideContact.b"
		;
connectAttr "TradeFoundryCopperOxideBearing0.o" "TradeFoundryCopperOxideBearing.i1[0]"
		;
connectAttr "TradeFoundryCopperOxideBearing1.o" "TradeFoundryCopperOxideBearing.i1[1]"
		;
connectAttr "TradeFoundryCopperOxideBearing2.o" "TradeFoundryCopperOxideBearing.i1[2]"
		;
connectAttr "TradeFoundryCopperOxideBearing3.o" "TradeFoundryCopperOxideBearing.i1[3]"
		;
connectAttr "TradeFoundryCopperOxidePool.o1" "TradeFoundryCopperOxideBearing0.i1"
		;
connectAttr "TradeFoundryCopperOxideContact.opr" "TradeFoundryCopperOxideBearing1.i1"
		;
connectAttr "TradeFoundryCopperOxideEdgeGauge.ocr" "TradeFoundryCopperOxideBearing2.i1"
		;
connectAttr "TradeFoundryCopperOxideInclusionGauge.ocr" "TradeFoundryCopperOxideBearing3.i1"
		;
connectAttr "TradeFoundryCopperOxideProfile0.o" "TradeFoundryCopperOxideProfile.i1[0]"
		;
connectAttr "TradeFoundryCopperOxideProfile1.o" "TradeFoundryCopperOxideProfile.i1[1]"
		;
connectAttr "TradeFoundryCopperOxideProfile2.o" "TradeFoundryCopperOxideProfile.i1[2]"
		;
connectAttr "TradeFoundryCopperOxidePool.o1" "TradeFoundryCopperOxideProfile0.i1"
		;
connectAttr "TradeFoundryCopperOxideContact.opr" "TradeFoundryCopperOxideProfile1.i1"
		;
connectAttr "TradeFoundryCopperOxideGrainGauge.ocr" "TradeFoundryCopperOxideProfile2.i1"
		;
connectAttr "TradeFoundryCopperOxideBodyColour0.o" "TradeFoundryCopperOxideBodyColour.i1[0]"
		;
connectAttr "TradeFoundryCopperOxideBodyColour1.o" "TradeFoundryCopperOxideBodyColour.i1[1]"
		;
connectAttr "TradeFoundryCopperOxideBodyColour2.o" "TradeFoundryCopperOxideBodyColour.i1[2]"
		;
connectAttr "TradeFoundryCopperOxideBodyColour3.o" "TradeFoundryCopperOxideBodyColour.i1[3]"
		;
connectAttr "TradeFoundryCopperOxideVitrify.opr" "TradeFoundryCopperOxideBodyColour0.i1"
		;
connectAttr "TradeFoundryCopperOxideProcessGauge.ocr" "TradeFoundryCopperOxideBodyColour1.i1"
		;
connectAttr "TradeFoundryCopperOxideContact.opr" "TradeFoundryCopperOxideBodyColour2.i1"
		;
connectAttr "TradeFoundryCopperOxideEdgeGauge.ocr" "TradeFoundryCopperOxideBodyColour3.i1"
		;
connectAttr "TradeFoundryCopperOxideBodyColour.o1" "TradeFoundryCopperOxidePigment.v"
		;
connectAttr "TradeFoundryCopperOxideBearing.o1" "TradeFoundryCopperOxideScatter.v"
		;
connectAttr "TradeFoundryCopperOxidePigment.oc" "TradeFoundryCopperOxide.base_color"
		;
connectAttr "TradeFoundryCopperOxideScatter.ocr" "TradeFoundryCopperOxide.specular_roughness"
		;
connectAttr "TradeFoundryCopperOxideStrike.o" "TradeFoundryCopperOxide.n";
connectAttr "TradeFoundryCopperOxideProfile.o1" "TradeFoundryCopperOxideStrike.bv"
		;
connectAttr "TradeFoundryCopperOxide.out" "TradeFoundryCopperOxideSG.ss";
connectAttr "TradeFoundryCopperOxideBenchShape.iog" "TradeFoundryCopperOxideSG.dsm"
		 -na;
connectAttr "TradeFoundryCopperOxideSG.msg" "materialInfo26.sg";
connectAttr "TradeFoundryCopperOxideProfile.o1" "TradeFoundryCopperOxideReading.i1x"
		;
connectAttr "TradeFoundryCopperOxideScatter.ocr" "TradeFoundryCopperOxideReading.i1y"
		;
connectAttr "TradeFoundryZincBloomBodyChart.o" "TradeFoundryZincBloomBody.uv";
connectAttr "TradeFoundryZincBloomBodyChart.ofs" "TradeFoundryZincBloomBody.fs";
connectAttr "TradeFoundryZincBloomBody.ocr" "TradeFoundryZincBloomBodyGauge.v";
connectAttr "TradeFoundryZincBloomProcessChart.o" "TradeFoundryZincBloomProcess.uv"
		;
connectAttr "TradeFoundryZincBloomProcessChart.ofs" "TradeFoundryZincBloomProcess.fs"
		;
connectAttr "TradeFoundryZincBloomProcess.ocr" "TradeFoundryZincBloomProcessGauge.v"
		;
connectAttr "TradeFoundryZincBloomInclusionChart.o" "TradeFoundryZincBloomInclusion.uv"
		;
connectAttr "TradeFoundryZincBloomInclusionChart.ofs" "TradeFoundryZincBloomInclusion.fs"
		;
connectAttr "TradeFoundryZincBloomInclusion.ocr" "TradeFoundryZincBloomInclusionGauge.v"
		;
connectAttr "TradeFoundryZincBloomGrainChart.o" "TradeFoundryZincBloomGrain.uv";
connectAttr "TradeFoundryZincBloomGrainChart.ofs" "TradeFoundryZincBloomGrain.fs"
		;
connectAttr "TradeFoundryZincBloomGrain.ocr" "TradeFoundryZincBloomGrainGauge.v"
		;
connectAttr "TradeFoundryZincBloomEdgeChart.o" "TradeFoundryZincBloomEdge.uv";
connectAttr "TradeFoundryZincBloomEdgeChart.ofs" "TradeFoundryZincBloomEdge.fs";
connectAttr "TradeFoundryZincBloomEdge.ocr" "TradeFoundryZincBloomEdgeGauge.v";
connectAttr "TradeFoundryZincBloomGrainGauge.ocr" "TradeFoundryZincBloomGrains.c1r"
		;
connectAttr "TradeFoundryZincBloomInclusionGauge.ocr" "TradeFoundryZincBloomGrains.c2r"
		;
connectAttr "TradeFoundryZincBloomBodyGauge.ocr" "TradeFoundryZincBloomGrains.b"
		;
connectAttr "TradeFoundryZincBloomCompaction0.o" "TradeFoundryZincBloomCompaction.i1[0]"
		;
connectAttr "TradeFoundryZincBloomCompaction1.o" "TradeFoundryZincBloomCompaction.i1[1]"
		;
connectAttr "TradeFoundryZincBloomCompaction2.o" "TradeFoundryZincBloomCompaction.i1[2]"
		;
connectAttr "TradeFoundryZincBloomGrains.opr" "TradeFoundryZincBloomCompaction0.i1"
		;
connectAttr "TradeFoundryZincBloomProcessGauge.ocr" "TradeFoundryZincBloomCompaction1.i1"
		;
connectAttr "TradeFoundryZincBloomBodyGauge.ocr" "TradeFoundryZincBloomCompaction2.i1"
		;
connectAttr "TradeFoundryZincBloomBinder0.o" "TradeFoundryZincBloomBinder.i1[0]"
		;
connectAttr "TradeFoundryZincBloomBinder1.o" "TradeFoundryZincBloomBinder.i1[1]"
		;
connectAttr "TradeFoundryZincBloomBinder2.o" "TradeFoundryZincBloomBinder.i1[2]"
		;
connectAttr "TradeFoundryZincBloomProcessGauge.ocr" "TradeFoundryZincBloomBinder0.i1"
		;
connectAttr "TradeFoundryZincBloomBodyGauge.ocr" "TradeFoundryZincBloomBinder1.i1"
		;
connectAttr "TradeFoundryZincBloomGrains.opr" "TradeFoundryZincBloomBinder2.i1";
connectAttr "TradeFoundryZincBloomGrainGauge.ocr" "TradeFoundryZincBloomContact.c1r"
		;
connectAttr "TradeFoundryZincBloomEdgeGauge.ocr" "TradeFoundryZincBloomContact.c2r"
		;
connectAttr "TradeFoundryZincBloomProcessGauge.ocr" "TradeFoundryZincBloomContact.b"
		;
connectAttr "TradeFoundryZincBloomBearing0.o" "TradeFoundryZincBloomBearing.i1[0]"
		;
connectAttr "TradeFoundryZincBloomBearing1.o" "TradeFoundryZincBloomBearing.i1[1]"
		;
connectAttr "TradeFoundryZincBloomBearing2.o" "TradeFoundryZincBloomBearing.i1[2]"
		;
connectAttr "TradeFoundryZincBloomBearing3.o" "TradeFoundryZincBloomBearing.i1[3]"
		;
connectAttr "TradeFoundryZincBloomCompaction.o1" "TradeFoundryZincBloomBearing0.i1"
		;
connectAttr "TradeFoundryZincBloomContact.opr" "TradeFoundryZincBloomBearing1.i1"
		;
connectAttr "TradeFoundryZincBloomEdgeGauge.ocr" "TradeFoundryZincBloomBearing2.i1"
		;
connectAttr "TradeFoundryZincBloomInclusionGauge.ocr" "TradeFoundryZincBloomBearing3.i1"
		;
connectAttr "TradeFoundryZincBloomProfile0.o" "TradeFoundryZincBloomProfile.i1[0]"
		;
connectAttr "TradeFoundryZincBloomProfile1.o" "TradeFoundryZincBloomProfile.i1[1]"
		;
connectAttr "TradeFoundryZincBloomProfile2.o" "TradeFoundryZincBloomProfile.i1[2]"
		;
connectAttr "TradeFoundryZincBloomCompaction.o1" "TradeFoundryZincBloomProfile0.i1"
		;
connectAttr "TradeFoundryZincBloomContact.opr" "TradeFoundryZincBloomProfile1.i1"
		;
connectAttr "TradeFoundryZincBloomGrainGauge.ocr" "TradeFoundryZincBloomProfile2.i1"
		;
connectAttr "TradeFoundryZincBloomBodyColour0.o" "TradeFoundryZincBloomBodyColour.i1[0]"
		;
connectAttr "TradeFoundryZincBloomBodyColour1.o" "TradeFoundryZincBloomBodyColour.i1[1]"
		;
connectAttr "TradeFoundryZincBloomBodyColour2.o" "TradeFoundryZincBloomBodyColour.i1[2]"
		;
connectAttr "TradeFoundryZincBloomBodyColour3.o" "TradeFoundryZincBloomBodyColour.i1[3]"
		;
connectAttr "TradeFoundryZincBloomBinder.o1" "TradeFoundryZincBloomBodyColour0.i1"
		;
connectAttr "TradeFoundryZincBloomProcessGauge.ocr" "TradeFoundryZincBloomBodyColour1.i1"
		;
connectAttr "TradeFoundryZincBloomContact.opr" "TradeFoundryZincBloomBodyColour2.i1"
		;
connectAttr "TradeFoundryZincBloomEdgeGauge.ocr" "TradeFoundryZincBloomBodyColour3.i1"
		;
connectAttr "TradeFoundryZincBloomBodyColour.o1" "TradeFoundryZincBloomPigment.v"
		;
connectAttr "TradeFoundryZincBloomBearing.o1" "TradeFoundryZincBloomScatter.v";
connectAttr "TradeFoundryZincBloomPigment.oc" "TradeFoundryZincBloom.base_color"
		;
connectAttr "TradeFoundryZincBloomScatter.ocr" "TradeFoundryZincBloom.specular_roughness"
		;
connectAttr "TradeFoundryZincBloomStrike.o" "TradeFoundryZincBloom.n";
connectAttr "TradeFoundryZincBloomProfile.o1" "TradeFoundryZincBloomStrike.bv";
connectAttr "TradeFoundryZincBloom.out" "TradeFoundryZincBloomSG.ss";
connectAttr "TradeFoundryZincBloomBenchShape.iog" "TradeFoundryZincBloomSG.dsm" 
		-na;
connectAttr "TradeFoundryZincBloomSG.msg" "materialInfo27.sg";
connectAttr "TradeFoundryZincBloomProfile.o1" "TradeFoundryZincBloomReading.i1x"
		;
connectAttr "TradeFoundryZincBloomScatter.ocr" "TradeFoundryZincBloomReading.i1y"
		;
connectAttr "TradeFoundryLeadPatinaBodyChart.o" "TradeFoundryLeadPatinaBody.uv";
connectAttr "TradeFoundryLeadPatinaBodyChart.ofs" "TradeFoundryLeadPatinaBody.fs"
		;
connectAttr "TradeFoundryLeadPatinaBody.ocr" "TradeFoundryLeadPatinaBodyGauge.v"
		;
connectAttr "TradeFoundryLeadPatinaProcessChart.o" "TradeFoundryLeadPatinaProcess.uv"
		;
connectAttr "TradeFoundryLeadPatinaProcessChart.ofs" "TradeFoundryLeadPatinaProcess.fs"
		;
connectAttr "TradeFoundryLeadPatinaProcess.ocr" "TradeFoundryLeadPatinaProcessGauge.v"
		;
connectAttr "TradeFoundryLeadPatinaInclusionLayout.o" "TradeFoundryLeadPatinaInclusion.uv"
		;
connectAttr "TradeFoundryLeadPatinaInclusionLayout.ofs" "TradeFoundryLeadPatinaInclusion.fs"
		;
connectAttr "TradeFoundryLeadPatinaGrainChart.o" "TradeFoundryLeadPatinaGrain.uv"
		;
connectAttr "TradeFoundryLeadPatinaGrainChart.ofs" "TradeFoundryLeadPatinaGrain.fs"
		;
connectAttr "TradeFoundryLeadPatinaGrain.ocr" "TradeFoundryLeadPatinaGrainGauge.v"
		;
connectAttr "TradeFoundryLeadPatinaEdgeChart.o" "TradeFoundryLeadPatinaEdge.uv";
connectAttr "TradeFoundryLeadPatinaEdgeChart.ofs" "TradeFoundryLeadPatinaEdge.fs"
		;
connectAttr "TradeFoundryLeadPatinaEdge.ocr" "TradeFoundryLeadPatinaEdgeGauge.v"
		;
connectAttr "TradeFoundryLeadPatinaProcessGauge.ocr" "TradeFoundryLeadPatinaCover.v"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat0.o" "TradeFoundryLeadPatinaRaisedCoat.i1[0]"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat1.o" "TradeFoundryLeadPatinaRaisedCoat.i1[1]"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat2.o" "TradeFoundryLeadPatinaRaisedCoat.i1[2]"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat3.o" "TradeFoundryLeadPatinaRaisedCoat.i1[3]"
		;
connectAttr "TradeFoundryLeadPatinaBodyGauge.ocr" "TradeFoundryLeadPatinaRaisedCoat0.i1"
		;
connectAttr "TradeFoundryLeadPatinaProcessGauge.ocr" "TradeFoundryLeadPatinaRaisedCoat1.i1"
		;
connectAttr "TradeFoundryLeadPatinaInclusion.ocr" "TradeFoundryLeadPatinaRaisedCoat2.i1"
		;
connectAttr "TradeFoundryLeadPatinaCover.ocr" "TradeFoundryLeadPatinaRaisedCoat3.i1"
		;
connectAttr "TradeFoundryLeadPatinaInclusion.ocr" "TradeFoundryLeadPatinaGround.c1r"
		;
connectAttr "TradeFoundryLeadPatinaBodyGauge.ocr" "TradeFoundryLeadPatinaGround.c2r"
		;
connectAttr "TradeFoundryLeadPatinaCover.ocr" "TradeFoundryLeadPatinaGround.b";
connectAttr "TradeFoundryLeadPatinaGrainGauge.ocr" "TradeFoundryLeadPatinaContact.c1r"
		;
connectAttr "TradeFoundryLeadPatinaEdgeGauge.ocr" "TradeFoundryLeadPatinaContact.c2r"
		;
connectAttr "TradeFoundryLeadPatinaProcessGauge.ocr" "TradeFoundryLeadPatinaContact.b"
		;
connectAttr "TradeFoundryLeadPatinaBearing0.o" "TradeFoundryLeadPatinaBearing.i1[0]"
		;
connectAttr "TradeFoundryLeadPatinaBearing1.o" "TradeFoundryLeadPatinaBearing.i1[1]"
		;
connectAttr "TradeFoundryLeadPatinaBearing2.o" "TradeFoundryLeadPatinaBearing.i1[2]"
		;
connectAttr "TradeFoundryLeadPatinaBearing3.o" "TradeFoundryLeadPatinaBearing.i1[3]"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat.o1" "TradeFoundryLeadPatinaBearing0.i1"
		;
connectAttr "TradeFoundryLeadPatinaContact.opr" "TradeFoundryLeadPatinaBearing1.i1"
		;
connectAttr "TradeFoundryLeadPatinaEdgeGauge.ocr" "TradeFoundryLeadPatinaBearing2.i1"
		;
connectAttr "TradeFoundryLeadPatinaInclusion.ocr" "TradeFoundryLeadPatinaBearing3.i1"
		;
connectAttr "TradeFoundryLeadPatinaProfile0.o" "TradeFoundryLeadPatinaProfile.i1[0]"
		;
connectAttr "TradeFoundryLeadPatinaProfile1.o" "TradeFoundryLeadPatinaProfile.i1[1]"
		;
connectAttr "TradeFoundryLeadPatinaProfile2.o" "TradeFoundryLeadPatinaProfile.i1[2]"
		;
connectAttr "TradeFoundryLeadPatinaRaisedCoat.o1" "TradeFoundryLeadPatinaProfile0.i1"
		;
connectAttr "TradeFoundryLeadPatinaContact.opr" "TradeFoundryLeadPatinaProfile1.i1"
		;
connectAttr "TradeFoundryLeadPatinaGrainGauge.ocr" "TradeFoundryLeadPatinaProfile2.i1"
		;
connectAttr "TradeFoundryLeadPatinaBodyColour0.o" "TradeFoundryLeadPatinaBodyColour.i1[0]"
		;
connectAttr "TradeFoundryLeadPatinaBodyColour1.o" "TradeFoundryLeadPatinaBodyColour.i1[1]"
		;
connectAttr "TradeFoundryLeadPatinaBodyColour2.o" "TradeFoundryLeadPatinaBodyColour.i1[2]"
		;
connectAttr "TradeFoundryLeadPatinaBodyColour3.o" "TradeFoundryLeadPatinaBodyColour.i1[3]"
		;
connectAttr "TradeFoundryLeadPatinaGround.opr" "TradeFoundryLeadPatinaBodyColour0.i1"
		;
connectAttr "TradeFoundryLeadPatinaProcessGauge.ocr" "TradeFoundryLeadPatinaBodyColour1.i1"
		;
connectAttr "TradeFoundryLeadPatinaContact.opr" "TradeFoundryLeadPatinaBodyColour2.i1"
		;
connectAttr "TradeFoundryLeadPatinaEdgeGauge.ocr" "TradeFoundryLeadPatinaBodyColour3.i1"
		;
connectAttr "TradeFoundryLeadPatinaBodyColour.o1" "TradeFoundryLeadPatinaPigment.v"
		;
connectAttr "TradeFoundryLeadPatinaBearing.o1" "TradeFoundryLeadPatinaScatter.v"
		;
connectAttr "TradeFoundryLeadPatinaPigment.oc" "TradeFoundryLeadPatina.base_color"
		;
connectAttr "TradeFoundryLeadPatinaScatter.ocr" "TradeFoundryLeadPatina.specular_roughness"
		;
connectAttr "TradeFoundryLeadPatinaStrike.o" "TradeFoundryLeadPatina.n";
connectAttr "TradeFoundryLeadPatinaProfile.o1" "TradeFoundryLeadPatinaStrike.bv"
		;
connectAttr "TradeFoundryLeadPatina.out" "TradeFoundryLeadPatinaSG.ss";
connectAttr "TradeFoundryLeadPatinaBenchShape.iog" "TradeFoundryLeadPatinaSG.dsm"
		 -na;
connectAttr "TradeFoundryLeadPatinaSG.msg" "materialInfo28.sg";
connectAttr "TradeFoundryLeadPatinaProfile.o1" "TradeFoundryLeadPatinaReading.i1x"
		;
connectAttr "TradeFoundryLeadPatinaScatter.ocr" "TradeFoundryLeadPatinaReading.i1y"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyLayout.o" "TradeFoundrySandCastGreyIronBody.uv"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyLayout.ofs" "TradeFoundrySandCastGreyIronBody.fs"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessChart.o" "TradeFoundrySandCastGreyIronProcess.uv"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessChart.ofs" "TradeFoundrySandCastGreyIronProcess.fs"
		;
connectAttr "TradeFoundrySandCastGreyIronProcess.ocr" "TradeFoundrySandCastGreyIronProcessGauge.v"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionChart.o" "TradeFoundrySandCastGreyIronInclusion.uv"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionChart.ofs" "TradeFoundrySandCastGreyIronInclusion.fs"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusion.ocr" "TradeFoundrySandCastGreyIronInclusionGauge.v"
		;
connectAttr "TradeFoundrySandCastGreyIronGrainChart.o" "TradeFoundrySandCastGreyIronGrain.uv"
		;
connectAttr "TradeFoundrySandCastGreyIronGrainChart.ofs" "TradeFoundrySandCastGreyIronGrain.fs"
		;
connectAttr "TradeFoundrySandCastGreyIronGrain.ocr" "TradeFoundrySandCastGreyIronGrainGauge.v"
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeChart.o" "TradeFoundrySandCastGreyIronEdge.uv"
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeChart.ofs" "TradeFoundrySandCastGreyIronEdge.fs"
		;
connectAttr "TradeFoundrySandCastGreyIronEdge.ocr" "TradeFoundrySandCastGreyIronEdgeGauge.v"
		;
connectAttr "TradeFoundrySandCastGreyIronChill0.o" "TradeFoundrySandCastGreyIronChill.i1[0]"
		;
connectAttr "TradeFoundrySandCastGreyIronChill1.o" "TradeFoundrySandCastGreyIronChill.i1[1]"
		;
connectAttr "TradeFoundrySandCastGreyIronBody.ocr" "TradeFoundrySandCastGreyIronChill0.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionGauge.ocr" "TradeFoundrySandCastGreyIronChill1.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronChill.o1" "TradeFoundrySandCastGreyIronGas.c1r"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessGauge.ocr" "TradeFoundrySandCastGreyIronGas.c2r"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionGauge.ocr" "TradeFoundrySandCastGreyIronGas.b"
		;
connectAttr "TradeFoundrySandCastGreyIronMelt0.o" "TradeFoundrySandCastGreyIronMelt.i1[0]"
		;
connectAttr "TradeFoundrySandCastGreyIronMelt1.o" "TradeFoundrySandCastGreyIronMelt.i1[1]"
		;
connectAttr "TradeFoundrySandCastGreyIronMelt2.o" "TradeFoundrySandCastGreyIronMelt.i1[2]"
		;
connectAttr "TradeFoundrySandCastGreyIronBody.ocr" "TradeFoundrySandCastGreyIronMelt0.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessGauge.ocr" "TradeFoundrySandCastGreyIronMelt1.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionGauge.ocr" "TradeFoundrySandCastGreyIronMelt2.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronGrainGauge.ocr" "TradeFoundrySandCastGreyIronContact.c1r"
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeGauge.ocr" "TradeFoundrySandCastGreyIronContact.c2r"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessGauge.ocr" "TradeFoundrySandCastGreyIronContact.b"
		;
connectAttr "TradeFoundrySandCastGreyIronBearing0.o" "TradeFoundrySandCastGreyIronBearing.i1[0]"
		;
connectAttr "TradeFoundrySandCastGreyIronBearing1.o" "TradeFoundrySandCastGreyIronBearing.i1[1]"
		;
connectAttr "TradeFoundrySandCastGreyIronBearing2.o" "TradeFoundrySandCastGreyIronBearing.i1[2]"
		;
connectAttr "TradeFoundrySandCastGreyIronBearing3.o" "TradeFoundrySandCastGreyIronBearing.i1[3]"
		;
connectAttr "TradeFoundrySandCastGreyIronGas.opr" "TradeFoundrySandCastGreyIronBearing0.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronContact.opr" "TradeFoundrySandCastGreyIronBearing1.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeGauge.ocr" "TradeFoundrySandCastGreyIronBearing2.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronInclusionGauge.ocr" "TradeFoundrySandCastGreyIronBearing3.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronProfile0.o" "TradeFoundrySandCastGreyIronProfile.i1[0]"
		;
connectAttr "TradeFoundrySandCastGreyIronProfile1.o" "TradeFoundrySandCastGreyIronProfile.i1[1]"
		;
connectAttr "TradeFoundrySandCastGreyIronProfile2.o" "TradeFoundrySandCastGreyIronProfile.i1[2]"
		;
connectAttr "TradeFoundrySandCastGreyIronGas.opr" "TradeFoundrySandCastGreyIronProfile0.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronContact.opr" "TradeFoundrySandCastGreyIronProfile1.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronGrainGauge.ocr" "TradeFoundrySandCastGreyIronProfile2.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyColour0.o" "TradeFoundrySandCastGreyIronBodyColour.i1[0]"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyColour1.o" "TradeFoundrySandCastGreyIronBodyColour.i1[1]"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyColour2.o" "TradeFoundrySandCastGreyIronBodyColour.i1[2]"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyColour3.o" "TradeFoundrySandCastGreyIronBodyColour.i1[3]"
		;
connectAttr "TradeFoundrySandCastGreyIronMelt.o1" "TradeFoundrySandCastGreyIronBodyColour0.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronProcessGauge.ocr" "TradeFoundrySandCastGreyIronBodyColour1.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronContact.opr" "TradeFoundrySandCastGreyIronBodyColour2.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeGauge.ocr" "TradeFoundrySandCastGreyIronBodyColour3.i1"
		;
connectAttr "TradeFoundrySandCastGreyIronBodyColour.o1" "TradeFoundrySandCastGreyIronPigment.v"
		;
connectAttr "TradeFoundrySandCastGreyIronBearing.o1" "TradeFoundrySandCastGreyIronScatter.v"
		;
connectAttr "TradeFoundrySandCastGreyIronPigment.oc" "TradeFoundrySandCastGreyIron.base_color"
		;
connectAttr "TradeFoundrySandCastGreyIronScatter.ocr" "TradeFoundrySandCastGreyIron.specular_roughness"
		;
connectAttr "TradeFoundrySandCastGreyIronStrike.o" "TradeFoundrySandCastGreyIron.n"
		;
connectAttr "TradeFoundrySandCastGreyIronProfile.o1" "TradeFoundrySandCastGreyIronStrike.bv"
		;
connectAttr "TradeFoundrySandCastGreyIron.out" "TradeFoundrySandCastGreyIronSG.ss"
		;
connectAttr "TradeFoundrySandCastGreyIronBenchShape.iog" "TradeFoundrySandCastGreyIronSG.dsm"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronSG.msg" "materialInfo29.sg";
connectAttr "TradeFoundrySandCastGreyIronProfile.o1" "TradeFoundrySandCastGreyIronReading.i1x"
		;
connectAttr "TradeFoundrySandCastGreyIronScatter.ocr" "TradeFoundrySandCastGreyIronReading.i1y"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyLayout.o" "TradeFoundryPatternedTreadPlateBody.uv"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyLayout.ofs" "TradeFoundryPatternedTreadPlateBody.fs"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcessLayout.o" "TradeFoundryPatternedTreadPlateProcess.uv"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcessLayout.ofs" "TradeFoundryPatternedTreadPlateProcess.fs"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusionChart.o" "TradeFoundryPatternedTreadPlateInclusion.uv"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusionChart.ofs" "TradeFoundryPatternedTreadPlateInclusion.fs"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusion.ocr" "TradeFoundryPatternedTreadPlateInclusionGauge.v"
		;
connectAttr "TradeFoundryPatternedTreadPlateGrainLayout.o" "TradeFoundryPatternedTreadPlateGrain.uv"
		;
connectAttr "TradeFoundryPatternedTreadPlateGrainLayout.ofs" "TradeFoundryPatternedTreadPlateGrain.fs"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdgeChart.o" "TradeFoundryPatternedTreadPlateEdge.uv"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdgeChart.ofs" "TradeFoundryPatternedTreadPlateEdge.fs"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdge.ocr" "TradeFoundryPatternedTreadPlateEdgeGauge.v"
		;
connectAttr "TradeFoundryPatternedTreadPlateBody.ocr" "TradeFoundryPatternedTreadPlatePress.v"
		;
connectAttr "TradeFoundryPatternedTreadPlateImpression0.o" "TradeFoundryPatternedTreadPlateImpression.i1[0]"
		;
connectAttr "TradeFoundryPatternedTreadPlateImpression1.o" "TradeFoundryPatternedTreadPlateImpression.i1[1]"
		;
connectAttr "TradeFoundryPatternedTreadPlateImpression2.o" "TradeFoundryPatternedTreadPlateImpression.i1[2]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBody.ocr" "TradeFoundryPatternedTreadPlateImpression0.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcess.ocr" "TradeFoundryPatternedTreadPlateImpression1.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusionGauge.ocr" "TradeFoundryPatternedTreadPlateImpression2.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcess.ocr" "TradeFoundryPatternedTreadPlateVent.c1r"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusionGauge.ocr" "TradeFoundryPatternedTreadPlateVent.c2r"
		;
connectAttr "TradeFoundryPatternedTreadPlatePress.ocr" "TradeFoundryPatternedTreadPlateVent.b"
		;
connectAttr "TradeFoundryPatternedTreadPlateGrain.ocr" "TradeFoundryPatternedTreadPlateContact.c1r"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdgeGauge.ocr" "TradeFoundryPatternedTreadPlateContact.c2r"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcess.ocr" "TradeFoundryPatternedTreadPlateContact.b"
		;
connectAttr "TradeFoundryPatternedTreadPlateBearing0.o" "TradeFoundryPatternedTreadPlateBearing.i1[0]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBearing1.o" "TradeFoundryPatternedTreadPlateBearing.i1[1]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBearing2.o" "TradeFoundryPatternedTreadPlateBearing.i1[2]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBearing3.o" "TradeFoundryPatternedTreadPlateBearing.i1[3]"
		;
connectAttr "TradeFoundryPatternedTreadPlateImpression.o1" "TradeFoundryPatternedTreadPlateBearing0.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateContact.opr" "TradeFoundryPatternedTreadPlateBearing1.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdgeGauge.ocr" "TradeFoundryPatternedTreadPlateBearing2.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateInclusionGauge.ocr" "TradeFoundryPatternedTreadPlateBearing3.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateProfile0.o" "TradeFoundryPatternedTreadPlateProfile.i1[0]"
		;
connectAttr "TradeFoundryPatternedTreadPlateProfile1.o" "TradeFoundryPatternedTreadPlateProfile.i1[1]"
		;
connectAttr "TradeFoundryPatternedTreadPlateProfile2.o" "TradeFoundryPatternedTreadPlateProfile.i1[2]"
		;
connectAttr "TradeFoundryPatternedTreadPlateImpression.o1" "TradeFoundryPatternedTreadPlateProfile0.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateContact.opr" "TradeFoundryPatternedTreadPlateProfile1.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateGrain.ocr" "TradeFoundryPatternedTreadPlateProfile2.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour0.o" "TradeFoundryPatternedTreadPlateBodyColour.i1[0]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour1.o" "TradeFoundryPatternedTreadPlateBodyColour.i1[1]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour2.o" "TradeFoundryPatternedTreadPlateBodyColour.i1[2]"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour3.o" "TradeFoundryPatternedTreadPlateBodyColour.i1[3]"
		;
connectAttr "TradeFoundryPatternedTreadPlateVent.opr" "TradeFoundryPatternedTreadPlateBodyColour0.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateProcess.ocr" "TradeFoundryPatternedTreadPlateBodyColour1.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateContact.opr" "TradeFoundryPatternedTreadPlateBodyColour2.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateEdgeGauge.ocr" "TradeFoundryPatternedTreadPlateBodyColour3.i1"
		;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour.o1" "TradeFoundryPatternedTreadPlatePigment.v"
		;
connectAttr "TradeFoundryPatternedTreadPlateBearing.o1" "TradeFoundryPatternedTreadPlateScatter.v"
		;
connectAttr "TradeFoundryPatternedTreadPlatePigment.oc" "TradeFoundryPatternedTreadPlate.base_color"
		;
connectAttr "TradeFoundryPatternedTreadPlateScatter.ocr" "TradeFoundryPatternedTreadPlate.specular_roughness"
		;
connectAttr "TradeFoundryPatternedTreadPlateStrike.o" "TradeFoundryPatternedTreadPlate.n"
		;
connectAttr "TradeFoundryPatternedTreadPlateProfile.o1" "TradeFoundryPatternedTreadPlateStrike.bv"
		;
connectAttr "TradeFoundryPatternedTreadPlate.out" "TradeFoundryPatternedTreadPlateSG.ss"
		;
connectAttr "TradeFoundryPatternedTreadPlateBenchShape.iog" "TradeFoundryPatternedTreadPlateSG.dsm"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateSG.msg" "materialInfo30.sg";
connectAttr "TradeFoundryPatternedTreadPlateProfile.o1" "TradeFoundryPatternedTreadPlateReading.i1x"
		;
connectAttr "TradeFoundryPatternedTreadPlateScatter.ocr" "TradeFoundryPatternedTreadPlateReading.i1y"
		;
connectAttr "TradeFoundryColdRivetHeadBodyLayout.o" "TradeFoundryColdRivetHeadBody.uv"
		;
connectAttr "TradeFoundryColdRivetHeadBodyLayout.ofs" "TradeFoundryColdRivetHeadBody.fs"
		;
connectAttr "TradeFoundryColdRivetHeadProcessLayout.o" "TradeFoundryColdRivetHeadProcess.uv"
		;
connectAttr "TradeFoundryColdRivetHeadProcessLayout.ofs" "TradeFoundryColdRivetHeadProcess.fs"
		;
connectAttr "TradeFoundryColdRivetHeadInclusionChart.o" "TradeFoundryColdRivetHeadInclusion.uv"
		;
connectAttr "TradeFoundryColdRivetHeadInclusionChart.ofs" "TradeFoundryColdRivetHeadInclusion.fs"
		;
connectAttr "TradeFoundryColdRivetHeadInclusion.ocr" "TradeFoundryColdRivetHeadInclusionGauge.v"
		;
connectAttr "TradeFoundryColdRivetHeadGrainChart.o" "TradeFoundryColdRivetHeadGrain.uv"
		;
connectAttr "TradeFoundryColdRivetHeadGrainChart.ofs" "TradeFoundryColdRivetHeadGrain.fs"
		;
connectAttr "TradeFoundryColdRivetHeadGrain.ocr" "TradeFoundryColdRivetHeadGrainGauge.v"
		;
connectAttr "TradeFoundryColdRivetHeadEdgeChart.o" "TradeFoundryColdRivetHeadEdge.uv"
		;
connectAttr "TradeFoundryColdRivetHeadEdgeChart.ofs" "TradeFoundryColdRivetHeadEdge.fs"
		;
connectAttr "TradeFoundryColdRivetHeadEdge.ocr" "TradeFoundryColdRivetHeadEdgeGauge.v"
		;
connectAttr "TradeFoundryColdRivetHeadBody.ocr" "TradeFoundryColdRivetHeadPress.v"
		;
connectAttr "TradeFoundryColdRivetHeadImpression0.o" "TradeFoundryColdRivetHeadImpression.i1[0]"
		;
connectAttr "TradeFoundryColdRivetHeadImpression1.o" "TradeFoundryColdRivetHeadImpression.i1[1]"
		;
connectAttr "TradeFoundryColdRivetHeadImpression2.o" "TradeFoundryColdRivetHeadImpression.i1[2]"
		;
connectAttr "TradeFoundryColdRivetHeadBody.ocr" "TradeFoundryColdRivetHeadImpression0.i1"
		;
connectAttr "TradeFoundryColdRivetHeadProcess.ocr" "TradeFoundryColdRivetHeadImpression1.i1"
		;
connectAttr "TradeFoundryColdRivetHeadInclusionGauge.ocr" "TradeFoundryColdRivetHeadImpression2.i1"
		;
connectAttr "TradeFoundryColdRivetHeadProcess.ocr" "TradeFoundryColdRivetHeadVent.c1r"
		;
connectAttr "TradeFoundryColdRivetHeadInclusionGauge.ocr" "TradeFoundryColdRivetHeadVent.c2r"
		;
connectAttr "TradeFoundryColdRivetHeadPress.ocr" "TradeFoundryColdRivetHeadVent.b"
		;
connectAttr "TradeFoundryColdRivetHeadGrainGauge.ocr" "TradeFoundryColdRivetHeadContact.c1r"
		;
connectAttr "TradeFoundryColdRivetHeadEdgeGauge.ocr" "TradeFoundryColdRivetHeadContact.c2r"
		;
connectAttr "TradeFoundryColdRivetHeadProcess.ocr" "TradeFoundryColdRivetHeadContact.b"
		;
connectAttr "TradeFoundryColdRivetHeadBearing0.o" "TradeFoundryColdRivetHeadBearing.i1[0]"
		;
connectAttr "TradeFoundryColdRivetHeadBearing1.o" "TradeFoundryColdRivetHeadBearing.i1[1]"
		;
connectAttr "TradeFoundryColdRivetHeadBearing2.o" "TradeFoundryColdRivetHeadBearing.i1[2]"
		;
connectAttr "TradeFoundryColdRivetHeadBearing3.o" "TradeFoundryColdRivetHeadBearing.i1[3]"
		;
connectAttr "TradeFoundryColdRivetHeadImpression.o1" "TradeFoundryColdRivetHeadBearing0.i1"
		;
connectAttr "TradeFoundryColdRivetHeadContact.opr" "TradeFoundryColdRivetHeadBearing1.i1"
		;
connectAttr "TradeFoundryColdRivetHeadEdgeGauge.ocr" "TradeFoundryColdRivetHeadBearing2.i1"
		;
connectAttr "TradeFoundryColdRivetHeadInclusionGauge.ocr" "TradeFoundryColdRivetHeadBearing3.i1"
		;
connectAttr "TradeFoundryColdRivetHeadProfile0.o" "TradeFoundryColdRivetHeadProfile.i1[0]"
		;
connectAttr "TradeFoundryColdRivetHeadProfile1.o" "TradeFoundryColdRivetHeadProfile.i1[1]"
		;
connectAttr "TradeFoundryColdRivetHeadProfile2.o" "TradeFoundryColdRivetHeadProfile.i1[2]"
		;
connectAttr "TradeFoundryColdRivetHeadImpression.o1" "TradeFoundryColdRivetHeadProfile0.i1"
		;
connectAttr "TradeFoundryColdRivetHeadContact.opr" "TradeFoundryColdRivetHeadProfile1.i1"
		;
connectAttr "TradeFoundryColdRivetHeadGrainGauge.ocr" "TradeFoundryColdRivetHeadProfile2.i1"
		;
connectAttr "TradeFoundryColdRivetHeadBodyColour0.o" "TradeFoundryColdRivetHeadBodyColour.i1[0]"
		;
connectAttr "TradeFoundryColdRivetHeadBodyColour1.o" "TradeFoundryColdRivetHeadBodyColour.i1[1]"
		;
connectAttr "TradeFoundryColdRivetHeadBodyColour2.o" "TradeFoundryColdRivetHeadBodyColour.i1[2]"
		;
connectAttr "TradeFoundryColdRivetHeadBodyColour3.o" "TradeFoundryColdRivetHeadBodyColour.i1[3]"
		;
connectAttr "TradeFoundryColdRivetHeadVent.opr" "TradeFoundryColdRivetHeadBodyColour0.i1"
		;
connectAttr "TradeFoundryColdRivetHeadProcess.ocr" "TradeFoundryColdRivetHeadBodyColour1.i1"
		;
connectAttr "TradeFoundryColdRivetHeadContact.opr" "TradeFoundryColdRivetHeadBodyColour2.i1"
		;
connectAttr "TradeFoundryColdRivetHeadEdgeGauge.ocr" "TradeFoundryColdRivetHeadBodyColour3.i1"
		;
connectAttr "TradeFoundryColdRivetHeadBodyColour.o1" "TradeFoundryColdRivetHeadPigment.v"
		;
connectAttr "TradeFoundryColdRivetHeadBearing.o1" "TradeFoundryColdRivetHeadScatter.v"
		;
connectAttr "TradeFoundryColdRivetHeadPigment.oc" "TradeFoundryColdRivetHead.base_color"
		;
connectAttr "TradeFoundryColdRivetHeadScatter.ocr" "TradeFoundryColdRivetHead.specular_roughness"
		;
connectAttr "TradeFoundryColdRivetHeadStrike.o" "TradeFoundryColdRivetHead.n";
connectAttr "TradeFoundryColdRivetHeadProfile.o1" "TradeFoundryColdRivetHeadStrike.bv"
		;
connectAttr "TradeFoundryColdRivetHead.out" "TradeFoundryColdRivetHeadSG.ss";
connectAttr "TradeFoundryColdRivetHeadBenchShape.iog" "TradeFoundryColdRivetHeadSG.dsm"
		 -na;
connectAttr "TradeFoundryColdRivetHeadSG.msg" "materialInfo31.sg";
connectAttr "TradeFoundryColdRivetHeadProfile.o1" "TradeFoundryColdRivetHeadReading.i1x"
		;
connectAttr "TradeFoundryColdRivetHeadScatter.ocr" "TradeFoundryColdRivetHeadReading.i1y"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyLayout.o" "TradeFoundryWheelTurnedPhosphorBronzeBody.uv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyLayout.ofs" "TradeFoundryWheelTurnedPhosphorBronzeBody.fs"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcessLayout.o" "TradeFoundryWheelTurnedPhosphorBronzeProcess.uv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcessLayout.ofs" "TradeFoundryWheelTurnedPhosphorBronzeProcess.fs"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionChart.o" "TradeFoundryWheelTurnedPhosphorBronzeInclusion.uv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionChart.ofs" "TradeFoundryWheelTurnedPhosphorBronzeInclusion.fs"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusion.ocr" "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge.v"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrainLayout.o" "TradeFoundryWheelTurnedPhosphorBronzeGrain.uv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrainLayout.ofs" "TradeFoundryWheelTurnedPhosphorBronzeGrain.fs"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdgeLayout.o" "TradeFoundryWheelTurnedPhosphorBronzeEdge.uv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdgeLayout.ofs" "TradeFoundryWheelTurnedPhosphorBronzeEdge.fs"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcess.ocr" "TradeFoundryWheelTurnedPhosphorBronzePolisher.v"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet0.o" "TradeFoundryWheelTurnedPhosphorBronzeFacet.i1[0]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet1.o" "TradeFoundryWheelTurnedPhosphorBronzeFacet.i1[1]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet2.o" "TradeFoundryWheelTurnedPhosphorBronzeFacet.i1[2]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBody.ocr" "TradeFoundryWheelTurnedPhosphorBronzeFacet0.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzePolisher.ocr" "TradeFoundryWheelTurnedPhosphorBronzeFacet1.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeFacet2.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzePolisher.ocr" "TradeFoundryWheelTurnedPhosphorBronzeGleam.c1r"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeGleam.c2r"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBody.ocr" "TradeFoundryWheelTurnedPhosphorBronzeGleam.b"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrain.ocr" "TradeFoundryWheelTurnedPhosphorBronzeContact.c1r"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeContact.c2r"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcess.ocr" "TradeFoundryWheelTurnedPhosphorBronzeContact.b"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing0.o" "TradeFoundryWheelTurnedPhosphorBronzeBearing.i1[0]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing1.o" "TradeFoundryWheelTurnedPhosphorBronzeBearing.i1[1]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing2.o" "TradeFoundryWheelTurnedPhosphorBronzeBearing.i1[2]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing3.o" "TradeFoundryWheelTurnedPhosphorBronzeBearing.i1[3]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet.o1" "TradeFoundryWheelTurnedPhosphorBronzeBearing0.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeContact.opr" "TradeFoundryWheelTurnedPhosphorBronzeBearing1.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeBearing2.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeBearing3.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile0.o" "TradeFoundryWheelTurnedPhosphorBronzeProfile.i1[0]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile1.o" "TradeFoundryWheelTurnedPhosphorBronzeProfile.i1[1]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile2.o" "TradeFoundryWheelTurnedPhosphorBronzeProfile.i1[2]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet.o1" "TradeFoundryWheelTurnedPhosphorBronzeProfile0.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeContact.opr" "TradeFoundryWheelTurnedPhosphorBronzeProfile1.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrain.ocr" "TradeFoundryWheelTurnedPhosphorBronzeProfile2.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour0.o" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.i1[0]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour1.o" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.i1[1]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour2.o" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.i1[2]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour3.o" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.i1[3]"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGleam.opr" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour0.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcess.ocr" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour1.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeContact.opr" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour2.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdge.ocr" "TradeFoundryWheelTurnedPhosphorBronzeBodyColour3.i1"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.o1" "TradeFoundryWheelTurnedPhosphorBronzePigment.v"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing.o1" "TradeFoundryWheelTurnedPhosphorBronzeScatter.v"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzePigment.oc" "TradeFoundryWheelTurnedPhosphorBronze.base_color"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeScatter.ocr" "TradeFoundryWheelTurnedPhosphorBronze.specular_roughness"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeStrike.o" "TradeFoundryWheelTurnedPhosphorBronze.n"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile.o1" "TradeFoundryWheelTurnedPhosphorBronzeStrike.bv"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronze.out" "TradeFoundryWheelTurnedPhosphorBronzeSG.ss"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBenchShape.iog" "TradeFoundryWheelTurnedPhosphorBronzeSG.dsm"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeSG.msg" "materialInfo32.sg";
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile.o1" "TradeFoundryWheelTurnedPhosphorBronzeReading.i1x"
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeScatter.ocr" "TradeFoundryWheelTurnedPhosphorBronzeReading.i1y"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyLayout.o" "TradeFoundryLozengeEmbossedZincBody.uv"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyLayout.ofs" "TradeFoundryLozengeEmbossedZincBody.fs"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcessLayout.o" "TradeFoundryLozengeEmbossedZincProcess.uv"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcessLayout.ofs" "TradeFoundryLozengeEmbossedZincProcess.fs"
		;
connectAttr "TradeFoundryLozengeEmbossedZincInclusionLayout.o" "TradeFoundryLozengeEmbossedZincInclusion.uv"
		;
connectAttr "TradeFoundryLozengeEmbossedZincInclusionLayout.ofs" "TradeFoundryLozengeEmbossedZincInclusion.fs"
		;
connectAttr "TradeFoundryLozengeEmbossedZincGrainLayout.o" "TradeFoundryLozengeEmbossedZincGrain.uv"
		;
connectAttr "TradeFoundryLozengeEmbossedZincGrainLayout.ofs" "TradeFoundryLozengeEmbossedZincGrain.fs"
		;
connectAttr "TradeFoundryLozengeEmbossedZincEdgeLayout.o" "TradeFoundryLozengeEmbossedZincEdge.uv"
		;
connectAttr "TradeFoundryLozengeEmbossedZincEdgeLayout.ofs" "TradeFoundryLozengeEmbossedZincEdge.fs"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBody.ocr" "TradeFoundryLozengeEmbossedZincKeyway.v"
		;
connectAttr "TradeFoundryLozengeEmbossedZincDam0.o" "TradeFoundryLozengeEmbossedZincDam.i1[0]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincDam1.o" "TradeFoundryLozengeEmbossedZincDam.i1[1]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincDam2.o" "TradeFoundryLozengeEmbossedZincDam.i1[2]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBody.ocr" "TradeFoundryLozengeEmbossedZincDam0.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcess.ocr" "TradeFoundryLozengeEmbossedZincDam1.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincInclusion.ocr" "TradeFoundryLozengeEmbossedZincDam2.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcess.ocr" "TradeFoundryLozengeEmbossedZincSet.c1r"
		;
connectAttr "TradeFoundryLozengeEmbossedZincInclusion.ocr" "TradeFoundryLozengeEmbossedZincSet.c2r"
		;
connectAttr "TradeFoundryLozengeEmbossedZincKeyway.ocr" "TradeFoundryLozengeEmbossedZincSet.b"
		;
connectAttr "TradeFoundryLozengeEmbossedZincGrain.ocr" "TradeFoundryLozengeEmbossedZincContact.c1r"
		;
connectAttr "TradeFoundryLozengeEmbossedZincEdge.ocr" "TradeFoundryLozengeEmbossedZincContact.c2r"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcess.ocr" "TradeFoundryLozengeEmbossedZincContact.b"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBearing0.o" "TradeFoundryLozengeEmbossedZincBearing.i1[0]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBearing1.o" "TradeFoundryLozengeEmbossedZincBearing.i1[1]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBearing2.o" "TradeFoundryLozengeEmbossedZincBearing.i1[2]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBearing3.o" "TradeFoundryLozengeEmbossedZincBearing.i1[3]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincDam.o1" "TradeFoundryLozengeEmbossedZincBearing0.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincContact.opr" "TradeFoundryLozengeEmbossedZincBearing1.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincEdge.ocr" "TradeFoundryLozengeEmbossedZincBearing2.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincInclusion.ocr" "TradeFoundryLozengeEmbossedZincBearing3.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProfile0.o" "TradeFoundryLozengeEmbossedZincProfile.i1[0]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProfile1.o" "TradeFoundryLozengeEmbossedZincProfile.i1[1]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProfile2.o" "TradeFoundryLozengeEmbossedZincProfile.i1[2]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincDam.o1" "TradeFoundryLozengeEmbossedZincProfile0.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincContact.opr" "TradeFoundryLozengeEmbossedZincProfile1.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincGrain.ocr" "TradeFoundryLozengeEmbossedZincProfile2.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour0.o" "TradeFoundryLozengeEmbossedZincBodyColour.i1[0]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour1.o" "TradeFoundryLozengeEmbossedZincBodyColour.i1[1]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour2.o" "TradeFoundryLozengeEmbossedZincBodyColour.i1[2]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour3.o" "TradeFoundryLozengeEmbossedZincBodyColour.i1[3]"
		;
connectAttr "TradeFoundryLozengeEmbossedZincSet.opr" "TradeFoundryLozengeEmbossedZincBodyColour0.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProcess.ocr" "TradeFoundryLozengeEmbossedZincBodyColour1.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincContact.opr" "TradeFoundryLozengeEmbossedZincBodyColour2.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincEdge.ocr" "TradeFoundryLozengeEmbossedZincBodyColour3.i1"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour.o1" "TradeFoundryLozengeEmbossedZincPigment.v"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBearing.o1" "TradeFoundryLozengeEmbossedZincScatter.v"
		;
connectAttr "TradeFoundryLozengeEmbossedZincPigment.oc" "TradeFoundryLozengeEmbossedZinc.base_color"
		;
connectAttr "TradeFoundryLozengeEmbossedZincScatter.ocr" "TradeFoundryLozengeEmbossedZinc.specular_roughness"
		;
connectAttr "TradeFoundryLozengeEmbossedZincStrike.o" "TradeFoundryLozengeEmbossedZinc.n"
		;
connectAttr "TradeFoundryLozengeEmbossedZincProfile.o1" "TradeFoundryLozengeEmbossedZincStrike.bv"
		;
connectAttr "TradeFoundryLozengeEmbossedZinc.out" "TradeFoundryLozengeEmbossedZincSG.ss"
		;
connectAttr "TradeFoundryLozengeEmbossedZincBenchShape.iog" "TradeFoundryLozengeEmbossedZincSG.dsm"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincSG.msg" "materialInfo33.sg";
connectAttr "TradeFoundryLozengeEmbossedZincProfile.o1" "TradeFoundryLozengeEmbossedZincReading.i1x"
		;
connectAttr "TradeFoundryLozengeEmbossedZincScatter.ocr" "TradeFoundryLozengeEmbossedZincReading.i1y"
		;
connectAttr "TradeFoundryWroughtIronSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryMildSteelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryCrucibleSteelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryHardenedSpringSteelSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryGalvanisedIronSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryTinplateSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradeFoundryTinnedCopperSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryRolledZincSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryLeadFlashingSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryLeadCameSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryCopperSheetSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryBrassSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryGunmetalBronzeSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryBellBronzeSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryNickelSilverSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryPewterSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryBritanniaMetalSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundrySolderSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryGraphiteSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryBlackleadStovePolishSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryCoalClinkerSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryForgeScaleSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryIronFilingsSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryVerdigrisSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryCopperOxideSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryZincBloomSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryLeadPatinaSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundrySandCastGreyIronSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryPatternedTreadPlateSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryColdRivetHeadSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradeFoundryLozengeEmbossedZincSG.pa" ":renderPartition.st" -na;
connectAttr "TradeFoundryWroughtIron.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryMildSteel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryCrucibleSteel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryHardenedSpringSteel.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryGalvanisedIron.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryTinplate.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheet.msg" ":defaultShaderList1.s" 
		-na;
connectAttr "TradeFoundryTinnedCopper.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryRolledZinc.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryLeadFlashing.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryLeadCame.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryCopperSheet.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryBrass.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryGunmetalBronze.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryBellBronze.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryNickelSilver.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryPewter.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryBritanniaMetal.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundrySolder.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryGraphite.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryBlackleadStovePolish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryCoalClinker.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryForgeScale.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryIronFilings.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryVerdigris.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryCopperOxide.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryZincBloom.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryLeadPatina.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundrySandCastGreyIron.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryPatternedTreadPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryColdRivetHead.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronze.msg" ":defaultShaderList1.s" 
		-na;
connectAttr "TradeFoundryLozengeEmbossedZinc.msg" ":defaultShaderList1.s" -na;
connectAttr "TradeFoundryWroughtIronBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronPores.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryWroughtIronPores0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryWroughtIronPores1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryWroughtIronPores2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryWroughtIronRay.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryWroughtIronContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryWroughtIronBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryWroughtIronBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryWroughtIronProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWroughtIronStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryWroughtIronReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryMildSteelBodyChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryMildSteelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryMildSteelDraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryMildSteelDraw0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryMildSteelDraw1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryMildSteelRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelRibbon0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelRibbon1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelRibbon2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryMildSteelStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryMildSteelReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCrucibleSteelBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelFacet.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCrucibleSteelFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelGleam.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCrucibleSteelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCrucibleSteelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelGround.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronFlakes.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGalvanisedIronReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryTinplateProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateRaisedCoat.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryTinplateRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateGround.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryTinplateContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryTinplateBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryTinplateBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinplateStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryTinplateReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperGround.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryTinnedCopperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryTinnedCopperStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryTinnedCopperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincDraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryRolledZincDraw0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincDraw1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincRibbon0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincRibbon1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincRibbon2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryRolledZincBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryRolledZincStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryRolledZincReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadFlashingBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingVent.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadFlashingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadFlashingStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadFlashingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameBodyLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadCameProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameDraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameDraw0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameDraw1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameRoller.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameRibbon.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameRibbon0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameRibbon1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameRibbon2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadCameBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadCameBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadCameStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryLeadCameReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetDraw.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetDraw0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetDraw1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetRoller.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetRibbon.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetRibbon0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetRibbon1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetRibbon2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperSheetProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperSheetStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperSheetReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBrassBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassProcessLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBrassInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBrassGrainLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassEdgeLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassCords.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassSweep.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassSweep0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassSweep1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassSweep2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassGather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassGather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassGather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassGather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBrassStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBrassReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGunmetalBronzeBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeGas.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGunmetalBronzeMelt.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryGunmetalBronzeMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeVent.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBellBronzeContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBellBronzeBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBellBronzeBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBellBronzeProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryBellBronzeBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBellBronzeStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBellBronzeReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryNickelSilverBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverFacet.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryNickelSilverFacet0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryNickelSilverFacet1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryNickelSilverFacet2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryNickelSilverGleam.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryNickelSilverContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryNickelSilverStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryNickelSilverReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPewterBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterProcessChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryPewterInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPewterGrainChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterEdgeLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterChill.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterChill0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterChill1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterMelt.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterMelt0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterMelt1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterMelt2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryPewterStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryPewterReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryBritanniaMetalBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalCords.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalSweep.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalSweep0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalSweep1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalSweep2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGather.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGather0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGather1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGather2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBritanniaMetalReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySolderBodyLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySolderInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySolderGrainChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderChill.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderChill0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderChill1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderMelt.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderMelt0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderMelt1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderMelt2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySolderStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundrySolderReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteBodyChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphitePlies.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteStack.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteStack0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteStack1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteStack2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryGraphiteBodyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryGraphiteBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryGraphiteStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryGraphiteReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryBlackleadStovePolishBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishCarry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerChill.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerChill0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerChill1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradeFoundryCoalClinkerMelt.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerMelt0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerMelt1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerMelt2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCoalClinkerBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCoalClinkerBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCoalClinkerProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCoalClinkerStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCoalClinkerReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleFlakes.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryForgeScaleSpecimen.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryForgeScaleBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryForgeScaleBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryForgeScaleProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryForgeScaleBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryForgeScaleStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryForgeScaleReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryIronFilingsBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsFlakes.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryIronFilingsSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryIronFilingsBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryIronFilingsBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryIronFilingsProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryIronFilingsStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryIronFilingsReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryVerdigrisBodyChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryVerdigrisProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryVerdigrisGrains.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisBinder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBinder0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBinder1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBinder2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryVerdigrisStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryVerdigrisReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxideBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxidePool.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxidePool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxidePool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxidePool2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxideVitrify.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperOxideContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperOxideBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperOxideBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryCopperOxideProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryCopperOxideStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryCopperOxideReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryZincBloomBodyChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryZincBloomProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryZincBloomGrains.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomBinder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBinder0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBinder1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBinder2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryZincBloomStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryZincBloomReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradeFoundryLeadPatinaBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLeadPatinaStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryLeadPatinaReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundrySandCastGreyIronBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronGas.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronMelt.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateVent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadVent.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradeFoundryColdRivetHeadContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryColdRivetHeadReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeFacet2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGleam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincDam.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincSet.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "TradeFoundryWroughtIronBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryWroughtIronBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryWroughtIronProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryWroughtIronProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryWroughtIronInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryWroughtIronInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWroughtIronGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryWroughtIronEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryWroughtIronEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryWroughtIronPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryWroughtIronScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryMildSteelGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryMildSteelScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCrucibleSteelBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCrucibleSteelProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCrucibleSteelInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCrucibleSteelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCrucibleSteelGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCrucibleSteelEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCrucibleSteelPolisher.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCrucibleSteelPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCrucibleSteelScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryHardenedSpringSteelBody.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryHardenedSpringSteelBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelEdge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryHardenedSpringSteelCover.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryHardenedSpringSteelScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGalvanisedIronBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGalvanisedIronBodyGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryGalvanisedIronProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGalvanisedIronProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGalvanisedIronInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryGalvanisedIronInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGalvanisedIronGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGalvanisedIronEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGalvanisedIronEdgeGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryGalvanisedIronPlatelet.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGalvanisedIronPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGalvanisedIronScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryTinplateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryTinplateInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryTinplateGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplatePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinplateScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetPress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCorrugatedGalvanisedSheetScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryTinnedCopperBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryTinnedCopperInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryTinnedCopperGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryTinnedCopperCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryTinnedCopperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryRolledZincGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryRolledZincScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryLeadFlashingInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLeadFlashingGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryLeadFlashingPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadFlashingScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryLeadCameGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCamePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadCameScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperSheetProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperSheetInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCopperSheetGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperSheetPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperSheetScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassInclusionGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBrassScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGunmetalBronzeBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGunmetalBronzeProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGunmetalBronzeProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryGunmetalBronzeInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGunmetalBronzeGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryGunmetalBronzeEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGunmetalBronzeEdgeGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryGunmetalBronzePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGunmetalBronzeScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryBellBronzeBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBellBronzeGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzePress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBellBronzeScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryNickelSilverProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryNickelSilverInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryNickelSilverGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverPolisher.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryNickelSilverPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryNickelSilverScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterProcessGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryPewterGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryPewterScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBritanniaMetalBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBritanniaMetalProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryBritanniaMetalInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryBritanniaMetalInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBritanniaMetalGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBritanniaMetalEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBritanniaMetalPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryBritanniaMetalScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundrySolderBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundrySolderGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySolderScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGraphiteInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryGraphiteGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteContour.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphitePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryGraphiteScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryBlackleadStovePolishBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryBlackleadStovePolishScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCoalClinkerBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCoalClinkerBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCoalClinkerProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCoalClinkerProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryCoalClinkerInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCoalClinkerInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCoalClinkerGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCoalClinkerEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCoalClinkerEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCoalClinkerPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCoalClinkerScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryForgeScaleGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryForgeScaleEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScalePlatelet.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScalePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryForgeScaleScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryIronFilingsInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryIronFilingsGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsPlatelet.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryIronFilingsScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryVerdigrisInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryVerdigrisGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryVerdigrisScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperOxideProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryCopperOxideInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperOxideInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryCopperOxideGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperOxideEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryCopperOxideFrit.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxidePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryCopperOxideScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryZincBloomInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryZincBloomGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryZincBloomScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryLeadPatinaInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryLeadPatinaEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryLeadPatinaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundrySandCastGreyIronBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundrySandCastGreyIronProcess.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundrySandCastGreyIronProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundrySandCastGreyIronGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundrySandCastGreyIronEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundrySandCastGreyIronPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundrySandCastGreyIronScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryPatternedTreadPlateBody.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryPatternedTreadPlateProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateEdge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryPatternedTreadPlateEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlatePress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlatePigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryPatternedTreadPlateScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryColdRivetHeadBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryColdRivetHeadProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryColdRivetHeadInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryColdRivetHeadInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryColdRivetHeadGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryColdRivetHeadGrainGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryColdRivetHeadEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryColdRivetHeadEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryColdRivetHeadPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradeFoundryColdRivetHeadPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryColdRivetHeadScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzePolisher.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzePigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryWheelTurnedPhosphorBronzeScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincBody.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryLozengeEmbossedZincProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincEdge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradeFoundryLozengeEmbossedZincKeyway.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradeFoundryLozengeEmbossedZincScatter.msg" ":defaultTextureList1.tx"
		 -na;
// End of Foundry.ma
