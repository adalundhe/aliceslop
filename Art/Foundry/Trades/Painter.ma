//Maya ASCII 2027ff03 scene
//Name: Painter.ma
//Last modified: Tue, Dec 15, 2026 06:01:56 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "FE27AFE9-7846-DE72-010E-159ABDA94EA8";
createNode transform -s -n "persp";
	rename -uid "AA13B806-2B48-2709-9DB7-039B1FE7DB14";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "7D8603BE-7D48-C2B9-BA69-4D89F1557827";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "68F1DD8E-D44D-A9A9-A003-C5A91E73D55D";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "C51299A4-5743-8069-8634-6F92DE4950C1";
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
	rename -uid "B597BCC3-4F44-5DE2-DCCC-748FB29549D4";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "F00D5BA3-7043-21D1-3184-11A86D753E68";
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
	rename -uid "287287D3-5A46-F371-92C6-92B759C59A43";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "AAAF68C5-DB48-EA87-F630-7CA6711917A6";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "TradePainterLinseedOilPaintBench";
	rename -uid "06F493B1-2C49-9C1A-38E5-35B6B053A3CE";
	setAttr ".t" -type "double3" 0 0.725 0 ;
createNode mesh -n "TradePainterLinseedOilPaintBenchShape" -p "TradePainterLinseedOilPaintBench";
	rename -uid "30842ECB-B94F-4039-BE89-5886F277087F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterDistemperBench";
	rename -uid "E17390C2-F943-67A2-2E30-71B1CFDDAC17";
	setAttr ".t" -type "double3" 48 0.65 0 ;
createNode mesh -n "TradePainterDistemperBenchShape" -p "TradePainterDistemperBench";
	rename -uid "207C6B4F-E742-C8D4-5205-DE9E9CEFF5B1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterCaseinPaintBench";
	rename -uid "9B461061-DA48-CCD0-6F70-2EBB5D2D590D";
	setAttr ".t" -type "double3" 96 0.5 0 ;
createNode mesh -n "TradePainterCaseinPaintBenchShape" -p "TradePainterCaseinPaintBench";
	rename -uid "A80D3009-0844-C272-9B63-2AA4BF31E562";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterShellacBench";
	rename -uid "24757B98-DF4C-D108-5D0E-AABF24104B5E";
	setAttr ".t" -type "double3" 144 0.445 0 ;
createNode mesh -n "TradePainterShellacBenchShape" -p "TradePainterShellacBench";
	rename -uid "DEFE0DF2-2B42-AD46-DD49-76BE958C2677";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterFrenchPolishBench";
	rename -uid "9F58F450-F949-BDA9-0B5C-EE801D09B563";
	setAttr ".t" -type "double3" 192 1.05 0 ;
createNode mesh -n "TradePainterFrenchPolishBenchShape" -p "TradePainterFrenchPolishBench";
	rename -uid "18ABA577-0A42-A182-CFCD-0EA6D5942502";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterCopalVarnishBench";
	rename -uid "0D11969A-3148-3A01-34B5-80BBEF2197D1";
	setAttr ".t" -type "double3" 240 1.1 0 ;
createNode mesh -n "TradePainterCopalVarnishBenchShape" -p "TradePainterCopalVarnishBench";
	rename -uid "968B8FD3-5248-62BC-CE23-02986B922A5E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterSpiritVarnishBench";
	rename -uid "38CDD84A-4F48-48F4-3D14-CBA50B9930EC";
	setAttr ".t" -type "double3" 0 0.37 48 ;
createNode mesh -n "TradePainterSpiritVarnishBenchShape" -p "TradePainterSpiritVarnishBench";
	rename -uid "AF7C835C-FB45-13F2-B0D1-97A8A0F390C2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterJapannedLacquerBench";
	rename -uid "1C40AD44-9148-BFD6-C65D-B6880732EFD2";
	setAttr ".t" -type "double3" 48 0.235 48 ;
createNode mesh -n "TradePainterJapannedLacquerBenchShape" -p "TradePainterJapannedLacquerBench";
	rename -uid "E28977A4-734C-B6F8-0692-0BBD38158804";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterPaintedTinBench";
	rename -uid "9511374C-FF4F-9089-40A7-588AE5AAF9BB";
	setAttr ".t" -type "double3" 96 0.0435 48 ;
createNode mesh -n "TradePainterPaintedTinBenchShape" -p "TradePainterPaintedTinBench";
	rename -uid "A9D2F8AD-AF43-9D55-0234-F48B1BC72EE1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterEnamelPaintBench";
	rename -uid "C2CEB1D2-354E-E7E1-F7E0-19B63B219575";
	setAttr ".t" -type "double3" 144 0.8 48 ;
createNode mesh -n "TradePainterEnamelPaintBenchShape" -p "TradePainterEnamelPaintBench";
	rename -uid "6C8279ED-1146-85F4-FF63-09B330DE5E85";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterSignwritersSizeBench";
	rename -uid "B16DD4CD-9847-03AB-B80C-DE9EA0E0C498";
	setAttr ".t" -type "double3" 192 0.755 48 ;
createNode mesh -n "TradePainterSignwritersSizeBenchShape" -p "TradePainterSignwritersSizeBench";
	rename -uid "EE92BDA3-CC41-022D-3B83-D69970ADAB4F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterBituminousCoatingBench";
	rename -uid "5608A28E-2247-5BE2-7CF4-BDB5A61DEFD8";
	setAttr ".t" -type "double3" 240 0.44 48 ;
createNode mesh -n "TradePainterBituminousCoatingBenchShape" -p "TradePainterBituminousCoatingBench";
	rename -uid "40169CC7-6C40-021E-831E-A6AF2A5280AF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterTarredTimberBench";
	rename -uid "A9FF8DAE-7E46-0DFD-6A3E-2487A81865BD";
	setAttr ".t" -type "double3" 0 2.1 96 ;
createNode mesh -n "TradePainterTarredTimberBenchShape" -p "TradePainterTarredTimberBench";
	rename -uid "0A2ADDAC-4F43-0144-1D9B-DDBD69544C77";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterWaxPolishBench";
	rename -uid "C3D18354-E641-5C92-1791-848125981B6C";
	setAttr ".t" -type "double3" 48 1.1 96 ;
createNode mesh -n "TradePainterWaxPolishBenchShape" -p "TradePainterWaxPolishBench";
	rename -uid "B4B3F830-8844-12A3-E63D-A09313642412";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterEbonisedWoodBench";
	rename -uid "C94C7093-ED45-CBE5-E807-E1AA86ABF224";
	setAttr ".t" -type "double3" 96 0.915 96 ;
createNode mesh -n "TradePainterEbonisedWoodBenchShape" -p "TradePainterEbonisedWoodBench";
	rename -uid "A0DB331D-5147-AAC8-9B47-EAB3DB7EBB25";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterWalnutStainBench";
	rename -uid "72FBF315-E746-3C0E-5201-8991A11CF1A2";
	setAttr ".t" -type "double3" 144 1.2 96 ;
createNode mesh -n "TradePainterWalnutStainBenchShape" -p "TradePainterWalnutStainBench";
	rename -uid "DCF984E4-7B4B-FEA5-8FC4-26812CE0AEC8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterRedOxidePrimerBench";
	rename -uid "2ECE30DD-FF46-35A7-138A-78BB0A2EEEC5";
	setAttr ".t" -type "double3" 192 0.27 96 ;
createNode mesh -n "TradePainterRedOxidePrimerBenchShape" -p "TradePainterRedOxidePrimerBench";
	rename -uid "A463BAD5-AB49-E0AD-F602-798EA336B415";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterGessoBench";
	rename -uid "82E84D3B-1E4D-D36A-FDFF-708C510F2DBE";
	setAttr ".t" -type "double3" 240 0.525 96 ;
createNode mesh -n "TradePainterGessoBenchShape" -p "TradePainterGessoBench";
	rename -uid "36BA31F0-4E4A-4492-4F4F-87B0FF2BD243";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterMarbledPaintBench";
	rename -uid "DFBBFBB1-744D-BCCB-3BBD-8DA9CBBA45E8";
	setAttr ".t" -type "double3" 0 1.25 144 ;
createNode mesh -n "TradePainterMarbledPaintBenchShape" -p "TradePainterMarbledPaintBench";
	rename -uid "C694D2A7-5446-9586-D76D-CE872F63D083";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterGrainedPaintBench";
	rename -uid "5A52F184-664F-CCC2-76AE-51A8AD75906E";
	setAttr ".t" -type "double3" 48 0.955 144 ;
createNode mesh -n "TradePainterGrainedPaintBenchShape" -p "TradePainterGrainedPaintBench";
	rename -uid "B0720020-F748-94EF-9EE3-6AB0D9F3FA06";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterBronzingPaintBench";
	rename -uid "EB0AD581-FA4F-6AA3-5DA7-089F12F5CD3B";
	setAttr ".t" -type "double3" 96 0.505 144 ;
createNode mesh -n "TradePainterBronzingPaintBenchShape" -p "TradePainterBronzingPaintBench";
	rename -uid "63B41998-D44D-90A1-0CE5-0EAD0716B978";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterGlaziersPuttyBench";
	rename -uid "387422D6-CB47-98C8-7A45-448B996C1240";
	setAttr ".t" -type "double3" 144 0.425 144 ;
createNode mesh -n "TradePainterGlaziersPuttyBenchShape" -p "TradePainterGlaziersPuttyBench";
	rename -uid "8DDD7A8F-754F-4998-D0A1-B183692BDF1F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterOilclothVarnishBench";
	rename -uid "78B796CF-BA46-2632-879E-3D9975407E74";
	setAttr ".t" -type "double3" 192 0.0775 144 ;
createNode mesh -n "TradePainterOilclothVarnishBenchShape" -p "TradePainterOilclothVarnishBench";
	rename -uid "2CF9E698-A54C-097F-F998-8B8A9F0A6E02";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterBerlinBlackBench";
	rename -uid "03B4DF76-2045-2FF9-9C9D-E8BCB65D255E";
	setAttr ".t" -type "double3" 240 0.385 144 ;
createNode mesh -n "TradePainterBerlinBlackBenchShape" -p "TradePainterBerlinBlackBench";
	rename -uid "4FCA9B8F-4249-2641-E9B8-7A9C2487AE50";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterScumbledUmberDadoBench";
	rename -uid "3D650BED-004D-CC86-7A5D-47B06C8788F7";
	setAttr ".t" -type "double3" 0 0.705 192 ;
createNode mesh -n "TradePainterScumbledUmberDadoBenchShape" -p "TradePainterScumbledUmberDadoBench";
	rename -uid "BD47BDF1-3749-3A96-2F4E-429FF4423FCD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterBlueSizeBoundStencillingBench";
	rename -uid "6D60772E-3748-E049-1F2F-7C9416A150E5";
	setAttr ".t" -type "double3" 48 0.685 192 ;
createNode mesh -n "TradePainterBlueSizeBoundStencillingBenchShape" -p "TradePainterBlueSizeBoundStencillingBench";
	rename -uid "237294B8-834B-8F53-E122-00B4FD5BE445";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterLimewashedPlasterBench";
	rename -uid "BB8DCC9E-2C40-569B-D496-ABA6C285B52A";
	setAttr ".t" -type "double3" 96 0.8 192 ;
createNode mesh -n "TradePainterLimewashedPlasterBenchShape" -p "TradePainterLimewashedPlasterBench";
	rename -uid "F3F976A6-324A-7584-6E52-42A5B8CC86A1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "TradePainterBronzeUnderGreenGlazeBench";
	rename -uid "28305075-9D44-DBDB-40AB-D7A7E9C13142";
	setAttr ".t" -type "double3" 144 0.42 192 ;
createNode mesh -n "TradePainterBronzeUnderGreenGlazeBenchShape" -p "TradePainterBronzeUnderGreenGlazeBench";
	rename -uid "E0725979-5B4C-6D1A-864C-E58CA8F8FF4E";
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
	rename -uid "2F876D72-394C-417E-2809-B5A6EA03BE89";
	setAttr -s 30 ".lnk";
	setAttr -s 30 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "B11E49CC-A941-1104-32F9-288B1A337CBC";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "1D5CD819-154F-C1DC-1DDD-F7A48F3781CD";
createNode displayLayerManager -n "layerManager";
	rename -uid "9D78B358-1B41-F41A-695F-02B102C31ADA";
createNode displayLayer -n "defaultLayer";
	rename -uid "CE59A543-1A48-B99D-E708-F79555CE590E";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "9FE3774E-0749-AED5-81B8-A6ABE52352E2";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "5A48EB33-954C-5A82-E1B9-01999E64628C";
	setAttr ".g" yes;
createNode ramp -n "TradePainterLinseedOilPaintBody";
	rename -uid "C6F51F29-D54D-FA93-B6A2-E88D5DCF564A";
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
createNode place2dTexture -n "TradePainterLinseedOilPaintBodyLayout";
	rename -uid "A4EE9395-B44F-2B3F-8977-CA88EE9A2233";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.028999999 0.02117 ;
createNode ramp -n "TradePainterLinseedOilPaintProcess";
	rename -uid "F877407E-D04C-704F-6A56-34B019438919";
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
createNode place2dTexture -n "TradePainterLinseedOilPaintProcessLayout";
	rename -uid "5D802C19-604E-716F-75A6-4C8F2FC48C08";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".n" -type "float2" 0.013 0.0094900001 ;
createNode fractal -n "TradePainterLinseedOilPaintInclusion";
	rename -uid "B67E7C84-3441-E2AA-746C-4095350562C8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterLinseedOilPaintInclusionChart";
	rename -uid "D622F1DA-8F4C-1FCB-346C-A8B97DAD1192";
	setAttr ".re" -type "float2" 33 3 ;
createNode ramp -n "TradePainterLinseedOilPaintInclusionGauge";
	rename -uid "4C123F92-8046-23A1-95C6-699384EA7D94";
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
createNode ramp -n "TradePainterLinseedOilPaintGrain";
	rename -uid "D448A4DF-FB4F-56BC-64CD-9A8C924684FD";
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
createNode place2dTexture -n "TradePainterLinseedOilPaintGrainLayout";
	rename -uid "E740AE25-2642-EBB3-BE27-2EA2CBAFE75E";
	setAttr ".re" -type "float2" 177 1 ;
	setAttr ".n" -type "float2" 0.0080000004 0.0058400002 ;
createNode fractal -n "TradePainterLinseedOilPaintEdge";
	rename -uid "130AB016-D147-E28F-0308-7B8347E99375";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterLinseedOilPaintEdgeChart";
	rename -uid "B0DAD76E-F64B-0C32-2745-39AF9429D2E8";
	setAttr ".re" -type "float2" 262 128 ;
createNode ramp -n "TradePainterLinseedOilPaintEdgeGauge";
	rename -uid "166D3C09-9842-D695-7D67-678B4FC26098";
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
createNode blendColors -n "TradePainterLinseedOilPaintCarry";
	rename -uid "44C6DD42-CB4D-2267-E814-709228D42561";
createNode plusMinusAverage -n "TradePainterLinseedOilPaintBristles";
	rename -uid "C421523F-D340-7730-199B-8EA4B31CD3AD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterLinseedOilPaintBristles0";
	rename -uid "E21DD012-264D-6275-3CBB-9BBFA4487BA0";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterLinseedOilPaintBristles1";
	rename -uid "0F2A19AA-154F-60D0-C50D-99AA09324EC5";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterLinseedOilPaintBristles2";
	rename -uid "4C3AF2A1-DF4A-D529-1C41-D1B7C5A5E43C";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterLinseedOilPaintGlaze";
	rename -uid "C2499272-A942-18EF-7294-7A8C23BCAE0B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterLinseedOilPaintGlaze0";
	rename -uid "C91F0AE6-434A-092B-C185-2A8DB8C7C0DA";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterLinseedOilPaintGlaze1";
	rename -uid "C8F42620-454A-5DD9-161B-E89B052F331F";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterLinseedOilPaintContact";
	rename -uid "4CE1EFD2-9645-527F-6AFF-FBA9B21B57AB";
createNode plusMinusAverage -n "TradePainterLinseedOilPaintBearing";
	rename -uid "2840BA37-EC4E-74F3-83D3-49BE55AC9B19";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterLinseedOilPaintBearing0";
	rename -uid "FAB0D17A-8043-FF40-E25D-BC997DF8313A";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterLinseedOilPaintBearing1";
	rename -uid "84C88183-A843-D93B-F5A0-EA86FE417C74";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterLinseedOilPaintBearing2";
	rename -uid "756D58CE-184C-737B-9A6A-21AB05DC167F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterLinseedOilPaintBearing3";
	rename -uid "B346A72F-9341-187A-A773-ACADA131839D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterLinseedOilPaintProfile";
	rename -uid "F5AE1370-C649-48FA-EAE3-CAA3F3F4E5A3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterLinseedOilPaintProfile0";
	rename -uid "BB8746D0-2743-9495-DEFA-1FA09B13134E";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterLinseedOilPaintProfile1";
	rename -uid "38B2E871-3141-B3D0-6EE7-439D09C0B884";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterLinseedOilPaintProfile2";
	rename -uid "A169FC90-0A4F-38A5-84E6-21BAC503590F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterLinseedOilPaintBodyColour";
	rename -uid "4F11DF2B-4948-0CBA-D059-F99BE6CBB99C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterLinseedOilPaintBodyColour0";
	rename -uid "B307228E-CE40-3443-6DB6-52AE98A89A54";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterLinseedOilPaintBodyColour1";
	rename -uid "C268B130-1E45-9ADD-5D9C-708110D128BA";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterLinseedOilPaintBodyColour2";
	rename -uid "234A062A-764A-7BB4-F7DB-3C9FE646B89D";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterLinseedOilPaintBodyColour3";
	rename -uid "370DDC17-9747-B42D-4344-349478C4543B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterLinseedOilPaintPigment";
	rename -uid "4C1C5754-B14E-AC45-6DD7-64A696BA45B1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0085681258 0.039546236 0.033104766 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.031896032 0.097587347 0.070360094 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.097587347 0.16513219 0.10224173 ;
createNode ramp -n "TradePainterLinseedOilPaintScatter";
	rename -uid "16747FFE-4048-C934-3D14-628F5F8A0BE4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.47435999 0.47435999 0.47435999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.26943001 0.26943001 0.26943001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.213 0.213 0.213 ;
createNode aiStandardSurface -n "TradePainterLinseedOilPaint";
	rename -uid "00232701-B64E-1FF7-927F-47BE9EF04856";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.45 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4889999628067017;
	setAttr ".specular_anisotropy" 0.33000001311302185;
	setAttr ".transmission_depth" 1.45;
	setAttr ".coat" 0.31999999284744263;
	setAttr ".coat_roughness" 0.17790000140666962;
	setAttr ".maker" -type "string" "{\"coat\": 0.32, \"composition\": \"Chrome green in a drying oil film over wood\", \"family\": \"Painters and polishers\", \"finish\": \"Brushed out along the board\", \"heightCm\": 24.0, \"key\": \"PainterLinseedOilPaint\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Linseed oil paint\", \"palette\": [\"173833\", \"32584b\", \"58715a\"], \"reliefCm\": 0.016, \"roughMax\": 0.51, \"roughMin\": 0.213, \"source\": \"Linseed oil paint\", \"specularAnisotropy\": 0.33, \"specularIOR\": 1.489, \"structure\": \"Broad overlapping lays with thin raised edges\", \"subsurface\": 0.0, \"thicknessCm\": 1.45, \"tools\": [\"lap3~.029\", \"roll11~.013\", \"cord33x3\", \"file177~.008\", \"blow262x128\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradePainterLinseedOilPaintStrike";
	rename -uid "B45B8548-0848-A266-04EE-69BD60C8DB12";
	setAttr ".bd" 0.016000000759959221;
createNode shadingEngine -n "TradePainterLinseedOilPaintSG";
	rename -uid "DC9BA701-6B4B-5908-470A-13AB3C358D20";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "A8F49DE6-5643-1BFC-2438-95AAB2083820";
createNode polyCube -n "polyCube1";
	rename -uid "EFC362E9-D145-D92A-C9D0-31A75DB41D2D";
	setAttr ".w" 13;
	setAttr ".h" 1.45;
	setAttr ".d" 24;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterLinseedOilPaintReading";
	rename -uid "6C5C1E2A-254D-EE86-B4A1-559FD149035F";
	setAttr ".i1" -type "float3" 0.46719328 0.39675218 1 ;
createNode fractal -n "TradePainterDistemperBody";
	rename -uid "44DF2F56-284E-CA7F-5B21-1CB82D9948F5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterDistemperBodyChart";
	rename -uid "7FA60ADF-F541-0FD9-85D9-BDAEA6333AA5";
	setAttr ".re" -type "float2" 3 5 ;
createNode ramp -n "TradePainterDistemperBodyGauge";
	rename -uid "BC7EADE7-B740-1BB0-ED5E-3BA8F159400D";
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
createNode fractal -n "TradePainterDistemperProcess";
	rename -uid "36B0D17E-154A-C90C-A178-8ABB67FDDB8E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterDistemperProcessChart";
	rename -uid "0850B92F-5242-7AD5-FA33-618039B31115";
	setAttr ".re" -type "float2" 10 4 ;
createNode ramp -n "TradePainterDistemperProcessGauge";
	rename -uid "164B3CFF-5E42-E0A2-8E50-84B00C725A92";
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
createNode fractal -n "TradePainterDistemperInclusion";
	rename -uid "72A70395-B64F-1B34-2592-F885CC468750";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterDistemperInclusionChart";
	rename -uid "E1AB0C3E-CC46-73EA-6EE7-7396B56FA7F7";
	setAttr ".re" -type "float2" 28 31 ;
createNode ramp -n "TradePainterDistemperInclusionGauge";
	rename -uid "94AD1157-FB43-8866-A748-D6801180D6FA";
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
createNode fractal -n "TradePainterDistemperGrain";
	rename -uid "514B8DD7-1B4A-B54B-E1F3-819055296C94";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterDistemperGrainChart";
	rename -uid "D9046EDB-644F-1FF2-908E-358B5F9BCD44";
	setAttr ".re" -type "float2" 117 104 ;
createNode ramp -n "TradePainterDistemperGrainGauge";
	rename -uid "E202C9BA-2D46-864A-9D49-F9A360C1B3B7";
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
createNode fractal -n "TradePainterDistemperEdge";
	rename -uid "51F41527-7043-F3E1-3803-F585594897C4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterDistemperEdgeChart";
	rename -uid "6588A92B-E443-3C2D-2577-50A1BECB9B34";
	setAttr ".re" -type "float2" 438 438 ;
createNode ramp -n "TradePainterDistemperEdgeGauge";
	rename -uid "193A261A-A24B-A51E-34EC-D889802F1293";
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
createNode blendColors -n "TradePainterDistemperGrains";
	rename -uid "535E3E24-E946-52CE-8779-1E973C5DB55E";
createNode plusMinusAverage -n "TradePainterDistemperCompaction";
	rename -uid "055ED2A6-A54F-885B-1E7F-F88A2D056892";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterDistemperCompaction0";
	rename -uid "BFF8E03A-5B42-0B07-89B4-F2808CAF54D9";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterDistemperCompaction1";
	rename -uid "C03C191A-FB49-260B-3C87-648BA17F4DDA";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterDistemperCompaction2";
	rename -uid "E6FCF59B-894E-5977-3286-AAA27994B8FB";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradePainterDistemperBinder";
	rename -uid "22969846-3043-1248-0A70-809AD3CF7EF3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterDistemperBinder0";
	rename -uid "766F4F5F-7D4F-9E43-295E-299BAB75C4F7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterDistemperBinder1";
	rename -uid "6636B8B8-4F40-06BF-3EAE-5198F52E15B5";
	setAttr ".i2" 0.38;
createNode multDL -n "TradePainterDistemperBinder2";
	rename -uid "4F1DF48F-1843-0769-2D86-868530322D12";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradePainterDistemperContact";
	rename -uid "87A0033C-4541-A3EB-8040-E0AAD2D75546";
createNode plusMinusAverage -n "TradePainterDistemperBearing";
	rename -uid "7C9406D5-A84D-C913-C816-80982CAFA88E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterDistemperBearing0";
	rename -uid "A672CA0F-0344-7E47-F707-A492AA355886";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterDistemperBearing1";
	rename -uid "2C0F8C6B-4B40-42FE-C56E-25A6C4DBBAA3";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterDistemperBearing2";
	rename -uid "597004FA-9545-B55D-9B67-96AF30FF9184";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterDistemperBearing3";
	rename -uid "4E2EEFF4-AB4C-CEF1-F9E0-B58FAD4C777D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterDistemperProfile";
	rename -uid "DEB7772F-B14B-B483-D312-2C9FCE841BC2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterDistemperProfile0";
	rename -uid "B985B9ED-BA4C-56C1-62CD-F59EF6073E90";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterDistemperProfile1";
	rename -uid "132ED007-5E4F-8F5F-03AA-02AF9A47D6C4";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterDistemperProfile2";
	rename -uid "3A7548A6-2044-44B6-3B33-B9A86E23A288";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterDistemperBodyColour";
	rename -uid "6F46819F-2541-8CF1-0C05-F997DB7FB129";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterDistemperBodyColour0";
	rename -uid "D3CBE6EF-8941-0E84-45CD-00A06A7A8409";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterDistemperBodyColour1";
	rename -uid "3089977A-DA4D-DDA7-38D1-7FAE16781546";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterDistemperBodyColour2";
	rename -uid "7552650F-104D-0659-67BE-3EB164AFD664";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterDistemperBodyColour3";
	rename -uid "477EB843-B34A-6AB3-94EE-E19A5ECD5609";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterDistemperPigment";
	rename -uid "2B93DB47-EC4E-8F9A-5624-CDB02F1AFCF0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.31854677 0.29177064 0.23455058 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.52099556 0.45078579 0.33716363 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74540418 0.65140563 0.47353148 ;
createNode ramp -n "TradePainterDistemperScatter";
	rename -uid "AB893BE7-6A45-83C3-7945-4A9BFBD93ED9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.95700002 0.95700002 0.95700002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.92471999 0.92471999 0.92471999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.73910999 0.73910999 0.73910999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.68800002 0.68800002 0.68800002 ;
createNode aiStandardSurface -n "TradePainterDistemper";
	rename -uid "C65D945C-B844-50C0-88B4-4C941DEEDE48";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 28 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 31 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.3 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5060000419616699;
	setAttr ".specular_anisotropy" 0.090000003576278687;
	setAttr ".transmission_depth" 1.3;
	setAttr ".coat_roughness" 0.47797998785972595;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Whiting in glue size over lime plaster\", \"family\": \"Painters and polishers\", \"finish\": \"Chalky brush finish\", \"heightCm\": 31.0, \"key\": \"PainterDistemper\", \"metalness\": 0.0, \"method\": \"powder\", \"name\": \"Distemper\", \"palette\": [\"999385\", \"bfb39d\", \"e0d3b7\"], \"reliefCm\": 0.035, \"roughMax\": 0.957, \"roughMin\": 0.688, \"source\": \"Distemper\", \"specularAnisotropy\": 0.09, \"specularIOR\": 1.506, \"structure\": \"Soft lap patches on a thirsty wall\", \"subsurface\": 0.0, \"thicknessCm\": 1.3, \"tools\": [\"swell3x5\", \"cord10x4\", \"frost28x31\", \"rind117x104\", \"dust438\"], \"transmission\": 0.0, \"widthCm\": 28.0}";
createNode bump2d -n "TradePainterDistemperStrike";
	rename -uid "17057722-8241-88C9-436B-C388DA13E07E";
	setAttr ".bd" 0.035000000149011612;
createNode shadingEngine -n "TradePainterDistemperSG";
	rename -uid "7569DEBD-8F42-6A4C-CCFE-608B67213086";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "D21C5B16-A14C-8A8F-E915-76AD84C623A5";
createNode polyCube -n "polyCube2";
	rename -uid "2357693F-3547-5241-C9DD-F68E96BA2F5D";
	setAttr ".w" 28;
	setAttr ".h" 1.3;
	setAttr ".d" 31;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterDistemperReading";
	rename -uid "1E06197A-A04D-5701-5445-EDA97CC99068";
	setAttr ".i1" -type "float3" 0.52132261 0.84344333 1 ;
createNode fractal -n "TradePainterCaseinPaintBody";
	rename -uid "CA4D0811-964C-976D-8B80-8FB345B6B3A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCaseinPaintBodyChart";
	rename -uid "2A0CFDDA-034D-55E4-DD57-7D9BEECB8609";
	setAttr ".re" -type "float2" 4 6 ;
createNode ramp -n "TradePainterCaseinPaintBodyGauge";
	rename -uid "21449F38-2341-6A40-1154-3EB2C6141E93";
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
createNode ramp -n "TradePainterCaseinPaintProcess";
	rename -uid "4EA38FA7-3640-5E8D-E023-2C8F25F8BF26";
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
createNode place2dTexture -n "TradePainterCaseinPaintProcessLayout";
	rename -uid "A5ABD692-394E-D7BD-B060-D29590FB9EFE";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".r" -29.000000000000004;
	setAttr ".n" -type "float2" 0.030999999 0.02263 ;
createNode fractal -n "TradePainterCaseinPaintInclusion";
	rename -uid "99C0BDB8-A044-E385-266B-13BD4AB4DC7D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCaseinPaintInclusionChart";
	rename -uid "9E53C2E9-934A-C547-3E2A-2A9FFFFB3FE7";
	setAttr ".re" -type "float2" 21 8 ;
	setAttr ".r" 36;
createNode ramp -n "TradePainterCaseinPaintInclusionGauge";
	rename -uid "AA3B2B69-9A4A-4218-3EB8-A0877655A28E";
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
createNode fractal -n "TradePainterCaseinPaintGrain";
	rename -uid "0866CAC9-324F-250A-A328-0DA2961CC198";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCaseinPaintGrainChart";
	rename -uid "80D1308C-1D49-FFCB-E578-92B38AB01BC6";
	setAttr ".re" -type "float2" 118 85 ;
createNode ramp -n "TradePainterCaseinPaintGrainGauge";
	rename -uid "8FAAE23A-D742-6BBA-FE6A-FD8F4CD681CB";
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
createNode fractal -n "TradePainterCaseinPaintEdge";
	rename -uid "5DB73ABB-BC4B-B669-6FA1-94971388EE0C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCaseinPaintEdgeChart";
	rename -uid "1527886A-0241-80D0-4687-60BE96AC3AC9";
	setAttr ".re" -type "float2" 261 261 ;
createNode ramp -n "TradePainterCaseinPaintEdgeGauge";
	rename -uid "E8901156-DD48-92AC-70B7-C7B32F7BCE61";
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
createNode blendColors -n "TradePainterCaseinPaintCarry";
	rename -uid "52E971D8-AD4D-4964-8968-619A4B1B2703";
createNode plusMinusAverage -n "TradePainterCaseinPaintBristles";
	rename -uid "24183231-4148-2EA8-CB2E-F79C94F30461";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterCaseinPaintBristles0";
	rename -uid "22551E43-2440-8691-9E67-158F051A7FA2";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterCaseinPaintBristles1";
	rename -uid "9A7668C1-9C46-7289-F4B3-9783508F00A3";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterCaseinPaintBristles2";
	rename -uid "B5512657-1F40-D99C-ACEF-3EA157FE89C3";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterCaseinPaintGlaze";
	rename -uid "1A580A0F-5645-DFF9-BAFC-A49EEDCE7B2D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterCaseinPaintGlaze0";
	rename -uid "721F008D-1F49-F64E-B0CD-B2A01264BEEB";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterCaseinPaintGlaze1";
	rename -uid "6A67B27D-6047-B0B7-8866-BE959BBE01B6";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterCaseinPaintContact";
	rename -uid "592F455D-3547-EF26-FBE0-E6AB6B691A84";
createNode plusMinusAverage -n "TradePainterCaseinPaintBearing";
	rename -uid "2A1D789C-4743-5D06-AE2E-909AAC260E02";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterCaseinPaintBearing0";
	rename -uid "25EF3F56-CE46-7668-C51F-60AC47DB13AE";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterCaseinPaintBearing1";
	rename -uid "3CC9F65A-C347-2937-9505-BC83ACF77FFB";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterCaseinPaintBearing2";
	rename -uid "2FC17DDA-944A-A504-F6BE-A79FFBDB5E50";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterCaseinPaintBearing3";
	rename -uid "3183C0AC-324E-FAE2-3235-C79265A1D057";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterCaseinPaintProfile";
	rename -uid "833C3FE9-B44A-AADF-E798-44B0EB33440D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterCaseinPaintProfile0";
	rename -uid "C238CF7C-5D4B-8C06-A0A5-B6AF57129B5A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterCaseinPaintProfile1";
	rename -uid "E83F4C29-D642-DB25-7E5E-E3A2977779BC";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterCaseinPaintProfile2";
	rename -uid "F231F0EA-6845-0E1F-1C0F-B7ABACFF9609";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterCaseinPaintBodyColour";
	rename -uid "D493CB2C-7846-607E-8FD9-FB96D542E780";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterCaseinPaintBodyColour0";
	rename -uid "5113B358-7544-6392-EE81-54ACCE67CA4D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterCaseinPaintBodyColour1";
	rename -uid "3A61987F-C744-F55A-40C9-31913F0B7B96";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterCaseinPaintBodyColour2";
	rename -uid "B138F367-1142-3D6E-B80D-F9A11EA9C847";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterCaseinPaintBodyColour3";
	rename -uid "D9C8F70C-D943-514D-7457-949BD2F63ECA";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterCaseinPaintPigment";
	rename -uid "7B344944-AA48-2173-5CF5-5080027AE483";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.056128491 0.097587347 0.12477182 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.15292615 0.24228112 0.27889428 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.35640013 0.42869049 0.39157248 ;
createNode ramp -n "TradePainterCaseinPaintScatter";
	rename -uid "26476955-3844-7879-CC4C-B089632E40DF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.80800003 0.80800003 0.80800003 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.76947999 0.76947999 0.76947999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.54799002 0.54799002 0.54799002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
createNode aiStandardSurface -n "TradePainterCaseinPaint";
	rename -uid "E72B866C-4145-28D9-0693-70950B97096B";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1 -min 1e-06 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5049999952316284;
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".transmission_depth" 1;
	setAttr ".coat" 0.035000000149011612;
	setAttr ".coat_roughness" 0.35662001371383667;
	setAttr ".maker" -type "string" "{\"coat\": 0.035, \"composition\": \"Milk protein mineral coat\", \"family\": \"Painters and polishers\", \"finish\": \"Hard matt surface\", \"heightCm\": 24.0, \"key\": \"PainterCaseinPaint\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Casein paint\", \"palette\": [\"435863\", \"6d8790\", \"a1afa8\"], \"reliefCm\": 0.021, \"roughMax\": 0.808, \"roughMin\": 0.487, \"source\": \"Casein paint\", \"specularAnisotropy\": 0.14, \"specularIOR\": 1.505, \"structure\": \"Short crossed brushwork on a fine ground\", \"subsurface\": 0.0, \"thicknessCm\": 1.0, \"tools\": [\"swell4x6\", \"comb13@-29~.031\", \"rind21x8@36\", \"pore118x85\", \"dust261\"], \"transmission\": 0.0, \"widthCm\": 18.0}";
createNode bump2d -n "TradePainterCaseinPaintStrike";
	rename -uid "E5329A75-BA42-7506-9CC8-C48C10A36A6F";
	setAttr ".bd" 0.020999999716877937;
createNode shadingEngine -n "TradePainterCaseinPaintSG";
	rename -uid "7678E99B-5447-CDF4-314B-B39187351C5A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "8F1FC635-4247-69B4-12EA-0D9C0B6935CC";
createNode polyCube -n "polyCube3";
	rename -uid "7662E8BA-7147-01DC-305A-F1BDA6EC08E7";
	setAttr ".w" 18;
	setAttr ".d" 24;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterCaseinPaintReading";
	rename -uid "BAE6129A-434E-1357-1679-2FAD997558B4";
	setAttr ".i1" -type "float3" 0.63474572 0.59065139 1 ;
createNode fractal -n "TradePainterShellacBody";
	rename -uid "C71A541F-AB49-049D-DED7-4FA33AE2213F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterShellacBodyChart";
	rename -uid "408075A7-B441-9BE2-C184-DAA38B83B084";
	setAttr ".re" -type "float2" 13 2 ;
createNode ramp -n "TradePainterShellacBodyGauge";
	rename -uid "1EBD448E-9D42-3861-4160-588C2E0DA03F";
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
createNode ramp -n "TradePainterShellacProcess";
	rename -uid "B3EBE0F4-8D46-1370-D640-F7BCDAA33A65";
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
createNode place2dTexture -n "TradePainterShellacProcessLayout";
	rename -uid "BEB69C05-D04C-C9CD-CCED-29B8F8670B5E";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 8;
	setAttr ".n" -type "float2" 0.024 0.017519999 ;
createNode fractal -n "TradePainterShellacInclusion";
	rename -uid "296F389A-474D-6C0F-D1B7-CA882F7D7D60";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterShellacInclusionChart";
	rename -uid "F6B0493B-6349-5D05-5A67-1ABD60278C07";
	setAttr ".re" -type "float2" 35 6 ;
createNode ramp -n "TradePainterShellacInclusionGauge";
	rename -uid "CFE5B506-B747-88A0-5DC8-2688DFA94838";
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
createNode ramp -n "TradePainterShellacGrain";
	rename -uid "C53FF809-2E4B-E8F4-6411-CCB0E00A59F5";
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
createNode place2dTexture -n "TradePainterShellacGrainLayout";
	rename -uid "80924B3F-4240-5890-C474-70BB1042A1FA";
	setAttr ".re" -type "float2" 144 1 ;
	setAttr ".n" -type "float2" 0.012 0.0087599996 ;
createNode fractal -n "TradePainterShellacEdge";
	rename -uid "8E6B7FF9-DF43-34DD-B7FB-00950CD11256";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterShellacEdgeChart";
	rename -uid "D1A2E59A-8D42-E4C6-0220-5994D3CEBF80";
	setAttr ".re" -type "float2" 256 119 ;
createNode ramp -n "TradePainterShellacEdgeGauge";
	rename -uid "A2C23212-B947-24EE-8356-10BC9011C445";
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
createNode ramp -n "TradePainterShellacCover";
	rename -uid "570DA010-5E42-DB57-9D36-5A9CEC12D9AB";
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
createNode plusMinusAverage -n "TradePainterShellacRaisedCoat";
	rename -uid "1486F5AF-7343-4FF5-A677-ED89B32FA54F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterShellacRaisedCoat0";
	rename -uid "45F56BCF-9B49-12E4-4FA6-66B384F3D5E5";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterShellacRaisedCoat1";
	rename -uid "80BEF733-E14E-7F47-BF43-F3A3B3F4951C";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterShellacRaisedCoat2";
	rename -uid "3D352C83-CA40-B4AE-6148-F39D7E69CD82";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterShellacRaisedCoat3";
	rename -uid "7B0FA6CD-6546-8D29-23B3-F39AAE28534D";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterShellacGround";
	rename -uid "B7B6CDDD-754A-9B46-30B4-BFBEB3AD7751";
createNode blendColors -n "TradePainterShellacContact";
	rename -uid "6D7C9AA0-9046-A365-C5EE-97AD2B94B4C5";
createNode plusMinusAverage -n "TradePainterShellacBearing";
	rename -uid "A35218B5-B44A-4A54-35F0-26B3F56890CB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterShellacBearing0";
	rename -uid "B095EDAF-DC4F-CB7A-D871-B98EAE5AAF66";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterShellacBearing1";
	rename -uid "5710C081-3747-5A61-6A61-EDA84555B67B";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterShellacBearing2";
	rename -uid "6CF5B558-2B4B-02C7-99C1-76BFB7B8FB4F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterShellacBearing3";
	rename -uid "6EE8B3EF-4648-E70F-396C-659F07BA0154";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterShellacProfile";
	rename -uid "A7DA9FF8-B148-5C73-7B86-57B03AA3B23F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterShellacProfile0";
	rename -uid "0A25EC5D-824D-6B58-5474-1DB6C5C2F8EE";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterShellacProfile1";
	rename -uid "05D206F8-8347-8140-0FBE-539C6CF016B3";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterShellacProfile2";
	rename -uid "464635B0-444E-A019-0429-0390688BE22D";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterShellacBodyColour";
	rename -uid "0F72F544-054C-C5A0-BAE7-4988BA4D0404";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterShellacBodyColour0";
	rename -uid "F0326829-0F4B-4FBF-780F-3E86B59B4B6B";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterShellacBodyColour1";
	rename -uid "072D8496-9E45-A5A0-A97D-F99A89BC61FC";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterShellacBodyColour2";
	rename -uid "EAF060DE-B243-CF66-062B-5988DD14260B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterShellacBodyColour3";
	rename -uid "C127A4F7-7E4F-27DD-566E-6EB7311C9992";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterShellacPigment";
	rename -uid "BADC8A9F-E64E-2894-9BC1-FEB7BC1E7D86";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.086500458 0.01850022 0.0051815165 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.32314321 0.084376208 0.013702083 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.74540418 0.3712377 0.066625938 ;
createNode ramp -n "TradePainterShellacScatter";
	rename -uid "03A5F2D0-1244-1455-29BF-2EA47D799162";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.317 0.317 0.317 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.2942 0.2942 0.2942 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.1631 0.1631 0.1631 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.127 0.127 0.127 ;
createNode aiStandardSurface -n "TradePainterShellac";
	rename -uid "C406EF54-0B47-4D90-9C2F-85BC48941B27";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.89 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5230000019073486;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".transmission" 0.043999999761581421;
	setAttr ".transmission_depth" 0.89;
	setAttr ".coat" 0.63999998569488525;
	setAttr ".coat_roughness" 0.10787999629974365;
	setAttr ".maker" -type "string" "{\"coat\": 0.64, \"composition\": \"Spirit-soluble lac on fine wood\", \"family\": \"Painters and polishers\", \"finish\": \"Thin brushed amber shell\", \"heightCm\": 19.0, \"key\": \"PainterShellac\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Shellac\", \"palette\": [\"532510\", \"9a521f\", \"e0a449\"], \"reliefCm\": 0.011, \"roughMax\": 0.317, \"roughMin\": 0.127, \"source\": \"Shellac\", \"specularAnisotropy\": 0.29, \"specularIOR\": 1.523, \"structure\": \"Transparent coat gathered in open pores\", \"subsurface\": 0.0, \"thicknessCm\": 0.89, \"tools\": [\"cord13x2\", \"fly4@8~.024\", \"pore35x6\", \"slot144~.012\", \"blow256x119\"], \"transmission\": 0.044, \"widthCm\": 8.0}";
createNode bump2d -n "TradePainterShellacStrike";
	rename -uid "CB25602E-BA40-FD1A-D72D-66A39366BB57";
	setAttr ".bd" 0.010999999940395355;
createNode shadingEngine -n "TradePainterShellacSG";
	rename -uid "5B7E1E4F-104C-77E2-63FD-669D3FE2F61E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "A2B194B5-B840-B234-C78D-52A32018FEB0";
createNode polyCube -n "polyCube4";
	rename -uid "5A409B2C-0E45-DCF6-D1EC-D18977283F15";
	setAttr ".w" 8;
	setAttr ".h" 0.89;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterShellacReading";
	rename -uid "7E75AA0A-5746-2CA0-166A-549D320B328C";
	setAttr ".i1" -type "float3" 0.46480104 0.24713852 1 ;
createNode fractal -n "TradePainterFrenchPolishBody";
	rename -uid "E7407729-494F-E943-7182-FCB5F80F6E8D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterFrenchPolishBodyChart";
	rename -uid "7F417E08-7D49-AA5F-D955-3B95192B065B";
	setAttr ".re" -type "float2" 8 2 ;
createNode ramp -n "TradePainterFrenchPolishBodyGauge";
	rename -uid "54388063-C840-2ADB-661F-159B3B58C899";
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
createNode ramp -n "TradePainterFrenchPolishProcess";
	rename -uid "C39C4BBC-6245-05A0-2ABF-BD9E53441DE4";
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
createNode place2dTexture -n "TradePainterFrenchPolishProcessLayout";
	rename -uid "003C9935-0F42-E4E9-6959-81BBCDBCD067";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".n" -type "float2" 0.039000001 0.02847 ;
createNode ramp -n "TradePainterFrenchPolishInclusion";
	rename -uid "1D42AF83-924D-1C8D-81C4-0DACCB3F22F3";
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
createNode place2dTexture -n "TradePainterFrenchPolishInclusionLayout";
	rename -uid "B86A4BD6-AA46-35D7-C127-43930D5A7747";
	setAttr ".re" -type "float2" 19 1 ;
	setAttr ".r" 4;
	setAttr ".n" -type "float2" 0.029999999 0.0219 ;
createNode ramp -n "TradePainterFrenchPolishGrain";
	rename -uid "9D3B3437-B042-F89E-9466-7E8B192DECF7";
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
createNode place2dTexture -n "TradePainterFrenchPolishGrainLayout";
	rename -uid "080F370A-CB40-3233-8AD4-3096A22E4C25";
	setAttr ".re" -type "float2" 128 1 ;
	setAttr ".r" 31;
	setAttr ".n" -type "float2" 0.017000001 0.01241 ;
createNode fractal -n "TradePainterFrenchPolishEdge";
	rename -uid "B04BCB3C-B044-25B8-20D6-3A9991271C2C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterFrenchPolishEdgeChart";
	rename -uid "8BABE74B-3E45-9B12-E8FC-61AEBFB03E04";
	setAttr ".re" -type "float2" 307 70 ;
createNode ramp -n "TradePainterFrenchPolishEdgeGauge";
	rename -uid "3E0A6503-9641-69C9-FD76-9585392F8D1B";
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
createNode blendColors -n "TradePainterFrenchPolishCords";
	rename -uid "5A54C120-E04D-4630-0713-E5B75A41CFB5";
createNode plusMinusAverage -n "TradePainterFrenchPolishSweep";
	rename -uid "37C2A858-D649-23C1-4DCF-1A9D43C6DBD3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterFrenchPolishSweep0";
	rename -uid "40FD9C67-F845-ECD8-1F89-78BAA9172FE8";
	setAttr ".i2" 0.46;
createNode multDL -n "TradePainterFrenchPolishSweep1";
	rename -uid "0D192721-6D49-21C5-B60A-9692703169A3";
	setAttr ".i2" 0.39;
createNode multDL -n "TradePainterFrenchPolishSweep2";
	rename -uid "F7032209-7249-BE2A-537B-EAA22CB0828D";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "TradePainterFrenchPolishGather";
	rename -uid "5E6252C8-554A-6ED0-2701-8FAE40F716B8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterFrenchPolishGather0";
	rename -uid "12007D93-4E4D-E4BA-4345-DB9574115072";
	setAttr ".i2" 0.52;
createNode multDL -n "TradePainterFrenchPolishGather1";
	rename -uid "0D6BC256-C140-4400-88AF-92B10C99A854";
	setAttr ".i2" 0.27;
createNode multDL -n "TradePainterFrenchPolishGather2";
	rename -uid "771FF2BC-6A46-A23B-8133-1BAA00150B1D";
	setAttr ".i2" 0.21;
createNode blendColors -n "TradePainterFrenchPolishContact";
	rename -uid "4F46653C-EE42-57D8-13B9-C9A2A1E05A96";
createNode plusMinusAverage -n "TradePainterFrenchPolishBearing";
	rename -uid "6387C57A-4445-25A2-31DE-64BBBF1FD7C6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterFrenchPolishBearing0";
	rename -uid "4EB8251C-D547-DD24-3B62-A68A19BD3F5D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterFrenchPolishBearing1";
	rename -uid "D7C70820-1243-2A44-5391-768A0D536371";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterFrenchPolishBearing2";
	rename -uid "44E3AC53-3741-BF37-DCDA-EA9D77301AE5";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterFrenchPolishBearing3";
	rename -uid "0333AE0A-8049-2414-3E2C-9EBCA0E66025";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterFrenchPolishProfile";
	rename -uid "63684328-8841-906C-A6ED-03ABDF93E4BB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterFrenchPolishProfile0";
	rename -uid "D165DD2C-3346-235F-0FCE-DBAED7EAA4A3";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterFrenchPolishProfile1";
	rename -uid "490EF709-6E40-BC53-C472-37AE1AD8156D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterFrenchPolishProfile2";
	rename -uid "1754755A-C74F-B67D-DEC8-DB8BAB26B3D0";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterFrenchPolishBodyColour";
	rename -uid "A4E6D0E9-A347-59D9-0BD5-5298CE3E2E7B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterFrenchPolishBodyColour0";
	rename -uid "F4B6233C-6247-3DB6-AFB8-DDA58E8070F3";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterFrenchPolishBodyColour1";
	rename -uid "CF625457-5645-81A0-1054-CD999571B6D8";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterFrenchPolishBodyColour2";
	rename -uid "8573AF22-8642-1B20-87B6-A199BF941864";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterFrenchPolishBodyColour3";
	rename -uid "E5F8BABD-A94C-FBDC-8B40-15AF36EBB71E";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterFrenchPolishPigment";
	rename -uid "0ADF8FE8-6849-4E37-0B6B-8ABF211B454A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.025186859 0.0065120906 0.006048833 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.12477182 0.030713445 0.012983033 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.38642943 0.11697067 0.031896032 ;
createNode ramp -n "TradePainterFrenchPolishScatter";
	rename -uid "AFDE4A93-C942-A1EA-308A-AA84066D58EF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.19307999 0.19307999 0.19307999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.095789999 0.095789999 0.095789999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.068999998 0.068999998 0.068999998 ;
createNode aiStandardSurface -n "TradePainterFrenchPolish";
	rename -uid "CB3E320E-DD4F-1A2B-B4A8-8BA67F4A17BC";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.1 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.31000000238418579;
	setAttr ".transmission_depth" 2.1;
	setAttr ".coat" 0.84500002861022949;
	setAttr ".coat_roughness" 0.063900001347064972;
	setAttr ".maker" -type "string" "{\"coat\": 0.845, \"composition\": \"Padded shellac finish on rosewood\", \"family\": \"Painters and polishers\", \"finish\": \"Continuous deep gloss\", \"heightCm\": 22.0, \"key\": \"PainterFrenchPolish\", \"metalness\": 0.0, \"method\": \"spin\", \"name\": \"French polish\", \"palette\": [\"2c1312\", \"63311e\", \"a76032\"], \"reliefCm\": 0.0048, \"roughMax\": 0.21, \"roughMin\": 0.069, \"source\": \"French polish\", \"specularAnisotropy\": 0.31, \"specularIOR\": 1.518, \"structure\": \"Repeated pad sweeps over filled long grain\", \"subsurface\": 0.0, \"thicknessCm\": 2.1, \"tools\": [\"cord8x2\", \"ring3x5~.039\", \"fold19@4~.03\", \"curl128@31~.017\", \"pore307x70\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradePainterFrenchPolishStrike";
	rename -uid "B226505E-6C42-DCE8-C627-28874D8534AB";
	setAttr ".bd" 0.0048000002279877663;
createNode shadingEngine -n "TradePainterFrenchPolishSG";
	rename -uid "156B6E9D-5E45-8F11-3AE4-A3BBD33653A8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "A69400AD-9B48-EBE9-BD41-F98D077EB79A";
createNode polyCube -n "polyCube5";
	rename -uid "8BDE7468-AC42-D324-176B-54A785481FD0";
	setAttr ".w" 14;
	setAttr ".h" 2.1;
	setAttr ".d" 22;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterFrenchPolishReading";
	rename -uid "A5A449E6-FC4D-4B69-70D0-4EB3DBDA516B";
	setAttr ".i1" -type "float3" 0.62699288 0.1117793 1 ;
createNode ramp -n "TradePainterCopalVarnishBody";
	rename -uid "55793D56-3741-68D6-0E0C-64BF6546DCC8";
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
createNode place2dTexture -n "TradePainterCopalVarnishBodyLayout";
	rename -uid "82BF1811-3844-E75F-E73F-0B8BC6AC5C2F";
	setAttr ".re" -type "float2" 7 1 ;
	setAttr ".n" -type "float2" 0.090999998 0.066430002 ;
createNode fractal -n "TradePainterCopalVarnishProcess";
	rename -uid "88C10F35-1249-45E1-0190-B98B09E1F7EB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCopalVarnishProcessChart";
	rename -uid "5E8DBB88-624E-9C35-E80C-7881C1C55D0D";
	setAttr ".re" -type "float2" 3 6 ;
createNode ramp -n "TradePainterCopalVarnishProcessGauge";
	rename -uid "2CC6F2D6-F742-FEB7-1388-599B7117B5DC";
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
createNode fractal -n "TradePainterCopalVarnishInclusion";
	rename -uid "B5BEA1FF-1C44-8F52-1EC5-6AABC7D75A5D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterCopalVarnishInclusionChart";
	rename -uid "50943C42-4D4B-9856-0C37-BDAEC94345FA";
	setAttr ".re" -type "float2" 17 28 ;
createNode ramp -n "TradePainterCopalVarnishInclusionGauge";
	rename -uid "DA4AF1FA-1B4A-6B9C-C5FD-F59DEF24C01F";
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
createNode ramp -n "TradePainterCopalVarnishGrain";
	rename -uid "18E18293-224D-71C0-18A9-129EAB5FAFFF";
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
createNode place2dTexture -n "TradePainterCopalVarnishGrainLayout";
	rename -uid "E3CD7013-CB41-1D75-26CA-43ABFEEC962C";
	setAttr ".re" -type "float2" 131 1 ;
	setAttr ".n" -type "float2" 0.013 0.0094900001 ;
createNode fractal -n "TradePainterCopalVarnishEdge";
	rename -uid "94742818-F540-9FF7-3F01-AA8FBE4AC39C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterCopalVarnishEdgeChart";
	rename -uid "3A258736-E04D-E8A0-E132-BF9729713062";
	setAttr ".re" -type "float2" 225 77 ;
createNode ramp -n "TradePainterCopalVarnishEdgeGauge";
	rename -uid "C851714F-FC44-E9BA-038F-DD92C5CCC1C9";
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
createNode ramp -n "TradePainterCopalVarnishCover";
	rename -uid "96B86EF0-DD47-5AFF-C61C-4A90338B0686";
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
createNode plusMinusAverage -n "TradePainterCopalVarnishRaisedCoat";
	rename -uid "B6E817AE-AA4B-AACE-190C-A7BA52E9614C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterCopalVarnishRaisedCoat0";
	rename -uid "C4B0E512-224B-13BA-9AD0-28BDBD823673";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterCopalVarnishRaisedCoat1";
	rename -uid "7247A295-FE48-F548-6F75-A2A045216AD2";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterCopalVarnishRaisedCoat2";
	rename -uid "D10A62DD-C442-D314-AEC7-FE89980082E7";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterCopalVarnishRaisedCoat3";
	rename -uid "BE94DB25-B541-71AA-DC16-72A9C7D17C4B";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterCopalVarnishGround";
	rename -uid "7BCDEC91-624D-5A7D-6BC9-198BF88052B4";
createNode blendColors -n "TradePainterCopalVarnishContact";
	rename -uid "6C1EFC89-B349-1B02-44F1-F886AF0CB53A";
createNode plusMinusAverage -n "TradePainterCopalVarnishBearing";
	rename -uid "E7824DFE-5446-A7EB-9078-FC9695E09919";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterCopalVarnishBearing0";
	rename -uid "F5C9ED59-F846-22BE-B4C4-E4B5ED08D1E6";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterCopalVarnishBearing1";
	rename -uid "D21564C3-1842-6B03-727C-4C8BA04E1D91";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterCopalVarnishBearing2";
	rename -uid "DCA25681-1340-9B19-8078-638DEFBDDD0D";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterCopalVarnishBearing3";
	rename -uid "2851B946-5440-BE37-AAE4-099D2BEB1E82";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterCopalVarnishProfile";
	rename -uid "BE177F84-DC4C-FE45-DF37-3F9C1813FA9C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterCopalVarnishProfile0";
	rename -uid "B6E306BB-5F48-747B-411F-48BEC49FAC62";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterCopalVarnishProfile1";
	rename -uid "63B4AADD-3B43-4265-8730-5FA8F7C963C7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterCopalVarnishProfile2";
	rename -uid "41E334C2-A14C-F0A3-EA9B-1DA72C1CDDAE";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterCopalVarnishBodyColour";
	rename -uid "498F26DA-044D-C9C7-F663-54950732FDEA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterCopalVarnishBodyColour0";
	rename -uid "80FC790F-A346-378A-153B-C494CEE1643D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterCopalVarnishBodyColour1";
	rename -uid "B0E67D43-874C-A017-AFC9-3298FF4AE3A2";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterCopalVarnishBodyColour2";
	rename -uid "02298ABD-AA48-4862-8BB2-BC8898602593";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterCopalVarnishBodyColour3";
	rename -uid "534966A2-F147-685D-A101-A180D68D22D4";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterCopalVarnishPigment";
	rename -uid "159B4CD7-5040-A3D3-D08F-33BE204A8501";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.086500458 0.031896032 0.010329823 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.29177064 0.12213878 0.039546236 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.52711511 0.26225066 0.063010015 ;
createNode ramp -n "TradePainterCopalVarnishScatter";
	rename -uid "21C14BE7-634B-8DAD-9EE8-E9A45BC42CEA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.32699999 0.32699999 0.32699999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.30419999 0.30419999 0.30419999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17309999 0.17309999 0.17309999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.13699999 0.13699999 0.13699999 ;
createNode aiStandardSurface -n "TradePainterCopalVarnish";
	rename -uid "9A7DFAD5-E744-A5AD-4CE0-9CB3A730FE59";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 23 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.2 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5260000228881836;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".transmission_depth" 2.2;
	setAttr ".coat" 0.79000002145767212;
	setAttr ".coat_roughness" 0.11428000032901764;
	setAttr ".maker" -type "string" "{\"coat\": 0.79, \"composition\": \"Hard oil resin varnish on oak\", \"family\": \"Painters and polishers\", \"finish\": \"Clear high lustre\", \"heightCm\": 23.0, \"key\": \"PainterCopalVarnish\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Copal varnish\", \"palette\": [\"53321a\", \"936238\", \"c08c47\"], \"reliefCm\": 0.018, \"roughMax\": 0.327, \"roughMin\": 0.137, \"source\": \"Copal varnish\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.526, \"structure\": \"Heavy levelling film over broad timber pores\", \"subsurface\": 0.0, \"thicknessCm\": 2.2, \"tools\": [\"fold7~.091\", \"swell3x6\", \"blow17x28\", \"file131~.013\", \"vein225x77\"], \"transmission\": 0.0, \"widthCm\": 17.0}";
createNode bump2d -n "TradePainterCopalVarnishStrike";
	rename -uid "0D03B220-D248-ACE5-41CA-6687F85E5DA8";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "TradePainterCopalVarnishSG";
	rename -uid "E277AD8E-C640-0135-44F8-36B9693EDEB7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "CFC1D331-434E-C2F5-7E4F-509326A2BB3F";
createNode polyCube -n "polyCube6";
	rename -uid "B9BD193C-9346-9A02-2FF5-BAB75ED2214E";
	setAttr ".w" 17;
	setAttr ".h" 2.2;
	setAttr ".d" 23;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterCopalVarnishReading";
	rename -uid "FA19081C-294A-9BFC-A3FB-158598BC61CC";
	setAttr ".i1" -type "float3" 0.62276852 0.21038118 1 ;
createNode fractal -n "TradePainterSpiritVarnishBody";
	rename -uid "5CB90946-7F42-928F-E871-C18022562776";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterSpiritVarnishBodyChart";
	rename -uid "678CD504-FC47-12F6-3B7C-0DA418FCF4C5";
	setAttr ".re" -type "float2" 10 4 ;
createNode ramp -n "TradePainterSpiritVarnishBodyGauge";
	rename -uid "361A348C-B148-02FD-1455-0D890CA34C09";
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
createNode ramp -n "TradePainterSpiritVarnishProcess";
	rename -uid "0BB417D9-A44E-C597-232A-E99892570A42";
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
createNode place2dTexture -n "TradePainterSpiritVarnishProcessLayout";
	rename -uid "166B0367-C440-1CCD-5468-03B456BF2766";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 7;
	setAttr ".n" -type "float2" 0.026000001 0.01898 ;
createNode fractal -n "TradePainterSpiritVarnishInclusion";
	rename -uid "BD5BD865-DB47-E2A1-231C-60A55863BC94";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterSpiritVarnishInclusionChart";
	rename -uid "923AE45D-454B-8E34-F2EA-15AC39964D11";
	setAttr ".re" -type "float2" 29 38 ;
createNode ramp -n "TradePainterSpiritVarnishInclusionGauge";
	rename -uid "7854BE13-FD4D-B16D-E476-69B854778736";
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
createNode ramp -n "TradePainterSpiritVarnishGrain";
	rename -uid "39729FA0-8F4B-5207-CF9C-16918CDDE327";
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
createNode place2dTexture -n "TradePainterSpiritVarnishGrainLayout";
	rename -uid "DEEE4684-8243-53C3-5641-31AA77244D65";
	setAttr ".re" -type "float2" 115 1 ;
	setAttr ".r" 7;
	setAttr ".n" -type "float2" 0.018999999 0.01387 ;
createNode fractal -n "TradePainterSpiritVarnishEdge";
	rename -uid "92CDF5E7-2040-F847-1937-0685770E7512";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterSpiritVarnishEdgeChart";
	rename -uid "6D009658-9A4A-8593-EED5-B4B1CDC0A61C";
	setAttr ".re" -type "float2" 287 287 ;
createNode ramp -n "TradePainterSpiritVarnishEdgeGauge";
	rename -uid "4961FA18-FF4A-F090-2A1E-DCB542D2BEED";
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
createNode blendColors -n "TradePainterSpiritVarnishCarry";
	rename -uid "B2BEC588-CF43-A2D6-0716-A39905C32849";
createNode plusMinusAverage -n "TradePainterSpiritVarnishBristles";
	rename -uid "A0E584E1-E24A-FF1B-2667-C3A498649586";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterSpiritVarnishBristles0";
	rename -uid "E0E0D49A-7A42-33AE-1C75-AF895D511056";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterSpiritVarnishBristles1";
	rename -uid "19F31EFC-3943-206D-6039-25AB4563BAA7";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterSpiritVarnishBristles2";
	rename -uid "7725701E-7F47-14B2-4475-F69C6B553570";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterSpiritVarnishGlaze";
	rename -uid "63AE2A5C-594F-22FF-E57B-36B3B53F357F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterSpiritVarnishGlaze0";
	rename -uid "B131C2DA-1C41-3AB0-BEA1-3A9B7F84F0A2";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterSpiritVarnishGlaze1";
	rename -uid "D46A4E57-5B48-4A75-4AAA-38B729DBCD02";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterSpiritVarnishContact";
	rename -uid "A7156369-2243-6D1E-6640-C89AA93F9EBF";
createNode plusMinusAverage -n "TradePainterSpiritVarnishBearing";
	rename -uid "54DABB0A-0445-E945-6CC5-55BADE17CCFA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterSpiritVarnishBearing0";
	rename -uid "186DF6FB-4847-51CA-7E05-01B1015697C1";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterSpiritVarnishBearing1";
	rename -uid "09FBDE6A-3B42-5CA4-E384-8E8CABE4D9F9";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterSpiritVarnishBearing2";
	rename -uid "0CB5043E-4544-2B0C-CA3C-E3B43F75F26E";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterSpiritVarnishBearing3";
	rename -uid "0D5B9587-3443-6642-48DC-5098CC0F71FF";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterSpiritVarnishProfile";
	rename -uid "D18DEE0A-E442-CEE3-0EAE-D7B640AEBE3D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterSpiritVarnishProfile0";
	rename -uid "94E29C2D-2C49-4547-AA55-AA997D070AB5";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterSpiritVarnishProfile1";
	rename -uid "78823D1D-504F-E696-343E-82B146290771";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterSpiritVarnishProfile2";
	rename -uid "5259F741-574C-1BD3-823F-5B9D8B311721";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterSpiritVarnishBodyColour";
	rename -uid "5E910C76-E945-1F03-74E3-C49667F913D8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterSpiritVarnishBodyColour0";
	rename -uid "BC90701B-C548-2892-DDBF-2BA061B774CE";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterSpiritVarnishBodyColour1";
	rename -uid "CDA249CD-1D47-4267-3981-9787B47165C3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterSpiritVarnishBodyColour2";
	rename -uid "D7B5BBC4-4644-6E14-33AC-B89042462644";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterSpiritVarnishBodyColour3";
	rename -uid "5E994DF5-BE4D-20F1-EE91-0791B353B6A7";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterSpiritVarnishPigment";
	rename -uid "8EDFDFFA-7446-DD8A-5C3B-5C9A44B3AA30";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.078187421 0.017641954 0.0080231931 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.3277781 0.064803265 0.022173885 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.65837485 0.19461784 0.054480277 ;
createNode ramp -n "TradePainterSpiritVarnishScatter";
	rename -uid "4151FD37-2D47-1302-5FC0-1EAE7BF1825C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.26424 0.26424 0.26424 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.14487 0.14487 0.14487 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.112 0.112 0.112 ;
createNode aiStandardSurface -n "TradePainterSpiritVarnish";
	rename -uid "134F1F6B-8A45-15D9-16D1-4FA3F5F92F70";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.74 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5240000486373901;
	setAttr ".specular_anisotropy" 0.23000000417232513;
	setAttr ".transmission_depth" 0.74;
	setAttr ".coat" 0.7149999737739563;
	setAttr ".coat_roughness" 0.095899999141693115;
	setAttr ".maker" -type "string" "{\"coat\": 0.715, \"composition\": \"Alcohol soluble resin film on furniture\", \"family\": \"Painters and polishers\", \"finish\": \"Fine brush gloss\", \"heightCm\": 11.0, \"key\": \"PainterSpiritVarnish\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Spirit varnish\", \"palette\": [\"4f2416\", \"9b4829\", \"d47a42\"], \"reliefCm\": 0.008, \"roughMax\": 0.285, \"roughMin\": 0.112, \"source\": \"Spirit varnish\", \"specularAnisotropy\": 0.23, \"specularIOR\": 1.524, \"structure\": \"Fast drying short overlaps\", \"subsurface\": 0.0, \"thicknessCm\": 0.74, \"tools\": [\"cord10x4\", \"lap4@7~.026\", \"blow29x38\", \"comb115@7~.019\", \"dust287\"], \"transmission\": 0.0, \"widthCm\": 8.0}";
createNode bump2d -n "TradePainterSpiritVarnishStrike";
	rename -uid "8A72954C-774A-36D5-AC76-868C7D03A4AB";
	setAttr ".bd" 0.0080000003799796104;
createNode shadingEngine -n "TradePainterSpiritVarnishSG";
	rename -uid "24203F7B-AD45-1929-BD9F-2A83DE07065E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "B5DF9FFC-8A4C-F679-F358-04B48130BFFD";
createNode polyCube -n "polyCube7";
	rename -uid "A4266BCF-3046-2D1F-9546-91A92CFD569F";
	setAttr ".w" 8;
	setAttr ".h" 0.74;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterSpiritVarnishReading";
	rename -uid "B2B89947-0A4A-A655-62FB-7AB677C58B5D";
	setAttr ".i1" -type "float3" 0.46216449 0.23131654 1 ;
createNode ramp -n "TradePainterJapannedLacquerBody";
	rename -uid "B7B1E7A3-DF4A-743F-4A29-0F9A117D3B03";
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
createNode place2dTexture -n "TradePainterJapannedLacquerBodyLayout";
	rename -uid "6BABF215-F34C-3E30-FB7E-3CADFD5F9B0A";
	setAttr ".re" -type "float2" 2 3 ;
createNode ramp -n "TradePainterJapannedLacquerProcess";
	rename -uid "D8F7EA71-104B-FF1F-7DB3-F9AD5D2A96F2";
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
createNode place2dTexture -n "TradePainterJapannedLacquerProcessLayout";
	rename -uid "CA4AF739-8744-DBA9-A978-CDA1E0608A6B";
	setAttr ".re" -type "float2" 4 6 ;
createNode fractal -n "TradePainterJapannedLacquerInclusion";
	rename -uid "96A6C53D-B04B-5902-C797-038F7A7BE432";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterJapannedLacquerInclusionChart";
	rename -uid "43627B95-664A-9538-26B7-9794B75DDBB1";
	setAttr ".re" -type "float2" 17 19 ;
createNode ramp -n "TradePainterJapannedLacquerInclusionGauge";
	rename -uid "1DF34F42-1A4B-0AE9-2AEE-F6BC6C6AF9D0";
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
createNode ramp -n "TradePainterJapannedLacquerGrain";
	rename -uid "AD1A45CE-594C-583C-4547-D881216DCED7";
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
createNode place2dTexture -n "TradePainterJapannedLacquerGrainLayout";
	rename -uid "33CE43FF-8845-869E-5F18-9089F9921300";
	setAttr ".re" -type "float2" 124 1 ;
	setAttr ".r" 32;
	setAttr ".n" -type "float2" 0.013 0.0094900001 ;
createNode fractal -n "TradePainterJapannedLacquerEdge";
	rename -uid "76C570A5-7449-01A0-AFA4-2CA2F37F9641";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterJapannedLacquerEdgeChart";
	rename -uid "21F09A92-274B-5639-8849-708C59A2EEC5";
	setAttr ".re" -type "float2" 288 288 ;
createNode ramp -n "TradePainterJapannedLacquerEdgeGauge";
	rename -uid "08EBDDC4-A947-ADC5-8D6B-41AA473FC527";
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
createNode ramp -n "TradePainterJapannedLacquerKeyway";
	rename -uid "077FE9E0-DC47-3E0E-B74C-36A197ED53F8";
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
createNode plusMinusAverage -n "TradePainterJapannedLacquerDam";
	rename -uid "6B0722AF-BF42-0660-D042-ED8814CE63B6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterJapannedLacquerDam0";
	rename -uid "8EE07FE1-8446-091A-9043-6389C1DCF181";
	setAttr ".i2" 0.43;
createNode multDL -n "TradePainterJapannedLacquerDam1";
	rename -uid "1D33B28E-1647-D538-C29D-E6956EF4364C";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterJapannedLacquerDam2";
	rename -uid "64E0750D-D64F-D75B-C547-76B9EC580D99";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterJapannedLacquerSet";
	rename -uid "E7ED0047-CC42-D747-8A78-B58F9C3AE284";
createNode blendColors -n "TradePainterJapannedLacquerContact";
	rename -uid "848D880F-F745-4BE9-2C6E-BDBB8D13A021";
createNode plusMinusAverage -n "TradePainterJapannedLacquerBearing";
	rename -uid "9769B0BE-5142-A3A8-452B-4B8F7EFCFC69";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterJapannedLacquerBearing0";
	rename -uid "07EE0312-F344-0951-3139-DA887A23F3E0";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterJapannedLacquerBearing1";
	rename -uid "6E60D723-0A4F-FCAD-4A68-4990E9393ABF";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterJapannedLacquerBearing2";
	rename -uid "3D224407-B247-6DE8-C438-1E98AB190F8A";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterJapannedLacquerBearing3";
	rename -uid "D1822765-C24F-8BFD-7BD2-A9A9C175003E";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterJapannedLacquerProfile";
	rename -uid "C6FCC3CC-3F4D-012A-B76C-6EA37CE02A82";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterJapannedLacquerProfile0";
	rename -uid "71A2FDBB-E144-FC39-0107-B6AA49CC52E0";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterJapannedLacquerProfile1";
	rename -uid "3A4FB5C5-3148-DFD7-8C95-C2BDC780EF2B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterJapannedLacquerProfile2";
	rename -uid "B90E1D73-CD40-C1AA-99BB-A89547858664";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterJapannedLacquerBodyColour";
	rename -uid "93A6089E-9440-674B-3334-DB892EECB458";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterJapannedLacquerBodyColour0";
	rename -uid "1D36B153-724A-B284-C44A-DA8AE9197983";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterJapannedLacquerBodyColour1";
	rename -uid "2C67052B-464D-F6C6-5C2C-8488599F6884";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterJapannedLacquerBodyColour2";
	rename -uid "5373BB2B-0045-6092-83A3-CD866892820B";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterJapannedLacquerBodyColour3";
	rename -uid "9C5CD200-6E47-E6C3-08D1-73B5245A8759";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterJapannedLacquerPigment";
	rename -uid "059DF339-E746-8219-C22A-E18348E867D5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0021246888 0.0021246888 0.0056053917 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.01850022 0.0097212177 0.0085681258 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.25415209 0.12743768 0.027320892 ;
createNode ramp -n "TradePainterJapannedLacquerScatter";
	rename -uid "DB54BBDD-764F-859F-AA72-F79FB2B51F62";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.26899999 0.26899999 0.26899999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.24643999 0.24643999 0.24643999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.11672 0.11672 0.11672 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.081 0.081 0.081 ;
createNode aiStandardSurface -n "TradePainterJapannedLacquer";
	rename -uid "9B0AEA27-9D4C-C48B-6088-9693017845AC";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.47 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5329999923706055;
	setAttr ".specular_anisotropy" 0.075000002980232239;
	setAttr ".metalness" 0.052000001072883606;
	setAttr ".transmission_depth" 0.47;
	setAttr ".coat" 0.80000001192092896;
	setAttr ".coat_roughness" 0.078160002827644348;
	setAttr ".maker" -type "string" "{\"coat\": 0.8, \"composition\": \"Decorated dark resin coating over papier m\\u00e2ch\\u00e9\", \"family\": \"Painters and polishers\", \"finish\": \"Stoved and hand polished\", \"heightCm\": 14.0, \"key\": \"PainterJapannedLacquer\", \"metalness\": 0.052, \"method\": \"inlay\", \"name\": \"Japanned lacquer\", \"palette\": [\"070711\", \"251917\", \"8a642e\"], \"reliefCm\": 0.053, \"roughMax\": 0.269, \"roughMin\": 0.081, \"source\": \"Japanned lacquer\", \"specularAnisotropy\": 0.075, \"specularIOR\": 1.533, \"structure\": \"Opaque base below stippled metallic ornament\", \"subsurface\": 0.0, \"thicknessCm\": 0.47, \"tools\": [\"ring2x3\", \"eye4x6\", \"fleck17x19\", \"fold124@32~.013\", \"crazing288\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradePainterJapannedLacquerStrike";
	rename -uid "C8743C5E-724F-6E56-E37E-C88F76C1785F";
	setAttr ".bd" 0.05299999937415123;
createNode shadingEngine -n "TradePainterJapannedLacquerSG";
	rename -uid "DA7DF884-1343-67A5-19D1-619530C4EE40";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "AE3F143F-4044-ACDE-3F73-8790990BF990";
createNode polyCube -n "polyCube8";
	rename -uid "39FA0DE5-6C4E-97AB-9DDF-B0BB7DD3A01C";
	setAttr ".w" 14;
	setAttr ".h" 0.47;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterJapannedLacquerReading";
	rename -uid "332F9BFA-A04C-8449-7993-55973C17F9BF";
	setAttr ".i1" -type "float3" 0.52247977 0.19157687 1 ;
createNode ramp -n "TradePainterPaintedTinBody";
	rename -uid "82DB6E33-EC41-866F-0541-51BFA957B7FD";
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
createNode place2dTexture -n "TradePainterPaintedTinBodyLayout";
	rename -uid "B842F4A3-2C41-A862-A87A-658BB68C8102";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "TradePainterPaintedTinProcess";
	rename -uid "728D0301-EA49-FF23-DA91-2BBF34643594";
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
createNode place2dTexture -n "TradePainterPaintedTinProcessLayout";
	rename -uid "4232F2C9-F445-0915-6CF4-BD8C37CBDFFC";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.018999999 0.01387 ;
createNode fractal -n "TradePainterPaintedTinInclusion";
	rename -uid "4989420F-1549-D43E-99A9-A4AAD387C91C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterPaintedTinInclusionChart";
	rename -uid "0750BE32-C146-7683-C2CA-AD9E043916C3";
	setAttr ".re" -type "float2" 22 31 ;
createNode ramp -n "TradePainterPaintedTinInclusionGauge";
	rename -uid "F5FB5421-9F41-B9F5-C6AF-E9806D2F27FC";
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
createNode ramp -n "TradePainterPaintedTinGrain";
	rename -uid "80D72DBF-EF46-36CB-BD4F-DDAB431B3D68";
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
createNode place2dTexture -n "TradePainterPaintedTinGrainLayout";
	rename -uid "45D9EDDC-5E4E-889F-97DA-A0ADEB30E266";
	setAttr ".re" -type "float2" 156 1 ;
	setAttr ".r" 89;
createNode fractal -n "TradePainterPaintedTinEdge";
	rename -uid "125A9E0E-CC43-1513-6DBC-DC84FE16703C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterPaintedTinEdgeChart";
	rename -uid "B1F8A49A-A941-8AF3-A0C2-3BA23907F6A6";
	setAttr ".re" -type "float2" 326 326 ;
createNode ramp -n "TradePainterPaintedTinEdgeGauge";
	rename -uid "D99C57E3-F54A-A5D2-8AB8-8584F7133636";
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
createNode ramp -n "TradePainterPaintedTinCover";
	rename -uid "49182420-3048-E6B8-8D12-A2AABE301CB4";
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
createNode plusMinusAverage -n "TradePainterPaintedTinRaisedCoat";
	rename -uid "361B4548-4243-475B-916E-519A8F16A5B8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterPaintedTinRaisedCoat0";
	rename -uid "9EA5CCFE-E04B-5EFD-5DA6-51BF4A02065D";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterPaintedTinRaisedCoat1";
	rename -uid "B52DF765-6247-0A74-12A3-6D97BCAF9BD6";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterPaintedTinRaisedCoat2";
	rename -uid "152C3B8F-684C-B24E-3F6C-4F81BFA1202F";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterPaintedTinRaisedCoat3";
	rename -uid "7FF5030C-6E44-CA22-D278-9E8BB7A04EA3";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterPaintedTinGround";
	rename -uid "21D76278-824B-92DA-2138-9DAE161AA1B4";
createNode blendColors -n "TradePainterPaintedTinContact";
	rename -uid "09F14CF0-A743-5A4B-E08C-5C9C6E163680";
createNode plusMinusAverage -n "TradePainterPaintedTinBearing";
	rename -uid "E97564CE-A049-76D5-2A08-C6964423B8FF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterPaintedTinBearing0";
	rename -uid "C42CD628-DB4A-FAE7-19CC-1F899B288154";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterPaintedTinBearing1";
	rename -uid "0EACC5CC-2043-6D1D-2858-9EB7292D7DD0";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterPaintedTinBearing2";
	rename -uid "1CABBDC0-2540-9E7B-8CB9-509C8E0DC40C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterPaintedTinBearing3";
	rename -uid "F273EDF2-F643-41AC-D772-A8977A93FABD";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterPaintedTinProfile";
	rename -uid "E8A1F90A-514B-9F30-122A-929732F92B8B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterPaintedTinProfile0";
	rename -uid "2674E9D5-C348-421D-3017-B9A30724914F";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterPaintedTinProfile1";
	rename -uid "6AE4C793-CB42-B28A-8084-2197D9C3E526";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterPaintedTinProfile2";
	rename -uid "A136B362-F74F-F3DB-D4A3-AFBBC38F88CE";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterPaintedTinBodyColour";
	rename -uid "5F92F65A-8B4B-F7BE-1C53-F39FDABDCC59";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterPaintedTinBodyColour0";
	rename -uid "9A52AD22-BF4E-55F6-13C0-07B52125B40F";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterPaintedTinBodyColour1";
	rename -uid "25E4845A-A04F-C2B9-CB88-67A2FA159DD5";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterPaintedTinBodyColour2";
	rename -uid "A053676B-0045-75DD-ABAE-D3B3FB627EA6";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterPaintedTinBodyColour3";
	rename -uid "ED58EA89-2C43-1BA8-23F7-B6A41E30B62C";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterPaintedTinPigment";
	rename -uid "37C52430-EA4A-2E0D-9831-B8AE02428178";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.068478167 0.0091340588 0.0069954102 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.25415209 0.025186859 0.014443844 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.55834037 0.10946171 0.030713445 ;
createNode ramp -n "TradePainterPaintedTinScatter";
	rename -uid "34D8B30A-8D4D-637A-43E6-6387C7FB2C5E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.435 0.435 0.435 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.40391999 0.40391999 0.40391999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.22521 0.22521 0.22521 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.176 0.176 0.176 ;
createNode aiStandardSurface -n "TradePainterPaintedTin";
	rename -uid "C2520DA1-8043-6EC5-EFC3-6A90F4B1CFBE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.087 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5010000467300415;
	setAttr ".specular_anisotropy" 0.25999999046325684;
	setAttr ".metalness" 0.039999999105930328;
	setAttr ".transmission_depth" 0.087;
	setAttr ".coat" 0.46000000834465027;
	setAttr ".coat_roughness" 0.14890000224113464;
	setAttr ".maker" -type "string" "{\"coat\": 0.46, \"composition\": \"Oil colour over tinned metal\", \"family\": \"Painters and polishers\", \"finish\": \"Rolled edge and stippled field\", \"heightCm\": 21.0, \"key\": \"PainterPaintedTin\", \"metalness\": 0.04, \"method\": \"layer\", \"name\": \"Painted tin\", \"palette\": [\"4a1814\", \"8a2c20\", \"c55d31\"], \"reliefCm\": 0.126, \"roughMax\": 0.435, \"roughMin\": 0.176, \"source\": \"Painted tin\", \"specularAnisotropy\": 0.26, \"specularIOR\": 1.501, \"structure\": \"A raised bead under a shallow baked film\", \"subsurface\": 0.0, \"thicknessCm\": 0.087, \"tools\": [\"rib2\", \"roll14@90~.019\", \"blow22x31\", \"file156@89\", \"pore326\"], \"transmission\": 0.0, \"widthCm\": 14.0}";
createNode bump2d -n "TradePainterPaintedTinStrike";
	rename -uid "15E00A26-9244-2399-BCD2-E08266C38D83";
	setAttr ".bd" 0.12600000202655792;
createNode shadingEngine -n "TradePainterPaintedTinSG";
	rename -uid "9C5CDFB6-AF48-A3DE-D3C7-79B9817028F4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "D4CFAFED-0747-3521-5D59-81AE36C0E913";
createNode polyCube -n "polyCube9";
	rename -uid "A7767A9D-BD4F-9BD5-EEDC-AAA64B046FCF";
	setAttr ".w" 14;
	setAttr ".h" 0.087;
	setAttr ".d" 21;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterPaintedTinReading";
	rename -uid "31BDD4F2-D540-6C48-E0B1-9A94AB732DC9";
	setAttr ".i1" -type "float3" 0.33490187 0.36669728 1 ;
createNode fractal -n "TradePainterEnamelPaintBody";
	rename -uid "3925F56A-BA45-6CF5-F4E5-65954D7345DF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEnamelPaintBodyChart";
	rename -uid "2A736892-094B-9CF1-E0E0-9C80B9699771";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "TradePainterEnamelPaintBodyGauge";
	rename -uid "94259687-1744-6358-B28B-8A9EC9D6B7DB";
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
createNode fractal -n "TradePainterEnamelPaintProcess";
	rename -uid "A675BDFF-DE44-08C8-AC6A-A9980640D368";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEnamelPaintProcessChart";
	rename -uid "72D0F4F6-694A-8385-2005-AE97B3A36C64";
	setAttr ".re" -type "float2" 16 19 ;
createNode ramp -n "TradePainterEnamelPaintProcessGauge";
	rename -uid "0518158B-8447-D4B8-122E-52B88F841A8B";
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
createNode fractal -n "TradePainterEnamelPaintInclusion";
	rename -uid "D19841E4-4C41-4025-540A-21BA79DF1BB6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEnamelPaintInclusionChart";
	rename -uid "41B81B16-E74C-4D84-918F-1A9E0BE34637";
	setAttr ".re" -type "float2" 39 37 ;
createNode ramp -n "TradePainterEnamelPaintInclusionGauge";
	rename -uid "A7076C0B-334B-F1E5-62A0-1489319BE322";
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
createNode fractal -n "TradePainterEnamelPaintGrain";
	rename -uid "DAFBC9D3-9840-CBC5-C8DB-74A42BB7D178";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEnamelPaintGrainChart";
	rename -uid "9AED9FC4-204C-B7F8-1F3D-E887372C1403";
	setAttr ".re" -type "float2" 113 132 ;
createNode ramp -n "TradePainterEnamelPaintGrainGauge";
	rename -uid "2C1EC1AB-2744-E087-687A-31A2B02DFE6E";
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
createNode fractal -n "TradePainterEnamelPaintEdge";
	rename -uid "69492D32-4E43-A54D-D74E-9C80B7A0F6C9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEnamelPaintEdgeChart";
	rename -uid "6447F4EE-C241-29EE-2D03-028BA6A5B6ED";
	setAttr ".re" -type "float2" 337 337 ;
createNode ramp -n "TradePainterEnamelPaintEdgeGauge";
	rename -uid "9E76D727-9944-7FB3-B1CD-5C9EFAD0CB95";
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
createNode ramp -n "TradePainterEnamelPaintFrit";
	rename -uid "7C2794E9-414B-7B96-46A1-37B7251480CB";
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
createNode plusMinusAverage -n "TradePainterEnamelPaintPool";
	rename -uid "FE0E0971-5449-E07E-908C-649EFE2CB2E1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterEnamelPaintPool0";
	rename -uid "56AFEE30-8C46-0477-CEA5-1E82E682F8FE";
	setAttr ".i2" 0.25;
createNode multDL -n "TradePainterEnamelPaintPool1";
	rename -uid "F3E7D4EA-284D-D86E-3D61-4992F04EDF9C";
	setAttr ".i2" 0.51;
createNode multDL -n "TradePainterEnamelPaintPool2";
	rename -uid "55D28C46-F645-B6C1-4B13-82ACE27E4EA3";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradePainterEnamelPaintVitrify";
	rename -uid "D455F150-1B4E-7450-7E44-41881EDB5009";
createNode blendColors -n "TradePainterEnamelPaintContact";
	rename -uid "E4ACDD79-7947-0D73-7573-FEB53A305203";
createNode plusMinusAverage -n "TradePainterEnamelPaintBearing";
	rename -uid "378BA85E-0040-2E1F-0398-079E8D912CAA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterEnamelPaintBearing0";
	rename -uid "E4000040-D841-59B7-5057-809C370331C7";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterEnamelPaintBearing1";
	rename -uid "E00866E9-3045-311E-D729-E9B197F6E65A";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterEnamelPaintBearing2";
	rename -uid "50A1B49D-3D47-93BB-0D3F-2B924F9FF882";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterEnamelPaintBearing3";
	rename -uid "2D86063D-7745-52C0-B020-81AC368F0285";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterEnamelPaintProfile";
	rename -uid "5E18B82D-D74A-463A-01F2-01B73762777D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterEnamelPaintProfile0";
	rename -uid "6037BC49-AA4E-9C67-B522-9F90E0524343";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterEnamelPaintProfile1";
	rename -uid "7E8D7156-214C-899F-908F-0491C3CA7162";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterEnamelPaintProfile2";
	rename -uid "EAA6DE13-EE4F-9B2C-B4CA-5D8881D62920";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterEnamelPaintBodyColour";
	rename -uid "D18DC6CF-474E-710E-7B5F-AD9B89516E3C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterEnamelPaintBodyColour0";
	rename -uid "68405FBE-5F4A-BBEE-686E-D093856CA515";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterEnamelPaintBodyColour1";
	rename -uid "66EEC919-924D-9ED4-67E8-24937115935D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterEnamelPaintBodyColour2";
	rename -uid "76913869-DB4D-4133-E283-4CBE7431BC73";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterEnamelPaintBodyColour3";
	rename -uid "5DEDF4A1-5C44-A07A-82F7-D0AE936800CB";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterEnamelPaintPigment";
	rename -uid "3C1660D8-FC43-453A-EE41-41AFF02991BE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0097212177 0.027320892 0.056128491 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.029556835 0.088655584 0.16513219 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.12477182 0.23455058 0.36130679 ;
createNode ramp -n "TradePainterEnamelPaintScatter";
	rename -uid "BC1D7B3E-8F48-7651-EA80-B6B55498A741";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.294 0.294 0.294 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.27035999 0.27035999 0.27035999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.13443001 0.13443001 0.13443001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.097000003 0.097000003 0.097000003 ;
createNode aiStandardSurface -n "TradePainterEnamelPaint";
	rename -uid "60F91E78-624C-2831-A657-319D72BB321F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.6 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.15000000596046448;
	setAttr ".transmission_depth" 1.6;
	setAttr ".coat" 0.68699997663497925;
	setAttr ".coat_roughness" 0.089659996330738068;
	setAttr ".maker" -type "string" "{\"coat\": 0.687, \"composition\": \"Gloss oil enamel over planed wood\", \"family\": \"Painters and polishers\", \"finish\": \"Hard flow gloss\", \"heightCm\": 22.0, \"key\": \"PainterEnamelPaint\", \"metalness\": 0.0, \"method\": \"fire\", \"name\": \"Enamel paint\", \"palette\": [\"192e43\", \"305471\", \"6385a2\"], \"reliefCm\": 0.0094, \"roughMax\": 0.294, \"roughMin\": 0.097, \"source\": \"Enamel paint\", \"specularAnisotropy\": 0.15, \"specularIOR\": 1.51, \"structure\": \"Levelled pigment with a slight orange peel\", \"subsurface\": 0.0, \"thicknessCm\": 1.6, \"tools\": [\"swell4x2\", \"rind16x19\", \"blow39x37\", \"frost113x132\", \"pore337\"], \"transmission\": 0.0, \"widthCm\": 21.0}";
createNode bump2d -n "TradePainterEnamelPaintStrike";
	rename -uid "08D7EF58-D14E-B2E2-F59D-378211335273";
	setAttr ".bd" 0.0093999998643994331;
createNode shadingEngine -n "TradePainterEnamelPaintSG";
	rename -uid "40FCCB88-7F43-F854-B503-EABB8241FF89";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "1BC8AC1C-D748-C971-B0CE-ED93F66D23B6";
createNode polyCube -n "polyCube10";
	rename -uid "D94BF831-5B44-B8E8-3CE2-A5AA276B77C7";
	setAttr ".w" 21;
	setAttr ".h" 1.6;
	setAttr ".d" 22;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterEnamelPaintReading";
	rename -uid "AB8BADE6-6A44-58A7-0D4B-C4AC10B5FB67";
	setAttr ".i1" -type "float3" 0.53720915 0.20013914 1 ;
createNode ramp -n "TradePainterSignwritersSizeBody";
	rename -uid "003C19DA-814D-82BF-CD1A-EC82CC7B69E0";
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
createNode place2dTexture -n "TradePainterSignwritersSizeBodyLayout";
	rename -uid "90D6D368-5C49-2B12-5F55-259CB9194E52";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".n" -type "float2" 0.027000001 0.019710001 ;
createNode ramp -n "TradePainterSignwritersSizeProcess";
	rename -uid "D2E9FD1C-9E46-176B-9DE4-E68FC4229EA5";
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
createNode place2dTexture -n "TradePainterSignwritersSizeProcessLayout";
	rename -uid "0C5AC77B-9241-5737-D077-5A9B9C4367EA";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 3.0000000000000004;
	setAttr ".n" -type "float2" 0.034000002 0.02482 ;
createNode fractal -n "TradePainterSignwritersSizeInclusion";
	rename -uid "EF2A6DB5-E146-45C9-26FC-9EA55EA27621";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterSignwritersSizeInclusionChart";
	rename -uid "B1B4E8C6-1B4E-DD69-A7C8-2FAECEF2342F";
	setAttr ".re" -type "float2" 18 3 ;
createNode ramp -n "TradePainterSignwritersSizeInclusionGauge";
	rename -uid "C90781B0-1346-B7CD-A8ED-B19ECFDBCB56";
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
createNode ramp -n "TradePainterSignwritersSizeGrain";
	rename -uid "39412B29-DF4E-9B11-C1CB-ACBD8CBD1104";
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
createNode place2dTexture -n "TradePainterSignwritersSizeGrainLayout";
	rename -uid "0FEEFA8D-FF44-AF1E-82D3-6FA05755815A";
	setAttr ".re" -type "float2" 106 1 ;
	setAttr ".n" -type "float2" 0.021 0.01533 ;
createNode fractal -n "TradePainterSignwritersSizeEdge";
	rename -uid "C9F5F9DA-334E-D76B-AE98-FAAC777CFD30";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterSignwritersSizeEdgeChart";
	rename -uid "B1848ADF-9B4E-1CDD-4FB0-1B9DA4547089";
	setAttr ".re" -type "float2" 143 258 ;
createNode ramp -n "TradePainterSignwritersSizeEdgeGauge";
	rename -uid "D11B0C5B-A04C-7079-4C0B-80884128CAB6";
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
createNode blendColors -n "TradePainterSignwritersSizeCarry";
	rename -uid "2D11A6CF-204E-3296-9D3C-C589C3BE9704";
createNode plusMinusAverage -n "TradePainterSignwritersSizeBristles";
	rename -uid "4C4E50E5-BD47-0643-AB51-828B31D3C6FD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterSignwritersSizeBristles0";
	rename -uid "94F1F6C3-7540-7F29-4675-CAAAD41F2CF4";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterSignwritersSizeBristles1";
	rename -uid "25320ACC-114B-D2B3-E0A4-2EA77F9B7AC6";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterSignwritersSizeBristles2";
	rename -uid "CBD2302F-3743-4AE3-5CE5-0FBC25E9B7D8";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterSignwritersSizeGlaze";
	rename -uid "7DC3AB2C-9748-B6ED-468C-56A1D4B4F315";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterSignwritersSizeGlaze0";
	rename -uid "724B2688-E048-5290-2AFC-488A80C6DDE4";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterSignwritersSizeGlaze1";
	rename -uid "48D1537B-5741-AAD9-7F8F-54858555D114";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterSignwritersSizeContact";
	rename -uid "2E855820-F54D-8183-18CD-379D64C64D5C";
createNode plusMinusAverage -n "TradePainterSignwritersSizeBearing";
	rename -uid "75D60849-3145-246B-7F19-9CBAF2FC17C1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterSignwritersSizeBearing0";
	rename -uid "0933419E-0F4B-1053-EBB3-9DA0A73EE008";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterSignwritersSizeBearing1";
	rename -uid "107A8D8F-9145-1CC9-FFD1-F3B2BC43C33A";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterSignwritersSizeBearing2";
	rename -uid "9731FDCE-834C-CE3F-DCA3-D4BD5723AAEF";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterSignwritersSizeBearing3";
	rename -uid "FECA6C4C-554D-1770-9DAE-4BB576B882DA";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterSignwritersSizeProfile";
	rename -uid "F9469724-9A4C-8E67-167B-D29CE6785A88";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterSignwritersSizeProfile0";
	rename -uid "49DC0867-B14D-A3D5-A9B8-1E8FE9A634C7";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterSignwritersSizeProfile1";
	rename -uid "8EC3F1DF-3943-4D16-23C7-369439413481";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterSignwritersSizeProfile2";
	rename -uid "3EE592F1-A843-7847-69DE-97BF3EF0B079";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterSignwritersSizeBodyColour";
	rename -uid "89D495A9-7642-835B-946F-7D915F8BE65F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterSignwritersSizeBodyColour0";
	rename -uid "0F15B485-E64E-BBC2-A0A3-57971A4030D7";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterSignwritersSizeBodyColour1";
	rename -uid "642D7682-F642-6095-9F8B-AEABFC1B0A88";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterSignwritersSizeBodyColour2";
	rename -uid "61C91B90-6047-6303-619D-40ACD6ECE3ED";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterSignwritersSizeBodyColour3";
	rename -uid "0072F83D-524B-C0FE-F495-49A93DFC3837";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterSignwritersSizePigment";
	rename -uid "182C6F7E-8B41-BF91-EBB0-14B9C80CBE41";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.13563333 0.051269457 0.0080231931 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.39675522 0.15592647 0.016807375 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.67244315 0.40197778 0.093058966 ;
createNode ramp -n "TradePainterSignwritersSizeScatter";
	rename -uid "1A6FD6F2-F540-D7E8-4AC3-BC9A933F3923";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.359 0.359 0.359 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.33656001 0.33656001 0.33656001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.20753001 0.20753001 0.20753001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.17200001 0.17200001 0.17200001 ;
createNode aiStandardSurface -n "TradePainterSignwritersSize";
	rename -uid "4235D6B7-0141-70ED-7796-258747330350";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.51 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4989999532699585;
	setAttr ".specular_anisotropy" 0.44999998807907104;
	setAttr ".transmission_depth" 1.51;
	setAttr ".coat" 0.56999999284744263;
	setAttr ".coat_roughness" 0.13626000285148621;
	setAttr ".maker" -type "string" "{\"coat\": 0.57, \"composition\": \"Adhesive oil size over a sign panel\", \"family\": \"Painters and polishers\", \"finish\": \"Tacky amber film ready to take leaf\", \"heightCm\": 19.0, \"key\": \"PainterSignwritersSize\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Signwriter\\u2019s size\", \"palette\": [\"674016\", \"a96e23\", \"d6aa56\"], \"reliefCm\": 0.014, \"roughMax\": 0.359, \"roughMin\": 0.172, \"source\": \"Signwriter\\u2019s size\", \"specularAnisotropy\": 0.45, \"specularIOR\": 1.499, \"structure\": \"A narrow stroke with ropy edges\", \"subsurface\": 0.0, \"thicknessCm\": 1.51, \"tools\": [\"wire2~.027\", \"comb9@3~.034\", \"cord18x3\", \"rib106~.021\", \"pore143x258\"], \"transmission\": 0.0, \"widthCm\": 6.0}";
createNode bump2d -n "TradePainterSignwritersSizeStrike";
	rename -uid "047DCA31-6549-BAE0-9BF7-24A3D99F772A";
	setAttr ".bd" 0.014000000432133675;
createNode shadingEngine -n "TradePainterSignwritersSizeSG";
	rename -uid "C6B56DC8-3F4C-581E-F1DC-C5B1538792CC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "D8937B27-AB4E-C7B2-B743-C49A768218DB";
createNode polyCube -n "polyCube11";
	rename -uid "49664483-6F42-CDC8-CAEA-C189C54F45A6";
	setAttr ".w" 6;
	setAttr ".h" 1.51;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterSignwritersSizeReading";
	rename -uid "6F8011D3-A947-DF18-79D1-E0A2C4178F4F";
	setAttr ".i1" -type "float3" 0.48278469 0.29050371 1 ;
createNode ramp -n "TradePainterBituminousCoatingBody";
	rename -uid "01E5F292-8B44-8561-F95C-16AA8E458B77";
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
createNode place2dTexture -n "TradePainterBituminousCoatingBodyLayout";
	rename -uid "BDDC34D8-C040-B006-90BC-80BCE67DDC1A";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.086000003 0.06278 ;
createNode fractal -n "TradePainterBituminousCoatingProcess";
	rename -uid "D964C37B-1A4C-6BF1-7F97-DC8FEE55CD75";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBituminousCoatingProcessChart";
	rename -uid "7A3AB489-9D4A-A606-B0C1-B7A1E14656E3";
	setAttr ".re" -type "float2" 19 2 ;
createNode ramp -n "TradePainterBituminousCoatingProcessGauge";
	rename -uid "BACEEDAE-4243-867A-6D8C-27ADE89193C9";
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
createNode fractal -n "TradePainterBituminousCoatingInclusion";
	rename -uid "6A0A6C7E-AB4A-FFA1-8148-1A98D59CCF32";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBituminousCoatingInclusionChart";
	rename -uid "86939867-0E44-A202-8C72-35BC6CE3FA1C";
	setAttr ".re" -type "float2" 26 9 ;
createNode ramp -n "TradePainterBituminousCoatingInclusionGauge";
	rename -uid "1349BE2E-2F44-973E-CB71-E697627206C4";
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
createNode ramp -n "TradePainterBituminousCoatingGrain";
	rename -uid "C1060B94-C44A-EE21-B422-7696EDE1BD98";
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
createNode place2dTexture -n "TradePainterBituminousCoatingGrainLayout";
	rename -uid "A3EAACBA-5849-B3B9-0B59-6DB5666AC257";
	setAttr ".re" -type "float2" 157 1 ;
	setAttr ".n" -type "float2" 0.017000001 0.01241 ;
createNode fractal -n "TradePainterBituminousCoatingEdge";
	rename -uid "B63FB26E-604B-43BA-1E5C-E9B8A11F2E86";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBituminousCoatingEdgeChart";
	rename -uid "93807826-1244-C376-22EB-D2A9C00F6076";
	setAttr ".re" -type "float2" 313 155 ;
createNode ramp -n "TradePainterBituminousCoatingEdgeGauge";
	rename -uid "88C5E6D5-674F-BB97-AC47-CB801D8A0128";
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
createNode plusMinusAverage -n "TradePainterBituminousCoatingChill";
	rename -uid "E6F7A517-3F40-369A-0CE2-F3B709315A1F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterBituminousCoatingChill0";
	rename -uid "2B039911-0344-116C-9248-4AA08349715F";
	setAttr ".i2" 0.63;
createNode multDL -n "TradePainterBituminousCoatingChill1";
	rename -uid "5716AE32-9642-CEFB-C393-C6A9A76FCC0B";
	setAttr ".i2" 0.37;
createNode blendColors -n "TradePainterBituminousCoatingGas";
	rename -uid "CCA37BC4-6A44-0B8B-3F8B-02AD69AE2300";
createNode plusMinusAverage -n "TradePainterBituminousCoatingMelt";
	rename -uid "2C804174-5449-0048-8C02-B89CDAC77E9C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBituminousCoatingMelt0";
	rename -uid "5F64895A-4A41-FC5D-3C0E-D1B70C905225";
	setAttr ".i2" 0.46;
createNode multDL -n "TradePainterBituminousCoatingMelt1";
	rename -uid "A6D1CBDC-8E45-E0BA-87CC-18A8D45218FC";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterBituminousCoatingMelt2";
	rename -uid "5DFE26DE-2D46-33F1-AC43-FCB99B8698E5";
	setAttr ".i2" 0.28;
createNode blendColors -n "TradePainterBituminousCoatingContact";
	rename -uid "473FF84A-7A49-C981-4E32-C0875C8F3F8D";
createNode plusMinusAverage -n "TradePainterBituminousCoatingBearing";
	rename -uid "5B9B18A3-A342-53A5-E06A-43BF03B92F93";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBituminousCoatingBearing0";
	rename -uid "CF2CCB4C-AA4E-3EE1-CA32-1586065870B2";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterBituminousCoatingBearing1";
	rename -uid "F0CAF6EA-3940-2252-A972-BFA1910DCA38";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterBituminousCoatingBearing2";
	rename -uid "F1A7023A-204E-F0DD-3EA3-819DBA83CB39";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterBituminousCoatingBearing3";
	rename -uid "1A70B7BE-A441-30E1-2769-7882536E5443";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterBituminousCoatingProfile";
	rename -uid "56F8E0A0-F742-53D6-EAE2-19A3835D134D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBituminousCoatingProfile0";
	rename -uid "B9462DE3-3241-2264-C9BB-33B91308D550";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterBituminousCoatingProfile1";
	rename -uid "24DC5F95-BD49-12CD-553F-849E74E1AE1D";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterBituminousCoatingProfile2";
	rename -uid "4E6CCA0C-3B48-FBFB-55AB-79A36FB9FE3D";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterBituminousCoatingBodyColour";
	rename -uid "48218A9C-924B-C188-6B68-EBAB5CAD0A8B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBituminousCoatingBodyColour0";
	rename -uid "4B4DF30B-AA4A-BC5C-AD37-FA8E5D3C0B84";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterBituminousCoatingBodyColour1";
	rename -uid "FBF0550F-9045-BF0D-CEFB-559D2B11AFE5";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterBituminousCoatingBodyColour2";
	rename -uid "BA0AB5A0-9740-788B-E74B-72944AAC8CC4";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterBituminousCoatingBodyColour3";
	rename -uid "E1E320BD-4D46-6B89-1C49-CDA5E0D9B2F7";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterBituminousCoatingPigment";
	rename -uid "55BAB53A-BA4C-2849-B400-80B801C1E0FF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0030352699 0.0024282159 0.0024282159 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.02121901 0.012286488 0.0097212177 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.08021982 0.040915199 0.034339808 ;
createNode ramp -n "TradePainterBituminousCoatingScatter";
	rename -uid "4E727D4E-1D4F-4F7D-0209-35B9AA942C9E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.498 0.498 0.498 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.45743999 0.45743999 0.45743999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.22421999 0.22421999 0.22421999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
createNode aiStandardSurface -n "TradePainterBituminousCoating";
	rename -uid "84D92685-9B41-FADA-414A-B8B0AC2DD64D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 28 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.88 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5870000123977661;
	setAttr ".specular_anisotropy" 0.2199999988079071;
	setAttr ".metalness" 0.02500000037252903;
	setAttr ".transmission_depth" 0.88;
	setAttr ".coat" 0.47999998927116394;
	setAttr ".coat_roughness" 0.14971999824047089;
	setAttr ".maker" -type "string" "{\"coat\": 0.48, \"composition\": \"Mineral bitumen on iron\", \"family\": \"Painters and polishers\", \"finish\": \"Heavy black gloss\", \"heightCm\": 28.0, \"key\": \"PainterBituminousCoating\", \"metalness\": 0.025, \"method\": \"pour\", \"name\": \"Bituminous coating\", \"palette\": [\"0a0808\", \"281d19\", \"503934\"], \"reliefCm\": 0.109, \"roughMax\": 0.498, \"roughMin\": 0.16, \"source\": \"Bituminous coating\", \"specularAnisotropy\": 0.22, \"specularIOR\": 1.587, \"structure\": \"Sagging coat with fine trapped gas\", \"subsurface\": 0.0, \"thicknessCm\": 0.88, \"tools\": [\"fly3~.086\", \"cord19x2\", \"blow26x9\", \"fold157~.017\", \"pore313x155\"], \"transmission\": 0.0, \"widthCm\": 17.0}";
createNode bump2d -n "TradePainterBituminousCoatingStrike";
	rename -uid "2B9221FF-7744-0FBB-C4BB-0D8A6A95B0BC";
	setAttr ".bd" 0.10899999737739563;
createNode shadingEngine -n "TradePainterBituminousCoatingSG";
	rename -uid "0A08D3DC-4C4E-8365-5345-B7A3DF37EB39";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "0AAA0071-6747-626E-00CB-868258A237AA";
createNode polyCube -n "polyCube12";
	rename -uid "75DB3537-F945-B51F-220D-CC87BD3B358C";
	setAttr ".w" 17;
	setAttr ".h" 0.88;
	setAttr ".d" 28;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterBituminousCoatingReading";
	rename -uid "DD458D3C-6946-66C3-CF06-C3BDD536C5F1";
	setAttr ".i1" -type "float3" 0.51928908 0.34170303 1 ;
createNode ramp -n "TradePainterTarredTimberBody";
	rename -uid "E4E1D372-D941-ADD7-7D0A-59980F21C900";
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
createNode place2dTexture -n "TradePainterTarredTimberBodyLayout";
	rename -uid "3F5AC4AA-284C-08AB-A74D-AE91DB4CD007";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".n" -type "float2" 0.021 0.01533 ;
createNode ramp -n "TradePainterTarredTimberProcess";
	rename -uid "6BDA8037-A54B-CE55-8A6F-F8BB2DDC754B";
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
createNode place2dTexture -n "TradePainterTarredTimberProcessLayout";
	rename -uid "8AD87ACD-A944-AB44-679A-F5A91B8B42E9";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".n" -type "float2" 0.071999997 0.052560002 ;
createNode fractal -n "TradePainterTarredTimberInclusion";
	rename -uid "550BD9D8-0549-6BCA-B23E-589FF28F77B7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterTarredTimberInclusionChart";
	rename -uid "3A7579EB-154D-AAFB-154F-CEAC65BC0553";
	setAttr ".re" -type "float2" 29 3 ;
createNode ramp -n "TradePainterTarredTimberInclusionGauge";
	rename -uid "6DE56961-A841-48E4-469D-F09270997FD8";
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
createNode ramp -n "TradePainterTarredTimberGrain";
	rename -uid "F4F46DD6-4943-36CA-F27B-1A9184CAB556";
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
createNode place2dTexture -n "TradePainterTarredTimberGrainLayout";
	rename -uid "691FF2ED-6F42-9774-4BD6-B69BEB18910D";
	setAttr ".re" -type "float2" 162 1 ;
	setAttr ".r" 83;
	setAttr ".n" -type "float2" 0.025 0.01825 ;
createNode fractal -n "TradePainterTarredTimberEdge";
	rename -uid "87E213B1-4141-F0F7-D37C-F185ACC2426F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterTarredTimberEdgeChart";
	rename -uid "28378189-8D43-A22F-E7A4-A0A33CCB22AA";
	setAttr ".re" -type "float2" 224 117 ;
createNode ramp -n "TradePainterTarredTimberEdgeGauge";
	rename -uid "C2D2A7E0-1A40-C593-A946-01BDD324904B";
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
createNode ramp -n "TradePainterTarredTimberCover";
	rename -uid "4031C3CC-7845-4960-831C-30A0C7CFD537";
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
createNode plusMinusAverage -n "TradePainterTarredTimberRaisedCoat";
	rename -uid "643C467C-744F-C69D-151A-668354195428";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterTarredTimberRaisedCoat0";
	rename -uid "49B605CB-724F-303A-2BA8-6ABC444AC71E";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterTarredTimberRaisedCoat1";
	rename -uid "D6D9FE09-B541-0E4B-63F5-98BD5AFA6281";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterTarredTimberRaisedCoat2";
	rename -uid "58FA2E0D-CD42-676F-6C4C-CA95DA5826A0";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterTarredTimberRaisedCoat3";
	rename -uid "F1A63970-FA42-866E-80F2-D2B7F1E5A13E";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterTarredTimberGround";
	rename -uid "E58C6E38-9044-02DE-592E-3286C58244F6";
createNode blendColors -n "TradePainterTarredTimberContact";
	rename -uid "FFEFF2F7-2D4B-1469-14DD-4C96A9A67C64";
createNode plusMinusAverage -n "TradePainterTarredTimberBearing";
	rename -uid "6636496D-8747-205F-0603-F3947DD1E27C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterTarredTimberBearing0";
	rename -uid "44FB60D7-D849-E911-D8C0-4785E57A2994";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterTarredTimberBearing1";
	rename -uid "725B75D2-9143-E215-8A77-B29DE49A011E";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterTarredTimberBearing2";
	rename -uid "75DDA6A5-304A-56CD-9F18-81A963FB5FD0";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterTarredTimberBearing3";
	rename -uid "90F287C2-624E-34B5-B27A-3E8F8A3367BC";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterTarredTimberProfile";
	rename -uid "33A72894-CF42-C797-442A-69A4EF771B75";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterTarredTimberProfile0";
	rename -uid "BD4CFC1D-414B-0701-C284-A59244B3AF63";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterTarredTimberProfile1";
	rename -uid "ACC625DE-EB45-2EFC-5BAA-84A80BDAE476";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterTarredTimberProfile2";
	rename -uid "6FF7F77D-A241-9FE8-5D7B-50958F9364FE";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterTarredTimberBodyColour";
	rename -uid "1D66038D-6E40-9251-4864-3EBE2769A06C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterTarredTimberBodyColour0";
	rename -uid "E1ACC8C5-7249-CA35-6CC6-0BAB84139C79";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterTarredTimberBodyColour1";
	rename -uid "F495A108-8843-D6FE-85AB-1696AE00117A";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterTarredTimberBodyColour2";
	rename -uid "C0B1B48C-0C46-AD17-FDDA-65B4D6BBF5E6";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterTarredTimberBodyColour3";
	rename -uid "C221C602-3E4D-2F31-1A41-10B2EF7DD68D";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterTarredTimberPigment";
	rename -uid "28A4069B-094A-2840-5757-57B75F95B0DA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0027317428 0.0027317428 0.0033465358 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.015208514 0.010329823 0.0074990322 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.074213572 0.045186203 0.025186859 ;
createNode ramp -n "TradePainterTarredTimberScatter";
	rename -uid "E36D7B37-0145-1E13-D59F-D4A9FB598ED2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.57700002 0.57700002 0.57700002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.53284001 0.53284001 0.53284001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.27891999 0.27891999 0.27891999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.20900001 0.20900001 0.20900001 ;
createNode aiStandardSurface -n "TradePainterTarredTimber";
	rename -uid "B5BB40D3-8541-710B-3A32-BA9D4B5043E3";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 38 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 4.2 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5700000524520874;
	setAttr ".specular_anisotropy" 0.34000000357627869;
	setAttr ".transmission_depth" 4.2;
	setAttr ".coat" 0.46000000834465027;
	setAttr ".coat_roughness" 0.18527999520301819;
	setAttr ".maker" -type "string" "{\"coat\": 0.46, \"composition\": \"Coal tar on rough-sawn piles\", \"family\": \"Painters and polishers\", \"finish\": \"Dark water resistant lap\", \"heightCm\": 38.0, \"key\": \"PainterTarredTimber\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Tarred timber\", \"palette\": [\"09090b\", \"211a15\", \"4d3c2c\"], \"reliefCm\": 0.143, \"roughMax\": 0.577, \"roughMin\": 0.209, \"source\": \"Tarred timber\", \"specularAnisotropy\": 0.34, \"specularIOR\": 1.57, \"structure\": \"Latewood and viscous runs under tar skin\", \"subsurface\": 0.0, \"thicknessCm\": 4.2, \"tools\": [\"fold11~.021\", \"lap4~.072\", \"cord29x3\", \"hatch162@83~.025\", \"crazing224x117\"], \"transmission\": 0.0, \"widthCm\": 16.0}";
createNode bump2d -n "TradePainterTarredTimberStrike";
	rename -uid "C69AD02A-7448-4DF0-0524-B79ABBA4E705";
	setAttr ".bd" 0.14300000667572021;
createNode shadingEngine -n "TradePainterTarredTimberSG";
	rename -uid "E649E440-AF47-5BED-2DCE-44A4D5141834";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "FF7955E7-4F46-6235-A1E5-788316AE630A";
createNode polyCube -n "polyCube13";
	rename -uid "F48AA22C-5343-0E68-1C2E-11B75DBAFD85";
	setAttr ".w" 16;
	setAttr ".h" 4.2;
	setAttr ".d" 38;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterTarredTimberReading";
	rename -uid "82CA17CD-9441-C095-DE3D-AEB768E87BB7";
	setAttr ".i1" -type "float3" 0.4974454 0.436364 1 ;
createNode ramp -n "TradePainterWaxPolishBody";
	rename -uid "A4A4D006-5645-48A2-4016-1AB98476C865";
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
createNode place2dTexture -n "TradePainterWaxPolishBodyLayout";
	rename -uid "2B22E45B-3D45-C2B2-1CD7-31AA98B7E606";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".n" -type "float2" 0.035999998 0.026280001 ;
createNode ramp -n "TradePainterWaxPolishProcess";
	rename -uid "7AF1E76D-F34A-381B-C97C-C0886DF23638";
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
createNode place2dTexture -n "TradePainterWaxPolishProcessLayout";
	rename -uid "F8FC7C09-C240-2AE7-D62C-959012AD93C7";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".n" -type "float2" 0.050000001 0.036499999 ;
createNode fractal -n "TradePainterWaxPolishInclusion";
	rename -uid "0385F2B5-9E4A-03AA-E28C-57BB2613DA15";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterWaxPolishInclusionChart";
	rename -uid "59E9E1FF-2649-2A80-BEA4-64A3A0A57674";
	setAttr ".re" -type "float2" 38 7 ;
createNode ramp -n "TradePainterWaxPolishInclusionGauge";
	rename -uid "ECFD6779-184C-0BAA-7C9E-DE9447E066ED";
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
createNode ramp -n "TradePainterWaxPolishGrain";
	rename -uid "36D05BBE-FA49-4BA2-CD83-5CBC450ECD3C";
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
createNode place2dTexture -n "TradePainterWaxPolishGrainLayout";
	rename -uid "763D7764-7249-7209-1A3C-A8AC788C520B";
	setAttr ".re" -type "float2" 132 1 ;
	setAttr ".r" -12.000000000000002;
	setAttr ".n" -type "float2" 0.011 0.0080300001 ;
createNode fractal -n "TradePainterWaxPolishEdge";
	rename -uid "918837AA-8C41-4C6C-CC10-9A8056BA031E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterWaxPolishEdgeChart";
	rename -uid "38D9D515-E443-6C64-F52A-3CBBC8AF57A6";
	setAttr ".re" -type "float2" 263 263 ;
createNode ramp -n "TradePainterWaxPolishEdgeGauge";
	rename -uid "CB699076-5544-901D-9A2B-7C82681ED111";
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
createNode plusMinusAverage -n "TradePainterWaxPolishPores";
	rename -uid "1376FEB1-9040-3B31-2A54-6992346384F7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterWaxPolishPores0";
	rename -uid "CCC32E84-014F-5F05-25FD-258C68DFD569";
	setAttr ".i2" 0.35;
createNode multDL -n "TradePainterWaxPolishPores1";
	rename -uid "B3B555B2-3145-A3DC-22C3-289DC713F53B";
	setAttr ".i2" 0.27;
createNode multDL -n "TradePainterWaxPolishPores2";
	rename -uid "AB7BC078-3B43-08D0-9DE5-7DB6C249D636";
	setAttr ".i2" 0.38;
createNode blendColors -n "TradePainterWaxPolishRay";
	rename -uid "9B0695A5-EE4D-DB60-0DDC-FB8EA1F8BADA";
createNode blendColors -n "TradePainterWaxPolishContact";
	rename -uid "366F15F9-5048-3BDE-214F-269D00AC1124";
createNode plusMinusAverage -n "TradePainterWaxPolishBearing";
	rename -uid "09FF4315-4B43-E929-39D2-B3BBF0E0CE2B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterWaxPolishBearing0";
	rename -uid "ADD245CC-1645-98F6-1F1D-A981AA6C27DB";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterWaxPolishBearing1";
	rename -uid "B7414E84-DC4D-0162-D195-A6B615F23D0B";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterWaxPolishBearing2";
	rename -uid "E369B921-4A41-7BC2-CAC3-D9AF0F6D8607";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterWaxPolishBearing3";
	rename -uid "0E625B74-2F40-2D21-D436-4BB47B244136";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterWaxPolishProfile";
	rename -uid "2EBEE1E8-9C46-BC89-D371-56930573E454";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterWaxPolishProfile0";
	rename -uid "11A00A45-0642-7238-BAB7-D09C4C235CA3";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterWaxPolishProfile1";
	rename -uid "EDBEF0AC-EB4B-F0EF-DB2C-D3B4B83B91C7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterWaxPolishProfile2";
	rename -uid "0BE803C6-F24C-AFB5-87CD-D48CB49EB12F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterWaxPolishBodyColour";
	rename -uid "D354656C-3446-0F7C-1435-04835EAA7523";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterWaxPolishBodyColour0";
	rename -uid "0AB39B7B-5640-56A3-D1B0-E6A2E927D897";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterWaxPolishBodyColour1";
	rename -uid "A7CCD7A2-284D-EEAF-2EE4-478578D7C6F2";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterWaxPolishBodyColour2";
	rename -uid "F6AE799F-D24F-DB67-2235-63B29412FA54";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterWaxPolishBodyColour3";
	rename -uid "8BCEECF8-9A49-574E-2EE7-9A829B65B25B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterWaxPolishPigment";
	rename -uid "AA6E0C51-6443-695B-D34F-2FB480E15D1C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.08021982 0.039546236 0.016807375 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.29613826 0.13843161 0.052860647 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.55834037 0.31854677 0.10461649 ;
createNode ramp -n "TradePainterWaxPolishScatter";
	rename -uid "86D11617-F342-4E67-3903-82B67E7D31EB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.45100001 0.45100001 0.45100001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.42364001 0.42364001 0.42364001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.26631999 0.26631999 0.26631999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.223 0.223 0.223 ;
createNode aiStandardSurface -n "TradePainterWaxPolish";
	rename -uid "69285B0D-4D4D-8B3C-14BB-589F33DDD539";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.2 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4589999914169312;
	setAttr ".specular_anisotropy" 0.36500000953674316;
	setAttr ".transmission_depth" 2.2;
	setAttr ".coat" 0.414000004529953;
	setAttr ".coat_roughness" 0.1746399998664856;
	setAttr ".maker" -type "string" "{\"coat\": 0.414, \"composition\": \"Beeswax on open grained oak\", \"family\": \"Painters and polishers\", \"finish\": \"Soft pad lustre\", \"heightCm\": 21.0, \"key\": \"PainterWaxPolish\", \"metalness\": 0.0, \"method\": \"grain\", \"name\": \"Wax polish\", \"palette\": [\"503823\", \"946841\", \"c5995b\"], \"reliefCm\": 0.026, \"roughMax\": 0.451, \"roughMin\": 0.223, \"source\": \"Wax polish\", \"specularAnisotropy\": 0.365, \"specularIOR\": 1.459, \"structure\": \"Buffed high wood with dull pore residue\", \"subsurface\": 0.0, \"thicknessCm\": 2.2, \"tools\": [\"curl6~.036\", \"ring3x2~.05\", \"pore38x7\", \"file132@-12~.011\", \"dust263\"], \"transmission\": 0.0, \"widthCm\": 13.0}";
createNode bump2d -n "TradePainterWaxPolishStrike";
	rename -uid "1E795726-0144-1C5D-4013-448C4BA3E906";
	setAttr ".bd" 0.026000000536441803;
createNode shadingEngine -n "TradePainterWaxPolishSG";
	rename -uid "F42381C3-C04D-82E0-3303-2C85F8A15BB4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "23F50905-5A41-0C0D-6634-2183FB0EC6F9";
createNode polyCube -n "polyCube14";
	rename -uid "B750BF5B-AF42-33E8-7263-F99538D39C16";
	setAttr ".w" 13;
	setAttr ".h" 2.2;
	setAttr ".d" 21;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterWaxPolishReading";
	rename -uid "8B040A55-FA48-5120-2317-3C818A082470";
	setAttr ".i1" -type "float3" 0.54880917 0.34353593 1 ;
createNode fractal -n "TradePainterEbonisedWoodBody";
	rename -uid "D6C07698-AC4D-8593-F33C-E8BF0E5306A0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEbonisedWoodBodyChart";
	rename -uid "251EE85D-5245-9071-EBC5-3BAE401F57E1";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradePainterEbonisedWoodBodyGauge";
	rename -uid "97E64AD9-7E4B-F6EE-81AC-A5AB7BD44047";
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
createNode ramp -n "TradePainterEbonisedWoodProcess";
	rename -uid "91049F76-5840-5CCD-6B43-2E97FDE3116C";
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
createNode place2dTexture -n "TradePainterEbonisedWoodProcessLayout";
	rename -uid "4441D76A-D849-C02D-494E-54979685EE70";
	setAttr ".re" -type "float2" 21 1 ;
	setAttr ".n" -type "float2" 0.046 0.033580001 ;
createNode fractal -n "TradePainterEbonisedWoodInclusion";
	rename -uid "199E2EAE-1643-353B-B8EE-36B93E49F259";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterEbonisedWoodInclusionChart";
	rename -uid "D193D203-224F-05DF-CCD2-C6A8D522B1F6";
	setAttr ".re" -type "float2" 35 5 ;
createNode ramp -n "TradePainterEbonisedWoodInclusionGauge";
	rename -uid "CD982B30-A746-2A47-4CB1-759780FB6D4C";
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
createNode ramp -n "TradePainterEbonisedWoodGrain";
	rename -uid "7FE48277-1542-9722-DA5B-AF8C282F3D5E";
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
createNode place2dTexture -n "TradePainterEbonisedWoodGrainLayout";
	rename -uid "620B3588-4246-06A2-1061-30B3A5D5AAFD";
	setAttr ".re" -type "float2" 114 1 ;
	setAttr ".n" -type "float2" 0.017999999 0.01314 ;
createNode fractal -n "TradePainterEbonisedWoodEdge";
	rename -uid "11EACA40-BE4C-2E0E-6682-468715D9E076";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterEbonisedWoodEdgeChart";
	rename -uid "F52F0245-684B-8D52-5104-E4892850A901";
	setAttr ".re" -type "float2" 274 31 ;
createNode ramp -n "TradePainterEbonisedWoodEdgeGauge";
	rename -uid "C324B8FE-F64F-FAAA-9E83-3CAF7FFE4129";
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
createNode plusMinusAverage -n "TradePainterEbonisedWoodPores";
	rename -uid "3420E4C1-F24E-3891-1F16-678060CEE135";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterEbonisedWoodPores0";
	rename -uid "B1732420-7047-C98A-391F-1AA674701334";
	setAttr ".i2" 0.35;
createNode multDL -n "TradePainterEbonisedWoodPores1";
	rename -uid "346E97F6-974D-80F0-596E-46895C2C68E7";
	setAttr ".i2" 0.27;
createNode multDL -n "TradePainterEbonisedWoodPores2";
	rename -uid "69141013-114B-8F98-8308-D793A87D9E02";
	setAttr ".i2" 0.38;
createNode blendColors -n "TradePainterEbonisedWoodRay";
	rename -uid "7B53C276-3945-7136-2064-95B1353AC6A6";
createNode blendColors -n "TradePainterEbonisedWoodContact";
	rename -uid "8D661097-E04F-F4E2-B4C1-4E8460D7333C";
createNode plusMinusAverage -n "TradePainterEbonisedWoodBearing";
	rename -uid "B0A56F45-A648-5514-7C7E-459886EBC6A5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterEbonisedWoodBearing0";
	rename -uid "8F1A5643-124F-5851-0CAD-A9B7AB5E6CEB";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterEbonisedWoodBearing1";
	rename -uid "4C4C9028-4A41-D268-E8B9-D1A7098F16EF";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterEbonisedWoodBearing2";
	rename -uid "827686B8-754F-BA0C-8F7C-9AAA93EA6767";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterEbonisedWoodBearing3";
	rename -uid "276B07F7-AF44-8A16-B9ED-0B9A98E552F1";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterEbonisedWoodProfile";
	rename -uid "B414596B-D84C-E3C7-58F4-43A0C16635A3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterEbonisedWoodProfile0";
	rename -uid "314CCD3E-AA4C-BB00-AA48-F99BA417C0B2";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterEbonisedWoodProfile1";
	rename -uid "36850928-EB47-BCA3-8FA7-D8BA6386810B";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterEbonisedWoodProfile2";
	rename -uid "C5F93ADA-4C4D-67E9-D594-17AC71725922";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterEbonisedWoodBodyColour";
	rename -uid "9859C2BB-6844-8196-01E7-AD9CE628B095";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterEbonisedWoodBodyColour0";
	rename -uid "1C080236-884E-287D-E305-4DBAE4838E7A";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterEbonisedWoodBodyColour1";
	rename -uid "BBCD58F2-E24B-F7B5-2E89-B3BD2ED76F8E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterEbonisedWoodBodyColour2";
	rename -uid "947DC5E9-6A4D-4E05-B234-62B05D3FB574";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterEbonisedWoodBodyColour3";
	rename -uid "3FFB24DE-2543-DA9D-F98B-42A185408C59";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterEbonisedWoodPigment";
	rename -uid "B77BD9C0-D147-D689-F76E-5B8CC3105CA7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.0024282159 0.0024282159 0.0033465358 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.011612245 0.0091340588 0.0091340588 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.040915199 0.022173885 0.010960094 ;
createNode ramp -n "TradePainterEbonisedWoodScatter";
	rename -uid "DD066B8D-0F4B-2558-C2CE-998FF8ED8E69";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.38499999 0.38499999 0.38499999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.35848001 0.35848001 0.35848001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.20599 0.20599 0.20599 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.164 0.164 0.164 ;
createNode aiStandardSurface -n "TradePainterEbonisedWood";
	rename -uid "CB0ED5E7-EF4F-D108-4350-089553875CE0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.83 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5110000371932983;
	setAttr ".specular_anisotropy" 0.47999998927116394;
	setAttr ".transmission_depth" 1.83;
	setAttr ".coat" 0.46500000357627869;
	setAttr ".coat_roughness" 0.13590000569820404;
	setAttr ".maker" -type "string" "{\"coat\": 0.465, \"composition\": \"Darkened pearwood under a resin seal\", \"family\": \"Painters and polishers\", \"finish\": \"Rubbing sheen\", \"heightCm\": 19.0, \"key\": \"PainterEbonisedWood\", \"metalness\": 0.0, \"method\": \"grain\", \"name\": \"Ebonised wood\", \"palette\": [\"08080b\", \"1c1818\", \"39291b\"], \"reliefCm\": 0.021, \"roughMax\": 0.385, \"roughMin\": 0.164, \"source\": \"Ebonised wood\", \"specularAnisotropy\": 0.48, \"specularIOR\": 1.511, \"structure\": \"Subtle tubular grain through black stain\", \"subsurface\": 0.0, \"thicknessCm\": 1.83, \"tools\": [\"swell3x4\", \"fold21~.046\", \"pore35x5\", \"rib114~.018\", \"cord274x31\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradePainterEbonisedWoodStrike";
	rename -uid "37B0EA2D-0941-E889-2214-879FA1F87E84";
	setAttr ".bd" 0.020999999716877937;
createNode shadingEngine -n "TradePainterEbonisedWoodSG";
	rename -uid "87D5CA5F-D34A-C7C7-56BA-26B54B891DEE";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "61EF304B-8444-7307-F236-679581619CF1";
createNode polyCube -n "polyCube15";
	rename -uid "574DB974-2945-AAF2-17AC-3D97B3E37CE3";
	setAttr ".w" 11;
	setAttr ".h" 1.83;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterEbonisedWoodReading";
	rename -uid "744B63EE-3E47-35C8-28AC-E49F98FEC3E7";
	setAttr ".i1" -type "float3" 0.46395692 0.30327919 1 ;
createNode fractal -n "TradePainterWalnutStainBody";
	rename -uid "535F27CB-6844-DF64-887C-65ABAC2E00CC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterWalnutStainBodyChart";
	rename -uid "B311449E-7E47-05D2-C98D-C39B505A98D4";
	setAttr ".re" -type "float2" 9 2 ;
createNode ramp -n "TradePainterWalnutStainBodyGauge";
	rename -uid "FACFE132-1B47-538F-60A7-44915AFAECFF";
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
createNode ramp -n "TradePainterWalnutStainProcess";
	rename -uid "5368C164-3347-6F2B-2FD8-31A03BC82162";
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
createNode place2dTexture -n "TradePainterWalnutStainProcessLayout";
	rename -uid "DBDC8995-1341-B015-F1EC-B7B6A13CC053";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".n" -type "float2" 0.072999999 0.053289998 ;
createNode fractal -n "TradePainterWalnutStainInclusion";
	rename -uid "465090AA-914F-A297-6013-349E1275FAD3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterWalnutStainInclusionChart";
	rename -uid "33637C52-234D-7AB6-10EB-A3B568BDDA75";
	setAttr ".re" -type "float2" 26 8 ;
createNode ramp -n "TradePainterWalnutStainInclusionGauge";
	rename -uid "51D09377-1F4D-F72B-8DEE-C08CF37DC731";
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
createNode ramp -n "TradePainterWalnutStainGrain";
	rename -uid "15374F66-E141-D97E-6FDD-6B98A510E524";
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
createNode place2dTexture -n "TradePainterWalnutStainGrainLayout";
	rename -uid "1766C290-8B49-6AF6-86AE-3FB6EF8178BC";
	setAttr ".re" -type "float2" 176 1 ;
	setAttr ".n" -type "float2" 0.014 0.01022 ;
createNode fractal -n "TradePainterWalnutStainEdge";
	rename -uid "61CC75AC-BC47-4D44-FC29-6983300E0D05";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterWalnutStainEdgeChart";
	rename -uid "12FE2B13-F846-F0B5-50BA-BD995768BBAD";
	setAttr ".re" -type "float2" 342 76 ;
createNode ramp -n "TradePainterWalnutStainEdgeGauge";
	rename -uid "07D6BCC9-FB4A-ED23-2C6F-038AC157EA78";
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
createNode blendColors -n "TradePainterWalnutStainCarry";
	rename -uid "E9718F62-CE42-C156-3DF6-65B954433DBC";
createNode plusMinusAverage -n "TradePainterWalnutStainBristles";
	rename -uid "093673E7-7F4B-2497-909B-B3868E235274";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterWalnutStainBristles0";
	rename -uid "66CEE80A-8F4A-037F-59D8-95A19B844CB8";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterWalnutStainBristles1";
	rename -uid "A56106FD-5D4B-E4E7-8B17-9CB633CB53C9";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterWalnutStainBristles2";
	rename -uid "2A0FBE19-0546-8040-1AFD-808BA5129C33";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterWalnutStainGlaze";
	rename -uid "2FA1BC65-E045-E943-F4AE-489F8898C420";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterWalnutStainGlaze0";
	rename -uid "1B219733-0C49-2B8C-A716-F8B76FDD4816";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterWalnutStainGlaze1";
	rename -uid "AF98C41E-2D41-EB4C-A890-7A918ED54580";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterWalnutStainContact";
	rename -uid "FCA0DB8B-504A-975F-DDF3-D9AB37177162";
createNode plusMinusAverage -n "TradePainterWalnutStainBearing";
	rename -uid "B2CCDDB4-454D-47FB-DC69-89B677134319";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterWalnutStainBearing0";
	rename -uid "F6D2C191-354F-A737-A04C-EAB18D1450D6";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterWalnutStainBearing1";
	rename -uid "9B7014D5-094B-ECA0-C551-89930855E2FE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterWalnutStainBearing2";
	rename -uid "53F91BF4-C043-19FD-21AB-E7A94270A2D0";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterWalnutStainBearing3";
	rename -uid "B91ADA5B-AB46-D7D2-34E2-A0964CD393CE";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterWalnutStainProfile";
	rename -uid "26BFB781-2D49-4DC8-8F73-D78348EF9E02";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterWalnutStainProfile0";
	rename -uid "D4B5C645-B142-BD19-C792-C8ADE0A28602";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterWalnutStainProfile1";
	rename -uid "463AA572-104E-9613-F4CE-A48FDF363886";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterWalnutStainProfile2";
	rename -uid "506E7DE3-3D4C-B9B0-9057-A4B83BF4B8D7";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterWalnutStainBodyColour";
	rename -uid "79DA7FBA-CA41-C456-74A5-CFB9A268C1CF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterWalnutStainBodyColour0";
	rename -uid "0F39C4F5-424F-AA82-396C-FFA7DC7F50C0";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterWalnutStainBodyColour1";
	rename -uid "BFCD9536-6646-AA72-8D5A-BAB0EA3F28BC";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterWalnutStainBodyColour2";
	rename -uid "D15EE454-8340-A708-2FFD-5C860172A4A8";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterWalnutStainBodyColour3";
	rename -uid "AF5B1961-1A41-5F6C-B357-CBBF3F574F43";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterWalnutStainPigment";
	rename -uid "182DA964-C845-29B0-885C-5BBD3C3F407A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.035601314 0.010329823 0.0036765074 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.17788842 0.051269457 0.019382361 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.47353148 0.19461784 0.054480277 ;
createNode ramp -n "TradePainterWalnutStainScatter";
	rename -uid "6B33040E-5544-917A-4C59-C6ABC8FA1112";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.58700001 0.58700001 0.58700001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.55124003 0.55124003 0.55124003 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.34562001 0.34562001 0.34562001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.289 0.289 0.289 ;
createNode aiStandardSurface -n "TradePainterWalnutStain";
	rename -uid "A5E493AB-4F4A-7B6A-90E4-D8A1D7438504";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 22 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 29 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.4 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4880000352859497;
	setAttr ".specular_anisotropy" 0.37999999523162842;
	setAttr ".transmission_depth" 2.4;
	setAttr ".coat" 0.2800000011920929;
	setAttr ".coat_roughness" 0.22667999565601349;
	setAttr ".maker" -type "string" "{\"coat\": 0.28, \"composition\": \"Brown stain absorbed into pale timber\", \"family\": \"Painters and polishers\", \"finish\": \"Low rubbed finish\", \"heightCm\": 29.0, \"key\": \"PainterWalnutStain\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Walnut stain\", \"palette\": [\"351a0c\", \"754026\", \"b77a42\"], \"reliefCm\": 0.042, \"roughMax\": 0.587, \"roughMin\": 0.289, \"source\": \"Walnut stain\", \"specularAnisotropy\": 0.38, \"specularIOR\": 1.488, \"structure\": \"Pigment gathers in earlywood bands\", \"subsurface\": 0.0, \"thicknessCm\": 2.4, \"tools\": [\"cord9x2\", \"roll14~.073\", \"vein26x8\", \"rib176~.014\", \"pore342x76\"], \"transmission\": 0.0, \"widthCm\": 22.0}";
createNode bump2d -n "TradePainterWalnutStainStrike";
	rename -uid "B905047C-E046-C497-D283-FA8B89A54D44";
	setAttr ".bd" 0.041999999433755875;
createNode shadingEngine -n "TradePainterWalnutStainSG";
	rename -uid "2DA8E6B7-F241-CD90-468A-78BBD72E85E9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "4A493AE9-BA46-C1F8-504A-9BB80C484903";
createNode polyCube -n "polyCube16";
	rename -uid "111AD64D-7F4E-9D17-48BD-168CA52CD15A";
	setAttr ".w" 22;
	setAttr ".h" 2.4;
	setAttr ".d" 29;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterWalnutStainReading";
	rename -uid "EF4C71AF-8148-2280-D42F-EF833B9F3B07";
	setAttr ".i1" -type "float3" 0.56452954 0.45618609 1 ;
createNode ramp -n "TradePainterRedOxidePrimerBody";
	rename -uid "379553E0-AE4E-D1D1-D5D3-7CA062597E9A";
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
createNode place2dTexture -n "TradePainterRedOxidePrimerBodyLayout";
	rename -uid "EF247645-984A-D783-5FF4-548A5C6BEB23";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" -9;
	setAttr ".n" -type "float2" 0.037 0.027009999 ;
createNode fractal -n "TradePainterRedOxidePrimerProcess";
	rename -uid "8D63207E-6B42-52B5-BA98-35A76E8283B1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterRedOxidePrimerProcessChart";
	rename -uid "07883AD8-5F4F-A871-84F5-1895E1C6198A";
	setAttr ".re" -type "float2" 12 3 ;
createNode ramp -n "TradePainterRedOxidePrimerProcessGauge";
	rename -uid "33AC0BBC-6745-7001-74DD-0F8CAF52E08B";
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
createNode fractal -n "TradePainterRedOxidePrimerInclusion";
	rename -uid "96302B38-3240-8DFF-774E-3088B07EB9BD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterRedOxidePrimerInclusionChart";
	rename -uid "B1AA8E00-E742-91D4-E087-30A0A79D8A45";
	setAttr ".re" -type "float2" 23 29 ;
createNode ramp -n "TradePainterRedOxidePrimerInclusionGauge";
	rename -uid "1B231805-8A4D-B59C-97F9-E18651590CD1";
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
createNode ramp -n "TradePainterRedOxidePrimerGrain";
	rename -uid "3FFBB402-EC46-30AD-71F2-9AB255CC9240";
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
createNode place2dTexture -n "TradePainterRedOxidePrimerGrainLayout";
	rename -uid "B3D63D02-2A4A-27D2-B37F-3CAE14174FA3";
	setAttr ".re" -type "float2" 183 1 ;
	setAttr ".r" -8;
	setAttr ".n" -type "float2" 0.021 0.01533 ;
createNode fractal -n "TradePainterRedOxidePrimerEdge";
	rename -uid "596233B7-7A4A-7A42-4E0D-F9A175AD03C3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterRedOxidePrimerEdgeChart";
	rename -uid "D285D405-964F-1D37-C0F6-89A9F55A0E5A";
	setAttr ".re" -type "float2" 354 354 ;
createNode ramp -n "TradePainterRedOxidePrimerEdgeGauge";
	rename -uid "FAE504DC-0A45-38BC-7355-40B4D97CAAE0";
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
createNode blendColors -n "TradePainterRedOxidePrimerGrains";
	rename -uid "60ECC070-1E4B-C3D0-0F54-518A1084B515";
createNode plusMinusAverage -n "TradePainterRedOxidePrimerCompaction";
	rename -uid "14C33952-FC48-FB88-77AC-47BC66548444";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterRedOxidePrimerCompaction0";
	rename -uid "A2730416-AA45-B926-4915-9B8DD1F15C7B";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterRedOxidePrimerCompaction1";
	rename -uid "E7FD4E91-1043-AC95-6791-FA99C07BC554";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterRedOxidePrimerCompaction2";
	rename -uid "ADC3ED87-724D-8ABC-3D08-BD91D2DA5AF0";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "TradePainterRedOxidePrimerBinder";
	rename -uid "8C5D749D-1A4B-BB5D-D697-D1A0CBDD1387";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterRedOxidePrimerBinder0";
	rename -uid "C81326CF-7249-69DD-C6D5-BFB02886096D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterRedOxidePrimerBinder1";
	rename -uid "9C08D153-F84C-76E4-EE3E-2C957E67150F";
	setAttr ".i2" 0.38;
createNode multDL -n "TradePainterRedOxidePrimerBinder2";
	rename -uid "EF29D5CD-284F-6C4C-CD3F-D0B99906977D";
	setAttr ".i2" 0.2;
createNode blendColors -n "TradePainterRedOxidePrimerContact";
	rename -uid "765CF077-B54C-748A-F9A4-738E58AB9CE5";
createNode plusMinusAverage -n "TradePainterRedOxidePrimerBearing";
	rename -uid "8A33DA30-1041-4848-1A24-5AA13247F812";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterRedOxidePrimerBearing0";
	rename -uid "45239F70-2042-F518-4250-988AACA5370D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterRedOxidePrimerBearing1";
	rename -uid "82B0F0EF-E04C-1621-96CE-389A20AA8F34";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterRedOxidePrimerBearing2";
	rename -uid "AA90A604-C147-628F-7D52-DCB00961ADF0";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterRedOxidePrimerBearing3";
	rename -uid "F9289098-344B-6BED-FE1B-86939AF6FAD0";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterRedOxidePrimerProfile";
	rename -uid "5DCBCA2D-474B-8C6A-A805-CCB8FBA145F5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterRedOxidePrimerProfile0";
	rename -uid "A7318D68-7F48-18FF-4E35-0FAC27E0FC33";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterRedOxidePrimerProfile1";
	rename -uid "2521E37B-314F-C696-5853-AB9A2D4ABD2F";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterRedOxidePrimerProfile2";
	rename -uid "D000352A-9042-C450-3F86-1FB468510C3E";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterRedOxidePrimerBodyColour";
	rename -uid "A2DBA601-7B42-927F-51CD-9D9CE06516B5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterRedOxidePrimerBodyColour0";
	rename -uid "A24291DA-F54E-68ED-AEB3-F2AC7183AEBB";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterRedOxidePrimerBodyColour1";
	rename -uid "5FED66C0-0A48-785A-90B5-7ABE52D36A2D";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterRedOxidePrimerBodyColour2";
	rename -uid "9822A77A-3D49-0C01-3969-99AAA0039254";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterRedOxidePrimerBodyColour3";
	rename -uid "3F2F4AAD-C24C-29DF-0437-A6A20DCF4066";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterRedOxidePrimerPigment";
	rename -uid "036AEAAE-6342-F4F1-E1F6-3C812FDA8AA3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.095307469 0.014443844 0.0097212177 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.29613826 0.039546236 0.023153367 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.49693298 0.11697067 0.052860647 ;
createNode ramp -n "TradePainterRedOxidePrimerScatter";
	rename -uid "4BFD4838-074E-A889-F386-3EA38678238A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.727 0.727 0.727 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.69051999 0.69051999 0.69051999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.48076001 0.48076001 0.48076001 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.42300001 0.42300001 0.42300001 ;
createNode aiStandardSurface -n "TradePainterRedOxidePrimer";
	rename -uid "4AEBCD7E-2940-54AB-025D-C490B0521D55";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 20 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.54 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.25999999046325684;
	setAttr ".transmission_depth" 0.54;
	setAttr ".coat" 0.068999998271465302;
	setAttr ".coat_roughness" 0.31327998638153076;
	setAttr ".maker" -type "string" "{\"coat\": 0.069, \"composition\": \"Iron oxide pigment in oil on steel\", \"family\": \"Painters and polishers\", \"finish\": \"High solids matt coat\", \"heightCm\": 20.0, \"key\": \"PainterRedOxidePrimer\", \"metalness\": 0.0, \"method\": \"powder\", \"name\": \"Red oxide primer\", \"palette\": [\"572019\", \"94382a\", \"bb6041\"], \"reliefCm\": 0.028, \"roughMax\": 0.727, \"roughMin\": 0.423, \"source\": \"Red oxide primer\", \"specularAnisotropy\": 0.26, \"specularIOR\": 1.518, \"structure\": \"Short lap and visible rolled substrate\", \"subsurface\": 0.0, \"thicknessCm\": 0.54, \"tools\": [\"roll4@-9~.037\", \"cord12x3\", \"rind23x29\", \"file183@-8~.021\", \"dust354\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradePainterRedOxidePrimerStrike";
	rename -uid "B708526A-F04F-2600-19D9-28ADA18938DB";
	setAttr ".bd" 0.028000000864267349;
createNode shadingEngine -n "TradePainterRedOxidePrimerSG";
	rename -uid "B3D926E4-B642-848C-9282-FC8ECAEE5816";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "3A700D99-5741-A599-4620-CF9C0DFC735E";
createNode polyCube -n "polyCube17";
	rename -uid "F58BE18E-BF47-73AE-F092-C890959DC160";
	setAttr ".w" 12;
	setAttr ".h" 0.54;
	setAttr ".d" 20;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterRedOxidePrimerReading";
	rename -uid "D6D6A8FB-F84B-E1B2-E2D7-BB80D628AB2C";
	setAttr ".i1" -type "float3" 0.57431471 0.58141321 1 ;
createNode fractal -n "TradePainterGessoBody";
	rename -uid "1754401B-F44D-7B51-F89B-CAA199E43654";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGessoBodyChart";
	rename -uid "CD3FFC49-644C-7250-5F6E-C09121B5A43E";
	setAttr ".re" -type "float2" 6 3 ;
createNode ramp -n "TradePainterGessoBodyGauge";
	rename -uid "CEB1B458-D540-3671-58A4-F49CF3E1953A";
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
createNode ramp -n "TradePainterGessoProcess";
	rename -uid "B912E69F-E649-6929-C385-0A9245C18D08";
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
createNode place2dTexture -n "TradePainterGessoProcessLayout";
	rename -uid "59555881-A448-A359-5E17-96A1456EE183";
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".r" 38;
	setAttr ".n" -type "float2" 0.057 0.041609999 ;
createNode fractal -n "TradePainterGessoInclusion";
	rename -uid "81ED6AFC-B541-2550-B976-1DBCA2A1B277";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGessoInclusionChart";
	rename -uid "D98F03C3-A94B-01FB-BD90-BD84CD5DB6CC";
	setAttr ".re" -type "float2" 23 35 ;
createNode ramp -n "TradePainterGessoInclusionGauge";
	rename -uid "EF1CBA68-DE44-E8B8-8DAC-6A9FBEF4B493";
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
createNode ramp -n "TradePainterGessoGrain";
	rename -uid "3DB0715B-924A-1512-2D19-9793A2F97D9A";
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
createNode place2dTexture -n "TradePainterGessoGrainLayout";
	rename -uid "58CE6CBA-3D47-9ABA-3FED-6B9C407FC0E4";
	setAttr ".re" -type "float2" 154 1 ;
	setAttr ".r" 26;
createNode fractal -n "TradePainterGessoEdge";
	rename -uid "CCC9C3E0-1842-E74D-86A6-308FF99ED132";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGessoEdgeChart";
	rename -uid "B2748FBD-794A-35E4-9FBA-99957A83D94C";
	setAttr ".re" -type "float2" 273 273 ;
createNode ramp -n "TradePainterGessoEdgeGauge";
	rename -uid "5482C0A8-AE4E-5001-00D1-C587FD3D8908";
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
createNode ramp -n "TradePainterGessoCover";
	rename -uid "B7EDB7E9-CD46-156E-BDE9-A1A10F8CEE55";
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
createNode plusMinusAverage -n "TradePainterGessoRaisedCoat";
	rename -uid "A4193FF1-5A41-1940-14F4-94BC27D117B9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGessoRaisedCoat0";
	rename -uid "DA8F9ED9-5E41-C8B2-0D42-F7ABA1691388";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterGessoRaisedCoat1";
	rename -uid "1476DC54-754F-E0BA-D42C-A5B57FDE7481";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterGessoRaisedCoat2";
	rename -uid "C650ED4D-374F-D5EB-C509-A79AC6CC4772";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterGessoRaisedCoat3";
	rename -uid "DC41C920-3943-0E97-4C56-DD959E1C2517";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterGessoGround";
	rename -uid "29D99B80-F242-17E0-2544-D5B5C565DF72";
createNode blendColors -n "TradePainterGessoContact";
	rename -uid "8EF862AF-7F48-DA0D-1B4A-2C9C5B875CBD";
createNode plusMinusAverage -n "TradePainterGessoBearing";
	rename -uid "2FE083DA-A949-B13D-DBF0-96B583F48A44";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGessoBearing0";
	rename -uid "C271BC73-414E-5DD3-EADB-B0AAFD550B09";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterGessoBearing1";
	rename -uid "D8AE4C97-0C4A-FEC7-C965-92B443674B68";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterGessoBearing2";
	rename -uid "88DF86F6-4D40-4FBC-4B9B-E39391719B2E";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterGessoBearing3";
	rename -uid "17F71EDA-8B46-CF8B-1837-ECA1EDEC287D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterGessoProfile";
	rename -uid "108D9152-AB4B-44A4-3BF3-1682BFB76D46";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterGessoProfile0";
	rename -uid "6ABEC012-C44D-F74E-6185-93B0E6A69837";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterGessoProfile1";
	rename -uid "14DFB111-404B-E6C7-4BFF-F8A5D279A1DD";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterGessoProfile2";
	rename -uid "8FE97362-DE47-AD53-078A-9DA84045376A";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterGessoBodyColour";
	rename -uid "B6085235-E04F-9EBE-B1B8-659F02C87F68";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGessoBodyColour0";
	rename -uid "6C7C83FE-2B47-ED13-D84F-91AAE5AF4360";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterGessoBodyColour1";
	rename -uid "B0EE45DB-474E-440E-E981-9D805241313C";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterGessoBodyColour2";
	rename -uid "27B042A7-C34B-6F9C-93DE-1897DEABA3FF";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterGessoBodyColour3";
	rename -uid "7BD3F2BA-4347-F480-AB9B-F6A858A907C5";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterGessoPigment";
	rename -uid "AFD8D316-454E-103C-4149-DE9DF631EF8E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.42869049 0.36130679 0.26225066 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.69387174 0.59720176 0.44520119 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.88792312 0.82278574 0.66538727 ;
createNode ramp -n "TradePainterGessoScatter";
	rename -uid "AAD13737-004C-9571-F068-33946C67CD99";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72100002 0.72100002 0.72100002 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.68308002 0.68308002 0.68308002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.46504 0.46504 0.46504 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.405 0.405 0.405 ;
createNode aiStandardSurface -n "TradePainterGesso";
	rename -uid "5B5B63E1-0241-4737-1BF8-5781DB503A77";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.05 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5169999599456787;
	setAttr ".specular_anisotropy" 0.18999999761581421;
	setAttr ".transmission_depth" 1.05;
	setAttr ".subsurface" 0.041000001132488251;
	setAttr ".subsurface_scale" 0.12;
	setAttr ".coat" 0.045000001788139343;
	setAttr ".coat_roughness" 0.30344000458717346;
	setAttr ".maker" -type "string" "{\"coat\": 0.045, \"composition\": \"Chalk and animal glue on a carved ground\", \"family\": \"Painters and polishers\", \"finish\": \"Polished preparatory white\", \"heightCm\": 15.0, \"key\": \"PainterGesso\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Gesso\", \"palette\": [\"afa28c\", \"d9cbb2\", \"f2ead5\"], \"reliefCm\": 0.028, \"roughMax\": 0.721, \"roughMin\": 0.405, \"source\": \"Gesso\", \"specularAnisotropy\": 0.19, \"specularIOR\": 1.517, \"structure\": \"Sanded strata with pinholes\", \"subsurface\": 0.041, \"thicknessCm\": 1.05, \"tools\": [\"swell6x3\", \"curl14@38~.057\", \"pore23x35\", \"file154@26\", \"frost273\"], \"transmission\": 0.0, \"widthCm\": 11.0}";
createNode bump2d -n "TradePainterGessoStrike";
	rename -uid "5A0AA52F-A142-352D-0708-CF818C4D0229";
	setAttr ".bd" 0.028000000864267349;
createNode shadingEngine -n "TradePainterGessoSG";
	rename -uid "B34009CD-5A48-9CC6-085E-1E86BE63E689";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "90654F43-6448-358A-9459-7D833FC9DBF1";
createNode polyCube -n "polyCube18";
	rename -uid "CBBA8261-F744-3BDA-3351-F9AF5825CC7A";
	setAttr ".w" 11;
	setAttr ".h" 1.05;
	setAttr ".d" 15;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterGessoReading";
	rename -uid "8947F1B8-2340-0D82-A0A7-F1BFE6063953";
	setAttr ".i1" -type "float3" 0.52455127 0.59568298 1 ;
createNode fractal -n "TradePainterMarbledPaintBody";
	rename -uid "0F764ED6-7841-6CE3-AE15-FB928D10EEA2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterMarbledPaintBodyChart";
	rename -uid "4A3DF491-AE40-37DC-0297-D69709FF59FD";
	setAttr ".re" -type "float2" 2 3 ;
createNode ramp -n "TradePainterMarbledPaintBodyGauge";
	rename -uid "9AB15A7F-9441-E253-BB47-51910F970291";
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
createNode fractal -n "TradePainterMarbledPaintProcess";
	rename -uid "24CD2820-9647-5039-140C-CEA1112562DE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterMarbledPaintProcessChart";
	rename -uid "2D54BF1E-244D-473D-E312-F9A01C782E5D";
	setAttr ".re" -type "float2" 11 2 ;
	setAttr ".r" 24.000000000000004;
createNode ramp -n "TradePainterMarbledPaintProcessGauge";
	rename -uid "1B1E68FB-7340-544E-6B25-E8AB3CE7A4A1";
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
createNode fractal -n "TradePainterMarbledPaintInclusion";
	rename -uid "22ACF899-D24C-B558-3F61-D2AA3903574A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterMarbledPaintInclusionChart";
	rename -uid "04493F31-4A42-742D-09B7-EFA554AEB60F";
	setAttr ".re" -type "float2" 7 12 ;
	setAttr ".r" -42;
createNode ramp -n "TradePainterMarbledPaintInclusionGauge";
	rename -uid "1E76B4E7-A749-955F-CF75-7B9F41FA2205";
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
createNode fractal -n "TradePainterMarbledPaintGrain";
	rename -uid "8F9A9CBE-6C40-55CF-AF63-908E75B2C4AB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterMarbledPaintGrainChart";
	rename -uid "A998A922-D545-CE5C-0E8F-A290571E320A";
	setAttr ".re" -type "float2" 96 17 ;
	setAttr ".r" 27;
createNode ramp -n "TradePainterMarbledPaintGrainGauge";
	rename -uid "5A7231C7-7E46-BD7E-6200-71BF19F7FE70";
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
createNode fractal -n "TradePainterMarbledPaintEdge";
	rename -uid "5D7FF0B7-AB42-3FFF-9EF0-F9A884F7BEFC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterMarbledPaintEdgeChart";
	rename -uid "319B47BC-2343-028B-405A-AA9AE2274F58";
	setAttr ".re" -type "float2" 361 361 ;
createNode ramp -n "TradePainterMarbledPaintEdgeGauge";
	rename -uid "E6C568AD-DF41-C2A1-C874-B89A493B9367";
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
createNode blendColors -n "TradePainterMarbledPaintCarry";
	rename -uid "FFB13FD1-EA40-4EC8-685A-19B4ACDECF81";
createNode plusMinusAverage -n "TradePainterMarbledPaintBristles";
	rename -uid "2DC8EBA2-0144-62C4-A969-6D800F45DEE6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterMarbledPaintBristles0";
	rename -uid "65DB017A-0A48-45FA-F784-669D19C18498";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterMarbledPaintBristles1";
	rename -uid "34AE4037-0F40-D925-2DB4-578A4330A0B0";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterMarbledPaintBristles2";
	rename -uid "9041EB91-234A-1078-CA0B-CB8F4C280A54";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterMarbledPaintGlaze";
	rename -uid "02EB4A0C-F24D-23A2-DED6-B5BC41663887";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterMarbledPaintGlaze0";
	rename -uid "1B3C3211-6F4B-1583-F5F6-08B75BEBD564";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterMarbledPaintGlaze1";
	rename -uid "22421053-E844-3407-E71B-2695FA40E6B0";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterMarbledPaintContact";
	rename -uid "A5DB8D27-5541-609B-8DA3-518FF9A7851B";
createNode plusMinusAverage -n "TradePainterMarbledPaintBearing";
	rename -uid "26BD0F30-9D41-BF9F-A0C3-5693537435A0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterMarbledPaintBearing0";
	rename -uid "A71015E3-BF4C-1477-93C8-3F8A4DEE6A86";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterMarbledPaintBearing1";
	rename -uid "FC8EE5F6-B341-4475-52A4-4C98518D88FB";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterMarbledPaintBearing2";
	rename -uid "E51A51DC-D849-87E3-FCC2-E1AD12A2AECE";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterMarbledPaintBearing3";
	rename -uid "D9FB71ED-DE42-6284-AF82-1CA10D384F76";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterMarbledPaintProfile";
	rename -uid "DCF7F202-3B4B-A704-68C8-7AB392059016";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterMarbledPaintProfile0";
	rename -uid "12C8B94F-A64B-D73F-31A9-089F739C209D";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterMarbledPaintProfile1";
	rename -uid "E55F1871-034D-10E3-7235-429992771E4E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterMarbledPaintProfile2";
	rename -uid "F61751CE-874B-6B1D-6B32-14ABB2C23E70";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterMarbledPaintBodyColour";
	rename -uid "20808FB3-1B40-EA89-7DAB-A293889E05BF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterMarbledPaintBodyColour0";
	rename -uid "194C12BB-7748-60E6-27D2-63892E3FA182";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterMarbledPaintBodyColour1";
	rename -uid "1F4B0204-704F-56A0-CA0E-CCBA6F70E428";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterMarbledPaintBodyColour2";
	rename -uid "6ABC3C3D-2E42-7874-0DF7-FB8637CC86A2";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterMarbledPaintBodyColour3";
	rename -uid "3A63BE74-6440-B71D-04BE-628A3780809B";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterMarbledPaintPigment";
	rename -uid "1A23C26A-BE47-B367-467B-808D08E21E6C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.015996294 0.036889449 0.034339808 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.048171826 0.11953843 0.090841711 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.37626213 0.41254261 0.27467731 ;
createNode ramp -n "TradePainterMarbledPaintScatter";
	rename -uid "BAA88E75-C14E-E485-3706-D68D09361E82";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.336 0.336 0.336 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.31308001 0.31308001 0.31308001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.18129 0.18129 0.18129 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.145 0.145 0.145 ;
createNode aiStandardSurface -n "TradePainterMarbledPaint";
	rename -uid "C1C6A483-7D40-6AB3-91DD-108E90C73A35";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 34 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 36 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 2.5 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5260000228881836;
	setAttr ".specular_anisotropy" 0.16500000655651093;
	setAttr ".transmission_depth" 2.5;
	setAttr ".coat" 0.72000002861022949;
	setAttr ".coat_roughness" 0.11953999847173691;
	setAttr ".maker" -type "string" "{\"coat\": 0.72, \"composition\": \"Transparent coloured scumbles on a pale oil ground\", \"family\": \"Painters and polishers\", \"finish\": \"Feather drawn and softened\", \"heightCm\": 36.0, \"key\": \"PainterMarbledPaint\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Marbled paint\", \"palette\": [\"223634\", \"3e6155\", \"a5ac8f\"], \"reliefCm\": 0.009, \"roughMax\": 0.336, \"roughMin\": 0.145, \"source\": \"Marbled paint\", \"specularAnisotropy\": 0.165, \"specularIOR\": 1.526, \"structure\": \"Broken diagonal veins below clear glaze\", \"subsurface\": 0.0, \"thicknessCm\": 2.5, \"tools\": [\"rind2x3\", \"vein11x2@24\", \"cord7x12@-42\", \"vein96x17@27\", \"dust361\"], \"transmission\": 0.0, \"widthCm\": 34.0}";
createNode bump2d -n "TradePainterMarbledPaintStrike";
	rename -uid "93400AC8-E449-D068-F633-DD95684E27D0";
	setAttr ".bd" 0.008999999612569809;
createNode shadingEngine -n "TradePainterMarbledPaintSG";
	rename -uid "B31E77D7-4E4A-F905-9B87-12B36143D9BB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "7D797637-054E-D6FF-B165-1C989084FA97";
createNode polyCube -n "polyCube19";
	rename -uid "F3196073-0944-6117-F887-FAB90DD8753C";
	setAttr ".w" 34;
	setAttr ".h" 2.5;
	setAttr ".d" 36;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterMarbledPaintReading";
	rename -uid "B699FA53-DE4E-530F-0FE3-9CBB8A219EF0";
	setAttr ".i1" -type "float3" 0.45683718 0.271925 1 ;
createNode ramp -n "TradePainterGrainedPaintBody";
	rename -uid "4FD16ACE-2348-2874-286A-87B8BDA6D622";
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
createNode place2dTexture -n "TradePainterGrainedPaintBodyLayout";
	rename -uid "94437F3D-ED47-CE73-D927-7B9C061E785B";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".n" -type "float2" 0.079000004 0.057670001 ;
createNode ramp -n "TradePainterGrainedPaintProcess";
	rename -uid "4BA8D3C3-C443-D136-07D7-F7A3C3B6C4E5";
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
createNode place2dTexture -n "TradePainterGrainedPaintProcessLayout";
	rename -uid "EAEDFDBE-7D40-25A0-1743-E7AD3712D5BE";
	setAttr ".re" -type "float2" 17 1 ;
	setAttr ".n" -type "float2" 0.044 0.032120001 ;
createNode ramp -n "TradePainterGrainedPaintInclusion";
	rename -uid "873BDF53-7E4F-7491-DBEB-A19395820493";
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
createNode place2dTexture -n "TradePainterGrainedPaintInclusionLayout";
	rename -uid "8231234E-1B42-2280-A487-818AA872808C";
	setAttr ".re" -type "float2" 9 1 ;
	setAttr ".r" 53;
	setAttr ".n" -type "float2" 0.057999998 0.042339999 ;
createNode ramp -n "TradePainterGrainedPaintGrain";
	rename -uid "0614D181-E046-41F2-AEC9-6DA336EB6B07";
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
createNode place2dTexture -n "TradePainterGrainedPaintGrainLayout";
	rename -uid "DDC70227-5F48-9DDD-C2ED-52B1F3388189";
	setAttr ".re" -type "float2" 164 1 ;
	setAttr ".n" -type "float2" 0.022 0.01606 ;
createNode fractal -n "TradePainterGrainedPaintEdge";
	rename -uid "A24EB27D-AC4E-F168-0655-0099084F7568";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGrainedPaintEdgeChart";
	rename -uid "B91A565D-1F42-88FD-DD24-09B9C771F045";
	setAttr ".re" -type "float2" 372 73 ;
createNode ramp -n "TradePainterGrainedPaintEdgeGauge";
	rename -uid "830322F5-2647-2677-403A-A6B1210AEA2D";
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
createNode blendColors -n "TradePainterGrainedPaintCarry";
	rename -uid "97680994-EC48-AA0B-C993-1E983819A324";
createNode plusMinusAverage -n "TradePainterGrainedPaintBristles";
	rename -uid "86039A9B-1842-288A-CD03-6E813DF56987";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterGrainedPaintBristles0";
	rename -uid "FFA8271F-8C43-D7A1-06FC-579CEC7793E6";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterGrainedPaintBristles1";
	rename -uid "2712C446-524F-8693-35D0-B8B5C6EC9E48";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterGrainedPaintBristles2";
	rename -uid "DE69A681-1E40-EB8E-9E18-C2AF76DC0161";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterGrainedPaintGlaze";
	rename -uid "C02E45C6-E14F-034D-3F1D-55B9A18FE219";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterGrainedPaintGlaze0";
	rename -uid "10B59ACD-4E45-BFDF-4A7D-25BE379B7FE4";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterGrainedPaintGlaze1";
	rename -uid "0FA58F69-0C4F-7BE0-36C6-70957CE31263";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterGrainedPaintContact";
	rename -uid "3661231A-B849-9544-8DE7-B0AC9BBC018F";
createNode plusMinusAverage -n "TradePainterGrainedPaintBearing";
	rename -uid "3D302D77-904E-7591-1E25-1D9AB9EDB950";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGrainedPaintBearing0";
	rename -uid "0CDB60F2-FB4F-0E6A-4319-B7B6B4FF317C";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterGrainedPaintBearing1";
	rename -uid "A8CBFFC6-8943-34B0-9E9E-F4A6218070CE";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterGrainedPaintBearing2";
	rename -uid "4BCE99A7-B44F-048F-A58B-ACA8CB066E1F";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterGrainedPaintBearing3";
	rename -uid "42E5FF43-0D44-58EB-C1EE-6CBD735E77A4";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterGrainedPaintProfile";
	rename -uid "9BE6E298-B94C-55F9-56CD-27819473195B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterGrainedPaintProfile0";
	rename -uid "294B13C0-6245-5D54-5BE9-88B5D7E90CAE";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterGrainedPaintProfile1";
	rename -uid "5A329B70-3B42-A703-6AA3-D58EC2EBC725";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterGrainedPaintProfile2";
	rename -uid "E6EBC625-DD45-C278-CBE2-18914219393F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterGrainedPaintBodyColour";
	rename -uid "1AA448C1-6844-15C7-4D1A-08B01D6D225C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGrainedPaintBodyColour0";
	rename -uid "7CF6E61E-7544-5A44-28DE-E481B69765AD";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterGrainedPaintBodyColour1";
	rename -uid "8193CB48-5D4A-DD1A-4202-F297863CC15E";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterGrainedPaintBodyColour2";
	rename -uid "2A5B8860-2141-5D40-C9AB-2C827594068A";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterGrainedPaintBodyColour3";
	rename -uid "4E2BEBC6-EF43-D4CB-A19E-EB8F7AEDEAAE";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterGrainedPaintPigment";
	rename -uid "9D28F06D-E840-52BF-4475-6EA52D3F1B02";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.033104766 0.0080231931 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.46207699 0.16202937 0.030713445 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.38132602 0.10461649 ;
createNode ramp -n "TradePainterGrainedPaintScatter";
	rename -uid "48A6DD95-F148-8272-15A3-77BCEC50B52C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.32600001 0.32600001 0.32600001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.30355999 0.30355999 0.30355999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.17453 0.17453 0.17453 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.139 0.139 0.139 ;
createNode aiStandardSurface -n "TradePainterGrainedPaint";
	rename -uid "D92C780C-E24E-9165-43A6-F3B0F9B6DA8C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 26 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 36 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.91 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.43000000715255737;
	setAttr ".transmission_depth" 1.91;
	setAttr ".coat" 0.69099998474121094;
	setAttr ".coat_roughness" 0.11513999849557877;
	setAttr ".maker" -type "string" "{\"coat\": 0.691, \"composition\": \"Pigmented glaze on an opaque ochre ground\", \"family\": \"Painters and polishers\", \"finish\": \"Softened oak imitation under varnish\", \"heightCm\": 36.0, \"key\": \"PainterGrainedPaint\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Grained paint\", \"palette\": [\"643316\", \"b57031\", \"d9a65b\"], \"reliefCm\": 0.017, \"roughMax\": 0.326, \"roughMin\": 0.139, \"source\": \"Grained paint\", \"specularAnisotropy\": 0.43, \"specularIOR\": 1.518, \"structure\": \"Comb breaks and crossed heartwood figure\", \"subsurface\": 0.0, \"thicknessCm\": 1.91, \"tools\": [\"eye2x1~.079\", \"comb17~.044\", \"lap9@53~.058\", \"hatch164~.022\", \"pore372x73\"], \"transmission\": 0.0, \"widthCm\": 26.0}";
createNode bump2d -n "TradePainterGrainedPaintStrike";
	rename -uid "D97FA419-3A48-5B5E-4264-50BC24D03F79";
	setAttr ".bd" 0.017000000923871994;
createNode shadingEngine -n "TradePainterGrainedPaintSG";
	rename -uid "43E148B7-B84E-022B-AC72-BFB507712722";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "AC208E81-EE4A-9A43-86CA-80B66A2B1426";
createNode polyCube -n "polyCube20";
	rename -uid "8DE7E12F-134B-4967-7EF6-ABBA1A62EE19";
	setAttr ".w" 26;
	setAttr ".h" 1.91;
	setAttr ".d" 36;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterGrainedPaintReading";
	rename -uid "64205A52-9B4A-B27F-65FE-07BECDE04C64";
	setAttr ".i1" -type "float3" 0.50513291 0.24024022 1 ;
createNode ramp -n "TradePainterBronzingPaintBody";
	rename -uid "D09B557B-DB40-4FF2-6412-A7BD2789DE06";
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
createNode place2dTexture -n "TradePainterBronzingPaintBodyLayout";
	rename -uid "3A200413-374E-2B75-DCD4-388907402090";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".n" -type "float2" 0.017999999 0.01314 ;
createNode fractal -n "TradePainterBronzingPaintProcess";
	rename -uid "1FB9A6EB-9641-9082-A82F-938F69251D7B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBronzingPaintProcessChart";
	rename -uid "A8A4FAF5-A245-6FC4-E179-1CB747B1682F";
	setAttr ".re" -type "float2" 14 3 ;
createNode ramp -n "TradePainterBronzingPaintProcessGauge";
	rename -uid "87430623-D548-FFB9-93EE-7D9C8B1B387B";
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
createNode fractal -n "TradePainterBronzingPaintInclusion";
	rename -uid "9485C475-B24F-3627-A4AB-6683350D44D6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBronzingPaintInclusionChart";
	rename -uid "F3011A6C-2348-1182-F5E3-ABB3A6C9794C";
	setAttr ".re" -type "float2" 34 12 ;
createNode ramp -n "TradePainterBronzingPaintInclusionGauge";
	rename -uid "2F555526-2641-FCA4-1F81-E48C91C2E622";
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
createNode ramp -n "TradePainterBronzingPaintGrain";
	rename -uid "772D304C-694C-48D0-41AE-CCB529F791D8";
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
createNode place2dTexture -n "TradePainterBronzingPaintGrainLayout";
	rename -uid "AD8F954A-F743-C891-14F0-1C9AC3B86781";
	setAttr ".re" -type "float2" 128 1 ;
	setAttr ".n" -type "float2" 0.0070000002 0.0051099998 ;
createNode fractal -n "TradePainterBronzingPaintEdge";
	rename -uid "DD419F79-FB4C-0DEF-A200-F2897CA57889";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBronzingPaintEdgeChart";
	rename -uid "26771B4A-6D4C-60C9-66AF-C59B3F106A92";
	setAttr ".re" -type "float2" 278 157 ;
createNode ramp -n "TradePainterBronzingPaintEdgeGauge";
	rename -uid "EDAB9DDB-2D40-9CDF-4673-9888D45E5700";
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
createNode ramp -n "TradePainterBronzingPaintPlatelet";
	rename -uid "94388213-CE47-A5A3-7F2C-D89C73463B6D";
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
createNode blendColors -n "TradePainterBronzingPaintFlakes";
	rename -uid "138FFEF6-164A-7AEA-2C1A-BC97CA7DF73B";
createNode plusMinusAverage -n "TradePainterBronzingPaintSpecimen";
	rename -uid "DA5439F9-8846-CBF9-ED6A-D69F6599B27F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBronzingPaintSpecimen0";
	rename -uid "03370565-2B4B-4993-3FA8-5E9CAF2299C5";
	setAttr ".i2" 0.55;
createNode multDL -n "TradePainterBronzingPaintSpecimen1";
	rename -uid "98B43A37-504E-77BC-758E-F59CC9EFA3E5";
	setAttr ".i2" 0.2;
createNode multDL -n "TradePainterBronzingPaintSpecimen2";
	rename -uid "69807AC3-5943-359B-CDEB-8CAD3CBEA17C";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterBronzingPaintContact";
	rename -uid "A5E8DD93-0A45-6C17-E6D3-F898D57F19E0";
createNode plusMinusAverage -n "TradePainterBronzingPaintBearing";
	rename -uid "7497A0F5-BD47-0087-617A-008023E5A4F8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBronzingPaintBearing0";
	rename -uid "E9098F52-B84B-03DA-ADD4-B880CBE61E7D";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterBronzingPaintBearing1";
	rename -uid "3D325391-EC4D-7FBD-04EA-8DBFFC6FA6F5";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterBronzingPaintBearing2";
	rename -uid "19D2D40F-984E-6155-71A9-149A4350E0E2";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterBronzingPaintBearing3";
	rename -uid "505BF8D8-694E-159D-2888-2DA365D7E6D4";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterBronzingPaintProfile";
	rename -uid "2FAACB50-E740-8C0A-CE91-5987A4C60093";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBronzingPaintProfile0";
	rename -uid "87695F8B-8648-127E-4D5C-89A85EA1AC2A";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterBronzingPaintProfile1";
	rename -uid "7A4A4771-334E-C434-1257-F08174C07952";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterBronzingPaintProfile2";
	rename -uid "6609EA22-E34D-3D6A-B3F8-6ABC6E6421B7";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterBronzingPaintBodyColour";
	rename -uid "430751DC-D34B-6801-34B6-AABEA1163DF2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBronzingPaintBodyColour0";
	rename -uid "EAF2F80B-4A4F-01BA-BF2C-47952D628988";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterBronzingPaintBodyColour1";
	rename -uid "7350F7C5-444F-CE49-DCE7-9F875BF26918";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterBronzingPaintBodyColour2";
	rename -uid "901C9E91-494F-ACF2-7C4A-4DB7E13F8F71";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterBronzingPaintBodyColour3";
	rename -uid "9033E9C5-D541-9FE2-9A13-6380EE91BC30";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterBronzingPaintPigment";
	rename -uid "8EBC16C0-D54E-8FC0-DAF3-14B326D3DFD3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.031896032 0.010960094 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.33245152 0.13013647 0.022173885 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.67244315 0.3712377 0.082282707 ;
createNode ramp -n "TradePainterBronzingPaintScatter";
	rename -uid "A30FBD09-A844-116B-4C88-71BFAF4C3D47";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.54100001 0.54100001 0.54100001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.50247997 0.50247997 0.50247997 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.28099 0.28099 0.28099 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
createNode aiStandardSurface -n "TradePainterBronzingPaint";
	rename -uid "3CB92AAA-3643-736C-6F62-3E9062ED08A8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.01 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5199999809265137;
	setAttr ".specular_anisotropy" 0.27000001072883606;
	setAttr ".metalness" 0.63499999046325684;
	setAttr ".transmission_depth" 1.01;
	setAttr ".coat" 0.24699999392032623;
	setAttr ".coat_roughness" 0.18573999404907227;
	setAttr ".maker" -type "string" "{\"coat\": 0.247, \"composition\": \"Copper alloy powder in oil size\", \"family\": \"Painters and polishers\", \"finish\": \"Satin metallic glaze\", \"heightCm\": 14.0, \"key\": \"PainterBronzingPaint\", \"metalness\": 0.635, \"method\": \"flake\", \"name\": \"Bronzing paint\", \"palette\": [\"51321b\", \"9c6529\", \"d6a451\"], \"reliefCm\": 0.018, \"roughMax\": 0.541, \"roughMin\": 0.22, \"source\": \"Bronzing paint\", \"specularAnisotropy\": 0.27, \"specularIOR\": 1.52, \"structure\": \"Platelets aligned with the brush\", \"subsurface\": 0.0, \"thicknessCm\": 1.01, \"tools\": [\"lap5~.018\", \"cord14x3\", \"scale34x12\", \"file128~.007\", \"fleck278x157\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradePainterBronzingPaintStrike";
	rename -uid "4F3A7DD2-0344-2016-1F5A-C8ADF4D8A9F5";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "TradePainterBronzingPaintSG";
	rename -uid "AA2E9116-8A4C-6300-CBBB-5DB805F570C1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "1FE2887F-E249-7029-CF5E-4E8B51A96873";
createNode polyCube -n "polyCube21";
	rename -uid "20B51F61-D241-35E4-863B-15B30EFCFBF5";
	setAttr ".w" 9;
	setAttr ".h" 1.01;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterBronzingPaintReading";
	rename -uid "FDEC2FA3-BE43-C0D7-781F-B6A89B8CCA29";
	setAttr ".i1" -type "float3" 0.67139947 0.27919951 1 ;
createNode ramp -n "TradePainterGlaziersPuttyBody";
	rename -uid "635EF15F-F545-C1DB-0429-FEB23C86195F";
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
createNode place2dTexture -n "TradePainterGlaziersPuttyBodyLayout";
	rename -uid "521A6BDD-C943-1640-58EB-58866F4D47F0";
createNode ramp -n "TradePainterGlaziersPuttyProcess";
	rename -uid "93FA8A38-0C4A-FCFE-AEB5-BBA2FC31F1FB";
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
createNode place2dTexture -n "TradePainterGlaziersPuttyProcessLayout";
	rename -uid "7FFF0355-5E4F-3DC1-6C07-96BD711E4FB2";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".n" -type "float2" 0.030999999 0.02263 ;
createNode fractal -n "TradePainterGlaziersPuttyInclusion";
	rename -uid "DDB6FBB8-B94D-37B9-07A1-D88E22098BA9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGlaziersPuttyInclusionChart";
	rename -uid "F6E96C04-0344-710C-F9A6-B6830010B086";
	setAttr ".re" -type "float2" 9 29 ;
createNode ramp -n "TradePainterGlaziersPuttyInclusionGauge";
	rename -uid "9C412087-664D-C3AD-B103-789055CBC9BD";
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
createNode ramp -n "TradePainterGlaziersPuttyGrain";
	rename -uid "EEEFB4AC-264C-1E1C-640C-B9AE0215E9E4";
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
createNode place2dTexture -n "TradePainterGlaziersPuttyGrainLayout";
	rename -uid "7A60E88C-704D-F1EF-D2D3-B3A5321DC0C0";
	setAttr ".re" -type "float2" 81 1 ;
	setAttr ".n" -type "float2" 0.014 0.01022 ;
createNode fractal -n "TradePainterGlaziersPuttyEdge";
	rename -uid "6DC4131F-0A44-147D-1636-D0AB91E86542";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterGlaziersPuttyEdgeChart";
	rename -uid "981387C8-5440-6DEE-8E11-3788EAB2B5FB";
	setAttr ".re" -type "float2" 120 341 ;
createNode ramp -n "TradePainterGlaziersPuttyEdgeGauge";
	rename -uid "96B78FDD-5D42-4436-BD57-FE976A55ADA5";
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
createNode ramp -n "TradePainterGlaziersPuttyPress";
	rename -uid "739B362E-BF47-EC87-BAA5-B0980DCFFAAD";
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
createNode plusMinusAverage -n "TradePainterGlaziersPuttyImpression";
	rename -uid "B295A9B4-634A-EE7F-3E81-2593E90E2A6E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterGlaziersPuttyImpression0";
	rename -uid "9EEFF369-CD42-B9C4-21F0-A6ADF93BEC42";
	setAttr ".i2" 0.73;
createNode multDL -n "TradePainterGlaziersPuttyImpression1";
	rename -uid "B66099CA-2B42-79D4-6A9C-F983F98312D7";
	setAttr ".i2" 0.19;
createNode multDL -n "TradePainterGlaziersPuttyImpression2";
	rename -uid "8D688B7E-5641-7D03-8FFF-AA810FF3E9E0";
	setAttr ".i2" 0.08;
createNode blendColors -n "TradePainterGlaziersPuttyVent";
	rename -uid "F9A739BC-C14F-D319-C276-6A956D21FCD8";
createNode blendColors -n "TradePainterGlaziersPuttyContact";
	rename -uid "83A9F2D8-7347-126D-9DC1-65BE672396FE";
createNode plusMinusAverage -n "TradePainterGlaziersPuttyBearing";
	rename -uid "6681B186-0642-28F3-B9D9-7EBAA03E60BD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGlaziersPuttyBearing0";
	rename -uid "D296B551-EC47-7057-36BA-738A8B9DA3CA";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterGlaziersPuttyBearing1";
	rename -uid "89339CA2-E04D-4BB3-B799-E986085367F3";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterGlaziersPuttyBearing2";
	rename -uid "C74D1B2F-B04A-97AF-BA69-E08D44354B25";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterGlaziersPuttyBearing3";
	rename -uid "373CE13A-8E4A-3EB8-E13F-008CA0940C14";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterGlaziersPuttyProfile";
	rename -uid "0D4B8996-1E4B-1081-F881-CB8917592F9C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterGlaziersPuttyProfile0";
	rename -uid "02004BE1-0C44-F0C7-BF6A-94A1C7C31BA0";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterGlaziersPuttyProfile1";
	rename -uid "2715B4F4-2E41-198C-C0BC-C0B13288DFB9";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterGlaziersPuttyProfile2";
	rename -uid "661C0464-1446-8476-287A-9AAEBBA5C429";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterGlaziersPuttyBodyColour";
	rename -uid "CD560737-6E47-63FB-FD59-4DB648980D71";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterGlaziersPuttyBodyColour0";
	rename -uid "E6A0D239-6748-4BD9-FCF3-2D8D5CAFBDB6";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterGlaziersPuttyBodyColour1";
	rename -uid "8BB02A54-4045-77E3-6775-8AB21C25885F";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterGlaziersPuttyBodyColour2";
	rename -uid "B7DADF8A-8B4C-402D-7932-7296A7B653A3";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterGlaziersPuttyBodyColour3";
	rename -uid "157D73F7-B648-45D4-87DA-C3BCAC08481F";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterGlaziersPuttyPigment";
	rename -uid "A50FAF4C-9F4B-5AB8-D188-84B7A175950B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.2663556 0.2158605 0.14702727 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.53947949 0.43965718 0.30946892 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.7529422 0.66538727 0.48514995 ;
createNode ramp -n "TradePainterGlaziersPuttyScatter";
	rename -uid "F2462D6B-7C44-7877-FFCA-4E86D542A5EE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.72399998 0.72399998 0.72399998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.68356001 0.68356001 0.68356001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.45102999 0.45102999 0.45102999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.38699999 0.38699999 0.38699999 ;
createNode aiStandardSurface -n "TradePainterGlaziersPutty";
	rename -uid "D2FC2474-314B-8A0E-AFC0-DF98FF38BFC8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.85 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.4919999837875366;
	setAttr ".specular_anisotropy" 0.4699999988079071;
	setAttr ".transmission_depth" 0.85;
	setAttr ".coat" 0.075999997556209564;
	setAttr ".coat_roughness" 0.29486000537872314;
	setAttr ".maker" -type "string" "{\"coat\": 0.076, \"composition\": \"Chalk and linseed oil bedding\", \"family\": \"Painters and polishers\", \"finish\": \"Soft bevel with compressed edge\", \"heightCm\": 19.0, \"key\": \"PainterGlaziersPutty\", \"metalness\": 0.0, \"method\": \"stamp\", \"name\": \"Glazier\\u2019s putty\", \"palette\": [\"8d806b\", \"c2b197\", \"e1d5b9\"], \"reliefCm\": 0.231, \"roughMax\": 0.724, \"roughMin\": 0.387, \"source\": \"Glazier\\u2019s putty\", \"specularAnisotropy\": 0.47, \"specularIOR\": 1.492, \"structure\": \"Knife-dressed putty fillet with dragged cavities\", \"subsurface\": 0.0, \"thicknessCm\": 0.85, \"tools\": [\"tooth1\", \"fold3~.031\", \"pore9x29\", \"slot81~.014\", \"dust120x341\"], \"transmission\": 0.0, \"widthCm\": 3.7}";
createNode bump2d -n "TradePainterGlaziersPuttyStrike";
	rename -uid "898BF370-9F43-7EF7-7B29-F8ABB450200D";
	setAttr ".bd" 0.23100000619888306;
createNode shadingEngine -n "TradePainterGlaziersPuttySG";
	rename -uid "64C86E5D-7941-4452-C2DC-0E992B4B1B9A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "1A8A8737-A646-3998-8E74-A6B2A735A068";
createNode polyCube -n "polyCube22";
	rename -uid "F3F98EB6-4649-6079-A239-9CAB3F1181EA";
	setAttr ".w" 3.7;
	setAttr ".h" 0.85;
	setAttr ".d" 19;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterGlaziersPuttyReading";
	rename -uid "EF69B95A-7A45-B27D-5D47-16BD6C4CC0CB";
	setAttr ".i1" -type "float3" 0.27957016 0.66213465 1 ;
createNode ramp -n "TradePainterOilclothVarnishBody";
	rename -uid "4F822ACF-A146-D619-EA42-9EA3321DC383";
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
createNode place2dTexture -n "TradePainterOilclothVarnishBodyLayout";
	rename -uid "E0CB912B-1B4A-4ABB-F814-FAA3188D96AF";
	setAttr ".re" -type "float2" 4 1 ;
	setAttr ".r" 38;
createNode ramp -n "TradePainterOilclothVarnishProcess";
	rename -uid "6E0920CE-6647-47DA-EC4A-2B94EF20C45C";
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
createNode place2dTexture -n "TradePainterOilclothVarnishProcessLayout";
	rename -uid "7D7BD36D-574C-2EE1-E349-C48311550F6B";
	setAttr ".re" -type "float2" 22 1 ;
createNode ramp -n "TradePainterOilclothVarnishInclusion";
	rename -uid "B96D4086-7844-148F-B3B2-DDBDE9D615C0";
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
createNode place2dTexture -n "TradePainterOilclothVarnishInclusionLayout";
	rename -uid "1725EE98-5945-9BEB-6F1B-688670B62482";
	setAttr ".re" -type "float2" 20 1 ;
	setAttr ".r" 90;
createNode ramp -n "TradePainterOilclothVarnishGrain";
	rename -uid "C19A73A9-DE40-CCE4-8862-0588EC1E2271";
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
createNode place2dTexture -n "TradePainterOilclothVarnishGrainLayout";
	rename -uid "ECA185A3-3545-84DF-0B66-93AFEE4A5C41";
	setAttr ".re" -type "float2" 92 1 ;
	setAttr ".n" -type "float2" 0.0060000001 0.0043799998 ;
createNode ramp -n "TradePainterOilclothVarnishEdge";
	rename -uid "84ED6B12-424F-B62A-1632-D0B42D2E7BD7";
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
createNode place2dTexture -n "TradePainterOilclothVarnishEdgeLayout";
	rename -uid "BF30E2C0-664B-3D1B-9178-78A3D12F8A81";
	setAttr ".re" -type "float2" 137 1 ;
	setAttr ".r" 90;
	setAttr ".n" -type "float2" 0.0080000004 0.0058400002 ;
createNode ramp -n "TradePainterOilclothVarnishCover";
	rename -uid "BC867323-5146-0A28-A64B-A7AEB41476AC";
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
createNode plusMinusAverage -n "TradePainterOilclothVarnishRaisedCoat";
	rename -uid "EBEBA81A-804C-3CCA-74B7-7F88C1E40510";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterOilclothVarnishRaisedCoat0";
	rename -uid "7A5A059A-D84A-24E9-02ED-ADA801474D29";
	setAttr ".i2" 0.34;
createNode multDL -n "TradePainterOilclothVarnishRaisedCoat1";
	rename -uid "A11CEACF-A241-AA78-16C7-56ACAE0281F2";
	setAttr ".i2" 0.22;
createNode multDL -n "TradePainterOilclothVarnishRaisedCoat2";
	rename -uid "9EF0695D-6B4A-B1FD-1397-428CF0AD48A1";
	setAttr ".i2" 0.32;
createNode multDL -n "TradePainterOilclothVarnishRaisedCoat3";
	rename -uid "3FC5AE6F-184E-FAE4-7498-FFB2BF79B797";
	setAttr ".i2" 0.12;
createNode blendColors -n "TradePainterOilclothVarnishGround";
	rename -uid "5F896563-E543-9E05-E303-0FAD6261788D";
createNode blendColors -n "TradePainterOilclothVarnishContact";
	rename -uid "1B17AA01-F042-0B8A-AAEE-E5B98D654585";
createNode plusMinusAverage -n "TradePainterOilclothVarnishBearing";
	rename -uid "CA5F277D-034F-CB60-6BE6-F9AC719B3808";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterOilclothVarnishBearing0";
	rename -uid "1C96811B-4846-4AEF-625C-7D8A21E7422F";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterOilclothVarnishBearing1";
	rename -uid "7BF5EC53-B742-A7A5-0BFC-298404582969";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterOilclothVarnishBearing2";
	rename -uid "0DE0CFEB-B44B-2398-231E-B6B3050A7FAD";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterOilclothVarnishBearing3";
	rename -uid "BC8D3B78-5940-DE79-EC35-F4927DAF83B0";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterOilclothVarnishProfile";
	rename -uid "85BE69EE-FB42-302F-4E97-D6B2F45CB038";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterOilclothVarnishProfile0";
	rename -uid "94F67925-FC47-8DD7-B2CA-E68232275719";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterOilclothVarnishProfile1";
	rename -uid "9F885175-EC43-FD15-F4F7-4E80C6BF1B2A";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterOilclothVarnishProfile2";
	rename -uid "C7C443B5-AB4F-D764-B3AF-C396CA72CDB2";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterOilclothVarnishBodyColour";
	rename -uid "C570C444-234D-BFD1-38AF-27B345613E5F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterOilclothVarnishBodyColour0";
	rename -uid "D9F0E693-5448-C4B8-4202-49B459230410";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterOilclothVarnishBodyColour1";
	rename -uid "3681DEF8-7844-0B52-AB09-CA87DB260B90";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterOilclothVarnishBodyColour2";
	rename -uid "F17B80BD-654F-0C18-8E1E-B488CA57E872";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterOilclothVarnishBodyColour3";
	rename -uid "E564177E-AE4D-B5A3-F15B-E5BF44561B34";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterOilclothVarnishPigment";
	rename -uid "0E638A8B-FF45-B05F-677B-618068E53BB7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.030713445 0.02121901 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.28744084 0.086500458 0.046665087 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.50288647 0.27467731 0.14126329 ;
createNode ramp -n "TradePainterOilclothVarnishScatter";
	rename -uid "B42AE4F2-DF4A-2E4F-B692-C697E88E946A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.38800001 0.38800001 0.38800001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.35980001 0.35980001 0.35980001 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19765 0.19765 0.19765 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.153 0.153 0.153 ;
createNode aiStandardSurface -n "TradePainterOilclothVarnish";
	rename -uid "EF05730E-EB4D-532B-1372-B98F71742C7E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.155 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5069999694824219;
	setAttr ".specular_anisotropy" 0.24400000274181366;
	setAttr ".transmission_depth" 0.155;
	setAttr ".coat" 0.62000000476837158;
	setAttr ".coat_roughness" 0.13082000613212585;
	setAttr ".maker" -type "string" "{\"coat\": 0.62, \"composition\": \"Clear finishing oil over printed cloth\", \"family\": \"Painters and polishers\", \"finish\": \"Wiped tough gloss\", \"heightCm\": 12.0, \"key\": \"PainterOilclothVarnish\", \"metalness\": 0.0, \"method\": \"layer\", \"name\": \"Oilcloth varnish\", \"palette\": [\"523128\", \"92533d\", \"bc8f69\"], \"reliefCm\": 0.032, \"roughMax\": 0.388, \"roughMin\": 0.153, \"source\": \"Oilcloth varnish\", \"specularAnisotropy\": 0.244, \"specularIOR\": 1.507, \"structure\": \"Lacquer settling over perpendicular thread crowns\", \"subsurface\": 0.0, \"thicknessCm\": 0.155, \"tools\": [\"roll4@38\", \"rib22\", \"rib20@90\", \"wire92~.006\", \"fold137@90~.008\"], \"transmission\": 0.0, \"widthCm\": 12.0}";
createNode bump2d -n "TradePainterOilclothVarnishStrike";
	rename -uid "7D0790BA-A84C-D7C1-F42B-66B314905EBE";
	setAttr ".bd" 0.032000001519918442;
createNode shadingEngine -n "TradePainterOilclothVarnishSG";
	rename -uid "A97ED921-1540-3873-E96C-E5AE2DA3CED2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "F5CB3F44-B241-D59C-B7D5-658AF1FADE8D";
createNode polyCube -n "polyCube23";
	rename -uid "F7D2B63F-EB4F-B701-7F63-DB8FA65F5FDD";
	setAttr ".w" 12;
	setAttr ".h" 0.155;
	setAttr ".d" 12;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterOilclothVarnishReading";
	rename -uid "60CBDB18-BE4F-8EB0-772C-8DBCCCACDEEA";
	setAttr ".i1" -type "float3" 0.44317907 0.31707019 1 ;
createNode fractal -n "TradePainterBerlinBlackBody";
	rename -uid "3D1A2694-4E41-3CD8-1A32-69AD63AFC02C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBerlinBlackBodyChart";
	rename -uid "E556B246-9C46-A192-3E8B-3898397EF6C3";
	setAttr ".re" -type "float2" 7 5 ;
createNode ramp -n "TradePainterBerlinBlackBodyGauge";
	rename -uid "85C3C717-AF48-3943-27B0-BDA537ABD55E";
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
createNode fractal -n "TradePainterBerlinBlackProcess";
	rename -uid "D79ECBDC-8C46-2AED-C998-CBA933AB14DC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBerlinBlackProcessChart";
	rename -uid "7E947B0D-FB43-F139-8A96-46B3701F8531";
	setAttr ".re" -type "float2" 19 22 ;
createNode ramp -n "TradePainterBerlinBlackProcessGauge";
	rename -uid "4DE3CFAE-9948-C439-40AB-1495640D896B";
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
createNode fractal -n "TradePainterBerlinBlackInclusion";
	rename -uid "8DB6204D-A741-7A68-3F7F-E0875477333F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBerlinBlackInclusionChart";
	rename -uid "945F052C-5043-F3BB-B733-ED9311DF7856";
	setAttr ".re" -type "float2" 33 37 ;
createNode ramp -n "TradePainterBerlinBlackInclusionGauge";
	rename -uid "CE15EED1-614C-A6C1-18A5-4A8892A51B55";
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
createNode fractal -n "TradePainterBerlinBlackGrain";
	rename -uid "B9638CBC-6A4F-CF89-2B90-3C91D724F263";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBerlinBlackGrainChart";
	rename -uid "745E9AC0-4A43-EF61-6FE0-A395FE763C8E";
	setAttr ".re" -type "float2" 169 169 ;
createNode ramp -n "TradePainterBerlinBlackGrainGauge";
	rename -uid "63D0C93B-E742-D000-92CC-C0827D3A3167";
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
createNode fractal -n "TradePainterBerlinBlackEdge";
	rename -uid "7086F863-9649-FDE2-6F58-BDB80BBE7E7C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBerlinBlackEdgeChart";
	rename -uid "E2628334-4C43-81EB-5869-70AE284CB044";
	setAttr ".re" -type "float2" 284 284 ;
createNode ramp -n "TradePainterBerlinBlackEdgeGauge";
	rename -uid "50B6090A-1D44-8312-F469-F39CC0B3A7F9";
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
createNode ramp -n "TradePainterBerlinBlackFrit";
	rename -uid "C0BE26B8-0747-153C-E3CC-25BE132A76D2";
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
createNode plusMinusAverage -n "TradePainterBerlinBlackPool";
	rename -uid "C379A439-194E-E61E-8D3A-A2A6955F4F8A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBerlinBlackPool0";
	rename -uid "D3CEB08A-EA4B-FD34-2EF2-A48B1A59FB39";
	setAttr ".i2" 0.25;
createNode multDL -n "TradePainterBerlinBlackPool1";
	rename -uid "C0F242EE-3F4C-889C-C7E2-50B835C8727A";
	setAttr ".i2" 0.51;
createNode multDL -n "TradePainterBerlinBlackPool2";
	rename -uid "A2D4689B-CA4B-424E-96BA-5B9ACD351847";
	setAttr ".i2" 0.24;
createNode blendColors -n "TradePainterBerlinBlackVitrify";
	rename -uid "8191D0D1-AF48-396B-F4DA-098D21BAF13E";
createNode blendColors -n "TradePainterBerlinBlackContact";
	rename -uid "F7F5806D-624D-59E5-1716-548A2840CAE1";
createNode plusMinusAverage -n "TradePainterBerlinBlackBearing";
	rename -uid "8EF96EAF-E54C-C351-3D6F-3AA1A55C4551";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBerlinBlackBearing0";
	rename -uid "FF56BBE1-E24D-C361-6615-27BAB50914EB";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterBerlinBlackBearing1";
	rename -uid "590A733D-C04E-041C-ED0F-45812EB0CD7F";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterBerlinBlackBearing2";
	rename -uid "E1755302-A749-E9B6-D527-E3BAC91B85EE";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterBerlinBlackBearing3";
	rename -uid "7FA24714-3A42-A85A-D1D8-9086570415A0";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterBerlinBlackProfile";
	rename -uid "8EE42230-9E4B-91C7-5834-9DB88B1F75E8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBerlinBlackProfile0";
	rename -uid "4B692B1A-9044-48EB-2252-CDA9836B41C8";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterBerlinBlackProfile1";
	rename -uid "97A8442F-004B-F386-B69D-B9803EFF7828";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterBerlinBlackProfile2";
	rename -uid "FE18F3C9-CD46-45D1-1F8F-AF8093D2E769";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterBerlinBlackBodyColour";
	rename -uid "E2228E15-334D-675F-E23F-E98718BBF246";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBerlinBlackBodyColour0";
	rename -uid "76635096-EB4F-8F03-8197-C9B987A1956D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterBerlinBlackBodyColour1";
	rename -uid "45FBF395-F246-76E0-58A0-9493C7479AE3";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterBerlinBlackBodyColour2";
	rename -uid "530DA423-B345-BD2A-50D6-5DAA64A8C1C1";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterBerlinBlackBodyColour3";
	rename -uid "E64AB0DB-9544-7F17-44BA-598AEBA979C6";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterBerlinBlackPigment";
	rename -uid "9E0B11A5-144E-5BF0-C0D3-4C8E356CF37F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.001517635 0.001517635 0.0024282159 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.0097212177 0.010329823 0.013702083 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.038204372 0.039546236 0.054480277 ;
createNode ramp -n "TradePainterBerlinBlackScatter";
	rename -uid "418F88B2-0845-4348-71F8-1DB570D34FAF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34099999 0.34099999 0.34099999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.31279999 0.31279999 0.31279999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.15064999 0.15064999 0.15064999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.106 0.106 0.106 ;
createNode aiStandardSurface -n "TradePainterBerlinBlack";
	rename -uid "9734C25F-5C46-4656-B5F6-F5B42C94AEF6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.77 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5360000133514404;
	setAttr ".specular_anisotropy" 0.086999997496604919;
	setAttr ".metalness" 0.090000003576278687;
	setAttr ".transmission_depth" 0.77;
	setAttr ".coat" 0.67699998617172241;
	setAttr ".coat_roughness" 0.10074000060558319;
	setAttr ".maker" -type "string" "{\"coat\": 0.677, \"composition\": \"Heat hardened black lacquer over iron\", \"family\": \"Painters and polishers\", \"finish\": \"Stoved black lustre\", \"heightCm\": 14.0, \"key\": \"PainterBerlinBlack\", \"metalness\": 0.09, \"method\": \"fire\", \"name\": \"Berlin black\", \"palette\": [\"050508\", \"191a1f\", \"373842\"], \"reliefCm\": 0.047, \"roughMax\": 0.341, \"roughMin\": 0.106, \"source\": \"\", \"specularAnisotropy\": 0.087, \"specularIOR\": 1.536, \"structure\": \"Spray stipple on a sand-cast figure\", \"subsurface\": 0.0, \"thicknessCm\": 0.77, \"tools\": [\"rind7x5\", \"pore19x22\", \"blow33x37\", \"dust169\", \"scale284\"], \"transmission\": 0.0, \"widthCm\": 9.0}";
createNode bump2d -n "TradePainterBerlinBlackStrike";
	rename -uid "E4F2A4EA-2B48-EBD8-4F6A-41A8746A60B6";
	setAttr ".bd" 0.046999998390674591;
createNode shadingEngine -n "TradePainterBerlinBlackSG";
	rename -uid "ABCEEF0A-8349-BA38-1747-68A31B85ACF8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "D89C3F43-0A44-B97E-42A5-BFB5647542F4";
createNode polyCube -n "polyCube24";
	rename -uid "CBCB003C-1948-C35F-883B-59A15D737889";
	setAttr ".w" 9;
	setAttr ".h" 0.77;
	setAttr ".d" 14;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterBerlinBlackReading";
	rename -uid "BC832B77-0B42-465D-5266-3C9124B02CB7";
	setAttr ".i1" -type "float3" 0.5927515 0.18850678 1 ;
createNode fractal -n "TradePainterScumbledUmberDadoBody";
	rename -uid "4BB0C467-3F47-1EAD-3417-1A82BA928146";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterScumbledUmberDadoBodyChart";
	rename -uid "397A9C59-E246-C1E8-A4DB-5489661A0EDE";
	setAttr ".re" -type "float2" 5 7 ;
createNode ramp -n "TradePainterScumbledUmberDadoBodyGauge";
	rename -uid "7762B3D4-BD41-7D75-61EE-22998BBCB398";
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
createNode ramp -n "TradePainterScumbledUmberDadoProcess";
	rename -uid "17E5EDF0-A04A-495D-6937-E0BB2A5CEDCF";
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
createNode place2dTexture -n "TradePainterScumbledUmberDadoProcessLayout";
	rename -uid "F7207D91-7E44-FBBC-B38C-D2AB35B35868";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".r" 47;
	setAttr ".n" -type "float2" 0.057 0.041609999 ;
createNode fractal -n "TradePainterScumbledUmberDadoInclusion";
	rename -uid "A6E8D799-2D4C-48A9-077A-23A14C823202";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterScumbledUmberDadoInclusionChart";
	rename -uid "14D32F5E-B944-009F-368E-CD91EF8F48F5";
	setAttr ".re" -type "float2" 23 14 ;
createNode ramp -n "TradePainterScumbledUmberDadoInclusionGauge";
	rename -uid "A6227F89-FA46-72BF-A0D4-35A840857F9B";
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
createNode fractal -n "TradePainterScumbledUmberDadoGrain";
	rename -uid "AE05E85F-8E47-6CD5-52EC-6E8230440898";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterScumbledUmberDadoGrainChart";
	rename -uid "CECE6DF4-D34B-DE39-751E-87BE1A1FBCF8";
	setAttr ".re" -type "float2" 117 141 ;
createNode ramp -n "TradePainterScumbledUmberDadoGrainGauge";
	rename -uid "4A294511-BB43-ADE3-DF60-0DB008D95C2F";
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
createNode ramp -n "TradePainterScumbledUmberDadoEdge";
	rename -uid "B2BD398A-6248-CC8D-D9FC-5CBA305412C0";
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
createNode place2dTexture -n "TradePainterScumbledUmberDadoEdgeLayout";
	rename -uid "9BF1399A-584B-221F-0A0B-0D87B61B9D23";
	setAttr ".re" -type "float2" 256 1 ;
	setAttr ".r" 44;
createNode blendColors -n "TradePainterScumbledUmberDadoCarry";
	rename -uid "7DBDBA16-5D40-94D2-9F9E-AFB5FA6D38D6";
createNode plusMinusAverage -n "TradePainterScumbledUmberDadoBristles";
	rename -uid "DCA2F840-0B47-8FB2-A7C7-ECA7AC2FE086";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterScumbledUmberDadoBristles0";
	rename -uid "02400F31-F64A-C048-6121-15B4C6057B11";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterScumbledUmberDadoBristles1";
	rename -uid "C31A8A3B-DC49-1394-D939-C29E26B14C1D";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterScumbledUmberDadoBristles2";
	rename -uid "6A27AC07-3448-C2FD-AE91-2791FD8B21BF";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterScumbledUmberDadoGlaze";
	rename -uid "B875B91A-C641-F34F-9D53-5395C2D6CE49";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterScumbledUmberDadoGlaze0";
	rename -uid "AD1D4B25-C947-4C55-5E40-07B63ED84B46";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterScumbledUmberDadoGlaze1";
	rename -uid "93B3DA31-5E40-853F-40E1-C295A858472F";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterScumbledUmberDadoContact";
	rename -uid "C761D750-9346-3328-4337-5BB877A094BA";
createNode plusMinusAverage -n "TradePainterScumbledUmberDadoBearing";
	rename -uid "BEFBADC8-2B4B-4E2C-63EC-C6914C03714E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterScumbledUmberDadoBearing0";
	rename -uid "09C4320A-DF44-9583-70FC-018BAC643C11";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterScumbledUmberDadoBearing1";
	rename -uid "7C4E2ABF-4740-F73A-F80E-F1A7ECEA2DA7";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterScumbledUmberDadoBearing2";
	rename -uid "DCF1EC82-AD47-364B-DBAB-C29C49117774";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterScumbledUmberDadoBearing3";
	rename -uid "127482BF-E640-CA18-67BE-43B9C67A3A46";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterScumbledUmberDadoProfile";
	rename -uid "B53FD756-6D44-85E0-B37E-CBB81852740D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterScumbledUmberDadoProfile0";
	rename -uid "E9704788-8042-F2B8-784E-3FB31AD00D90";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterScumbledUmberDadoProfile1";
	rename -uid "95CDB228-ED4D-7AA5-C509-BDA3DF0894A7";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterScumbledUmberDadoProfile2";
	rename -uid "CA240D19-FB48-19B2-A56E-D387E571F42C";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterScumbledUmberDadoBodyColour";
	rename -uid "612145C9-F746-D98E-3264-7180A63758BA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterScumbledUmberDadoBodyColour0";
	rename -uid "695068A4-FE43-B8CD-3C25-1A9BD77BE29D";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterScumbledUmberDadoBodyColour1";
	rename -uid "8840A620-554D-02FB-B7A9-899946BD9966";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterScumbledUmberDadoBodyColour2";
	rename -uid "21B14FCE-634E-D75D-2B12-67BED18035A9";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterScumbledUmberDadoBodyColour3";
	rename -uid "34B8FC0B-6542-3BA3-D7C6-5EAD0D3B1665";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterScumbledUmberDadoPigment";
	rename -uid "FABF7D08-954C-209B-4486-75874883127B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.040915199 0.029556835 0.013702083 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.1682694 0.12743768 0.042311411 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.37626213 0.27467731 0.097587347 ;
createNode ramp -n "TradePainterScumbledUmberDadoScatter";
	rename -uid "57C1CFEC-A34A-9CFB-813C-0E84B3941BDE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.54400003 0.54400003 0.54400003 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.50704002 0.50704002 0.50704002 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.29451999 0.29451999 0.29451999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.236 0.236 0.236 ;
createNode aiStandardSurface -n "TradePainterScumbledUmberDado";
	rename -uid "26AFCD49-3B48-58CD-F19F-D8BC75637188";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 28 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 32 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.41 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5019999742507935;
	setAttr ".specular_anisotropy" 0.20399999618530273;
	setAttr ".transmission_depth" 1.41;
	setAttr ".coat" 0.21899999678134918;
	setAttr ".coat_roughness" 0.19415999948978424;
	setAttr ".maker" -type "string" "{\"coat\": 0.219, \"composition\": \"Broken oil glaze on green lower wall\", \"family\": \"Painters and polishers\", \"finish\": \"Satin hand-rubbed glaze\", \"heightCm\": 32.0, \"key\": \"PainterScumbledUmberDado\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Scumbled umber dado\", \"palette\": [\"39301f\", \"72643a\", \"a58f58\"], \"reliefCm\": 0.019, \"roughMax\": 0.544, \"roughMin\": 0.236, \"source\": \"\", \"specularAnisotropy\": 0.204, \"specularIOR\": 1.502, \"structure\": \"Blunt dabs over slanted bristle tracks\", \"subsurface\": 0.0, \"thicknessCm\": 1.41, \"tools\": [\"fleck5x7\", \"roll11@47~.057\", \"rind23x14\", \"frost117x141\", \"comb256@44\"], \"transmission\": 0.0, \"widthCm\": 28.0}";
createNode bump2d -n "TradePainterScumbledUmberDadoStrike";
	rename -uid "BD309E39-2740-0376-A6C8-58AD54B5AF61";
	setAttr ".bd" 0.018999999389052391;
createNode shadingEngine -n "TradePainterScumbledUmberDadoSG";
	rename -uid "28B28303-8E4B-0D70-0F34-EF8EB716C475";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo25";
	rename -uid "A117EF44-8943-2FB4-60AB-D5AE426EFD54";
createNode polyCube -n "polyCube25";
	rename -uid "CF6394EF-4048-831F-F703-C389957FA548";
	setAttr ".w" 28;
	setAttr ".h" 1.41;
	setAttr ".d" 32;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterScumbledUmberDadoReading";
	rename -uid "0ECD3428-F741-F3D6-B567-99AEFE43D90B";
	setAttr ".i1" -type "float3" 0.65586448 0.39506838 1 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingBody";
	rename -uid "C7329396-B343-BBF6-92A9-57A83947B222";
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
createNode place2dTexture -n "TradePainterBlueSizeBoundStencillingBodyLayout";
	rename -uid "595804BE-9F49-67E3-DE90-E790CC70C271";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingProcess";
	rename -uid "812B0005-7F4B-5B74-1899-C5A12FA1CDFC";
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
createNode place2dTexture -n "TradePainterBlueSizeBoundStencillingProcessLayout";
	rename -uid "97B47F7F-4348-3BDE-86A3-DA94BAA5298E";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".r" 42;
createNode fractal -n "TradePainterBlueSizeBoundStencillingInclusion";
	rename -uid "65652916-724B-5AD9-0B34-6EB9A01EF329";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBlueSizeBoundStencillingInclusionChart";
	rename -uid "B4D60ABA-5245-7C68-E41A-88AC4CF9DC62";
	setAttr ".re" -type "float2" 22 29 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingInclusionGauge";
	rename -uid "494B38F8-4947-E258-FAF6-41B324B1B9AF";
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
createNode fractal -n "TradePainterBlueSizeBoundStencillingGrain";
	rename -uid "51E6FF1A-2F40-7572-598F-58AC4DD9884C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBlueSizeBoundStencillingGrainChart";
	rename -uid "0DD5E16F-0342-D5F3-780C-A7BD49F8E9DB";
	setAttr ".re" -type "float2" 185 103 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingGrainGauge";
	rename -uid "40A9E765-8B4A-FF72-4DED-0B8B3C9F8F6B";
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
createNode fractal -n "TradePainterBlueSizeBoundStencillingEdge";
	rename -uid "779EB7FC-2B4D-60C3-656B-C78F0DEED8C5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBlueSizeBoundStencillingEdgeChart";
	rename -uid "EAD31B92-D64B-22C2-F1B2-999D1F5A2AC0";
	setAttr ".re" -type "float2" 322 322 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingEdgeGauge";
	rename -uid "1FE3EB2D-3048-E520-15CD-6485BAECF92A";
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
createNode ramp -n "TradePainterBlueSizeBoundStencillingBite";
	rename -uid "809D95EB-AF4C-9110-5F89-7A95A8988A9C";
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
createNode blendColors -n "TradePainterBlueSizeBoundStencillingResist";
	rename -uid "41BF1831-AB42-8BE6-2C12-C8B4DECD3B96";
createNode plusMinusAverage -n "TradePainterBlueSizeBoundStencillingBath";
	rename -uid "D6A70F00-994B-7346-B2FB-A19D09761171";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBlueSizeBoundStencillingBath0";
	rename -uid "F633A437-1C46-A2DB-309A-06BC20AB9EF5";
	setAttr ".i2" 0.56;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBath1";
	rename -uid "0BC8EF61-A548-D8CC-E7DE-DCBC5C830B2A";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBath2";
	rename -uid "1B955F2A-1842-49A9-2C0F-E7B3B84BE069";
	setAttr ".i2" 0.18;
createNode blendColors -n "TradePainterBlueSizeBoundStencillingContact";
	rename -uid "4733FF56-6E41-D683-BA63-E3B2A1023B37";
createNode plusMinusAverage -n "TradePainterBlueSizeBoundStencillingBearing";
	rename -uid "D548E5C2-3949-DC96-8B2F-B19166427A42";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBlueSizeBoundStencillingBearing0";
	rename -uid "70471304-5240-0DF1-8DD5-D98A76004773";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBearing1";
	rename -uid "B40B9214-3E47-8350-1B1F-F49D55CD53D9";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBearing2";
	rename -uid "F69275D5-AC48-6753-2B4F-729A222DED79";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBearing3";
	rename -uid "EF3BDB1A-BB49-2C9E-014E-D492A13F62D6";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterBlueSizeBoundStencillingProfile";
	rename -uid "5200DF23-5B45-6677-0D85-CA9ADCACB7D4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBlueSizeBoundStencillingProfile0";
	rename -uid "ED113998-9640-DC85-3425-B5B81FA1A6D8";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterBlueSizeBoundStencillingProfile1";
	rename -uid "6B4D2C03-EE48-43C3-CF63-ADB1B3147953";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterBlueSizeBoundStencillingProfile2";
	rename -uid "9C8244C4-0B43-1FC8-5335-C083AADC060F";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterBlueSizeBoundStencillingBodyColour";
	rename -uid "E1488D2E-9E41-5AD1-228A-518AB530DE3F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBlueSizeBoundStencillingBodyColour0";
	rename -uid "7E59AD05-3A48-7A9E-237D-09A945E604BB";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBodyColour1";
	rename -uid "5B166F87-3E42-CB4B-9349-85912A71E8DB";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBodyColour2";
	rename -uid "A60A8509-0B4A-704C-FF6C-208574AC4928";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterBlueSizeBoundStencillingBodyColour3";
	rename -uid "88B71679-2942-B725-9575-059EA53D69F8";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterBlueSizeBoundStencillingPigment";
	rename -uid "90D3A60E-784B-9E7A-B364-C098E96FC95D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.034339808 0.063010015 0.12743768 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.11953843 0.18447499 0.32314321 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.49102086 0.3712377 ;
createNode ramp -n "TradePainterBlueSizeBoundStencillingScatter";
	rename -uid "43DCACDD-3848-1C29-08EA-BBA7205F398A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.903 0.903 0.903 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.86423999 0.86423999 0.86423999 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.64137 0.64137 0.64137 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode aiStandardSurface -n "TradePainterBlueSizeBoundStencilling";
	rename -uid "03F32EBC-1743-AE0F-D03F-A7B9467B172C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.37 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5049999952316284;
	setAttr ".specular_anisotropy" 0.10499999672174454;
	setAttr ".transmission_depth" 1.37;
	setAttr ".coat_roughness" 0.41642001271247864;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Blue mineral pigment and glue on chalk wall\", \"family\": \"Painters and polishers\", \"finish\": \"Unvarnished stipple\", \"heightCm\": 24.0, \"key\": \"PainterBlueSizeBoundStencilling\", \"metalness\": 0.0, \"method\": \"etch\", \"name\": \"Blue size-bound stencilling\", \"palette\": [\"344764\", \"61779a\", \"c3baa4\"], \"reliefCm\": 0.013, \"roughMax\": 0.903, \"roughMin\": 0.58, \"source\": \"\", \"specularAnisotropy\": 0.105, \"specularIOR\": 1.505, \"structure\": \"Alternating stencilled reserves over a mottled ground\", \"subsurface\": 0.0, \"thicknessCm\": 1.37, \"tools\": [\"eye3x4\", \"comb8@42\", \"rind22x29\", \"frost185x103\", \"dust322\"], \"transmission\": 0.0, \"widthCm\": 18.0}";
createNode bump2d -n "TradePainterBlueSizeBoundStencillingStrike";
	rename -uid "B29671A8-4E46-2232-84DA-76AD5EF7B8A1";
	setAttr ".bd" 0.013000000268220901;
createNode shadingEngine -n "TradePainterBlueSizeBoundStencillingSG";
	rename -uid "4ADD637F-B74A-2EF7-93CB-418DE3D423CF";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo26";
	rename -uid "974B6AC6-284A-7968-5611-299F877CC3BE";
createNode polyCube -n "polyCube26";
	rename -uid "1F24562F-834A-4BFD-DB58-978F4579CD72";
	setAttr ".w" 18;
	setAttr ".h" 1.37;
	setAttr ".d" 24;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterBlueSizeBoundStencillingReading";
	rename -uid "7E7E5872-8A46-22DC-BD8B-66A22E2B6407";
	setAttr ".i1" -type "float3" 0.37365881 0.82335192 1 ;
createNode fractal -n "TradePainterLimewashedPlasterBody";
	rename -uid "8B5251F5-764E-F5EB-C44C-61A3841D45A1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterLimewashedPlasterBodyChart";
	rename -uid "8B6ADA23-8D46-FE82-BD5F-39A57AF1661A";
	setAttr ".re" -type "float2" 4 7 ;
createNode ramp -n "TradePainterLimewashedPlasterBodyGauge";
	rename -uid "9484115A-324E-B4AF-CCE2-089A7613B765";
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
createNode ramp -n "TradePainterLimewashedPlasterProcess";
	rename -uid "74ACCA5F-124C-0C8A-3141-F6B8D4D48786";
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
createNode place2dTexture -n "TradePainterLimewashedPlasterProcessLayout";
	rename -uid "6CE2C3A0-2443-4214-ED45-8DB3FE9F791B";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".n" -type "float2" 0.039000001 0.02847 ;
createNode fractal -n "TradePainterLimewashedPlasterInclusion";
	rename -uid "401FF78E-F94C-8F3A-B51E-9AA9E53720E2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterLimewashedPlasterInclusionChart";
	rename -uid "EFE510F2-8548-D70A-0164-E78303D3C9CC";
	setAttr ".re" -type "float2" 19 13 ;
createNode ramp -n "TradePainterLimewashedPlasterInclusionGauge";
	rename -uid "29E2A4A5-C54E-D1A3-8BC7-D5AA8479A5C9";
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
createNode ramp -n "TradePainterLimewashedPlasterGrain";
	rename -uid "DDA9E433-654A-584C-B7E9-F7B92E2EEBB1";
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
createNode place2dTexture -n "TradePainterLimewashedPlasterGrainLayout";
	rename -uid "D92E4635-4C45-73BB-26C0-FA999FE65A65";
	setAttr ".re" -type "float2" 102 1 ;
	setAttr ".n" -type "float2" 0.027000001 0.019710001 ;
createNode fractal -n "TradePainterLimewashedPlasterEdge";
	rename -uid "446C59D1-CD4F-A643-26FD-5EAB2146C2B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterLimewashedPlasterEdgeChart";
	rename -uid "9910D351-FD4F-FC21-751D-78B69A026C7F";
	setAttr ".re" -type "float2" 333 333 ;
createNode ramp -n "TradePainterLimewashedPlasterEdgeGauge";
	rename -uid "99750C1B-214B-55B4-6C58-FCB7DFF51E5B";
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
createNode blendColors -n "TradePainterLimewashedPlasterCarry";
	rename -uid "4C996F20-EF44-3EA3-DDFB-0F91AA0FF15E";
createNode plusMinusAverage -n "TradePainterLimewashedPlasterBristles";
	rename -uid "71B2BDED-BE4E-4961-7C8C-8EA371B6B66B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterLimewashedPlasterBristles0";
	rename -uid "5D9A9DDF-DB46-3303-2312-9087A92C2DE9";
	setAttr ".i2" 0.54;
createNode multDL -n "TradePainterLimewashedPlasterBristles1";
	rename -uid "0624DB2A-D042-2242-62D6-04B1D5220080";
	setAttr ".i2" 0.26;
createNode multDL -n "TradePainterLimewashedPlasterBristles2";
	rename -uid "928ECA4C-584E-C7FC-32C4-39B2040AD1DF";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "TradePainterLimewashedPlasterGlaze";
	rename -uid "5F79D068-704A-42EA-8F8F-3593B4772829";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "TradePainterLimewashedPlasterGlaze0";
	rename -uid "BF7AD82D-8042-510B-6D76-4D9CCCFAB8B6";
	setAttr ".i2" 0.75;
createNode multDL -n "TradePainterLimewashedPlasterGlaze1";
	rename -uid "A8DAC193-134F-9BF2-AF87-F7894ADF2190";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterLimewashedPlasterContact";
	rename -uid "FF475FAF-A64F-8414-66C1-12B982387FC1";
createNode plusMinusAverage -n "TradePainterLimewashedPlasterBearing";
	rename -uid "1519E791-9243-0703-511C-88A22157FE51";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterLimewashedPlasterBearing0";
	rename -uid "922DD213-EF41-A5C6-5529-E9ACC4BA0A4C";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterLimewashedPlasterBearing1";
	rename -uid "1C8D6AB2-6B46-6D43-9AD4-F0812C5C3162";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterLimewashedPlasterBearing2";
	rename -uid "3ECB12AA-8C49-96A6-5441-CCBE4000C05C";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterLimewashedPlasterBearing3";
	rename -uid "9544EBAD-494C-49DC-1DC5-BA8726060C4E";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterLimewashedPlasterProfile";
	rename -uid "C21634C3-3E47-DF44-9EDD-AFBEE70283D4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterLimewashedPlasterProfile0";
	rename -uid "70030440-C245-8941-868F-918EE4E0FF87";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterLimewashedPlasterProfile1";
	rename -uid "18024D18-1743-33D6-3961-008280569452";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterLimewashedPlasterProfile2";
	rename -uid "CF7AE30E-2E47-8C89-DB01-C9B4FC383532";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterLimewashedPlasterBodyColour";
	rename -uid "FCD1BF4C-6048-035B-DA6C-2AB6EB1637F6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterLimewashedPlasterBodyColour0";
	rename -uid "1CDACE20-4D41-0C5F-B180-F783F3EE2115";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterLimewashedPlasterBodyColour1";
	rename -uid "77E14FF7-1C4C-44E7-6090-C8A38DCACF96";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterLimewashedPlasterBodyColour2";
	rename -uid "4412FC53-8B40-32D6-F2A9-62BA8FD3B168";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterLimewashedPlasterBodyColour3";
	rename -uid "6D8A9B0F-C24C-BE7E-9BED-BCA6873192C5";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterLimewashedPlasterPigment";
	rename -uid "FCCFF86A-7F49-390F-715F-27B390B195AB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.3662526 0.33716363 0.24620132 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.57112485 0.55201143 0.41254261 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.80695224 0.76052451 0.60382736 ;
createNode ramp -n "TradePainterLimewashedPlasterScatter";
	rename -uid "88C4874C-124D-933E-4223-2E9E9B13E30A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94499999 0.94499999 0.94499999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.9102 0.9102 0.9102 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.7101 0.7101 0.7101 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.65499997 0.65499997 0.65499997 ;
createNode aiStandardSurface -n "TradePainterLimewashedPlaster";
	rename -uid "142B6AAC-3D48-78EC-DB18-7D83385DA359";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 25 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 31 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 1.6 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5099999904632568;
	setAttr ".specular_anisotropy" 0.125;
	setAttr ".transmission_depth" 1.6;
	setAttr ".coat_roughness" 0.45980000495910645;
	setAttr ".maker" -type "string" "{\"coat\": 0.0, \"composition\": \"Carbonated lime film over porous plaster\", \"family\": \"Painters and polishers\", \"finish\": \"Dry matt lap\", \"heightCm\": 31.0, \"key\": \"PainterLimewashedPlaster\", \"metalness\": 0.0, \"method\": \"wash\", \"name\": \"Limewashed plaster\", \"palette\": [\"a39d88\", \"c7c4ac\", \"e8e2cc\"], \"reliefCm\": 0.037, \"roughMax\": 0.945, \"roughMin\": 0.655, \"source\": \"\", \"specularAnisotropy\": 0.125, \"specularIOR\": 1.51, \"structure\": \"Overlapping vertical washes and binder tide\", \"subsurface\": 0.0, \"thicknessCm\": 1.6, \"tools\": [\"swell4x7\", \"lap8~.039\", \"pore19x13\", \"rib102~.027\", \"dust333\"], \"transmission\": 0.0, \"widthCm\": 25.0}";
createNode bump2d -n "TradePainterLimewashedPlasterStrike";
	rename -uid "7D6E137C-5643-AA0F-A089-FCB405D5CE0A";
	setAttr ".bd" 0.037000000476837158;
createNode shadingEngine -n "TradePainterLimewashedPlasterSG";
	rename -uid "ADD63E37-DD4B-F9E3-A38B-9B9A2651F03A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo27";
	rename -uid "12B06209-3A4F-3A93-3DC8-9DB68DCF375C";
createNode polyCube -n "polyCube27";
	rename -uid "835FB994-124A-1DF3-0094-CE808F61EF9C";
	setAttr ".w" 25;
	setAttr ".h" 1.6;
	setAttr ".d" 31;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterLimewashedPlasterReading";
	rename -uid "AB775980-A340-E9B4-E754-AF914655698D";
	setAttr ".i1" -type "float3" 0.35819679 0.8688913 1 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeBody";
	rename -uid "FABDCEB5-AD40-8508-33EC-11A0AE42904C";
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
createNode place2dTexture -n "TradePainterBronzeUnderGreenGlazeBodyLayout";
	rename -uid "F96AB184-6449-6E62-7333-5AB8CB6FBBF3";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".r" 22;
	setAttr ".n" -type "float2" 0.082999997 0.060589999 ;
createNode fractal -n "TradePainterBronzeUnderGreenGlazeProcess";
	rename -uid "4ABEC5CD-3E4B-67FB-09F9-F1B2ECF91975";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBronzeUnderGreenGlazeProcessChart";
	rename -uid "84CE3E23-AD49-DC87-2C61-DA8C499C7F4D";
	setAttr ".re" -type "float2" 16 4 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeProcessGauge";
	rename -uid "764F2824-7643-EBA4-2F0C-75A92F184F45";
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
createNode fractal -n "TradePainterBronzeUnderGreenGlazeInclusion";
	rename -uid "A10E27F9-9549-2699-D486-5D9B53408CDB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBronzeUnderGreenGlazeInclusionChart";
	rename -uid "BCAACADC-844E-006C-55F0-96896CD72CE6";
	setAttr ".re" -type "float2" 39 26 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeInclusionGauge";
	rename -uid "5584E02F-A849-6798-BEE6-1FA630639520";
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
createNode fractal -n "TradePainterBronzeUnderGreenGlazeGrain";
	rename -uid "2A6DD15A-FB42-1B61-050F-7FB867EBA195";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "TradePainterBronzeUnderGreenGlazeGrainChart";
	rename -uid "77317B3C-CC4B-05E5-58E5-89A350F62F80";
	setAttr ".re" -type "float2" 153 39 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeGrainGauge";
	rename -uid "AA60A9B3-EA40-9FF5-36E9-279207A1A06F";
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
createNode fractal -n "TradePainterBronzeUnderGreenGlazeEdge";
	rename -uid "D4B0BA55-294E-A784-6E7A-9396F5FDC3B2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 3;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "TradePainterBronzeUnderGreenGlazeEdgeChart";
	rename -uid "12343C7F-0A46-007E-1593-B19EE70119CC";
	setAttr ".re" -type "float2" 272 272 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeEdgeGauge";
	rename -uid "96F4B5E3-2643-8FE7-F809-B18C42237522";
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
createNode ramp -n "TradePainterBronzeUnderGreenGlazePlatelet";
	rename -uid "B59CA2CE-F94D-F626-9C75-B18926E12BF3";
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
createNode blendColors -n "TradePainterBronzeUnderGreenGlazeFlakes";
	rename -uid "5E009A0F-7146-AA45-2398-3584B1D348C1";
createNode plusMinusAverage -n "TradePainterBronzeUnderGreenGlazeSpecimen";
	rename -uid "DD0AB087-2146-D0A6-E2EE-DF8DD0D07043";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBronzeUnderGreenGlazeSpecimen0";
	rename -uid "53BBF840-154B-C797-E299-0DB908886906";
	setAttr ".i2" 0.55;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeSpecimen1";
	rename -uid "8A66522B-F545-398F-D8EE-3ABB73FAC826";
	setAttr ".i2" 0.2;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeSpecimen2";
	rename -uid "E4632A05-E847-F543-AB52-20833001E651";
	setAttr ".i2" 0.25;
createNode blendColors -n "TradePainterBronzeUnderGreenGlazeContact";
	rename -uid "087FDC30-184E-BBA8-3171-2981EAC95E8C";
createNode plusMinusAverage -n "TradePainterBronzeUnderGreenGlazeBearing";
	rename -uid "BD313FB6-6946-C73A-006C-9886FD60B1E7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBearing0";
	rename -uid "D1B1F815-6A40-872F-D421-A09272BAC2F5";
	setAttr ".i2" 0.42;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBearing1";
	rename -uid "86FDAA20-9E47-29AC-683F-AE86E1613ABD";
	setAttr ".i2" 0.28;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBearing2";
	rename -uid "57FF3CF4-3F4E-9580-11A7-E5B43D0C6925";
	setAttr ".i2" 0.17;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBearing3";
	rename -uid "7E98B28F-3A44-FF2D-7A2D-41A1FF4AB0C3";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "TradePainterBronzeUnderGreenGlazeProfile";
	rename -uid "11CF8A55-CB43-C81B-C128-65815DA2DED9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "TradePainterBronzeUnderGreenGlazeProfile0";
	rename -uid "75569DE4-2743-E894-6B61-CA99990E75E5";
	setAttr ".i2" 0.76;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeProfile1";
	rename -uid "23E4F4A8-014D-6694-9359-DFAF9D43DA8E";
	setAttr ".i2" 0.16;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeProfile2";
	rename -uid "44EEF234-C840-27D7-B05E-6EBDD141B733";
	setAttr ".i2" 0.08;
createNode plusMinusAverage -n "TradePainterBronzeUnderGreenGlazeBodyColour";
	rename -uid "C9CBA5B3-634D-66CB-9DEB-D3946A52AD0D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBodyColour0";
	rename -uid "6613E9A3-B240-EBB2-9338-3E97BD7465EA";
	setAttr ".i2" 0.67;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBodyColour1";
	rename -uid "984582FE-A54A-BF41-D163-4D9F698AAF32";
	setAttr ".i2" 0.15;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBodyColour2";
	rename -uid "C21161B3-FC48-A04E-9F36-9B8FF5017AA8";
	setAttr ".i2" 0.12;
createNode multDL -n "TradePainterBronzeUnderGreenGlazeBodyColour3";
	rename -uid "315A391A-D047-5A3B-2F2F-20BA2A4C907F";
	setAttr ".i2" 0.06;
createNode ramp -n "TradePainterBronzeUnderGreenGlazePigment";
	rename -uid "3EF12EA3-5F4F-9CAC-AEBB-A994CD97E00B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.019382361 0.056128491 0.034339808 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.13563333 0.17464741 0.051269457 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.55834037 0.33716363 0.082282707 ;
createNode ramp -n "TradePainterBronzeUnderGreenGlazeScatter";
	rename -uid "2ED0A249-A64D-FC2F-62E9-97825E0560B8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.42699999 0.42699999 0.42699999 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.39328 0.39328 0.39328 ;
	setAttr ".cel[2].ep" 0.67000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.19938999 0.19938999 0.19938999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.146 0.146 0.146 ;
createNode aiStandardSurface -n "TradePainterBronzeUnderGreenGlaze";
	rename -uid "8A47D58F-2B47-F8CC-9B8E-F5AFE0EE548F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 1e-06 -at "double";
	addAttr -ci true -k true -sn "thicknessCm" -ln "thicknessCm" -dv 0.84 -min 1e-06 
		-at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_IOR" 1.5260000228881836;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".metalness" 0.41699999570846558;
	setAttr ".transmission_depth" 0.84;
	setAttr ".coat" 0.57300001382827759;
	setAttr ".coat_roughness" 0.13278000056743622;
	setAttr ".maker" -type "string" "{\"coat\": 0.573, \"composition\": \"Gilt bronze powder under a coloured spirit varnish\", \"family\": \"Painters and polishers\", \"finish\": \"Transparent olive lustre over flake\", \"heightCm\": 11.0, \"key\": \"PainterBronzeUnderGreenGlaze\", \"metalness\": 0.417, \"method\": \"flake\", \"name\": \"Bronze under green glaze\", \"palette\": [\"264334\", \"677440\", \"c59d51\"], \"reliefCm\": 0.015, \"roughMax\": 0.427, \"roughMin\": 0.146, \"source\": \"\", \"specularAnisotropy\": 0.18, \"specularIOR\": 1.526, \"structure\": \"Stippled grounds and brushed glazing\", \"subsurface\": 0.0, \"thicknessCm\": 0.84, \"tools\": [\"fly3@22~.083\", \"rind16x4\", \"fleck39x26\", \"cord153x39\", \"dust272\"], \"transmission\": 0.0, \"widthCm\": 7.0}";
createNode bump2d -n "TradePainterBronzeUnderGreenGlazeStrike";
	rename -uid "8CCDD099-3F4F-D901-D24A-5388CFA8600C";
	setAttr ".bd" 0.014999999664723873;
createNode shadingEngine -n "TradePainterBronzeUnderGreenGlazeSG";
	rename -uid "74A94F4F-E442-CEB4-11D3-9FA0CFB94C8C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo28";
	rename -uid "8E8B8812-024C-AFA4-5925-E598F91A0301";
createNode polyCube -n "polyCube28";
	rename -uid "2FD2B636-4D44-ADB2-AF55-F8BD13668221";
	setAttr ".w" 7;
	setAttr ".h" 0.84;
	setAttr ".d" 11;
	setAttr ".sw" 8;
	setAttr ".sd" 8;
	setAttr ".cuv" 4;
createNode multiplyDivide -n "TradePainterBronzeUnderGreenGlazeReading";
	rename -uid "BF904494-A844-008F-4ADD-B28F1B9C8750";
	setAttr ".i1" -type "float3" 0.54816097 0.30482882 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "47FFABC4-0E4A-6065-BE36-A1BCC0FDA822";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "1E441898-EF48-EB7B-5F3A-2F9269F883A6";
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
	setAttr -s 804 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 290 ".tx";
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
connectAttr "polyCube1.out" "TradePainterLinseedOilPaintBenchShape.i";
connectAttr "polyCube2.out" "TradePainterDistemperBenchShape.i";
connectAttr "polyCube3.out" "TradePainterCaseinPaintBenchShape.i";
connectAttr "polyCube4.out" "TradePainterShellacBenchShape.i";
connectAttr "polyCube5.out" "TradePainterFrenchPolishBenchShape.i";
connectAttr "polyCube6.out" "TradePainterCopalVarnishBenchShape.i";
connectAttr "polyCube7.out" "TradePainterSpiritVarnishBenchShape.i";
connectAttr "polyCube8.out" "TradePainterJapannedLacquerBenchShape.i";
connectAttr "polyCube9.out" "TradePainterPaintedTinBenchShape.i";
connectAttr "polyCube10.out" "TradePainterEnamelPaintBenchShape.i";
connectAttr "polyCube11.out" "TradePainterSignwritersSizeBenchShape.i";
connectAttr "polyCube12.out" "TradePainterBituminousCoatingBenchShape.i";
connectAttr "polyCube13.out" "TradePainterTarredTimberBenchShape.i";
connectAttr "polyCube14.out" "TradePainterWaxPolishBenchShape.i";
connectAttr "polyCube15.out" "TradePainterEbonisedWoodBenchShape.i";
connectAttr "polyCube16.out" "TradePainterWalnutStainBenchShape.i";
connectAttr "polyCube17.out" "TradePainterRedOxidePrimerBenchShape.i";
connectAttr "polyCube18.out" "TradePainterGessoBenchShape.i";
connectAttr "polyCube19.out" "TradePainterMarbledPaintBenchShape.i";
connectAttr "polyCube20.out" "TradePainterGrainedPaintBenchShape.i";
connectAttr "polyCube21.out" "TradePainterBronzingPaintBenchShape.i";
connectAttr "polyCube22.out" "TradePainterGlaziersPuttyBenchShape.i";
connectAttr "polyCube23.out" "TradePainterOilclothVarnishBenchShape.i";
connectAttr "polyCube24.out" "TradePainterBerlinBlackBenchShape.i";
connectAttr "polyCube25.out" "TradePainterScumbledUmberDadoBenchShape.i";
connectAttr "polyCube26.out" "TradePainterBlueSizeBoundStencillingBenchShape.i";
connectAttr "polyCube27.out" "TradePainterLimewashedPlasterBenchShape.i";
connectAttr "polyCube28.out" "TradePainterBronzeUnderGreenGlazeBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterLinseedOilPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterDistemperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterCaseinPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterShellacSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterFrenchPolishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterCopalVarnishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterSpiritVarnishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterJapannedLacquerSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterPaintedTinSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterEnamelPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterSignwritersSizeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterBituminousCoatingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterTarredTimberSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterWaxPolishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterEbonisedWoodSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterWalnutStainSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterRedOxidePrimerSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterGessoSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterMarbledPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterGrainedPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterBronzingPaintSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterGlaziersPuttySG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterOilclothVarnishSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterBerlinBlackSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterScumbledUmberDadoSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterBlueSizeBoundStencillingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterLimewashedPlasterSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "TradePainterBronzeUnderGreenGlazeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterLinseedOilPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterDistemperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterCaseinPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterShellacSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterFrenchPolishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterCopalVarnishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterSpiritVarnishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterJapannedLacquerSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterPaintedTinSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterEnamelPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterSignwritersSizeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterBituminousCoatingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterTarredTimberSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterWaxPolishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterEbonisedWoodSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterWalnutStainSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterRedOxidePrimerSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterGessoSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterMarbledPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterGrainedPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterBronzingPaintSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterGlaziersPuttySG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterOilclothVarnishSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterBerlinBlackSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterScumbledUmberDadoSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterBlueSizeBoundStencillingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterLimewashedPlasterSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "TradePainterBronzeUnderGreenGlazeSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "TradePainterLinseedOilPaintBodyLayout.o" "TradePainterLinseedOilPaintBody.uv"
		;
connectAttr "TradePainterLinseedOilPaintBodyLayout.ofs" "TradePainterLinseedOilPaintBody.fs"
		;
connectAttr "TradePainterLinseedOilPaintProcessLayout.o" "TradePainterLinseedOilPaintProcess.uv"
		;
connectAttr "TradePainterLinseedOilPaintProcessLayout.ofs" "TradePainterLinseedOilPaintProcess.fs"
		;
connectAttr "TradePainterLinseedOilPaintInclusionChart.o" "TradePainterLinseedOilPaintInclusion.uv"
		;
connectAttr "TradePainterLinseedOilPaintInclusionChart.ofs" "TradePainterLinseedOilPaintInclusion.fs"
		;
connectAttr "TradePainterLinseedOilPaintInclusion.ocr" "TradePainterLinseedOilPaintInclusionGauge.v"
		;
connectAttr "TradePainterLinseedOilPaintGrainLayout.o" "TradePainterLinseedOilPaintGrain.uv"
		;
connectAttr "TradePainterLinseedOilPaintGrainLayout.ofs" "TradePainterLinseedOilPaintGrain.fs"
		;
connectAttr "TradePainterLinseedOilPaintEdgeChart.o" "TradePainterLinseedOilPaintEdge.uv"
		;
connectAttr "TradePainterLinseedOilPaintEdgeChart.ofs" "TradePainterLinseedOilPaintEdge.fs"
		;
connectAttr "TradePainterLinseedOilPaintEdge.ocr" "TradePainterLinseedOilPaintEdgeGauge.v"
		;
connectAttr "TradePainterLinseedOilPaintBody.ocr" "TradePainterLinseedOilPaintCarry.c1r"
		;
connectAttr "TradePainterLinseedOilPaintInclusionGauge.ocr" "TradePainterLinseedOilPaintCarry.c2r"
		;
connectAttr "TradePainterLinseedOilPaintProcess.ocr" "TradePainterLinseedOilPaintCarry.b"
		;
connectAttr "TradePainterLinseedOilPaintBristles0.o" "TradePainterLinseedOilPaintBristles.i1[0]"
		;
connectAttr "TradePainterLinseedOilPaintBristles1.o" "TradePainterLinseedOilPaintBristles.i1[1]"
		;
connectAttr "TradePainterLinseedOilPaintBristles2.o" "TradePainterLinseedOilPaintBristles.i1[2]"
		;
connectAttr "TradePainterLinseedOilPaintProcess.ocr" "TradePainterLinseedOilPaintBristles0.i1"
		;
connectAttr "TradePainterLinseedOilPaintCarry.opr" "TradePainterLinseedOilPaintBristles1.i1"
		;
connectAttr "TradePainterLinseedOilPaintInclusionGauge.ocr" "TradePainterLinseedOilPaintBristles2.i1"
		;
connectAttr "TradePainterLinseedOilPaintGlaze0.o" "TradePainterLinseedOilPaintGlaze.i1[0]"
		;
connectAttr "TradePainterLinseedOilPaintGlaze1.o" "TradePainterLinseedOilPaintGlaze.i1[1]"
		;
connectAttr "TradePainterLinseedOilPaintCarry.opr" "TradePainterLinseedOilPaintGlaze0.i1"
		;
connectAttr "TradePainterLinseedOilPaintBody.ocr" "TradePainterLinseedOilPaintGlaze1.i1"
		;
connectAttr "TradePainterLinseedOilPaintGrain.ocr" "TradePainterLinseedOilPaintContact.c1r"
		;
connectAttr "TradePainterLinseedOilPaintEdgeGauge.ocr" "TradePainterLinseedOilPaintContact.c2r"
		;
connectAttr "TradePainterLinseedOilPaintProcess.ocr" "TradePainterLinseedOilPaintContact.b"
		;
connectAttr "TradePainterLinseedOilPaintBearing0.o" "TradePainterLinseedOilPaintBearing.i1[0]"
		;
connectAttr "TradePainterLinseedOilPaintBearing1.o" "TradePainterLinseedOilPaintBearing.i1[1]"
		;
connectAttr "TradePainterLinseedOilPaintBearing2.o" "TradePainterLinseedOilPaintBearing.i1[2]"
		;
connectAttr "TradePainterLinseedOilPaintBearing3.o" "TradePainterLinseedOilPaintBearing.i1[3]"
		;
connectAttr "TradePainterLinseedOilPaintBristles.o1" "TradePainterLinseedOilPaintBearing0.i1"
		;
connectAttr "TradePainterLinseedOilPaintContact.opr" "TradePainterLinseedOilPaintBearing1.i1"
		;
connectAttr "TradePainterLinseedOilPaintEdgeGauge.ocr" "TradePainterLinseedOilPaintBearing2.i1"
		;
connectAttr "TradePainterLinseedOilPaintInclusionGauge.ocr" "TradePainterLinseedOilPaintBearing3.i1"
		;
connectAttr "TradePainterLinseedOilPaintProfile0.o" "TradePainterLinseedOilPaintProfile.i1[0]"
		;
connectAttr "TradePainterLinseedOilPaintProfile1.o" "TradePainterLinseedOilPaintProfile.i1[1]"
		;
connectAttr "TradePainterLinseedOilPaintProfile2.o" "TradePainterLinseedOilPaintProfile.i1[2]"
		;
connectAttr "TradePainterLinseedOilPaintBristles.o1" "TradePainterLinseedOilPaintProfile0.i1"
		;
connectAttr "TradePainterLinseedOilPaintContact.opr" "TradePainterLinseedOilPaintProfile1.i1"
		;
connectAttr "TradePainterLinseedOilPaintGrain.ocr" "TradePainterLinseedOilPaintProfile2.i1"
		;
connectAttr "TradePainterLinseedOilPaintBodyColour0.o" "TradePainterLinseedOilPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterLinseedOilPaintBodyColour1.o" "TradePainterLinseedOilPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterLinseedOilPaintBodyColour2.o" "TradePainterLinseedOilPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterLinseedOilPaintBodyColour3.o" "TradePainterLinseedOilPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterLinseedOilPaintGlaze.o1" "TradePainterLinseedOilPaintBodyColour0.i1"
		;
connectAttr "TradePainterLinseedOilPaintProcess.ocr" "TradePainterLinseedOilPaintBodyColour1.i1"
		;
connectAttr "TradePainterLinseedOilPaintContact.opr" "TradePainterLinseedOilPaintBodyColour2.i1"
		;
connectAttr "TradePainterLinseedOilPaintEdgeGauge.ocr" "TradePainterLinseedOilPaintBodyColour3.i1"
		;
connectAttr "TradePainterLinseedOilPaintBodyColour.o1" "TradePainterLinseedOilPaintPigment.v"
		;
connectAttr "TradePainterLinseedOilPaintBearing.o1" "TradePainterLinseedOilPaintScatter.v"
		;
connectAttr "TradePainterLinseedOilPaintPigment.oc" "TradePainterLinseedOilPaint.base_color"
		;
connectAttr "TradePainterLinseedOilPaintScatter.ocr" "TradePainterLinseedOilPaint.specular_roughness"
		;
connectAttr "TradePainterLinseedOilPaintStrike.o" "TradePainterLinseedOilPaint.n"
		;
connectAttr "TradePainterLinseedOilPaintProfile.o1" "TradePainterLinseedOilPaintStrike.bv"
		;
connectAttr "TradePainterLinseedOilPaint.out" "TradePainterLinseedOilPaintSG.ss"
		;
connectAttr "TradePainterLinseedOilPaintBenchShape.iog" "TradePainterLinseedOilPaintSG.dsm"
		 -na;
connectAttr "TradePainterLinseedOilPaintSG.msg" "materialInfo1.sg";
connectAttr "TradePainterLinseedOilPaintProfile.o1" "TradePainterLinseedOilPaintReading.i1x"
		;
connectAttr "TradePainterLinseedOilPaintScatter.ocr" "TradePainterLinseedOilPaintReading.i1y"
		;
connectAttr "TradePainterDistemperBodyChart.o" "TradePainterDistemperBody.uv";
connectAttr "TradePainterDistemperBodyChart.ofs" "TradePainterDistemperBody.fs";
connectAttr "TradePainterDistemperBody.ocr" "TradePainterDistemperBodyGauge.v";
connectAttr "TradePainterDistemperProcessChart.o" "TradePainterDistemperProcess.uv"
		;
connectAttr "TradePainterDistemperProcessChart.ofs" "TradePainterDistemperProcess.fs"
		;
connectAttr "TradePainterDistemperProcess.ocr" "TradePainterDistemperProcessGauge.v"
		;
connectAttr "TradePainterDistemperInclusionChart.o" "TradePainterDistemperInclusion.uv"
		;
connectAttr "TradePainterDistemperInclusionChart.ofs" "TradePainterDistemperInclusion.fs"
		;
connectAttr "TradePainterDistemperInclusion.ocr" "TradePainterDistemperInclusionGauge.v"
		;
connectAttr "TradePainterDistemperGrainChart.o" "TradePainterDistemperGrain.uv";
connectAttr "TradePainterDistemperGrainChart.ofs" "TradePainterDistemperGrain.fs"
		;
connectAttr "TradePainterDistemperGrain.ocr" "TradePainterDistemperGrainGauge.v"
		;
connectAttr "TradePainterDistemperEdgeChart.o" "TradePainterDistemperEdge.uv";
connectAttr "TradePainterDistemperEdgeChart.ofs" "TradePainterDistemperEdge.fs";
connectAttr "TradePainterDistemperEdge.ocr" "TradePainterDistemperEdgeGauge.v";
connectAttr "TradePainterDistemperGrainGauge.ocr" "TradePainterDistemperGrains.c1r"
		;
connectAttr "TradePainterDistemperInclusionGauge.ocr" "TradePainterDistemperGrains.c2r"
		;
connectAttr "TradePainterDistemperBodyGauge.ocr" "TradePainterDistemperGrains.b"
		;
connectAttr "TradePainterDistemperCompaction0.o" "TradePainterDistemperCompaction.i1[0]"
		;
connectAttr "TradePainterDistemperCompaction1.o" "TradePainterDistemperCompaction.i1[1]"
		;
connectAttr "TradePainterDistemperCompaction2.o" "TradePainterDistemperCompaction.i1[2]"
		;
connectAttr "TradePainterDistemperGrains.opr" "TradePainterDistemperCompaction0.i1"
		;
connectAttr "TradePainterDistemperProcessGauge.ocr" "TradePainterDistemperCompaction1.i1"
		;
connectAttr "TradePainterDistemperBodyGauge.ocr" "TradePainterDistemperCompaction2.i1"
		;
connectAttr "TradePainterDistemperBinder0.o" "TradePainterDistemperBinder.i1[0]"
		;
connectAttr "TradePainterDistemperBinder1.o" "TradePainterDistemperBinder.i1[1]"
		;
connectAttr "TradePainterDistemperBinder2.o" "TradePainterDistemperBinder.i1[2]"
		;
connectAttr "TradePainterDistemperProcessGauge.ocr" "TradePainterDistemperBinder0.i1"
		;
connectAttr "TradePainterDistemperBodyGauge.ocr" "TradePainterDistemperBinder1.i1"
		;
connectAttr "TradePainterDistemperGrains.opr" "TradePainterDistemperBinder2.i1";
connectAttr "TradePainterDistemperGrainGauge.ocr" "TradePainterDistemperContact.c1r"
		;
connectAttr "TradePainterDistemperEdgeGauge.ocr" "TradePainterDistemperContact.c2r"
		;
connectAttr "TradePainterDistemperProcessGauge.ocr" "TradePainterDistemperContact.b"
		;
connectAttr "TradePainterDistemperBearing0.o" "TradePainterDistemperBearing.i1[0]"
		;
connectAttr "TradePainterDistemperBearing1.o" "TradePainterDistemperBearing.i1[1]"
		;
connectAttr "TradePainterDistemperBearing2.o" "TradePainterDistemperBearing.i1[2]"
		;
connectAttr "TradePainterDistemperBearing3.o" "TradePainterDistemperBearing.i1[3]"
		;
connectAttr "TradePainterDistemperCompaction.o1" "TradePainterDistemperBearing0.i1"
		;
connectAttr "TradePainterDistemperContact.opr" "TradePainterDistemperBearing1.i1"
		;
connectAttr "TradePainterDistemperEdgeGauge.ocr" "TradePainterDistemperBearing2.i1"
		;
connectAttr "TradePainterDistemperInclusionGauge.ocr" "TradePainterDistemperBearing3.i1"
		;
connectAttr "TradePainterDistemperProfile0.o" "TradePainterDistemperProfile.i1[0]"
		;
connectAttr "TradePainterDistemperProfile1.o" "TradePainterDistemperProfile.i1[1]"
		;
connectAttr "TradePainterDistemperProfile2.o" "TradePainterDistemperProfile.i1[2]"
		;
connectAttr "TradePainterDistemperCompaction.o1" "TradePainterDistemperProfile0.i1"
		;
connectAttr "TradePainterDistemperContact.opr" "TradePainterDistemperProfile1.i1"
		;
connectAttr "TradePainterDistemperGrainGauge.ocr" "TradePainterDistemperProfile2.i1"
		;
connectAttr "TradePainterDistemperBodyColour0.o" "TradePainterDistemperBodyColour.i1[0]"
		;
connectAttr "TradePainterDistemperBodyColour1.o" "TradePainterDistemperBodyColour.i1[1]"
		;
connectAttr "TradePainterDistemperBodyColour2.o" "TradePainterDistemperBodyColour.i1[2]"
		;
connectAttr "TradePainterDistemperBodyColour3.o" "TradePainterDistemperBodyColour.i1[3]"
		;
connectAttr "TradePainterDistemperBinder.o1" "TradePainterDistemperBodyColour0.i1"
		;
connectAttr "TradePainterDistemperProcessGauge.ocr" "TradePainterDistemperBodyColour1.i1"
		;
connectAttr "TradePainterDistemperContact.opr" "TradePainterDistemperBodyColour2.i1"
		;
connectAttr "TradePainterDistemperEdgeGauge.ocr" "TradePainterDistemperBodyColour3.i1"
		;
connectAttr "TradePainterDistemperBodyColour.o1" "TradePainterDistemperPigment.v"
		;
connectAttr "TradePainterDistemperBearing.o1" "TradePainterDistemperScatter.v";
connectAttr "TradePainterDistemperPigment.oc" "TradePainterDistemper.base_color"
		;
connectAttr "TradePainterDistemperScatter.ocr" "TradePainterDistemper.specular_roughness"
		;
connectAttr "TradePainterDistemperStrike.o" "TradePainterDistemper.n";
connectAttr "TradePainterDistemperProfile.o1" "TradePainterDistemperStrike.bv";
connectAttr "TradePainterDistemper.out" "TradePainterDistemperSG.ss";
connectAttr "TradePainterDistemperBenchShape.iog" "TradePainterDistemperSG.dsm" 
		-na;
connectAttr "TradePainterDistemperSG.msg" "materialInfo2.sg";
connectAttr "TradePainterDistemperProfile.o1" "TradePainterDistemperReading.i1x"
		;
connectAttr "TradePainterDistemperScatter.ocr" "TradePainterDistemperReading.i1y"
		;
connectAttr "TradePainterCaseinPaintBodyChart.o" "TradePainterCaseinPaintBody.uv"
		;
connectAttr "TradePainterCaseinPaintBodyChart.ofs" "TradePainterCaseinPaintBody.fs"
		;
connectAttr "TradePainterCaseinPaintBody.ocr" "TradePainterCaseinPaintBodyGauge.v"
		;
connectAttr "TradePainterCaseinPaintProcessLayout.o" "TradePainterCaseinPaintProcess.uv"
		;
connectAttr "TradePainterCaseinPaintProcessLayout.ofs" "TradePainterCaseinPaintProcess.fs"
		;
connectAttr "TradePainterCaseinPaintInclusionChart.o" "TradePainterCaseinPaintInclusion.uv"
		;
connectAttr "TradePainterCaseinPaintInclusionChart.ofs" "TradePainterCaseinPaintInclusion.fs"
		;
connectAttr "TradePainterCaseinPaintInclusion.ocr" "TradePainterCaseinPaintInclusionGauge.v"
		;
connectAttr "TradePainterCaseinPaintGrainChart.o" "TradePainterCaseinPaintGrain.uv"
		;
connectAttr "TradePainterCaseinPaintGrainChart.ofs" "TradePainterCaseinPaintGrain.fs"
		;
connectAttr "TradePainterCaseinPaintGrain.ocr" "TradePainterCaseinPaintGrainGauge.v"
		;
connectAttr "TradePainterCaseinPaintEdgeChart.o" "TradePainterCaseinPaintEdge.uv"
		;
connectAttr "TradePainterCaseinPaintEdgeChart.ofs" "TradePainterCaseinPaintEdge.fs"
		;
connectAttr "TradePainterCaseinPaintEdge.ocr" "TradePainterCaseinPaintEdgeGauge.v"
		;
connectAttr "TradePainterCaseinPaintBodyGauge.ocr" "TradePainterCaseinPaintCarry.c1r"
		;
connectAttr "TradePainterCaseinPaintInclusionGauge.ocr" "TradePainterCaseinPaintCarry.c2r"
		;
connectAttr "TradePainterCaseinPaintProcess.ocr" "TradePainterCaseinPaintCarry.b"
		;
connectAttr "TradePainterCaseinPaintBristles0.o" "TradePainterCaseinPaintBristles.i1[0]"
		;
connectAttr "TradePainterCaseinPaintBristles1.o" "TradePainterCaseinPaintBristles.i1[1]"
		;
connectAttr "TradePainterCaseinPaintBristles2.o" "TradePainterCaseinPaintBristles.i1[2]"
		;
connectAttr "TradePainterCaseinPaintProcess.ocr" "TradePainterCaseinPaintBristles0.i1"
		;
connectAttr "TradePainterCaseinPaintCarry.opr" "TradePainterCaseinPaintBristles1.i1"
		;
connectAttr "TradePainterCaseinPaintInclusionGauge.ocr" "TradePainterCaseinPaintBristles2.i1"
		;
connectAttr "TradePainterCaseinPaintGlaze0.o" "TradePainterCaseinPaintGlaze.i1[0]"
		;
connectAttr "TradePainterCaseinPaintGlaze1.o" "TradePainterCaseinPaintGlaze.i1[1]"
		;
connectAttr "TradePainterCaseinPaintCarry.opr" "TradePainterCaseinPaintGlaze0.i1"
		;
connectAttr "TradePainterCaseinPaintBodyGauge.ocr" "TradePainterCaseinPaintGlaze1.i1"
		;
connectAttr "TradePainterCaseinPaintGrainGauge.ocr" "TradePainterCaseinPaintContact.c1r"
		;
connectAttr "TradePainterCaseinPaintEdgeGauge.ocr" "TradePainterCaseinPaintContact.c2r"
		;
connectAttr "TradePainterCaseinPaintProcess.ocr" "TradePainterCaseinPaintContact.b"
		;
connectAttr "TradePainterCaseinPaintBearing0.o" "TradePainterCaseinPaintBearing.i1[0]"
		;
connectAttr "TradePainterCaseinPaintBearing1.o" "TradePainterCaseinPaintBearing.i1[1]"
		;
connectAttr "TradePainterCaseinPaintBearing2.o" "TradePainterCaseinPaintBearing.i1[2]"
		;
connectAttr "TradePainterCaseinPaintBearing3.o" "TradePainterCaseinPaintBearing.i1[3]"
		;
connectAttr "TradePainterCaseinPaintBristles.o1" "TradePainterCaseinPaintBearing0.i1"
		;
connectAttr "TradePainterCaseinPaintContact.opr" "TradePainterCaseinPaintBearing1.i1"
		;
connectAttr "TradePainterCaseinPaintEdgeGauge.ocr" "TradePainterCaseinPaintBearing2.i1"
		;
connectAttr "TradePainterCaseinPaintInclusionGauge.ocr" "TradePainterCaseinPaintBearing3.i1"
		;
connectAttr "TradePainterCaseinPaintProfile0.o" "TradePainterCaseinPaintProfile.i1[0]"
		;
connectAttr "TradePainterCaseinPaintProfile1.o" "TradePainterCaseinPaintProfile.i1[1]"
		;
connectAttr "TradePainterCaseinPaintProfile2.o" "TradePainterCaseinPaintProfile.i1[2]"
		;
connectAttr "TradePainterCaseinPaintBristles.o1" "TradePainterCaseinPaintProfile0.i1"
		;
connectAttr "TradePainterCaseinPaintContact.opr" "TradePainterCaseinPaintProfile1.i1"
		;
connectAttr "TradePainterCaseinPaintGrainGauge.ocr" "TradePainterCaseinPaintProfile2.i1"
		;
connectAttr "TradePainterCaseinPaintBodyColour0.o" "TradePainterCaseinPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterCaseinPaintBodyColour1.o" "TradePainterCaseinPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterCaseinPaintBodyColour2.o" "TradePainterCaseinPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterCaseinPaintBodyColour3.o" "TradePainterCaseinPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterCaseinPaintGlaze.o1" "TradePainterCaseinPaintBodyColour0.i1"
		;
connectAttr "TradePainterCaseinPaintProcess.ocr" "TradePainterCaseinPaintBodyColour1.i1"
		;
connectAttr "TradePainterCaseinPaintContact.opr" "TradePainterCaseinPaintBodyColour2.i1"
		;
connectAttr "TradePainterCaseinPaintEdgeGauge.ocr" "TradePainterCaseinPaintBodyColour3.i1"
		;
connectAttr "TradePainterCaseinPaintBodyColour.o1" "TradePainterCaseinPaintPigment.v"
		;
connectAttr "TradePainterCaseinPaintBearing.o1" "TradePainterCaseinPaintScatter.v"
		;
connectAttr "TradePainterCaseinPaintPigment.oc" "TradePainterCaseinPaint.base_color"
		;
connectAttr "TradePainterCaseinPaintScatter.ocr" "TradePainterCaseinPaint.specular_roughness"
		;
connectAttr "TradePainterCaseinPaintStrike.o" "TradePainterCaseinPaint.n";
connectAttr "TradePainterCaseinPaintProfile.o1" "TradePainterCaseinPaintStrike.bv"
		;
connectAttr "TradePainterCaseinPaint.out" "TradePainterCaseinPaintSG.ss";
connectAttr "TradePainterCaseinPaintBenchShape.iog" "TradePainterCaseinPaintSG.dsm"
		 -na;
connectAttr "TradePainterCaseinPaintSG.msg" "materialInfo3.sg";
connectAttr "TradePainterCaseinPaintProfile.o1" "TradePainterCaseinPaintReading.i1x"
		;
connectAttr "TradePainterCaseinPaintScatter.ocr" "TradePainterCaseinPaintReading.i1y"
		;
connectAttr "TradePainterShellacBodyChart.o" "TradePainterShellacBody.uv";
connectAttr "TradePainterShellacBodyChart.ofs" "TradePainterShellacBody.fs";
connectAttr "TradePainterShellacBody.ocr" "TradePainterShellacBodyGauge.v";
connectAttr "TradePainterShellacProcessLayout.o" "TradePainterShellacProcess.uv"
		;
connectAttr "TradePainterShellacProcessLayout.ofs" "TradePainterShellacProcess.fs"
		;
connectAttr "TradePainterShellacInclusionChart.o" "TradePainterShellacInclusion.uv"
		;
connectAttr "TradePainterShellacInclusionChart.ofs" "TradePainterShellacInclusion.fs"
		;
connectAttr "TradePainterShellacInclusion.ocr" "TradePainterShellacInclusionGauge.v"
		;
connectAttr "TradePainterShellacGrainLayout.o" "TradePainterShellacGrain.uv";
connectAttr "TradePainterShellacGrainLayout.ofs" "TradePainterShellacGrain.fs";
connectAttr "TradePainterShellacEdgeChart.o" "TradePainterShellacEdge.uv";
connectAttr "TradePainterShellacEdgeChart.ofs" "TradePainterShellacEdge.fs";
connectAttr "TradePainterShellacEdge.ocr" "TradePainterShellacEdgeGauge.v";
connectAttr "TradePainterShellacProcess.ocr" "TradePainterShellacCover.v";
connectAttr "TradePainterShellacRaisedCoat0.o" "TradePainterShellacRaisedCoat.i1[0]"
		;
connectAttr "TradePainterShellacRaisedCoat1.o" "TradePainterShellacRaisedCoat.i1[1]"
		;
connectAttr "TradePainterShellacRaisedCoat2.o" "TradePainterShellacRaisedCoat.i1[2]"
		;
connectAttr "TradePainterShellacRaisedCoat3.o" "TradePainterShellacRaisedCoat.i1[3]"
		;
connectAttr "TradePainterShellacBodyGauge.ocr" "TradePainterShellacRaisedCoat0.i1"
		;
connectAttr "TradePainterShellacProcess.ocr" "TradePainterShellacRaisedCoat1.i1"
		;
connectAttr "TradePainterShellacInclusionGauge.ocr" "TradePainterShellacRaisedCoat2.i1"
		;
connectAttr "TradePainterShellacCover.ocr" "TradePainterShellacRaisedCoat3.i1";
connectAttr "TradePainterShellacInclusionGauge.ocr" "TradePainterShellacGround.c1r"
		;
connectAttr "TradePainterShellacBodyGauge.ocr" "TradePainterShellacGround.c2r";
connectAttr "TradePainterShellacCover.ocr" "TradePainterShellacGround.b";
connectAttr "TradePainterShellacGrain.ocr" "TradePainterShellacContact.c1r";
connectAttr "TradePainterShellacEdgeGauge.ocr" "TradePainterShellacContact.c2r";
connectAttr "TradePainterShellacProcess.ocr" "TradePainterShellacContact.b";
connectAttr "TradePainterShellacBearing0.o" "TradePainterShellacBearing.i1[0]";
connectAttr "TradePainterShellacBearing1.o" "TradePainterShellacBearing.i1[1]";
connectAttr "TradePainterShellacBearing2.o" "TradePainterShellacBearing.i1[2]";
connectAttr "TradePainterShellacBearing3.o" "TradePainterShellacBearing.i1[3]";
connectAttr "TradePainterShellacRaisedCoat.o1" "TradePainterShellacBearing0.i1";
connectAttr "TradePainterShellacContact.opr" "TradePainterShellacBearing1.i1";
connectAttr "TradePainterShellacEdgeGauge.ocr" "TradePainterShellacBearing2.i1";
connectAttr "TradePainterShellacInclusionGauge.ocr" "TradePainterShellacBearing3.i1"
		;
connectAttr "TradePainterShellacProfile0.o" "TradePainterShellacProfile.i1[0]";
connectAttr "TradePainterShellacProfile1.o" "TradePainterShellacProfile.i1[1]";
connectAttr "TradePainterShellacProfile2.o" "TradePainterShellacProfile.i1[2]";
connectAttr "TradePainterShellacRaisedCoat.o1" "TradePainterShellacProfile0.i1";
connectAttr "TradePainterShellacContact.opr" "TradePainterShellacProfile1.i1";
connectAttr "TradePainterShellacGrain.ocr" "TradePainterShellacProfile2.i1";
connectAttr "TradePainterShellacBodyColour0.o" "TradePainterShellacBodyColour.i1[0]"
		;
connectAttr "TradePainterShellacBodyColour1.o" "TradePainterShellacBodyColour.i1[1]"
		;
connectAttr "TradePainterShellacBodyColour2.o" "TradePainterShellacBodyColour.i1[2]"
		;
connectAttr "TradePainterShellacBodyColour3.o" "TradePainterShellacBodyColour.i1[3]"
		;
connectAttr "TradePainterShellacGround.opr" "TradePainterShellacBodyColour0.i1";
connectAttr "TradePainterShellacProcess.ocr" "TradePainterShellacBodyColour1.i1"
		;
connectAttr "TradePainterShellacContact.opr" "TradePainterShellacBodyColour2.i1"
		;
connectAttr "TradePainterShellacEdgeGauge.ocr" "TradePainterShellacBodyColour3.i1"
		;
connectAttr "TradePainterShellacBodyColour.o1" "TradePainterShellacPigment.v";
connectAttr "TradePainterShellacBearing.o1" "TradePainterShellacScatter.v";
connectAttr "TradePainterShellacPigment.oc" "TradePainterShellac.transmission_color"
		;
connectAttr "TradePainterShellacPigment.oc" "TradePainterShellac.base_color";
connectAttr "TradePainterShellacScatter.ocr" "TradePainterShellac.specular_roughness"
		;
connectAttr "TradePainterShellacStrike.o" "TradePainterShellac.n";
connectAttr "TradePainterShellacProfile.o1" "TradePainterShellacStrike.bv";
connectAttr "TradePainterShellac.out" "TradePainterShellacSG.ss";
connectAttr "TradePainterShellacBenchShape.iog" "TradePainterShellacSG.dsm" -na;
connectAttr "TradePainterShellacSG.msg" "materialInfo4.sg";
connectAttr "TradePainterShellacProfile.o1" "TradePainterShellacReading.i1x";
connectAttr "TradePainterShellacScatter.ocr" "TradePainterShellacReading.i1y";
connectAttr "TradePainterFrenchPolishBodyChart.o" "TradePainterFrenchPolishBody.uv"
		;
connectAttr "TradePainterFrenchPolishBodyChart.ofs" "TradePainterFrenchPolishBody.fs"
		;
connectAttr "TradePainterFrenchPolishBody.ocr" "TradePainterFrenchPolishBodyGauge.v"
		;
connectAttr "TradePainterFrenchPolishProcessLayout.o" "TradePainterFrenchPolishProcess.uv"
		;
connectAttr "TradePainterFrenchPolishProcessLayout.ofs" "TradePainterFrenchPolishProcess.fs"
		;
connectAttr "TradePainterFrenchPolishInclusionLayout.o" "TradePainterFrenchPolishInclusion.uv"
		;
connectAttr "TradePainterFrenchPolishInclusionLayout.ofs" "TradePainterFrenchPolishInclusion.fs"
		;
connectAttr "TradePainterFrenchPolishGrainLayout.o" "TradePainterFrenchPolishGrain.uv"
		;
connectAttr "TradePainterFrenchPolishGrainLayout.ofs" "TradePainterFrenchPolishGrain.fs"
		;
connectAttr "TradePainterFrenchPolishEdgeChart.o" "TradePainterFrenchPolishEdge.uv"
		;
connectAttr "TradePainterFrenchPolishEdgeChart.ofs" "TradePainterFrenchPolishEdge.fs"
		;
connectAttr "TradePainterFrenchPolishEdge.ocr" "TradePainterFrenchPolishEdgeGauge.v"
		;
connectAttr "TradePainterFrenchPolishBodyGauge.ocr" "TradePainterFrenchPolishCords.c1r"
		;
connectAttr "TradePainterFrenchPolishProcess.ocr" "TradePainterFrenchPolishCords.c2r"
		;
connectAttr "TradePainterFrenchPolishInclusion.ocr" "TradePainterFrenchPolishCords.b"
		;
connectAttr "TradePainterFrenchPolishSweep0.o" "TradePainterFrenchPolishSweep.i1[0]"
		;
connectAttr "TradePainterFrenchPolishSweep1.o" "TradePainterFrenchPolishSweep.i1[1]"
		;
connectAttr "TradePainterFrenchPolishSweep2.o" "TradePainterFrenchPolishSweep.i1[2]"
		;
connectAttr "TradePainterFrenchPolishCords.opr" "TradePainterFrenchPolishSweep0.i1"
		;
connectAttr "TradePainterFrenchPolishBodyGauge.ocr" "TradePainterFrenchPolishSweep1.i1"
		;
connectAttr "TradePainterFrenchPolishInclusion.ocr" "TradePainterFrenchPolishSweep2.i1"
		;
connectAttr "TradePainterFrenchPolishGather0.o" "TradePainterFrenchPolishGather.i1[0]"
		;
connectAttr "TradePainterFrenchPolishGather1.o" "TradePainterFrenchPolishGather.i1[1]"
		;
connectAttr "TradePainterFrenchPolishGather2.o" "TradePainterFrenchPolishGather.i1[2]"
		;
connectAttr "TradePainterFrenchPolishInclusion.ocr" "TradePainterFrenchPolishGather0.i1"
		;
connectAttr "TradePainterFrenchPolishProcess.ocr" "TradePainterFrenchPolishGather1.i1"
		;
connectAttr "TradePainterFrenchPolishBodyGauge.ocr" "TradePainterFrenchPolishGather2.i1"
		;
connectAttr "TradePainterFrenchPolishGrain.ocr" "TradePainterFrenchPolishContact.c1r"
		;
connectAttr "TradePainterFrenchPolishEdgeGauge.ocr" "TradePainterFrenchPolishContact.c2r"
		;
connectAttr "TradePainterFrenchPolishProcess.ocr" "TradePainterFrenchPolishContact.b"
		;
connectAttr "TradePainterFrenchPolishBearing0.o" "TradePainterFrenchPolishBearing.i1[0]"
		;
connectAttr "TradePainterFrenchPolishBearing1.o" "TradePainterFrenchPolishBearing.i1[1]"
		;
connectAttr "TradePainterFrenchPolishBearing2.o" "TradePainterFrenchPolishBearing.i1[2]"
		;
connectAttr "TradePainterFrenchPolishBearing3.o" "TradePainterFrenchPolishBearing.i1[3]"
		;
connectAttr "TradePainterFrenchPolishSweep.o1" "TradePainterFrenchPolishBearing0.i1"
		;
connectAttr "TradePainterFrenchPolishContact.opr" "TradePainterFrenchPolishBearing1.i1"
		;
connectAttr "TradePainterFrenchPolishEdgeGauge.ocr" "TradePainterFrenchPolishBearing2.i1"
		;
connectAttr "TradePainterFrenchPolishInclusion.ocr" "TradePainterFrenchPolishBearing3.i1"
		;
connectAttr "TradePainterFrenchPolishProfile0.o" "TradePainterFrenchPolishProfile.i1[0]"
		;
connectAttr "TradePainterFrenchPolishProfile1.o" "TradePainterFrenchPolishProfile.i1[1]"
		;
connectAttr "TradePainterFrenchPolishProfile2.o" "TradePainterFrenchPolishProfile.i1[2]"
		;
connectAttr "TradePainterFrenchPolishSweep.o1" "TradePainterFrenchPolishProfile0.i1"
		;
connectAttr "TradePainterFrenchPolishContact.opr" "TradePainterFrenchPolishProfile1.i1"
		;
connectAttr "TradePainterFrenchPolishGrain.ocr" "TradePainterFrenchPolishProfile2.i1"
		;
connectAttr "TradePainterFrenchPolishBodyColour0.o" "TradePainterFrenchPolishBodyColour.i1[0]"
		;
connectAttr "TradePainterFrenchPolishBodyColour1.o" "TradePainterFrenchPolishBodyColour.i1[1]"
		;
connectAttr "TradePainterFrenchPolishBodyColour2.o" "TradePainterFrenchPolishBodyColour.i1[2]"
		;
connectAttr "TradePainterFrenchPolishBodyColour3.o" "TradePainterFrenchPolishBodyColour.i1[3]"
		;
connectAttr "TradePainterFrenchPolishGather.o1" "TradePainterFrenchPolishBodyColour0.i1"
		;
connectAttr "TradePainterFrenchPolishProcess.ocr" "TradePainterFrenchPolishBodyColour1.i1"
		;
connectAttr "TradePainterFrenchPolishContact.opr" "TradePainterFrenchPolishBodyColour2.i1"
		;
connectAttr "TradePainterFrenchPolishEdgeGauge.ocr" "TradePainterFrenchPolishBodyColour3.i1"
		;
connectAttr "TradePainterFrenchPolishBodyColour.o1" "TradePainterFrenchPolishPigment.v"
		;
connectAttr "TradePainterFrenchPolishBearing.o1" "TradePainterFrenchPolishScatter.v"
		;
connectAttr "TradePainterFrenchPolishPigment.oc" "TradePainterFrenchPolish.base_color"
		;
connectAttr "TradePainterFrenchPolishScatter.ocr" "TradePainterFrenchPolish.specular_roughness"
		;
connectAttr "TradePainterFrenchPolishStrike.o" "TradePainterFrenchPolish.n";
connectAttr "TradePainterFrenchPolishProfile.o1" "TradePainterFrenchPolishStrike.bv"
		;
connectAttr "TradePainterFrenchPolish.out" "TradePainterFrenchPolishSG.ss";
connectAttr "TradePainterFrenchPolishBenchShape.iog" "TradePainterFrenchPolishSG.dsm"
		 -na;
connectAttr "TradePainterFrenchPolishSG.msg" "materialInfo5.sg";
connectAttr "TradePainterFrenchPolishProfile.o1" "TradePainterFrenchPolishReading.i1x"
		;
connectAttr "TradePainterFrenchPolishScatter.ocr" "TradePainterFrenchPolishReading.i1y"
		;
connectAttr "TradePainterCopalVarnishBodyLayout.o" "TradePainterCopalVarnishBody.uv"
		;
connectAttr "TradePainterCopalVarnishBodyLayout.ofs" "TradePainterCopalVarnishBody.fs"
		;
connectAttr "TradePainterCopalVarnishProcessChart.o" "TradePainterCopalVarnishProcess.uv"
		;
connectAttr "TradePainterCopalVarnishProcessChart.ofs" "TradePainterCopalVarnishProcess.fs"
		;
connectAttr "TradePainterCopalVarnishProcess.ocr" "TradePainterCopalVarnishProcessGauge.v"
		;
connectAttr "TradePainterCopalVarnishInclusionChart.o" "TradePainterCopalVarnishInclusion.uv"
		;
connectAttr "TradePainterCopalVarnishInclusionChart.ofs" "TradePainterCopalVarnishInclusion.fs"
		;
connectAttr "TradePainterCopalVarnishInclusion.ocr" "TradePainterCopalVarnishInclusionGauge.v"
		;
connectAttr "TradePainterCopalVarnishGrainLayout.o" "TradePainterCopalVarnishGrain.uv"
		;
connectAttr "TradePainterCopalVarnishGrainLayout.ofs" "TradePainterCopalVarnishGrain.fs"
		;
connectAttr "TradePainterCopalVarnishEdgeChart.o" "TradePainterCopalVarnishEdge.uv"
		;
connectAttr "TradePainterCopalVarnishEdgeChart.ofs" "TradePainterCopalVarnishEdge.fs"
		;
connectAttr "TradePainterCopalVarnishEdge.ocr" "TradePainterCopalVarnishEdgeGauge.v"
		;
connectAttr "TradePainterCopalVarnishProcessGauge.ocr" "TradePainterCopalVarnishCover.v"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat0.o" "TradePainterCopalVarnishRaisedCoat.i1[0]"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat1.o" "TradePainterCopalVarnishRaisedCoat.i1[1]"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat2.o" "TradePainterCopalVarnishRaisedCoat.i1[2]"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat3.o" "TradePainterCopalVarnishRaisedCoat.i1[3]"
		;
connectAttr "TradePainterCopalVarnishBody.ocr" "TradePainterCopalVarnishRaisedCoat0.i1"
		;
connectAttr "TradePainterCopalVarnishProcessGauge.ocr" "TradePainterCopalVarnishRaisedCoat1.i1"
		;
connectAttr "TradePainterCopalVarnishInclusionGauge.ocr" "TradePainterCopalVarnishRaisedCoat2.i1"
		;
connectAttr "TradePainterCopalVarnishCover.ocr" "TradePainterCopalVarnishRaisedCoat3.i1"
		;
connectAttr "TradePainterCopalVarnishInclusionGauge.ocr" "TradePainterCopalVarnishGround.c1r"
		;
connectAttr "TradePainterCopalVarnishBody.ocr" "TradePainterCopalVarnishGround.c2r"
		;
connectAttr "TradePainterCopalVarnishCover.ocr" "TradePainterCopalVarnishGround.b"
		;
connectAttr "TradePainterCopalVarnishGrain.ocr" "TradePainterCopalVarnishContact.c1r"
		;
connectAttr "TradePainterCopalVarnishEdgeGauge.ocr" "TradePainterCopalVarnishContact.c2r"
		;
connectAttr "TradePainterCopalVarnishProcessGauge.ocr" "TradePainterCopalVarnishContact.b"
		;
connectAttr "TradePainterCopalVarnishBearing0.o" "TradePainterCopalVarnishBearing.i1[0]"
		;
connectAttr "TradePainterCopalVarnishBearing1.o" "TradePainterCopalVarnishBearing.i1[1]"
		;
connectAttr "TradePainterCopalVarnishBearing2.o" "TradePainterCopalVarnishBearing.i1[2]"
		;
connectAttr "TradePainterCopalVarnishBearing3.o" "TradePainterCopalVarnishBearing.i1[3]"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat.o1" "TradePainterCopalVarnishBearing0.i1"
		;
connectAttr "TradePainterCopalVarnishContact.opr" "TradePainterCopalVarnishBearing1.i1"
		;
connectAttr "TradePainterCopalVarnishEdgeGauge.ocr" "TradePainterCopalVarnishBearing2.i1"
		;
connectAttr "TradePainterCopalVarnishInclusionGauge.ocr" "TradePainterCopalVarnishBearing3.i1"
		;
connectAttr "TradePainterCopalVarnishProfile0.o" "TradePainterCopalVarnishProfile.i1[0]"
		;
connectAttr "TradePainterCopalVarnishProfile1.o" "TradePainterCopalVarnishProfile.i1[1]"
		;
connectAttr "TradePainterCopalVarnishProfile2.o" "TradePainterCopalVarnishProfile.i1[2]"
		;
connectAttr "TradePainterCopalVarnishRaisedCoat.o1" "TradePainterCopalVarnishProfile0.i1"
		;
connectAttr "TradePainterCopalVarnishContact.opr" "TradePainterCopalVarnishProfile1.i1"
		;
connectAttr "TradePainterCopalVarnishGrain.ocr" "TradePainterCopalVarnishProfile2.i1"
		;
connectAttr "TradePainterCopalVarnishBodyColour0.o" "TradePainterCopalVarnishBodyColour.i1[0]"
		;
connectAttr "TradePainterCopalVarnishBodyColour1.o" "TradePainterCopalVarnishBodyColour.i1[1]"
		;
connectAttr "TradePainterCopalVarnishBodyColour2.o" "TradePainterCopalVarnishBodyColour.i1[2]"
		;
connectAttr "TradePainterCopalVarnishBodyColour3.o" "TradePainterCopalVarnishBodyColour.i1[3]"
		;
connectAttr "TradePainterCopalVarnishGround.opr" "TradePainterCopalVarnishBodyColour0.i1"
		;
connectAttr "TradePainterCopalVarnishProcessGauge.ocr" "TradePainterCopalVarnishBodyColour1.i1"
		;
connectAttr "TradePainterCopalVarnishContact.opr" "TradePainterCopalVarnishBodyColour2.i1"
		;
connectAttr "TradePainterCopalVarnishEdgeGauge.ocr" "TradePainterCopalVarnishBodyColour3.i1"
		;
connectAttr "TradePainterCopalVarnishBodyColour.o1" "TradePainterCopalVarnishPigment.v"
		;
connectAttr "TradePainterCopalVarnishBearing.o1" "TradePainterCopalVarnishScatter.v"
		;
connectAttr "TradePainterCopalVarnishPigment.oc" "TradePainterCopalVarnish.base_color"
		;
connectAttr "TradePainterCopalVarnishScatter.ocr" "TradePainterCopalVarnish.specular_roughness"
		;
connectAttr "TradePainterCopalVarnishStrike.o" "TradePainterCopalVarnish.n";
connectAttr "TradePainterCopalVarnishProfile.o1" "TradePainterCopalVarnishStrike.bv"
		;
connectAttr "TradePainterCopalVarnish.out" "TradePainterCopalVarnishSG.ss";
connectAttr "TradePainterCopalVarnishBenchShape.iog" "TradePainterCopalVarnishSG.dsm"
		 -na;
connectAttr "TradePainterCopalVarnishSG.msg" "materialInfo6.sg";
connectAttr "TradePainterCopalVarnishProfile.o1" "TradePainterCopalVarnishReading.i1x"
		;
connectAttr "TradePainterCopalVarnishScatter.ocr" "TradePainterCopalVarnishReading.i1y"
		;
connectAttr "TradePainterSpiritVarnishBodyChart.o" "TradePainterSpiritVarnishBody.uv"
		;
connectAttr "TradePainterSpiritVarnishBodyChart.ofs" "TradePainterSpiritVarnishBody.fs"
		;
connectAttr "TradePainterSpiritVarnishBody.ocr" "TradePainterSpiritVarnishBodyGauge.v"
		;
connectAttr "TradePainterSpiritVarnishProcessLayout.o" "TradePainterSpiritVarnishProcess.uv"
		;
connectAttr "TradePainterSpiritVarnishProcessLayout.ofs" "TradePainterSpiritVarnishProcess.fs"
		;
connectAttr "TradePainterSpiritVarnishInclusionChart.o" "TradePainterSpiritVarnishInclusion.uv"
		;
connectAttr "TradePainterSpiritVarnishInclusionChart.ofs" "TradePainterSpiritVarnishInclusion.fs"
		;
connectAttr "TradePainterSpiritVarnishInclusion.ocr" "TradePainterSpiritVarnishInclusionGauge.v"
		;
connectAttr "TradePainterSpiritVarnishGrainLayout.o" "TradePainterSpiritVarnishGrain.uv"
		;
connectAttr "TradePainterSpiritVarnishGrainLayout.ofs" "TradePainterSpiritVarnishGrain.fs"
		;
connectAttr "TradePainterSpiritVarnishEdgeChart.o" "TradePainterSpiritVarnishEdge.uv"
		;
connectAttr "TradePainterSpiritVarnishEdgeChart.ofs" "TradePainterSpiritVarnishEdge.fs"
		;
connectAttr "TradePainterSpiritVarnishEdge.ocr" "TradePainterSpiritVarnishEdgeGauge.v"
		;
connectAttr "TradePainterSpiritVarnishBodyGauge.ocr" "TradePainterSpiritVarnishCarry.c1r"
		;
connectAttr "TradePainterSpiritVarnishInclusionGauge.ocr" "TradePainterSpiritVarnishCarry.c2r"
		;
connectAttr "TradePainterSpiritVarnishProcess.ocr" "TradePainterSpiritVarnishCarry.b"
		;
connectAttr "TradePainterSpiritVarnishBristles0.o" "TradePainterSpiritVarnishBristles.i1[0]"
		;
connectAttr "TradePainterSpiritVarnishBristles1.o" "TradePainterSpiritVarnishBristles.i1[1]"
		;
connectAttr "TradePainterSpiritVarnishBristles2.o" "TradePainterSpiritVarnishBristles.i1[2]"
		;
connectAttr "TradePainterSpiritVarnishProcess.ocr" "TradePainterSpiritVarnishBristles0.i1"
		;
connectAttr "TradePainterSpiritVarnishCarry.opr" "TradePainterSpiritVarnishBristles1.i1"
		;
connectAttr "TradePainterSpiritVarnishInclusionGauge.ocr" "TradePainterSpiritVarnishBristles2.i1"
		;
connectAttr "TradePainterSpiritVarnishGlaze0.o" "TradePainterSpiritVarnishGlaze.i1[0]"
		;
connectAttr "TradePainterSpiritVarnishGlaze1.o" "TradePainterSpiritVarnishGlaze.i1[1]"
		;
connectAttr "TradePainterSpiritVarnishCarry.opr" "TradePainterSpiritVarnishGlaze0.i1"
		;
connectAttr "TradePainterSpiritVarnishBodyGauge.ocr" "TradePainterSpiritVarnishGlaze1.i1"
		;
connectAttr "TradePainterSpiritVarnishGrain.ocr" "TradePainterSpiritVarnishContact.c1r"
		;
connectAttr "TradePainterSpiritVarnishEdgeGauge.ocr" "TradePainterSpiritVarnishContact.c2r"
		;
connectAttr "TradePainterSpiritVarnishProcess.ocr" "TradePainterSpiritVarnishContact.b"
		;
connectAttr "TradePainterSpiritVarnishBearing0.o" "TradePainterSpiritVarnishBearing.i1[0]"
		;
connectAttr "TradePainterSpiritVarnishBearing1.o" "TradePainterSpiritVarnishBearing.i1[1]"
		;
connectAttr "TradePainterSpiritVarnishBearing2.o" "TradePainterSpiritVarnishBearing.i1[2]"
		;
connectAttr "TradePainterSpiritVarnishBearing3.o" "TradePainterSpiritVarnishBearing.i1[3]"
		;
connectAttr "TradePainterSpiritVarnishBristles.o1" "TradePainterSpiritVarnishBearing0.i1"
		;
connectAttr "TradePainterSpiritVarnishContact.opr" "TradePainterSpiritVarnishBearing1.i1"
		;
connectAttr "TradePainterSpiritVarnishEdgeGauge.ocr" "TradePainterSpiritVarnishBearing2.i1"
		;
connectAttr "TradePainterSpiritVarnishInclusionGauge.ocr" "TradePainterSpiritVarnishBearing3.i1"
		;
connectAttr "TradePainterSpiritVarnishProfile0.o" "TradePainterSpiritVarnishProfile.i1[0]"
		;
connectAttr "TradePainterSpiritVarnishProfile1.o" "TradePainterSpiritVarnishProfile.i1[1]"
		;
connectAttr "TradePainterSpiritVarnishProfile2.o" "TradePainterSpiritVarnishProfile.i1[2]"
		;
connectAttr "TradePainterSpiritVarnishBristles.o1" "TradePainterSpiritVarnishProfile0.i1"
		;
connectAttr "TradePainterSpiritVarnishContact.opr" "TradePainterSpiritVarnishProfile1.i1"
		;
connectAttr "TradePainterSpiritVarnishGrain.ocr" "TradePainterSpiritVarnishProfile2.i1"
		;
connectAttr "TradePainterSpiritVarnishBodyColour0.o" "TradePainterSpiritVarnishBodyColour.i1[0]"
		;
connectAttr "TradePainterSpiritVarnishBodyColour1.o" "TradePainterSpiritVarnishBodyColour.i1[1]"
		;
connectAttr "TradePainterSpiritVarnishBodyColour2.o" "TradePainterSpiritVarnishBodyColour.i1[2]"
		;
connectAttr "TradePainterSpiritVarnishBodyColour3.o" "TradePainterSpiritVarnishBodyColour.i1[3]"
		;
connectAttr "TradePainterSpiritVarnishGlaze.o1" "TradePainterSpiritVarnishBodyColour0.i1"
		;
connectAttr "TradePainterSpiritVarnishProcess.ocr" "TradePainterSpiritVarnishBodyColour1.i1"
		;
connectAttr "TradePainterSpiritVarnishContact.opr" "TradePainterSpiritVarnishBodyColour2.i1"
		;
connectAttr "TradePainterSpiritVarnishEdgeGauge.ocr" "TradePainterSpiritVarnishBodyColour3.i1"
		;
connectAttr "TradePainterSpiritVarnishBodyColour.o1" "TradePainterSpiritVarnishPigment.v"
		;
connectAttr "TradePainterSpiritVarnishBearing.o1" "TradePainterSpiritVarnishScatter.v"
		;
connectAttr "TradePainterSpiritVarnishPigment.oc" "TradePainterSpiritVarnish.base_color"
		;
connectAttr "TradePainterSpiritVarnishScatter.ocr" "TradePainterSpiritVarnish.specular_roughness"
		;
connectAttr "TradePainterSpiritVarnishStrike.o" "TradePainterSpiritVarnish.n";
connectAttr "TradePainterSpiritVarnishProfile.o1" "TradePainterSpiritVarnishStrike.bv"
		;
connectAttr "TradePainterSpiritVarnish.out" "TradePainterSpiritVarnishSG.ss";
connectAttr "TradePainterSpiritVarnishBenchShape.iog" "TradePainterSpiritVarnishSG.dsm"
		 -na;
connectAttr "TradePainterSpiritVarnishSG.msg" "materialInfo7.sg";
connectAttr "TradePainterSpiritVarnishProfile.o1" "TradePainterSpiritVarnishReading.i1x"
		;
connectAttr "TradePainterSpiritVarnishScatter.ocr" "TradePainterSpiritVarnishReading.i1y"
		;
connectAttr "TradePainterJapannedLacquerBodyLayout.o" "TradePainterJapannedLacquerBody.uv"
		;
connectAttr "TradePainterJapannedLacquerBodyLayout.ofs" "TradePainterJapannedLacquerBody.fs"
		;
connectAttr "TradePainterJapannedLacquerProcessLayout.o" "TradePainterJapannedLacquerProcess.uv"
		;
connectAttr "TradePainterJapannedLacquerProcessLayout.ofs" "TradePainterJapannedLacquerProcess.fs"
		;
connectAttr "TradePainterJapannedLacquerInclusionChart.o" "TradePainterJapannedLacquerInclusion.uv"
		;
connectAttr "TradePainterJapannedLacquerInclusionChart.ofs" "TradePainterJapannedLacquerInclusion.fs"
		;
connectAttr "TradePainterJapannedLacquerInclusion.ocr" "TradePainterJapannedLacquerInclusionGauge.v"
		;
connectAttr "TradePainterJapannedLacquerGrainLayout.o" "TradePainterJapannedLacquerGrain.uv"
		;
connectAttr "TradePainterJapannedLacquerGrainLayout.ofs" "TradePainterJapannedLacquerGrain.fs"
		;
connectAttr "TradePainterJapannedLacquerEdgeChart.o" "TradePainterJapannedLacquerEdge.uv"
		;
connectAttr "TradePainterJapannedLacquerEdgeChart.ofs" "TradePainterJapannedLacquerEdge.fs"
		;
connectAttr "TradePainterJapannedLacquerEdge.ocr" "TradePainterJapannedLacquerEdgeGauge.v"
		;
connectAttr "TradePainterJapannedLacquerBody.ocr" "TradePainterJapannedLacquerKeyway.v"
		;
connectAttr "TradePainterJapannedLacquerDam0.o" "TradePainterJapannedLacquerDam.i1[0]"
		;
connectAttr "TradePainterJapannedLacquerDam1.o" "TradePainterJapannedLacquerDam.i1[1]"
		;
connectAttr "TradePainterJapannedLacquerDam2.o" "TradePainterJapannedLacquerDam.i1[2]"
		;
connectAttr "TradePainterJapannedLacquerBody.ocr" "TradePainterJapannedLacquerDam0.i1"
		;
connectAttr "TradePainterJapannedLacquerProcess.ocr" "TradePainterJapannedLacquerDam1.i1"
		;
connectAttr "TradePainterJapannedLacquerInclusionGauge.ocr" "TradePainterJapannedLacquerDam2.i1"
		;
connectAttr "TradePainterJapannedLacquerProcess.ocr" "TradePainterJapannedLacquerSet.c1r"
		;
connectAttr "TradePainterJapannedLacquerInclusionGauge.ocr" "TradePainterJapannedLacquerSet.c2r"
		;
connectAttr "TradePainterJapannedLacquerKeyway.ocr" "TradePainterJapannedLacquerSet.b"
		;
connectAttr "TradePainterJapannedLacquerGrain.ocr" "TradePainterJapannedLacquerContact.c1r"
		;
connectAttr "TradePainterJapannedLacquerEdgeGauge.ocr" "TradePainterJapannedLacquerContact.c2r"
		;
connectAttr "TradePainterJapannedLacquerProcess.ocr" "TradePainterJapannedLacquerContact.b"
		;
connectAttr "TradePainterJapannedLacquerBearing0.o" "TradePainterJapannedLacquerBearing.i1[0]"
		;
connectAttr "TradePainterJapannedLacquerBearing1.o" "TradePainterJapannedLacquerBearing.i1[1]"
		;
connectAttr "TradePainterJapannedLacquerBearing2.o" "TradePainterJapannedLacquerBearing.i1[2]"
		;
connectAttr "TradePainterJapannedLacquerBearing3.o" "TradePainterJapannedLacquerBearing.i1[3]"
		;
connectAttr "TradePainterJapannedLacquerDam.o1" "TradePainterJapannedLacquerBearing0.i1"
		;
connectAttr "TradePainterJapannedLacquerContact.opr" "TradePainterJapannedLacquerBearing1.i1"
		;
connectAttr "TradePainterJapannedLacquerEdgeGauge.ocr" "TradePainterJapannedLacquerBearing2.i1"
		;
connectAttr "TradePainterJapannedLacquerInclusionGauge.ocr" "TradePainterJapannedLacquerBearing3.i1"
		;
connectAttr "TradePainterJapannedLacquerProfile0.o" "TradePainterJapannedLacquerProfile.i1[0]"
		;
connectAttr "TradePainterJapannedLacquerProfile1.o" "TradePainterJapannedLacquerProfile.i1[1]"
		;
connectAttr "TradePainterJapannedLacquerProfile2.o" "TradePainterJapannedLacquerProfile.i1[2]"
		;
connectAttr "TradePainterJapannedLacquerDam.o1" "TradePainterJapannedLacquerProfile0.i1"
		;
connectAttr "TradePainterJapannedLacquerContact.opr" "TradePainterJapannedLacquerProfile1.i1"
		;
connectAttr "TradePainterJapannedLacquerGrain.ocr" "TradePainterJapannedLacquerProfile2.i1"
		;
connectAttr "TradePainterJapannedLacquerBodyColour0.o" "TradePainterJapannedLacquerBodyColour.i1[0]"
		;
connectAttr "TradePainterJapannedLacquerBodyColour1.o" "TradePainterJapannedLacquerBodyColour.i1[1]"
		;
connectAttr "TradePainterJapannedLacquerBodyColour2.o" "TradePainterJapannedLacquerBodyColour.i1[2]"
		;
connectAttr "TradePainterJapannedLacquerBodyColour3.o" "TradePainterJapannedLacquerBodyColour.i1[3]"
		;
connectAttr "TradePainterJapannedLacquerSet.opr" "TradePainterJapannedLacquerBodyColour0.i1"
		;
connectAttr "TradePainterJapannedLacquerProcess.ocr" "TradePainterJapannedLacquerBodyColour1.i1"
		;
connectAttr "TradePainterJapannedLacquerContact.opr" "TradePainterJapannedLacquerBodyColour2.i1"
		;
connectAttr "TradePainterJapannedLacquerEdgeGauge.ocr" "TradePainterJapannedLacquerBodyColour3.i1"
		;
connectAttr "TradePainterJapannedLacquerBodyColour.o1" "TradePainterJapannedLacquerPigment.v"
		;
connectAttr "TradePainterJapannedLacquerBearing.o1" "TradePainterJapannedLacquerScatter.v"
		;
connectAttr "TradePainterJapannedLacquerPigment.oc" "TradePainterJapannedLacquer.base_color"
		;
connectAttr "TradePainterJapannedLacquerScatter.ocr" "TradePainterJapannedLacquer.specular_roughness"
		;
connectAttr "TradePainterJapannedLacquerStrike.o" "TradePainterJapannedLacquer.n"
		;
connectAttr "TradePainterJapannedLacquerProfile.o1" "TradePainterJapannedLacquerStrike.bv"
		;
connectAttr "TradePainterJapannedLacquer.out" "TradePainterJapannedLacquerSG.ss"
		;
connectAttr "TradePainterJapannedLacquerBenchShape.iog" "TradePainterJapannedLacquerSG.dsm"
		 -na;
connectAttr "TradePainterJapannedLacquerSG.msg" "materialInfo8.sg";
connectAttr "TradePainterJapannedLacquerProfile.o1" "TradePainterJapannedLacquerReading.i1x"
		;
connectAttr "TradePainterJapannedLacquerScatter.ocr" "TradePainterJapannedLacquerReading.i1y"
		;
connectAttr "TradePainterPaintedTinBodyLayout.o" "TradePainterPaintedTinBody.uv"
		;
connectAttr "TradePainterPaintedTinBodyLayout.ofs" "TradePainterPaintedTinBody.fs"
		;
connectAttr "TradePainterPaintedTinProcessLayout.o" "TradePainterPaintedTinProcess.uv"
		;
connectAttr "TradePainterPaintedTinProcessLayout.ofs" "TradePainterPaintedTinProcess.fs"
		;
connectAttr "TradePainterPaintedTinInclusionChart.o" "TradePainterPaintedTinInclusion.uv"
		;
connectAttr "TradePainterPaintedTinInclusionChart.ofs" "TradePainterPaintedTinInclusion.fs"
		;
connectAttr "TradePainterPaintedTinInclusion.ocr" "TradePainterPaintedTinInclusionGauge.v"
		;
connectAttr "TradePainterPaintedTinGrainLayout.o" "TradePainterPaintedTinGrain.uv"
		;
connectAttr "TradePainterPaintedTinGrainLayout.ofs" "TradePainterPaintedTinGrain.fs"
		;
connectAttr "TradePainterPaintedTinEdgeChart.o" "TradePainterPaintedTinEdge.uv";
connectAttr "TradePainterPaintedTinEdgeChart.ofs" "TradePainterPaintedTinEdge.fs"
		;
connectAttr "TradePainterPaintedTinEdge.ocr" "TradePainterPaintedTinEdgeGauge.v"
		;
connectAttr "TradePainterPaintedTinProcess.ocr" "TradePainterPaintedTinCover.v";
connectAttr "TradePainterPaintedTinRaisedCoat0.o" "TradePainterPaintedTinRaisedCoat.i1[0]"
		;
connectAttr "TradePainterPaintedTinRaisedCoat1.o" "TradePainterPaintedTinRaisedCoat.i1[1]"
		;
connectAttr "TradePainterPaintedTinRaisedCoat2.o" "TradePainterPaintedTinRaisedCoat.i1[2]"
		;
connectAttr "TradePainterPaintedTinRaisedCoat3.o" "TradePainterPaintedTinRaisedCoat.i1[3]"
		;
connectAttr "TradePainterPaintedTinBody.ocr" "TradePainterPaintedTinRaisedCoat0.i1"
		;
connectAttr "TradePainterPaintedTinProcess.ocr" "TradePainterPaintedTinRaisedCoat1.i1"
		;
connectAttr "TradePainterPaintedTinInclusionGauge.ocr" "TradePainterPaintedTinRaisedCoat2.i1"
		;
connectAttr "TradePainterPaintedTinCover.ocr" "TradePainterPaintedTinRaisedCoat3.i1"
		;
connectAttr "TradePainterPaintedTinInclusionGauge.ocr" "TradePainterPaintedTinGround.c1r"
		;
connectAttr "TradePainterPaintedTinBody.ocr" "TradePainterPaintedTinGround.c2r";
connectAttr "TradePainterPaintedTinCover.ocr" "TradePainterPaintedTinGround.b";
connectAttr "TradePainterPaintedTinGrain.ocr" "TradePainterPaintedTinContact.c1r"
		;
connectAttr "TradePainterPaintedTinEdgeGauge.ocr" "TradePainterPaintedTinContact.c2r"
		;
connectAttr "TradePainterPaintedTinProcess.ocr" "TradePainterPaintedTinContact.b"
		;
connectAttr "TradePainterPaintedTinBearing0.o" "TradePainterPaintedTinBearing.i1[0]"
		;
connectAttr "TradePainterPaintedTinBearing1.o" "TradePainterPaintedTinBearing.i1[1]"
		;
connectAttr "TradePainterPaintedTinBearing2.o" "TradePainterPaintedTinBearing.i1[2]"
		;
connectAttr "TradePainterPaintedTinBearing3.o" "TradePainterPaintedTinBearing.i1[3]"
		;
connectAttr "TradePainterPaintedTinRaisedCoat.o1" "TradePainterPaintedTinBearing0.i1"
		;
connectAttr "TradePainterPaintedTinContact.opr" "TradePainterPaintedTinBearing1.i1"
		;
connectAttr "TradePainterPaintedTinEdgeGauge.ocr" "TradePainterPaintedTinBearing2.i1"
		;
connectAttr "TradePainterPaintedTinInclusionGauge.ocr" "TradePainterPaintedTinBearing3.i1"
		;
connectAttr "TradePainterPaintedTinProfile0.o" "TradePainterPaintedTinProfile.i1[0]"
		;
connectAttr "TradePainterPaintedTinProfile1.o" "TradePainterPaintedTinProfile.i1[1]"
		;
connectAttr "TradePainterPaintedTinProfile2.o" "TradePainterPaintedTinProfile.i1[2]"
		;
connectAttr "TradePainterPaintedTinRaisedCoat.o1" "TradePainterPaintedTinProfile0.i1"
		;
connectAttr "TradePainterPaintedTinContact.opr" "TradePainterPaintedTinProfile1.i1"
		;
connectAttr "TradePainterPaintedTinGrain.ocr" "TradePainterPaintedTinProfile2.i1"
		;
connectAttr "TradePainterPaintedTinBodyColour0.o" "TradePainterPaintedTinBodyColour.i1[0]"
		;
connectAttr "TradePainterPaintedTinBodyColour1.o" "TradePainterPaintedTinBodyColour.i1[1]"
		;
connectAttr "TradePainterPaintedTinBodyColour2.o" "TradePainterPaintedTinBodyColour.i1[2]"
		;
connectAttr "TradePainterPaintedTinBodyColour3.o" "TradePainterPaintedTinBodyColour.i1[3]"
		;
connectAttr "TradePainterPaintedTinGround.opr" "TradePainterPaintedTinBodyColour0.i1"
		;
connectAttr "TradePainterPaintedTinProcess.ocr" "TradePainterPaintedTinBodyColour1.i1"
		;
connectAttr "TradePainterPaintedTinContact.opr" "TradePainterPaintedTinBodyColour2.i1"
		;
connectAttr "TradePainterPaintedTinEdgeGauge.ocr" "TradePainterPaintedTinBodyColour3.i1"
		;
connectAttr "TradePainterPaintedTinBodyColour.o1" "TradePainterPaintedTinPigment.v"
		;
connectAttr "TradePainterPaintedTinBearing.o1" "TradePainterPaintedTinScatter.v"
		;
connectAttr "TradePainterPaintedTinPigment.oc" "TradePainterPaintedTin.base_color"
		;
connectAttr "TradePainterPaintedTinScatter.ocr" "TradePainterPaintedTin.specular_roughness"
		;
connectAttr "TradePainterPaintedTinStrike.o" "TradePainterPaintedTin.n";
connectAttr "TradePainterPaintedTinProfile.o1" "TradePainterPaintedTinStrike.bv"
		;
connectAttr "TradePainterPaintedTin.out" "TradePainterPaintedTinSG.ss";
connectAttr "TradePainterPaintedTinBenchShape.iog" "TradePainterPaintedTinSG.dsm"
		 -na;
connectAttr "TradePainterPaintedTinSG.msg" "materialInfo9.sg";
connectAttr "TradePainterPaintedTinProfile.o1" "TradePainterPaintedTinReading.i1x"
		;
connectAttr "TradePainterPaintedTinScatter.ocr" "TradePainterPaintedTinReading.i1y"
		;
connectAttr "TradePainterEnamelPaintBodyChart.o" "TradePainterEnamelPaintBody.uv"
		;
connectAttr "TradePainterEnamelPaintBodyChart.ofs" "TradePainterEnamelPaintBody.fs"
		;
connectAttr "TradePainterEnamelPaintBody.ocr" "TradePainterEnamelPaintBodyGauge.v"
		;
connectAttr "TradePainterEnamelPaintProcessChart.o" "TradePainterEnamelPaintProcess.uv"
		;
connectAttr "TradePainterEnamelPaintProcessChart.ofs" "TradePainterEnamelPaintProcess.fs"
		;
connectAttr "TradePainterEnamelPaintProcess.ocr" "TradePainterEnamelPaintProcessGauge.v"
		;
connectAttr "TradePainterEnamelPaintInclusionChart.o" "TradePainterEnamelPaintInclusion.uv"
		;
connectAttr "TradePainterEnamelPaintInclusionChart.ofs" "TradePainterEnamelPaintInclusion.fs"
		;
connectAttr "TradePainterEnamelPaintInclusion.ocr" "TradePainterEnamelPaintInclusionGauge.v"
		;
connectAttr "TradePainterEnamelPaintGrainChart.o" "TradePainterEnamelPaintGrain.uv"
		;
connectAttr "TradePainterEnamelPaintGrainChart.ofs" "TradePainterEnamelPaintGrain.fs"
		;
connectAttr "TradePainterEnamelPaintGrain.ocr" "TradePainterEnamelPaintGrainGauge.v"
		;
connectAttr "TradePainterEnamelPaintEdgeChart.o" "TradePainterEnamelPaintEdge.uv"
		;
connectAttr "TradePainterEnamelPaintEdgeChart.ofs" "TradePainterEnamelPaintEdge.fs"
		;
connectAttr "TradePainterEnamelPaintEdge.ocr" "TradePainterEnamelPaintEdgeGauge.v"
		;
connectAttr "TradePainterEnamelPaintInclusionGauge.ocr" "TradePainterEnamelPaintFrit.v"
		;
connectAttr "TradePainterEnamelPaintPool0.o" "TradePainterEnamelPaintPool.i1[0]"
		;
connectAttr "TradePainterEnamelPaintPool1.o" "TradePainterEnamelPaintPool.i1[1]"
		;
connectAttr "TradePainterEnamelPaintPool2.o" "TradePainterEnamelPaintPool.i1[2]"
		;
connectAttr "TradePainterEnamelPaintBodyGauge.ocr" "TradePainterEnamelPaintPool0.i1"
		;
connectAttr "TradePainterEnamelPaintProcessGauge.ocr" "TradePainterEnamelPaintPool1.i1"
		;
connectAttr "TradePainterEnamelPaintFrit.ocr" "TradePainterEnamelPaintPool2.i1";
connectAttr "TradePainterEnamelPaintBodyGauge.ocr" "TradePainterEnamelPaintVitrify.c1r"
		;
connectAttr "TradePainterEnamelPaintProcessGauge.ocr" "TradePainterEnamelPaintVitrify.c2r"
		;
connectAttr "TradePainterEnamelPaintFrit.ocr" "TradePainterEnamelPaintVitrify.b"
		;
connectAttr "TradePainterEnamelPaintGrainGauge.ocr" "TradePainterEnamelPaintContact.c1r"
		;
connectAttr "TradePainterEnamelPaintEdgeGauge.ocr" "TradePainterEnamelPaintContact.c2r"
		;
connectAttr "TradePainterEnamelPaintProcessGauge.ocr" "TradePainterEnamelPaintContact.b"
		;
connectAttr "TradePainterEnamelPaintBearing0.o" "TradePainterEnamelPaintBearing.i1[0]"
		;
connectAttr "TradePainterEnamelPaintBearing1.o" "TradePainterEnamelPaintBearing.i1[1]"
		;
connectAttr "TradePainterEnamelPaintBearing2.o" "TradePainterEnamelPaintBearing.i1[2]"
		;
connectAttr "TradePainterEnamelPaintBearing3.o" "TradePainterEnamelPaintBearing.i1[3]"
		;
connectAttr "TradePainterEnamelPaintPool.o1" "TradePainterEnamelPaintBearing0.i1"
		;
connectAttr "TradePainterEnamelPaintContact.opr" "TradePainterEnamelPaintBearing1.i1"
		;
connectAttr "TradePainterEnamelPaintEdgeGauge.ocr" "TradePainterEnamelPaintBearing2.i1"
		;
connectAttr "TradePainterEnamelPaintInclusionGauge.ocr" "TradePainterEnamelPaintBearing3.i1"
		;
connectAttr "TradePainterEnamelPaintProfile0.o" "TradePainterEnamelPaintProfile.i1[0]"
		;
connectAttr "TradePainterEnamelPaintProfile1.o" "TradePainterEnamelPaintProfile.i1[1]"
		;
connectAttr "TradePainterEnamelPaintProfile2.o" "TradePainterEnamelPaintProfile.i1[2]"
		;
connectAttr "TradePainterEnamelPaintPool.o1" "TradePainterEnamelPaintProfile0.i1"
		;
connectAttr "TradePainterEnamelPaintContact.opr" "TradePainterEnamelPaintProfile1.i1"
		;
connectAttr "TradePainterEnamelPaintGrainGauge.ocr" "TradePainterEnamelPaintProfile2.i1"
		;
connectAttr "TradePainterEnamelPaintBodyColour0.o" "TradePainterEnamelPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterEnamelPaintBodyColour1.o" "TradePainterEnamelPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterEnamelPaintBodyColour2.o" "TradePainterEnamelPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterEnamelPaintBodyColour3.o" "TradePainterEnamelPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterEnamelPaintVitrify.opr" "TradePainterEnamelPaintBodyColour0.i1"
		;
connectAttr "TradePainterEnamelPaintProcessGauge.ocr" "TradePainterEnamelPaintBodyColour1.i1"
		;
connectAttr "TradePainterEnamelPaintContact.opr" "TradePainterEnamelPaintBodyColour2.i1"
		;
connectAttr "TradePainterEnamelPaintEdgeGauge.ocr" "TradePainterEnamelPaintBodyColour3.i1"
		;
connectAttr "TradePainterEnamelPaintBodyColour.o1" "TradePainterEnamelPaintPigment.v"
		;
connectAttr "TradePainterEnamelPaintBearing.o1" "TradePainterEnamelPaintScatter.v"
		;
connectAttr "TradePainterEnamelPaintPigment.oc" "TradePainterEnamelPaint.base_color"
		;
connectAttr "TradePainterEnamelPaintScatter.ocr" "TradePainterEnamelPaint.specular_roughness"
		;
connectAttr "TradePainterEnamelPaintStrike.o" "TradePainterEnamelPaint.n";
connectAttr "TradePainterEnamelPaintProfile.o1" "TradePainterEnamelPaintStrike.bv"
		;
connectAttr "TradePainterEnamelPaint.out" "TradePainterEnamelPaintSG.ss";
connectAttr "TradePainterEnamelPaintBenchShape.iog" "TradePainterEnamelPaintSG.dsm"
		 -na;
connectAttr "TradePainterEnamelPaintSG.msg" "materialInfo10.sg";
connectAttr "TradePainterEnamelPaintProfile.o1" "TradePainterEnamelPaintReading.i1x"
		;
connectAttr "TradePainterEnamelPaintScatter.ocr" "TradePainterEnamelPaintReading.i1y"
		;
connectAttr "TradePainterSignwritersSizeBodyLayout.o" "TradePainterSignwritersSizeBody.uv"
		;
connectAttr "TradePainterSignwritersSizeBodyLayout.ofs" "TradePainterSignwritersSizeBody.fs"
		;
connectAttr "TradePainterSignwritersSizeProcessLayout.o" "TradePainterSignwritersSizeProcess.uv"
		;
connectAttr "TradePainterSignwritersSizeProcessLayout.ofs" "TradePainterSignwritersSizeProcess.fs"
		;
connectAttr "TradePainterSignwritersSizeInclusionChart.o" "TradePainterSignwritersSizeInclusion.uv"
		;
connectAttr "TradePainterSignwritersSizeInclusionChart.ofs" "TradePainterSignwritersSizeInclusion.fs"
		;
connectAttr "TradePainterSignwritersSizeInclusion.ocr" "TradePainterSignwritersSizeInclusionGauge.v"
		;
connectAttr "TradePainterSignwritersSizeGrainLayout.o" "TradePainterSignwritersSizeGrain.uv"
		;
connectAttr "TradePainterSignwritersSizeGrainLayout.ofs" "TradePainterSignwritersSizeGrain.fs"
		;
connectAttr "TradePainterSignwritersSizeEdgeChart.o" "TradePainterSignwritersSizeEdge.uv"
		;
connectAttr "TradePainterSignwritersSizeEdgeChart.ofs" "TradePainterSignwritersSizeEdge.fs"
		;
connectAttr "TradePainterSignwritersSizeEdge.ocr" "TradePainterSignwritersSizeEdgeGauge.v"
		;
connectAttr "TradePainterSignwritersSizeBody.ocr" "TradePainterSignwritersSizeCarry.c1r"
		;
connectAttr "TradePainterSignwritersSizeInclusionGauge.ocr" "TradePainterSignwritersSizeCarry.c2r"
		;
connectAttr "TradePainterSignwritersSizeProcess.ocr" "TradePainterSignwritersSizeCarry.b"
		;
connectAttr "TradePainterSignwritersSizeBristles0.o" "TradePainterSignwritersSizeBristles.i1[0]"
		;
connectAttr "TradePainterSignwritersSizeBristles1.o" "TradePainterSignwritersSizeBristles.i1[1]"
		;
connectAttr "TradePainterSignwritersSizeBristles2.o" "TradePainterSignwritersSizeBristles.i1[2]"
		;
connectAttr "TradePainterSignwritersSizeProcess.ocr" "TradePainterSignwritersSizeBristles0.i1"
		;
connectAttr "TradePainterSignwritersSizeCarry.opr" "TradePainterSignwritersSizeBristles1.i1"
		;
connectAttr "TradePainterSignwritersSizeInclusionGauge.ocr" "TradePainterSignwritersSizeBristles2.i1"
		;
connectAttr "TradePainterSignwritersSizeGlaze0.o" "TradePainterSignwritersSizeGlaze.i1[0]"
		;
connectAttr "TradePainterSignwritersSizeGlaze1.o" "TradePainterSignwritersSizeGlaze.i1[1]"
		;
connectAttr "TradePainterSignwritersSizeCarry.opr" "TradePainterSignwritersSizeGlaze0.i1"
		;
connectAttr "TradePainterSignwritersSizeBody.ocr" "TradePainterSignwritersSizeGlaze1.i1"
		;
connectAttr "TradePainterSignwritersSizeGrain.ocr" "TradePainterSignwritersSizeContact.c1r"
		;
connectAttr "TradePainterSignwritersSizeEdgeGauge.ocr" "TradePainterSignwritersSizeContact.c2r"
		;
connectAttr "TradePainterSignwritersSizeProcess.ocr" "TradePainterSignwritersSizeContact.b"
		;
connectAttr "TradePainterSignwritersSizeBearing0.o" "TradePainterSignwritersSizeBearing.i1[0]"
		;
connectAttr "TradePainterSignwritersSizeBearing1.o" "TradePainterSignwritersSizeBearing.i1[1]"
		;
connectAttr "TradePainterSignwritersSizeBearing2.o" "TradePainterSignwritersSizeBearing.i1[2]"
		;
connectAttr "TradePainterSignwritersSizeBearing3.o" "TradePainterSignwritersSizeBearing.i1[3]"
		;
connectAttr "TradePainterSignwritersSizeBristles.o1" "TradePainterSignwritersSizeBearing0.i1"
		;
connectAttr "TradePainterSignwritersSizeContact.opr" "TradePainterSignwritersSizeBearing1.i1"
		;
connectAttr "TradePainterSignwritersSizeEdgeGauge.ocr" "TradePainterSignwritersSizeBearing2.i1"
		;
connectAttr "TradePainterSignwritersSizeInclusionGauge.ocr" "TradePainterSignwritersSizeBearing3.i1"
		;
connectAttr "TradePainterSignwritersSizeProfile0.o" "TradePainterSignwritersSizeProfile.i1[0]"
		;
connectAttr "TradePainterSignwritersSizeProfile1.o" "TradePainterSignwritersSizeProfile.i1[1]"
		;
connectAttr "TradePainterSignwritersSizeProfile2.o" "TradePainterSignwritersSizeProfile.i1[2]"
		;
connectAttr "TradePainterSignwritersSizeBristles.o1" "TradePainterSignwritersSizeProfile0.i1"
		;
connectAttr "TradePainterSignwritersSizeContact.opr" "TradePainterSignwritersSizeProfile1.i1"
		;
connectAttr "TradePainterSignwritersSizeGrain.ocr" "TradePainterSignwritersSizeProfile2.i1"
		;
connectAttr "TradePainterSignwritersSizeBodyColour0.o" "TradePainterSignwritersSizeBodyColour.i1[0]"
		;
connectAttr "TradePainterSignwritersSizeBodyColour1.o" "TradePainterSignwritersSizeBodyColour.i1[1]"
		;
connectAttr "TradePainterSignwritersSizeBodyColour2.o" "TradePainterSignwritersSizeBodyColour.i1[2]"
		;
connectAttr "TradePainterSignwritersSizeBodyColour3.o" "TradePainterSignwritersSizeBodyColour.i1[3]"
		;
connectAttr "TradePainterSignwritersSizeGlaze.o1" "TradePainterSignwritersSizeBodyColour0.i1"
		;
connectAttr "TradePainterSignwritersSizeProcess.ocr" "TradePainterSignwritersSizeBodyColour1.i1"
		;
connectAttr "TradePainterSignwritersSizeContact.opr" "TradePainterSignwritersSizeBodyColour2.i1"
		;
connectAttr "TradePainterSignwritersSizeEdgeGauge.ocr" "TradePainterSignwritersSizeBodyColour3.i1"
		;
connectAttr "TradePainterSignwritersSizeBodyColour.o1" "TradePainterSignwritersSizePigment.v"
		;
connectAttr "TradePainterSignwritersSizeBearing.o1" "TradePainterSignwritersSizeScatter.v"
		;
connectAttr "TradePainterSignwritersSizePigment.oc" "TradePainterSignwritersSize.base_color"
		;
connectAttr "TradePainterSignwritersSizeScatter.ocr" "TradePainterSignwritersSize.specular_roughness"
		;
connectAttr "TradePainterSignwritersSizeStrike.o" "TradePainterSignwritersSize.n"
		;
connectAttr "TradePainterSignwritersSizeProfile.o1" "TradePainterSignwritersSizeStrike.bv"
		;
connectAttr "TradePainterSignwritersSize.out" "TradePainterSignwritersSizeSG.ss"
		;
connectAttr "TradePainterSignwritersSizeBenchShape.iog" "TradePainterSignwritersSizeSG.dsm"
		 -na;
connectAttr "TradePainterSignwritersSizeSG.msg" "materialInfo11.sg";
connectAttr "TradePainterSignwritersSizeProfile.o1" "TradePainterSignwritersSizeReading.i1x"
		;
connectAttr "TradePainterSignwritersSizeScatter.ocr" "TradePainterSignwritersSizeReading.i1y"
		;
connectAttr "TradePainterBituminousCoatingBodyLayout.o" "TradePainterBituminousCoatingBody.uv"
		;
connectAttr "TradePainterBituminousCoatingBodyLayout.ofs" "TradePainterBituminousCoatingBody.fs"
		;
connectAttr "TradePainterBituminousCoatingProcessChart.o" "TradePainterBituminousCoatingProcess.uv"
		;
connectAttr "TradePainterBituminousCoatingProcessChart.ofs" "TradePainterBituminousCoatingProcess.fs"
		;
connectAttr "TradePainterBituminousCoatingProcess.ocr" "TradePainterBituminousCoatingProcessGauge.v"
		;
connectAttr "TradePainterBituminousCoatingInclusionChart.o" "TradePainterBituminousCoatingInclusion.uv"
		;
connectAttr "TradePainterBituminousCoatingInclusionChart.ofs" "TradePainterBituminousCoatingInclusion.fs"
		;
connectAttr "TradePainterBituminousCoatingInclusion.ocr" "TradePainterBituminousCoatingInclusionGauge.v"
		;
connectAttr "TradePainterBituminousCoatingGrainLayout.o" "TradePainterBituminousCoatingGrain.uv"
		;
connectAttr "TradePainterBituminousCoatingGrainLayout.ofs" "TradePainterBituminousCoatingGrain.fs"
		;
connectAttr "TradePainterBituminousCoatingEdgeChart.o" "TradePainterBituminousCoatingEdge.uv"
		;
connectAttr "TradePainterBituminousCoatingEdgeChart.ofs" "TradePainterBituminousCoatingEdge.fs"
		;
connectAttr "TradePainterBituminousCoatingEdge.ocr" "TradePainterBituminousCoatingEdgeGauge.v"
		;
connectAttr "TradePainterBituminousCoatingChill0.o" "TradePainterBituminousCoatingChill.i1[0]"
		;
connectAttr "TradePainterBituminousCoatingChill1.o" "TradePainterBituminousCoatingChill.i1[1]"
		;
connectAttr "TradePainterBituminousCoatingBody.ocr" "TradePainterBituminousCoatingChill0.i1"
		;
connectAttr "TradePainterBituminousCoatingInclusionGauge.ocr" "TradePainterBituminousCoatingChill1.i1"
		;
connectAttr "TradePainterBituminousCoatingChill.o1" "TradePainterBituminousCoatingGas.c1r"
		;
connectAttr "TradePainterBituminousCoatingProcessGauge.ocr" "TradePainterBituminousCoatingGas.c2r"
		;
connectAttr "TradePainterBituminousCoatingInclusionGauge.ocr" "TradePainterBituminousCoatingGas.b"
		;
connectAttr "TradePainterBituminousCoatingMelt0.o" "TradePainterBituminousCoatingMelt.i1[0]"
		;
connectAttr "TradePainterBituminousCoatingMelt1.o" "TradePainterBituminousCoatingMelt.i1[1]"
		;
connectAttr "TradePainterBituminousCoatingMelt2.o" "TradePainterBituminousCoatingMelt.i1[2]"
		;
connectAttr "TradePainterBituminousCoatingBody.ocr" "TradePainterBituminousCoatingMelt0.i1"
		;
connectAttr "TradePainterBituminousCoatingProcessGauge.ocr" "TradePainterBituminousCoatingMelt1.i1"
		;
connectAttr "TradePainterBituminousCoatingInclusionGauge.ocr" "TradePainterBituminousCoatingMelt2.i1"
		;
connectAttr "TradePainterBituminousCoatingGrain.ocr" "TradePainterBituminousCoatingContact.c1r"
		;
connectAttr "TradePainterBituminousCoatingEdgeGauge.ocr" "TradePainterBituminousCoatingContact.c2r"
		;
connectAttr "TradePainterBituminousCoatingProcessGauge.ocr" "TradePainterBituminousCoatingContact.b"
		;
connectAttr "TradePainterBituminousCoatingBearing0.o" "TradePainterBituminousCoatingBearing.i1[0]"
		;
connectAttr "TradePainterBituminousCoatingBearing1.o" "TradePainterBituminousCoatingBearing.i1[1]"
		;
connectAttr "TradePainterBituminousCoatingBearing2.o" "TradePainterBituminousCoatingBearing.i1[2]"
		;
connectAttr "TradePainterBituminousCoatingBearing3.o" "TradePainterBituminousCoatingBearing.i1[3]"
		;
connectAttr "TradePainterBituminousCoatingGas.opr" "TradePainterBituminousCoatingBearing0.i1"
		;
connectAttr "TradePainterBituminousCoatingContact.opr" "TradePainterBituminousCoatingBearing1.i1"
		;
connectAttr "TradePainterBituminousCoatingEdgeGauge.ocr" "TradePainterBituminousCoatingBearing2.i1"
		;
connectAttr "TradePainterBituminousCoatingInclusionGauge.ocr" "TradePainterBituminousCoatingBearing3.i1"
		;
connectAttr "TradePainterBituminousCoatingProfile0.o" "TradePainterBituminousCoatingProfile.i1[0]"
		;
connectAttr "TradePainterBituminousCoatingProfile1.o" "TradePainterBituminousCoatingProfile.i1[1]"
		;
connectAttr "TradePainterBituminousCoatingProfile2.o" "TradePainterBituminousCoatingProfile.i1[2]"
		;
connectAttr "TradePainterBituminousCoatingGas.opr" "TradePainterBituminousCoatingProfile0.i1"
		;
connectAttr "TradePainterBituminousCoatingContact.opr" "TradePainterBituminousCoatingProfile1.i1"
		;
connectAttr "TradePainterBituminousCoatingGrain.ocr" "TradePainterBituminousCoatingProfile2.i1"
		;
connectAttr "TradePainterBituminousCoatingBodyColour0.o" "TradePainterBituminousCoatingBodyColour.i1[0]"
		;
connectAttr "TradePainterBituminousCoatingBodyColour1.o" "TradePainterBituminousCoatingBodyColour.i1[1]"
		;
connectAttr "TradePainterBituminousCoatingBodyColour2.o" "TradePainterBituminousCoatingBodyColour.i1[2]"
		;
connectAttr "TradePainterBituminousCoatingBodyColour3.o" "TradePainterBituminousCoatingBodyColour.i1[3]"
		;
connectAttr "TradePainterBituminousCoatingMelt.o1" "TradePainterBituminousCoatingBodyColour0.i1"
		;
connectAttr "TradePainterBituminousCoatingProcessGauge.ocr" "TradePainterBituminousCoatingBodyColour1.i1"
		;
connectAttr "TradePainterBituminousCoatingContact.opr" "TradePainterBituminousCoatingBodyColour2.i1"
		;
connectAttr "TradePainterBituminousCoatingEdgeGauge.ocr" "TradePainterBituminousCoatingBodyColour3.i1"
		;
connectAttr "TradePainterBituminousCoatingBodyColour.o1" "TradePainterBituminousCoatingPigment.v"
		;
connectAttr "TradePainterBituminousCoatingBearing.o1" "TradePainterBituminousCoatingScatter.v"
		;
connectAttr "TradePainterBituminousCoatingPigment.oc" "TradePainterBituminousCoating.base_color"
		;
connectAttr "TradePainterBituminousCoatingScatter.ocr" "TradePainterBituminousCoating.specular_roughness"
		;
connectAttr "TradePainterBituminousCoatingStrike.o" "TradePainterBituminousCoating.n"
		;
connectAttr "TradePainterBituminousCoatingProfile.o1" "TradePainterBituminousCoatingStrike.bv"
		;
connectAttr "TradePainterBituminousCoating.out" "TradePainterBituminousCoatingSG.ss"
		;
connectAttr "TradePainterBituminousCoatingBenchShape.iog" "TradePainterBituminousCoatingSG.dsm"
		 -na;
connectAttr "TradePainterBituminousCoatingSG.msg" "materialInfo12.sg";
connectAttr "TradePainterBituminousCoatingProfile.o1" "TradePainterBituminousCoatingReading.i1x"
		;
connectAttr "TradePainterBituminousCoatingScatter.ocr" "TradePainterBituminousCoatingReading.i1y"
		;
connectAttr "TradePainterTarredTimberBodyLayout.o" "TradePainterTarredTimberBody.uv"
		;
connectAttr "TradePainterTarredTimberBodyLayout.ofs" "TradePainterTarredTimberBody.fs"
		;
connectAttr "TradePainterTarredTimberProcessLayout.o" "TradePainterTarredTimberProcess.uv"
		;
connectAttr "TradePainterTarredTimberProcessLayout.ofs" "TradePainterTarredTimberProcess.fs"
		;
connectAttr "TradePainterTarredTimberInclusionChart.o" "TradePainterTarredTimberInclusion.uv"
		;
connectAttr "TradePainterTarredTimberInclusionChart.ofs" "TradePainterTarredTimberInclusion.fs"
		;
connectAttr "TradePainterTarredTimberInclusion.ocr" "TradePainterTarredTimberInclusionGauge.v"
		;
connectAttr "TradePainterTarredTimberGrainLayout.o" "TradePainterTarredTimberGrain.uv"
		;
connectAttr "TradePainterTarredTimberGrainLayout.ofs" "TradePainterTarredTimberGrain.fs"
		;
connectAttr "TradePainterTarredTimberEdgeChart.o" "TradePainterTarredTimberEdge.uv"
		;
connectAttr "TradePainterTarredTimberEdgeChart.ofs" "TradePainterTarredTimberEdge.fs"
		;
connectAttr "TradePainterTarredTimberEdge.ocr" "TradePainterTarredTimberEdgeGauge.v"
		;
connectAttr "TradePainterTarredTimberProcess.ocr" "TradePainterTarredTimberCover.v"
		;
connectAttr "TradePainterTarredTimberRaisedCoat0.o" "TradePainterTarredTimberRaisedCoat.i1[0]"
		;
connectAttr "TradePainterTarredTimberRaisedCoat1.o" "TradePainterTarredTimberRaisedCoat.i1[1]"
		;
connectAttr "TradePainterTarredTimberRaisedCoat2.o" "TradePainterTarredTimberRaisedCoat.i1[2]"
		;
connectAttr "TradePainterTarredTimberRaisedCoat3.o" "TradePainterTarredTimberRaisedCoat.i1[3]"
		;
connectAttr "TradePainterTarredTimberBody.ocr" "TradePainterTarredTimberRaisedCoat0.i1"
		;
connectAttr "TradePainterTarredTimberProcess.ocr" "TradePainterTarredTimberRaisedCoat1.i1"
		;
connectAttr "TradePainterTarredTimberInclusionGauge.ocr" "TradePainterTarredTimberRaisedCoat2.i1"
		;
connectAttr "TradePainterTarredTimberCover.ocr" "TradePainterTarredTimberRaisedCoat3.i1"
		;
connectAttr "TradePainterTarredTimberInclusionGauge.ocr" "TradePainterTarredTimberGround.c1r"
		;
connectAttr "TradePainterTarredTimberBody.ocr" "TradePainterTarredTimberGround.c2r"
		;
connectAttr "TradePainterTarredTimberCover.ocr" "TradePainterTarredTimberGround.b"
		;
connectAttr "TradePainterTarredTimberGrain.ocr" "TradePainterTarredTimberContact.c1r"
		;
connectAttr "TradePainterTarredTimberEdgeGauge.ocr" "TradePainterTarredTimberContact.c2r"
		;
connectAttr "TradePainterTarredTimberProcess.ocr" "TradePainterTarredTimberContact.b"
		;
connectAttr "TradePainterTarredTimberBearing0.o" "TradePainterTarredTimberBearing.i1[0]"
		;
connectAttr "TradePainterTarredTimberBearing1.o" "TradePainterTarredTimberBearing.i1[1]"
		;
connectAttr "TradePainterTarredTimberBearing2.o" "TradePainterTarredTimberBearing.i1[2]"
		;
connectAttr "TradePainterTarredTimberBearing3.o" "TradePainterTarredTimberBearing.i1[3]"
		;
connectAttr "TradePainterTarredTimberRaisedCoat.o1" "TradePainterTarredTimberBearing0.i1"
		;
connectAttr "TradePainterTarredTimberContact.opr" "TradePainterTarredTimberBearing1.i1"
		;
connectAttr "TradePainterTarredTimberEdgeGauge.ocr" "TradePainterTarredTimberBearing2.i1"
		;
connectAttr "TradePainterTarredTimberInclusionGauge.ocr" "TradePainterTarredTimberBearing3.i1"
		;
connectAttr "TradePainterTarredTimberProfile0.o" "TradePainterTarredTimberProfile.i1[0]"
		;
connectAttr "TradePainterTarredTimberProfile1.o" "TradePainterTarredTimberProfile.i1[1]"
		;
connectAttr "TradePainterTarredTimberProfile2.o" "TradePainterTarredTimberProfile.i1[2]"
		;
connectAttr "TradePainterTarredTimberRaisedCoat.o1" "TradePainterTarredTimberProfile0.i1"
		;
connectAttr "TradePainterTarredTimberContact.opr" "TradePainterTarredTimberProfile1.i1"
		;
connectAttr "TradePainterTarredTimberGrain.ocr" "TradePainterTarredTimberProfile2.i1"
		;
connectAttr "TradePainterTarredTimberBodyColour0.o" "TradePainterTarredTimberBodyColour.i1[0]"
		;
connectAttr "TradePainterTarredTimberBodyColour1.o" "TradePainterTarredTimberBodyColour.i1[1]"
		;
connectAttr "TradePainterTarredTimberBodyColour2.o" "TradePainterTarredTimberBodyColour.i1[2]"
		;
connectAttr "TradePainterTarredTimberBodyColour3.o" "TradePainterTarredTimberBodyColour.i1[3]"
		;
connectAttr "TradePainterTarredTimberGround.opr" "TradePainterTarredTimberBodyColour0.i1"
		;
connectAttr "TradePainterTarredTimberProcess.ocr" "TradePainterTarredTimberBodyColour1.i1"
		;
connectAttr "TradePainterTarredTimberContact.opr" "TradePainterTarredTimberBodyColour2.i1"
		;
connectAttr "TradePainterTarredTimberEdgeGauge.ocr" "TradePainterTarredTimberBodyColour3.i1"
		;
connectAttr "TradePainterTarredTimberBodyColour.o1" "TradePainterTarredTimberPigment.v"
		;
connectAttr "TradePainterTarredTimberBearing.o1" "TradePainterTarredTimberScatter.v"
		;
connectAttr "TradePainterTarredTimberPigment.oc" "TradePainterTarredTimber.base_color"
		;
connectAttr "TradePainterTarredTimberScatter.ocr" "TradePainterTarredTimber.specular_roughness"
		;
connectAttr "TradePainterTarredTimberStrike.o" "TradePainterTarredTimber.n";
connectAttr "TradePainterTarredTimberProfile.o1" "TradePainterTarredTimberStrike.bv"
		;
connectAttr "TradePainterTarredTimber.out" "TradePainterTarredTimberSG.ss";
connectAttr "TradePainterTarredTimberBenchShape.iog" "TradePainterTarredTimberSG.dsm"
		 -na;
connectAttr "TradePainterTarredTimberSG.msg" "materialInfo13.sg";
connectAttr "TradePainterTarredTimberProfile.o1" "TradePainterTarredTimberReading.i1x"
		;
connectAttr "TradePainterTarredTimberScatter.ocr" "TradePainterTarredTimberReading.i1y"
		;
connectAttr "TradePainterWaxPolishBodyLayout.o" "TradePainterWaxPolishBody.uv";
connectAttr "TradePainterWaxPolishBodyLayout.ofs" "TradePainterWaxPolishBody.fs"
		;
connectAttr "TradePainterWaxPolishProcessLayout.o" "TradePainterWaxPolishProcess.uv"
		;
connectAttr "TradePainterWaxPolishProcessLayout.ofs" "TradePainterWaxPolishProcess.fs"
		;
connectAttr "TradePainterWaxPolishInclusionChart.o" "TradePainterWaxPolishInclusion.uv"
		;
connectAttr "TradePainterWaxPolishInclusionChart.ofs" "TradePainterWaxPolishInclusion.fs"
		;
connectAttr "TradePainterWaxPolishInclusion.ocr" "TradePainterWaxPolishInclusionGauge.v"
		;
connectAttr "TradePainterWaxPolishGrainLayout.o" "TradePainterWaxPolishGrain.uv"
		;
connectAttr "TradePainterWaxPolishGrainLayout.ofs" "TradePainterWaxPolishGrain.fs"
		;
connectAttr "TradePainterWaxPolishEdgeChart.o" "TradePainterWaxPolishEdge.uv";
connectAttr "TradePainterWaxPolishEdgeChart.ofs" "TradePainterWaxPolishEdge.fs";
connectAttr "TradePainterWaxPolishEdge.ocr" "TradePainterWaxPolishEdgeGauge.v";
connectAttr "TradePainterWaxPolishPores0.o" "TradePainterWaxPolishPores.i1[0]";
connectAttr "TradePainterWaxPolishPores1.o" "TradePainterWaxPolishPores.i1[1]";
connectAttr "TradePainterWaxPolishPores2.o" "TradePainterWaxPolishPores.i1[2]";
connectAttr "TradePainterWaxPolishBody.ocr" "TradePainterWaxPolishPores0.i1";
connectAttr "TradePainterWaxPolishProcess.ocr" "TradePainterWaxPolishPores1.i1";
connectAttr "TradePainterWaxPolishInclusionGauge.ocr" "TradePainterWaxPolishPores2.i1"
		;
connectAttr "TradePainterWaxPolishBody.ocr" "TradePainterWaxPolishRay.c1r";
connectAttr "TradePainterWaxPolishProcess.ocr" "TradePainterWaxPolishRay.c2r";
connectAttr "TradePainterWaxPolishInclusionGauge.ocr" "TradePainterWaxPolishRay.b"
		;
connectAttr "TradePainterWaxPolishGrain.ocr" "TradePainterWaxPolishContact.c1r";
connectAttr "TradePainterWaxPolishEdgeGauge.ocr" "TradePainterWaxPolishContact.c2r"
		;
connectAttr "TradePainterWaxPolishProcess.ocr" "TradePainterWaxPolishContact.b";
connectAttr "TradePainterWaxPolishBearing0.o" "TradePainterWaxPolishBearing.i1[0]"
		;
connectAttr "TradePainterWaxPolishBearing1.o" "TradePainterWaxPolishBearing.i1[1]"
		;
connectAttr "TradePainterWaxPolishBearing2.o" "TradePainterWaxPolishBearing.i1[2]"
		;
connectAttr "TradePainterWaxPolishBearing3.o" "TradePainterWaxPolishBearing.i1[3]"
		;
connectAttr "TradePainterWaxPolishPores.o1" "TradePainterWaxPolishBearing0.i1";
connectAttr "TradePainterWaxPolishContact.opr" "TradePainterWaxPolishBearing1.i1"
		;
connectAttr "TradePainterWaxPolishEdgeGauge.ocr" "TradePainterWaxPolishBearing2.i1"
		;
connectAttr "TradePainterWaxPolishInclusionGauge.ocr" "TradePainterWaxPolishBearing3.i1"
		;
connectAttr "TradePainterWaxPolishProfile0.o" "TradePainterWaxPolishProfile.i1[0]"
		;
connectAttr "TradePainterWaxPolishProfile1.o" "TradePainterWaxPolishProfile.i1[1]"
		;
connectAttr "TradePainterWaxPolishProfile2.o" "TradePainterWaxPolishProfile.i1[2]"
		;
connectAttr "TradePainterWaxPolishPores.o1" "TradePainterWaxPolishProfile0.i1";
connectAttr "TradePainterWaxPolishContact.opr" "TradePainterWaxPolishProfile1.i1"
		;
connectAttr "TradePainterWaxPolishGrain.ocr" "TradePainterWaxPolishProfile2.i1";
connectAttr "TradePainterWaxPolishBodyColour0.o" "TradePainterWaxPolishBodyColour.i1[0]"
		;
connectAttr "TradePainterWaxPolishBodyColour1.o" "TradePainterWaxPolishBodyColour.i1[1]"
		;
connectAttr "TradePainterWaxPolishBodyColour2.o" "TradePainterWaxPolishBodyColour.i1[2]"
		;
connectAttr "TradePainterWaxPolishBodyColour3.o" "TradePainterWaxPolishBodyColour.i1[3]"
		;
connectAttr "TradePainterWaxPolishRay.opr" "TradePainterWaxPolishBodyColour0.i1"
		;
connectAttr "TradePainterWaxPolishProcess.ocr" "TradePainterWaxPolishBodyColour1.i1"
		;
connectAttr "TradePainterWaxPolishContact.opr" "TradePainterWaxPolishBodyColour2.i1"
		;
connectAttr "TradePainterWaxPolishEdgeGauge.ocr" "TradePainterWaxPolishBodyColour3.i1"
		;
connectAttr "TradePainterWaxPolishBodyColour.o1" "TradePainterWaxPolishPigment.v"
		;
connectAttr "TradePainterWaxPolishBearing.o1" "TradePainterWaxPolishScatter.v";
connectAttr "TradePainterWaxPolishPigment.oc" "TradePainterWaxPolish.base_color"
		;
connectAttr "TradePainterWaxPolishScatter.ocr" "TradePainterWaxPolish.specular_roughness"
		;
connectAttr "TradePainterWaxPolishStrike.o" "TradePainterWaxPolish.n";
connectAttr "TradePainterWaxPolishProfile.o1" "TradePainterWaxPolishStrike.bv";
connectAttr "TradePainterWaxPolish.out" "TradePainterWaxPolishSG.ss";
connectAttr "TradePainterWaxPolishBenchShape.iog" "TradePainterWaxPolishSG.dsm" 
		-na;
connectAttr "TradePainterWaxPolishSG.msg" "materialInfo14.sg";
connectAttr "TradePainterWaxPolishProfile.o1" "TradePainterWaxPolishReading.i1x"
		;
connectAttr "TradePainterWaxPolishScatter.ocr" "TradePainterWaxPolishReading.i1y"
		;
connectAttr "TradePainterEbonisedWoodBodyChart.o" "TradePainterEbonisedWoodBody.uv"
		;
connectAttr "TradePainterEbonisedWoodBodyChart.ofs" "TradePainterEbonisedWoodBody.fs"
		;
connectAttr "TradePainterEbonisedWoodBody.ocr" "TradePainterEbonisedWoodBodyGauge.v"
		;
connectAttr "TradePainterEbonisedWoodProcessLayout.o" "TradePainterEbonisedWoodProcess.uv"
		;
connectAttr "TradePainterEbonisedWoodProcessLayout.ofs" "TradePainterEbonisedWoodProcess.fs"
		;
connectAttr "TradePainterEbonisedWoodInclusionChart.o" "TradePainterEbonisedWoodInclusion.uv"
		;
connectAttr "TradePainterEbonisedWoodInclusionChart.ofs" "TradePainterEbonisedWoodInclusion.fs"
		;
connectAttr "TradePainterEbonisedWoodInclusion.ocr" "TradePainterEbonisedWoodInclusionGauge.v"
		;
connectAttr "TradePainterEbonisedWoodGrainLayout.o" "TradePainterEbonisedWoodGrain.uv"
		;
connectAttr "TradePainterEbonisedWoodGrainLayout.ofs" "TradePainterEbonisedWoodGrain.fs"
		;
connectAttr "TradePainterEbonisedWoodEdgeChart.o" "TradePainterEbonisedWoodEdge.uv"
		;
connectAttr "TradePainterEbonisedWoodEdgeChart.ofs" "TradePainterEbonisedWoodEdge.fs"
		;
connectAttr "TradePainterEbonisedWoodEdge.ocr" "TradePainterEbonisedWoodEdgeGauge.v"
		;
connectAttr "TradePainterEbonisedWoodPores0.o" "TradePainterEbonisedWoodPores.i1[0]"
		;
connectAttr "TradePainterEbonisedWoodPores1.o" "TradePainterEbonisedWoodPores.i1[1]"
		;
connectAttr "TradePainterEbonisedWoodPores2.o" "TradePainterEbonisedWoodPores.i1[2]"
		;
connectAttr "TradePainterEbonisedWoodBodyGauge.ocr" "TradePainterEbonisedWoodPores0.i1"
		;
connectAttr "TradePainterEbonisedWoodProcess.ocr" "TradePainterEbonisedWoodPores1.i1"
		;
connectAttr "TradePainterEbonisedWoodInclusionGauge.ocr" "TradePainterEbonisedWoodPores2.i1"
		;
connectAttr "TradePainterEbonisedWoodBodyGauge.ocr" "TradePainterEbonisedWoodRay.c1r"
		;
connectAttr "TradePainterEbonisedWoodProcess.ocr" "TradePainterEbonisedWoodRay.c2r"
		;
connectAttr "TradePainterEbonisedWoodInclusionGauge.ocr" "TradePainterEbonisedWoodRay.b"
		;
connectAttr "TradePainterEbonisedWoodGrain.ocr" "TradePainterEbonisedWoodContact.c1r"
		;
connectAttr "TradePainterEbonisedWoodEdgeGauge.ocr" "TradePainterEbonisedWoodContact.c2r"
		;
connectAttr "TradePainterEbonisedWoodProcess.ocr" "TradePainterEbonisedWoodContact.b"
		;
connectAttr "TradePainterEbonisedWoodBearing0.o" "TradePainterEbonisedWoodBearing.i1[0]"
		;
connectAttr "TradePainterEbonisedWoodBearing1.o" "TradePainterEbonisedWoodBearing.i1[1]"
		;
connectAttr "TradePainterEbonisedWoodBearing2.o" "TradePainterEbonisedWoodBearing.i1[2]"
		;
connectAttr "TradePainterEbonisedWoodBearing3.o" "TradePainterEbonisedWoodBearing.i1[3]"
		;
connectAttr "TradePainterEbonisedWoodPores.o1" "TradePainterEbonisedWoodBearing0.i1"
		;
connectAttr "TradePainterEbonisedWoodContact.opr" "TradePainterEbonisedWoodBearing1.i1"
		;
connectAttr "TradePainterEbonisedWoodEdgeGauge.ocr" "TradePainterEbonisedWoodBearing2.i1"
		;
connectAttr "TradePainterEbonisedWoodInclusionGauge.ocr" "TradePainterEbonisedWoodBearing3.i1"
		;
connectAttr "TradePainterEbonisedWoodProfile0.o" "TradePainterEbonisedWoodProfile.i1[0]"
		;
connectAttr "TradePainterEbonisedWoodProfile1.o" "TradePainterEbonisedWoodProfile.i1[1]"
		;
connectAttr "TradePainterEbonisedWoodProfile2.o" "TradePainterEbonisedWoodProfile.i1[2]"
		;
connectAttr "TradePainterEbonisedWoodPores.o1" "TradePainterEbonisedWoodProfile0.i1"
		;
connectAttr "TradePainterEbonisedWoodContact.opr" "TradePainterEbonisedWoodProfile1.i1"
		;
connectAttr "TradePainterEbonisedWoodGrain.ocr" "TradePainterEbonisedWoodProfile2.i1"
		;
connectAttr "TradePainterEbonisedWoodBodyColour0.o" "TradePainterEbonisedWoodBodyColour.i1[0]"
		;
connectAttr "TradePainterEbonisedWoodBodyColour1.o" "TradePainterEbonisedWoodBodyColour.i1[1]"
		;
connectAttr "TradePainterEbonisedWoodBodyColour2.o" "TradePainterEbonisedWoodBodyColour.i1[2]"
		;
connectAttr "TradePainterEbonisedWoodBodyColour3.o" "TradePainterEbonisedWoodBodyColour.i1[3]"
		;
connectAttr "TradePainterEbonisedWoodRay.opr" "TradePainterEbonisedWoodBodyColour0.i1"
		;
connectAttr "TradePainterEbonisedWoodProcess.ocr" "TradePainterEbonisedWoodBodyColour1.i1"
		;
connectAttr "TradePainterEbonisedWoodContact.opr" "TradePainterEbonisedWoodBodyColour2.i1"
		;
connectAttr "TradePainterEbonisedWoodEdgeGauge.ocr" "TradePainterEbonisedWoodBodyColour3.i1"
		;
connectAttr "TradePainterEbonisedWoodBodyColour.o1" "TradePainterEbonisedWoodPigment.v"
		;
connectAttr "TradePainterEbonisedWoodBearing.o1" "TradePainterEbonisedWoodScatter.v"
		;
connectAttr "TradePainterEbonisedWoodPigment.oc" "TradePainterEbonisedWood.base_color"
		;
connectAttr "TradePainterEbonisedWoodScatter.ocr" "TradePainterEbonisedWood.specular_roughness"
		;
connectAttr "TradePainterEbonisedWoodStrike.o" "TradePainterEbonisedWood.n";
connectAttr "TradePainterEbonisedWoodProfile.o1" "TradePainterEbonisedWoodStrike.bv"
		;
connectAttr "TradePainterEbonisedWood.out" "TradePainterEbonisedWoodSG.ss";
connectAttr "TradePainterEbonisedWoodBenchShape.iog" "TradePainterEbonisedWoodSG.dsm"
		 -na;
connectAttr "TradePainterEbonisedWoodSG.msg" "materialInfo15.sg";
connectAttr "TradePainterEbonisedWoodProfile.o1" "TradePainterEbonisedWoodReading.i1x"
		;
connectAttr "TradePainterEbonisedWoodScatter.ocr" "TradePainterEbonisedWoodReading.i1y"
		;
connectAttr "TradePainterWalnutStainBodyChart.o" "TradePainterWalnutStainBody.uv"
		;
connectAttr "TradePainterWalnutStainBodyChart.ofs" "TradePainterWalnutStainBody.fs"
		;
connectAttr "TradePainterWalnutStainBody.ocr" "TradePainterWalnutStainBodyGauge.v"
		;
connectAttr "TradePainterWalnutStainProcessLayout.o" "TradePainterWalnutStainProcess.uv"
		;
connectAttr "TradePainterWalnutStainProcessLayout.ofs" "TradePainterWalnutStainProcess.fs"
		;
connectAttr "TradePainterWalnutStainInclusionChart.o" "TradePainterWalnutStainInclusion.uv"
		;
connectAttr "TradePainterWalnutStainInclusionChart.ofs" "TradePainterWalnutStainInclusion.fs"
		;
connectAttr "TradePainterWalnutStainInclusion.ocr" "TradePainterWalnutStainInclusionGauge.v"
		;
connectAttr "TradePainterWalnutStainGrainLayout.o" "TradePainterWalnutStainGrain.uv"
		;
connectAttr "TradePainterWalnutStainGrainLayout.ofs" "TradePainterWalnutStainGrain.fs"
		;
connectAttr "TradePainterWalnutStainEdgeChart.o" "TradePainterWalnutStainEdge.uv"
		;
connectAttr "TradePainterWalnutStainEdgeChart.ofs" "TradePainterWalnutStainEdge.fs"
		;
connectAttr "TradePainterWalnutStainEdge.ocr" "TradePainterWalnutStainEdgeGauge.v"
		;
connectAttr "TradePainterWalnutStainBodyGauge.ocr" "TradePainterWalnutStainCarry.c1r"
		;
connectAttr "TradePainterWalnutStainInclusionGauge.ocr" "TradePainterWalnutStainCarry.c2r"
		;
connectAttr "TradePainterWalnutStainProcess.ocr" "TradePainterWalnutStainCarry.b"
		;
connectAttr "TradePainterWalnutStainBristles0.o" "TradePainterWalnutStainBristles.i1[0]"
		;
connectAttr "TradePainterWalnutStainBristles1.o" "TradePainterWalnutStainBristles.i1[1]"
		;
connectAttr "TradePainterWalnutStainBristles2.o" "TradePainterWalnutStainBristles.i1[2]"
		;
connectAttr "TradePainterWalnutStainProcess.ocr" "TradePainterWalnutStainBristles0.i1"
		;
connectAttr "TradePainterWalnutStainCarry.opr" "TradePainterWalnutStainBristles1.i1"
		;
connectAttr "TradePainterWalnutStainInclusionGauge.ocr" "TradePainterWalnutStainBristles2.i1"
		;
connectAttr "TradePainterWalnutStainGlaze0.o" "TradePainterWalnutStainGlaze.i1[0]"
		;
connectAttr "TradePainterWalnutStainGlaze1.o" "TradePainterWalnutStainGlaze.i1[1]"
		;
connectAttr "TradePainterWalnutStainCarry.opr" "TradePainterWalnutStainGlaze0.i1"
		;
connectAttr "TradePainterWalnutStainBodyGauge.ocr" "TradePainterWalnutStainGlaze1.i1"
		;
connectAttr "TradePainterWalnutStainGrain.ocr" "TradePainterWalnutStainContact.c1r"
		;
connectAttr "TradePainterWalnutStainEdgeGauge.ocr" "TradePainterWalnutStainContact.c2r"
		;
connectAttr "TradePainterWalnutStainProcess.ocr" "TradePainterWalnutStainContact.b"
		;
connectAttr "TradePainterWalnutStainBearing0.o" "TradePainterWalnutStainBearing.i1[0]"
		;
connectAttr "TradePainterWalnutStainBearing1.o" "TradePainterWalnutStainBearing.i1[1]"
		;
connectAttr "TradePainterWalnutStainBearing2.o" "TradePainterWalnutStainBearing.i1[2]"
		;
connectAttr "TradePainterWalnutStainBearing3.o" "TradePainterWalnutStainBearing.i1[3]"
		;
connectAttr "TradePainterWalnutStainBristles.o1" "TradePainterWalnutStainBearing0.i1"
		;
connectAttr "TradePainterWalnutStainContact.opr" "TradePainterWalnutStainBearing1.i1"
		;
connectAttr "TradePainterWalnutStainEdgeGauge.ocr" "TradePainterWalnutStainBearing2.i1"
		;
connectAttr "TradePainterWalnutStainInclusionGauge.ocr" "TradePainterWalnutStainBearing3.i1"
		;
connectAttr "TradePainterWalnutStainProfile0.o" "TradePainterWalnutStainProfile.i1[0]"
		;
connectAttr "TradePainterWalnutStainProfile1.o" "TradePainterWalnutStainProfile.i1[1]"
		;
connectAttr "TradePainterWalnutStainProfile2.o" "TradePainterWalnutStainProfile.i1[2]"
		;
connectAttr "TradePainterWalnutStainBristles.o1" "TradePainterWalnutStainProfile0.i1"
		;
connectAttr "TradePainterWalnutStainContact.opr" "TradePainterWalnutStainProfile1.i1"
		;
connectAttr "TradePainterWalnutStainGrain.ocr" "TradePainterWalnutStainProfile2.i1"
		;
connectAttr "TradePainterWalnutStainBodyColour0.o" "TradePainterWalnutStainBodyColour.i1[0]"
		;
connectAttr "TradePainterWalnutStainBodyColour1.o" "TradePainterWalnutStainBodyColour.i1[1]"
		;
connectAttr "TradePainterWalnutStainBodyColour2.o" "TradePainterWalnutStainBodyColour.i1[2]"
		;
connectAttr "TradePainterWalnutStainBodyColour3.o" "TradePainterWalnutStainBodyColour.i1[3]"
		;
connectAttr "TradePainterWalnutStainGlaze.o1" "TradePainterWalnutStainBodyColour0.i1"
		;
connectAttr "TradePainterWalnutStainProcess.ocr" "TradePainterWalnutStainBodyColour1.i1"
		;
connectAttr "TradePainterWalnutStainContact.opr" "TradePainterWalnutStainBodyColour2.i1"
		;
connectAttr "TradePainterWalnutStainEdgeGauge.ocr" "TradePainterWalnutStainBodyColour3.i1"
		;
connectAttr "TradePainterWalnutStainBodyColour.o1" "TradePainterWalnutStainPigment.v"
		;
connectAttr "TradePainterWalnutStainBearing.o1" "TradePainterWalnutStainScatter.v"
		;
connectAttr "TradePainterWalnutStainPigment.oc" "TradePainterWalnutStain.base_color"
		;
connectAttr "TradePainterWalnutStainScatter.ocr" "TradePainterWalnutStain.specular_roughness"
		;
connectAttr "TradePainterWalnutStainStrike.o" "TradePainterWalnutStain.n";
connectAttr "TradePainterWalnutStainProfile.o1" "TradePainterWalnutStainStrike.bv"
		;
connectAttr "TradePainterWalnutStain.out" "TradePainterWalnutStainSG.ss";
connectAttr "TradePainterWalnutStainBenchShape.iog" "TradePainterWalnutStainSG.dsm"
		 -na;
connectAttr "TradePainterWalnutStainSG.msg" "materialInfo16.sg";
connectAttr "TradePainterWalnutStainProfile.o1" "TradePainterWalnutStainReading.i1x"
		;
connectAttr "TradePainterWalnutStainScatter.ocr" "TradePainterWalnutStainReading.i1y"
		;
connectAttr "TradePainterRedOxidePrimerBodyLayout.o" "TradePainterRedOxidePrimerBody.uv"
		;
connectAttr "TradePainterRedOxidePrimerBodyLayout.ofs" "TradePainterRedOxidePrimerBody.fs"
		;
connectAttr "TradePainterRedOxidePrimerProcessChart.o" "TradePainterRedOxidePrimerProcess.uv"
		;
connectAttr "TradePainterRedOxidePrimerProcessChart.ofs" "TradePainterRedOxidePrimerProcess.fs"
		;
connectAttr "TradePainterRedOxidePrimerProcess.ocr" "TradePainterRedOxidePrimerProcessGauge.v"
		;
connectAttr "TradePainterRedOxidePrimerInclusionChart.o" "TradePainterRedOxidePrimerInclusion.uv"
		;
connectAttr "TradePainterRedOxidePrimerInclusionChart.ofs" "TradePainterRedOxidePrimerInclusion.fs"
		;
connectAttr "TradePainterRedOxidePrimerInclusion.ocr" "TradePainterRedOxidePrimerInclusionGauge.v"
		;
connectAttr "TradePainterRedOxidePrimerGrainLayout.o" "TradePainterRedOxidePrimerGrain.uv"
		;
connectAttr "TradePainterRedOxidePrimerGrainLayout.ofs" "TradePainterRedOxidePrimerGrain.fs"
		;
connectAttr "TradePainterRedOxidePrimerEdgeChart.o" "TradePainterRedOxidePrimerEdge.uv"
		;
connectAttr "TradePainterRedOxidePrimerEdgeChart.ofs" "TradePainterRedOxidePrimerEdge.fs"
		;
connectAttr "TradePainterRedOxidePrimerEdge.ocr" "TradePainterRedOxidePrimerEdgeGauge.v"
		;
connectAttr "TradePainterRedOxidePrimerGrain.ocr" "TradePainterRedOxidePrimerGrains.c1r"
		;
connectAttr "TradePainterRedOxidePrimerInclusionGauge.ocr" "TradePainterRedOxidePrimerGrains.c2r"
		;
connectAttr "TradePainterRedOxidePrimerBody.ocr" "TradePainterRedOxidePrimerGrains.b"
		;
connectAttr "TradePainterRedOxidePrimerCompaction0.o" "TradePainterRedOxidePrimerCompaction.i1[0]"
		;
connectAttr "TradePainterRedOxidePrimerCompaction1.o" "TradePainterRedOxidePrimerCompaction.i1[1]"
		;
connectAttr "TradePainterRedOxidePrimerCompaction2.o" "TradePainterRedOxidePrimerCompaction.i1[2]"
		;
connectAttr "TradePainterRedOxidePrimerGrains.opr" "TradePainterRedOxidePrimerCompaction0.i1"
		;
connectAttr "TradePainterRedOxidePrimerProcessGauge.ocr" "TradePainterRedOxidePrimerCompaction1.i1"
		;
connectAttr "TradePainterRedOxidePrimerBody.ocr" "TradePainterRedOxidePrimerCompaction2.i1"
		;
connectAttr "TradePainterRedOxidePrimerBinder0.o" "TradePainterRedOxidePrimerBinder.i1[0]"
		;
connectAttr "TradePainterRedOxidePrimerBinder1.o" "TradePainterRedOxidePrimerBinder.i1[1]"
		;
connectAttr "TradePainterRedOxidePrimerBinder2.o" "TradePainterRedOxidePrimerBinder.i1[2]"
		;
connectAttr "TradePainterRedOxidePrimerProcessGauge.ocr" "TradePainterRedOxidePrimerBinder0.i1"
		;
connectAttr "TradePainterRedOxidePrimerBody.ocr" "TradePainterRedOxidePrimerBinder1.i1"
		;
connectAttr "TradePainterRedOxidePrimerGrains.opr" "TradePainterRedOxidePrimerBinder2.i1"
		;
connectAttr "TradePainterRedOxidePrimerGrain.ocr" "TradePainterRedOxidePrimerContact.c1r"
		;
connectAttr "TradePainterRedOxidePrimerEdgeGauge.ocr" "TradePainterRedOxidePrimerContact.c2r"
		;
connectAttr "TradePainterRedOxidePrimerProcessGauge.ocr" "TradePainterRedOxidePrimerContact.b"
		;
connectAttr "TradePainterRedOxidePrimerBearing0.o" "TradePainterRedOxidePrimerBearing.i1[0]"
		;
connectAttr "TradePainterRedOxidePrimerBearing1.o" "TradePainterRedOxidePrimerBearing.i1[1]"
		;
connectAttr "TradePainterRedOxidePrimerBearing2.o" "TradePainterRedOxidePrimerBearing.i1[2]"
		;
connectAttr "TradePainterRedOxidePrimerBearing3.o" "TradePainterRedOxidePrimerBearing.i1[3]"
		;
connectAttr "TradePainterRedOxidePrimerCompaction.o1" "TradePainterRedOxidePrimerBearing0.i1"
		;
connectAttr "TradePainterRedOxidePrimerContact.opr" "TradePainterRedOxidePrimerBearing1.i1"
		;
connectAttr "TradePainterRedOxidePrimerEdgeGauge.ocr" "TradePainterRedOxidePrimerBearing2.i1"
		;
connectAttr "TradePainterRedOxidePrimerInclusionGauge.ocr" "TradePainterRedOxidePrimerBearing3.i1"
		;
connectAttr "TradePainterRedOxidePrimerProfile0.o" "TradePainterRedOxidePrimerProfile.i1[0]"
		;
connectAttr "TradePainterRedOxidePrimerProfile1.o" "TradePainterRedOxidePrimerProfile.i1[1]"
		;
connectAttr "TradePainterRedOxidePrimerProfile2.o" "TradePainterRedOxidePrimerProfile.i1[2]"
		;
connectAttr "TradePainterRedOxidePrimerCompaction.o1" "TradePainterRedOxidePrimerProfile0.i1"
		;
connectAttr "TradePainterRedOxidePrimerContact.opr" "TradePainterRedOxidePrimerProfile1.i1"
		;
connectAttr "TradePainterRedOxidePrimerGrain.ocr" "TradePainterRedOxidePrimerProfile2.i1"
		;
connectAttr "TradePainterRedOxidePrimerBodyColour0.o" "TradePainterRedOxidePrimerBodyColour.i1[0]"
		;
connectAttr "TradePainterRedOxidePrimerBodyColour1.o" "TradePainterRedOxidePrimerBodyColour.i1[1]"
		;
connectAttr "TradePainterRedOxidePrimerBodyColour2.o" "TradePainterRedOxidePrimerBodyColour.i1[2]"
		;
connectAttr "TradePainterRedOxidePrimerBodyColour3.o" "TradePainterRedOxidePrimerBodyColour.i1[3]"
		;
connectAttr "TradePainterRedOxidePrimerBinder.o1" "TradePainterRedOxidePrimerBodyColour0.i1"
		;
connectAttr "TradePainterRedOxidePrimerProcessGauge.ocr" "TradePainterRedOxidePrimerBodyColour1.i1"
		;
connectAttr "TradePainterRedOxidePrimerContact.opr" "TradePainterRedOxidePrimerBodyColour2.i1"
		;
connectAttr "TradePainterRedOxidePrimerEdgeGauge.ocr" "TradePainterRedOxidePrimerBodyColour3.i1"
		;
connectAttr "TradePainterRedOxidePrimerBodyColour.o1" "TradePainterRedOxidePrimerPigment.v"
		;
connectAttr "TradePainterRedOxidePrimerBearing.o1" "TradePainterRedOxidePrimerScatter.v"
		;
connectAttr "TradePainterRedOxidePrimerPigment.oc" "TradePainterRedOxidePrimer.base_color"
		;
connectAttr "TradePainterRedOxidePrimerScatter.ocr" "TradePainterRedOxidePrimer.specular_roughness"
		;
connectAttr "TradePainterRedOxidePrimerStrike.o" "TradePainterRedOxidePrimer.n";
connectAttr "TradePainterRedOxidePrimerProfile.o1" "TradePainterRedOxidePrimerStrike.bv"
		;
connectAttr "TradePainterRedOxidePrimer.out" "TradePainterRedOxidePrimerSG.ss";
connectAttr "TradePainterRedOxidePrimerBenchShape.iog" "TradePainterRedOxidePrimerSG.dsm"
		 -na;
connectAttr "TradePainterRedOxidePrimerSG.msg" "materialInfo17.sg";
connectAttr "TradePainterRedOxidePrimerProfile.o1" "TradePainterRedOxidePrimerReading.i1x"
		;
connectAttr "TradePainterRedOxidePrimerScatter.ocr" "TradePainterRedOxidePrimerReading.i1y"
		;
connectAttr "TradePainterGessoBodyChart.o" "TradePainterGessoBody.uv";
connectAttr "TradePainterGessoBodyChart.ofs" "TradePainterGessoBody.fs";
connectAttr "TradePainterGessoBody.ocr" "TradePainterGessoBodyGauge.v";
connectAttr "TradePainterGessoProcessLayout.o" "TradePainterGessoProcess.uv";
connectAttr "TradePainterGessoProcessLayout.ofs" "TradePainterGessoProcess.fs";
connectAttr "TradePainterGessoInclusionChart.o" "TradePainterGessoInclusion.uv";
connectAttr "TradePainterGessoInclusionChart.ofs" "TradePainterGessoInclusion.fs"
		;
connectAttr "TradePainterGessoInclusion.ocr" "TradePainterGessoInclusionGauge.v"
		;
connectAttr "TradePainterGessoGrainLayout.o" "TradePainterGessoGrain.uv";
connectAttr "TradePainterGessoGrainLayout.ofs" "TradePainterGessoGrain.fs";
connectAttr "TradePainterGessoEdgeChart.o" "TradePainterGessoEdge.uv";
connectAttr "TradePainterGessoEdgeChart.ofs" "TradePainterGessoEdge.fs";
connectAttr "TradePainterGessoEdge.ocr" "TradePainterGessoEdgeGauge.v";
connectAttr "TradePainterGessoProcess.ocr" "TradePainterGessoCover.v";
connectAttr "TradePainterGessoRaisedCoat0.o" "TradePainterGessoRaisedCoat.i1[0]"
		;
connectAttr "TradePainterGessoRaisedCoat1.o" "TradePainterGessoRaisedCoat.i1[1]"
		;
connectAttr "TradePainterGessoRaisedCoat2.o" "TradePainterGessoRaisedCoat.i1[2]"
		;
connectAttr "TradePainterGessoRaisedCoat3.o" "TradePainterGessoRaisedCoat.i1[3]"
		;
connectAttr "TradePainterGessoBodyGauge.ocr" "TradePainterGessoRaisedCoat0.i1";
connectAttr "TradePainterGessoProcess.ocr" "TradePainterGessoRaisedCoat1.i1";
connectAttr "TradePainterGessoInclusionGauge.ocr" "TradePainterGessoRaisedCoat2.i1"
		;
connectAttr "TradePainterGessoCover.ocr" "TradePainterGessoRaisedCoat3.i1";
connectAttr "TradePainterGessoInclusionGauge.ocr" "TradePainterGessoGround.c1r";
connectAttr "TradePainterGessoBodyGauge.ocr" "TradePainterGessoGround.c2r";
connectAttr "TradePainterGessoCover.ocr" "TradePainterGessoGround.b";
connectAttr "TradePainterGessoGrain.ocr" "TradePainterGessoContact.c1r";
connectAttr "TradePainterGessoEdgeGauge.ocr" "TradePainterGessoContact.c2r";
connectAttr "TradePainterGessoProcess.ocr" "TradePainterGessoContact.b";
connectAttr "TradePainterGessoBearing0.o" "TradePainterGessoBearing.i1[0]";
connectAttr "TradePainterGessoBearing1.o" "TradePainterGessoBearing.i1[1]";
connectAttr "TradePainterGessoBearing2.o" "TradePainterGessoBearing.i1[2]";
connectAttr "TradePainterGessoBearing3.o" "TradePainterGessoBearing.i1[3]";
connectAttr "TradePainterGessoRaisedCoat.o1" "TradePainterGessoBearing0.i1";
connectAttr "TradePainterGessoContact.opr" "TradePainterGessoBearing1.i1";
connectAttr "TradePainterGessoEdgeGauge.ocr" "TradePainterGessoBearing2.i1";
connectAttr "TradePainterGessoInclusionGauge.ocr" "TradePainterGessoBearing3.i1"
		;
connectAttr "TradePainterGessoProfile0.o" "TradePainterGessoProfile.i1[0]";
connectAttr "TradePainterGessoProfile1.o" "TradePainterGessoProfile.i1[1]";
connectAttr "TradePainterGessoProfile2.o" "TradePainterGessoProfile.i1[2]";
connectAttr "TradePainterGessoRaisedCoat.o1" "TradePainterGessoProfile0.i1";
connectAttr "TradePainterGessoContact.opr" "TradePainterGessoProfile1.i1";
connectAttr "TradePainterGessoGrain.ocr" "TradePainterGessoProfile2.i1";
connectAttr "TradePainterGessoBodyColour0.o" "TradePainterGessoBodyColour.i1[0]"
		;
connectAttr "TradePainterGessoBodyColour1.o" "TradePainterGessoBodyColour.i1[1]"
		;
connectAttr "TradePainterGessoBodyColour2.o" "TradePainterGessoBodyColour.i1[2]"
		;
connectAttr "TradePainterGessoBodyColour3.o" "TradePainterGessoBodyColour.i1[3]"
		;
connectAttr "TradePainterGessoGround.opr" "TradePainterGessoBodyColour0.i1";
connectAttr "TradePainterGessoProcess.ocr" "TradePainterGessoBodyColour1.i1";
connectAttr "TradePainterGessoContact.opr" "TradePainterGessoBodyColour2.i1";
connectAttr "TradePainterGessoEdgeGauge.ocr" "TradePainterGessoBodyColour3.i1";
connectAttr "TradePainterGessoBodyColour.o1" "TradePainterGessoPigment.v";
connectAttr "TradePainterGessoBearing.o1" "TradePainterGessoScatter.v";
connectAttr "TradePainterGessoPigment.oc" "TradePainterGesso.subsurface_color";
connectAttr "TradePainterGessoPigment.oc" "TradePainterGesso.base_color";
connectAttr "TradePainterGessoScatter.ocr" "TradePainterGesso.specular_roughness"
		;
connectAttr "TradePainterGessoStrike.o" "TradePainterGesso.n";
connectAttr "TradePainterGessoProfile.o1" "TradePainterGessoStrike.bv";
connectAttr "TradePainterGesso.out" "TradePainterGessoSG.ss";
connectAttr "TradePainterGessoBenchShape.iog" "TradePainterGessoSG.dsm" -na;
connectAttr "TradePainterGessoSG.msg" "materialInfo18.sg";
connectAttr "TradePainterGessoProfile.o1" "TradePainterGessoReading.i1x";
connectAttr "TradePainterGessoScatter.ocr" "TradePainterGessoReading.i1y";
connectAttr "TradePainterMarbledPaintBodyChart.o" "TradePainterMarbledPaintBody.uv"
		;
connectAttr "TradePainterMarbledPaintBodyChart.ofs" "TradePainterMarbledPaintBody.fs"
		;
connectAttr "TradePainterMarbledPaintBody.ocr" "TradePainterMarbledPaintBodyGauge.v"
		;
connectAttr "TradePainterMarbledPaintProcessChart.o" "TradePainterMarbledPaintProcess.uv"
		;
connectAttr "TradePainterMarbledPaintProcessChart.ofs" "TradePainterMarbledPaintProcess.fs"
		;
connectAttr "TradePainterMarbledPaintProcess.ocr" "TradePainterMarbledPaintProcessGauge.v"
		;
connectAttr "TradePainterMarbledPaintInclusionChart.o" "TradePainterMarbledPaintInclusion.uv"
		;
connectAttr "TradePainterMarbledPaintInclusionChart.ofs" "TradePainterMarbledPaintInclusion.fs"
		;
connectAttr "TradePainterMarbledPaintInclusion.ocr" "TradePainterMarbledPaintInclusionGauge.v"
		;
connectAttr "TradePainterMarbledPaintGrainChart.o" "TradePainterMarbledPaintGrain.uv"
		;
connectAttr "TradePainterMarbledPaintGrainChart.ofs" "TradePainterMarbledPaintGrain.fs"
		;
connectAttr "TradePainterMarbledPaintGrain.ocr" "TradePainterMarbledPaintGrainGauge.v"
		;
connectAttr "TradePainterMarbledPaintEdgeChart.o" "TradePainterMarbledPaintEdge.uv"
		;
connectAttr "TradePainterMarbledPaintEdgeChart.ofs" "TradePainterMarbledPaintEdge.fs"
		;
connectAttr "TradePainterMarbledPaintEdge.ocr" "TradePainterMarbledPaintEdgeGauge.v"
		;
connectAttr "TradePainterMarbledPaintBodyGauge.ocr" "TradePainterMarbledPaintCarry.c1r"
		;
connectAttr "TradePainterMarbledPaintInclusionGauge.ocr" "TradePainterMarbledPaintCarry.c2r"
		;
connectAttr "TradePainterMarbledPaintProcessGauge.ocr" "TradePainterMarbledPaintCarry.b"
		;
connectAttr "TradePainterMarbledPaintBristles0.o" "TradePainterMarbledPaintBristles.i1[0]"
		;
connectAttr "TradePainterMarbledPaintBristles1.o" "TradePainterMarbledPaintBristles.i1[1]"
		;
connectAttr "TradePainterMarbledPaintBristles2.o" "TradePainterMarbledPaintBristles.i1[2]"
		;
connectAttr "TradePainterMarbledPaintProcessGauge.ocr" "TradePainterMarbledPaintBristles0.i1"
		;
connectAttr "TradePainterMarbledPaintCarry.opr" "TradePainterMarbledPaintBristles1.i1"
		;
connectAttr "TradePainterMarbledPaintInclusionGauge.ocr" "TradePainterMarbledPaintBristles2.i1"
		;
connectAttr "TradePainterMarbledPaintGlaze0.o" "TradePainterMarbledPaintGlaze.i1[0]"
		;
connectAttr "TradePainterMarbledPaintGlaze1.o" "TradePainterMarbledPaintGlaze.i1[1]"
		;
connectAttr "TradePainterMarbledPaintCarry.opr" "TradePainterMarbledPaintGlaze0.i1"
		;
connectAttr "TradePainterMarbledPaintBodyGauge.ocr" "TradePainterMarbledPaintGlaze1.i1"
		;
connectAttr "TradePainterMarbledPaintGrainGauge.ocr" "TradePainterMarbledPaintContact.c1r"
		;
connectAttr "TradePainterMarbledPaintEdgeGauge.ocr" "TradePainterMarbledPaintContact.c2r"
		;
connectAttr "TradePainterMarbledPaintProcessGauge.ocr" "TradePainterMarbledPaintContact.b"
		;
connectAttr "TradePainterMarbledPaintBearing0.o" "TradePainterMarbledPaintBearing.i1[0]"
		;
connectAttr "TradePainterMarbledPaintBearing1.o" "TradePainterMarbledPaintBearing.i1[1]"
		;
connectAttr "TradePainterMarbledPaintBearing2.o" "TradePainterMarbledPaintBearing.i1[2]"
		;
connectAttr "TradePainterMarbledPaintBearing3.o" "TradePainterMarbledPaintBearing.i1[3]"
		;
connectAttr "TradePainterMarbledPaintBristles.o1" "TradePainterMarbledPaintBearing0.i1"
		;
connectAttr "TradePainterMarbledPaintContact.opr" "TradePainterMarbledPaintBearing1.i1"
		;
connectAttr "TradePainterMarbledPaintEdgeGauge.ocr" "TradePainterMarbledPaintBearing2.i1"
		;
connectAttr "TradePainterMarbledPaintInclusionGauge.ocr" "TradePainterMarbledPaintBearing3.i1"
		;
connectAttr "TradePainterMarbledPaintProfile0.o" "TradePainterMarbledPaintProfile.i1[0]"
		;
connectAttr "TradePainterMarbledPaintProfile1.o" "TradePainterMarbledPaintProfile.i1[1]"
		;
connectAttr "TradePainterMarbledPaintProfile2.o" "TradePainterMarbledPaintProfile.i1[2]"
		;
connectAttr "TradePainterMarbledPaintBristles.o1" "TradePainterMarbledPaintProfile0.i1"
		;
connectAttr "TradePainterMarbledPaintContact.opr" "TradePainterMarbledPaintProfile1.i1"
		;
connectAttr "TradePainterMarbledPaintGrainGauge.ocr" "TradePainterMarbledPaintProfile2.i1"
		;
connectAttr "TradePainterMarbledPaintBodyColour0.o" "TradePainterMarbledPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterMarbledPaintBodyColour1.o" "TradePainterMarbledPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterMarbledPaintBodyColour2.o" "TradePainterMarbledPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterMarbledPaintBodyColour3.o" "TradePainterMarbledPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterMarbledPaintGlaze.o1" "TradePainterMarbledPaintBodyColour0.i1"
		;
connectAttr "TradePainterMarbledPaintProcessGauge.ocr" "TradePainterMarbledPaintBodyColour1.i1"
		;
connectAttr "TradePainterMarbledPaintContact.opr" "TradePainterMarbledPaintBodyColour2.i1"
		;
connectAttr "TradePainterMarbledPaintEdgeGauge.ocr" "TradePainterMarbledPaintBodyColour3.i1"
		;
connectAttr "TradePainterMarbledPaintBodyColour.o1" "TradePainterMarbledPaintPigment.v"
		;
connectAttr "TradePainterMarbledPaintBearing.o1" "TradePainterMarbledPaintScatter.v"
		;
connectAttr "TradePainterMarbledPaintPigment.oc" "TradePainterMarbledPaint.base_color"
		;
connectAttr "TradePainterMarbledPaintScatter.ocr" "TradePainterMarbledPaint.specular_roughness"
		;
connectAttr "TradePainterMarbledPaintStrike.o" "TradePainterMarbledPaint.n";
connectAttr "TradePainterMarbledPaintProfile.o1" "TradePainterMarbledPaintStrike.bv"
		;
connectAttr "TradePainterMarbledPaint.out" "TradePainterMarbledPaintSG.ss";
connectAttr "TradePainterMarbledPaintBenchShape.iog" "TradePainterMarbledPaintSG.dsm"
		 -na;
connectAttr "TradePainterMarbledPaintSG.msg" "materialInfo19.sg";
connectAttr "TradePainterMarbledPaintProfile.o1" "TradePainterMarbledPaintReading.i1x"
		;
connectAttr "TradePainterMarbledPaintScatter.ocr" "TradePainterMarbledPaintReading.i1y"
		;
connectAttr "TradePainterGrainedPaintBodyLayout.o" "TradePainterGrainedPaintBody.uv"
		;
connectAttr "TradePainterGrainedPaintBodyLayout.ofs" "TradePainterGrainedPaintBody.fs"
		;
connectAttr "TradePainterGrainedPaintProcessLayout.o" "TradePainterGrainedPaintProcess.uv"
		;
connectAttr "TradePainterGrainedPaintProcessLayout.ofs" "TradePainterGrainedPaintProcess.fs"
		;
connectAttr "TradePainterGrainedPaintInclusionLayout.o" "TradePainterGrainedPaintInclusion.uv"
		;
connectAttr "TradePainterGrainedPaintInclusionLayout.ofs" "TradePainterGrainedPaintInclusion.fs"
		;
connectAttr "TradePainterGrainedPaintGrainLayout.o" "TradePainterGrainedPaintGrain.uv"
		;
connectAttr "TradePainterGrainedPaintGrainLayout.ofs" "TradePainterGrainedPaintGrain.fs"
		;
connectAttr "TradePainterGrainedPaintEdgeChart.o" "TradePainterGrainedPaintEdge.uv"
		;
connectAttr "TradePainterGrainedPaintEdgeChart.ofs" "TradePainterGrainedPaintEdge.fs"
		;
connectAttr "TradePainterGrainedPaintEdge.ocr" "TradePainterGrainedPaintEdgeGauge.v"
		;
connectAttr "TradePainterGrainedPaintBody.ocr" "TradePainterGrainedPaintCarry.c1r"
		;
connectAttr "TradePainterGrainedPaintInclusion.ocr" "TradePainterGrainedPaintCarry.c2r"
		;
connectAttr "TradePainterGrainedPaintProcess.ocr" "TradePainterGrainedPaintCarry.b"
		;
connectAttr "TradePainterGrainedPaintBristles0.o" "TradePainterGrainedPaintBristles.i1[0]"
		;
connectAttr "TradePainterGrainedPaintBristles1.o" "TradePainterGrainedPaintBristles.i1[1]"
		;
connectAttr "TradePainterGrainedPaintBristles2.o" "TradePainterGrainedPaintBristles.i1[2]"
		;
connectAttr "TradePainterGrainedPaintProcess.ocr" "TradePainterGrainedPaintBristles0.i1"
		;
connectAttr "TradePainterGrainedPaintCarry.opr" "TradePainterGrainedPaintBristles1.i1"
		;
connectAttr "TradePainterGrainedPaintInclusion.ocr" "TradePainterGrainedPaintBristles2.i1"
		;
connectAttr "TradePainterGrainedPaintGlaze0.o" "TradePainterGrainedPaintGlaze.i1[0]"
		;
connectAttr "TradePainterGrainedPaintGlaze1.o" "TradePainterGrainedPaintGlaze.i1[1]"
		;
connectAttr "TradePainterGrainedPaintCarry.opr" "TradePainterGrainedPaintGlaze0.i1"
		;
connectAttr "TradePainterGrainedPaintBody.ocr" "TradePainterGrainedPaintGlaze1.i1"
		;
connectAttr "TradePainterGrainedPaintGrain.ocr" "TradePainterGrainedPaintContact.c1r"
		;
connectAttr "TradePainterGrainedPaintEdgeGauge.ocr" "TradePainterGrainedPaintContact.c2r"
		;
connectAttr "TradePainterGrainedPaintProcess.ocr" "TradePainterGrainedPaintContact.b"
		;
connectAttr "TradePainterGrainedPaintBearing0.o" "TradePainterGrainedPaintBearing.i1[0]"
		;
connectAttr "TradePainterGrainedPaintBearing1.o" "TradePainterGrainedPaintBearing.i1[1]"
		;
connectAttr "TradePainterGrainedPaintBearing2.o" "TradePainterGrainedPaintBearing.i1[2]"
		;
connectAttr "TradePainterGrainedPaintBearing3.o" "TradePainterGrainedPaintBearing.i1[3]"
		;
connectAttr "TradePainterGrainedPaintBristles.o1" "TradePainterGrainedPaintBearing0.i1"
		;
connectAttr "TradePainterGrainedPaintContact.opr" "TradePainterGrainedPaintBearing1.i1"
		;
connectAttr "TradePainterGrainedPaintEdgeGauge.ocr" "TradePainterGrainedPaintBearing2.i1"
		;
connectAttr "TradePainterGrainedPaintInclusion.ocr" "TradePainterGrainedPaintBearing3.i1"
		;
connectAttr "TradePainterGrainedPaintProfile0.o" "TradePainterGrainedPaintProfile.i1[0]"
		;
connectAttr "TradePainterGrainedPaintProfile1.o" "TradePainterGrainedPaintProfile.i1[1]"
		;
connectAttr "TradePainterGrainedPaintProfile2.o" "TradePainterGrainedPaintProfile.i1[2]"
		;
connectAttr "TradePainterGrainedPaintBristles.o1" "TradePainterGrainedPaintProfile0.i1"
		;
connectAttr "TradePainterGrainedPaintContact.opr" "TradePainterGrainedPaintProfile1.i1"
		;
connectAttr "TradePainterGrainedPaintGrain.ocr" "TradePainterGrainedPaintProfile2.i1"
		;
connectAttr "TradePainterGrainedPaintBodyColour0.o" "TradePainterGrainedPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterGrainedPaintBodyColour1.o" "TradePainterGrainedPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterGrainedPaintBodyColour2.o" "TradePainterGrainedPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterGrainedPaintBodyColour3.o" "TradePainterGrainedPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterGrainedPaintGlaze.o1" "TradePainterGrainedPaintBodyColour0.i1"
		;
connectAttr "TradePainterGrainedPaintProcess.ocr" "TradePainterGrainedPaintBodyColour1.i1"
		;
connectAttr "TradePainterGrainedPaintContact.opr" "TradePainterGrainedPaintBodyColour2.i1"
		;
connectAttr "TradePainterGrainedPaintEdgeGauge.ocr" "TradePainterGrainedPaintBodyColour3.i1"
		;
connectAttr "TradePainterGrainedPaintBodyColour.o1" "TradePainterGrainedPaintPigment.v"
		;
connectAttr "TradePainterGrainedPaintBearing.o1" "TradePainterGrainedPaintScatter.v"
		;
connectAttr "TradePainterGrainedPaintPigment.oc" "TradePainterGrainedPaint.base_color"
		;
connectAttr "TradePainterGrainedPaintScatter.ocr" "TradePainterGrainedPaint.specular_roughness"
		;
connectAttr "TradePainterGrainedPaintStrike.o" "TradePainterGrainedPaint.n";
connectAttr "TradePainterGrainedPaintProfile.o1" "TradePainterGrainedPaintStrike.bv"
		;
connectAttr "TradePainterGrainedPaint.out" "TradePainterGrainedPaintSG.ss";
connectAttr "TradePainterGrainedPaintBenchShape.iog" "TradePainterGrainedPaintSG.dsm"
		 -na;
connectAttr "TradePainterGrainedPaintSG.msg" "materialInfo20.sg";
connectAttr "TradePainterGrainedPaintProfile.o1" "TradePainterGrainedPaintReading.i1x"
		;
connectAttr "TradePainterGrainedPaintScatter.ocr" "TradePainterGrainedPaintReading.i1y"
		;
connectAttr "TradePainterBronzingPaintBodyLayout.o" "TradePainterBronzingPaintBody.uv"
		;
connectAttr "TradePainterBronzingPaintBodyLayout.ofs" "TradePainterBronzingPaintBody.fs"
		;
connectAttr "TradePainterBronzingPaintProcessChart.o" "TradePainterBronzingPaintProcess.uv"
		;
connectAttr "TradePainterBronzingPaintProcessChart.ofs" "TradePainterBronzingPaintProcess.fs"
		;
connectAttr "TradePainterBronzingPaintProcess.ocr" "TradePainterBronzingPaintProcessGauge.v"
		;
connectAttr "TradePainterBronzingPaintInclusionChart.o" "TradePainterBronzingPaintInclusion.uv"
		;
connectAttr "TradePainterBronzingPaintInclusionChart.ofs" "TradePainterBronzingPaintInclusion.fs"
		;
connectAttr "TradePainterBronzingPaintInclusion.ocr" "TradePainterBronzingPaintInclusionGauge.v"
		;
connectAttr "TradePainterBronzingPaintGrainLayout.o" "TradePainterBronzingPaintGrain.uv"
		;
connectAttr "TradePainterBronzingPaintGrainLayout.ofs" "TradePainterBronzingPaintGrain.fs"
		;
connectAttr "TradePainterBronzingPaintEdgeChart.o" "TradePainterBronzingPaintEdge.uv"
		;
connectAttr "TradePainterBronzingPaintEdgeChart.ofs" "TradePainterBronzingPaintEdge.fs"
		;
connectAttr "TradePainterBronzingPaintEdge.ocr" "TradePainterBronzingPaintEdgeGauge.v"
		;
connectAttr "TradePainterBronzingPaintInclusionGauge.ocr" "TradePainterBronzingPaintPlatelet.v"
		;
connectAttr "TradePainterBronzingPaintPlatelet.ocr" "TradePainterBronzingPaintFlakes.c1r"
		;
connectAttr "TradePainterBronzingPaintBody.ocr" "TradePainterBronzingPaintFlakes.c2r"
		;
connectAttr "TradePainterBronzingPaintProcessGauge.ocr" "TradePainterBronzingPaintFlakes.b"
		;
connectAttr "TradePainterBronzingPaintSpecimen0.o" "TradePainterBronzingPaintSpecimen.i1[0]"
		;
connectAttr "TradePainterBronzingPaintSpecimen1.o" "TradePainterBronzingPaintSpecimen.i1[1]"
		;
connectAttr "TradePainterBronzingPaintSpecimen2.o" "TradePainterBronzingPaintSpecimen.i1[2]"
		;
connectAttr "TradePainterBronzingPaintPlatelet.ocr" "TradePainterBronzingPaintSpecimen0.i1"
		;
connectAttr "TradePainterBronzingPaintBody.ocr" "TradePainterBronzingPaintSpecimen1.i1"
		;
connectAttr "TradePainterBronzingPaintProcessGauge.ocr" "TradePainterBronzingPaintSpecimen2.i1"
		;
connectAttr "TradePainterBronzingPaintGrain.ocr" "TradePainterBronzingPaintContact.c1r"
		;
connectAttr "TradePainterBronzingPaintEdgeGauge.ocr" "TradePainterBronzingPaintContact.c2r"
		;
connectAttr "TradePainterBronzingPaintProcessGauge.ocr" "TradePainterBronzingPaintContact.b"
		;
connectAttr "TradePainterBronzingPaintBearing0.o" "TradePainterBronzingPaintBearing.i1[0]"
		;
connectAttr "TradePainterBronzingPaintBearing1.o" "TradePainterBronzingPaintBearing.i1[1]"
		;
connectAttr "TradePainterBronzingPaintBearing2.o" "TradePainterBronzingPaintBearing.i1[2]"
		;
connectAttr "TradePainterBronzingPaintBearing3.o" "TradePainterBronzingPaintBearing.i1[3]"
		;
connectAttr "TradePainterBronzingPaintFlakes.opr" "TradePainterBronzingPaintBearing0.i1"
		;
connectAttr "TradePainterBronzingPaintContact.opr" "TradePainterBronzingPaintBearing1.i1"
		;
connectAttr "TradePainterBronzingPaintEdgeGauge.ocr" "TradePainterBronzingPaintBearing2.i1"
		;
connectAttr "TradePainterBronzingPaintInclusionGauge.ocr" "TradePainterBronzingPaintBearing3.i1"
		;
connectAttr "TradePainterBronzingPaintProfile0.o" "TradePainterBronzingPaintProfile.i1[0]"
		;
connectAttr "TradePainterBronzingPaintProfile1.o" "TradePainterBronzingPaintProfile.i1[1]"
		;
connectAttr "TradePainterBronzingPaintProfile2.o" "TradePainterBronzingPaintProfile.i1[2]"
		;
connectAttr "TradePainterBronzingPaintFlakes.opr" "TradePainterBronzingPaintProfile0.i1"
		;
connectAttr "TradePainterBronzingPaintContact.opr" "TradePainterBronzingPaintProfile1.i1"
		;
connectAttr "TradePainterBronzingPaintGrain.ocr" "TradePainterBronzingPaintProfile2.i1"
		;
connectAttr "TradePainterBronzingPaintBodyColour0.o" "TradePainterBronzingPaintBodyColour.i1[0]"
		;
connectAttr "TradePainterBronzingPaintBodyColour1.o" "TradePainterBronzingPaintBodyColour.i1[1]"
		;
connectAttr "TradePainterBronzingPaintBodyColour2.o" "TradePainterBronzingPaintBodyColour.i1[2]"
		;
connectAttr "TradePainterBronzingPaintBodyColour3.o" "TradePainterBronzingPaintBodyColour.i1[3]"
		;
connectAttr "TradePainterBronzingPaintSpecimen.o1" "TradePainterBronzingPaintBodyColour0.i1"
		;
connectAttr "TradePainterBronzingPaintProcessGauge.ocr" "TradePainterBronzingPaintBodyColour1.i1"
		;
connectAttr "TradePainterBronzingPaintContact.opr" "TradePainterBronzingPaintBodyColour2.i1"
		;
connectAttr "TradePainterBronzingPaintEdgeGauge.ocr" "TradePainterBronzingPaintBodyColour3.i1"
		;
connectAttr "TradePainterBronzingPaintBodyColour.o1" "TradePainterBronzingPaintPigment.v"
		;
connectAttr "TradePainterBronzingPaintBearing.o1" "TradePainterBronzingPaintScatter.v"
		;
connectAttr "TradePainterBronzingPaintPigment.oc" "TradePainterBronzingPaint.base_color"
		;
connectAttr "TradePainterBronzingPaintScatter.ocr" "TradePainterBronzingPaint.specular_roughness"
		;
connectAttr "TradePainterBronzingPaintStrike.o" "TradePainterBronzingPaint.n";
connectAttr "TradePainterBronzingPaintProfile.o1" "TradePainterBronzingPaintStrike.bv"
		;
connectAttr "TradePainterBronzingPaint.out" "TradePainterBronzingPaintSG.ss";
connectAttr "TradePainterBronzingPaintBenchShape.iog" "TradePainterBronzingPaintSG.dsm"
		 -na;
connectAttr "TradePainterBronzingPaintSG.msg" "materialInfo21.sg";
connectAttr "TradePainterBronzingPaintProfile.o1" "TradePainterBronzingPaintReading.i1x"
		;
connectAttr "TradePainterBronzingPaintScatter.ocr" "TradePainterBronzingPaintReading.i1y"
		;
connectAttr "TradePainterGlaziersPuttyBodyLayout.o" "TradePainterGlaziersPuttyBody.uv"
		;
connectAttr "TradePainterGlaziersPuttyBodyLayout.ofs" "TradePainterGlaziersPuttyBody.fs"
		;
connectAttr "TradePainterGlaziersPuttyProcessLayout.o" "TradePainterGlaziersPuttyProcess.uv"
		;
connectAttr "TradePainterGlaziersPuttyProcessLayout.ofs" "TradePainterGlaziersPuttyProcess.fs"
		;
connectAttr "TradePainterGlaziersPuttyInclusionChart.o" "TradePainterGlaziersPuttyInclusion.uv"
		;
connectAttr "TradePainterGlaziersPuttyInclusionChart.ofs" "TradePainterGlaziersPuttyInclusion.fs"
		;
connectAttr "TradePainterGlaziersPuttyInclusion.ocr" "TradePainterGlaziersPuttyInclusionGauge.v"
		;
connectAttr "TradePainterGlaziersPuttyGrainLayout.o" "TradePainterGlaziersPuttyGrain.uv"
		;
connectAttr "TradePainterGlaziersPuttyGrainLayout.ofs" "TradePainterGlaziersPuttyGrain.fs"
		;
connectAttr "TradePainterGlaziersPuttyEdgeChart.o" "TradePainterGlaziersPuttyEdge.uv"
		;
connectAttr "TradePainterGlaziersPuttyEdgeChart.ofs" "TradePainterGlaziersPuttyEdge.fs"
		;
connectAttr "TradePainterGlaziersPuttyEdge.ocr" "TradePainterGlaziersPuttyEdgeGauge.v"
		;
connectAttr "TradePainterGlaziersPuttyBody.ocr" "TradePainterGlaziersPuttyPress.v"
		;
connectAttr "TradePainterGlaziersPuttyImpression0.o" "TradePainterGlaziersPuttyImpression.i1[0]"
		;
connectAttr "TradePainterGlaziersPuttyImpression1.o" "TradePainterGlaziersPuttyImpression.i1[1]"
		;
connectAttr "TradePainterGlaziersPuttyImpression2.o" "TradePainterGlaziersPuttyImpression.i1[2]"
		;
connectAttr "TradePainterGlaziersPuttyBody.ocr" "TradePainterGlaziersPuttyImpression0.i1"
		;
connectAttr "TradePainterGlaziersPuttyProcess.ocr" "TradePainterGlaziersPuttyImpression1.i1"
		;
connectAttr "TradePainterGlaziersPuttyInclusionGauge.ocr" "TradePainterGlaziersPuttyImpression2.i1"
		;
connectAttr "TradePainterGlaziersPuttyProcess.ocr" "TradePainterGlaziersPuttyVent.c1r"
		;
connectAttr "TradePainterGlaziersPuttyInclusionGauge.ocr" "TradePainterGlaziersPuttyVent.c2r"
		;
connectAttr "TradePainterGlaziersPuttyPress.ocr" "TradePainterGlaziersPuttyVent.b"
		;
connectAttr "TradePainterGlaziersPuttyGrain.ocr" "TradePainterGlaziersPuttyContact.c1r"
		;
connectAttr "TradePainterGlaziersPuttyEdgeGauge.ocr" "TradePainterGlaziersPuttyContact.c2r"
		;
connectAttr "TradePainterGlaziersPuttyProcess.ocr" "TradePainterGlaziersPuttyContact.b"
		;
connectAttr "TradePainterGlaziersPuttyBearing0.o" "TradePainterGlaziersPuttyBearing.i1[0]"
		;
connectAttr "TradePainterGlaziersPuttyBearing1.o" "TradePainterGlaziersPuttyBearing.i1[1]"
		;
connectAttr "TradePainterGlaziersPuttyBearing2.o" "TradePainterGlaziersPuttyBearing.i1[2]"
		;
connectAttr "TradePainterGlaziersPuttyBearing3.o" "TradePainterGlaziersPuttyBearing.i1[3]"
		;
connectAttr "TradePainterGlaziersPuttyImpression.o1" "TradePainterGlaziersPuttyBearing0.i1"
		;
connectAttr "TradePainterGlaziersPuttyContact.opr" "TradePainterGlaziersPuttyBearing1.i1"
		;
connectAttr "TradePainterGlaziersPuttyEdgeGauge.ocr" "TradePainterGlaziersPuttyBearing2.i1"
		;
connectAttr "TradePainterGlaziersPuttyInclusionGauge.ocr" "TradePainterGlaziersPuttyBearing3.i1"
		;
connectAttr "TradePainterGlaziersPuttyProfile0.o" "TradePainterGlaziersPuttyProfile.i1[0]"
		;
connectAttr "TradePainterGlaziersPuttyProfile1.o" "TradePainterGlaziersPuttyProfile.i1[1]"
		;
connectAttr "TradePainterGlaziersPuttyProfile2.o" "TradePainterGlaziersPuttyProfile.i1[2]"
		;
connectAttr "TradePainterGlaziersPuttyImpression.o1" "TradePainterGlaziersPuttyProfile0.i1"
		;
connectAttr "TradePainterGlaziersPuttyContact.opr" "TradePainterGlaziersPuttyProfile1.i1"
		;
connectAttr "TradePainterGlaziersPuttyGrain.ocr" "TradePainterGlaziersPuttyProfile2.i1"
		;
connectAttr "TradePainterGlaziersPuttyBodyColour0.o" "TradePainterGlaziersPuttyBodyColour.i1[0]"
		;
connectAttr "TradePainterGlaziersPuttyBodyColour1.o" "TradePainterGlaziersPuttyBodyColour.i1[1]"
		;
connectAttr "TradePainterGlaziersPuttyBodyColour2.o" "TradePainterGlaziersPuttyBodyColour.i1[2]"
		;
connectAttr "TradePainterGlaziersPuttyBodyColour3.o" "TradePainterGlaziersPuttyBodyColour.i1[3]"
		;
connectAttr "TradePainterGlaziersPuttyVent.opr" "TradePainterGlaziersPuttyBodyColour0.i1"
		;
connectAttr "TradePainterGlaziersPuttyProcess.ocr" "TradePainterGlaziersPuttyBodyColour1.i1"
		;
connectAttr "TradePainterGlaziersPuttyContact.opr" "TradePainterGlaziersPuttyBodyColour2.i1"
		;
connectAttr "TradePainterGlaziersPuttyEdgeGauge.ocr" "TradePainterGlaziersPuttyBodyColour3.i1"
		;
connectAttr "TradePainterGlaziersPuttyBodyColour.o1" "TradePainterGlaziersPuttyPigment.v"
		;
connectAttr "TradePainterGlaziersPuttyBearing.o1" "TradePainterGlaziersPuttyScatter.v"
		;
connectAttr "TradePainterGlaziersPuttyPigment.oc" "TradePainterGlaziersPutty.base_color"
		;
connectAttr "TradePainterGlaziersPuttyScatter.ocr" "TradePainterGlaziersPutty.specular_roughness"
		;
connectAttr "TradePainterGlaziersPuttyStrike.o" "TradePainterGlaziersPutty.n";
connectAttr "TradePainterGlaziersPuttyProfile.o1" "TradePainterGlaziersPuttyStrike.bv"
		;
connectAttr "TradePainterGlaziersPutty.out" "TradePainterGlaziersPuttySG.ss";
connectAttr "TradePainterGlaziersPuttyBenchShape.iog" "TradePainterGlaziersPuttySG.dsm"
		 -na;
connectAttr "TradePainterGlaziersPuttySG.msg" "materialInfo22.sg";
connectAttr "TradePainterGlaziersPuttyProfile.o1" "TradePainterGlaziersPuttyReading.i1x"
		;
connectAttr "TradePainterGlaziersPuttyScatter.ocr" "TradePainterGlaziersPuttyReading.i1y"
		;
connectAttr "TradePainterOilclothVarnishBodyLayout.o" "TradePainterOilclothVarnishBody.uv"
		;
connectAttr "TradePainterOilclothVarnishBodyLayout.ofs" "TradePainterOilclothVarnishBody.fs"
		;
connectAttr "TradePainterOilclothVarnishProcessLayout.o" "TradePainterOilclothVarnishProcess.uv"
		;
connectAttr "TradePainterOilclothVarnishProcessLayout.ofs" "TradePainterOilclothVarnishProcess.fs"
		;
connectAttr "TradePainterOilclothVarnishInclusionLayout.o" "TradePainterOilclothVarnishInclusion.uv"
		;
connectAttr "TradePainterOilclothVarnishInclusionLayout.ofs" "TradePainterOilclothVarnishInclusion.fs"
		;
connectAttr "TradePainterOilclothVarnishGrainLayout.o" "TradePainterOilclothVarnishGrain.uv"
		;
connectAttr "TradePainterOilclothVarnishGrainLayout.ofs" "TradePainterOilclothVarnishGrain.fs"
		;
connectAttr "TradePainterOilclothVarnishEdgeLayout.o" "TradePainterOilclothVarnishEdge.uv"
		;
connectAttr "TradePainterOilclothVarnishEdgeLayout.ofs" "TradePainterOilclothVarnishEdge.fs"
		;
connectAttr "TradePainterOilclothVarnishProcess.ocr" "TradePainterOilclothVarnishCover.v"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat0.o" "TradePainterOilclothVarnishRaisedCoat.i1[0]"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat1.o" "TradePainterOilclothVarnishRaisedCoat.i1[1]"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat2.o" "TradePainterOilclothVarnishRaisedCoat.i1[2]"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat3.o" "TradePainterOilclothVarnishRaisedCoat.i1[3]"
		;
connectAttr "TradePainterOilclothVarnishBody.ocr" "TradePainterOilclothVarnishRaisedCoat0.i1"
		;
connectAttr "TradePainterOilclothVarnishProcess.ocr" "TradePainterOilclothVarnishRaisedCoat1.i1"
		;
connectAttr "TradePainterOilclothVarnishInclusion.ocr" "TradePainterOilclothVarnishRaisedCoat2.i1"
		;
connectAttr "TradePainterOilclothVarnishCover.ocr" "TradePainterOilclothVarnishRaisedCoat3.i1"
		;
connectAttr "TradePainterOilclothVarnishInclusion.ocr" "TradePainterOilclothVarnishGround.c1r"
		;
connectAttr "TradePainterOilclothVarnishBody.ocr" "TradePainterOilclothVarnishGround.c2r"
		;
connectAttr "TradePainterOilclothVarnishCover.ocr" "TradePainterOilclothVarnishGround.b"
		;
connectAttr "TradePainterOilclothVarnishGrain.ocr" "TradePainterOilclothVarnishContact.c1r"
		;
connectAttr "TradePainterOilclothVarnishEdge.ocr" "TradePainterOilclothVarnishContact.c2r"
		;
connectAttr "TradePainterOilclothVarnishProcess.ocr" "TradePainterOilclothVarnishContact.b"
		;
connectAttr "TradePainterOilclothVarnishBearing0.o" "TradePainterOilclothVarnishBearing.i1[0]"
		;
connectAttr "TradePainterOilclothVarnishBearing1.o" "TradePainterOilclothVarnishBearing.i1[1]"
		;
connectAttr "TradePainterOilclothVarnishBearing2.o" "TradePainterOilclothVarnishBearing.i1[2]"
		;
connectAttr "TradePainterOilclothVarnishBearing3.o" "TradePainterOilclothVarnishBearing.i1[3]"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat.o1" "TradePainterOilclothVarnishBearing0.i1"
		;
connectAttr "TradePainterOilclothVarnishContact.opr" "TradePainterOilclothVarnishBearing1.i1"
		;
connectAttr "TradePainterOilclothVarnishEdge.ocr" "TradePainterOilclothVarnishBearing2.i1"
		;
connectAttr "TradePainterOilclothVarnishInclusion.ocr" "TradePainterOilclothVarnishBearing3.i1"
		;
connectAttr "TradePainterOilclothVarnishProfile0.o" "TradePainterOilclothVarnishProfile.i1[0]"
		;
connectAttr "TradePainterOilclothVarnishProfile1.o" "TradePainterOilclothVarnishProfile.i1[1]"
		;
connectAttr "TradePainterOilclothVarnishProfile2.o" "TradePainterOilclothVarnishProfile.i1[2]"
		;
connectAttr "TradePainterOilclothVarnishRaisedCoat.o1" "TradePainterOilclothVarnishProfile0.i1"
		;
connectAttr "TradePainterOilclothVarnishContact.opr" "TradePainterOilclothVarnishProfile1.i1"
		;
connectAttr "TradePainterOilclothVarnishGrain.ocr" "TradePainterOilclothVarnishProfile2.i1"
		;
connectAttr "TradePainterOilclothVarnishBodyColour0.o" "TradePainterOilclothVarnishBodyColour.i1[0]"
		;
connectAttr "TradePainterOilclothVarnishBodyColour1.o" "TradePainterOilclothVarnishBodyColour.i1[1]"
		;
connectAttr "TradePainterOilclothVarnishBodyColour2.o" "TradePainterOilclothVarnishBodyColour.i1[2]"
		;
connectAttr "TradePainterOilclothVarnishBodyColour3.o" "TradePainterOilclothVarnishBodyColour.i1[3]"
		;
connectAttr "TradePainterOilclothVarnishGround.opr" "TradePainterOilclothVarnishBodyColour0.i1"
		;
connectAttr "TradePainterOilclothVarnishProcess.ocr" "TradePainterOilclothVarnishBodyColour1.i1"
		;
connectAttr "TradePainterOilclothVarnishContact.opr" "TradePainterOilclothVarnishBodyColour2.i1"
		;
connectAttr "TradePainterOilclothVarnishEdge.ocr" "TradePainterOilclothVarnishBodyColour3.i1"
		;
connectAttr "TradePainterOilclothVarnishBodyColour.o1" "TradePainterOilclothVarnishPigment.v"
		;
connectAttr "TradePainterOilclothVarnishBearing.o1" "TradePainterOilclothVarnishScatter.v"
		;
connectAttr "TradePainterOilclothVarnishPigment.oc" "TradePainterOilclothVarnish.base_color"
		;
connectAttr "TradePainterOilclothVarnishScatter.ocr" "TradePainterOilclothVarnish.specular_roughness"
		;
connectAttr "TradePainterOilclothVarnishStrike.o" "TradePainterOilclothVarnish.n"
		;
connectAttr "TradePainterOilclothVarnishProfile.o1" "TradePainterOilclothVarnishStrike.bv"
		;
connectAttr "TradePainterOilclothVarnish.out" "TradePainterOilclothVarnishSG.ss"
		;
connectAttr "TradePainterOilclothVarnishBenchShape.iog" "TradePainterOilclothVarnishSG.dsm"
		 -na;
connectAttr "TradePainterOilclothVarnishSG.msg" "materialInfo23.sg";
connectAttr "TradePainterOilclothVarnishProfile.o1" "TradePainterOilclothVarnishReading.i1x"
		;
connectAttr "TradePainterOilclothVarnishScatter.ocr" "TradePainterOilclothVarnishReading.i1y"
		;
connectAttr "TradePainterBerlinBlackBodyChart.o" "TradePainterBerlinBlackBody.uv"
		;
connectAttr "TradePainterBerlinBlackBodyChart.ofs" "TradePainterBerlinBlackBody.fs"
		;
connectAttr "TradePainterBerlinBlackBody.ocr" "TradePainterBerlinBlackBodyGauge.v"
		;
connectAttr "TradePainterBerlinBlackProcessChart.o" "TradePainterBerlinBlackProcess.uv"
		;
connectAttr "TradePainterBerlinBlackProcessChart.ofs" "TradePainterBerlinBlackProcess.fs"
		;
connectAttr "TradePainterBerlinBlackProcess.ocr" "TradePainterBerlinBlackProcessGauge.v"
		;
connectAttr "TradePainterBerlinBlackInclusionChart.o" "TradePainterBerlinBlackInclusion.uv"
		;
connectAttr "TradePainterBerlinBlackInclusionChart.ofs" "TradePainterBerlinBlackInclusion.fs"
		;
connectAttr "TradePainterBerlinBlackInclusion.ocr" "TradePainterBerlinBlackInclusionGauge.v"
		;
connectAttr "TradePainterBerlinBlackGrainChart.o" "TradePainterBerlinBlackGrain.uv"
		;
connectAttr "TradePainterBerlinBlackGrainChart.ofs" "TradePainterBerlinBlackGrain.fs"
		;
connectAttr "TradePainterBerlinBlackGrain.ocr" "TradePainterBerlinBlackGrainGauge.v"
		;
connectAttr "TradePainterBerlinBlackEdgeChart.o" "TradePainterBerlinBlackEdge.uv"
		;
connectAttr "TradePainterBerlinBlackEdgeChart.ofs" "TradePainterBerlinBlackEdge.fs"
		;
connectAttr "TradePainterBerlinBlackEdge.ocr" "TradePainterBerlinBlackEdgeGauge.v"
		;
connectAttr "TradePainterBerlinBlackInclusionGauge.ocr" "TradePainterBerlinBlackFrit.v"
		;
connectAttr "TradePainterBerlinBlackPool0.o" "TradePainterBerlinBlackPool.i1[0]"
		;
connectAttr "TradePainterBerlinBlackPool1.o" "TradePainterBerlinBlackPool.i1[1]"
		;
connectAttr "TradePainterBerlinBlackPool2.o" "TradePainterBerlinBlackPool.i1[2]"
		;
connectAttr "TradePainterBerlinBlackBodyGauge.ocr" "TradePainterBerlinBlackPool0.i1"
		;
connectAttr "TradePainterBerlinBlackProcessGauge.ocr" "TradePainterBerlinBlackPool1.i1"
		;
connectAttr "TradePainterBerlinBlackFrit.ocr" "TradePainterBerlinBlackPool2.i1";
connectAttr "TradePainterBerlinBlackBodyGauge.ocr" "TradePainterBerlinBlackVitrify.c1r"
		;
connectAttr "TradePainterBerlinBlackProcessGauge.ocr" "TradePainterBerlinBlackVitrify.c2r"
		;
connectAttr "TradePainterBerlinBlackFrit.ocr" "TradePainterBerlinBlackVitrify.b"
		;
connectAttr "TradePainterBerlinBlackGrainGauge.ocr" "TradePainterBerlinBlackContact.c1r"
		;
connectAttr "TradePainterBerlinBlackEdgeGauge.ocr" "TradePainterBerlinBlackContact.c2r"
		;
connectAttr "TradePainterBerlinBlackProcessGauge.ocr" "TradePainterBerlinBlackContact.b"
		;
connectAttr "TradePainterBerlinBlackBearing0.o" "TradePainterBerlinBlackBearing.i1[0]"
		;
connectAttr "TradePainterBerlinBlackBearing1.o" "TradePainterBerlinBlackBearing.i1[1]"
		;
connectAttr "TradePainterBerlinBlackBearing2.o" "TradePainterBerlinBlackBearing.i1[2]"
		;
connectAttr "TradePainterBerlinBlackBearing3.o" "TradePainterBerlinBlackBearing.i1[3]"
		;
connectAttr "TradePainterBerlinBlackPool.o1" "TradePainterBerlinBlackBearing0.i1"
		;
connectAttr "TradePainterBerlinBlackContact.opr" "TradePainterBerlinBlackBearing1.i1"
		;
connectAttr "TradePainterBerlinBlackEdgeGauge.ocr" "TradePainterBerlinBlackBearing2.i1"
		;
connectAttr "TradePainterBerlinBlackInclusionGauge.ocr" "TradePainterBerlinBlackBearing3.i1"
		;
connectAttr "TradePainterBerlinBlackProfile0.o" "TradePainterBerlinBlackProfile.i1[0]"
		;
connectAttr "TradePainterBerlinBlackProfile1.o" "TradePainterBerlinBlackProfile.i1[1]"
		;
connectAttr "TradePainterBerlinBlackProfile2.o" "TradePainterBerlinBlackProfile.i1[2]"
		;
connectAttr "TradePainterBerlinBlackPool.o1" "TradePainterBerlinBlackProfile0.i1"
		;
connectAttr "TradePainterBerlinBlackContact.opr" "TradePainterBerlinBlackProfile1.i1"
		;
connectAttr "TradePainterBerlinBlackGrainGauge.ocr" "TradePainterBerlinBlackProfile2.i1"
		;
connectAttr "TradePainterBerlinBlackBodyColour0.o" "TradePainterBerlinBlackBodyColour.i1[0]"
		;
connectAttr "TradePainterBerlinBlackBodyColour1.o" "TradePainterBerlinBlackBodyColour.i1[1]"
		;
connectAttr "TradePainterBerlinBlackBodyColour2.o" "TradePainterBerlinBlackBodyColour.i1[2]"
		;
connectAttr "TradePainterBerlinBlackBodyColour3.o" "TradePainterBerlinBlackBodyColour.i1[3]"
		;
connectAttr "TradePainterBerlinBlackVitrify.opr" "TradePainterBerlinBlackBodyColour0.i1"
		;
connectAttr "TradePainterBerlinBlackProcessGauge.ocr" "TradePainterBerlinBlackBodyColour1.i1"
		;
connectAttr "TradePainterBerlinBlackContact.opr" "TradePainterBerlinBlackBodyColour2.i1"
		;
connectAttr "TradePainterBerlinBlackEdgeGauge.ocr" "TradePainterBerlinBlackBodyColour3.i1"
		;
connectAttr "TradePainterBerlinBlackBodyColour.o1" "TradePainterBerlinBlackPigment.v"
		;
connectAttr "TradePainterBerlinBlackBearing.o1" "TradePainterBerlinBlackScatter.v"
		;
connectAttr "TradePainterBerlinBlackPigment.oc" "TradePainterBerlinBlack.base_color"
		;
connectAttr "TradePainterBerlinBlackScatter.ocr" "TradePainterBerlinBlack.specular_roughness"
		;
connectAttr "TradePainterBerlinBlackStrike.o" "TradePainterBerlinBlack.n";
connectAttr "TradePainterBerlinBlackProfile.o1" "TradePainterBerlinBlackStrike.bv"
		;
connectAttr "TradePainterBerlinBlack.out" "TradePainterBerlinBlackSG.ss";
connectAttr "TradePainterBerlinBlackBenchShape.iog" "TradePainterBerlinBlackSG.dsm"
		 -na;
connectAttr "TradePainterBerlinBlackSG.msg" "materialInfo24.sg";
connectAttr "TradePainterBerlinBlackProfile.o1" "TradePainterBerlinBlackReading.i1x"
		;
connectAttr "TradePainterBerlinBlackScatter.ocr" "TradePainterBerlinBlackReading.i1y"
		;
connectAttr "TradePainterScumbledUmberDadoBodyChart.o" "TradePainterScumbledUmberDadoBody.uv"
		;
connectAttr "TradePainterScumbledUmberDadoBodyChart.ofs" "TradePainterScumbledUmberDadoBody.fs"
		;
connectAttr "TradePainterScumbledUmberDadoBody.ocr" "TradePainterScumbledUmberDadoBodyGauge.v"
		;
connectAttr "TradePainterScumbledUmberDadoProcessLayout.o" "TradePainterScumbledUmberDadoProcess.uv"
		;
connectAttr "TradePainterScumbledUmberDadoProcessLayout.ofs" "TradePainterScumbledUmberDadoProcess.fs"
		;
connectAttr "TradePainterScumbledUmberDadoInclusionChart.o" "TradePainterScumbledUmberDadoInclusion.uv"
		;
connectAttr "TradePainterScumbledUmberDadoInclusionChart.ofs" "TradePainterScumbledUmberDadoInclusion.fs"
		;
connectAttr "TradePainterScumbledUmberDadoInclusion.ocr" "TradePainterScumbledUmberDadoInclusionGauge.v"
		;
connectAttr "TradePainterScumbledUmberDadoGrainChart.o" "TradePainterScumbledUmberDadoGrain.uv"
		;
connectAttr "TradePainterScumbledUmberDadoGrainChart.ofs" "TradePainterScumbledUmberDadoGrain.fs"
		;
connectAttr "TradePainterScumbledUmberDadoGrain.ocr" "TradePainterScumbledUmberDadoGrainGauge.v"
		;
connectAttr "TradePainterScumbledUmberDadoEdgeLayout.o" "TradePainterScumbledUmberDadoEdge.uv"
		;
connectAttr "TradePainterScumbledUmberDadoEdgeLayout.ofs" "TradePainterScumbledUmberDadoEdge.fs"
		;
connectAttr "TradePainterScumbledUmberDadoBodyGauge.ocr" "TradePainterScumbledUmberDadoCarry.c1r"
		;
connectAttr "TradePainterScumbledUmberDadoInclusionGauge.ocr" "TradePainterScumbledUmberDadoCarry.c2r"
		;
connectAttr "TradePainterScumbledUmberDadoProcess.ocr" "TradePainterScumbledUmberDadoCarry.b"
		;
connectAttr "TradePainterScumbledUmberDadoBristles0.o" "TradePainterScumbledUmberDadoBristles.i1[0]"
		;
connectAttr "TradePainterScumbledUmberDadoBristles1.o" "TradePainterScumbledUmberDadoBristles.i1[1]"
		;
connectAttr "TradePainterScumbledUmberDadoBristles2.o" "TradePainterScumbledUmberDadoBristles.i1[2]"
		;
connectAttr "TradePainterScumbledUmberDadoProcess.ocr" "TradePainterScumbledUmberDadoBristles0.i1"
		;
connectAttr "TradePainterScumbledUmberDadoCarry.opr" "TradePainterScumbledUmberDadoBristles1.i1"
		;
connectAttr "TradePainterScumbledUmberDadoInclusionGauge.ocr" "TradePainterScumbledUmberDadoBristles2.i1"
		;
connectAttr "TradePainterScumbledUmberDadoGlaze0.o" "TradePainterScumbledUmberDadoGlaze.i1[0]"
		;
connectAttr "TradePainterScumbledUmberDadoGlaze1.o" "TradePainterScumbledUmberDadoGlaze.i1[1]"
		;
connectAttr "TradePainterScumbledUmberDadoCarry.opr" "TradePainterScumbledUmberDadoGlaze0.i1"
		;
connectAttr "TradePainterScumbledUmberDadoBodyGauge.ocr" "TradePainterScumbledUmberDadoGlaze1.i1"
		;
connectAttr "TradePainterScumbledUmberDadoGrainGauge.ocr" "TradePainterScumbledUmberDadoContact.c1r"
		;
connectAttr "TradePainterScumbledUmberDadoEdge.ocr" "TradePainterScumbledUmberDadoContact.c2r"
		;
connectAttr "TradePainterScumbledUmberDadoProcess.ocr" "TradePainterScumbledUmberDadoContact.b"
		;
connectAttr "TradePainterScumbledUmberDadoBearing0.o" "TradePainterScumbledUmberDadoBearing.i1[0]"
		;
connectAttr "TradePainterScumbledUmberDadoBearing1.o" "TradePainterScumbledUmberDadoBearing.i1[1]"
		;
connectAttr "TradePainterScumbledUmberDadoBearing2.o" "TradePainterScumbledUmberDadoBearing.i1[2]"
		;
connectAttr "TradePainterScumbledUmberDadoBearing3.o" "TradePainterScumbledUmberDadoBearing.i1[3]"
		;
connectAttr "TradePainterScumbledUmberDadoBristles.o1" "TradePainterScumbledUmberDadoBearing0.i1"
		;
connectAttr "TradePainterScumbledUmberDadoContact.opr" "TradePainterScumbledUmberDadoBearing1.i1"
		;
connectAttr "TradePainterScumbledUmberDadoEdge.ocr" "TradePainterScumbledUmberDadoBearing2.i1"
		;
connectAttr "TradePainterScumbledUmberDadoInclusionGauge.ocr" "TradePainterScumbledUmberDadoBearing3.i1"
		;
connectAttr "TradePainterScumbledUmberDadoProfile0.o" "TradePainterScumbledUmberDadoProfile.i1[0]"
		;
connectAttr "TradePainterScumbledUmberDadoProfile1.o" "TradePainterScumbledUmberDadoProfile.i1[1]"
		;
connectAttr "TradePainterScumbledUmberDadoProfile2.o" "TradePainterScumbledUmberDadoProfile.i1[2]"
		;
connectAttr "TradePainterScumbledUmberDadoBristles.o1" "TradePainterScumbledUmberDadoProfile0.i1"
		;
connectAttr "TradePainterScumbledUmberDadoContact.opr" "TradePainterScumbledUmberDadoProfile1.i1"
		;
connectAttr "TradePainterScumbledUmberDadoGrainGauge.ocr" "TradePainterScumbledUmberDadoProfile2.i1"
		;
connectAttr "TradePainterScumbledUmberDadoBodyColour0.o" "TradePainterScumbledUmberDadoBodyColour.i1[0]"
		;
connectAttr "TradePainterScumbledUmberDadoBodyColour1.o" "TradePainterScumbledUmberDadoBodyColour.i1[1]"
		;
connectAttr "TradePainterScumbledUmberDadoBodyColour2.o" "TradePainterScumbledUmberDadoBodyColour.i1[2]"
		;
connectAttr "TradePainterScumbledUmberDadoBodyColour3.o" "TradePainterScumbledUmberDadoBodyColour.i1[3]"
		;
connectAttr "TradePainterScumbledUmberDadoGlaze.o1" "TradePainterScumbledUmberDadoBodyColour0.i1"
		;
connectAttr "TradePainterScumbledUmberDadoProcess.ocr" "TradePainterScumbledUmberDadoBodyColour1.i1"
		;
connectAttr "TradePainterScumbledUmberDadoContact.opr" "TradePainterScumbledUmberDadoBodyColour2.i1"
		;
connectAttr "TradePainterScumbledUmberDadoEdge.ocr" "TradePainterScumbledUmberDadoBodyColour3.i1"
		;
connectAttr "TradePainterScumbledUmberDadoBodyColour.o1" "TradePainterScumbledUmberDadoPigment.v"
		;
connectAttr "TradePainterScumbledUmberDadoBearing.o1" "TradePainterScumbledUmberDadoScatter.v"
		;
connectAttr "TradePainterScumbledUmberDadoPigment.oc" "TradePainterScumbledUmberDado.base_color"
		;
connectAttr "TradePainterScumbledUmberDadoScatter.ocr" "TradePainterScumbledUmberDado.specular_roughness"
		;
connectAttr "TradePainterScumbledUmberDadoStrike.o" "TradePainterScumbledUmberDado.n"
		;
connectAttr "TradePainterScumbledUmberDadoProfile.o1" "TradePainterScumbledUmberDadoStrike.bv"
		;
connectAttr "TradePainterScumbledUmberDado.out" "TradePainterScumbledUmberDadoSG.ss"
		;
connectAttr "TradePainterScumbledUmberDadoBenchShape.iog" "TradePainterScumbledUmberDadoSG.dsm"
		 -na;
connectAttr "TradePainterScumbledUmberDadoSG.msg" "materialInfo25.sg";
connectAttr "TradePainterScumbledUmberDadoProfile.o1" "TradePainterScumbledUmberDadoReading.i1x"
		;
connectAttr "TradePainterScumbledUmberDadoScatter.ocr" "TradePainterScumbledUmberDadoReading.i1y"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyLayout.o" "TradePainterBlueSizeBoundStencillingBody.uv"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyLayout.ofs" "TradePainterBlueSizeBoundStencillingBody.fs"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProcessLayout.o" "TradePainterBlueSizeBoundStencillingProcess.uv"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProcessLayout.ofs" "TradePainterBlueSizeBoundStencillingProcess.fs"
		;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionChart.o" "TradePainterBlueSizeBoundStencillingInclusion.uv"
		;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionChart.ofs" "TradePainterBlueSizeBoundStencillingInclusion.fs"
		;
connectAttr "TradePainterBlueSizeBoundStencillingInclusion.ocr" "TradePainterBlueSizeBoundStencillingInclusionGauge.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingGrainChart.o" "TradePainterBlueSizeBoundStencillingGrain.uv"
		;
connectAttr "TradePainterBlueSizeBoundStencillingGrainChart.ofs" "TradePainterBlueSizeBoundStencillingGrain.fs"
		;
connectAttr "TradePainterBlueSizeBoundStencillingGrain.ocr" "TradePainterBlueSizeBoundStencillingGrainGauge.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeChart.o" "TradePainterBlueSizeBoundStencillingEdge.uv"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeChart.ofs" "TradePainterBlueSizeBoundStencillingEdge.fs"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdge.ocr" "TradePainterBlueSizeBoundStencillingEdgeGauge.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBody.ocr" "TradePainterBlueSizeBoundStencillingBite.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProcess.ocr" "TradePainterBlueSizeBoundStencillingResist.c1r"
		;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionGauge.ocr" "TradePainterBlueSizeBoundStencillingResist.c2r"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBite.ocr" "TradePainterBlueSizeBoundStencillingResist.b"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBath0.o" "TradePainterBlueSizeBoundStencillingBath.i1[0]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBath1.o" "TradePainterBlueSizeBoundStencillingBath.i1[1]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBath2.o" "TradePainterBlueSizeBoundStencillingBath.i1[2]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBite.ocr" "TradePainterBlueSizeBoundStencillingBath0.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingResist.opr" "TradePainterBlueSizeBoundStencillingBath1.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBody.ocr" "TradePainterBlueSizeBoundStencillingBath2.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingGrainGauge.ocr" "TradePainterBlueSizeBoundStencillingContact.c1r"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeGauge.ocr" "TradePainterBlueSizeBoundStencillingContact.c2r"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProcess.ocr" "TradePainterBlueSizeBoundStencillingContact.b"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBearing0.o" "TradePainterBlueSizeBoundStencillingBearing.i1[0]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBearing1.o" "TradePainterBlueSizeBoundStencillingBearing.i1[1]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBearing2.o" "TradePainterBlueSizeBoundStencillingBearing.i1[2]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBearing3.o" "TradePainterBlueSizeBoundStencillingBearing.i1[3]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingResist.opr" "TradePainterBlueSizeBoundStencillingBearing0.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingContact.opr" "TradePainterBlueSizeBoundStencillingBearing1.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeGauge.ocr" "TradePainterBlueSizeBoundStencillingBearing2.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionGauge.ocr" "TradePainterBlueSizeBoundStencillingBearing3.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProfile0.o" "TradePainterBlueSizeBoundStencillingProfile.i1[0]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProfile1.o" "TradePainterBlueSizeBoundStencillingProfile.i1[1]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProfile2.o" "TradePainterBlueSizeBoundStencillingProfile.i1[2]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingResist.opr" "TradePainterBlueSizeBoundStencillingProfile0.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingContact.opr" "TradePainterBlueSizeBoundStencillingProfile1.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingGrainGauge.ocr" "TradePainterBlueSizeBoundStencillingProfile2.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour0.o" "TradePainterBlueSizeBoundStencillingBodyColour.i1[0]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour1.o" "TradePainterBlueSizeBoundStencillingBodyColour.i1[1]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour2.o" "TradePainterBlueSizeBoundStencillingBodyColour.i1[2]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour3.o" "TradePainterBlueSizeBoundStencillingBodyColour.i1[3]"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBath.o1" "TradePainterBlueSizeBoundStencillingBodyColour0.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProcess.ocr" "TradePainterBlueSizeBoundStencillingBodyColour1.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingContact.opr" "TradePainterBlueSizeBoundStencillingBodyColour2.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeGauge.ocr" "TradePainterBlueSizeBoundStencillingBodyColour3.i1"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour.o1" "TradePainterBlueSizeBoundStencillingPigment.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBearing.o1" "TradePainterBlueSizeBoundStencillingScatter.v"
		;
connectAttr "TradePainterBlueSizeBoundStencillingPigment.oc" "TradePainterBlueSizeBoundStencilling.base_color"
		;
connectAttr "TradePainterBlueSizeBoundStencillingScatter.ocr" "TradePainterBlueSizeBoundStencilling.specular_roughness"
		;
connectAttr "TradePainterBlueSizeBoundStencillingStrike.o" "TradePainterBlueSizeBoundStencilling.n"
		;
connectAttr "TradePainterBlueSizeBoundStencillingProfile.o1" "TradePainterBlueSizeBoundStencillingStrike.bv"
		;
connectAttr "TradePainterBlueSizeBoundStencilling.out" "TradePainterBlueSizeBoundStencillingSG.ss"
		;
connectAttr "TradePainterBlueSizeBoundStencillingBenchShape.iog" "TradePainterBlueSizeBoundStencillingSG.dsm"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingSG.msg" "materialInfo26.sg";
connectAttr "TradePainterBlueSizeBoundStencillingProfile.o1" "TradePainterBlueSizeBoundStencillingReading.i1x"
		;
connectAttr "TradePainterBlueSizeBoundStencillingScatter.ocr" "TradePainterBlueSizeBoundStencillingReading.i1y"
		;
connectAttr "TradePainterLimewashedPlasterBodyChart.o" "TradePainterLimewashedPlasterBody.uv"
		;
connectAttr "TradePainterLimewashedPlasterBodyChart.ofs" "TradePainterLimewashedPlasterBody.fs"
		;
connectAttr "TradePainterLimewashedPlasterBody.ocr" "TradePainterLimewashedPlasterBodyGauge.v"
		;
connectAttr "TradePainterLimewashedPlasterProcessLayout.o" "TradePainterLimewashedPlasterProcess.uv"
		;
connectAttr "TradePainterLimewashedPlasterProcessLayout.ofs" "TradePainterLimewashedPlasterProcess.fs"
		;
connectAttr "TradePainterLimewashedPlasterInclusionChart.o" "TradePainterLimewashedPlasterInclusion.uv"
		;
connectAttr "TradePainterLimewashedPlasterInclusionChart.ofs" "TradePainterLimewashedPlasterInclusion.fs"
		;
connectAttr "TradePainterLimewashedPlasterInclusion.ocr" "TradePainterLimewashedPlasterInclusionGauge.v"
		;
connectAttr "TradePainterLimewashedPlasterGrainLayout.o" "TradePainterLimewashedPlasterGrain.uv"
		;
connectAttr "TradePainterLimewashedPlasterGrainLayout.ofs" "TradePainterLimewashedPlasterGrain.fs"
		;
connectAttr "TradePainterLimewashedPlasterEdgeChart.o" "TradePainterLimewashedPlasterEdge.uv"
		;
connectAttr "TradePainterLimewashedPlasterEdgeChart.ofs" "TradePainterLimewashedPlasterEdge.fs"
		;
connectAttr "TradePainterLimewashedPlasterEdge.ocr" "TradePainterLimewashedPlasterEdgeGauge.v"
		;
connectAttr "TradePainterLimewashedPlasterBodyGauge.ocr" "TradePainterLimewashedPlasterCarry.c1r"
		;
connectAttr "TradePainterLimewashedPlasterInclusionGauge.ocr" "TradePainterLimewashedPlasterCarry.c2r"
		;
connectAttr "TradePainterLimewashedPlasterProcess.ocr" "TradePainterLimewashedPlasterCarry.b"
		;
connectAttr "TradePainterLimewashedPlasterBristles0.o" "TradePainterLimewashedPlasterBristles.i1[0]"
		;
connectAttr "TradePainterLimewashedPlasterBristles1.o" "TradePainterLimewashedPlasterBristles.i1[1]"
		;
connectAttr "TradePainterLimewashedPlasterBristles2.o" "TradePainterLimewashedPlasterBristles.i1[2]"
		;
connectAttr "TradePainterLimewashedPlasterProcess.ocr" "TradePainterLimewashedPlasterBristles0.i1"
		;
connectAttr "TradePainterLimewashedPlasterCarry.opr" "TradePainterLimewashedPlasterBristles1.i1"
		;
connectAttr "TradePainterLimewashedPlasterInclusionGauge.ocr" "TradePainterLimewashedPlasterBristles2.i1"
		;
connectAttr "TradePainterLimewashedPlasterGlaze0.o" "TradePainterLimewashedPlasterGlaze.i1[0]"
		;
connectAttr "TradePainterLimewashedPlasterGlaze1.o" "TradePainterLimewashedPlasterGlaze.i1[1]"
		;
connectAttr "TradePainterLimewashedPlasterCarry.opr" "TradePainterLimewashedPlasterGlaze0.i1"
		;
connectAttr "TradePainterLimewashedPlasterBodyGauge.ocr" "TradePainterLimewashedPlasterGlaze1.i1"
		;
connectAttr "TradePainterLimewashedPlasterGrain.ocr" "TradePainterLimewashedPlasterContact.c1r"
		;
connectAttr "TradePainterLimewashedPlasterEdgeGauge.ocr" "TradePainterLimewashedPlasterContact.c2r"
		;
connectAttr "TradePainterLimewashedPlasterProcess.ocr" "TradePainterLimewashedPlasterContact.b"
		;
connectAttr "TradePainterLimewashedPlasterBearing0.o" "TradePainterLimewashedPlasterBearing.i1[0]"
		;
connectAttr "TradePainterLimewashedPlasterBearing1.o" "TradePainterLimewashedPlasterBearing.i1[1]"
		;
connectAttr "TradePainterLimewashedPlasterBearing2.o" "TradePainterLimewashedPlasterBearing.i1[2]"
		;
connectAttr "TradePainterLimewashedPlasterBearing3.o" "TradePainterLimewashedPlasterBearing.i1[3]"
		;
connectAttr "TradePainterLimewashedPlasterBristles.o1" "TradePainterLimewashedPlasterBearing0.i1"
		;
connectAttr "TradePainterLimewashedPlasterContact.opr" "TradePainterLimewashedPlasterBearing1.i1"
		;
connectAttr "TradePainterLimewashedPlasterEdgeGauge.ocr" "TradePainterLimewashedPlasterBearing2.i1"
		;
connectAttr "TradePainterLimewashedPlasterInclusionGauge.ocr" "TradePainterLimewashedPlasterBearing3.i1"
		;
connectAttr "TradePainterLimewashedPlasterProfile0.o" "TradePainterLimewashedPlasterProfile.i1[0]"
		;
connectAttr "TradePainterLimewashedPlasterProfile1.o" "TradePainterLimewashedPlasterProfile.i1[1]"
		;
connectAttr "TradePainterLimewashedPlasterProfile2.o" "TradePainterLimewashedPlasterProfile.i1[2]"
		;
connectAttr "TradePainterLimewashedPlasterBristles.o1" "TradePainterLimewashedPlasterProfile0.i1"
		;
connectAttr "TradePainterLimewashedPlasterContact.opr" "TradePainterLimewashedPlasterProfile1.i1"
		;
connectAttr "TradePainterLimewashedPlasterGrain.ocr" "TradePainterLimewashedPlasterProfile2.i1"
		;
connectAttr "TradePainterLimewashedPlasterBodyColour0.o" "TradePainterLimewashedPlasterBodyColour.i1[0]"
		;
connectAttr "TradePainterLimewashedPlasterBodyColour1.o" "TradePainterLimewashedPlasterBodyColour.i1[1]"
		;
connectAttr "TradePainterLimewashedPlasterBodyColour2.o" "TradePainterLimewashedPlasterBodyColour.i1[2]"
		;
connectAttr "TradePainterLimewashedPlasterBodyColour3.o" "TradePainterLimewashedPlasterBodyColour.i1[3]"
		;
connectAttr "TradePainterLimewashedPlasterGlaze.o1" "TradePainterLimewashedPlasterBodyColour0.i1"
		;
connectAttr "TradePainterLimewashedPlasterProcess.ocr" "TradePainterLimewashedPlasterBodyColour1.i1"
		;
connectAttr "TradePainterLimewashedPlasterContact.opr" "TradePainterLimewashedPlasterBodyColour2.i1"
		;
connectAttr "TradePainterLimewashedPlasterEdgeGauge.ocr" "TradePainterLimewashedPlasterBodyColour3.i1"
		;
connectAttr "TradePainterLimewashedPlasterBodyColour.o1" "TradePainterLimewashedPlasterPigment.v"
		;
connectAttr "TradePainterLimewashedPlasterBearing.o1" "TradePainterLimewashedPlasterScatter.v"
		;
connectAttr "TradePainterLimewashedPlasterPigment.oc" "TradePainterLimewashedPlaster.base_color"
		;
connectAttr "TradePainterLimewashedPlasterScatter.ocr" "TradePainterLimewashedPlaster.specular_roughness"
		;
connectAttr "TradePainterLimewashedPlasterStrike.o" "TradePainterLimewashedPlaster.n"
		;
connectAttr "TradePainterLimewashedPlasterProfile.o1" "TradePainterLimewashedPlasterStrike.bv"
		;
connectAttr "TradePainterLimewashedPlaster.out" "TradePainterLimewashedPlasterSG.ss"
		;
connectAttr "TradePainterLimewashedPlasterBenchShape.iog" "TradePainterLimewashedPlasterSG.dsm"
		 -na;
connectAttr "TradePainterLimewashedPlasterSG.msg" "materialInfo27.sg";
connectAttr "TradePainterLimewashedPlasterProfile.o1" "TradePainterLimewashedPlasterReading.i1x"
		;
connectAttr "TradePainterLimewashedPlasterScatter.ocr" "TradePainterLimewashedPlasterReading.i1y"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyLayout.o" "TradePainterBronzeUnderGreenGlazeBody.uv"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyLayout.ofs" "TradePainterBronzeUnderGreenGlazeBody.fs"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessChart.o" "TradePainterBronzeUnderGreenGlazeProcess.uv"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessChart.ofs" "TradePainterBronzeUnderGreenGlazeProcess.fs"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcess.ocr" "TradePainterBronzeUnderGreenGlazeProcessGauge.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionChart.o" "TradePainterBronzeUnderGreenGlazeInclusion.uv"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionChart.ofs" "TradePainterBronzeUnderGreenGlazeInclusion.fs"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusion.ocr" "TradePainterBronzeUnderGreenGlazeInclusionGauge.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainChart.o" "TradePainterBronzeUnderGreenGlazeGrain.uv"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainChart.ofs" "TradePainterBronzeUnderGreenGlazeGrain.fs"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeGrain.ocr" "TradePainterBronzeUnderGreenGlazeGrainGauge.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeChart.o" "TradePainterBronzeUnderGreenGlazeEdge.uv"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeChart.ofs" "TradePainterBronzeUnderGreenGlazeEdge.fs"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdge.ocr" "TradePainterBronzeUnderGreenGlazeEdgeGauge.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionGauge.ocr" "TradePainterBronzeUnderGreenGlazePlatelet.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazePlatelet.ocr" "TradePainterBronzeUnderGreenGlazeFlakes.c1r"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBody.ocr" "TradePainterBronzeUnderGreenGlazeFlakes.c2r"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessGauge.ocr" "TradePainterBronzeUnderGreenGlazeFlakes.b"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen0.o" "TradePainterBronzeUnderGreenGlazeSpecimen.i1[0]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen1.o" "TradePainterBronzeUnderGreenGlazeSpecimen.i1[1]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen2.o" "TradePainterBronzeUnderGreenGlazeSpecimen.i1[2]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazePlatelet.ocr" "TradePainterBronzeUnderGreenGlazeSpecimen0.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBody.ocr" "TradePainterBronzeUnderGreenGlazeSpecimen1.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessGauge.ocr" "TradePainterBronzeUnderGreenGlazeSpecimen2.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainGauge.ocr" "TradePainterBronzeUnderGreenGlazeContact.c1r"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeGauge.ocr" "TradePainterBronzeUnderGreenGlazeContact.c2r"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessGauge.ocr" "TradePainterBronzeUnderGreenGlazeContact.b"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing0.o" "TradePainterBronzeUnderGreenGlazeBearing.i1[0]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing1.o" "TradePainterBronzeUnderGreenGlazeBearing.i1[1]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing2.o" "TradePainterBronzeUnderGreenGlazeBearing.i1[2]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing3.o" "TradePainterBronzeUnderGreenGlazeBearing.i1[3]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeFlakes.opr" "TradePainterBronzeUnderGreenGlazeBearing0.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeContact.opr" "TradePainterBronzeUnderGreenGlazeBearing1.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeGauge.ocr" "TradePainterBronzeUnderGreenGlazeBearing2.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionGauge.ocr" "TradePainterBronzeUnderGreenGlazeBearing3.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile0.o" "TradePainterBronzeUnderGreenGlazeProfile.i1[0]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile1.o" "TradePainterBronzeUnderGreenGlazeProfile.i1[1]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile2.o" "TradePainterBronzeUnderGreenGlazeProfile.i1[2]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeFlakes.opr" "TradePainterBronzeUnderGreenGlazeProfile0.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeContact.opr" "TradePainterBronzeUnderGreenGlazeProfile1.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainGauge.ocr" "TradePainterBronzeUnderGreenGlazeProfile2.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour0.o" "TradePainterBronzeUnderGreenGlazeBodyColour.i1[0]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour1.o" "TradePainterBronzeUnderGreenGlazeBodyColour.i1[1]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour2.o" "TradePainterBronzeUnderGreenGlazeBodyColour.i1[2]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour3.o" "TradePainterBronzeUnderGreenGlazeBodyColour.i1[3]"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen.o1" "TradePainterBronzeUnderGreenGlazeBodyColour0.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessGauge.ocr" "TradePainterBronzeUnderGreenGlazeBodyColour1.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeContact.opr" "TradePainterBronzeUnderGreenGlazeBodyColour2.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeGauge.ocr" "TradePainterBronzeUnderGreenGlazeBodyColour3.i1"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour.o1" "TradePainterBronzeUnderGreenGlazePigment.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing.o1" "TradePainterBronzeUnderGreenGlazeScatter.v"
		;
connectAttr "TradePainterBronzeUnderGreenGlazePigment.oc" "TradePainterBronzeUnderGreenGlaze.base_color"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeScatter.ocr" "TradePainterBronzeUnderGreenGlaze.specular_roughness"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeStrike.o" "TradePainterBronzeUnderGreenGlaze.n"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile.o1" "TradePainterBronzeUnderGreenGlazeStrike.bv"
		;
connectAttr "TradePainterBronzeUnderGreenGlaze.out" "TradePainterBronzeUnderGreenGlazeSG.ss"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeBenchShape.iog" "TradePainterBronzeUnderGreenGlazeSG.dsm"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSG.msg" "materialInfo28.sg";
connectAttr "TradePainterBronzeUnderGreenGlazeProfile.o1" "TradePainterBronzeUnderGreenGlazeReading.i1x"
		;
connectAttr "TradePainterBronzeUnderGreenGlazeScatter.ocr" "TradePainterBronzeUnderGreenGlazeReading.i1y"
		;
connectAttr "TradePainterLinseedOilPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterDistemperSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterCaseinPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterShellacSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterFrenchPolishSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterCopalVarnishSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterSpiritVarnishSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterJapannedLacquerSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterPaintedTinSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterEnamelPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterSignwritersSizeSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterBituminousCoatingSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterTarredTimberSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterWaxPolishSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterEbonisedWoodSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterWalnutStainSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterRedOxidePrimerSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterGessoSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterMarbledPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterGrainedPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterBronzingPaintSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterGlaziersPuttySG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterOilclothVarnishSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterBerlinBlackSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterScumbledUmberDadoSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterBlueSizeBoundStencillingSG.pa" ":renderPartition.st" -na
		;
connectAttr "TradePainterLimewashedPlasterSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSG.pa" ":renderPartition.st" -na;
connectAttr "TradePainterLinseedOilPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterDistemper.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterCaseinPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterShellac.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterFrenchPolish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterCopalVarnish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterSpiritVarnish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterJapannedLacquer.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterPaintedTin.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterEnamelPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterSignwritersSize.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterBituminousCoating.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterTarredTimber.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterWaxPolish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterEbonisedWood.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterWalnutStain.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterRedOxidePrimer.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterGesso.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterMarbledPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterGrainedPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterBronzingPaint.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterGlaziersPutty.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterOilclothVarnish.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterBerlinBlack.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterScumbledUmberDado.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterBlueSizeBoundStencilling.msg" ":defaultShaderList1.s" -na
		;
connectAttr "TradePainterLimewashedPlaster.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterBronzeUnderGreenGlaze.msg" ":defaultShaderList1.s" -na;
connectAttr "TradePainterLinseedOilPaintBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintCarry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLinseedOilPaintReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBodyChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterDistemperProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterDistemperGrains.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBinder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBinder0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBinder1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBinder2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterDistemperStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterDistemperReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintCarry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintGlaze.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintGlaze0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintGlaze1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterCaseinPaintBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterCaseinPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterCaseinPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCaseinPaintStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterCaseinPaintReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacBodyChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterShellacInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterShellacGrainLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacEdgeChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacRaisedCoat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacRaisedCoat0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacRaisedCoat1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacRaisedCoat2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacRaisedCoat3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacGround.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterShellacContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterShellacBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterShellacBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterShellacProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterShellacBodyColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacBodyColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacBodyColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacBodyColour3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterShellacStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterShellacReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterFrenchPolishBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishCords.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterFrenchPolishSweep.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterFrenchPolishSweep0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterFrenchPolishSweep1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterFrenchPolishSweep2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterFrenchPolishGather.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterFrenchPolishGather0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishGather1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishGather2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterFrenchPolishStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterFrenchPolishReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishGround.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterCopalVarnishContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterCopalVarnishStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterCopalVarnishReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishCarry.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterSpiritVarnishBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishGlaze.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterSpiritVarnishGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSpiritVarnishReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerDam.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterJapannedLacquerDam0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerDam1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerDam2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerSet.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterJapannedLacquerContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterJapannedLacquerReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinGround.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterPaintedTinContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterPaintedTinBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterPaintedTinBearing0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinBearing1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinBearing2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinBearing3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterPaintedTinProfile0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinProfile1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinProfile2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterPaintedTinBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterPaintedTinStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterPaintedTinReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintPool.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintPool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintPool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintPool2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintVitrify.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEnamelPaintContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEnamelPaintBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEnamelPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEnamelPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEnamelPaintStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEnamelPaintReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterSignwritersSizeBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeCarry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterSignwritersSizeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingChill.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingChill0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingChill1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingGas.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingMelt.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingMelt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingMelt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingMelt2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBituminousCoatingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberGround.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterTarredTimberContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterTarredTimberStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterTarredTimberReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishEdgeChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterWaxPolishPores.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterWaxPolishPores0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishPores1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishPores2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishRay.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterWaxPolishContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBearing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBearing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBearing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBearing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBearing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishProfile.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishProfile0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishProfile1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishProfile2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWaxPolishStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWaxPolishReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEbonisedWoodBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodPores.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEbonisedWoodPores0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEbonisedWoodPores1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEbonisedWoodPores2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEbonisedWoodRay.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterEbonisedWoodContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterEbonisedWoodStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterEbonisedWoodReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainCarry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWalnutStainBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainGlaze.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWalnutStainGlaze0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWalnutStainGlaze1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWalnutStainContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterWalnutStainBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterWalnutStainBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterWalnutStainProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterWalnutStainStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterWalnutStainReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterRedOxidePrimerBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerGrains.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerCompaction.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerCompaction0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerCompaction1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerCompaction2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBinder.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBinder0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBinder1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBinder2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterRedOxidePrimerReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGessoBodyChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoProcessLayout.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterGessoInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGessoGrainLayout.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoEdgeChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoRaisedCoat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoRaisedCoat0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoRaisedCoat1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoRaisedCoat2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoRaisedCoat3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoGround.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBearing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBearing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBearing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBearing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBearing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoProfile.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoProfile0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoProfile1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoProfile2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoBodyColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoBodyColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoBodyColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoBodyColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoBodyColour3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGessoStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterGessoReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "TradePainterMarbledPaintBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintCarry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterMarbledPaintBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintGlaze.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterMarbledPaintGlaze0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterMarbledPaintGlaze1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterMarbledPaintContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterMarbledPaintStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterMarbledPaintReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintCarry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGrainedPaintBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintGlaze.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGrainedPaintGlaze0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterGrainedPaintGlaze1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterGrainedPaintContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGrainedPaintStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterGrainedPaintReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintFlakes.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzingPaintReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyVent.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterGlaziersPuttyContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterGlaziersPuttyReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishInclusionLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishRaisedCoat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishRaisedCoat0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishRaisedCoat1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishRaisedCoat2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishRaisedCoat3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishGround.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterOilclothVarnishReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackPool.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterBerlinBlackPool0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterBerlinBlackPool1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterBerlinBlackPool2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterBerlinBlackVitrify.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterBerlinBlackContact.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterBerlinBlackBearing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterBerlinBlackBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackProfile.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterBerlinBlackProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBerlinBlackStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "TradePainterBerlinBlackReading.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "TradePainterScumbledUmberDadoBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoEdgeLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoCarry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterScumbledUmberDadoReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingResist.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBath.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBath0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBath1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBath2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterProcessLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterGrainLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterCarry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBristles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBristles0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBristles1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBristles2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterLimewashedPlasterReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyLayout.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeFlakes.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeSpecimen2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBearing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProfile2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBodyColour3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "TradePainterLinseedOilPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterLinseedOilPaintProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLinseedOilPaintInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLinseedOilPaintInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLinseedOilPaintGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLinseedOilPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterLinseedOilPaintEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLinseedOilPaintPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLinseedOilPaintScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterDistemperBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperProcessGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterDistemperInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterDistemperGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperGrainGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterDistemperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCaseinPaintProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCaseinPaintInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterCaseinPaintGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCaseinPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCaseinPaintPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCaseinPaintScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacInclusionGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterShellacGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterShellacScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterFrenchPolishProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterFrenchPolishGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterFrenchPolishPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterFrenchPolishScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterCopalVarnishInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCopalVarnishInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterCopalVarnishGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterCopalVarnishCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterCopalVarnishScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSpiritVarnishBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSpiritVarnishBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSpiritVarnishProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSpiritVarnishInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSpiritVarnishInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterSpiritVarnishGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSpiritVarnishEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSpiritVarnishEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSpiritVarnishPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSpiritVarnishScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterJapannedLacquerBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterJapannedLacquerProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterJapannedLacquerInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterJapannedLacquerInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterJapannedLacquerGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterJapannedLacquerEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterJapannedLacquerEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterJapannedLacquerKeyway.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterJapannedLacquerPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterJapannedLacquerScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterPaintedTinBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterPaintedTinGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterPaintedTinScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEnamelPaintProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterEnamelPaintInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEnamelPaintInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterEnamelPaintGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEnamelPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEnamelPaintFrit.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEnamelPaintScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSignwritersSizeBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSignwritersSizeProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSignwritersSizeInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterSignwritersSizeInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterSignwritersSizeGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSignwritersSizeEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterSignwritersSizeEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterSignwritersSizePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterSignwritersSizeScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBituminousCoatingBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBituminousCoatingProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBituminousCoatingEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBituminousCoatingEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBituminousCoatingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterTarredTimberBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterTarredTimberInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterTarredTimberGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterTarredTimberCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterTarredTimberScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishInclusionGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterWaxPolishGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWaxPolishScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEbonisedWoodProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEbonisedWoodInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterEbonisedWoodGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterEbonisedWoodPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterEbonisedWoodScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterWalnutStainProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterWalnutStainInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterWalnutStainGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterWalnutStainPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterWalnutStainScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterRedOxidePrimerBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterRedOxidePrimerProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterRedOxidePrimerProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterRedOxidePrimerInclusion.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterRedOxidePrimerInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterRedOxidePrimerGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterRedOxidePrimerEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterRedOxidePrimerEdgeGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterRedOxidePrimerPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterRedOxidePrimerScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGessoBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoBodyGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoInclusionGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoEdgeGauge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoCover.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGessoScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterMarbledPaintProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterMarbledPaintInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterMarbledPaintInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterMarbledPaintGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterMarbledPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterMarbledPaintPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterMarbledPaintScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGrainedPaintGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGrainedPaintPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGrainedPaintScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBronzingPaintBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBronzingPaintProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBronzingPaintProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzingPaintInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBronzingPaintInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzingPaintGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBronzingPaintEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBronzingPaintEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBronzingPaintPlatelet.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBronzingPaintPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBronzingPaintScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGlaziersPuttyBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGlaziersPuttyProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGlaziersPuttyInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGlaziersPuttyInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterGlaziersPuttyGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGlaziersPuttyEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGlaziersPuttyEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGlaziersPuttyPress.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterGlaziersPuttyPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterGlaziersPuttyScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterOilclothVarnishBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterOilclothVarnishProcess.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterOilclothVarnishInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterOilclothVarnishGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterOilclothVarnishEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterOilclothVarnishCover.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterOilclothVarnishPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterOilclothVarnishScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBerlinBlackBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackBodyGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBerlinBlackProcess.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackProcessGauge.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "TradePainterBerlinBlackInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBerlinBlackInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBerlinBlackGrain.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackGrainGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBerlinBlackEdge.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackEdgeGauge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterBerlinBlackFrit.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterBerlinBlackScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "TradePainterScumbledUmberDadoBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterScumbledUmberDadoBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterScumbledUmberDadoGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterScumbledUmberDadoPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterScumbledUmberDadoScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingBite.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBlueSizeBoundStencillingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterBody.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLimewashedPlasterBodyGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterGrain.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLimewashedPlasterEdge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "TradePainterLimewashedPlasterEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterLimewashedPlasterScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeBody.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProcess.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeProcessGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusion.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeInclusionGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeGrain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeGrainGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeEdgeGauge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazePlatelet.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazePigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "TradePainterBronzeUnderGreenGlazeScatter.msg" ":defaultTextureList1.tx"
		 -na;
// End of Painter.ma
