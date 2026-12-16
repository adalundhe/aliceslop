//Maya ASCII 2027ff03 scene
//Name: Workshop.ma
//Last modified: Tue, Dec 15, 2026 07:03:41 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "BB2DD94D-C641-B940-A4FD-96A509B30CBF";
createNode transform -s -n "persp";
	rename -uid "9EB13F0A-AC41-F15C-99C2-AE90DE21D605";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "B7759F01-A54F-D81B-61D6-8D945C8047EF";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "3FFDCF95-B145-0FAE-84F2-0E86CE19185E";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "A50C6214-9E4E-F4F5-82E3-9A8EEC806015";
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
	rename -uid "822BADE8-8E4D-B780-F051-C79503869186";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "0EA9A67F-854B-5D70-8982-7792E4257981";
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
	rename -uid "2363C147-9141-3F93-6612-E3ADEA3083E9";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "6B96DA79-7846-817E-9E66-358F51A5BDC7";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "StockJacquardLiftCardBench";
	rename -uid "A6B29877-E142-269A-5648-E797622F23CA";
createNode mesh -n "StockJacquardLiftCardBenchShape" -p "StockJacquardLiftCardBench";
	rename -uid "B9FCA3FD-C34F-DF39-C551-DF9AC8B01BB6";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockWheatstoneTelegraphSlipBench";
	rename -uid "6CA39611-834D-06B3-55A6-B783A0DBBC82";
	setAttr ".t" -type "double3" 48 0 0 ;
createNode mesh -n "StockWheatstoneTelegraphSlipBenchShape" -p "StockWheatstoneTelegraphSlipBench";
	rename -uid "9C71FCCE-FA4E-2AB2-CFBA-1DA8DF763F8A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPerforatedSewingCardBench";
	rename -uid "DC3A8804-6347-838D-7BB4-9686072A7334";
	setAttr ".t" -type "double3" 96 0 0 ;
createNode mesh -n "StockPerforatedSewingCardBenchShape" -p "StockPerforatedSewingCardBench";
	rename -uid "EEF5255E-E148-8EFE-B2BD-1289554FFF2F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockElectricPenDuplicatingStencilBench";
	rename -uid "7879D85C-8747-474A-80DE-1F983788A40B";
	setAttr ".t" -type "double3" 144 0 0 ;
createNode mesh -n "StockElectricPenDuplicatingStencilBenchShape" -p "StockElectricPenDuplicatingStencilBench";
	rename -uid "EB794108-A748-F346-1A7D-B09DF258818F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEnamelFacedCallingCardBench";
	rename -uid "FF5CB0FC-2F4E-67F7-9BBE-F5AAD75D7C49";
	setAttr ".t" -type "double3" 192 0 0 ;
createNode mesh -n "StockEnamelFacedCallingCardBenchShape" -p "StockEnamelFacedCallingCardBench";
	rename -uid "751DBC5D-ED4E-2146-EEED-0EBBE375A699";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBarytaPhotographicBaseBench";
	rename -uid "772EDCD0-BE48-5DDF-D046-8897C7605023";
	setAttr ".t" -type "double3" 240 0 0 ;
createNode mesh -n "StockBarytaPhotographicBaseBenchShape" -p "StockBarytaPhotographicBaseBench";
	rename -uid "E7D2A356-0546-5383-9684-A481F398A494";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBrushCoatedArtPaperBench";
	rename -uid "BB1A4115-1548-4B33-4FC4-DEB349155764";
	setAttr ".t" -type "double3" 0 0 48 ;
createNode mesh -n "StockBrushCoatedArtPaperBenchShape" -p "StockBrushCoatedArtPaperBench";
	rename -uid "B749DE96-4A44-7635-2EEB-008C9888461A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPreparedTracingLinenBench";
	rename -uid "52C36009-3C4D-A71D-8931-D8A2BB209766";
	setAttr ".t" -type "double3" 48 0 48 ;
createNode mesh -n "StockPreparedTracingLinenBenchShape" -p "StockPreparedTracingLinenBench";
	rename -uid "46F4C008-1E4D-345A-7815-91A79DA9FF15";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockGlasspaperBench";
	rename -uid "D22E1078-FA4F-4BE9-6107-B4914C2A22D4";
	setAttr ".t" -type "double3" 96 0 48 ;
createNode mesh -n "StockGlasspaperBenchShape" -p "StockGlasspaperBench";
	rename -uid "A0377DF4-E34E-4554-82D2-928352D6A751";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEmeryClothBench";
	rename -uid "775C66C0-2E45-082A-2569-52B6777791D8";
	setAttr ".t" -type "double3" 144 0 48 ;
createNode mesh -n "StockEmeryClothBenchShape" -p "StockEmeryClothBench";
	rename -uid "5A64EB84-1545-F246-C313-1E8744A72B29";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockRougeChargedLeatherBuffBench";
	rename -uid "75E819FF-7741-0E91-F3A7-AD98D80C95E2";
	setAttr ".t" -type "double3" 192 0 48 ;
createNode mesh -n "StockRougeChargedLeatherBuffBenchShape" -p "StockRougeChargedLeatherBuffBench";
	rename -uid "78D3F462-4544-7197-057C-4D81500308F9";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBonnetStrawPlaitBench";
	rename -uid "0377F53F-7B4F-C583-4F8B-BA8C5D5C098C";
	setAttr ".t" -type "double3" 240 0 48 ;
createNode mesh -n "StockBonnetStrawPlaitBenchShape" -p "StockBonnetStrawPlaitBench";
	rename -uid "B7E4EF0A-1F44-8975-20BF-C3A7AE11E6C2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockStrawMarquetrySunburstBench";
	rename -uid "4F67EF4B-BC4B-C9CE-822B-789E51F2FFC2";
	setAttr ".t" -type "double3" 0 0 96 ;
createNode mesh -n "StockStrawMarquetrySunburstBenchShape" -p "StockStrawMarquetrySunburstBench";
	rename -uid "CACAE826-8940-2078-A5BE-68BBB9136684";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBrambleBoundSkepWallBench";
	rename -uid "D3B715FD-A843-6656-7C58-D8A7763C6207";
	setAttr ".t" -type "double3" 48 0 96 ;
createNode mesh -n "StockBrambleBoundSkepWallBenchShape" -p "StockBrambleBoundSkepWallBench";
	rename -uid "A28CD8D2-FF4C-7F2F-E2D6-2F8BAE26DC90";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockStrawBottleEnvelopeBench";
	rename -uid "968CDC5F-3E43-D669-B09B-2A995AF16A6B";
	setAttr ".t" -type "double3" 96 0 96 ;
createNode mesh -n "StockStrawBottleEnvelopeBenchShape" -p "StockStrawBottleEnvelopeBench";
	rename -uid "C515BA5A-9446-3FDF-D4C5-E3B88B91C37A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockOpenCaneSeatBench";
	rename -uid "F7FA0E7B-034B-43D0-8138-81AE18F4B368";
	setAttr ".t" -type "double3" 144 0 96 ;
createNode mesh -n "StockOpenCaneSeatBenchShape" -p "StockOpenCaneSeatBench";
	rename -uid "529725BE-C643-1E24-95C2-9999EAF23C40";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockCrimpedBottleWrapperBench";
	rename -uid "C2F3FBCF-8844-C213-BA67-30ADE0814196";
	setAttr ".t" -type "double3" 192 0 96 ;
createNode mesh -n "StockCrimpedBottleWrapperBenchShape" -p "StockCrimpedBottleWrapperBench";
	rename -uid "B8E8CDFB-9B49-89D4-CADC-C591042D9FDA";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockRuledDaybookLeafBench";
	rename -uid "9833A2B5-1B4D-89B9-3FE5-00ABDDC8CEFF";
	setAttr ".t" -type "double3" 240 0 96 ;
createNode mesh -n "StockRuledDaybookLeafBenchShape" -p "StockRuledDaybookLeafBench";
	rename -uid "17286116-1745-4D35-69CC-3A9A357EBD41";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockScallopedValentineLacePaperBench";
	rename -uid "D0D5F69B-C546-F756-E847-EE8E6B0BC536";
	setAttr ".t" -type "double3" 0 0 144 ;
createNode mesh -n "StockScallopedValentineLacePaperBenchShape" -p "StockScallopedValentineLacePaperBench";
	rename -uid "0AA18105-A445-A39E-C03B-12A11DC35861";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockDutchGiltBrocadePaperBench";
	rename -uid "C91A7EE1-D042-28BF-7E92-349020FD27CE";
	setAttr ".t" -type "double3" 48 0 144 ;
createNode mesh -n "StockDutchGiltBrocadePaperBenchShape" -p "StockDutchGiltBrocadePaperBench";
	rename -uid "4F71CFBF-6D4C-64C5-B3BC-2FA5DF7C0C65";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockGildedReliefCanvasHangingBench";
	rename -uid "06BD6408-FC4D-2467-B0B1-C8924958753F";
	setAttr ".t" -type "double3" 96 0 144 ;
createNode mesh -n "StockGildedReliefCanvasHangingBenchShape" -p "StockGildedReliefCanvasHangingBench";
	rename -uid "0893A233-C74D-B21A-E146-2AB41399CB9E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockFeatherCombedPasteboardBench";
	rename -uid "CC3F82F8-E04B-C55A-F223-53BB94DEDDDB";
	setAttr ".t" -type "double3" 144 0 144 ;
createNode mesh -n "StockFeatherCombedPasteboardBenchShape" -p "StockFeatherCombedPasteboardBench";
	rename -uid "A746F8B5-4B48-BAF2-09BE-7BB682BD9D71";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBlindRuledPhotographMountBench";
	rename -uid "563F1CB9-3141-C6CA-EDFE-A7B44767C53E";
	setAttr ".t" -type "double3" 192 0 144 ;
createNode mesh -n "StockBlindRuledPhotographMountBenchShape" -p "StockBlindRuledPhotographMountBench";
	rename -uid "119D2AA9-8346-90E3-C3F0-2398F2E87E21";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPleatedFanLeafBench";
	rename -uid "483D6192-9349-9758-064B-80B0AAF760BC";
	setAttr ".t" -type "double3" 240 0 144 ;
createNode mesh -n "StockPleatedFanLeafBenchShape" -p "StockPleatedFanLeafBench";
	rename -uid "00ADA4EE-BC46-E012-455C-C4888C94CB06";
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
	rename -uid "3236B882-DE40-D2C0-ED14-7CB8FCFA85D0";
	setAttr -s 26 ".lnk";
	setAttr -s 26 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "6D8CABF8-754E-7401-0272-AC857B7D11C4";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "0BE20F15-0E4D-FBCF-1887-EAA519722C87";
createNode displayLayerManager -n "layerManager";
	rename -uid "58EBF45E-FC4F-7360-43EE-38B10DCF0EF5";
createNode displayLayer -n "defaultLayer";
	rename -uid "4AED3066-984C-AED4-0590-8285A9E0D70C";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "D65E79EA-1F44-83F1-B80E-4ABBC00F8268";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "0E6345F9-4541-DBEC-3CCE-5B8B1598CE44";
	setAttr ".g" yes;
createNode fractal -n "StockJacquardLiftCardFormation";
	rename -uid "295CB459-C04C-1375-52B1-E99ECA9EFFAC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockJacquardLiftCardFormationChart";
	rename -uid "6969DC0E-9C47-175E-0D65-C29C381BCA66";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 1.3221977 0.89156377 ;
createNode fractal -n "StockJacquardLiftCardStriation";
	rename -uid "E52C5C27-A842-0A92-4D4F-41B6333C0ED5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockJacquardLiftCardStriationChart";
	rename -uid "B9F372F4-5641-2325-DD43-C38A17AA5DB3";
	setAttr ".re" -type "float2" 5.8751998 3.4128001 ;
	setAttr ".of" -type "float2" 1.7688386 1.1927358 ;
createNode fractal -n "StockJacquardLiftCardFibreTips";
	rename -uid "D48252C5-F747-48FA-7BC1-0EA133775C61";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockJacquardLiftCardFibreTipsChart";
	rename -uid "39FDE81B-C247-614C-05B2-C2A935868FCA";
	setAttr ".re" -type "float2" 87.360001 68.879997 ;
	setAttr ".of" -type "float2" 2.2154796 1.4939078 ;
createNode fractal -n "StockJacquardLiftCardFeltSide";
	rename -uid "E715F1C7-794F-E205-D64C-12BE5840DB83";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockJacquardLiftCardFeltSideChart";
	rename -uid "34FD1BD9-6A47-D0C7-0559-668668C883D1";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 59.4048 22.7304 ;
	setAttr ".of" -type "float2" 2.6621208 1.7950797 ;
createNode ramp -n "StockJacquardLiftCardFibreEnds";
	rename -uid "436B83D5-1046-EE6E-53F5-E68DD4E36444";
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
createNode plusMinusAverage -n "StockJacquardLiftCardShortFibre";
	rename -uid "62EA9525-674D-B99B-1B5E-1CA857CDC410";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockJacquardLiftCardShortFibre0";
	rename -uid "2C5E4DC1-4F49-1DB7-C902-848BACD4D1AF";
	setAttr ".i2" 0.51;
createNode multDL -n "StockJacquardLiftCardShortFibre1";
	rename -uid "97BFAAB1-B14E-37D1-A524-B6A816563524";
	setAttr ".i2" 0.32;
createNode multDL -n "StockJacquardLiftCardShortFibre2";
	rename -uid "BE2BF0D4-A242-E16E-156C-B6BE1AE3AE1C";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand0Spacing";
	rename -uid "C97D7CFA-F746-2F8E-B616-569AA4BD29CC";
createNode ramp -n "StockJacquardLiftCardLiftStripBand0";
	rename -uid "8F45F264-504B-8B02-F5F4-F88493BA7F18";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand1Spacing";
	rename -uid "C662F788-A848-EB70-6A01-2ABDBA3D89B0";
createNode ramp -n "StockJacquardLiftCardLiftStripBand1";
	rename -uid "98C3BD95-BD42-B45D-BE11-B6BEDE1CC6E1";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand2Spacing";
	rename -uid "5B6D97C6-E347-27D0-89A2-6CB3B28EC5C0";
createNode ramp -n "StockJacquardLiftCardLiftStripBand2";
	rename -uid "73F5AC6B-0D48-2923-C6A9-2DA92241FCEF";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand3Spacing";
	rename -uid "EC02A711-A14D-1CC1-50CF-BF81185E8D97";
createNode ramp -n "StockJacquardLiftCardLiftStripBand3";
	rename -uid "94FDCC0A-BE4F-4BAB-FE47-A7970CB79452";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand4Spacing";
	rename -uid "E18D7D38-CC4C-25E5-73B1-8EBC7F6BAF9A";
createNode ramp -n "StockJacquardLiftCardLiftStripBand4";
	rename -uid "0031064E-A145-9EEA-4B17-72B9360ED646";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand5Spacing";
	rename -uid "802DD10A-E847-DCB3-C7AE-7298FDFE6330";
createNode ramp -n "StockJacquardLiftCardLiftStripBand5";
	rename -uid "37187B04-E24C-F861-F250-13942994BC43";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand6Spacing";
	rename -uid "1437B3AC-5545-FE1E-2F6C-E88D1E5F4830";
createNode ramp -n "StockJacquardLiftCardLiftStripBand6";
	rename -uid "037E515E-AF44-A597-34C8-5F9F7D32C808";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripBand7Spacing";
	rename -uid "CD85E2F9-C046-37C9-6A1F-AA8437B3F056";
createNode ramp -n "StockJacquardLiftCardLiftStripBand7";
	rename -uid "9A6FD615-F14A-5893-1BCA-D994DB17D1F5";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.0625;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.125;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.1875;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.25;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.3125;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.375;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.4375;
	setAttr ".cel[7].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[8].ep" 0.5;
	setAttr ".cel[8].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[9].ep" 0.5625;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.625;
	setAttr ".cel[10].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[11].ep" 0.6875;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[12].ep" 0.75;
	setAttr ".cel[12].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[13].ep" 0.8125;
	setAttr ".cel[13].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[14].ep" 0.875;
	setAttr ".cel[14].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[15].ep" 0.9375;
	setAttr ".cel[15].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockJacquardLiftCardLiftStripSpacing";
	rename -uid "C0EEBA7A-3542-EA28-F678-F6AEF583DAED";
createNode ramp -n "StockJacquardLiftCardLiftStrip";
	rename -uid "1C827416-6546-6B0F-F027-6994B803448F";
	setAttr ".in" 0;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.125;
	setAttr ".cel[2].ep" 0.25;
	setAttr ".cel[3].ep" 0.375;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[5].ep" 0.625;
	setAttr ".cel[6].ep" 0.75;
	setAttr ".cel[7].ep" 0.875;
createNode place2dTexture -n "StockJacquardLiftCardPunchSpacing";
	rename -uid "9F3F0519-7C4C-E869-7DE4-5ABD421B1D55";
	setAttr ".re" -type "float2" 16 8 ;
createNode ramp -n "StockJacquardLiftCardPunch";
	rename -uid "48E4F340-B642-F9F3-A936-9BA3EE1BD1CE";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.45600000023841858;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.62199997901916504;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode multiplyDivide -n "StockJacquardLiftCardLiftPattern";
	rename -uid "2F1FDC77-EC4F-BDFC-F25C-50AFF64EAEC0";
createNode ramp -n "StockJacquardLiftCardThrough";
	rename -uid "1B13342A-AE49-F6CE-A2CB-96A766125B7A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.62000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[3].ep" 0.99800002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.016000001 0.016000001 0.016000001 ;
createNode ramp -n "StockJacquardLiftCardDrawnRim";
	rename -uid "FF1412C4-2440-ABC8-7EC2-81986EBDF279";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.63999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode ramp -n "StockJacquardLiftCardCompress";
	rename -uid "BE3444B8-4C40-67FB-754D-C8AD319A25D9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.19 0.19 0.19 ;
createNode ramp -n "StockJacquardLiftCardCutPulp";
	rename -uid "0FF87F5A-F44C-FF45-B886-119E98E41204";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.62999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
createNode plusMinusAverage -n "StockJacquardLiftCardPress";
	rename -uid "BFC29035-3F48-7A46-92E9-7C9FD7FEE3EB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockJacquardLiftCardPress0";
	rename -uid "36F31D93-034C-AC87-90F9-EFBCF99F673B";
	setAttr ".i2" 0.83;
createNode multDL -n "StockJacquardLiftCardPress1";
	rename -uid "44B7802C-CD41-B1FD-15C2-4E9FB27ABFB3";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "StockJacquardLiftCardImpression";
	rename -uid "D110077A-554F-FDA4-966C-2EBE1A95348D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockJacquardLiftCardImpression0";
	rename -uid "D478DD4D-5749-8DCB-AEEF-369ED1BABD62";
	setAttr ".i2" 0.7;
createNode multDL -n "StockJacquardLiftCardImpression1";
	rename -uid "61311489-F145-15AE-A34A-4F8A3921DD20";
	setAttr ".i2" 0.14;
createNode multDL -n "StockJacquardLiftCardImpression2";
	rename -uid "DF8C1AB1-DF4B-1EDB-3828-D3B030744EC7";
	setAttr ".i2" 0.1;
createNode multDL -n "StockJacquardLiftCardImpression3";
	rename -uid "CF07E6A2-5B41-406D-855F-D8AD9CCD8848";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockJacquardLiftCardContact";
	rename -uid "344C8C48-F641-EEBF-FFF3-96A008048BF9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockJacquardLiftCardContact0";
	rename -uid "A99591AD-5948-D1E9-D220-F58FF53C4053";
	setAttr ".i2" 0.66;
createNode multDL -n "StockJacquardLiftCardContact1";
	rename -uid "9E02E017-C745-897C-180C-7882AD22222C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockJacquardLiftCardContact2";
	rename -uid "D0855A4F-884D-9D7B-6299-39871906239B";
	setAttr ".i2" 0.17;
createNode multDL -n "StockJacquardLiftCardContact3";
	rename -uid "77A8A6DD-D049-0D7B-545C-38A650FC3B00";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockJacquardLiftCardSizing";
	rename -uid "538D53C3-4E42-1133-6C60-1E95BE21E906";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockJacquardLiftCardSizing0";
	rename -uid "85C68194-7440-F47C-2E38-ECB8D8D2A3B8";
	setAttr ".i2" 0.56;
createNode multDL -n "StockJacquardLiftCardSizing1";
	rename -uid "036A91E2-9740-3B6B-D61E-9E90AC848AEE";
	setAttr ".i2" 0.23;
createNode multDL -n "StockJacquardLiftCardSizing2";
	rename -uid "A5134B35-B94F-781E-C2A1-B68738FFEE8E";
	setAttr ".i2" 0.13;
createNode multDL -n "StockJacquardLiftCardSizing3";
	rename -uid "8E9DDA1B-BA45-54D9-23B3-B4BC2FA2AAFE";
	setAttr ".i2" 0.08;
createNode ramp -n "StockJacquardLiftCardPigment";
	rename -uid "E77D33B3-5D47-8880-EE6F-BAB3F868C84A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.088655584 0.056128491 0.016807375 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.23839757 0.12477182 0.033104766 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.43965718 0.2663556 0.093058966 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.69387174 0.57758045 0.31398872 ;
createNode ramp -n "StockJacquardLiftCardScatter";
	rename -uid "4302DCC6-BE41-54E7-A344-C0B899E0A6B0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode ramp -n "StockJacquardLiftCardSection";
	rename -uid "C7FE959D-8E4D-3372-F373-7F94D5E71DB7";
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
createNode ramp -n "StockJacquardLiftCardOpacity";
	rename -uid "A348723D-434A-F590-D1CF-EFB131EA7CF6";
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
createNode bump2d -n "StockJacquardLiftCardStrike";
	rename -uid "BF01DBEC-F54B-A192-2CF6-BDA327DD6450";
	setAttr ".bd" 0.032999999821186066;
createNode aiStandardSurface -n "StockJacquardLiftCard";
	rename -uid "F74C0089-F647-7B36-5AF0-87AB4A664189";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.070000000298023224;
	setAttr ".sheen_roughness" 0.44850000739097595;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.059999998658895493;
	setAttr ".coat_roughness" 0.5;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"sized rag pasteboard\", \"family\": \"pattern room\", \"finish\": \"edge compression at punched apertures\", \"key\": \"JacquardLiftCard\", \"name\": \"Jacquard lift card\", \"profile\": {\"chartCm\": [8.0, 4.0, 0.033], \"coat\": 0.06, \"coverage\": 0.91, \"detail\": \"card\", \"formation\": [16, 8, 0], \"palette\": [\"544323\", \"866333\", \"b18d56\", \"d9c898\"], \"repeat\": \"finite sample\", \"roughRange\": [0.5, 0.84], \"section\": \"board\", \"sheen\": 0.07, \"technique\": \"lift\"}, \"source\": \"\", \"structure\": \"rectangular excerpt of a punched floral lift sequence\"}";
createNode shadingEngine -n "StockJacquardLiftCardSG";
	rename -uid "940EF759-A54E-5641-DA0C-FE9CF0AF814F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "45C5DA02-3D46-0221-B010-CD82F3049F9A";
createNode polyPlane -n "polyPlane1";
	rename -uid "BE995367-3C41-26C0-208F-96B7C4D3E775";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex1";
	rename -uid "C20A3580-C847-4B64-AD9B-0CB3BDEACBC1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.036 0 ;
	setAttr ".rs" 1869892472;
createNode polyMoveVertex -n "polyMoveVertex2";
	rename -uid "EE9B264C-BF4E-9281-F8D3-2E90BE1B0449";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.012 0 ;
	setAttr ".pvt" -type "float3" 0 -0.035999998 2 ;
	setAttr ".rs" 1534979835;
createNode polyMoveVertex -n "polyMoveVertex3";
	rename -uid "06CB6967-B64A-4DE1-E381-E5B1BA2790BC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.012 0 ;
	setAttr ".pvt" -type "float3" 0 -0.012 1.6666666 ;
	setAttr ".rs" 85330283;
createNode multiplyDivide -n "StockJacquardLiftCardReading";
	rename -uid "4FEB92D7-C74F-4023-18C8-3989D7DC99FA";
createNode fractal -n "StockWheatstoneTelegraphSlipFormation";
	rename -uid "A5FC35D1-5D41-F004-1A39-8DA18B552FED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipFormationChart";
	rename -uid "6A82FE7A-E148-DAE9-3DA8-5C8F528982C8";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 6.6889195 4.5103679 ;
createNode fractal -n "StockWheatstoneTelegraphSlipStriation";
	rename -uid "4B29C440-044E-CA08-BBA8-2AA91B1C8002";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipStriationChart";
	rename -uid "440FC5FE-8B4D-A13E-8CA3-6498CFF8B0FA";
	setAttr ".re" -type "float2" 4.4064002 1.2798001 ;
	setAttr ".of" -type "float2" 7.1355605 4.8115396 ;
createNode fractal -n "StockWheatstoneTelegraphSlipFibreTips";
	rename -uid "5C90D3FD-D74A-3A27-E31F-F196D999D886";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipFibreTipsChart";
	rename -uid "4DAB1450-A047-51D9-60BA-8494648A522F";
	setAttr ".re" -type "float2" 57.959999 31.92 ;
	setAttr ".of" -type "float2" 7.5822015 5.1127119 ;
createNode fractal -n "StockWheatstoneTelegraphSlipFeltSide";
	rename -uid "257A1681-8A48-D47C-F957-91995837DB4E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipFeltSideChart";
	rename -uid "AC64394F-4249-A425-E41F-37A7573CA3E7";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 39.4128 10.5336 ;
	setAttr ".of" -type "float2" 8.028842 5.4138837 ;
createNode ramp -n "StockWheatstoneTelegraphSlipFibreEnds";
	rename -uid "50B53E94-F842-61EC-0805-49A2823F4814";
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
createNode plusMinusAverage -n "StockWheatstoneTelegraphSlipShortFibre";
	rename -uid "237586F2-5B4A-6B4B-C13B-A29D011715F7";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockWheatstoneTelegraphSlipShortFibre0";
	rename -uid "04C22108-0A42-4AC5-7CA3-C88246EC1025";
	setAttr ".i2" 0.51;
createNode multDL -n "StockWheatstoneTelegraphSlipShortFibre1";
	rename -uid "A77CE470-264F-14CC-C222-21BADA82BD4F";
	setAttr ".i2" 0.32;
createNode multDL -n "StockWheatstoneTelegraphSlipShortFibre2";
	rename -uid "63F4973A-B94E-C470-5C0C-DAB70FDC1282";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipHandPerforatorBand0Spacing";
	rename -uid "ADB2925E-664E-0157-E544-C0B314F09030";
createNode ramp -n "StockWheatstoneTelegraphSlipHandPerforatorBand0";
	rename -uid "D3041FCC-2442-21A5-5E5B-A7A1A8059FC5";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.083333335816860199;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.1666666716337204;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.3333333432674408;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.4166666567325592;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[7].ep" 0.58333331346511841;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.66666668653488159;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.83333331346511841;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.91666668653488159;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipHandPerforatorBand1Spacing";
	rename -uid "49073870-E44A-2D22-CF0A-C49AFD6A1DE5";
createNode ramp -n "StockWheatstoneTelegraphSlipHandPerforatorBand1";
	rename -uid "C3F7BB46-4E4C-73B4-96E0-5D88ADB2B374";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.083333335816860199;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.1666666716337204;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.3333333432674408;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.4166666567325592;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.58333331346511841;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.66666668653488159;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.83333331346511841;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.91666668653488159;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipHandPerforatorBand2Spacing";
	rename -uid "2941CF77-1D43-C1A1-6779-4D99F271A458";
createNode ramp -n "StockWheatstoneTelegraphSlipHandPerforatorBand2";
	rename -uid "28F204C9-1242-F3B1-2A46-A19D1229C2D3";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.083333335816860199;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.1666666716337204;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.3333333432674408;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.4166666567325592;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.58333331346511841;
	setAttr ".cel[7].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[8].ep" 0.66666668653488159;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.83333331346511841;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.91666668653488159;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipHandPerforatorSpacing";
	rename -uid "062398C0-C148-AEC1-F36B-D192B339E94C";
createNode ramp -n "StockWheatstoneTelegraphSlipHandPerforator";
	rename -uid "260E9D92-9F4E-21DB-6101-938BFE2FB96F";
	setAttr ".in" 0;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.3333333432674408;
	setAttr ".cel[2].ep" 0.66666668653488159;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipCodeSpacing";
	rename -uid "B20B2EC4-554A-3C7A-9DB5-95ABEC3A4AB2";
	setAttr ".re" -type "float2" 12 3 ;
createNode ramp -n "StockWheatstoneTelegraphSlipCode";
	rename -uid "A1F81A1D-0640-B5A4-3E70-F2BCC1FFAB38";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.37099999189376831;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.51399999856948853;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode multiplyDivide -n "StockWheatstoneTelegraphSlipDataHoles";
	rename -uid "E14342DD-7A48-424F-1E8C-EC94E7886063";
createNode place2dTexture -n "StockWheatstoneTelegraphSlipFeedSpacing";
	rename -uid "F9452682-8E4C-F534-83CD-34A89732D9AD";
	setAttr ".re" -type "float2" 12 3 ;
createNode ramp -n "StockWheatstoneTelegraphSlipFeed";
	rename -uid "C0EB455F-B04B-7EC1-7740-3FB403EDF3B8";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.2370000034570694;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.34700000286102295;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipDriveBand0Spacing";
	rename -uid "0909F2F9-6049-115A-6E24-AB81BB5096F7";
createNode ramp -n "StockWheatstoneTelegraphSlipDriveBand0";
	rename -uid "CAFF5E4F-1041-D532-E1DB-2FAF21C87B09";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.083333335816860199;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.1666666716337204;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[4].ep" 0.3333333432674408;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.4166666567325592;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[7].ep" 0.58333331346511841;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[8].ep" 0.66666668653488159;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[10].ep" 0.83333331346511841;
	setAttr ".cel[10].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[11].ep" 0.91666668653488159;
	setAttr ".cel[11].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipDriveBand1Spacing";
	rename -uid "79395D2C-4A4B-22CC-F3D5-35A84F70CF83";
createNode ramp -n "StockWheatstoneTelegraphSlipDriveBand1";
	rename -uid "9868305A-6746-C8BB-9FA8-36A9BAE8A5E8";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 12 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.083333335816860199;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.1666666716337204;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.25;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 0.3333333432674408;
	setAttr ".cel[4].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[5].ep" 0.4166666567325592;
	setAttr ".cel[5].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[6].ep" 0.5;
	setAttr ".cel[6].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[7].ep" 0.58333331346511841;
	setAttr ".cel[7].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[8].ep" 0.66666668653488159;
	setAttr ".cel[8].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[9].ep" 0.75;
	setAttr ".cel[9].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[10].ep" 0.83333331346511841;
	setAttr ".cel[10].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[11].ep" 0.91666668653488159;
	setAttr ".cel[11].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode place2dTexture -n "StockWheatstoneTelegraphSlipDriveSpacing";
	rename -uid "A97E5E41-6143-9A37-CE63-85A26BA4F787";
createNode ramp -n "StockWheatstoneTelegraphSlipDrive";
	rename -uid "23958226-DA46-5AD0-2ACA-86B3C928AE95";
	setAttr ".in" 0;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.3333333432674408;
	setAttr ".cel[2].ep" 0.66666668653488159;
createNode multiplyDivide -n "StockWheatstoneTelegraphSlipFeedHoles";
	rename -uid "13561EE9-BF41-55B5-F412-E6BB18B86370";
createNode condition -n "StockWheatstoneTelegraphSlipSlip";
	rename -uid "8BA371C6-D44E-DBC6-0007-749A86CE989B";
	setAttr ".op" 2;
createNode ramp -n "StockWheatstoneTelegraphSlipThrough";
	rename -uid "51B78274-5F4A-BFBB-7747-E3A0B5B72521";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.62000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[3].ep" 0.99800002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.016000001 0.016000001 0.016000001 ;
createNode ramp -n "StockWheatstoneTelegraphSlipDrawnRim";
	rename -uid "A68258F6-E94A-6FCB-3ED6-C6943F731922";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.63999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode ramp -n "StockWheatstoneTelegraphSlipCompress";
	rename -uid "695E535E-454F-730B-A9C7-63A85601E73D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.19 0.19 0.19 ;
createNode ramp -n "StockWheatstoneTelegraphSlipCutPulp";
	rename -uid "661C197C-4048-D7EC-A06F-AC8B74246CF7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.62999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
createNode plusMinusAverage -n "StockWheatstoneTelegraphSlipPress";
	rename -uid "067F7DE8-354D-CD58-DF5E-05966EECBD2F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockWheatstoneTelegraphSlipPress0";
	rename -uid "4A77FE98-7D4F-BDA9-7491-F4BBB03C170A";
	setAttr ".i2" 0.83;
createNode multDL -n "StockWheatstoneTelegraphSlipPress1";
	rename -uid "1D5B1826-7244-DFF8-7851-C1A52A8619E7";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "StockWheatstoneTelegraphSlipImpression";
	rename -uid "461614FD-C046-C2FD-CA09-31A17FF48DBA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWheatstoneTelegraphSlipImpression0";
	rename -uid "1BDEE8C2-C14A-4CA4-8AAE-D7A66DC10877";
	setAttr ".i2" 0.7;
createNode multDL -n "StockWheatstoneTelegraphSlipImpression1";
	rename -uid "97074E1F-D24D-F074-AF60-6B8A019E03E0";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWheatstoneTelegraphSlipImpression2";
	rename -uid "8747BB20-AE49-F4CD-1127-169B54047A3A";
	setAttr ".i2" 0.1;
createNode multDL -n "StockWheatstoneTelegraphSlipImpression3";
	rename -uid "FA04232D-F541-1B89-AC8E-D4AE322A2E77";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockWheatstoneTelegraphSlipContact";
	rename -uid "481F7E51-894D-6145-1527-DDB9D23295B6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWheatstoneTelegraphSlipContact0";
	rename -uid "649178E0-874B-1F2B-1B6F-0DB15B21242A";
	setAttr ".i2" 0.66;
createNode multDL -n "StockWheatstoneTelegraphSlipContact1";
	rename -uid "F1B13872-5248-BC01-89C1-DDB2E1004281";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWheatstoneTelegraphSlipContact2";
	rename -uid "E38722E0-2D45-CCDD-B4B2-1C923D7195E5";
	setAttr ".i2" 0.17;
createNode multDL -n "StockWheatstoneTelegraphSlipContact3";
	rename -uid "EFECED70-4D4E-004C-7F14-78A916E10301";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockWheatstoneTelegraphSlipSizing";
	rename -uid "696AFCA7-884A-2DA0-C721-30A0F95F4DF1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWheatstoneTelegraphSlipSizing0";
	rename -uid "A1D426F3-F048-A565-9532-C9B8149E993A";
	setAttr ".i2" 0.56;
createNode multDL -n "StockWheatstoneTelegraphSlipSizing1";
	rename -uid "D0F78A37-4749-F24E-B9AA-BEBA94DBEC68";
	setAttr ".i2" 0.23;
createNode multDL -n "StockWheatstoneTelegraphSlipSizing2";
	rename -uid "77021008-5F46-624E-0C10-CA90F144AAE2";
	setAttr ".i2" 0.13;
createNode multDL -n "StockWheatstoneTelegraphSlipSizing3";
	rename -uid "10E2606F-0946-6710-F123-5981EEB03124";
	setAttr ".i2" 0.08;
createNode ramp -n "StockWheatstoneTelegraphSlipPigment";
	rename -uid "2FA5E60C-894E-6903-D9BA-0F8288BCEA57";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.18447499 0.13563333 0.068478167 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.45078579 0.34191442 0.17788842 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.63759685 0.56471151 0.38132602 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.84687322 0.79910272 0.67244315 ;
createNode ramp -n "StockWheatstoneTelegraphSlipScatter";
	rename -uid "2698D649-F74F-E4D1-8568-FA8D732DAA07";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.685 0.685 0.685 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode ramp -n "StockWheatstoneTelegraphSlipSection";
	rename -uid "4258273E-0F4C-C765-DFCD-62971F953373";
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
createNode ramp -n "StockWheatstoneTelegraphSlipOpacity";
	rename -uid "AE623294-5248-649A-BFCF-1FABF599B584";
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
createNode bump2d -n "StockWheatstoneTelegraphSlipStrike";
	rename -uid "CDFE0291-774D-C72C-7120-31B88A993857";
	setAttr ".bd" 0.008999999612569809;
createNode aiStandardSurface -n "StockWheatstoneTelegraphSlip";
	rename -uid "E23D01BD-264E-B868-7ABF-54BB475A6D56";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.5 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.035000000149011612;
	setAttr ".coat_roughness" 0.54000002145767212;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"machine paper\", \"family\": \"telegraph room\", \"finish\": \"perforated ribbon\", \"key\": \"WheatstoneTelegraphSlip\", \"name\": \"Wheatstone telegraph slip\", \"profile\": {\"chartCm\": [6.0, 1.5, 0.009], \"coat\": 0.035, \"coverage\": 0.95, \"detail\": \"paper\", \"formation\": [12, 3, 0], \"palette\": [\"77674a\", \"b39e75\", \"d1c6a6\", \"ede7d6\"], \"repeat\": \"finite sample\", \"roughRange\": [0.54, 0.83], \"section\": \"sheet\", \"sheen\": 0.02, \"technique\": \"tape\"}, \"source\": \"\", \"structure\": \"two rows of paired code holes and a smaller feed row\"}";
createNode shadingEngine -n "StockWheatstoneTelegraphSlipSG";
	rename -uid "3A59BEC0-A243-ACEA-0E37-32B33DA9B931";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "669BBFB6-CD47-2EA9-278F-A793D54619BB";
createNode polyPlane -n "polyPlane2";
	rename -uid "CCDA9B2E-314C-3D81-6CE3-3FA77E8747C3";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex4";
	rename -uid "0542BB12-7146-BCD7-00ED-F386428F43E0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.018000000000000002 0 ;
	setAttr ".rs" 154542656;
createNode polyMoveVertex -n "polyMoveVertex5";
	rename -uid "5E65BA5D-9343-7830-AC66-08A4FB978A59";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0075 0 ;
	setAttr ".pvt" -type "float3" 0 0.017999999 0.75 ;
	setAttr ".rs" 1696819332;
createNode polyMoveVertex -n "polyMoveVertex6";
	rename -uid "7B2A996C-A54D-305C-D006-C08570EDD9EC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.003 0 ;
	setAttr ".pvt" -type "float3" 0 0.0074999998 0.625 ;
	setAttr ".rs" 399137269;
createNode polyMoveVertex -n "polyMoveVertex7";
	rename -uid "3BF11809-E848-F1A8-69A1-5784DD4BA0F2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.006 0 ;
	setAttr ".pvt" -type "float3" 0 0.003 0.5 ;
	setAttr ".rs" 88672942;
createNode polyMoveVertex -n "polyMoveVertex8";
	rename -uid "DFF9A3E1-CB44-FD55-5B62-E3A60DFA7452";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.021 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0060000001 -0.5 ;
	setAttr ".rs" 510832197;
createNode polyMoveVertex -n "polyMoveVertex9";
	rename -uid "F3ACF082-0D48-6ADE-097A-D89CD50C4B66";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.052500000000000005 0 ;
	setAttr ".pvt" -type "float3" 0 -0.021 -0.625 ;
	setAttr ".rs" 1465930517;
createNode multiplyDivide -n "StockWheatstoneTelegraphSlipReading";
	rename -uid "DA2EC3CC-F644-2752-31CE-1181E1C60E23";
createNode fractal -n "StockPerforatedSewingCardFormation";
	rename -uid "4A1EA01A-7348-B7F5-4C0C-42891E03C949";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPerforatedSewingCardFormationChart";
	rename -uid "8D7F931E-A24C-8307-871D-2BA98F09CFD7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.8024554 1.889708 ;
createNode fractal -n "StockPerforatedSewingCardStriation";
	rename -uid "0C58F4A4-254B-3505-B655-89B575CD12A3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPerforatedSewingCardStriationChart";
	rename -uid "BDFA7091-1A46-5A33-C1DD-E389C561E480";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 20 22 ;
	setAttr ".of" -type "float2" 3.2490964 2.1908801 ;
createNode fractal -n "StockPerforatedSewingCardFibreTips";
	rename -uid "96DDC723-274E-B6CD-D2AE-83BFE2895A7C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPerforatedSewingCardFibreTipsChart";
	rename -uid "96E33C43-C04E-7C1B-6415-578DD5E60586";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 66 104 ;
	setAttr ".of" -type "float2" 3.6957374 2.4920521 ;
createNode fractal -n "StockPerforatedSewingCardFeltSide";
	rename -uid "4956FCEF-8F45-E1A7-2E9C-418016A5AE72";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPerforatedSewingCardFeltSideChart";
	rename -uid "ABB9F888-0F4F-4F8A-92AF-B68815FF1D70";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 44 34 ;
	setAttr ".of" -type "float2" 4.1423783 2.7932241 ;
createNode ramp -n "StockPerforatedSewingCardFibreEnds";
	rename -uid "2515206E-3D47-A7E1-172D-5A896004E894";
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
createNode plusMinusAverage -n "StockPerforatedSewingCardShortFibre";
	rename -uid "BDAF2478-F343-E482-0A89-4392E64F9352";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPerforatedSewingCardShortFibre0";
	rename -uid "9E27FBC3-9C47-E4B9-67B4-E8A9F6333B14";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPerforatedSewingCardShortFibre1";
	rename -uid "B07539F9-114C-CBD9-0E1A-0585A0293309";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPerforatedSewingCardShortFibre2";
	rename -uid "6EA89E78-6D4B-6F13-31C5-A39D733D080F";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPerforatedSewingCardPiercingSpacing";
	rename -uid "AA29230A-C543-4F53-E047-E19E11EDF270";
	setAttr ".re" -type "float2" 14 14 ;
createNode ramp -n "StockPerforatedSewingCardPiercing";
	rename -uid "D2134567-7D44-506E-A02D-30A481A845CB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.39800000190734863;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.53600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode ramp -n "StockPerforatedSewingCardThrough";
	rename -uid "ECFD192A-BF4D-EC81-E3DA-7184BA6509A1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.62000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[3].ep" 0.99800002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.016000001 0.016000001 0.016000001 ;
createNode ramp -n "StockPerforatedSewingCardDrawnRim";
	rename -uid "2992ECFB-AE47-8228-27A3-1EABEEAFDAB4";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.63999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode ramp -n "StockPerforatedSewingCardCompress";
	rename -uid "66A4C912-9E41-2431-3980-479812A139F2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.19 0.19 0.19 ;
createNode ramp -n "StockPerforatedSewingCardCutPulp";
	rename -uid "6B5974BE-9C47-69BB-F63D-97A3243A461D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.62999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
createNode plusMinusAverage -n "StockPerforatedSewingCardPress";
	rename -uid "9FDE9683-AF43-FCF9-49AE-A793E0987C19";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPerforatedSewingCardPress0";
	rename -uid "255DF084-0C41-EAC3-1082-F597F6CB308D";
	setAttr ".i2" 0.83;
createNode multDL -n "StockPerforatedSewingCardPress1";
	rename -uid "6DD21883-1A41-00C9-5D32-408EBED20CBC";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "StockPerforatedSewingCardImpression";
	rename -uid "0ACAA334-3D49-3477-F17A-6F83238934BA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPerforatedSewingCardImpression0";
	rename -uid "6ED9460E-3746-5835-C5C1-DCB157ED083E";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPerforatedSewingCardImpression1";
	rename -uid "26F07D3C-B446-48CC-BB7D-CDAE8E8EEE8C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPerforatedSewingCardImpression2";
	rename -uid "6D421E76-FA42-B8AB-AAAC-71B66D92DA53";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPerforatedSewingCardImpression3";
	rename -uid "03F22F60-3941-1570-19AB-E68EE295626C";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPerforatedSewingCardContact";
	rename -uid "FF582447-C94E-9B9C-3211-E4A1C4049110";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPerforatedSewingCardContact0";
	rename -uid "655ECEFA-C24F-191F-3D39-8580180D75C6";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPerforatedSewingCardContact1";
	rename -uid "595999AF-454C-5C6E-5CBD-1AA090FC4073";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPerforatedSewingCardContact2";
	rename -uid "6E2140D7-8F43-15C9-28B7-62A6E05835C8";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPerforatedSewingCardContact3";
	rename -uid "8CC3C179-F34A-09A5-459B-5BBA984AF58A";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPerforatedSewingCardSizing";
	rename -uid "4206E96A-C440-02CE-93EA-65A2DAFDD7DF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPerforatedSewingCardSizing0";
	rename -uid "83E94019-4E4E-DBD3-1841-4BAC32B2BC2C";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPerforatedSewingCardSizing1";
	rename -uid "2D17697C-6C4D-F778-9370-43A446329C0F";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPerforatedSewingCardSizing2";
	rename -uid "344B7AA7-5748-75CE-455D-7A9F54469C3E";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPerforatedSewingCardSizing3";
	rename -uid "C2F9B013-0B41-7E03-6EC0-C99D52F3DE45";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPerforatedSewingCardPigment";
	rename -uid "BDB16E26-4B44-C027-A457-1FB2778205DB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.17144111 0.11953843 0.05780543 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.47353148 0.32314321 0.13843161 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.64447969 0.50888133 0.30946892 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.838799 0.71569347 0.50288647 ;
createNode ramp -n "StockPerforatedSewingCardScatter";
	rename -uid "F1AAE052-AD4A-62C5-BA34-33866FB29EF7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
createNode ramp -n "StockPerforatedSewingCardSection";
	rename -uid "2D30F1A0-144D-55B2-366E-2FA10F1709ED";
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
createNode ramp -n "StockPerforatedSewingCardOpacity";
	rename -uid "51F244F9-9048-BA01-0515-C79811F1B607";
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
createNode bump2d -n "StockPerforatedSewingCardStrike";
	rename -uid "0BB2A80E-3E4E-07C0-30CD-A6BD10F789C6";
	setAttr ".bd" 0.020999999716877937;
createNode aiStandardSurface -n "StockPerforatedSewingCard";
	rename -uid "FA4916CD-D145-80FF-E296-ABAA8C28D348";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.54 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.54 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.070000000298023224;
	setAttr ".sheen_roughness" 0.44850000739097595;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.030999999493360519;
	setAttr ".coat_roughness" 0.50999999046325684;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cream card\", \"family\": \"fancy work\", \"finish\": \"punched ground\", \"key\": \"PerforatedSewingCard\", \"name\": \"Perforated sewing card\", \"profile\": {\"chartCm\": [2.54, 2.54, 0.021], \"coat\": 0.031, \"coverage\": 0.83, \"detail\": \"card\", \"formation\": [14, 14, 0], \"palette\": [\"736144\", \"b79a68\", \"d2bd97\", \"ecdcbc\"], \"repeat\": \"paired placements\", \"roughRange\": [0.51, 0.83], \"section\": \"panel\", \"sheen\": 0.07, \"technique\": \"pierced\"}, \"source\": \"\", \"structure\": \"regular holes at fourteen per inch with indented rims\"}";
createNode shadingEngine -n "StockPerforatedSewingCardSG";
	rename -uid "EBE88A13-EB4F-4B52-BEF7-BB9A086CF129";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "4B7EB5D6-8840-5342-D9A2-E5A4BB4D16B7";
createNode polyPlane -n "polyPlane3";
	rename -uid "582A304E-F244-EB30-EB87-FF88C1BAB245";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex10";
	rename -uid "38208068-6B4F-9984-7259-5DA34104747B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.05588 0 ;
	setAttr ".rs" 413972039;
createNode polyMoveVertex -n "polyMoveVertex11";
	rename -uid "9994B22F-9040-9E1A-074D-869110D5C3C8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.02286 0 ;
	setAttr ".pvt" -type "float3" 0 -0.055879999 1.27 ;
	setAttr ".rs" 1398872633;
createNode polyMoveVertex -n "polyMoveVertex12";
	rename -uid "AB0A7227-E248-2B55-6AA2-D0AE8281E6CA";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.00508 0 ;
	setAttr ".pvt" -type "float3" 0 -0.02286 1.0583333 ;
	setAttr ".rs" 739615390;
createNode polyMoveVertex -n "polyMoveVertex13";
	rename -uid "02267E25-9C47-4F8F-0EBA-2EAEE3E8EED3";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.012700000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 0.00508 -1.0583332 ;
	setAttr ".rs" 587194275;
createNode multiplyDivide -n "StockPerforatedSewingCardReading";
	rename -uid "EFCB6E98-BA49-C538-9CCA-72BC476EEF4F";
createNode fractal -n "StockElectricPenDuplicatingStencilFormation";
	rename -uid "70151567-9948-190B-300F-408A6957BFAC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilFormationChart";
	rename -uid "6A8B5FBB-E846-A1DB-E3B5-0CA957A0F99B";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 2.0465791 1.3800174 ;
createNode fractal -n "StockElectricPenDuplicatingStencilStriation";
	rename -uid "C55A6A60-C045-1B23-E475-929C570CD7B7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilStriationChart";
	rename -uid "DC6E0C48-E240-265A-828C-678807743268";
	setAttr ".re" -type "float2" 42.268799 23.889601 ;
	setAttr ".of" -type "float2" 2.4932201 1.6811894 ;
createNode fractal -n "StockElectricPenDuplicatingStencilFibreTips";
	rename -uid "700A1361-EC46-52A3-38E0-EDB3B850C9C6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilFibreTipsChart";
	rename -uid "D862E295-9B4C-CF30-404B-9C86590617FF";
	setAttr ".re" -type "float2" 38.639999 42.84 ;
	setAttr ".of" -type "float2" 2.9398611 1.9823613 ;
createNode fractal -n "StockElectricPenDuplicatingStencilFeltSide";
	rename -uid "AEFCB7F4-A74E-4F76-56BA-C29182A21009";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilFeltSideChart";
	rename -uid "82536AF0-F446-9B8F-E380-37B9457F4439";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 26.2752 14.1372 ;
	setAttr ".of" -type "float2" 3.386502 2.2835333 ;
createNode ramp -n "StockElectricPenDuplicatingStencilFibreEnds";
	rename -uid "0198C735-294F-FDA6-EDFE-359CAAC42317";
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
createNode plusMinusAverage -n "StockElectricPenDuplicatingStencilShortFibre";
	rename -uid "7ADAA7D0-E944-5074-2E9A-C2AF75D8D2CB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockElectricPenDuplicatingStencilShortFibre0";
	rename -uid "C22981DD-684A-3B0E-4F78-119D8674C7EB";
	setAttr ".i2" 0.51;
createNode multDL -n "StockElectricPenDuplicatingStencilShortFibre1";
	rename -uid "B9E29683-E64D-7862-ED7D-328B17F2A945";
	setAttr ".i2" 0.32;
createNode multDL -n "StockElectricPenDuplicatingStencilShortFibre2";
	rename -uid "3FA421F8-3343-C157-AD91-39B9EFCDB641";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilPenStrokeSpacing";
	rename -uid "947E6C8A-1D49-23F4-706C-959DD012515C";
	setAttr ".re" -type "float2" 3 2 ;
createNode ramp -n "StockElectricPenDuplicatingStencilPenStroke";
	rename -uid "A117F7F7-EC42-0718-B0DD-EAA7B1530609";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[2].ep" 0.27000001072883606;
	setAttr ".cel[2].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[4].ep" 0.56999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 0.62000000476837158;
	setAttr ".cel[5].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[6].ep" 0.67000001668930054;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".vw" 0.24300000071525574;
createNode place2dTexture -n "StockElectricPenDuplicatingStencilPinSpacing";
	rename -uid "6510E85C-A346-A6D5-50E7-92AA4C1779A8";
	setAttr ".re" -type "float2" 74 36 ;
createNode ramp -n "StockElectricPenDuplicatingStencilPin";
	rename -uid "559326FF-4842-ECAA-A817-2A85FA0EDC98";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.3919999897480011;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.60699999332427979;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode ramp -n "StockElectricPenDuplicatingStencilPath";
	rename -uid "6B1A33F0-7D40-EDD1-761F-22B1849EDAD6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.15999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode multiplyDivide -n "StockElectricPenDuplicatingStencilTransfer";
	rename -uid "431AC50E-9744-E1EE-0D89-11BC03514B4D";
createNode ramp -n "StockElectricPenDuplicatingStencilThrough";
	rename -uid "5D304367-324B-3F66-4AD0-3190C03D9EEC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.62000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[3].ep" 0.99800002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.016000001 0.016000001 0.016000001 ;
createNode ramp -n "StockElectricPenDuplicatingStencilDrawnRim";
	rename -uid "A9551152-444A-3E65-1B6C-1AAD02CA0D2E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.31999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.63999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[5].ep" 0.81999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode ramp -n "StockElectricPenDuplicatingStencilCompress";
	rename -uid "F8BB79C2-B846-976F-3D30-009C90F8E630";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[1].ep" 0.2199999988079071;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.19 0.19 0.19 ;
createNode ramp -n "StockElectricPenDuplicatingStencilCutPulp";
	rename -uid "B144000A-A343-4B4C-47CF-C88AD24BC072";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.62999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.11 0.11 0.11 ;
createNode plusMinusAverage -n "StockElectricPenDuplicatingStencilPress";
	rename -uid "EFB399E8-7B45-63C0-FFEA-AFBB3DCDD85A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockElectricPenDuplicatingStencilPress0";
	rename -uid "9914A9B3-5B48-E15E-0471-EE93672A40B2";
	setAttr ".i2" 0.83;
createNode multDL -n "StockElectricPenDuplicatingStencilPress1";
	rename -uid "9969D7BD-9945-CBC2-2DB9-6387C084E853";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "StockElectricPenDuplicatingStencilImpression";
	rename -uid "C7C01033-7C44-A5BD-FC26-44B1D7692CB6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElectricPenDuplicatingStencilImpression0";
	rename -uid "BE9DACBE-AB4D-8C92-8861-DD9967274A49";
	setAttr ".i2" 0.7;
createNode multDL -n "StockElectricPenDuplicatingStencilImpression1";
	rename -uid "CAED8125-9042-4CE2-5FA9-E9A0EF5DCE15";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElectricPenDuplicatingStencilImpression2";
	rename -uid "942B85B6-5941-C80B-EBA5-88ADE5F55249";
	setAttr ".i2" 0.1;
createNode multDL -n "StockElectricPenDuplicatingStencilImpression3";
	rename -uid "234B48B0-AE46-0CF4-99B5-D7BB1A80395E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockElectricPenDuplicatingStencilContact";
	rename -uid "DF697068-DA48-E7FF-C211-0EB872F85DCB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElectricPenDuplicatingStencilContact0";
	rename -uid "E75ACB19-3145-AC3F-B095-AF958A039AFE";
	setAttr ".i2" 0.66;
createNode multDL -n "StockElectricPenDuplicatingStencilContact1";
	rename -uid "65E10263-334C-C523-8145-809FB9D94429";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElectricPenDuplicatingStencilContact2";
	rename -uid "29B2EA49-DC49-B608-5E85-0487B9EFC1B5";
	setAttr ".i2" 0.17;
createNode multDL -n "StockElectricPenDuplicatingStencilContact3";
	rename -uid "106E7232-654D-D837-AC63-F0A76598C304";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockElectricPenDuplicatingStencilSizing";
	rename -uid "A7E56E1A-5741-31E8-9CED-DCA02593FDD6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElectricPenDuplicatingStencilSizing0";
	rename -uid "1130D3B3-A743-8ACE-A7CD-8E832E1A7DDE";
	setAttr ".i2" 0.56;
createNode multDL -n "StockElectricPenDuplicatingStencilSizing1";
	rename -uid "B15DF717-7D47-0521-37C4-609B989139C7";
	setAttr ".i2" 0.23;
createNode multDL -n "StockElectricPenDuplicatingStencilSizing2";
	rename -uid "7A26E677-474A-1BF7-6AC2-EE91DFEEBD89";
	setAttr ".i2" 0.13;
createNode multDL -n "StockElectricPenDuplicatingStencilSizing3";
	rename -uid "A8552628-A843-54DA-0E5F-6CB0E7196F2A";
	setAttr ".i2" 0.08;
createNode ramp -n "StockElectricPenDuplicatingStencilPigment";
	rename -uid "A6036473-814A-74F8-FB31-A19FC039A332";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.078187421 0.051269457 0.02121901 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.34670407 0.22322796 0.088655584 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.55201143 0.41254261 0.20863687 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.76815116 0.64447969 0.45078579 ;
createNode ramp -n "StockElectricPenDuplicatingStencilScatter";
	rename -uid "A49EC951-8941-34E4-6C0B-B886CC4E073A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode ramp -n "StockElectricPenDuplicatingStencilSection";
	rename -uid "F5DF61E7-F944-5394-FE12-35A5D8433024";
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
createNode ramp -n "StockElectricPenDuplicatingStencilOpacity";
	rename -uid "E6329998-A145-3BCC-4D46-A9B4CB2FF17D";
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
createNode bump2d -n "StockElectricPenDuplicatingStencilStrike";
	rename -uid "08547C4D-7049-843D-27C3-B4B7472101E1";
	setAttr ".bd" 0.012000000104308128;
createNode aiStandardSurface -n "StockElectricPenDuplicatingStencil";
	rename -uid "30FC3834-B242-EB6F-5E1B-7D97291A8F16";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.10000000149011612;
	setAttr ".sheen_roughness" 0.46500000357627869;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.02500000037252903;
	setAttr ".coat_roughness" 0.54000002145767212;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag paper\", \"family\": \"copying office\", \"finish\": \"pierced transfer master\", \"key\": \"ElectricPenDuplicatingStencil\", \"name\": \"Electric pen duplicating stencil\", \"profile\": {\"chartCm\": [4.0, 2.0, 0.012], \"coat\": 0.025, \"coverage\": 0.96, \"detail\": \"paper\", \"formation\": [74, 36, 0], \"palette\": [\"4f4028\", \"9f8254\", \"c4ac7e\", \"e3d2b3\"], \"repeat\": \"finite sample\", \"roughRange\": [0.54, 0.88], \"section\": \"sheet\", \"sheen\": 0.1, \"technique\": \"stencil\"}, \"source\": \"\", \"structure\": \"closely spaced pin perforations tracing a free double scroll\"}";
createNode shadingEngine -n "StockElectricPenDuplicatingStencilSG";
	rename -uid "6CC9D988-D743-D6B5-A318-558559D3620C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "C9DDB4F7-3143-64E9-F940-B599900F3FEB";
createNode polyPlane -n "polyPlane4";
	rename -uid "B67D5903-1640-5DDD-DFD1-22966331338C";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex14";
	rename -uid "AD1AF36D-7449-F89D-6676-C69E6514BF91";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.024 0 ;
	setAttr ".rs" 680744711;
createNode polyMoveVertex -n "polyMoveVertex15";
	rename -uid "3B85F9A0-274C-18B3-1ADA-3AA076ABEA7D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.01 0 ;
	setAttr ".pvt" -type "float3" 0 0.024 1 ;
	setAttr ".rs" 48772848;
createNode polyMoveVertex -n "polyMoveVertex16";
	rename -uid "FF7ED3D8-A24F-02DE-3385-558A16093995";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.004 0 ;
	setAttr ".pvt" -type "float3" 0 0.0099999998 0.83333331 ;
	setAttr ".rs" 2104872070;
createNode polyMoveVertex -n "polyMoveVertex17";
	rename -uid "08DB845D-FC47-B51F-0CCC-3786B1B26A0F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.008 0 ;
	setAttr ".pvt" -type "float3" 0 0.0040000002 0.66666663 ;
	setAttr ".rs" 490384350;
createNode polyMoveVertex -n "polyMoveVertex18";
	rename -uid "6CB997A3-2642-9BCA-17D1-E4AFB8750C9C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.028 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0080000004 -0.66666675 ;
	setAttr ".rs" 1422045188;
createNode polyMoveVertex -n "polyMoveVertex19";
	rename -uid "F062ED7C-8746-26D0-A15B-9DBE5AF08561";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.07 0 ;
	setAttr ".pvt" -type "float3" 0 -0.028000001 -0.83333337 ;
	setAttr ".rs" 475020116;
createNode multiplyDivide -n "StockElectricPenDuplicatingStencilReading";
	rename -uid "0F1C3A4E-9749-60CA-72DF-9EADDC479435";
createNode fractal -n "StockEnamelFacedCallingCardFormation";
	rename -uid "71DC3D4C-7340-0D51-206A-669C9ADE2955";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockEnamelFacedCallingCardFormationChart";
	rename -uid "018AC009-4841-A687-A236-FD918D660372";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 4.0622492 2.7391927 ;
createNode fractal -n "StockEnamelFacedCallingCardStriation";
	rename -uid "B5F7E962-D745-B7A4-7684-B3AE3F096CED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEnamelFacedCallingCardStriationChart";
	rename -uid "1D875EB9-6E4A-7A69-D0E4-A99891220D47";
	setAttr ".rf" 1;
	setAttr ".re" -type "float2" 6.6096001 4.6925998 ;
	setAttr ".of" -type "float2" 4.5088902 3.0403645 ;
createNode fractal -n "StockEnamelFacedCallingCardFibreTips";
	rename -uid "38836ABB-6046-3A9D-9396-48B2A16F2DCB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEnamelFacedCallingCardFibreTipsChart";
	rename -uid "F4C732BE-4E45-E970-BA36-2CA4A13E0D57";
	setAttr ".rf" 1;
	setAttr ".re" -type "float2" 94.080002 91.139999 ;
	setAttr ".of" -type "float2" 4.9555311 3.3415365 ;
createNode fractal -n "StockEnamelFacedCallingCardFeltSide";
	rename -uid "3DA003BD-C74B-8C2C-0406-2FAEDEADCA13";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockEnamelFacedCallingCardFeltSideChart";
	rename -uid "271CCDAA-D543-BB21-4A1C-18B3D7358DE1";
	setAttr ".rf" 64;
	setAttr ".re" -type "float2" 63.9744 30.0762 ;
	setAttr ".of" -type "float2" 5.4021721 3.6427085 ;
createNode ramp -n "StockEnamelFacedCallingCardFibreEnds";
	rename -uid "68B4F518-F149-7D00-D377-F38F2F27D7AC";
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
createNode plusMinusAverage -n "StockEnamelFacedCallingCardShortFibre";
	rename -uid "D320CC27-0C44-D78B-4E07-C88EF1B3C20A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardShortFibre0";
	rename -uid "80BAF443-8648-42F8-B71D-78B3567D3EFB";
	setAttr ".i2" 0.51;
createNode multDL -n "StockEnamelFacedCallingCardShortFibre1";
	rename -uid "5663EF00-3248-A85D-3EFD-FDB44327824D";
	setAttr ".i2" 0.32;
createNode multDL -n "StockEnamelFacedCallingCardShortFibre2";
	rename -uid "C565AA0F-A543-7B69-1D5E-489C4BCC8A67";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockEnamelFacedCallingCardPlatenSpacing";
	rename -uid "E0AE08D4-4C4A-39E4-9066-71A39CC2145B";
createNode ramp -n "StockEnamelFacedCallingCardPlaten";
	rename -uid "EC5E6020-534D-FE77-DA1B-3F980DF0DC70";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 10 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.81999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[2].ep" 0.86000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[4].ep" 0.90100002288818359;
	setAttr ".cel[4].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[5].ep" 0.91399997472763062;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.93599998950958252;
	setAttr ".cel[6].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[7].ep" 0.9649999737739563;
	setAttr ".cel[7].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[8].ep" 0.98900002241134644;
	setAttr ".cel[8].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
	setAttr ".cel[9].ep" 1;
	setAttr ".cel[9].ec" -type "float3" 0.12 0.12 0.12 ;
createNode fractal -n "StockEnamelFacedCallingCardPigmentCloud";
	rename -uid "35011840-D146-1FA6-EB04-639D339227B2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockEnamelFacedCallingCardPigmentCloudChart";
	rename -uid "6664A3D1-0948-190A-CBB5-619AFC07BA0E";
	setAttr ".rf" -18;
	setAttr ".re" -type "float2" 2.2842 1.6928999 ;
	setAttr ".of" -type "float2" 5.8488131 3.9438806 ;
createNode ramp -n "StockEnamelFacedCallingCardVoids";
	rename -uid "26F1733F-5341-153F-9B2A-61B573C34BBD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.15000000596046448;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[2].ep" 0.64999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
createNode plusMinusAverage -n "StockEnamelFacedCallingCardIvory";
	rename -uid "C4442C07-D541-F40F-55FB-1AA08D8B3577";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardIvory0";
	rename -uid "B145F261-7F43-E432-6A65-9686634587CE";
	setAttr ".i2" 0.41;
createNode multDL -n "StockEnamelFacedCallingCardIvory1";
	rename -uid "CAB2A605-6B41-6F21-3142-54BEAC520074";
	setAttr ".i2" 0.59;
createNode plusMinusAverage -n "StockEnamelFacedCallingCardGlaze";
	rename -uid "183C6718-FE4F-60BC-4070-5D915D7227F2";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardGlaze0";
	rename -uid "C287569B-204C-1CC0-4EF0-64BEBE42EA20";
	setAttr ".i2" 0.58;
createNode multDL -n "StockEnamelFacedCallingCardGlaze1";
	rename -uid "0E371801-2A44-5883-EDE1-0290006F550D";
	setAttr ".i2" 0.42;
createNode plusMinusAverage -n "StockEnamelFacedCallingCardImpression";
	rename -uid "D65336B5-654C-262A-EAF1-81A566A3D9E9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardImpression0";
	rename -uid "07C6543D-044C-BAEC-68CB-1BBF7E577233";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEnamelFacedCallingCardImpression1";
	rename -uid "4C47AB86-AA49-F31B-996E-838090726188";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEnamelFacedCallingCardImpression2";
	rename -uid "03F314C8-7E48-64ED-0984-E0A31002A305";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEnamelFacedCallingCardImpression3";
	rename -uid "2B91FE8D-174A-2723-BA04-4785B921DD06";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEnamelFacedCallingCardContact";
	rename -uid "DB5FC2ED-7543-5C4B-A375-5FA8269D3075";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardContact0";
	rename -uid "81DC77BF-3A4B-9940-89AF-E2920600383E";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEnamelFacedCallingCardContact1";
	rename -uid "4A533AC9-484C-E1F4-6923-08BD073BE138";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEnamelFacedCallingCardContact2";
	rename -uid "8B688E0E-8042-E44E-EB7F-C5898C7167E1";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEnamelFacedCallingCardContact3";
	rename -uid "7ACCF978-614F-F785-6254-E8AAEBAA1E33";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEnamelFacedCallingCardSizing";
	rename -uid "6367E815-424A-2949-9162-4D826540E003";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEnamelFacedCallingCardSizing0";
	rename -uid "5BCE8E77-E540-3A97-A12A-148105BF4F12";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEnamelFacedCallingCardSizing1";
	rename -uid "3C35A33C-6F45-6FF2-3FBA-8E8E10F3748A";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEnamelFacedCallingCardSizing2";
	rename -uid "1936CE03-8449-49A9-BDC5-4288E96BB829";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEnamelFacedCallingCardSizing3";
	rename -uid "9EDC897D-B046-A9E6-9879-B9993A8A8269";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEnamelFacedCallingCardPigment";
	rename -uid "0C0EC900-F54E-9989-472F-2CB9366BA608";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.30498731 0.24228112 0.17788842 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.57112485 0.52099556 0.42326766 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.76052451 0.72305512 0.59720176 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.89626938 0.85499263 0.73791039 ;
createNode ramp -n "StockEnamelFacedCallingCardScatter";
	rename -uid "F03E82F9-0E40-28C0-E9C5-F4BB6DAEC10F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.33500001 0.33500001 0.33500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
createNode ramp -n "StockEnamelFacedCallingCardSection";
	rename -uid "3DD14E69-2744-17D9-943F-16830AAC64D3";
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
createNode bump2d -n "StockEnamelFacedCallingCardStrike";
	rename -uid "A30E8B89-DB41-52A9-9291-A396062D891B";
	setAttr ".bd" 0.010999999940395355;
createNode aiStandardSurface -n "StockEnamelFacedCallingCard";
	rename -uid "0367F6AF-D641-39E1-53FE-62AB67413943";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8.6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5.3 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.41999998688697815;
	setAttr ".coat_roughness" 0.18999999761581421;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"stout rag paper, white pigment and size\", \"family\": \"coated papers\", \"finish\": \"burnished\", \"key\": \"EnamelFacedCallingCard\", \"name\": \"Enamel faced calling card\", \"profile\": {\"chartCm\": [8.6, 5.3, 0.011], \"coat\": 0.42, \"coverage\": 1.0, \"detail\": \"card\", \"formation\": [18, 11, 1], \"palette\": [\"968775\", \"c7bfae\", \"e2ddcb\", \"f3eedf\"], \"repeat\": \"finite sample\", \"roughRange\": [0.19, 0.48], \"section\": \"board\", \"sheen\": 0.02, \"technique\": \"enamel\"}, \"source\": \"\", \"structure\": \"dense white face with a pressed rim and residual tooth\"}";
createNode shadingEngine -n "StockEnamelFacedCallingCardSG";
	rename -uid "7AD167D0-B245-4E03-A995-CFBD216A82A5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "0F5D3A8D-1945-B1A3-6A86-D5A2B534C95D";
createNode polyPlane -n "polyPlane5";
	rename -uid "88A7C2F4-DB49-37FA-9CF8-D2A63B54DD8F";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex20";
	rename -uid "A2F31031-234C-D8A7-ACE3-FCAB8735296C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.047699999999999992 0 ;
	setAttr ".rs" 1994836186;
createNode polyMoveVertex -n "polyMoveVertex21";
	rename -uid "330CD850-C64C-1CE9-AEB8-1A85CC6F30BA";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0159 0 ;
	setAttr ".pvt" -type "float3" 0 -0.047699999 2.6500001 ;
	setAttr ".rs" 132634855;
createNode polyMoveVertex -n "polyMoveVertex22";
	rename -uid "81930731-C04E-5354-FF3C-818A031887B1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0159 0 ;
	setAttr ".pvt" -type "float3" 0 -0.015900001 2.2083335 ;
	setAttr ".rs" 1688463085;
createNode multiplyDivide -n "StockEnamelFacedCallingCardReading";
	rename -uid "BB206E30-464C-1E82-BB18-F0A26B2B29CF";
	setAttr ".i1" -type "float3" 0.051408879 0.41652557 1 ;
createNode fractal -n "StockBarytaPhotographicBaseFormation";
	rename -uid "2C64C148-F24A-8F5A-8BCB-D5B87DCAACF8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBarytaPhotographicBaseFormationChart";
	rename -uid "13CE7185-924B-56C4-1CE1-938AD109A798";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 6.4873524 4.3744502 ;
createNode fractal -n "StockBarytaPhotographicBaseStriation";
	rename -uid "851C1288-0C46-8D14-87F7-97A20D42A493";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBarytaPhotographicBaseStriationChart";
	rename -uid "4CB68E89-0F4E-2888-473B-5D845D1E4358";
	setAttr ".re" -type "float2" 2.5704 8.9586 ;
	setAttr ".of" -type "float2" 6.9339933 4.6756225 ;
createNode fractal -n "StockBarytaPhotographicBaseFibreTips";
	rename -uid "33177E52-AA4D-CF12-2B53-029A0BD9CAC1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBarytaPhotographicBaseFibreTipsChart";
	rename -uid "241B8DF7-BA4B-7779-BB60-B6A267815290";
	setAttr ".re" -type "float2" 133.56 133.56 ;
	setAttr ".of" -type "float2" 7.3806343 4.9767942 ;
createNode fractal -n "StockBarytaPhotographicBaseCrushedDust";
	rename -uid "39BCEC35-2148-7F6C-A5E4-6F8D4D62B0B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBarytaPhotographicBaseCrushedDustChart";
	rename -uid "5BDB9508-6545-11D5-6505-A2B605F81559";
	setAttr ".rf" 32;
	setAttr ".re" -type "float2" 44.074799 54.759602 ;
	setAttr ".of" -type "float2" 7.8272753 5.2779665 ;
createNode ramp -n "StockBarytaPhotographicBaseMineralEdges";
	rename -uid "790C2E29-904C-A191-F14E-F98A9CDF6EC7";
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
createNode blendColors -n "StockBarytaPhotographicBaseFines";
	rename -uid "8FC88DAB-874C-C8B0-0F3E-10B5E4D512AE";
createNode fractal -n "StockBarytaPhotographicBaseWhiting";
	rename -uid "7B3BCD6C-2F4A-94DB-8BBE-21A32CA428A5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 6;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBarytaPhotographicBaseWhitingChart";
	rename -uid "F3DC1BEC-AA4B-6004-55CF-808CA284F04E";
	setAttr ".rf" 13;
	setAttr ".re" -type "float2" 23.52 26.459999 ;
	setAttr ".of" -type "float2" 8.2739162 5.5791383 ;
createNode fractal -n "StockBarytaPhotographicBaseCoatingBath";
	rename -uid "41775987-4944-E7B7-A22B-D88965E82765";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBarytaPhotographicBaseCoatingBathChart";
	rename -uid "68C576D1-DE41-8985-6F31-4AA78B4BFA25";
	setAttr ".rf" -3.0000000000000004;
	setAttr ".re" -type "float2" 0.35100001 0.81 ;
	setAttr ".of" -type "float2" 8.7205572 5.8803105 ;
createNode ramp -n "StockBarytaPhotographicBaseSuspension";
	rename -uid "6231A284-DA4F-0CE9-6AC2-1D97618723D3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.12999999523162842;
	setAttr ".cel[0].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[1].ep" 0.34999999403953552;
	setAttr ".cel[1].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode plusMinusAverage -n "StockBarytaPhotographicBaseDeposit";
	rename -uid "3F120B3A-0C40-159F-944C-0488BB799DC5";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBarytaPhotographicBaseDeposit0";
	rename -uid "350F6E02-D24F-8723-FE80-998A846AAF2F";
	setAttr ".i2" 0.76;
createNode multDL -n "StockBarytaPhotographicBaseDeposit1";
	rename -uid "AFB306CA-DE46-115E-95EF-2A83DAABA9EC";
	setAttr ".i2" 0.24;
createNode ramp -n "StockBarytaPhotographicBaseGelatin";
	rename -uid "978C8F7E-3647-6E62-8EB6-DD9BB81F2764";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[2].ep" 0.62000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[3].ep" 0.87000000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
createNode plusMinusAverage -n "StockBarytaPhotographicBaseSurface";
	rename -uid "19861845-0548-83A6-8F14-E29E6F4E328F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBarytaPhotographicBaseSurface0";
	rename -uid "1386F814-9D43-529F-B771-CEBC44177C5E";
	setAttr ".i2" 0.37;
createNode multDL -n "StockBarytaPhotographicBaseSurface1";
	rename -uid "EF473E64-F541-81F3-CB1D-A0A1580867C5";
	setAttr ".i2" 0.63;
createNode plusMinusAverage -n "StockBarytaPhotographicBaseImpression";
	rename -uid "CADC7FE9-6549-B9C3-E415-AA97C678465C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBarytaPhotographicBaseImpression0";
	rename -uid "E89B13B1-A14F-F9CD-DC67-5DB4CBF6C001";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBarytaPhotographicBaseImpression1";
	rename -uid "B6476FEB-9542-125C-121B-60AB1D4E4E27";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBarytaPhotographicBaseImpression2";
	rename -uid "D8828C2C-5D4C-3CE7-E558-6BB725CF59B5";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBarytaPhotographicBaseImpression3";
	rename -uid "31FC719A-CE41-8673-C5AB-818FA061E266";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBarytaPhotographicBaseContact";
	rename -uid "2014FE66-9148-A07C-76E0-518890FCA549";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBarytaPhotographicBaseContact0";
	rename -uid "F03CA0C7-004F-E9DD-86A7-B99A892F5867";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBarytaPhotographicBaseContact1";
	rename -uid "4BB7BBDA-554E-407D-5256-75ACEDE5FAF5";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBarytaPhotographicBaseContact2";
	rename -uid "FE3C6C3D-E846-E4FD-8201-81A7C43B373C";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBarytaPhotographicBaseContact3";
	rename -uid "0712537F-494E-F9ED-C51B-03943AC3F6F0";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBarytaPhotographicBaseSizing";
	rename -uid "02897CAE-A445-6C32-78B5-72A45E57CEC7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBarytaPhotographicBaseSizing0";
	rename -uid "7A988E73-FD40-A90F-56BC-0695253FB1B4";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBarytaPhotographicBaseSizing1";
	rename -uid "8A507B86-E04F-A945-029D-E29CD83CEA00";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBarytaPhotographicBaseSizing2";
	rename -uid "15435F21-7B43-50DC-886E-208A1CDD7018";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBarytaPhotographicBaseSizing3";
	rename -uid "88704A63-B44B-6115-ADB4-9EBC13098F50";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBarytaPhotographicBasePigment";
	rename -uid "1EF27F83-D141-8D53-9036-F8B18DFBBD71";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.46778381 0.39675522 0.30054379 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.69387174 0.60382736 0.45641103 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.77582222 0.73046076 0.61049557 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.8796224 0.84687322 0.73791039 ;
createNode ramp -n "StockBarytaPhotographicBaseScatter";
	rename -uid "0A5C18B2-F749-5530-D24C-B69214FE0A69";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34 0.34 0.34 ;
createNode ramp -n "StockBarytaPhotographicBaseSection";
	rename -uid "5C02E4B8-BE43-C07A-645C-45ABFCC16F02";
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
createNode bump2d -n "StockBarytaPhotographicBaseStrike";
	rename -uid "783B5362-7B41-9E40-8526-13AB64F008E7";
	setAttr ".bd" 0.0037000000011175871;
createNode aiStandardSurface -n "StockBarytaPhotographicBase";
	rename -uid "CB080E13-1D4A-3EDA-2A62-508519985424";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.2 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5.4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.0099999997764825821;
	setAttr ".sheen_roughness" 0.4154999852180481;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.10999999940395355;
	setAttr ".coat_roughness" 0.34000000357627869;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"paper, gelatin and barium sulphate\", \"family\": \"coated papers\", \"finish\": \"machine coated underlayer\", \"key\": \"BarytaPhotographicBase\", \"name\": \"Baryta photographic base\", \"profile\": {\"chartCm\": [4.2, 5.4, 0.0037], \"coat\": 0.11, \"coverage\": 1.0, \"detail\": \"flour\", \"formation\": [7, 21, 0], \"palette\": [\"b6a995\", \"d9ccb4\", \"e4decd\", \"f1eddf\"], \"repeat\": \"finite sample\", \"roughRange\": [0.34, 0.58], \"section\": \"sheet\", \"sheen\": 0.01, \"technique\": \"baryta\"}, \"source\": \"\", \"structure\": \"diffuse bright mineral bed over almost buried fibre\"}";
createNode shadingEngine -n "StockBarytaPhotographicBaseSG";
	rename -uid "99CFA6F5-EB42-DA7E-7C04-32A40B1F75D2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "65BF7E31-5248-F089-EADE-15B76151ADE6";
createNode polyPlane -n "polyPlane6";
	rename -uid "13780EDD-6D47-4602-C4E1-6D8FC8BD2063";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex23";
	rename -uid "A8789AF0-544B-4A0C-3D80-C8BE2F08E625";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.06480000000000001 0 ;
	setAttr ".rs" 619556888;
createNode polyMoveVertex -n "polyMoveVertex24";
	rename -uid "8E555B45-BF40-7280-50C0-EFB2DD2E6186";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.027000000000000003 0 ;
	setAttr ".pvt" -type "float3" 0 0.064800002 2.7 ;
	setAttr ".rs" 1398497149;
createNode polyMoveVertex -n "polyMoveVertex25";
	rename -uid "56F09490-0A48-4B24-117B-4E8EC759A32C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0108 0 ;
	setAttr ".pvt" -type "float3" 0 0.027000001 2.25 ;
	setAttr ".rs" 825915289;
createNode polyMoveVertex -n "polyMoveVertex26";
	rename -uid "A6B6F9BA-3B47-512B-7D06-F4A771CFCF7C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0216 0 ;
	setAttr ".pvt" -type "float3" 0 0.0108 1.8 ;
	setAttr ".rs" 389068282;
createNode polyMoveVertex -n "polyMoveVertex27";
	rename -uid "07477BBD-7C48-87DD-4278-36BB7396B618";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0756 0 ;
	setAttr ".pvt" -type "float3" 0 -0.021600001 -1.8 ;
	setAttr ".rs" 1590519755;
createNode polyMoveVertex -n "polyMoveVertex28";
	rename -uid "B238542C-CD4B-8AAC-1892-668791841613";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.18900000000000003 0 ;
	setAttr ".pvt" -type "float3" 0 -0.075599998 -2.2500002 ;
	setAttr ".rs" 552333764;
createNode multiplyDivide -n "StockBarytaPhotographicBaseReading";
	rename -uid "CC51D2F4-B44F-768C-04CF-81BF28F023D8";
	setAttr ".i1" -type "float3" 0.32022095 0.50998968 1 ;
createNode fractal -n "StockBrushCoatedArtPaperFormation";
	rename -uid "6A0A4741-0E49-B975-4419-79A8A89353B0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBrushCoatedArtPaperFormationChart";
	rename -uid "52BFAC0A-7C43-E043-6B78-369A1AF2F0B1";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 2.9536307 1.9916462 ;
createNode fractal -n "StockBrushCoatedArtPaperStriation";
	rename -uid "769DABB4-BA4F-06CF-BE17-9AB892E29BB2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrushCoatedArtPaperStriationChart";
	rename -uid "1E667FC9-9144-4330-B41B-ADB4F127B70C";
	setAttr ".rf" 4;
	setAttr ".re" -type "float2" 1.836 5.5458002 ;
	setAttr ".of" -type "float2" 3.4002717 2.2928183 ;
createNode fractal -n "StockBrushCoatedArtPaperFibreTips";
	rename -uid "8757FE7F-8F43-D6D3-6719-45980C32CBEC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrushCoatedArtPaperFibreTipsChart";
	rename -uid "C6AA949E-AB4C-3235-D563-65AB65787377";
	setAttr ".rf" 4;
	setAttr ".re" -type "float2" 108.36 133.56 ;
	setAttr ".of" -type "float2" 3.8469126 2.5939903 ;
createNode fractal -n "StockBrushCoatedArtPaperFeltSide";
	rename -uid "4FE52E29-4A40-010D-71AA-CBBFAC49E056";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBrushCoatedArtPaperFeltSideChart";
	rename -uid "8CD7CE97-6048-E741-4D48-0792249941CC";
	setAttr ".rf" 67;
	setAttr ".re" -type "float2" 73.684799 44.074799 ;
	setAttr ".of" -type "float2" 4.2935538 2.8951623 ;
createNode ramp -n "StockBrushCoatedArtPaperFibreEnds";
	rename -uid "243A4FB4-A340-2525-B0CA-8F90EA592548";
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
createNode plusMinusAverage -n "StockBrushCoatedArtPaperShortFibre";
	rename -uid "CCBCA99F-424A-2AA0-3BAE-41B8325D6F86";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockBrushCoatedArtPaperShortFibre0";
	rename -uid "4568C3DE-4C4C-4AF4-A5D2-3790A8D6F211";
	setAttr ".i2" 0.51;
createNode multDL -n "StockBrushCoatedArtPaperShortFibre1";
	rename -uid "1F73B600-B24D-3766-2959-1AA0CD41CD58";
	setAttr ".i2" 0.32;
createNode multDL -n "StockBrushCoatedArtPaperShortFibre2";
	rename -uid "47CB201A-A947-9813-43D4-AC9871C1993E";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockBrushCoatedArtPaperOverlapSpacing";
	rename -uid "26E5264C-DF4B-4BDA-3B6E-6E90BFE411F9";
	setAttr ".rf" 4;
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".n" -type "float2" 0.017999999 0.01314 ;
createNode ramp -n "StockBrushCoatedArtPaperOverlap";
	rename -uid "DAA9E9AB-4A4E-1966-A4B1-1A960B70ACD1";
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
createNode fractal -n "StockBrushCoatedArtPaperDressing";
	rename -uid "BB2D91BE-8F49-BA50-E8E0-1A94D055AD62";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrushCoatedArtPaperDressingChart";
	rename -uid "EBA5C351-214E-E77E-C91A-63B7319BEC8E";
	setAttr ".rf" 3.0000000000000004;
	setAttr ".re" -type "float2" 37.799999 1.1339999 ;
	setAttr ".of" -type "float2" 4.7401948 3.1963341 ;
createNode ramp -n "StockBrushCoatedArtPaperCrests";
	rename -uid "CB9DBF05-4C48-6672-CFF4-AFAE7F65E3E1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[1].ep" 0.31000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[4].ep" 0.95999997854232788;
	setAttr ".cel[4].ec" -type "float3" 0.52999997 0.52999997 0.52999997 ;
createNode blendColors -n "StockBrushCoatedArtPaperClay";
	rename -uid "4EFE4328-8547-F18A-4F9D-30BEE8484556";
createNode plusMinusAverage -n "StockBrushCoatedArtPaperBrushDraw";
	rename -uid "9A4861CF-824F-0E4C-523E-2EBE0745CB55";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBrushCoatedArtPaperBrushDraw0";
	rename -uid "85904AAC-9143-CA01-2930-418E2DD2ED3D";
	setAttr ".i2" 0.68;
createNode multDL -n "StockBrushCoatedArtPaperBrushDraw1";
	rename -uid "5A11CE24-8A46-2AEC-A7F4-31BFACF36190";
	setAttr ".i2" 0.32;
createNode plusMinusAverage -n "StockBrushCoatedArtPaperImpression";
	rename -uid "A5A09136-2D48-28D0-12C7-598A497BDDEF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrushCoatedArtPaperImpression0";
	rename -uid "9CEDF271-D44F-32FA-6725-87B0FCA5F94C";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBrushCoatedArtPaperImpression1";
	rename -uid "B361F298-384A-1147-2C02-D1AED036CC7E";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBrushCoatedArtPaperImpression2";
	rename -uid "AB05109B-DD4F-BCF9-78A3-0B8A490C4AD0";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBrushCoatedArtPaperImpression3";
	rename -uid "00B4B6B8-8E46-C272-D834-77B2C2EDD824";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBrushCoatedArtPaperContact";
	rename -uid "7970C35E-1243-59B1-E52F-58ABACD8D29B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrushCoatedArtPaperContact0";
	rename -uid "D55D0F32-364B-346C-E748-71800D9BA188";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBrushCoatedArtPaperContact1";
	rename -uid "8068F473-834D-8391-4C4E-3BB6FA7D0B50";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBrushCoatedArtPaperContact2";
	rename -uid "4A3F2F0B-EA4C-585E-CFCD-77852C5BCAC3";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBrushCoatedArtPaperContact3";
	rename -uid "BAB89BB5-A344-F567-E287-4DB4C1181B70";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBrushCoatedArtPaperSizing";
	rename -uid "2D895249-144C-7183-2ECF-BFA79BD963E8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrushCoatedArtPaperSizing0";
	rename -uid "478E1CF7-024A-264F-BA92-7DBF2EBC3A9F";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBrushCoatedArtPaperSizing1";
	rename -uid "F642F1FD-6C42-47E2-1CCD-6E892B8C0FE2";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBrushCoatedArtPaperSizing2";
	rename -uid "3EE49E60-9042-C54C-B933-41A010B00364";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBrushCoatedArtPaperSizing3";
	rename -uid "3F1D26F6-CC47-46EC-E7A5-02A66DA43D49";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBrushCoatedArtPaperPigment";
	rename -uid "1AC61957-284B-E21D-A804-F3976D211038";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.23455058 0.19120169 0.13563333 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.49693298 0.41788507 0.29177064 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.63075715 0.48514995 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.85499263 0.78353781 0.61720657 ;
createNode ramp -n "StockBrushCoatedArtPaperScatter";
	rename -uid "A0E9F310-914D-D369-5958-5DB52EC1474F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
createNode ramp -n "StockBrushCoatedArtPaperSection";
	rename -uid "731A6B5B-D446-825E-96A8-31946A6FD97E";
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
createNode bump2d -n "StockBrushCoatedArtPaperStrike";
	rename -uid "2BEB6F50-6743-5B42-FC36-73B9653B3F27";
	setAttr ".bd" 0.0080000003799796104;
createNode aiStandardSurface -n "StockBrushCoatedArtPaper";
	rename -uid "23A69603-3749-7B1E-418C-1F97896D3B07";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.15999999642372131;
	setAttr ".coat_roughness" 0.31000000238418579;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"wood pulp sheet, china clay and glue size\", \"family\": \"coated papers\", \"finish\": \"dried and glazed\", \"key\": \"BrushCoatedArtPaper\", \"name\": \"Brush coated art paper\", \"profile\": {\"chartCm\": [7.6, 10.0, 0.008], \"coat\": 0.16, \"coverage\": 1.0, \"detail\": \"pulp\", \"formation\": [5, 13, 4], \"palette\": [\"857967\", \"bbad93\", \"d9d0b9\", \"eee5ce\"], \"repeat\": \"finite sample\", \"roughRange\": [0.31, 0.69], \"section\": \"sheet\", \"sheen\": 0.04, \"technique\": \"brush\"}, \"source\": \"\", \"structure\": \"wide overlapping brush strokes in a chalky face\"}";
createNode shadingEngine -n "StockBrushCoatedArtPaperSG";
	rename -uid "1A94CFC5-1747-F8B8-98CF-DCAF18F17689";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "763E7B6E-DB4A-1AED-2429-4C9F38541C3F";
createNode polyPlane -n "polyPlane7";
	rename -uid "2ADDEF6B-D044-B686-5DE4-099D8C4EB620";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex29";
	rename -uid "AB1A8E4B-6E4F-0396-1150-7EB3D2CCB76B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.12 0 ;
	setAttr ".rs" 1145709487;
createNode polyMoveVertex -n "polyMoveVertex30";
	rename -uid "F4154650-AB4D-009E-8668-CC8A7621278A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.05 0 ;
	setAttr ".pvt" -type "float3" 0 0.12 5 ;
	setAttr ".rs" 52203055;
createNode polyMoveVertex -n "polyMoveVertex31";
	rename -uid "594B8A2E-9C4A-00E9-BB6B-68A151AEAAEF";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.02 0 ;
	setAttr ".pvt" -type "float3" 0 0.050000001 4.1666665 ;
	setAttr ".rs" 605991616;
createNode polyMoveVertex -n "polyMoveVertex32";
	rename -uid "0B87D47D-2D41-FCC0-A811-A1B3E1850379";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.04 0 ;
	setAttr ".pvt" -type "float3" 0 0.02 3.3333335 ;
	setAttr ".rs" 1038757551;
createNode polyMoveVertex -n "polyMoveVertex33";
	rename -uid "1865A995-7D4B-84EB-8218-2D94B5DFC364";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.14 0 ;
	setAttr ".pvt" -type "float3" 0 -0.039999999 -3.333333 ;
	setAttr ".rs" 2007597927;
createNode polyMoveVertex -n "polyMoveVertex34";
	rename -uid "120C4B2F-7142-30D1-FC23-0C96879C6182";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.35000000000000003 0 ;
	setAttr ".pvt" -type "float3" 0 -0.14 -4.166666 ;
	setAttr ".rs" 2078018183;
createNode multiplyDivide -n "StockBrushCoatedArtPaperReading";
	rename -uid "7FECE766-424E-9C00-EF72-85A7F216BB9D";
	setAttr ".i1" -type "float3" 0.18830189 0.57788444 1 ;
createNode fractal -n "StockPreparedTracingLinenFormation";
	rename -uid "C0AD49AA-784C-329F-FA57-4BB8FA0C5863";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockPreparedTracingLinenFormationChart";
	rename -uid "9B67881D-9D44-E602-FB0D-F5B47EC123FC";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 1.0891359 0.73440909 ;
createNode fractal -n "StockPreparedTracingLinenStriation";
	rename -uid "19B2FD0B-5B42-229F-9737-4785678E2E6A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPreparedTracingLinenStriationChart";
	rename -uid "DFE65312-CF4C-1A11-9F10-CC95904B109A";
	setAttr ".re" -type "float2" 41.1264 55.742401 ;
	setAttr ".of" -type "float2" 1.5357769 1.0355811 ;
createNode fractal -n "StockPreparedTracingLinenFibreTips";
	rename -uid "6199FB54-A34E-25B1-2BCB-1C8BBF962F42";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPreparedTracingLinenFibreTipsChart";
	rename -uid "5BEAB59B-0945-C012-FC46-F6B8A672E778";
	setAttr ".re" -type "float2" 27.299999 41.16 ;
	setAttr ".of" -type "float2" 1.9824178 1.3367531 ;
createNode place2dTexture -n "StockPreparedTracingLinenLoomEndSpacing";
	rename -uid "8801AD99-5849-875F-AE63-37AC66B4CC71";
	setAttr ".re" -type "float2" 65 1 ;
	setAttr ".n" -type "float2" 0.0012000001 0.00087599998 ;
createNode ramp -n "StockPreparedTracingLinenLoomEnd";
	rename -uid "2369BEC9-6847-E7EA-E115-F7B0EF2E159A";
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
createNode place2dTexture -n "StockPreparedTracingLinenLoomPickSpacing";
	rename -uid "6D5DB077-264E-5C67-CFEB-A28A3A2CEFFF";
	setAttr ".re" -type "float2" 1 98 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockPreparedTracingLinenLoomPick";
	rename -uid "46865967-D74E-B91C-A714-589D4F1B59A1";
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
createNode place2dTexture -n "StockPreparedTracingLinenTwillLift0Spacing";
	rename -uid "FDE86199-4E4A-27FA-6409-9584D904E9D0";
	setAttr ".re" -type "float2" 16 1 ;
createNode ramp -n "StockPreparedTracingLinenTwillLift0";
	rename -uid "AC04C70C-E54B-5CEC-CE07-5DB4EC5C429D";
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
createNode place2dTexture -n "StockPreparedTracingLinenTwillLift1Spacing";
	rename -uid "9FE31630-6848-4ECA-8D0B-7EA9B06D7AAF";
	setAttr ".re" -type "float2" 16 1 ;
createNode ramp -n "StockPreparedTracingLinenTwillLift1";
	rename -uid "A34B3FEB-2E45-DFC7-C4F3-25B2E30C7180";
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
createNode place2dTexture -n "StockPreparedTracingLinenTwillLift2Spacing";
	rename -uid "F37651D2-D640-5097-D184-BBA0035F4F63";
	setAttr ".re" -type "float2" 16 1 ;
createNode ramp -n "StockPreparedTracingLinenTwillLift2";
	rename -uid "36471D98-B741-4ABC-67B2-499AED88F34D";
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
createNode place2dTexture -n "StockPreparedTracingLinenTwillLift3Spacing";
	rename -uid "301F1792-B24A-188F-DC7D-52BE7CEA9942";
	setAttr ".re" -type "float2" 16 1 ;
createNode ramp -n "StockPreparedTracingLinenTwillLift3";
	rename -uid "027DC82D-7340-6841-1708-8AA2A2002667";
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
createNode place2dTexture -n "StockPreparedTracingLinenTwillShuttleSpacing";
	rename -uid "23975C42-7E48-C20A-1A1B-95BC7BF0863D";
	setAttr ".re" -type "float2" 1 24 ;
createNode ramp -n "StockPreparedTracingLinenTwillShuttle";
	rename -uid "3A71677E-EF42-4395-00F3-00A58D133F8C";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockPreparedTracingLinenFloat";
	rename -uid "5FE181BE-4448-FAE6-0B53-3089F514F2B9";
createNode plusMinusAverage -n "StockPreparedTracingLinenThread";
	rename -uid "3993FC62-9341-1C6D-4AE6-4A8C89F50A8B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPreparedTracingLinenThread0";
	rename -uid "B4A50F72-1947-33A8-0DBE-018EC927726D";
	setAttr ".i2" 0.65;
createNode multDL -n "StockPreparedTracingLinenThread1";
	rename -uid "43CCD762-A440-6655-95DA-0B994257265D";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockPreparedTracingLinenLinenLiftLift0Spacing";
	rename -uid "D2EB1E1E-7140-A789-628D-BEA24D1C3741";
	setAttr ".re" -type "float2" 36 1 ;
createNode ramp -n "StockPreparedTracingLinenLinenLiftLift0";
	rename -uid "8EFF08EF-3E47-EC5C-D673-BD867F78203C";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockPreparedTracingLinenLinenLiftLift1Spacing";
	rename -uid "79038667-AC4F-16AF-655E-E99F0789F2EA";
	setAttr ".re" -type "float2" 36 1 ;
createNode ramp -n "StockPreparedTracingLinenLinenLiftLift1";
	rename -uid "BB6E7E57-EA4E-A402-6130-E98D4BCFF73E";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockPreparedTracingLinenLinenLiftShuttleSpacing";
	rename -uid "24AEBDF7-BD44-3F70-394F-7896DB47163A";
	setAttr ".re" -type "float2" 1 42 ;
createNode ramp -n "StockPreparedTracingLinenLinenLiftShuttle";
	rename -uid "1848EB37-B849-B8D7-3E45-6A9675A101C7";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode place2dTexture -n "StockPreparedTracingLinenLinenEndSpacing";
	rename -uid "EC363C18-5840-1619-E659-3FB438C9C30E";
	setAttr ".re" -type "float2" 72 1 ;
createNode ramp -n "StockPreparedTracingLinenLinenEnd";
	rename -uid "7AB8FF0F-D443-B14B-4DF7-2588DEC70B99";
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
createNode place2dTexture -n "StockPreparedTracingLinenLinenPickSpacing";
	rename -uid "4CAC5EEC-4140-F9B1-17A9-3F9C15A9D7C6";
	setAttr ".re" -type "float2" 1 84 ;
createNode ramp -n "StockPreparedTracingLinenLinenPick";
	rename -uid "AF5428CF-3A46-FE4B-81C4-098213B7D0A9";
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
createNode blendColors -n "StockPreparedTracingLinenLinenInterlace";
	rename -uid "375F3481-0D41-29EC-FCEC-2F94E39C7FCE";
createNode ramp -n "StockPreparedTracingLinenFilling";
	rename -uid "7DABAA32-554F-6721-15C3-719C61337F40";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode fractal -n "StockPreparedTracingLinenStarch";
	rename -uid "CCDD9BC8-4A4A-069D-33D0-ACB96C005401";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockPreparedTracingLinenStarchChart";
	rename -uid "F7B82E06-824C-65BF-28D3-7F940C09795B";
	setAttr ".rf" -6.0000000000000009;
	setAttr ".re" -type "float2" 0.972 3.6287999 ;
	setAttr ".of" -type "float2" 2.4290588 1.6379251 ;
createNode plusMinusAverage -n "StockPreparedTracingLinenCalender";
	rename -uid "2AB7041F-6F4C-CEA8-DBF6-FA9A8FB3C5A3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPreparedTracingLinenCalender0";
	rename -uid "4DFC97B9-6C49-8EBF-2A7E-CD872C908AA1";
	setAttr ".i2" 0.73;
createNode multDL -n "StockPreparedTracingLinenCalender1";
	rename -uid "95EFBB04-DD40-28F8-CCB6-3190C07E3644";
	setAttr ".i2" 0.27;
createNode blendColors -n "StockPreparedTracingLinenDressed";
	rename -uid "18E8F41B-5B46-B94D-67A2-D985F9F535EC";
createNode plusMinusAverage -n "StockPreparedTracingLinenImpression";
	rename -uid "2956D423-224A-E91B-C5DF-8D82256BEDF8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPreparedTracingLinenImpression0";
	rename -uid "4677C2CE-FB4F-CE3B-9459-2E95B5FB8EAF";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPreparedTracingLinenImpression1";
	rename -uid "5F961E50-A940-87E1-0052-FBA7E8288593";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPreparedTracingLinenImpression2";
	rename -uid "A8EEAC7D-1243-4380-BF97-24BC16720247";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPreparedTracingLinenImpression3";
	rename -uid "D15158C8-4C4D-31CC-3D04-8483C4C2849E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPreparedTracingLinenContact";
	rename -uid "ED9F6402-5A4E-4A4C-8A9C-72A5A1E412BF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPreparedTracingLinenContact0";
	rename -uid "D54ECC23-5643-A263-F8AB-A181DF31F07F";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPreparedTracingLinenContact1";
	rename -uid "BAFF9508-E546-130C-9427-B08215EF40E0";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPreparedTracingLinenContact2";
	rename -uid "49875494-754B-CD6B-95D8-9091FB18671E";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPreparedTracingLinenContact3";
	rename -uid "7EC1603B-5143-5F48-1D1C-508C636A528A";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPreparedTracingLinenSizing";
	rename -uid "45A8B4A6-E048-DCB3-5DC0-0EA70851C9A6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPreparedTracingLinenSizing0";
	rename -uid "90E3B8A7-F545-C8C6-F35B-2F99DFD52EE6";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPreparedTracingLinenSizing1";
	rename -uid "6A09292D-B741-A3EA-F50E-A98F03F10A98";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPreparedTracingLinenSizing2";
	rename -uid "C5D4C8F6-6A46-2FDC-9395-6FA56431F598";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPreparedTracingLinenSizing3";
	rename -uid "40EBAB26-C64D-AA51-9941-70AE54DC9088";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPreparedTracingLinenPigment";
	rename -uid "B1CAB3E6-304D-6CEC-C5B5-0085429F5FC3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.16202937 0.15592647 0.11697067 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.29613826 0.29177064 0.22322796 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.46778381 0.46207699 0.39157248 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.67244315 0.65837485 0.60382736 ;
createNode ramp -n "StockPreparedTracingLinenScatter";
	rename -uid "8F853A5B-7840-50AE-7FFD-84BA040D9350";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
createNode ramp -n "StockPreparedTracingLinenSection";
	rename -uid "C103A42E-5E4F-B42A-56D5-EC97586D6235";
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
createNode plusMinusAverage -n "StockPreparedTracingLinenClarity";
	rename -uid "390918AB-EB4E-15DF-D41B-CD9F66554AD3";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPreparedTracingLinenClarity0";
	rename -uid "ABFF03CA-4C45-ED14-C179-9EA3E7F640B1";
	setAttr ".i2" 0.54;
createNode multDL -n "StockPreparedTracingLinenClarity1";
	rename -uid "78E0ABD6-2D45-6455-8965-379B197918BD";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPreparedTracingLinenClarity2";
	rename -uid "CA459BD5-E749-C2A6-B342-6DB6EC1322CD";
	setAttr ".i2" 0.14;
createNode ramp -n "StockPreparedTracingLinenOpacity";
	rename -uid "6D86E30F-674E-FCEC-4C29-E6BCF0C09914";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.38280001 0.38280001 0.38280001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.87999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.8646 0.8646 0.8646 ;
createNode bump2d -n "StockPreparedTracingLinenStrike";
	rename -uid "D7BC74B4-174F-F2E9-BD32-49A51CBD9C8F";
	setAttr ".bd" 0.012000000104308128;
createNode aiStandardSurface -n "StockPreparedTracingLinen";
	rename -uid "3735785B-0B40-AA5D-BF16-7CB81D4AFDD8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.8 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.31000000238418579;
	setAttr ".coat_roughness" 0.23999999463558197;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"fine linen cloth, starch dressing\", \"family\": \"drawing office\", \"finish\": \"translucent starched face\", \"key\": \"PreparedTracingLinen\", \"name\": \"Prepared tracing linen\", \"profile\": {\"chartCm\": [2.4, 2.8, 0.012], \"coat\": 0.31, \"coverage\": 0.66, \"detail\": \"woven\", \"formation\": [72, 84, 0], \"palette\": [\"706e60\", \"949382\", \"b6b5a8\", \"d6d4cc\"], \"repeat\": \"finite sample\", \"roughRange\": [0.24, 0.54], \"section\": \"sheet\", \"sheen\": 0.04, \"technique\": \"trace\"}, \"source\": \"\", \"structure\": \"flat interlacing with filled interstices and a smooth writing face\"}";
createNode shadingEngine -n "StockPreparedTracingLinenSG";
	rename -uid "2D139A4F-FB4F-C1A1-01C5-ABA6A21C4EEA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "3D617658-094C-AA83-0833-EB8420F40639";
createNode polyPlane -n "polyPlane8";
	rename -uid "0EFFA8BE-034D-B551-95D3-7390D1D66B53";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex35";
	rename -uid "1ECF1FAE-6947-E735-AA46-D49BB651EC64";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0336 0 ;
	setAttr ".rs" 1260753305;
createNode polyMoveVertex -n "polyMoveVertex36";
	rename -uid "DE6C9323-C846-0699-4F88-7C983371A4AD";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.013999999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 0.033599999 1.4 ;
	setAttr ".rs" 1901535152;
createNode polyMoveVertex -n "polyMoveVertex37";
	rename -uid "22CE29AD-114F-BE47-4F29-1B963725556F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0056 0 ;
	setAttr ".pvt" -type "float3" 0 0.014 1.1666666 ;
	setAttr ".rs" 742377283;
createNode polyMoveVertex -n "polyMoveVertex38";
	rename -uid "687FDE9B-CC4E-8C1C-3BAD-10BC6AB3D004";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0112 0 ;
	setAttr ".pvt" -type "float3" 0 0.0055999998 0.93333328 ;
	setAttr ".rs" 1866732661;
createNode polyMoveVertex -n "polyMoveVertex39";
	rename -uid "3D0C3C1F-0A4B-4277-D327-01AF496F1C4D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0392 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0112 -0.93333328 ;
	setAttr ".rs" 14048204;
createNode polyMoveVertex -n "polyMoveVertex40";
	rename -uid "FE329B59-FA42-FF5E-BBC9-ECA9FE9E65D9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.098 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0392 -1.1666666 ;
	setAttr ".rs" 412016267;
createNode multiplyDivide -n "StockPreparedTracingLinenReading";
	rename -uid "29BDEFF9-D247-630B-0991-8B8AD01FEC60";
createNode fractal -n "StockGlasspaperFormation";
	rename -uid "54849C37-324B-70FB-1B29-05BB6246B6FA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockGlasspaperFormationChart";
	rename -uid "E63E64CA-274D-714D-ACBC-39AD434D1AEB";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 4.9567027 3.3423266 ;
createNode fractal -n "StockGlasspaperStriation";
	rename -uid "16E57B21-2F42-42CF-4A93-C1821D5CF3C5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGlasspaperStriationChart";
	rename -uid "3873CE2A-D74C-FB7B-3AC7-24AA1EFB38E8";
	setAttr ".rf" 14;
	setAttr ".re" -type "float2" 26.846399 33.843601 ;
	setAttr ".of" -type "float2" 5.4033437 3.6434987 ;
createNode fractal -n "StockGlasspaperFibreTips";
	rename -uid "8B7F867E-634D-0C02-9713-EBB817CA3E1D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGlasspaperFibreTipsChart";
	rename -uid "BE986325-E14A-56A9-43DE-44B4B1C61E5C";
	setAttr ".rf" 14;
	setAttr ".re" -type "float2" 26.040001 64.260002 ;
	setAttr ".of" -type "float2" 5.8499846 3.9446707 ;
createNode fractal -n "StockGlasspaperFeltSide";
	rename -uid "B68082C8-8D47-E174-09FF-42BA897D8D3B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockGlasspaperFeltSideChart";
	rename -uid "00A83E9B-FB4D-476F-89A4-99BFE7C6430D";
	setAttr ".rf" 77;
	setAttr ".re" -type "float2" 11.3832 13.6323 ;
	setAttr ".of" -type "float2" 6.2966261 4.2458425 ;
createNode ramp -n "StockGlasspaperFibreEnds";
	rename -uid "40551B9D-6E46-DDD1-FCFD-DBB85A556FB2";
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
createNode plusMinusAverage -n "StockGlasspaperShortFibre";
	rename -uid "68566427-7D4F-9505-78C4-068D2E037C6E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockGlasspaperShortFibre0";
	rename -uid "621DC8F2-BE41-0453-61A7-1AB2B8A2A6A9";
	setAttr ".i2" 0.51;
createNode multDL -n "StockGlasspaperShortFibre1";
	rename -uid "98F45BAB-6E4A-D3D7-4340-F9966F2F313A";
	setAttr ".i2" 0.32;
createNode multDL -n "StockGlasspaperShortFibre2";
	rename -uid "BE5AB0ED-A346-EF6C-0F45-5B9E7A14E03A";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockGlasspaperFacetSpacing";
	rename -uid "DC3278AA-9443-3878-6EC8-3ABEA801C0ED";
	setAttr ".rf" 18;
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 47 51 ;
	setAttr ".of" -type "float2" 0.07 0.23999999 ;
	setAttr ".n" -type "float2" 0.015744681 0.011493617 ;
createNode ramp -n "StockGlasspaperFacet";
	rename -uid "09B0B87D-A44F-A2B9-EEEA-55B3AD09009B";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[3].ep" 0.93999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StockGlasspaperCleavageSpacing";
	rename -uid "087A3F1B-244E-5231-C15C-988E503297BB";
	setAttr ".rf" -24.000000000000004;
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 67.209999 85.169998 ;
	setAttr ".of" -type "float2" 0.28 0.60000002 ;
	setAttr ".n" -type "float2" 0.012127659 0.0088531915 ;
createNode ramp -n "StockGlasspaperCleavage";
	rename -uid "7F864603-2849-5294-5C5E-F8818D5A3745";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.57999998331069946;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.74000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode condition -n "StockGlasspaperFracture";
	rename -uid "8F3CCFF4-D14A-3998-B5AC-17A8BC9DD4A7";
	setAttr ".op" 4;
createNode blendColors -n "StockGlasspaperGrit";
	rename -uid "A319E2F1-5A4E-A3EF-9DE1-DF873D56684A";
createNode ramp -n "StockGlasspaperSplinters";
	rename -uid "D950D20C-314E-0BBB-AE31-469B1B7FEAB2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.4699999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode fractal -n "StockGlasspaperSize";
	rename -uid "BC5A7E42-B843-F3D3-8C74-52AAE751CC15";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockGlasspaperSizeChart";
	rename -uid "2FDFCEBD-F047-8839-B288-74A0D0194E5B";
	setAttr ".rf" 17;
	setAttr ".re" -type "float2" 0.54000002 1.62 ;
	setAttr ".of" -type "float2" 6.7432671 4.5470147 ;
createNode blendColors -n "StockGlasspaperEmbedded";
	rename -uid "C4AACC94-4B4A-839E-CACD-DBB8ADC6D5BC";
createNode plusMinusAverage -n "StockGlasspaperGlass";
	rename -uid "25C25245-004D-AABC-37D0-EC9CAEA46F50";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGlasspaperGlass0";
	rename -uid "28CCFD21-8643-46BC-AE30-6AB076D0408A";
	setAttr ".i2" 0.69;
createNode multDL -n "StockGlasspaperGlass1";
	rename -uid "4DF9C546-7345-E6D6-4A6F-918604B4929F";
	setAttr ".i2" 0.31;
createNode plusMinusAverage -n "StockGlasspaperImpression";
	rename -uid "CA1211F4-F64F-E352-D07D-0585DB3B6F2E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGlasspaperImpression0";
	rename -uid "8412CB7E-944E-2606-99D3-E7A74CE23534";
	setAttr ".i2" 0.7;
createNode multDL -n "StockGlasspaperImpression1";
	rename -uid "F5B3C038-0040-140D-0A1A-55B5524BE538";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGlasspaperImpression2";
	rename -uid "0DCE662B-B046-6276-F298-53BD1EC4B7BD";
	setAttr ".i2" 0.1;
createNode multDL -n "StockGlasspaperImpression3";
	rename -uid "68ADD321-024E-4C33-9931-4DAB11F16100";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockGlasspaperContact";
	rename -uid "A2EAB235-6644-550F-4FAC-08A4FC154133";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGlasspaperContact0";
	rename -uid "349A0265-EF42-979F-3E15-0CAF664053EB";
	setAttr ".i2" 0.66;
createNode multDL -n "StockGlasspaperContact1";
	rename -uid "33977D4C-DC47-00EB-59CA-3B98440C34CC";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGlasspaperContact2";
	rename -uid "52879F8D-844C-BD50-D6A6-BFBC8EB6F13D";
	setAttr ".i2" 0.17;
createNode multDL -n "StockGlasspaperContact3";
	rename -uid "4E2D108D-F64E-2AF5-B32B-F0A40E828D9B";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockGlasspaperSizing";
	rename -uid "E03FEAA0-3640-6956-078B-658E2873E035";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGlasspaperSizing0";
	rename -uid "1488BFCC-FA4F-0D93-F597-B782D2658A89";
	setAttr ".i2" 0.56;
createNode multDL -n "StockGlasspaperSizing1";
	rename -uid "F88D1E47-3143-EFD3-E6ED-AC804EA692AA";
	setAttr ".i2" 0.23;
createNode multDL -n "StockGlasspaperSizing2";
	rename -uid "9BCDBE78-2041-FDDF-3F45-48A24E191032";
	setAttr ".i2" 0.13;
createNode multDL -n "StockGlasspaperSizing3";
	rename -uid "162D21CD-0440-71EE-2C02-299521422755";
	setAttr ".i2" 0.08;
createNode ramp -n "StockGlasspaperPigment";
	rename -uid "DB214DA1-D947-3924-6B3A-049BDD8B2AC9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.076185383 0.051269457 0.022173885 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.27467731 0.17144111 0.061246052 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.56471151 0.34191442 0.14702727 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.65837485 0.41254261 ;
createNode ramp -n "StockGlasspaperScatter";
	rename -uid "146A4EB0-414C-B84E-BE5E-1A82A4598D9B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
createNode ramp -n "StockGlasspaperSection";
	rename -uid "E3C72F9D-6842-54E4-D563-8CAC1B61F0EB";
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
createNode bump2d -n "StockGlasspaperStrike";
	rename -uid "28178164-4041-E382-475E-7F9C9CAFEEA7";
	setAttr ".bd" 0.052000001072883606;
createNode aiStandardSurface -n "StockGlasspaper";
	rename -uid "E1418C85-B24F-A3F5-4018-838A6222D680";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.7 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.0099999997764825821;
	setAttr ".sheen_roughness" 0.4154999852180481;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.38999998569488525;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"ground glass, glue and paper\", \"family\": \"abrasives\", \"finish\": \"coarse glassed face\", \"key\": \"Glasspaper\", \"name\": \"Glasspaper\", \"profile\": {\"chartCm\": [2.7, 3.0, 0.052], \"coat\": 0.08, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [47, 51, 14], \"palette\": [\"4e4029\", \"8f7346\", \"c69e6b\", \"e5d4ac\"], \"repeat\": \"finite sample\", \"roughRange\": [0.39, 0.94], \"section\": \"sheet\", \"sheen\": 0.01, \"technique\": \"glassgrit\"}, \"source\": \"\", \"structure\": \"broad angular splinters embedded in size above a torn fibrous bed\"}";
createNode shadingEngine -n "StockGlasspaperSG";
	rename -uid "D031CFFE-0342-2593-7561-E8930542CAB6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "7CAE1F66-084E-EA15-0085-2389D4200C68";
createNode polyPlane -n "polyPlane9";
	rename -uid "593243BC-D14F-EA7E-FE08-628BF6D006D2";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex41";
	rename -uid "37285E77-1149-DCB7-3CFA-9DABA3860D2A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.036000000000000004 0 ;
	setAttr ".rs" 669911700;
createNode polyMoveVertex -n "polyMoveVertex42";
	rename -uid "ECF5BFC1-194C-325A-5C3C-4092FB77E525";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.015 0 ;
	setAttr ".pvt" -type "float3" 0 0.035999998 1.5 ;
	setAttr ".rs" 484870504;
createNode polyMoveVertex -n "polyMoveVertex43";
	rename -uid "3A40C9E8-3C4A-899A-9792-24880131B800";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.006 0 ;
	setAttr ".pvt" -type "float3" 0 0.015 1.25 ;
	setAttr ".rs" 1095405947;
createNode polyMoveVertex -n "polyMoveVertex44";
	rename -uid "3A646156-9C40-2B2F-E353-A8A77CE9F498";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.012 0 ;
	setAttr ".pvt" -type "float3" 0 0.0060000001 1 ;
	setAttr ".rs" 1756559568;
createNode polyMoveVertex -n "polyMoveVertex45";
	rename -uid "9AA1D933-8C44-14DD-40A0-87BA05AA8E80";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.042 0 ;
	setAttr ".pvt" -type "float3" 0 -0.012 -1 ;
	setAttr ".rs" 473305314;
createNode polyMoveVertex -n "polyMoveVertex46";
	rename -uid "31AA9738-7C4F-E48C-6602-4793DC2C07C5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.10500000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 -0.041999999 -1.25 ;
	setAttr ".rs" 1167649659;
createNode multiplyDivide -n "StockGlasspaperReading";
	rename -uid "A1F4977D-CB49-A299-B8C1-A3BEEDD70421";
	setAttr ".i1" -type "float3" 0.62216735 0.60277498 1 ;
createNode fractal -n "StockEmeryClothFormation";
	rename -uid "222C6A03-1B47-6530-A3E5-6A9B9763BB3E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockEmeryClothFormationChart";
	rename -uid "B7FFB5EB-EA49-6512-18F5-D5AD5B00A647";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 1.1647235 0.78537816 ;
createNode fractal -n "StockEmeryClothStriation";
	rename -uid "AF01FDCF-4446-968A-8561-428A901F2F77";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmeryClothStriationChart";
	rename -uid "3201FC3E-EF49-5B39-3230-A9B84E60DF5F";
	setAttr ".re" -type "float2" 15.4224 16.2108 ;
	setAttr ".of" -type "float2" 1.6113645 1.0865502 ;
createNode fractal -n "StockEmeryClothFibreTips";
	rename -uid "669F106D-564F-DF1D-F117-E2831698581D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmeryClothFibreTipsChart";
	rename -uid "77F1C0C0-7E41-683A-96FF-62BEDB4EDB05";
	setAttr ".re" -type "float2" 31.92 42.84 ;
	setAttr ".of" -type "float2" 2.0580056 1.3877221 ;
createNode place2dTexture -n "StockEmeryClothLoomEndSpacing";
	rename -uid "6DC03440-D948-0FD0-1FDC-97BE29A52DE7";
	setAttr ".re" -type "float2" 76 1 ;
	setAttr ".n" -type "float2" 0.0012000001 0.00087599998 ;
createNode ramp -n "StockEmeryClothLoomEnd";
	rename -uid "9200B29D-A944-9161-2B79-749A448DE93F";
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
createNode place2dTexture -n "StockEmeryClothLoomPickSpacing";
	rename -uid "185DB13E-1743-A6DF-EAE6-138E7F95C254";
	setAttr ".re" -type "float2" 1 102 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockEmeryClothLoomPick";
	rename -uid "F957567C-0C49-0EEA-B09C-6AA9A8A39368";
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
createNode place2dTexture -n "StockEmeryClothTwillLift0Spacing";
	rename -uid "E4A1D154-E248-7CC9-141E-25A4EB80883E";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockEmeryClothTwillLift0";
	rename -uid "68A5D99E-2D4C-BB74-E934-FDAB5E2D29AD";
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
createNode place2dTexture -n "StockEmeryClothTwillLift1Spacing";
	rename -uid "17F3C2AF-4744-588C-EA59-E0830CB7F027";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockEmeryClothTwillLift1";
	rename -uid "5B512E8E-5B44-ADD3-9743-2A9E6194CF52";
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
createNode place2dTexture -n "StockEmeryClothTwillLift2Spacing";
	rename -uid "6B27A9C7-8D4D-504B-0EFA-75A16D49CA1F";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockEmeryClothTwillLift2";
	rename -uid "BCC401C8-5149-CECD-3D26-5780ECF9FDE7";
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
createNode place2dTexture -n "StockEmeryClothTwillLift3Spacing";
	rename -uid "1982AE89-6649-DAC0-5AA8-64B497CC2BAD";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockEmeryClothTwillLift3";
	rename -uid "3167F51A-0741-9BDD-88BB-3EA34F7A78C4";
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
createNode place2dTexture -n "StockEmeryClothTwillShuttleSpacing";
	rename -uid "FE179C19-2042-70B5-B0A5-7B9134BB9B7A";
	setAttr ".re" -type "float2" 1 26 ;
createNode ramp -n "StockEmeryClothTwillShuttle";
	rename -uid "A1667EBF-D345-0157-7230-86ABC42038A6";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockEmeryClothFloat";
	rename -uid "56B8F3D8-3545-B991-224F-31987BC6D97D";
createNode plusMinusAverage -n "StockEmeryClothThread";
	rename -uid "D494BF03-AD4F-727C-C20A-C2A01492AA9D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmeryClothThread0";
	rename -uid "DDBBDEC2-6047-A39C-5BDE-E1A9C1096260";
	setAttr ".i2" 0.65;
createNode multDL -n "StockEmeryClothThread1";
	rename -uid "A1C0F955-A34A-C86E-9B35-FD8CCB64C478";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockEmeryClothFacetSpacing";
	rename -uid "E92C3008-544C-DAE1-D3C4-0A838C045DAB";
	setAttr ".rf" 18;
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 42 38 ;
	setAttr ".of" -type "float2" 0.07 0.23999999 ;
	setAttr ".n" -type "float2" 0.017619047 0.012861905 ;
createNode ramp -n "StockEmeryClothFacet";
	rename -uid "057EAE5D-524E-8A28-498F-E18D5CCD04B0";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.28 0.28 0.28 ;
	setAttr ".cel[3].ep" 0.93999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StockEmeryClothCleavageSpacing";
	rename -uid "49740DD6-6448-FFF0-9DB6-439A33662B11";
	setAttr ".rf" -24.000000000000004;
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 60.060001 63.459999 ;
	setAttr ".of" -type "float2" 0.28 0.60000002 ;
	setAttr ".n" -type "float2" 0.013571428 0.0099071432 ;
createNode ramp -n "StockEmeryClothCleavage";
	rename -uid "53C4B03C-DF4C-3020-03CB-D4B4ABEC7E69";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.57999998331069946;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.74000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode condition -n "StockEmeryClothFracture";
	rename -uid "E6189B70-F04F-D13F-D8B0-E38A459FC469";
	setAttr ".op" 4;
createNode blendColors -n "StockEmeryClothGrit";
	rename -uid "0E9272AA-7443-EF84-8E8E-16AE574D3F47";
createNode place2dTexture -n "StockEmeryClothBackingLiftLift0Spacing";
	rename -uid "ECE4DEB4-6346-0DC5-1231-BEA2CC827BEE";
	setAttr ".re" -type "float2" 21 1 ;
createNode ramp -n "StockEmeryClothBackingLiftLift0";
	rename -uid "6AB6283D-0145-689A-74CF-A7B0E55ACD95";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmeryClothBackingLiftLift1Spacing";
	rename -uid "15DD9C70-A24D-D9B2-5A49-45B8A5D261F6";
	setAttr ".re" -type "float2" 21 1 ;
createNode ramp -n "StockEmeryClothBackingLiftLift1";
	rename -uid "2020207B-B84C-8954-26CA-A78466AD2436";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmeryClothBackingLiftShuttleSpacing";
	rename -uid "9BFED663-5E4E-1D9C-0BDE-6AB951509F97";
	setAttr ".re" -type "float2" 1 19 ;
createNode ramp -n "StockEmeryClothBackingLiftShuttle";
	rename -uid "A934675C-1B40-8FA0-EB75-88BD7BA5ED0C";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode place2dTexture -n "StockEmeryClothBackingEndSpacing";
	rename -uid "F0A3FF43-C348-FABB-4017-2085EF45E40C";
	setAttr ".re" -type "float2" 42 1 ;
createNode ramp -n "StockEmeryClothBackingEnd";
	rename -uid "0D8B340C-B646-F2C2-CAD5-C291E862D1AA";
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
createNode place2dTexture -n "StockEmeryClothBackingPickSpacing";
	rename -uid "4E541AA0-1C43-0014-0D4B-33A5A47DB1BA";
	setAttr ".re" -type "float2" 1 38 ;
createNode ramp -n "StockEmeryClothBackingPick";
	rename -uid "ACE51A8B-8343-D8F8-776A-A18BC9167EFE";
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
createNode blendColors -n "StockEmeryClothBackingInterlace";
	rename -uid "6C7B1FA4-CB42-014C-F54B-9CA981317F0D";
createNode plusMinusAverage -n "StockEmeryClothAdhesive";
	rename -uid "D7CF9D09-B847-D3CC-FA0F-25A0E50114AE";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmeryClothAdhesive0";
	rename -uid "3BBC1894-3A4E-058D-9FE8-7982CF30B441";
	setAttr ".i2" 0.64;
createNode multDL -n "StockEmeryClothAdhesive1";
	rename -uid "D9B1E390-0941-215D-E602-2CB43C124205";
	setAttr ".i2" 0.36;
createNode condition -n "StockEmeryClothAbrasive";
	rename -uid "9730674D-1E45-9D18-2B3B-348213484EB1";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockEmeryClothTooth";
	rename -uid "189E4AB6-6C42-174B-2203-2DB969098420";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmeryClothTooth0";
	rename -uid "F6C6F377-874B-DED9-88FD-EFBDD370393E";
	setAttr ".i2" 0.34;
createNode multDL -n "StockEmeryClothTooth1";
	rename -uid "4F91B02C-F04A-285D-D508-2FAA9969B1B0";
	setAttr ".i2" 0.66;
createNode blendColors -n "StockEmeryClothEmery";
	rename -uid "88F8C587-0547-C83D-DBA4-C8BCC2508D6F";
createNode ramp -n "StockEmeryClothSplits";
	rename -uid "22FA78ED-AC4A-E876-5406-028118761DE6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.51999998092651367;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.64999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode plusMinusAverage -n "StockEmeryClothImpression";
	rename -uid "925A6665-2848-645E-99CF-1E9BAF2F8212";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmeryClothImpression0";
	rename -uid "3F53F012-E941-2C04-2EEE-F7A2AC867961";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEmeryClothImpression1";
	rename -uid "205A89E8-B440-5368-1B9F-BDB8BBFCC5BA";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmeryClothImpression2";
	rename -uid "54E39294-B040-5C38-967B-66B316CE231E";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEmeryClothImpression3";
	rename -uid "B6F5481C-564A-0E94-172E-349D69E5CC71";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmeryClothContact";
	rename -uid "45219BBF-4C47-01F4-349D-95B49F4EF8BF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmeryClothContact0";
	rename -uid "0832A503-CF41-0479-1625-3A91727625AE";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEmeryClothContact1";
	rename -uid "3D70609D-BE4E-1CC7-CF1D-4A81D6D17B6A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmeryClothContact2";
	rename -uid "0F7822C3-A949-4796-D009-97A63576AEAE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEmeryClothContact3";
	rename -uid "46032D11-B94E-54FE-840D-64AE1A4C0B6D";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEmeryClothSizing";
	rename -uid "DA3DD1F9-9B4B-0A0C-6280-4F8538955096";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmeryClothSizing0";
	rename -uid "A6F17B4E-8148-0BDA-87A5-6F901115B8D0";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEmeryClothSizing1";
	rename -uid "6132DDA4-A741-24D3-8163-BEA042A216F2";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEmeryClothSizing2";
	rename -uid "ECD5CFAC-B045-E84A-46EB-48BAF3979EB9";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEmeryClothSizing3";
	rename -uid "8D4B0A16-8F44-E81C-A1E2-C18EBFEA6490";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEmeryClothPigment";
	rename -uid "7C811A9A-8341-B4CA-352F-3C99903D15FF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0097212177 0.0091340588 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.033104766 0.027320892 0.022173885 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.084376208 0.064803265 0.051269457 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.22322796 0.17788842 0.13843161 ;
createNode ramp -n "StockEmeryClothScatter";
	rename -uid "6419A0D3-FA4D-7A96-1648-4E8640E81F6F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
createNode ramp -n "StockEmeryClothSection";
	rename -uid "528715A9-C44A-B2FA-1CE8-46AD8F2171CB";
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
createNode bump2d -n "StockEmeryClothStrike";
	rename -uid "991D0B1D-E140-686D-9806-478226C562A0";
	setAttr ".bd" 0.043000001460313797;
createNode aiStandardSurface -n "StockEmeryCloth";
	rename -uid "793369C9-474A-8523-2B73-90995E9C4B7B";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.10999999940395355;
	setAttr ".sheen_roughness" 0.47049999237060547;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.052000001072883606;
	setAttr ".coat_roughness" 0.38999998569488525;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"natural emery, glue and cotton cloth\", \"family\": \"abrasives\", \"finish\": \"glue dressed\", \"key\": \"EmeryCloth\", \"name\": \"Emery cloth\", \"profile\": {\"chartCm\": [2.8, 2.9, 0.043], \"coat\": 0.052, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [42, 38, 0], \"palette\": [\"191818\", \"332e29\", \"524840\", \"827568\"], \"repeat\": \"finite sample\", \"roughRange\": [0.39, 0.93], \"section\": \"sheet\", \"sheen\": 0.11, \"technique\": \"emery\"}, \"source\": \"\", \"structure\": \"close packed small grains on high points of an open weave\"}";
createNode shadingEngine -n "StockEmeryClothSG";
	rename -uid "E94BB5F2-BD4E-D788-2D64-A4948192F34D";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "0976C227-2D41-755B-5D5B-82A6E6109F4C";
createNode polyPlane -n "polyPlane10";
	rename -uid "56046D14-404B-032B-4C7A-1D87DF69EB35";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex47";
	rename -uid "F2BBD597-8D4F-4CF5-BFBF-2AAAD47C5CAC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0348 0 ;
	setAttr ".rs" 412125278;
createNode polyMoveVertex -n "polyMoveVertex48";
	rename -uid "E2D9CF66-BA4B-1418-12FA-A7A623BAD77C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.014499999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 0.0348 1.45 ;
	setAttr ".rs" 393142704;
createNode polyMoveVertex -n "polyMoveVertex49";
	rename -uid "4E137B92-714A-7021-2947-5594D19E911D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0058 0 ;
	setAttr ".pvt" -type "float3" 0 0.0145 1.2083334 ;
	setAttr ".rs" 1384442873;
createNode polyMoveVertex -n "polyMoveVertex50";
	rename -uid "AFEE6A46-3249-A1A6-239C-A986F7211C01";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0116 0 ;
	setAttr ".pvt" -type "float3" 0 0.0057999999 0.9666667 ;
	setAttr ".rs" 1919056604;
createNode polyMoveVertex -n "polyMoveVertex51";
	rename -uid "5A9F348A-8E48-0874-A11A-4B9A091E1125";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0406 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0116 -0.9666667 ;
	setAttr ".rs" 1062818990;
createNode polyMoveVertex -n "polyMoveVertex52";
	rename -uid "C3348432-9D44-43C5-7D55-3D894680A1F5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.1015 0 ;
	setAttr ".pvt" -type "float3" 0 -0.040600002 -1.2083333 ;
	setAttr ".rs" 600136197;
createNode multiplyDivide -n "StockEmeryClothReading";
	rename -uid "B87E2100-4F4E-6B3B-A3D3-5FA4D37F4104";
	setAttr ".i1" -type "float3" 0.41274413 0.92983103 1 ;
createNode fractal -n "StockRougeChargedLeatherBuffFormation";
	rename -uid "5CC22498-DF4B-94F9-44BD-FC909F7035AA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockRougeChargedLeatherBuffFormationChart";
	rename -uid "3C814B58-F143-F928-C57A-DEA1E52DCA64";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 6.2479916 4.2130485 ;
createNode fractal -n "StockRougeChargedLeatherBuffStriation";
	rename -uid "306989E3-784A-2DB8-A640-6C840AE3D203";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockRougeChargedLeatherBuffStriationChart";
	rename -uid "42E2CEEB-C749-E418-3228-AF95202032E2";
	setAttr ".rf" 12.000000000000002;
	setAttr ".re" -type "float2" 6.2424002 2.5596001 ;
	setAttr ".of" -type "float2" 6.6946325 4.5142202 ;
createNode fractal -n "StockRougeChargedLeatherBuffFibreTips";
	rename -uid "0DF1DA75-3145-BE20-96AC-72BE5F2C1F0F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockRougeChargedLeatherBuffFibreTipsChart";
	rename -uid "1C001A84-724D-52B8-3F90-B7833D8CD3F0";
	setAttr ".rf" 12.000000000000002;
	setAttr ".re" -type "float2" 111.72 39.900002 ;
	setAttr ".of" -type "float2" 7.1412735 4.8153925 ;
createNode place2dTexture -n "StockRougeChargedLeatherBuffGuardHairSpacing";
	rename -uid "72F18FD1-AE46-F3D2-3B78-95B23B754A2D";
	setAttr ".rf" 14.999999999999998;
	setAttr ".re" -type "float2" 266 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockRougeChargedLeatherBuffGuardHair";
	rename -uid "E8BBB7FE-6F42-6FE2-95CC-D2BCCB30F2E7";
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
createNode fractal -n "StockRougeChargedLeatherBuffUndercoat";
	rename -uid "7E37EA30-674F-FD26-E711-9185A693F8DC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockRougeChargedLeatherBuffUndercoatChart";
	rename -uid "B3D92032-F644-55EB-01DC-72844C14AD42";
	setAttr ".rf" -1;
	setAttr ".re" -type "float2" 80.4384 64.638 ;
	setAttr ".of" -type "float2" 7.5879145 5.1165643 ;
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffPoints";
	rename -uid "F52F4B17-CE4D-0797-416F-A6BC6B0A99B0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffPoints0";
	rename -uid "2D8C52A0-6242-BDE1-45FC-3C8ACC57A66A";
	setAttr ".i2" 0.57;
createNode multDL -n "StockRougeChargedLeatherBuffPoints1";
	rename -uid "F07231FF-1C46-76F9-9A9C-1BA4730B6BE9";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockRougeChargedLeatherBuffCombDirection";
	rename -uid "8689B4D3-CB44-8DA1-6BE6-94A68B3DC7D8";
createNode fractal -n "StockRougeChargedLeatherBuffRouge";
	rename -uid "3D55AF5E-9140-0390-95C5-2DBBCA100DB0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 6;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockRougeChargedLeatherBuffRougeChart";
	rename -uid "BD3E5462-0C42-083A-2650-EB9FAD154DF7";
	setAttr ".rf" 24.000000000000004;
	setAttr ".re" -type "float2" 2.8457999 1.4094 ;
	setAttr ".of" -type "float2" 8.0345554 5.4177361 ;
createNode fractal -n "StockRougeChargedLeatherBuffSkinNap";
	rename -uid "F4506CDC-0044-9C76-6DAA-93BF3A8DDF20";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockRougeChargedLeatherBuffSkinNapChart";
	rename -uid "F07680A1-D54F-E2D1-AB3A-42B4095A0CB2";
	setAttr ".rf" 12.000000000000002;
	setAttr ".re" -type "float2" 28.559999 3.276 ;
	setAttr ".of" -type "float2" 8.4811964 5.7189083 ;
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffAgainstNap";
	rename -uid "5B1A0429-8345-8370-3A11-43B681B26E5D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffAgainstNap0";
	rename -uid "066C4C02-4042-FD8A-4FCB-77962FC2D6CF";
	setAttr ".i2" 0.69;
createNode multDL -n "StockRougeChargedLeatherBuffAgainstNap1";
	rename -uid "EE7F4E7C-1945-7693-12E4-35901FDB7998";
	setAttr ".i2" 0.31;
createNode ramp -n "StockRougeChargedLeatherBuffCharge";
	rename -uid "A438E1EE-1349-C864-B438-7E9DA6B2ED5C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.4699999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode place2dTexture -n "StockRougeChargedLeatherBuffPassSpacing";
	rename -uid "2B089AFD-4742-6544-1B37-9A8EF86654C5";
	setAttr ".rf" 11;
	setAttr ".re" -type "float2" 2.21 1 ;
	setAttr ".n" -type "float2" 0.057 0.041609999 ;
createNode ramp -n "StockRougeChargedLeatherBuffPass";
	rename -uid "B795B918-CE40-DC30-03A0-BDA5A010CC2D";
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
createNode blendColors -n "StockRougeChargedLeatherBuffLaidPile";
	rename -uid "CB649B1B-3040-230A-D35F-E897AA892292";
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffSwept";
	rename -uid "4B3FA9B8-A74E-4178-C63D-D2BFCAE266AD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffSwept0";
	rename -uid "6B2F1335-914A-1ACC-0D06-168FE5DA18FA";
	setAttr ".i2" 0.69;
createNode multDL -n "StockRougeChargedLeatherBuffSwept1";
	rename -uid "19EA6E88-864E-1ADD-586B-43B7C72E03A4";
	setAttr ".i2" 0.31;
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffImpression";
	rename -uid "2257FD38-A34E-FBA9-0C9A-04A5F85BE8CC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffImpression0";
	rename -uid "42D599A0-D74F-BCAE-9B84-4D92DFA78FA8";
	setAttr ".i2" 0.7;
createNode multDL -n "StockRougeChargedLeatherBuffImpression1";
	rename -uid "E7606780-ED41-67C4-B526-1D9DC3A544AF";
	setAttr ".i2" 0.14;
createNode multDL -n "StockRougeChargedLeatherBuffImpression2";
	rename -uid "9C4CF05B-F84B-F1D5-3BD2-4494F255A33E";
	setAttr ".i2" 0.1;
createNode multDL -n "StockRougeChargedLeatherBuffImpression3";
	rename -uid "738A62CD-EE49-3720-F155-AABE447DAF1C";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffContact";
	rename -uid "A2BC6115-3D4B-DFFA-7234-13B25C9148CD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffContact0";
	rename -uid "9B51CDD5-894E-8CF3-2F86-1CA2DB92E3FE";
	setAttr ".i2" 0.66;
createNode multDL -n "StockRougeChargedLeatherBuffContact1";
	rename -uid "188B922F-6E42-B0DD-C034-5DA076395198";
	setAttr ".i2" 0.14;
createNode multDL -n "StockRougeChargedLeatherBuffContact2";
	rename -uid "CF65806F-2F4D-A387-FF5C-87B938463522";
	setAttr ".i2" 0.17;
createNode multDL -n "StockRougeChargedLeatherBuffContact3";
	rename -uid "B9B1F096-8E4F-F8C3-D0BE-F083B83AE70F";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockRougeChargedLeatherBuffSizing";
	rename -uid "0F38758A-8F42-9B00-7887-BEB52402E8CE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRougeChargedLeatherBuffSizing0";
	rename -uid "63C12560-BE46-80BC-0C50-F88FE425F67D";
	setAttr ".i2" 0.56;
createNode multDL -n "StockRougeChargedLeatherBuffSizing1";
	rename -uid "F9E49201-E740-B64D-236A-8992F0D30798";
	setAttr ".i2" 0.23;
createNode multDL -n "StockRougeChargedLeatherBuffSizing2";
	rename -uid "3FC4D4B6-B14C-6A29-3CD5-0AA7B5A13D56";
	setAttr ".i2" 0.13;
createNode multDL -n "StockRougeChargedLeatherBuffSizing3";
	rename -uid "9C6B3ED4-6840-B14D-2BB5-67B7B3A4E271";
	setAttr ".i2" 0.08;
createNode ramp -n "StockRougeChargedLeatherBuffPigment";
	rename -uid "8110155D-9246-E623-1326-A7937EF7D2AC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.036889449 0.011612245 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.16513219 0.020288562 0.015208514 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.39675522 0.082282707 0.034339808 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65837485 0.31854677 0.13013647 ;
createNode ramp -n "StockRougeChargedLeatherBuffScatter";
	rename -uid "605FFCA9-4246-44F3-28CE-F9AC0F376A9A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.41 0.41 0.41 ;
createNode ramp -n "StockRougeChargedLeatherBuffSection";
	rename -uid "29E1696B-1340-121E-E8C0-7F9C07D9B28A";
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
createNode bump2d -n "StockRougeChargedLeatherBuffStrike";
	rename -uid "737C04FC-AF45-D0EE-B1EB-05A32843B4E6";
	setAttr ".bd" 0.048000000417232513;
createNode aiStandardSurface -n "StockRougeChargedLeatherBuff";
	rename -uid "554AD84E-4247-08A4-12F8-C7952C5F2917";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.5 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6.8 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.51999998092651367;
	setAttr ".sheen_roughness" 0.69599997997283936;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.40999999642372131;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"soft buff leather and red polishing powder\", \"family\": \"polishing stock\", \"finish\": \"charged nap\", \"key\": \"RougeChargedLeatherBuff\", \"name\": \"Rouge charged leather buff\", \"profile\": {\"chartCm\": [3.5, 6.8, 0.048], \"coat\": 0.04, \"coverage\": 1.0, \"detail\": \"nap\", \"formation\": [17, 6, 12], \"palette\": [\"361c18\", \"712721\", \"a95134\", \"d49965\"], \"repeat\": \"finite sample\", \"roughRange\": [0.41, 0.92], \"section\": \"skin\", \"sheen\": 0.52, \"technique\": \"rouge\"}, \"source\": \"\", \"structure\": \"oxide caught between short inclined tufts in passes along a buff\"}";
createNode shadingEngine -n "StockRougeChargedLeatherBuffSG";
	rename -uid "75BAFDF4-9544-3867-0EFB-C3A60D5964EA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "3F99F20A-2B46-9029-1405-E1B1B8EB6108";
createNode polyPlane -n "polyPlane11";
	rename -uid "45EADB10-5846-87D9-C368-439B72F33A82";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex53";
	rename -uid "37765C7D-6941-0AC0-8088-58B2A20A7FB6";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.2856 0 ;
	setAttr ".rs" 298680649;
createNode polyMoveVertex -n "polyMoveVertex54";
	rename -uid "EE202996-F443-D800-7875-42A42AA40E18";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.102 0 ;
	setAttr ".pvt" -type "float3" 0 -0.28560001 3.4000001 ;
	setAttr ".rs" 755386563;
createNode polyMoveVertex -n "polyMoveVertex55";
	rename -uid "B9F9CD2D-1740-10EA-D3FF-F2A613DFF10A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0408 0 ;
	setAttr ".pvt" -type "float3" 0 -0.102 2.8333335 ;
	setAttr ".rs" 394617932;
createNode polyMoveVertex -n "polyMoveVertex56";
	rename -uid "5EF2567F-C945-0AAA-E4B4-978181EA0078";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0204 0 ;
	setAttr ".pvt" -type "float3" 0 -0.040800001 2.2666669 ;
	setAttr ".rs" 1488665609;
createNode polyMoveVertex -n "polyMoveVertex57";
	rename -uid "419D2951-184F-DEE6-163B-FEB9546FEB5F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0816 0 ;
	setAttr ".pvt" -type "float3" 0 -0.020400001 -2.2666664 ;
	setAttr ".rs" 176875179;
createNode polyMoveVertex -n "polyMoveVertex58";
	rename -uid "152F5B08-8F4D-DAB2-1C3F-F0A3019EE25D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.18359999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 -0.081600003 -2.833333 ;
	setAttr ".rs" 92715028;
createNode multiplyDivide -n "StockRougeChargedLeatherBuffReading";
	rename -uid "E954E813-5C4C-4C9D-EC01-989FA59A9D57";
	setAttr ".i1" -type "float3" 0.030768575 0.81171978 1 ;
createNode fractal -n "StockBonnetStrawPlaitFormation";
	rename -uid "8820DB60-C64B-A0A3-3EB4-548C88B635BC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBonnetStrawPlaitFormationChart";
	rename -uid "A0B0EFD4-8D4A-E3C5-7FD5-AE9B8BECDCCC";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 6.2731872 4.2300382 ;
createNode fractal -n "StockBonnetStrawPlaitStriation";
	rename -uid "D5A023D1-0A48-0107-1A68-6D84AED9A28A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBonnetStrawPlaitStriationChart";
	rename -uid "103D5A4D-7749-4A3F-C4E2-339F8B032B3E";
	setAttr ".rf" 37;
	setAttr ".re" -type "float2" 5.1408 2.5596001 ;
	setAttr ".of" -type "float2" 6.7198286 4.5312099 ;
createNode fractal -n "StockBonnetStrawPlaitFibreTips";
	rename -uid "0B8EB5EF-4A46-912C-FCA7-D9A17BF4F81A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBonnetStrawPlaitFibreTipsChart";
	rename -uid "94BDD310-E544-0D1D-5275-439B2D7D0D40";
	setAttr ".rf" 37;
	setAttr ".re" -type "float2" 133.56 40.740002 ;
	setAttr ".of" -type "float2" 7.1664696 4.8323822 ;
createNode place2dTexture -n "StockBonnetStrawPlaitGuardHairSpacing";
	rename -uid "ECDCEA4B-3544-6FE6-F7EE-6BA43C73AB52";
	setAttr ".rf" 40;
	setAttr ".re" -type "float2" 318 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockBonnetStrawPlaitGuardHair";
	rename -uid "67262E09-824E-6513-705B-F3A75873E32D";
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
createNode fractal -n "StockBonnetStrawPlaitUndercoat";
	rename -uid "940C8010-2543-EFA9-67D7-36A6D5FCA23B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBonnetStrawPlaitUndercoatChart";
	rename -uid "8FAE292F-8B46-D14F-5D5D-CD8CD0C32A4A";
	setAttr ".rf" 24.000000000000004;
	setAttr ".re" -type "float2" 96.1632 65.998802 ;
	setAttr ".of" -type "float2" 7.6131105 5.133554 ;
createNode plusMinusAverage -n "StockBonnetStrawPlaitPoints";
	rename -uid "D92C0055-C546-1E78-E9A6-9CBABF0351EC";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBonnetStrawPlaitPoints0";
	rename -uid "4990DEE4-1C4E-00F1-3BF3-AC95530A6422";
	setAttr ".i2" 0.57;
createNode multDL -n "StockBonnetStrawPlaitPoints1";
	rename -uid "AB81FB55-9944-CED2-DC99-C58745878342";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockBonnetStrawPlaitCombDirection";
	rename -uid "C42B1AEC-E840-DB9B-0C2F-A0AF9B4AC52B";
createNode place2dTexture -n "StockBonnetStrawPlaitRightRibbonSpacing";
	rename -uid "41EC93E1-B044-9C32-D99E-B08C4B65CFEA";
	setAttr ".rf" 37;
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".n" -type "float2" 0.003 0.0021899999 ;
createNode ramp -n "StockBonnetStrawPlaitRightRibbon";
	rename -uid "4C8A45C4-B848-3740-965D-7D91D019629F";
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
createNode place2dTexture -n "StockBonnetStrawPlaitLeftRibbonSpacing";
	rename -uid "0BC8B23F-0B45-EAFE-320B-2AA748FA9339";
	setAttr ".rf" -37;
	setAttr ".re" -type "float2" 14 1 ;
	setAttr ".n" -type "float2" 0.003 0.0021899999 ;
createNode ramp -n "StockBonnetStrawPlaitLeftRibbon";
	rename -uid "48B3A235-0043-9DC7-79C5-ECB36D513D81";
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
createNode place2dTexture -n "StockBonnetStrawPlaitJoinSpacing";
	rename -uid "8ED2EC19-1C46-30B7-F752-219AA6BC01A9";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockBonnetStrawPlaitJoin";
	rename -uid "FA2B04B7-D349-75AD-E76D-39ADD966FB8F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[2].ep" 0.4699999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[3].ep" 0.9649999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode blendColors -n "StockBonnetStrawPlaitStraw";
	rename -uid "24F212BA-BF4D-A5E2-2930-E5A8234E4DB4";
createNode place2dTexture -n "StockBonnetStrawPlaitLockSpacing";
	rename -uid "E2A15548-C74C-DDD2-E6F6-D9B2A87DD6EB";
	setAttr ".re" -type "float2" 28 6 ;
	setAttr ".of" -type "float2" 0 0.5 ;
	setAttr ".n" -type "float2" 0.0020000001 0.0014600001 ;
createNode ramp -n "StockBonnetStrawPlaitLock";
	rename -uid "722CF809-FA41-05C8-83D5-84A303257677";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.47999998927116394;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StockBonnetStrawPlaitJoinThreadSpacing";
	rename -uid "EBBBC636-A242-1FAD-08BC-949F234C2D69";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".of" -type "float2" 0 0.5 ;
createNode ramp -n "StockBonnetStrawPlaitJoinThread";
	rename -uid "5F24B419-D546-86F9-95DE-C9A9FC727D7D";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.3970000147819519;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.41141998767852783;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.43819999694824219;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55664998292922974;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.59270000457763672;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.6029999852180481;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockBonnetStrawPlaitSeam";
	rename -uid "430EE6DA-BB47-01E3-5409-45BF604670B6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBonnetStrawPlaitSeam0";
	rename -uid "A8F02101-9E4E-955C-7E84-2AB73C12AF72";
	setAttr ".i2" 0.37;
createNode multDL -n "StockBonnetStrawPlaitSeam1";
	rename -uid "5481E779-024A-7FC0-10FB-B69E74FE4A91";
	setAttr ".i2" 0.63;
createNode blendColors -n "StockBonnetStrawPlaitFace";
	rename -uid "08C32E8C-2F4A-2910-B2CC-40BDC88F0616";
createNode fractal -n "StockBonnetStrawPlaitSilicaRibs";
	rename -uid "AAB19626-C84E-F1B4-B83F-178D572980DB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBonnetStrawPlaitSilicaRibsChart";
	rename -uid "AD65B52D-AC4A-4385-C6A1-7F87BD2744AA";
	setAttr ".rf" 37;
	setAttr ".re" -type "float2" 29.4 2.0999999 ;
	setAttr ".of" -type "float2" 8.0597515 5.4347258 ;
createNode blendColors -n "StockBonnetStrawPlaitSplit";
	rename -uid "8762FA22-7E49-67EE-94AF-F48A915CF192";
createNode plusMinusAverage -n "StockBonnetStrawPlaitRolled";
	rename -uid "4E93C218-5E4D-28C4-DD5B-22BE7FB0D512";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBonnetStrawPlaitRolled0";
	rename -uid "3897C03C-FA43-833C-C143-B589A761FBC9";
	setAttr ".i2" 0.65;
createNode multDL -n "StockBonnetStrawPlaitRolled1";
	rename -uid "3B7BF286-DB47-6C2B-9D80-2593E045EDD2";
	setAttr ".i2" 0.35;
createNode plusMinusAverage -n "StockBonnetStrawPlaitImpression";
	rename -uid "9B2A9DB0-F046-ED37-123E-ADB57B06FAE5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBonnetStrawPlaitImpression0";
	rename -uid "C2AA2C9E-454B-9B7B-475C-5D8EC1410631";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBonnetStrawPlaitImpression1";
	rename -uid "621DE4F8-5D4B-DE33-B58B-7BAE70CB269C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBonnetStrawPlaitImpression2";
	rename -uid "C41842C3-6745-4CC3-558B-7D8BBCB137E2";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBonnetStrawPlaitImpression3";
	rename -uid "2068E0F4-474F-8128-3339-A78D48F53A9F";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBonnetStrawPlaitContact";
	rename -uid "FBB1DFDD-F246-A193-3B27-9CA11917E6AD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBonnetStrawPlaitContact0";
	rename -uid "60DB6FC7-5B45-B18D-ABDD-4BA94C44E099";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBonnetStrawPlaitContact1";
	rename -uid "9457B296-6246-1FF1-5305-86A53C5E59EA";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBonnetStrawPlaitContact2";
	rename -uid "02304D94-4141-0567-E079-71BA613D6FFE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBonnetStrawPlaitContact3";
	rename -uid "B0725D15-AA45-47B4-683C-F6876E502D4A";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBonnetStrawPlaitSizing";
	rename -uid "D0017962-844A-9653-5A9F-15AA26675F44";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBonnetStrawPlaitSizing0";
	rename -uid "CC653E81-D945-978F-959C-8DA000EF3916";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBonnetStrawPlaitSizing1";
	rename -uid "DE80BE06-5144-B926-6F87-98B14E89E100";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBonnetStrawPlaitSizing2";
	rename -uid "82A573AF-1042-6978-8C0F-779254E05B3B";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBonnetStrawPlaitSizing3";
	rename -uid "C8AEC8DD-0E49-902F-9B03-108E52D28837";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBonnetStrawPlaitPigment";
	rename -uid "3A6B06AD-5440-19AB-BC85-A59A2816F7FF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.093058966 0.033104766 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.25015828 0.11697067 0.039546236 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.44520119 0.29177064 0.10702311 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.79910272 0.62396038 0.25818285 ;
createNode ramp -n "StockBonnetStrawPlaitScatter";
	rename -uid "92F345FD-F747-EC1D-6294-869D805589B4";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.495 0.495 0.495 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
createNode ramp -n "StockBonnetStrawPlaitSection";
	rename -uid "EBDEA5D0-0046-8443-A28B-F38B9CDB33BB";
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
createNode bump2d -n "StockBonnetStrawPlaitStrike";
	rename -uid "325B428D-AA42-1C7A-BA94-128204607EAD";
	setAttr ".bd" 0.085000000894069672;
createNode aiStandardSurface -n "StockBonnetStrawPlait";
	rename -uid "0B975609-424C-EA48-6227-6EA0CA2E4754";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5.4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.10999999940395355;
	setAttr ".sheen_roughness" 0.47049999237060547;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.31000000238418579;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"split wheat straw and sewing thread\", \"family\": \"millinery\", \"finish\": \"rolled and stitched\", \"key\": \"BonnetStrawPlait\", \"name\": \"Bonnet straw plait\", \"profile\": {\"chartCm\": [6.0, 5.4, 0.085], \"coat\": 0.17, \"coverage\": 1.0, \"detail\": \"husk\", \"formation\": [14, 6, 37], \"palette\": [\"563318\", \"896038\", \"b2935c\", \"e7cf8b\"], \"repeat\": \"finite sample\", \"roughRange\": [0.31, 0.68], \"section\": \"sheet\", \"sheen\": 0.11, \"technique\": \"bonnet\"}, \"source\": \"\", \"structure\": \"flattened diagonal straw ribbons opposed in narrow sewn lengths\"}";
createNode shadingEngine -n "StockBonnetStrawPlaitSG";
	rename -uid "3B5DF5E9-3741-820F-9416-2DB4BA51336E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "D4EAE88F-0E4A-E3E6-397D-E3B0FA7AE443";
createNode polyPlane -n "polyPlane12";
	rename -uid "5426D25E-F342-2894-5F38-5F903910D6B2";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex59";
	rename -uid "778D6F31-E041-727D-9CE6-1EACDE9AA209";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.06480000000000001 0 ;
	setAttr ".rs" 774238384;
createNode polyMoveVertex -n "polyMoveVertex60";
	rename -uid "1DB5334E-1044-B381-9928-A68118592809";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.027000000000000003 0 ;
	setAttr ".pvt" -type "float3" 0 0.064800002 2.7 ;
	setAttr ".rs" 524069872;
createNode polyMoveVertex -n "polyMoveVertex61";
	rename -uid "2892D4CB-2540-CDBC-BE3D-14A0079F55B8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0108 0 ;
	setAttr ".pvt" -type "float3" 0 0.027000001 2.25 ;
	setAttr ".rs" 637437104;
createNode polyMoveVertex -n "polyMoveVertex62";
	rename -uid "A9416171-B049-3CEC-3B41-4A8CD0AC4AA3";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0216 0 ;
	setAttr ".pvt" -type "float3" 0 0.0108 1.8 ;
	setAttr ".rs" 1225487381;
createNode polyMoveVertex -n "polyMoveVertex63";
	rename -uid "21ED4144-9246-94AA-2FD6-EBAFD3F88CE5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0756 0 ;
	setAttr ".pvt" -type "float3" 0 -0.021600001 -1.8 ;
	setAttr ".rs" 824916811;
createNode polyMoveVertex -n "polyMoveVertex64";
	rename -uid "B2D8D44A-374B-7311-D31B-13BD8DE203C1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.18900000000000003 0 ;
	setAttr ".pvt" -type "float3" 0 -0.075599998 -2.2500002 ;
	setAttr ".rs" 753940812;
createNode multiplyDivide -n "StockBonnetStrawPlaitReading";
	rename -uid "5F3D10A2-F949-DA6A-0BF3-49B328CC6051";
	setAttr ".i1" -type "float3" 0.273972 0.60392129 1 ;
createNode fractal -n "StockStrawMarquetrySunburstFormation";
	rename -uid "4A017FAF-904B-4E22-9251-60A03ADB4FE1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockStrawMarquetrySunburstFormationChart";
	rename -uid "2BE0BF85-C94F-2A75-2744-5A817191DCA9";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 0.52222866 0.35214108 ;
createNode fractal -n "StockStrawMarquetrySunburstStriation";
	rename -uid "B47E016B-9042-659A-39B6-C797A229C1DE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockStrawMarquetrySunburstStriationChart";
	rename -uid "FE475303-574C-73EE-55A7-BABD33D64D77";
	setAttr ".re" -type "float2" 5.8751998 6.8256001 ;
	setAttr ".of" -type "float2" 0.96886963 0.6533131 ;
createNode fractal -n "StockStrawMarquetrySunburstFibreTips";
	rename -uid "67E2F20F-F04E-C64E-11AC-71859FBA71E9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockStrawMarquetrySunburstFibreTipsChart";
	rename -uid "84B518C2-6A4B-81B7-F962-CEA261F5F721";
	setAttr ".re" -type "float2" 113.4 25.200001 ;
	setAttr ".of" -type "float2" 1.4155107 0.95448506 ;
createNode place2dTexture -n "StockStrawMarquetrySunburstGuardHairSpacing";
	rename -uid "122468AF-D644-220A-6821-5CA0C01F4BA2";
	setAttr ".rf" 3.0000000000000004;
	setAttr ".re" -type "float2" 270 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockStrawMarquetrySunburstGuardHair";
	rename -uid "DE1B31F7-1940-632D-30AB-7FB8E8BA4A02";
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
createNode fractal -n "StockStrawMarquetrySunburstUndercoat";
	rename -uid "BC6B676A-B845-43B6-78C3-3FA896AEC60F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockStrawMarquetrySunburstUndercoatChart";
	rename -uid "8837700B-E946-8681-B3A3-E8B38B765507";
	setAttr ".rf" -13;
	setAttr ".re" -type "float2" 81.648003 40.824001 ;
	setAttr ".of" -type "float2" 1.8621516 1.2556571 ;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstPoints";
	rename -uid "FD137FA2-E746-E866-8568-5DA2FADA1044";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstPoints0";
	rename -uid "5EFFEF53-E648-FE87-4468-00B0180DB47B";
	setAttr ".i2" 0.57;
createNode multDL -n "StockStrawMarquetrySunburstPoints1";
	rename -uid "54D98ACF-AD4A-B4D3-C290-009992292F58";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockStrawMarquetrySunburstCombDirection";
	rename -uid "BCE88C14-D64D-FE7D-77C8-3C9D37803CD1";
createNode place2dTexture -n "StockStrawMarquetrySunburstVeneerSpacing";
	rename -uid "F92DCF39-1444-5883-3C19-B5A63CF96A82";
createNode ramp -n "StockStrawMarquetrySunburstVeneer";
	rename -uid "B9B98672-DD49-1520-619F-DEAC0144E0A8";
	setAttr ".t" 3;
	setAttr ".in" 2;
	setAttr -s 49 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.0037499999161809683;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.057500001043081284;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[3].ep" 0.061250001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[4].ep" 0.066249996423721313;
	setAttr ".cel[4].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[5].ep" 0.11874999850988388;
	setAttr ".cel[5].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[6].ep" 0.125;
	setAttr ".cel[6].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[7].ep" 0.12874999642372131;
	setAttr ".cel[7].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[8].ep" 0.18250000476837158;
	setAttr ".cel[8].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[9].ep" 0.1862500011920929;
	setAttr ".cel[9].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[10].ep" 0.19124999642372131;
	setAttr ".cel[10].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[11].ep" 0.24375000596046448;
	setAttr ".cel[11].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[12].ep" 0.25;
	setAttr ".cel[12].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[13].ep" 0.25374999642372131;
	setAttr ".cel[13].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[14].ep" 0.30750000476837158;
	setAttr ".cel[14].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[15].ep" 0.3112500011920929;
	setAttr ".cel[15].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[16].ep" 0.31624999642372131;
	setAttr ".cel[16].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[17].ep" 0.36875000596046448;
	setAttr ".cel[17].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[18].ep" 0.375;
	setAttr ".cel[18].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[19].ep" 0.37874999642372131;
	setAttr ".cel[19].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[20].ep" 0.43250000476837158;
	setAttr ".cel[20].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[21].ep" 0.4362500011920929;
	setAttr ".cel[21].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[22].ep" 0.44124999642372131;
	setAttr ".cel[22].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[23].ep" 0.49375000596046448;
	setAttr ".cel[23].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[24].ep" 0.5;
	setAttr ".cel[24].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[25].ep" 0.5037500262260437;
	setAttr ".cel[25].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[26].ep" 0.55750000476837158;
	setAttr ".cel[26].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[27].ep" 0.56124997138977051;
	setAttr ".cel[27].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[28].ep" 0.5662500262260437;
	setAttr ".cel[28].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[29].ep" 0.61874997615814209;
	setAttr ".cel[29].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[30].ep" 0.625;
	setAttr ".cel[30].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[31].ep" 0.6287500262260437;
	setAttr ".cel[31].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[32].ep" 0.68250000476837158;
	setAttr ".cel[32].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[33].ep" 0.68624997138977051;
	setAttr ".cel[33].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[34].ep" 0.6912500262260437;
	setAttr ".cel[34].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[35].ep" 0.74374997615814209;
	setAttr ".cel[35].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[36].ep" 0.75;
	setAttr ".cel[36].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[37].ep" 0.7537500262260437;
	setAttr ".cel[37].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[38].ep" 0.80750000476837158;
	setAttr ".cel[38].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[39].ep" 0.81124997138977051;
	setAttr ".cel[39].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[40].ep" 0.8162500262260437;
	setAttr ".cel[40].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[41].ep" 0.86874997615814209;
	setAttr ".cel[41].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[42].ep" 0.875;
	setAttr ".cel[42].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[43].ep" 0.8787500262260437;
	setAttr ".cel[43].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[44].ep" 0.93250000476837158;
	setAttr ".cel[44].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[45].ep" 0.93624997138977051;
	setAttr ".cel[45].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[46].ep" 0.9412500262260437;
	setAttr ".cel[46].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[47].ep" 0.99374997615814209;
	setAttr ".cel[47].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[48].ep" 1;
	setAttr ".cel[48].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode place2dTexture -n "StockStrawMarquetrySunburstHubSpacing";
	rename -uid "79AD18EB-2A42-6981-5D70-BABFC7489889";
createNode ramp -n "StockStrawMarquetrySunburstHub";
	rename -uid "94711F06-D046-724B-2561-18ABE05F8AD6";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 16 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[1].ep" 0.10999999940395355;
	setAttr ".cel[1].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[2].ep" 0.1379999965429306;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.15000000596046448;
	setAttr ".cel[3].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[4].ep" 0.16500000655651093;
	setAttr ".cel[4].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[5].ep" 0.17800000309944153;
	setAttr ".cel[5].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[6].ep" 0.20999999344348907;
	setAttr ".cel[6].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[7].ep" 0.23499999940395355;
	setAttr ".cel[7].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[8].ep" 0.79000002145767212;
	setAttr ".cel[8].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[9].ep" 0.81499999761581421;
	setAttr ".cel[9].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[10].ep" 0.84500002861022949;
	setAttr ".cel[10].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[11].ep" 0.87900000810623169;
	setAttr ".cel[11].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[12].ep" 0.9100000262260437;
	setAttr ".cel[12].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[13].ep" 0.94900000095367432;
	setAttr ".cel[13].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[14].ep" 0.97000002861022949;
	setAttr ".cel[14].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[15].ep" 1;
	setAttr ".cel[15].ec" -type "float3" 0.86500001 0.86500001 0.86500001 ;
createNode place2dTexture -n "StockStrawMarquetrySunburstSpokesSpacing";
	rename -uid "B8F011F7-D041-F4C0-1CAA-24B40BD4BD20";
createNode ramp -n "StockStrawMarquetrySunburstSpokes";
	rename -uid "55BEA732-934A-E33D-3C10-E7BAD65281A9";
	setAttr ".t" 3;
	setAttr ".in" 2;
	setAttr -s 65 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.0035000001080334187;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.044374998658895493;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[3].ep" 0.060249999165534973;
	setAttr ".cel[3].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[4].ep" 0.0625;
	setAttr ".cel[4].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[5].ep" 0.065999999642372131;
	setAttr ".cel[5].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[6].ep" 0.10687500238418579;
	setAttr ".cel[6].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[7].ep" 0.12274999916553497;
	setAttr ".cel[7].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[8].ep" 0.125;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[9].ep" 0.12849999964237213;
	setAttr ".cel[9].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[10].ep" 0.16937500238418579;
	setAttr ".cel[10].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[11].ep" 0.18524999916553497;
	setAttr ".cel[11].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[12].ep" 0.1875;
	setAttr ".cel[12].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[13].ep" 0.19099999964237213;
	setAttr ".cel[13].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[14].ep" 0.23187500238418579;
	setAttr ".cel[14].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[15].ep" 0.24774999916553497;
	setAttr ".cel[15].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[16].ep" 0.25;
	setAttr ".cel[16].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[17].ep" 0.25350001454353333;
	setAttr ".cel[17].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[18].ep" 0.29437500238418579;
	setAttr ".cel[18].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[19].ep" 0.31025001406669617;
	setAttr ".cel[19].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[20].ep" 0.3125;
	setAttr ".cel[20].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[21].ep" 0.31600001454353333;
	setAttr ".cel[21].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[22].ep" 0.35687500238418579;
	setAttr ".cel[22].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[23].ep" 0.37275001406669617;
	setAttr ".cel[23].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[24].ep" 0.375;
	setAttr ".cel[24].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[25].ep" 0.37850001454353333;
	setAttr ".cel[25].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[26].ep" 0.41937500238418579;
	setAttr ".cel[26].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[27].ep" 0.43525001406669617;
	setAttr ".cel[27].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[28].ep" 0.4375;
	setAttr ".cel[28].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[29].ep" 0.44100001454353333;
	setAttr ".cel[29].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[30].ep" 0.48187500238418579;
	setAttr ".cel[30].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[31].ep" 0.49775001406669617;
	setAttr ".cel[31].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[32].ep" 0.5;
	setAttr ".cel[32].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[33].ep" 0.50349998474121094;
	setAttr ".cel[33].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[34].ep" 0.54437500238418579;
	setAttr ".cel[34].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[35].ep" 0.56024998426437378;
	setAttr ".cel[35].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[36].ep" 0.5625;
	setAttr ".cel[36].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[37].ep" 0.56599998474121094;
	setAttr ".cel[37].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[38].ep" 0.60687500238418579;
	setAttr ".cel[38].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[39].ep" 0.62274998426437378;
	setAttr ".cel[39].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[40].ep" 0.625;
	setAttr ".cel[40].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[41].ep" 0.62849998474121094;
	setAttr ".cel[41].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[42].ep" 0.66937500238418579;
	setAttr ".cel[42].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[43].ep" 0.68524998426437378;
	setAttr ".cel[43].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[44].ep" 0.6875;
	setAttr ".cel[44].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[45].ep" 0.69099998474121094;
	setAttr ".cel[45].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[46].ep" 0.73187500238418579;
	setAttr ".cel[46].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[47].ep" 0.74774998426437378;
	setAttr ".cel[47].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[48].ep" 0.75;
	setAttr ".cel[48].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[49].ep" 0.75349998474121094;
	setAttr ".cel[49].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[50].ep" 0.79437500238418579;
	setAttr ".cel[50].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[51].ep" 0.81024998426437378;
	setAttr ".cel[51].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[52].ep" 0.8125;
	setAttr ".cel[52].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[53].ep" 0.81599998474121094;
	setAttr ".cel[53].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[54].ep" 0.85687500238418579;
	setAttr ".cel[54].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[55].ep" 0.87274998426437378;
	setAttr ".cel[55].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[56].ep" 0.875;
	setAttr ".cel[56].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[57].ep" 0.87849998474121094;
	setAttr ".cel[57].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[58].ep" 0.91937500238418579;
	setAttr ".cel[58].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[59].ep" 0.93524998426437378;
	setAttr ".cel[59].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[60].ep" 0.9375;
	setAttr ".cel[60].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[61].ep" 0.94099998474121094;
	setAttr ".cel[61].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[62].ep" 0.98187500238418579;
	setAttr ".cel[62].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[63].ep" 0.99774998426437378;
	setAttr ".cel[63].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[64].ep" 1;
	setAttr ".cel[64].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockStrawMarquetrySunburstRadialSplitSpacing";
	rename -uid "A750798E-B743-AD8E-DC30-A3912C0CB15B";
createNode ramp -n "StockStrawMarquetrySunburstRadialSplit";
	rename -uid "66B6C3A8-8549-5536-36BA-52BF374BB41B";
	setAttr ".t" 3;
	setAttr ".in" 2;
	setAttr -s 241 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.0023749999236315489;
	setAttr ".cel[1].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[2].ep" 0.0094999996945261955;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.012500000186264515;
	setAttr ".cel[3].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[4].ep" 0.014875000342726707;
	setAttr ".cel[4].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[5].ep" 0.02199999988079071;
	setAttr ".cel[5].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[6].ep" 0.02500000037252903;
	setAttr ".cel[6].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[7].ep" 0.027374999597668648;
	setAttr ".cel[7].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[8].ep" 0.034499999135732651;
	setAttr ".cel[8].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[9].ep" 0.037500001490116119;
	setAttr ".cel[9].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[10].ep" 0.039875000715255737;
	setAttr ".cel[10].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[11].ep" 0.046999998390674591;
	setAttr ".cel[11].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[12].ep" 0.05000000074505806;
	setAttr ".cel[12].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[13].ep" 0.052374999970197678;
	setAttr ".cel[13].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[14].ep" 0.05950000137090683;
	setAttr ".cel[14].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[15].ep" 0.0625;
	setAttr ".cel[15].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[16].ep" 0.064874999225139618;
	setAttr ".cel[16].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[17].ep" 0.071999996900558472;
	setAttr ".cel[17].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[18].ep" 0.075000002980232239;
	setAttr ".cel[18].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[19].ep" 0.077375002205371857;
	setAttr ".cel[19].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[20].ep" 0.08449999988079071;
	setAttr ".cel[20].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[21].ep" 0.087499998509883881;
	setAttr ".cel[21].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[22].ep" 0.089874997735023499;
	setAttr ".cel[22].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[23].ep" 0.097000002861022949;
	setAttr ".cel[23].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[24].ep" 0.10000000149011612;
	setAttr ".cel[24].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[25].ep" 0.10237500071525574;
	setAttr ".cel[25].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[26].ep" 0.10949999839067459;
	setAttr ".cel[26].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[27].ep" 0.11249999701976776;
	setAttr ".cel[27].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[28].ep" 0.11487500369548798;
	setAttr ".cel[28].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[29].ep" 0.12200000137090683;
	setAttr ".cel[29].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[30].ep" 0.125;
	setAttr ".cel[30].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[31].ep" 0.12737500667572021;
	setAttr ".cel[31].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[32].ep" 0.13449999690055847;
	setAttr ".cel[32].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[33].ep" 0.13750000298023224;
	setAttr ".cel[33].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[34].ep" 0.13987499475479126;
	setAttr ".cel[34].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[35].ep" 0.14699999988079071;
	setAttr ".cel[35].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[36].ep" 0.15000000596046448;
	setAttr ".cel[36].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[37].ep" 0.1523749977350235;
	setAttr ".cel[37].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[38].ep" 0.15950000286102295;
	setAttr ".cel[38].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[39].ep" 0.16249999403953552;
	setAttr ".cel[39].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[40].ep" 0.16487500071525574;
	setAttr ".cel[40].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[41].ep" 0.17200000584125519;
	setAttr ".cel[41].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[42].ep" 0.17499999701976776;
	setAttr ".cel[42].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[43].ep" 0.17737500369548798;
	setAttr ".cel[43].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[44].ep" 0.18449999392032623;
	setAttr ".cel[44].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[45].ep" 0.1875;
	setAttr ".cel[45].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[46].ep" 0.18987500667572021;
	setAttr ".cel[46].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[47].ep" 0.19699999690055847;
	setAttr ".cel[47].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[48].ep" 0.20000000298023224;
	setAttr ".cel[48].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[49].ep" 0.20237499475479126;
	setAttr ".cel[49].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[50].ep" 0.20949999988079071;
	setAttr ".cel[50].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[51].ep" 0.21250000596046448;
	setAttr ".cel[51].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[52].ep" 0.2148749977350235;
	setAttr ".cel[52].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[53].ep" 0.22200000286102295;
	setAttr ".cel[53].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[54].ep" 0.22499999403953552;
	setAttr ".cel[54].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[55].ep" 0.22737500071525574;
	setAttr ".cel[55].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[56].ep" 0.23450000584125519;
	setAttr ".cel[56].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[57].ep" 0.23749999701976776;
	setAttr ".cel[57].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[58].ep" 0.23987500369548798;
	setAttr ".cel[58].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[59].ep" 0.24699999392032623;
	setAttr ".cel[59].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[60].ep" 0.25;
	setAttr ".cel[60].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[61].ep" 0.25237500667572021;
	setAttr ".cel[61].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[62].ep" 0.25949999690055847;
	setAttr ".cel[62].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[63].ep" 0.26249998807907104;
	setAttr ".cel[63].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[64].ep" 0.26487499475479126;
	setAttr ".cel[64].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[65].ep" 0.2720000147819519;
	setAttr ".cel[65].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[66].ep" 0.27500000596046448;
	setAttr ".cel[66].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[67].ep" 0.27737501263618469;
	setAttr ".cel[67].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[68].ep" 0.28450000286102295;
	setAttr ".cel[68].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[69].ep" 0.28749999403953552;
	setAttr ".cel[69].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[70].ep" 0.28987500071525574;
	setAttr ".cel[70].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[71].ep" 0.29699999094009399;
	setAttr ".cel[71].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[72].ep" 0.30000001192092896;
	setAttr ".cel[72].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[73].ep" 0.30237498879432678;
	setAttr ".cel[73].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[74].ep" 0.30950000882148743;
	setAttr ".cel[74].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[75].ep" 0.3125;
	setAttr ".cel[75].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[76].ep" 0.31487500667572021;
	setAttr ".cel[76].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[77].ep" 0.32199999690055847;
	setAttr ".cel[77].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[78].ep" 0.32499998807907104;
	setAttr ".cel[78].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[79].ep" 0.32737499475479126;
	setAttr ".cel[79].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[80].ep" 0.3345000147819519;
	setAttr ".cel[80].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[81].ep" 0.33750000596046448;
	setAttr ".cel[81].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[82].ep" 0.33987501263618469;
	setAttr ".cel[82].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[83].ep" 0.34700000286102295;
	setAttr ".cel[83].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[84].ep" 0.34999999403953552;
	setAttr ".cel[84].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[85].ep" 0.35237500071525574;
	setAttr ".cel[85].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[86].ep" 0.35949999094009399;
	setAttr ".cel[86].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[87].ep" 0.36250001192092896;
	setAttr ".cel[87].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[88].ep" 0.36487498879432678;
	setAttr ".cel[88].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[89].ep" 0.37200000882148743;
	setAttr ".cel[89].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[90].ep" 0.375;
	setAttr ".cel[90].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[91].ep" 0.37737500667572021;
	setAttr ".cel[91].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[92].ep" 0.38449999690055847;
	setAttr ".cel[92].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[93].ep" 0.38749998807907104;
	setAttr ".cel[93].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[94].ep" 0.38987499475479126;
	setAttr ".cel[94].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[95].ep" 0.3970000147819519;
	setAttr ".cel[95].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[96].ep" 0.40000000596046448;
	setAttr ".cel[96].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[97].ep" 0.40237501263618469;
	setAttr ".cel[97].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[98].ep" 0.40950000286102295;
	setAttr ".cel[98].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[99].ep" 0.41249999403953552;
	setAttr ".cel[99].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[100].ep" 0.41487500071525574;
	setAttr ".cel[100].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[101].ep" 0.42199999094009399;
	setAttr ".cel[101].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[102].ep" 0.42500001192092896;
	setAttr ".cel[102].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[103].ep" 0.42737498879432678;
	setAttr ".cel[103].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[104].ep" 0.43450000882148743;
	setAttr ".cel[104].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[105].ep" 0.4375;
	setAttr ".cel[105].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[106].ep" 0.43987500667572021;
	setAttr ".cel[106].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[107].ep" 0.44699999690055847;
	setAttr ".cel[107].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[108].ep" 0.44999998807907104;
	setAttr ".cel[108].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[109].ep" 0.45237499475479126;
	setAttr ".cel[109].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[110].ep" 0.4595000147819519;
	setAttr ".cel[110].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[111].ep" 0.46250000596046448;
	setAttr ".cel[111].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[112].ep" 0.46487501263618469;
	setAttr ".cel[112].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[113].ep" 0.47200000286102295;
	setAttr ".cel[113].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[114].ep" 0.47499999403953552;
	setAttr ".cel[114].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[115].ep" 0.47737500071525574;
	setAttr ".cel[115].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[116].ep" 0.48449999094009399;
	setAttr ".cel[116].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[117].ep" 0.48750001192092896;
	setAttr ".cel[117].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[118].ep" 0.48987498879432678;
	setAttr ".cel[118].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[119].ep" 0.49700000882148743;
	setAttr ".cel[119].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[120].ep" 0.5;
	setAttr ".cel[120].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[121].ep" 0.50237500667572021;
	setAttr ".cel[121].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[122].ep" 0.50950002670288086;
	setAttr ".cel[122].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[123].ep" 0.51249998807907104;
	setAttr ".cel[123].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[124].ep" 0.51487499475479126;
	setAttr ".cel[124].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[125].ep" 0.5220000147819519;
	setAttr ".cel[125].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[126].ep" 0.52499997615814209;
	setAttr ".cel[126].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[127].ep" 0.5273749828338623;
	setAttr ".cel[127].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[128].ep" 0.53450000286102295;
	setAttr ".cel[128].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[129].ep" 0.53750002384185791;
	setAttr ".cel[129].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[130].ep" 0.53987497091293335;
	setAttr ".cel[130].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[131].ep" 0.54699999094009399;
	setAttr ".cel[131].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[132].ep" 0.55000001192092896;
	setAttr ".cel[132].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[133].ep" 0.55237501859664917;
	setAttr ".cel[133].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[134].ep" 0.55949997901916504;
	setAttr ".cel[134].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[135].ep" 0.5625;
	setAttr ".cel[135].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[136].ep" 0.56487500667572021;
	setAttr ".cel[136].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[137].ep" 0.57200002670288086;
	setAttr ".cel[137].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[138].ep" 0.57499998807907104;
	setAttr ".cel[138].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[139].ep" 0.57737499475479126;
	setAttr ".cel[139].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[140].ep" 0.5845000147819519;
	setAttr ".cel[140].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[141].ep" 0.58749997615814209;
	setAttr ".cel[141].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[142].ep" 0.5898749828338623;
	setAttr ".cel[142].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[143].ep" 0.59700000286102295;
	setAttr ".cel[143].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[144].ep" 0.60000002384185791;
	setAttr ".cel[144].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[145].ep" 0.60237497091293335;
	setAttr ".cel[145].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[146].ep" 0.60949999094009399;
	setAttr ".cel[146].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[147].ep" 0.61250001192092896;
	setAttr ".cel[147].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[148].ep" 0.61487501859664917;
	setAttr ".cel[148].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[149].ep" 0.62199997901916504;
	setAttr ".cel[149].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[150].ep" 0.625;
	setAttr ".cel[150].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[151].ep" 0.62737500667572021;
	setAttr ".cel[151].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[152].ep" 0.63450002670288086;
	setAttr ".cel[152].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[153].ep" 0.63749998807907104;
	setAttr ".cel[153].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[154].ep" 0.63987499475479126;
	setAttr ".cel[154].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[155].ep" 0.6470000147819519;
	setAttr ".cel[155].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[156].ep" 0.64999997615814209;
	setAttr ".cel[156].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[157].ep" 0.6523749828338623;
	setAttr ".cel[157].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[158].ep" 0.65950000286102295;
	setAttr ".cel[158].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[159].ep" 0.66250002384185791;
	setAttr ".cel[159].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[160].ep" 0.66487497091293335;
	setAttr ".cel[160].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[161].ep" 0.67199999094009399;
	setAttr ".cel[161].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[162].ep" 0.67500001192092896;
	setAttr ".cel[162].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[163].ep" 0.67737501859664917;
	setAttr ".cel[163].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[164].ep" 0.68449997901916504;
	setAttr ".cel[164].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[165].ep" 0.6875;
	setAttr ".cel[165].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[166].ep" 0.68987500667572021;
	setAttr ".cel[166].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[167].ep" 0.69700002670288086;
	setAttr ".cel[167].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[168].ep" 0.69999998807907104;
	setAttr ".cel[168].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[169].ep" 0.70237499475479126;
	setAttr ".cel[169].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[170].ep" 0.7095000147819519;
	setAttr ".cel[170].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[171].ep" 0.71249997615814209;
	setAttr ".cel[171].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[172].ep" 0.7148749828338623;
	setAttr ".cel[172].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[173].ep" 0.72200000286102295;
	setAttr ".cel[173].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[174].ep" 0.72500002384185791;
	setAttr ".cel[174].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[175].ep" 0.72737497091293335;
	setAttr ".cel[175].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[176].ep" 0.73449999094009399;
	setAttr ".cel[176].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[177].ep" 0.73750001192092896;
	setAttr ".cel[177].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[178].ep" 0.73987501859664917;
	setAttr ".cel[178].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[179].ep" 0.74699997901916504;
	setAttr ".cel[179].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[180].ep" 0.75;
	setAttr ".cel[180].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[181].ep" 0.75237500667572021;
	setAttr ".cel[181].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[182].ep" 0.75950002670288086;
	setAttr ".cel[182].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[183].ep" 0.76249998807907104;
	setAttr ".cel[183].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[184].ep" 0.76487499475479126;
	setAttr ".cel[184].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[185].ep" 0.7720000147819519;
	setAttr ".cel[185].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[186].ep" 0.77499997615814209;
	setAttr ".cel[186].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[187].ep" 0.7773749828338623;
	setAttr ".cel[187].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[188].ep" 0.78450000286102295;
	setAttr ".cel[188].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[189].ep" 0.78750002384185791;
	setAttr ".cel[189].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[190].ep" 0.78987497091293335;
	setAttr ".cel[190].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[191].ep" 0.79699999094009399;
	setAttr ".cel[191].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[192].ep" 0.80000001192092896;
	setAttr ".cel[192].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[193].ep" 0.80237501859664917;
	setAttr ".cel[193].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[194].ep" 0.80949997901916504;
	setAttr ".cel[194].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[195].ep" 0.8125;
	setAttr ".cel[195].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[196].ep" 0.81487500667572021;
	setAttr ".cel[196].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[197].ep" 0.82200002670288086;
	setAttr ".cel[197].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[198].ep" 0.82499998807907104;
	setAttr ".cel[198].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[199].ep" 0.82737499475479126;
	setAttr ".cel[199].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[200].ep" 0.8345000147819519;
	setAttr ".cel[200].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[201].ep" 0.83749997615814209;
	setAttr ".cel[201].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[202].ep" 0.8398749828338623;
	setAttr ".cel[202].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[203].ep" 0.84700000286102295;
	setAttr ".cel[203].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[204].ep" 0.85000002384185791;
	setAttr ".cel[204].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[205].ep" 0.85237497091293335;
	setAttr ".cel[205].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[206].ep" 0.85949999094009399;
	setAttr ".cel[206].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[207].ep" 0.86250001192092896;
	setAttr ".cel[207].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[208].ep" 0.86487501859664917;
	setAttr ".cel[208].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[209].ep" 0.87199997901916504;
	setAttr ".cel[209].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[210].ep" 0.875;
	setAttr ".cel[210].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[211].ep" 0.87737500667572021;
	setAttr ".cel[211].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[212].ep" 0.88450002670288086;
	setAttr ".cel[212].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[213].ep" 0.88749998807907104;
	setAttr ".cel[213].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[214].ep" 0.88987499475479126;
	setAttr ".cel[214].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[215].ep" 0.8970000147819519;
	setAttr ".cel[215].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[216].ep" 0.89999997615814209;
	setAttr ".cel[216].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[217].ep" 0.9023749828338623;
	setAttr ".cel[217].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[218].ep" 0.90950000286102295;
	setAttr ".cel[218].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[219].ep" 0.91250002384185791;
	setAttr ".cel[219].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[220].ep" 0.91487497091293335;
	setAttr ".cel[220].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[221].ep" 0.92199999094009399;
	setAttr ".cel[221].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[222].ep" 0.92500001192092896;
	setAttr ".cel[222].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[223].ep" 0.92737501859664917;
	setAttr ".cel[223].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[224].ep" 0.93449997901916504;
	setAttr ".cel[224].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[225].ep" 0.9375;
	setAttr ".cel[225].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[226].ep" 0.93987500667572021;
	setAttr ".cel[226].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[227].ep" 0.94700002670288086;
	setAttr ".cel[227].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[228].ep" 0.94999998807907104;
	setAttr ".cel[228].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[229].ep" 0.95237499475479126;
	setAttr ".cel[229].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[230].ep" 0.9595000147819519;
	setAttr ".cel[230].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[231].ep" 0.96249997615814209;
	setAttr ".cel[231].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[232].ep" 0.9648749828338623;
	setAttr ".cel[232].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[233].ep" 0.97200000286102295;
	setAttr ".cel[233].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[234].ep" 0.97500002384185791;
	setAttr ".cel[234].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[235].ep" 0.97737497091293335;
	setAttr ".cel[235].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[236].ep" 0.98449999094009399;
	setAttr ".cel[236].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[237].ep" 0.98750001192092896;
	setAttr ".cel[237].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[238].ep" 0.98987501859664917;
	setAttr ".cel[238].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[239].ep" 0.99699997901916504;
	setAttr ".cel[239].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[240].ep" 1;
	setAttr ".cel[240].ec" -type "float3" 0.14 0.14 0.14 ;
createNode place2dTexture -n "StockStrawMarquetrySunburstBandSpacing";
	rename -uid "6E27DC51-5241-EB7A-011B-44B013C6E765";
createNode ramp -n "StockStrawMarquetrySunburstBand";
	rename -uid "967B42EA-2A48-4D18-119E-C6B32C0508B7";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.87999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.9100000262260437;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.93699997663497925;
	setAttr ".cel[3].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[4].ep" 0.97200000286102295;
	setAttr ".cel[4].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstFigures";
	rename -uid "F180E71D-5447-9EF5-60A1-97B456B2291C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstFigures0";
	rename -uid "8C45DD90-284C-19DD-ADB2-1C8AA55BD1C0";
	setAttr ".i2" 0.71;
createNode multDL -n "StockStrawMarquetrySunburstFigures1";
	rename -uid "E5AE1476-C540-7903-E3E2-7288C6ACE85B";
	setAttr ".i2" 0.29;
createNode blendColors -n "StockStrawMarquetrySunburstInlaid";
	rename -uid "9FBF4D42-444A-A6E9-9C1D-309A95A247B4";
createNode condition -n "StockStrawMarquetrySunburstBorder";
	rename -uid "5F4D74C4-6C41-1860-2FF3-7A9BFB06072E";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstPressed";
	rename -uid "0B42C5E1-4C41-8F76-723E-128F0EC35D9C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstPressed0";
	rename -uid "DC3BF072-FB45-AB0D-1F25-EEA36844123D";
	setAttr ".i2" 0.53;
createNode multDL -n "StockStrawMarquetrySunburstPressed1";
	rename -uid "F0352F8D-1E4F-1432-EE7B-36A44602A7D8";
	setAttr ".i2" 0.34;
createNode multDL -n "StockStrawMarquetrySunburstPressed2";
	rename -uid "8222BFE8-5F4B-3C57-9046-BE87F35295A4";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstImpression";
	rename -uid "39202C80-A044-6121-9712-F7B9083B04A7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstImpression0";
	rename -uid "AE3C8AFB-BA49-49D2-5765-81B5A6FE4C8F";
	setAttr ".i2" 0.7;
createNode multDL -n "StockStrawMarquetrySunburstImpression1";
	rename -uid "45B793AA-3C43-871B-50D9-8A96D457AAB0";
	setAttr ".i2" 0.14;
createNode multDL -n "StockStrawMarquetrySunburstImpression2";
	rename -uid "E1C8B4E5-754B-BDB3-A834-33920011ADB1";
	setAttr ".i2" 0.1;
createNode multDL -n "StockStrawMarquetrySunburstImpression3";
	rename -uid "858448D3-9A45-A783-FCD2-0E9B03AAD6A0";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstContact";
	rename -uid "7E2C11BF-834A-6906-6513-D4B9EE8A2DA3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstContact0";
	rename -uid "5AF09C7D-B741-4AAD-0226-6AAB727372F0";
	setAttr ".i2" 0.66;
createNode multDL -n "StockStrawMarquetrySunburstContact1";
	rename -uid "CB1A9599-094E-78A6-5F50-03B6DCB2E86E";
	setAttr ".i2" 0.14;
createNode multDL -n "StockStrawMarquetrySunburstContact2";
	rename -uid "28D8B8A8-2D4E-489F-08D8-6981D06F17E4";
	setAttr ".i2" 0.17;
createNode multDL -n "StockStrawMarquetrySunburstContact3";
	rename -uid "022AE855-A24A-921B-F456-5FBA3E727DB9";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockStrawMarquetrySunburstSizing";
	rename -uid "356C2D3A-464B-9AB8-1A9C-519407AF7C89";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawMarquetrySunburstSizing0";
	rename -uid "2D24A4A5-7B4F-E2BA-5B7A-BCB230E2AE97";
	setAttr ".i2" 0.56;
createNode multDL -n "StockStrawMarquetrySunburstSizing1";
	rename -uid "6B453E20-F348-6E20-B3CE-2F82915F62DE";
	setAttr ".i2" 0.23;
createNode multDL -n "StockStrawMarquetrySunburstSizing2";
	rename -uid "6F6901AE-ED45-302B-B018-47883265553B";
	setAttr ".i2" 0.13;
createNode multDL -n "StockStrawMarquetrySunburstSizing3";
	rename -uid "030E0F0D-1246-5C63-2C56-E58FC85C9819";
	setAttr ".i2" 0.08;
createNode ramp -n "StockStrawMarquetrySunburstPigment";
	rename -uid "962C6ADD-1C42-FF3A-CBE8-73B1BA7CDEBA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.054480277 0.015208514 0.0074990322 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.27467731 0.08021982 0.022173885 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.48514995 0.25818285 0.076185383 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.62396038 0.24228112 ;
createNode ramp -n "StockStrawMarquetrySunburstScatter";
	rename -uid "CA38CD40-584B-9CA3-38B9-30A03D0A0603";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
createNode ramp -n "StockStrawMarquetrySunburstSection";
	rename -uid "4C6B95C6-3C4E-31C4-89AE-BBA1DC2365F2";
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
createNode bump2d -n "StockStrawMarquetrySunburstStrike";
	rename -uid "92D2575C-F649-33F1-99EB-01A8F9B86009";
	setAttr ".bd" 0.032000001519918442;
createNode aiStandardSurface -n "StockStrawMarquetrySunburst";
	rename -uid "F12D1DC6-2646-06F2-4B7A-3495C31B30D7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.36000001430511475;
	setAttr ".coat_roughness" 0.20999999344348907;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"split polished straw, paste and thin board\", \"family\": \"box work\", \"finish\": \"pressed and veneered\", \"key\": \"StrawMarquetrySunburst\", \"name\": \"Straw marquetry sunburst\", \"profile\": {\"chartCm\": [10.0, 10.0, 0.032], \"coat\": 0.36, \"coverage\": 1.0, \"detail\": \"stem\", \"formation\": [16, 16, 0], \"palette\": [\"422115\", \"8f5029\", \"b98b4e\", \"e5cf87\"], \"repeat\": \"finite sample\", \"roughRange\": [0.21, 0.57], \"section\": \"board\", \"sheen\": 0.02, \"technique\": \"sunburst\"}, \"source\": \"\", \"structure\": \"radial inserts reversing the polished fibre about a turned centre\"}";
createNode shadingEngine -n "StockStrawMarquetrySunburstSG";
	rename -uid "2E7BF7CF-8448-5F3E-87E3-3D8509E2BBFD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "D47F1A61-4044-B298-8859-E68B6A860E41";
createNode polyPlane -n "polyPlane13";
	rename -uid "C63F3BC6-8F4F-085D-0D76-39A7A42AEEB3";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex65";
	rename -uid "F946D429-C840-A346-4BBA-65B81A20E8FB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.09 0 ;
	setAttr ".rs" 1861211029;
createNode polyMoveVertex -n "polyMoveVertex66";
	rename -uid "9442A319-7B41-E540-F755-3D86A2FD4B4B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.03 0 ;
	setAttr ".pvt" -type "float3" 0 -0.090000004 5 ;
	setAttr ".rs" 621254348;
createNode polyMoveVertex -n "polyMoveVertex67";
	rename -uid "4F9F9077-8148-CABD-712D-BFBE1EF90719";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.03 0 ;
	setAttr ".pvt" -type "float3" 0 -0.029999999 4.1666665 ;
	setAttr ".rs" 1973022672;
createNode multiplyDivide -n "StockStrawMarquetrySunburstReading";
	rename -uid "0DB0A6F6-1C45-161D-D4C7-4E845CA1EE1B";
	setAttr ".i1" -type "float3" 0.25064397 0.55243319 1 ;
createNode fractal -n "StockBrambleBoundSkepWallFormation";
	rename -uid "A161411D-594E-46AA-133C-8EA8939C4518";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBrambleBoundSkepWallFormationChart";
	rename -uid "38980D8D-C645-925C-9B02-E58AC33663C3";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 2.3930225 1.6136256 ;
createNode fractal -n "StockBrambleBoundSkepWallStriation";
	rename -uid "FEFECE56-AB43-D13D-164B-9DBEF10EE9E0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrambleBoundSkepWallStriationChart";
	rename -uid "B5D8A9DC-7042-9825-B9C1-A08D8F455818";
	setAttr ".rf" 11;
	setAttr ".re" -type "float2" 2.5704 2.5596001 ;
	setAttr ".of" -type "float2" 2.8396635 1.9147977 ;
createNode fractal -n "StockBrambleBoundSkepWallFibreTips";
	rename -uid "8E6286B8-4D4A-9555-A7B6-659BA8472BC5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrambleBoundSkepWallFibreTipsChart";
	rename -uid "26EFC79A-8E40-149C-2116-0F895C55A777";
	setAttr ".rf" 11;
	setAttr ".re" -type "float2" 133.56 120.96 ;
	setAttr ".of" -type "float2" 3.2863045 2.2159696 ;
createNode place2dTexture -n "StockBrambleBoundSkepWallGuardHairSpacing";
	rename -uid "2D2AD1F4-1F48-51B5-45BA-3582084A9708";
	setAttr ".rf" 14;
	setAttr ".re" -type "float2" 318 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockBrambleBoundSkepWallGuardHair";
	rename -uid "69A44FB2-5548-6444-6E9A-40AAA8EDCD97";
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
createNode fractal -n "StockBrambleBoundSkepWallUndercoat";
	rename -uid "C7FF43DC-9344-0DC8-8649-88ABE9154256";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBrambleBoundSkepWallUndercoatChart";
	rename -uid "3933F977-0C40-A16B-300D-81B4FB8177F6";
	setAttr ".rf" -2;
	setAttr ".re" -type "float2" 96.1632 195.9552 ;
	setAttr ".of" -type "float2" 3.7329454 2.5171416 ;
createNode plusMinusAverage -n "StockBrambleBoundSkepWallPoints";
	rename -uid "DCD14132-F94E-4549-2B1D-D884323F794E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallPoints0";
	rename -uid "CAD93567-4847-1B45-4F3C-78A270563D05";
	setAttr ".i2" 0.57;
createNode multDL -n "StockBrambleBoundSkepWallPoints1";
	rename -uid "66362CDE-DE40-7821-A920-DA9E004B400F";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockBrambleBoundSkepWallCombDirection";
	rename -uid "B3E2312F-5C4D-33C7-BC5C-7FA0228B2F53";
createNode place2dTexture -n "StockBrambleBoundSkepWallCoilSpacing";
	rename -uid "7FCAA840-4A44-48D2-DFD0-2C84703F706F";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".n" -type "float2" 0.0080000004 0.0058400002 ;
createNode ramp -n "StockBrambleBoundSkepWallCoil";
	rename -uid "D18CF1DC-474F-748C-7F40-DE88D70D4652";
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
createNode fractal -n "StockBrambleBoundSkepWallSplits";
	rename -uid "E9DB2251-D04B-FB33-9CC7-17B5AEC9FE2E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBrambleBoundSkepWallSplitsChart";
	rename -uid "1B8E7DCD-9D49-DE8D-27C9-DCAD5803092E";
	setAttr ".rf" 4;
	setAttr ".re" -type "float2" 1.3796999 14.58 ;
	setAttr ".of" -type "float2" 4.1795864 2.8183136 ;
createNode place2dTexture -n "StockBrambleBoundSkepWallBentEndsSpacing";
	rename -uid "D41EA696-F14D-3066-46ED-5DB2318B6A7D";
	setAttr ".rf" 3.0000000000000004;
	setAttr ".re" -type "float2" 1 54 ;
	setAttr ".n" -type "float2" 0.017000001 0.01241 ;
createNode ramp -n "StockBrambleBoundSkepWallBentEnds";
	rename -uid "41036800-B54B-EF03-5196-3A9F142EE6F7";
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
createNode place2dTexture -n "StockBrambleBoundSkepWallBrambleSpacing";
	rename -uid "5852E75F-3241-629F-FACB-459D68D32822";
	setAttr ".rf" 11;
	setAttr ".re" -type "float2" 7 1 ;
createNode ramp -n "StockBrambleBoundSkepWallBramble";
	rename -uid "505EAD87-C346-825A-3410-43A9A89B1920";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.3919999897480011;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.4071199893951416;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.43520000576972961;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55940002202987671;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.59719997644424438;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.60799998044967651;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockBrambleBoundSkepWallBarkSpacing";
	rename -uid "F207720B-6748-DA91-199D-CC876E1EB217";
	setAttr ".rf" 11;
	setAttr ".re" -type "float2" 28 1 ;
	setAttr ".n" -type "float2" 0.0020000001 0.0014600001 ;
createNode ramp -n "StockBrambleBoundSkepWallBark";
	rename -uid "478A9A7F-7945-9779-2380-DFB9F4F01509";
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
createNode plusMinusAverage -n "StockBrambleBoundSkepWallTie";
	rename -uid "7F5FB500-394F-9347-56F4-9E8C66574632";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallTie0";
	rename -uid "676F6093-2749-803F-085B-27855513619D";
	setAttr ".i2" 0.74;
createNode multDL -n "StockBrambleBoundSkepWallTie1";
	rename -uid "D26D317C-894F-DF1D-25D9-0B81FD38133D";
	setAttr ".i2" 0.26;
createNode plusMinusAverage -n "StockBrambleBoundSkepWallBundle";
	rename -uid "739A86DB-1347-5200-8B2B-2FAF0DAC4B48";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallBundle0";
	rename -uid "E21B9461-144C-60A6-A3CA-8B98DF086865";
	setAttr ".i2" 0.47;
createNode multDL -n "StockBrambleBoundSkepWallBundle1";
	rename -uid "A4F12EDD-AE4F-715A-0C38-D49018CDED47";
	setAttr ".i2" 0.18;
createNode multDL -n "StockBrambleBoundSkepWallBundle2";
	rename -uid "96318FFE-D841-C0F5-1AFF-349803AC7628";
	setAttr ".i2" 0.35;
createNode plusMinusAverage -n "StockBrambleBoundSkepWallWrap";
	rename -uid "C7A4C863-1546-1C5E-BDE4-CE922A856428";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallWrap0";
	rename -uid "4AA0060B-CA41-52F6-22BD-6C87D8D4C832";
	setAttr ".i2" 0.6;
createNode multDL -n "StockBrambleBoundSkepWallWrap1";
	rename -uid "35C8846B-2148-0F0F-4BDA-34BFC14AF023";
	setAttr ".i2" 0.4;
createNode blendColors -n "StockBrambleBoundSkepWallBinding";
	rename -uid "C770A858-AD47-0186-5DE3-19B5C2F9D2EA";
createNode blendColors -n "StockBrambleBoundSkepWallHold";
	rename -uid "72E73DD8-3C4A-6646-117B-E0A9815D5E82";
createNode plusMinusAverage -n "StockBrambleBoundSkepWallImpression";
	rename -uid "BD1167AA-B943-8FBD-C519-9DB361FF6A68";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallImpression0";
	rename -uid "42E18F1C-4146-8DA5-B767-E78EB1B00BB2";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBrambleBoundSkepWallImpression1";
	rename -uid "D36BAC8F-B14C-B6D9-FD67-3496FA3CAA3A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBrambleBoundSkepWallImpression2";
	rename -uid "6A5FD6F9-9B41-EAAB-C28B-1ABE53699D38";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBrambleBoundSkepWallImpression3";
	rename -uid "AD6AB2D3-5E47-F939-57C9-B88C193DA773";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBrambleBoundSkepWallContact";
	rename -uid "ED5BB3B7-544B-2EF7-B723-16BF54C9CD18";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallContact0";
	rename -uid "2155DF9A-5C4F-AE77-BC6C-BB96C8D0122E";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBrambleBoundSkepWallContact1";
	rename -uid "11829AFA-2840-71FB-71BA-5380AD79D458";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBrambleBoundSkepWallContact2";
	rename -uid "39623572-4443-12A8-0E1E-DA8C464247DE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBrambleBoundSkepWallContact3";
	rename -uid "4F4C583C-9E45-216D-1B1E-5B813A18B34C";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBrambleBoundSkepWallSizing";
	rename -uid "3E853312-8042-5647-B9CA-5CA9F34C51DC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBrambleBoundSkepWallSizing0";
	rename -uid "A3FA873B-2E48-5FA7-95F5-8AB32CC2DC52";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBrambleBoundSkepWallSizing1";
	rename -uid "0BEB972A-D94E-219E-0968-F8AF09470073";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBrambleBoundSkepWallSizing2";
	rename -uid "997B2144-0145-5E66-05CF-3885DA003CB0";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBrambleBoundSkepWallSizing3";
	rename -uid "6DC703F3-8D44-7F9D-7D33-31A09796296E";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBrambleBoundSkepWallPigment";
	rename -uid "D5423F93-894A-4021-2C2B-FABC83B64E0C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.063010015 0.023153367 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.2158605 0.08021982 0.025186859 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.46207699 0.25415209 0.066625938 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.73791039 0.50288647 0.17144111 ;
createNode ramp -n "StockBrambleBoundSkepWallScatter";
	rename -uid "0533486C-3640-AF1D-3CBD-63B078B561E2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.69499999 0.69499999 0.69499999 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode ramp -n "StockBrambleBoundSkepWallSection";
	rename -uid "352C9E67-0E41-1ECE-38DA-15B79C2A6819";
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
createNode bump2d -n "StockBrambleBoundSkepWallStrike";
	rename -uid "7B1A1556-154D-01DC-DA4D-1E8E2EF3519E";
	setAttr ".bd" 0.74000000953674316;
createNode aiStandardSurface -n "StockBrambleBoundSkepWall";
	rename -uid "E4892F75-D64F-1B6F-10DB-CA87AC237575";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.23000000417232513;
	setAttr ".sheen_roughness" 0.53649997711181641;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.037999998778104782;
	setAttr ".coat_roughness" 0.49000000953674316;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"long straw with split bramble\", \"family\": \"apiary\", \"finish\": \"hand bound\", \"key\": \"BrambleBoundSkepWall\", \"name\": \"Bramble bound skep wall\", \"profile\": {\"chartCm\": [17.0, 16.0, 0.74], \"coat\": 0.038, \"coverage\": 1.0, \"detail\": \"husk\", \"formation\": [7, 6, 11], \"palette\": [\"472a14\", \"80502c\", \"b58a49\", \"dfbc73\"], \"repeat\": \"finite sample\", \"roughRange\": [0.49, 0.9], \"section\": \"sheet\", \"sheen\": 0.23, \"technique\": \"skep\"}, \"source\": \"\", \"structure\": \"coiled bundles with oblique rounded bindings and trapped straw ends\"}";
createNode shadingEngine -n "StockBrambleBoundSkepWallSG";
	rename -uid "2227E45F-7549-01A9-65C2-8E9CB60EA0F2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "ACC3416E-BC47-DEC1-2751-F7A350FA557A";
createNode polyPlane -n "polyPlane14";
	rename -uid "141290C0-5544-3D11-0752-E98E0C0F402A";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex68";
	rename -uid "8DCD6CC6-DD4A-B2A7-95FC-74AF59471A54";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.192 0 ;
	setAttr ".rs" 688826538;
createNode polyMoveVertex -n "polyMoveVertex69";
	rename -uid "B3B5A099-FA45-A63D-D6D3-A7AB69DDD1FE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.08 0 ;
	setAttr ".pvt" -type "float3" 0 0.192 8 ;
	setAttr ".rs" 1604438245;
createNode polyMoveVertex -n "polyMoveVertex70";
	rename -uid "DDCB84F5-364E-54E4-49D5-67A82C61161D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.032 0 ;
	setAttr ".pvt" -type "float3" 0 0.079999998 6.6666665 ;
	setAttr ".rs" 1422633490;
createNode polyMoveVertex -n "polyMoveVertex71";
	rename -uid "B054644D-1547-D772-0C9C-E19AD240642F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.064 0 ;
	setAttr ".pvt" -type "float3" 0 0.032000002 5.333333 ;
	setAttr ".rs" 1704772754;
createNode polyMoveVertex -n "polyMoveVertex72";
	rename -uid "A8A6A756-0845-9351-B320-859265C1B604";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.224 0 ;
	setAttr ".pvt" -type "float3" 0 -0.064000003 -5.333334 ;
	setAttr ".rs" 2005557336;
createNode polyMoveVertex -n "polyMoveVertex73";
	rename -uid "577A2C41-9540-93B1-6BBD-97A4D46C7C87";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.56 0 ;
	setAttr ".pvt" -type "float3" 0 -0.22400001 -6.666667 ;
	setAttr ".rs" 1108242853;
createNode multiplyDivide -n "StockBrambleBoundSkepWallReading";
	rename -uid "EC122A14-F24B-9D12-7557-F89CB4541891";
	setAttr ".i1" -type "float3" 0.24124898 0.69881403 1 ;
createNode fractal -n "StockStrawBottleEnvelopeFormation";
	rename -uid "C950640F-9E49-BF4C-F784-85A05046B2FF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockStrawBottleEnvelopeFormationChart";
	rename -uid "EBFA7BA9-0A45-26E2-F7D0-409167D9FD96";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 5.3094449 3.5801823 ;
createNode fractal -n "StockStrawBottleEnvelopeStriation";
	rename -uid "A49332A7-1E4C-A00B-F090-16BA1137AC78";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockStrawBottleEnvelopeStriationChart";
	rename -uid "FA9818EF-9E4B-6B41-F646-44A46F515224";
	setAttr ".rf" -2;
	setAttr ".re" -type "float2" 11.7504 1.2798001 ;
	setAttr ".of" -type "float2" 5.7560863 3.8813543 ;
createNode fractal -n "StockStrawBottleEnvelopeFibreTips";
	rename -uid "674BE153-B247-3084-9C6A-5BB7655D2691";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockStrawBottleEnvelopeFibreTipsChart";
	rename -uid "988F1721-4547-1B5A-58E7-78B7F630100E";
	setAttr ".rf" -2;
	setAttr ".re" -type "float2" 133.56 52.919998 ;
	setAttr ".of" -type "float2" 6.2027273 4.1825261 ;
createNode place2dTexture -n "StockStrawBottleEnvelopeGuardHairSpacing";
	rename -uid "C80760C1-434C-6015-FDF6-228E4249CE8D";
	setAttr ".rf" 1;
	setAttr ".re" -type "float2" 318 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockStrawBottleEnvelopeGuardHair";
	rename -uid "FCA04D85-6241-0E0E-CDE2-02A0625A3074";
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
createNode fractal -n "StockStrawBottleEnvelopeUndercoat";
	rename -uid "80DDA812-5F4B-5E8C-5E1A-9DAA7C132E68";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockStrawBottleEnvelopeUndercoatChart";
	rename -uid "B63893C8-1745-1C65-CD6E-27A3161B95FB";
	setAttr ".rf" -14.999999999999998;
	setAttr ".re" -type "float2" 96.1632 85.7304 ;
	setAttr ".of" -type "float2" 6.6493683 4.4836984 ;
createNode plusMinusAverage -n "StockStrawBottleEnvelopePoints";
	rename -uid "E1BC4EBA-0D4F-07B9-DD28-AA90D596EBB1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockStrawBottleEnvelopePoints0";
	rename -uid "AC9BA410-7443-409A-AC9D-E497FCECBD44";
	setAttr ".i2" 0.57;
createNode multDL -n "StockStrawBottleEnvelopePoints1";
	rename -uid "06AF04C9-1C41-D5B7-0880-3BB16D701C91";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockStrawBottleEnvelopeCombDirection";
	rename -uid "7DCB7363-0E45-3247-F297-B6AA64C62613";
createNode place2dTexture -n "StockStrawBottleEnvelopeRushSpacing";
	rename -uid "B84B5E0B-EA45-1C3D-27B7-309FFD3ABDCE";
	setAttr ".rf" -2;
	setAttr ".re" -type "float2" 32 1 ;
	setAttr ".n" -type "float2" 0.0089999996 0.0065700002 ;
createNode ramp -n "StockStrawBottleEnvelopeRush";
	rename -uid "63B62B12-F64B-62BC-0A0E-2E824DF96864";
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
createNode place2dTexture -n "StockStrawBottleEnvelopeNodesSpacing";
	rename -uid "8768DE1B-C64D-EC88-3728-24B7509B233D";
	setAttr ".rf" -3.0000000000000004;
	setAttr ".re" -type "float2" 16 5.0999999 ;
	setAttr ".of" -type "float2" 0.28 0.090000004 ;
	setAttr ".n" -type "float2" 0.035999998 0.026280001 ;
createNode ramp -n "StockStrawBottleEnvelopeNodes";
	rename -uid "10CAF6ED-D049-6A98-C08B-5B941CFBC5AF";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[3].ep" 0.44800001382827759;
	setAttr ".cel[3].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.77999997 0.77999997 0.77999997 ;
	setAttr ".cel[5].ep" 0.51200002431869507;
	setAttr ".cel[5].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.14 0.14 0.14 ;
createNode plusMinusAverage -n "StockStrawBottleEnvelopeStems";
	rename -uid "37362F16-C841-1B35-644A-7B99676C6A77";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockStrawBottleEnvelopeStems0";
	rename -uid "893B2D56-FE4D-ADB1-50AC-81A4DEAA20BF";
	setAttr ".i2" 0.8;
createNode multDL -n "StockStrawBottleEnvelopeStems1";
	rename -uid "D5FF5057-704E-9116-9483-429E21EFA0CF";
	setAttr ".i2" 0.2;
createNode place2dTexture -n "StockStrawBottleEnvelopeLashingSpacing";
	rename -uid "76940FF9-1D46-EAC9-53AF-DC98C1F3BD3B";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".of" -type "float2" 0 0.046999998 ;
createNode ramp -n "StockStrawBottleEnvelopeLashing";
	rename -uid "D7ADB323-2C43-ED89-8C12-25975F82A4CC";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.46399998664855957;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.46904000639915466;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.47839999198913574;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.51980000734329224;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.53240001201629639;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.53600001335144043;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockStrawBottleEnvelopeTurnSpacing";
	rename -uid "923E5525-C348-973A-4700-AEA76ADD625A";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".of" -type "float2" 0 -0.045000002 ;
createNode ramp -n "StockStrawBottleEnvelopeTurn";
	rename -uid "6BE4175E-484E-10E7-84C5-E6BCC525B956";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.46399998664855957;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.46904000639915466;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.47839999198913574;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.51980000734329224;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.53240001201629639;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.53600001335144043;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode condition -n "StockStrawBottleEnvelopeBind";
	rename -uid "53D4216E-C14C-214E-E8DE-0EA1E9A81AC9";
	setAttr ".op" 2;
createNode place2dTexture -n "StockStrawBottleEnvelopeTwistSpacing";
	rename -uid "93FA12E3-9945-C885-183B-1F86C0CFB717";
	setAttr ".rf" 34;
	setAttr ".re" -type "float2" 64 1 ;
	setAttr ".n" -type "float2" 0.0020000001 0.0014600001 ;
createNode ramp -n "StockStrawBottleEnvelopeTwist";
	rename -uid "49EA8783-D148-0CDD-6036-A780658462B1";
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
createNode plusMinusAverage -n "StockStrawBottleEnvelopeTwine";
	rename -uid "6C58F07C-0A42-12AE-8A5F-08BC0EEDC8A6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockStrawBottleEnvelopeTwine0";
	rename -uid "5378A15E-A548-E1C2-355A-CC948CE30C3E";
	setAttr ".i2" 0.34;
createNode multDL -n "StockStrawBottleEnvelopeTwine1";
	rename -uid "88EC6485-4349-B62A-9CBC-B39E827138B9";
	setAttr ".i2" 0.66;
createNode place2dTexture -n "StockStrawBottleEnvelopePinchSpacing";
	rename -uid "AE42D0D3-0745-9E95-F0A0-B7A766AD5676";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".n" -type "float2" 0.001 0.00073000003 ;
createNode ramp -n "StockStrawBottleEnvelopePinch";
	rename -uid "9C67C20A-4540-06DA-0CA4-1EB14CDD44BA";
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
createNode ramp -n "StockStrawBottleEnvelopeNip";
	rename -uid "55C778B8-694A-A9AF-B501-78A57206016C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.73000001907348633;
	setAttr ".cel[1].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[3].ep" 0.95999997854232788;
	setAttr ".cel[3].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode multiplyDivide -n "StockStrawBottleEnvelopeCompression";
	rename -uid "40EAEE9B-A04A-83ED-1AC6-BA828DD7612C";
createNode blendColors -n "StockStrawBottleEnvelopeKnot";
	rename -uid "E71C6A87-6F43-2856-0487-39B1677F0462";
createNode condition -n "StockStrawBottleEnvelopeRope";
	rename -uid "7C7D39BC-B145-675A-E255-379971000FB3";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockStrawBottleEnvelopeImpression";
	rename -uid "540E0AE1-974B-1B12-D543-3BAA61A06731";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawBottleEnvelopeImpression0";
	rename -uid "379925FE-6145-A803-ACD9-C5B75CD987BA";
	setAttr ".i2" 0.7;
createNode multDL -n "StockStrawBottleEnvelopeImpression1";
	rename -uid "9EE7839C-A643-980C-A133-FFB8333118CF";
	setAttr ".i2" 0.14;
createNode multDL -n "StockStrawBottleEnvelopeImpression2";
	rename -uid "B815C3BD-D048-5AD4-0461-4F8D70246DA4";
	setAttr ".i2" 0.1;
createNode multDL -n "StockStrawBottleEnvelopeImpression3";
	rename -uid "9112D696-0E42-BD4A-F92C-CEA5051B5375";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockStrawBottleEnvelopeContact";
	rename -uid "802D74F2-7947-72ED-CDF3-5DBE50390725";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawBottleEnvelopeContact0";
	rename -uid "8CFF7431-934C-BB1E-ADDC-AB9679419944";
	setAttr ".i2" 0.66;
createNode multDL -n "StockStrawBottleEnvelopeContact1";
	rename -uid "3835CC00-3244-E0D4-0F34-F6863378AC99";
	setAttr ".i2" 0.14;
createNode multDL -n "StockStrawBottleEnvelopeContact2";
	rename -uid "032E76E0-9548-7B78-7390-94A58868204E";
	setAttr ".i2" 0.17;
createNode multDL -n "StockStrawBottleEnvelopeContact3";
	rename -uid "C4FDE5C1-3647-15C9-4027-789E32A9AF73";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockStrawBottleEnvelopeSizing";
	rename -uid "6AE0F8F1-0841-49D7-5BB8-75814D50AB57";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockStrawBottleEnvelopeSizing0";
	rename -uid "866EE080-794F-0725-272E-59973E30291B";
	setAttr ".i2" 0.56;
createNode multDL -n "StockStrawBottleEnvelopeSizing1";
	rename -uid "322DA46A-4744-AC56-D4AF-189A0828915E";
	setAttr ".i2" 0.23;
createNode multDL -n "StockStrawBottleEnvelopeSizing2";
	rename -uid "4B88E843-654C-63D6-7FA7-18A74A16D9DE";
	setAttr ".i2" 0.13;
createNode multDL -n "StockStrawBottleEnvelopeSizing3";
	rename -uid "63D360D9-434B-B3C0-E497-989AC384A399";
	setAttr ".i2" 0.08;
createNode ramp -n "StockStrawBottleEnvelopePigment";
	rename -uid "9789C612-CE48-B10F-727A-B3B9036D3DC6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.066625938 0.030713445 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.2158605 0.11953843 0.033104766 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.42869049 0.25818285 0.082282707 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.67244315 0.51491767 0.23074006 ;
createNode ramp -n "StockStrawBottleEnvelopeScatter";
	rename -uid "38A64373-D941-6CF6-3F4B-E69A5890EC97";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.67500001 0.67500001 0.67500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
createNode ramp -n "StockStrawBottleEnvelopeSection";
	rename -uid "51876DA9-964B-70E1-21B2-C7B8271DCC18";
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
createNode bump2d -n "StockStrawBottleEnvelopeStrike";
	rename -uid "50B96A81-B542-FB33-101F-B0B3AB23DDB5";
	setAttr ".bd" 0.37999999523162842;
createNode aiStandardSurface -n "StockStrawBottleEnvelope";
	rename -uid "0643373C-1A4A-5211-6E66-5695F44B6386";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.23999999463558197;
	setAttr ".sheen_roughness" 0.54199999570846558;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.029999999329447746;
	setAttr ".coat_roughness" 0.4699999988079071;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rush stems with twine ties\", \"family\": \"packing\", \"finish\": \"bound over a form\", \"key\": \"StrawBottleEnvelope\", \"name\": \"Straw bottle envelope\", \"profile\": {\"chartCm\": [12.0, 21.0, 0.38], \"coat\": 0.03, \"coverage\": 1.0, \"detail\": \"stem\", \"formation\": [32, 3, -2], \"palette\": [\"493118\", \"806133\", \"af8b51\", \"d6be84\"], \"repeat\": \"finite sample\", \"roughRange\": [0.47, 0.88], \"section\": \"skin\", \"sheen\": 0.24, \"technique\": \"jacket\"}, \"source\": \"\", \"structure\": \"parallel rushes compressed beneath paired tied cords\"}";
createNode shadingEngine -n "StockStrawBottleEnvelopeSG";
	rename -uid "B6D5EA54-2049-3102-6491-6C8D8D5C67BA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "10D74998-1746-9A6B-DC5A-1FAFFBF7146C";
createNode polyPlane -n "polyPlane15";
	rename -uid "EF01BE3F-1E42-3685-6CB2-43A6E41FEA09";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex74";
	rename -uid "671AD57D-0F42-D76D-150C-ACBF96FFD0B7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.882 0 ;
	setAttr ".rs" 1707312263;
createNode polyMoveVertex -n "polyMoveVertex75";
	rename -uid "C3906263-7A43-6EA9-0D46-81A657E192A2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.315 0 ;
	setAttr ".pvt" -type "float3" 0 -0.88200003 10.5 ;
	setAttr ".rs" 1737534835;
createNode polyMoveVertex -n "polyMoveVertex76";
	rename -uid "03ADFFDB-8546-238D-C7C2-03894CB87CC2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.126 0 ;
	setAttr ".pvt" -type "float3" 0 -0.315 8.75 ;
	setAttr ".rs" 660369662;
createNode polyMoveVertex -n "polyMoveVertex77";
	rename -uid "8526B47A-C249-A017-452D-05B584E25D09";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.063 0 ;
	setAttr ".pvt" -type "float3" 0 -0.126 7 ;
	setAttr ".rs" 1241195607;
createNode polyMoveVertex -n "polyMoveVertex78";
	rename -uid "2125F54F-CC4B-8DB9-CE31-57AD5EA9FF19";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.252 0 ;
	setAttr ".pvt" -type "float3" 0 -0.063000001 -7 ;
	setAttr ".rs" 693471482;
createNode polyMoveVertex -n "polyMoveVertex79";
	rename -uid "5DD897B2-B849-B092-0445-41BEA5616CF8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.567 0 ;
	setAttr ".pvt" -type "float3" 0 -0.252 -8.75 ;
	setAttr ".rs" 215084000;
createNode multiplyDivide -n "StockStrawBottleEnvelopeReading";
	rename -uid "9CDB0CAB-1D4B-DD00-CDBC-5BB0FBD6B036";
	setAttr ".i1" -type "float3" 0.58239454 0.63322043 1 ;
createNode fractal -n "StockOpenCaneSeatFormation";
	rename -uid "66371AB4-F340-C5C5-BB13-EE978E8ABEFD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockOpenCaneSeatFormationChart";
	rename -uid "67945087-944C-FE35-00EA-DFA9540A6AC7";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 1.0198472 0.68768746 ;
createNode fractal -n "StockOpenCaneSeatStriation";
	rename -uid "BB197F3A-DE47-B649-DCD0-CA8C38199851";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockOpenCaneSeatStriationChart";
	rename -uid "6B6D48F3-E641-6BC8-8EC2-5E891302DC6B";
	setAttr ".re" -type "float2" 2.2032001 2.5596001 ;
	setAttr ".of" -type "float2" 1.4664882 0.98885947 ;
createNode fractal -n "StockOpenCaneSeatFibreTips";
	rename -uid "235D2246-144E-8B3E-D00B-B1A22D8408C0";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockOpenCaneSeatFibreTipsChart";
	rename -uid "AEF8BE16-0B41-2B29-5393-5EA865054D89";
	setAttr ".re" -type "float2" 102.06 22.68 ;
	setAttr ".of" -type "float2" 1.9131292 1.2900314 ;
createNode place2dTexture -n "StockOpenCaneSeatGuardHairSpacing";
	rename -uid "4032FCEE-6240-5DA4-53BF-BB987B67C243";
	setAttr ".rf" 3.0000000000000004;
	setAttr ".re" -type "float2" 243 1 ;
	setAttr ".n" -type "float2" 0.0013 0.00094900001 ;
createNode ramp -n "StockOpenCaneSeatGuardHair";
	rename -uid "D87ABB75-5446-F51B-BED0-889845152AB5";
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
createNode fractal -n "StockOpenCaneSeatUndercoat";
	rename -uid "A3DB7EEA-6B4E-3E38-81B3-D1BDF80636DC";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockOpenCaneSeatUndercoatChart";
	rename -uid "D8886E15-264B-C6DD-D34C-B5BCC1BDE643";
	setAttr ".rf" -13;
	setAttr ".re" -type "float2" 73.4832 36.7416 ;
	setAttr ".of" -type "float2" 2.3597703 1.5912035 ;
createNode plusMinusAverage -n "StockOpenCaneSeatPoints";
	rename -uid "C2B0F874-324A-13E7-570F-DA8B5E53F726";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockOpenCaneSeatPoints0";
	rename -uid "638235C0-DE47-FEA7-3CD1-4795CC56189A";
	setAttr ".i2" 0.57;
createNode multDL -n "StockOpenCaneSeatPoints1";
	rename -uid "8B01C8D1-5942-75D8-88DA-FD94CB72DF50";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockOpenCaneSeatCombDirection";
	rename -uid "DD236A90-B64A-1BBF-7740-3D802B1F1C84";
createNode place2dTexture -n "StockOpenCaneSeatLeadSpacing";
	rename -uid "9247FF86-CD4D-01C4-9D23-7792097291B0";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".of" -type "float2" 0.083999999 0 ;
createNode ramp -n "StockOpenCaneSeatLead";
	rename -uid "F759F1B7-E54C-8F0C-44D4-4B8B01F9EA42";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.43200001120567322;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.44152000546455383;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.45919999480247498;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5374000072479248;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.56120002269744873;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.56800001859664917;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockOpenCaneSeatTrailSpacing";
	rename -uid "FF932257-8744-E136-E722-45B30EE4039D";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".of" -type "float2" -0.083999999 0 ;
createNode ramp -n "StockOpenCaneSeatTrail";
	rename -uid "0DEE1F03-C241-FEAA-2079-C98E28EB3642";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.43200001120567322;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.44152000546455383;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.45919999480247498;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5374000072479248;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.56120002269744873;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.56800001859664917;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode condition -n "StockOpenCaneSeatPairVertical";
	rename -uid "BE927B36-074B-3EDE-008C-90AE5A1FE863";
	setAttr ".op" 2;
createNode place2dTexture -n "StockOpenCaneSeatTopSpacing";
	rename -uid "797C6D46-DA47-6EAE-5C8A-DB893406E830";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".of" -type "float2" 0 0.083999999 ;
createNode ramp -n "StockOpenCaneSeatTop";
	rename -uid "E171C2D0-8A40-D55A-54A9-1FBC57D7E9AD";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.43200001120567322;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.44152000546455383;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.45919999480247498;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5374000072479248;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.56120002269744873;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.56800001859664917;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockOpenCaneSeatBottomSpacing";
	rename -uid "C2FC4948-C347-3EF4-55A7-44B209ED567E";
	setAttr ".re" -type "float2" 1 6 ;
	setAttr ".of" -type "float2" 0 -0.083999999 ;
createNode ramp -n "StockOpenCaneSeatBottom";
	rename -uid "C594E085-4949-BF7A-9172-DEA1CA66A32A";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.43200001120567322;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.44152000546455383;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.45919999480247498;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5374000072479248;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.56120002269744873;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.56800001859664917;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode condition -n "StockOpenCaneSeatPairLateral";
	rename -uid "DBFF094D-9D4F-DD57-E762-348C9C31C7D5";
	setAttr ".op" 2;
createNode place2dTexture -n "StockOpenCaneSeatCourseSpacing";
	rename -uid "2AED6333-2F49-CA83-D140-97886760EF34";
createNode ramp -n "StockOpenCaneSeatCourse";
	rename -uid "83E38C86-3A4A-F8D8-38A7-29943FB97F91";
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[2].ep" 1;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockOpenCaneSeatRiserSpacing";
	rename -uid "B51F810C-154F-8C4A-C235-91848A749F72";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockOpenCaneSeatRiser";
	rename -uid "EA4CC9B1-DD44-87F7-03E4-1CB142A85F7B";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40599998831748962;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.41916000843048096;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44359999895095825;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55169999599456787;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58459997177124023;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59399998188018799;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockOpenCaneSeatFallerSpacing";
	rename -uid "99ABA2CE-4A44-C94A-959F-C2B621F24397";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockOpenCaneSeatFaller";
	rename -uid "C8BD92C4-9248-DA96-E5AF-928FF3AC729D";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40599998831748962;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.41916000843048096;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44359999895095825;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55169999599456787;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58459997177124023;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59399998188018799;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockOpenCaneSeatAdvance";
	rename -uid "53737D67-4A4E-EF0D-962D-009027D42F48";
createNode multDL -n "StockOpenCaneSeatAdvance0";
	rename -uid "E9C850E7-A048-A313-08DC-E5B524646A5C";
	setAttr ".i2" 6;
createNode plusMinusAverage -n "StockOpenCaneSeatRetreat";
	rename -uid "DC2027E8-6348-A979-F708-28BDF661ED6D";
createNode multDL -n "StockOpenCaneSeatRetreat0";
	rename -uid "6787990D-3642-DDF9-2132-98A4F2846774";
	setAttr ".i2" -6;
createNode condition -n "StockOpenCaneSeatDiamond";
	rename -uid "E72F8926-3448-2015-E80B-C0B77309778F";
	setAttr ".op" 2;
createNode condition -n "StockOpenCaneSeatSplints";
	rename -uid "8237C93B-0A42-F60E-E676-9493F3817BF2";
	setAttr ".op" 2;
createNode condition -n "StockOpenCaneSeatSixWays";
	rename -uid "26AAD499-B749-7C24-215D-3AB08A663C6A";
	setAttr ".op" 2;
createNode place2dTexture -n "StockOpenCaneSeatStaggerLift0Spacing";
	rename -uid "870BA87D-D941-B6C0-1171-B8B353ABC597";
	setAttr ".re" -type "float2" 3 1 ;
createNode ramp -n "StockOpenCaneSeatStaggerLift0";
	rename -uid "7913888E-0646-7B90-C08C-B087E96A10B0";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockOpenCaneSeatStaggerLift1Spacing";
	rename -uid "0B1A6C62-2A41-8E27-874C-3DA0F4158291";
	setAttr ".re" -type "float2" 3 1 ;
createNode ramp -n "StockOpenCaneSeatStaggerLift1";
	rename -uid "BCC8443C-044F-E2DF-D616-78A3E83D1A3B";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockOpenCaneSeatStaggerShuttleSpacing";
	rename -uid "94889442-6346-EC66-6846-9EB754F9CF31";
	setAttr ".re" -type "float2" 1 3 ;
createNode ramp -n "StockOpenCaneSeatStaggerShuttle";
	rename -uid "4C1649CA-4B4C-AA0F-37B3-DDB4853721A8";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockOpenCaneSeatHigh";
	rename -uid "9D76B2E9-E342-83EB-AE7F-FDBFD0A95AD8";
createNode plusMinusAverage -n "StockOpenCaneSeatOver";
	rename -uid "8F884A5A-AB4E-0BEC-AA66-5B920A5F75D0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockOpenCaneSeatOver0";
	rename -uid "0FA3FA68-3547-3EC8-B998-1CAA1EBC329F";
	setAttr ".i2" 0.73;
createNode multDL -n "StockOpenCaneSeatOver1";
	rename -uid "2CBCEDB6-8642-CC04-89AF-85947095919D";
	setAttr ".i2" 0.27;
createNode plusMinusAverage -n "StockOpenCaneSeatLevel";
	rename -uid "6520D906-D947-CBD1-1CDB-00AD5B300C65";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockOpenCaneSeatLevel0";
	rename -uid "03C7A3FD-4148-0F39-185F-F58298131143";
	setAttr ".i2" 0.67;
createNode multDL -n "StockOpenCaneSeatLevel1";
	rename -uid "7CD822AC-E94E-AD2F-902E-55AF0B792511";
	setAttr ".i2" 0.33;
createNode blendColors -n "StockOpenCaneSeatRind";
	rename -uid "DD2B8E6D-AF4F-7694-59DE-BB83F871318E";
createNode condition -n "StockOpenCaneSeatRises";
	rename -uid "C919911F-2C4D-F025-89FF-B7923AB43980";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockOpenCaneSeatShine";
	rename -uid "07DCB14C-4648-A974-FA70-289FB8222F83";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockOpenCaneSeatShine0";
	rename -uid "B93A90DD-4749-67F2-875E-56A45EF1BEFB";
	setAttr ".i2" 0.62;
createNode multDL -n "StockOpenCaneSeatShine1";
	rename -uid "497EAA37-D34C-80C2-9216-4E82299D0CEA";
	setAttr ".i2" 0.38;
createNode plusMinusAverage -n "StockOpenCaneSeatImpression";
	rename -uid "1C4065A8-5D42-A9D8-2588-1D94FE63D906";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockOpenCaneSeatImpression0";
	rename -uid "757EAE73-EC4D-5A82-03E9-A793A2C37D50";
	setAttr ".i2" 0.7;
createNode multDL -n "StockOpenCaneSeatImpression1";
	rename -uid "4758E534-FC47-3184-7745-2A81144EF013";
	setAttr ".i2" 0.14;
createNode multDL -n "StockOpenCaneSeatImpression2";
	rename -uid "A0A5CF2B-5246-D539-9A22-68B4E2C98BDC";
	setAttr ".i2" 0.1;
createNode multDL -n "StockOpenCaneSeatImpression3";
	rename -uid "30497DAA-FC43-CE8D-4CAE-6A8F4A81ABA1";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockOpenCaneSeatContact";
	rename -uid "964E04C9-DE4D-C1D5-FAA9-ECA8DFDADE96";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockOpenCaneSeatContact0";
	rename -uid "BC799C0C-F841-2EA6-0828-23A4869F53F9";
	setAttr ".i2" 0.66;
createNode multDL -n "StockOpenCaneSeatContact1";
	rename -uid "3AF282EE-6C45-AF43-9E2B-658266D3DCD6";
	setAttr ".i2" 0.14;
createNode multDL -n "StockOpenCaneSeatContact2";
	rename -uid "27132E6D-674C-A0E8-6468-BDA879A3CE5C";
	setAttr ".i2" 0.17;
createNode multDL -n "StockOpenCaneSeatContact3";
	rename -uid "04A27EE0-B24F-D636-5C60-D7A5E38805B6";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockOpenCaneSeatSizing";
	rename -uid "18FADD46-164E-EFAC-8A9F-30BD45447F63";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockOpenCaneSeatSizing0";
	rename -uid "B0DDC1B0-B949-6C4A-E263-39B60CAFADF2";
	setAttr ".i2" 0.56;
createNode multDL -n "StockOpenCaneSeatSizing1";
	rename -uid "CCA5DACE-894B-351E-910C-9297556D616C";
	setAttr ".i2" 0.23;
createNode multDL -n "StockOpenCaneSeatSizing2";
	rename -uid "17BA90A3-5C4E-2336-B09B-80AFCB5B7523";
	setAttr ".i2" 0.13;
createNode multDL -n "StockOpenCaneSeatSizing3";
	rename -uid "8CED44B9-774E-5D39-DE59-72BF56047FC9";
	setAttr ".i2" 0.08;
createNode ramp -n "StockOpenCaneSeatPigment";
	rename -uid "275E1747-3C4B-AEE9-9BED-59911CE6590B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.031896032 0.013702083 0.0056053917 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.18116425 0.061246052 0.019382361 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.40724021 0.17464741 0.049706567 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.70837575 0.47353148 0.17144111 ;
createNode ramp -n "StockOpenCaneSeatScatter";
	rename -uid "007DD97B-5F43-58B4-4458-EAB1ABDA11A7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
createNode ramp -n "StockOpenCaneSeatSection";
	rename -uid "DB08390F-3843-A0E1-0616-7CAB2104BC89";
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
createNode ramp -n "StockOpenCaneSeatOpacity";
	rename -uid "9A0C602F-864D-6522-991A-7C8987952C0D";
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
createNode bump2d -n "StockOpenCaneSeatStrike";
	rename -uid "88F758D0-CC40-2DE3-F0E8-63A73F058DCF";
	setAttr ".bd" 0.1679999977350235;
createNode aiStandardSurface -n "StockOpenCaneSeat";
	rename -uid "AE21CFB9-254D-8209-02F4-B1B3C99B91DB";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.090000003576278687;
	setAttr ".sheen_roughness" 0.4595000147819519;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.28999999165534973;
	setAttr ".coat_roughness" 0.25;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"split cane\", \"family\": \"chair seating\", \"finish\": \"polished outer rind\", \"key\": \"OpenCaneSeat\", \"name\": \"Open cane seat\", \"profile\": {\"chartCm\": [9.0, 9.0, 0.168], \"coat\": 0.29, \"coverage\": 0.62, \"detail\": \"stem\", \"formation\": [6, 6, 0], \"palette\": [\"321f11\", \"764626\", \"ab743f\", \"dbb773\"], \"repeat\": \"finite sample\", \"roughRange\": [0.25, 0.69], \"section\": \"sheet\", \"sheen\": 0.09, \"technique\": \"cane\"}, \"source\": \"\", \"structure\": \"paired lengthwise and transverse splints braced on both diagonals\"}";
createNode shadingEngine -n "StockOpenCaneSeatSG";
	rename -uid "408571F8-C74C-73E9-2022-CC860FDFCBE4";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "8FEEC66E-BB4B-828D-FB0A-57B08F7B5C1C";
createNode polyPlane -n "polyPlane16";
	rename -uid "2EFE33A7-2446-338E-9F7D-A59C03327209";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex80";
	rename -uid "368EFE67-6340-152C-E168-A7B3B8D2CBE9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.108 0 ;
	setAttr ".rs" 127124064;
createNode polyMoveVertex -n "polyMoveVertex81";
	rename -uid "AE851A90-904E-9E5A-290A-51AB5E51C381";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.045 0 ;
	setAttr ".pvt" -type "float3" 0 0.108 4.5 ;
	setAttr ".rs" 1482484971;
createNode polyMoveVertex -n "polyMoveVertex82";
	rename -uid "1DEC4B0A-1C43-17BE-C2BF-8DBBB070B4C8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.018000000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 0.045000002 3.75 ;
	setAttr ".rs" 418736414;
createNode polyMoveVertex -n "polyMoveVertex83";
	rename -uid "1D738186-AF46-5544-0A5E-07BED15E1886";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.036000000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 0.017999999 3 ;
	setAttr ".rs" 930670078;
createNode polyMoveVertex -n "polyMoveVertex84";
	rename -uid "33ED5A41-AB4E-325B-6745-26BD9FE0B3CD";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.126 0 ;
	setAttr ".pvt" -type "float3" 0 -0.035999998 -3 ;
	setAttr ".rs" 1107868494;
createNode polyMoveVertex -n "polyMoveVertex85";
	rename -uid "655BA795-0D4E-5C8E-F564-68A5A9BBBF8E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.31500000000000006 0 ;
	setAttr ".pvt" -type "float3" 0 -0.126 -3.75 ;
	setAttr ".rs" 693203441;
createNode multiplyDivide -n "StockOpenCaneSeatReading";
	rename -uid "791623E6-3F49-9648-91D2-AB91DB6FF75F";
createNode fractal -n "StockCrimpedBottleWrapperFormation";
	rename -uid "24682259-834E-A4A0-6C55-6D900973B93C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockCrimpedBottleWrapperFormationChart";
	rename -uid "C53BA2E2-E24C-5D05-C5CE-4AB048C89D14";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 4.0874453 2.7561822 ;
createNode fractal -n "StockCrimpedBottleWrapperStriation";
	rename -uid "69B76587-0D4C-4C0E-1356-F4ACABFC9CE6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockCrimpedBottleWrapperStriationChart";
	rename -uid "9BC47978-E946-7BB3-C69D-2A8F81F2B61D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 24 14 ;
	setAttr ".of" -type "float2" 4.5340862 3.0573542 ;
createNode fractal -n "StockCrimpedBottleWrapperFibreTips";
	rename -uid "93D06379-AA4F-8AD5-DD79-5AB8C132C1BD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockCrimpedBottleWrapperFibreTipsChart";
	rename -uid "B989DDF7-AC4C-6B63-E1A3-6DAD1ED112CA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 276 318 ;
	setAttr ".of" -type "float2" 4.9807272 3.3585262 ;
createNode fractal -n "StockCrimpedBottleWrapperFeltSide";
	rename -uid "865BDFAF-614C-0D6F-3F8E-05B72B594708";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockCrimpedBottleWrapperFeltSideChart";
	rename -uid "8DEBFA0C-2045-6D7E-7108-DD9AE98D8550";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 188 104 ;
	setAttr ".of" -type "float2" 5.4273682 3.6596982 ;
createNode ramp -n "StockCrimpedBottleWrapperFibreEnds";
	rename -uid "E8EC9D34-224F-BAE4-1CEF-D6A58E187977";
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
createNode plusMinusAverage -n "StockCrimpedBottleWrapperShortFibre";
	rename -uid "FCC85005-1B4E-F0C7-9974-188EA2579C8E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockCrimpedBottleWrapperShortFibre0";
	rename -uid "2B7291DE-F549-98FC-C7BB-36B506D49BE5";
	setAttr ".i2" 0.51;
createNode multDL -n "StockCrimpedBottleWrapperShortFibre1";
	rename -uid "2508CFB7-5A4E-3DFE-4C31-53B58CB09D40";
	setAttr ".i2" 0.32;
createNode multDL -n "StockCrimpedBottleWrapperShortFibre2";
	rename -uid "336D475C-8547-6E7C-977F-A8BF0B9C5FE4";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockCrimpedBottleWrapperRollersSpacing";
	rename -uid "EDD69408-EE41-5937-BA12-6F94499805D3";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockCrimpedBottleWrapperRollers";
	rename -uid "A24FBBEB-A548-7C25-EE42-DEA0A99AE0E9";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.1120000034570694;
	setAttr ".cel[1].ec" -type "float3" 0.096000001 0.096000001 0.096000001 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[3].ep" 0.40000000596046448;
	setAttr ".cel[3].ec" -type "float3" 0.889 0.889 0.889 ;
	setAttr ".cel[4].ep" 0.4699999988079071;
	setAttr ".cel[4].ec" -type "float3" 0.91500002 0.91500002 0.91500002 ;
	setAttr ".cel[5].ep" 0.5899999737739563;
	setAttr ".cel[5].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[7].ep" 0.93999999761581421;
	setAttr ".cel[7].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.037 0.037 0.037 ;
createNode ramp -n "StockCrimpedBottleWrapperPressure";
	rename -uid "BE4AAF8D-8D4E-6E7C-9648-06BE629E1832";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[3].ep" 0.79000002145767212;
	setAttr ".cel[3].ec" -type "float3" 0.36000001 0.36000001 0.36000001 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.87 0.87 0.87 ;
createNode plusMinusAverage -n "StockCrimpedBottleWrapperCrest";
	rename -uid "3544B588-8B4A-7124-A95B-E0924A1390A6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockCrimpedBottleWrapperCrest0";
	rename -uid "1799A8D7-8748-8F5D-6DE5-D8948F129D15";
	setAttr ".i2" 0.51;
createNode multDL -n "StockCrimpedBottleWrapperCrest1";
	rename -uid "62B8DC5F-764A-792B-F337-AF918FBFF637";
	setAttr ".i2" 0.17;
createNode multDL -n "StockCrimpedBottleWrapperCrest2";
	rename -uid "F9383822-6849-C833-2BEC-659AA78311BD";
	setAttr ".i2" 0.32;
createNode plusMinusAverage -n "StockCrimpedBottleWrapperImpression";
	rename -uid "ADDFD3E8-6D44-394B-351B-B1B363720B14";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockCrimpedBottleWrapperImpression0";
	rename -uid "736A04A0-0A44-E172-F403-F289C9C92497";
	setAttr ".i2" 0.7;
createNode multDL -n "StockCrimpedBottleWrapperImpression1";
	rename -uid "AA602E3C-AE46-06E9-94BD-D49AFFEBD82C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockCrimpedBottleWrapperImpression2";
	rename -uid "FD7A1CBA-494B-417B-00D3-13BCA53B149F";
	setAttr ".i2" 0.1;
createNode multDL -n "StockCrimpedBottleWrapperImpression3";
	rename -uid "E31DDF78-2D4A-6645-FDC1-FA89CFD3D02E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockCrimpedBottleWrapperContact";
	rename -uid "E0E1AA34-3B41-B328-89A1-488CC82B15C5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockCrimpedBottleWrapperContact0";
	rename -uid "07AB6A48-254A-5922-6584-EB81BCF1BEE5";
	setAttr ".i2" 0.66;
createNode multDL -n "StockCrimpedBottleWrapperContact1";
	rename -uid "97541C57-B84F-E442-0DE5-71800CEC8937";
	setAttr ".i2" 0.14;
createNode multDL -n "StockCrimpedBottleWrapperContact2";
	rename -uid "17872CC8-BB40-3CB3-2D4B-289027AECFAE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockCrimpedBottleWrapperContact3";
	rename -uid "3BE3A9D1-0142-29E6-E42B-FFA12E1978CC";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockCrimpedBottleWrapperSizing";
	rename -uid "7AA20505-D742-424E-504C-BD87F83E1038";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockCrimpedBottleWrapperSizing0";
	rename -uid "E94A5B7F-6748-98BE-D0ED-E7B959AA3B2F";
	setAttr ".i2" 0.56;
createNode multDL -n "StockCrimpedBottleWrapperSizing1";
	rename -uid "DD76A096-844E-261F-95B1-DA97D13CD21B";
	setAttr ".i2" 0.23;
createNode multDL -n "StockCrimpedBottleWrapperSizing2";
	rename -uid "F1B75EE0-FB47-9D35-8724-34B7031164AD";
	setAttr ".i2" 0.13;
createNode multDL -n "StockCrimpedBottleWrapperSizing3";
	rename -uid "ED1371C9-104B-241C-92E5-F3AF2F1A145D";
	setAttr ".i2" 0.08;
createNode ramp -n "StockCrimpedBottleWrapperPigment";
	rename -uid "4715CA39-DE43-D1D0-7C91-80A09F78E605";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.084376208 0.034339808 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.23839757 0.097587347 0.033104766 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.40724021 0.23455058 0.10224173 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.60382736 0.42326766 0.25015828 ;
createNode ramp -n "StockCrimpedBottleWrapperScatter";
	rename -uid "9A162431-0242-A43C-A022-13B9A4A5DFB3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "StockCrimpedBottleWrapperSection";
	rename -uid "BC9BC8E9-1F44-8992-F881-F1BFDAD67E9C";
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
createNode bump2d -n "StockCrimpedBottleWrapperStrike";
	rename -uid "1EEC1442-8243-6D58-59F7-B590F684E4A7";
	setAttr ".bd" 0.28999999165534973;
createNode aiStandardSurface -n "StockCrimpedBottleWrapper";
	rename -uid "D0A03057-264C-A8BF-EB11-3EA9DEF4E250";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.12999999523162842;
	setAttr ".sheen_roughness" 0.48149999976158142;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.55000001192092896;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"brown rag paper\", \"family\": \"packing\", \"finish\": \"roller corrugated\", \"key\": \"CrimpedBottleWrapper\", \"name\": \"Crimped bottle wrapper\", \"profile\": {\"chartCm\": [12.0, 16.0, 0.29], \"coat\": 0.04, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [18, 9, 0], \"palette\": [\"523418\", \"865833\", \"ab855a\", \"ccae89\"], \"repeat\": \"paired placements\", \"roughRange\": [0.55, 0.87], \"section\": \"wrap\", \"sheen\": 0.13, \"technique\": \"flute\"}, \"source\": \"\", \"structure\": \"exposed folds with flattened shoulders and deep channels\"}";
createNode shadingEngine -n "StockCrimpedBottleWrapperSG";
	rename -uid "5A307DA6-784F-4673-2E03-0A892F46313B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "D15F1240-0949-F57F-2CEB-E392547BB89D";
createNode polyPlane -n "polyPlane17";
	rename -uid "F6C74A5B-BB47-37D9-A3AF-6F9EEFFEEB55";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex86";
	rename -uid "21D92E9C-644E-4BE5-E6B3-2892F9A8B9FF";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -1.28 0 ;
	setAttr ".rs" 1166601099;
createNode polyMoveVertex -n "polyMoveVertex87";
	rename -uid "9B820ADE-294E-7467-06EF-C8A74BE9C3D5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.576 0 ;
	setAttr ".pvt" -type "float3" 0 -1.28 8 ;
	setAttr ".rs" 2112903287;
createNode polyMoveVertex -n "polyMoveVertex88";
	rename -uid "28F96879-D242-F493-1778-F6BF00A2941C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.192 0 ;
	setAttr ".pvt" -type "float3" 0 -0.57599998 6.6666665 ;
	setAttr ".rs" 1315010960;
createNode polyMoveVertex -n "polyMoveVertex89";
	rename -uid "9C551622-9F42-D832-7E07-968676733E38";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.096 0 ;
	setAttr ".pvt" -type "float3" 0 -0.192 5.333333 ;
	setAttr ".rs" 14982985;
createNode polyMoveVertex -n "polyMoveVertex90";
	rename -uid "1085813B-1D48-61BE-0400-738B7DE77C9B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.288 0 ;
	setAttr ".pvt" -type "float3" 0 0.096000001 -5.333334 ;
	setAttr ".rs" 2107273118;
createNode polyMoveVertex -n "polyMoveVertex91";
	rename -uid "8525B6A4-FD4B-0AEE-2729-76A330A13DAA";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.56 0 ;
	setAttr ".pvt" -type "float3" 0 0.28799999 -6.666667 ;
	setAttr ".rs" 1131798671;
createNode multiplyDivide -n "StockCrimpedBottleWrapperReading";
	rename -uid "C1B3C4D1-E243-BBD0-8528-1BA195C9D6EB";
	setAttr ".i1" -type "float3" 0.061093595 0.67116475 1 ;
createNode fractal -n "StockRuledDaybookLeafFormation";
	rename -uid "FA2D3714-B549-18F1-8C80-B09F8C12C208";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockRuledDaybookLeafFormationChart";
	rename -uid "6092473E-CB4E-5550-FA5F-D08CDC88520A";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 3.8102906 2.5692956 ;
createNode fractal -n "StockRuledDaybookLeafStriation";
	rename -uid "E5F99D39-3F4C-8E92-1B9A-FC93419BFB7A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockRuledDaybookLeafStriationChart";
	rename -uid "46BCA17A-9D49-98E3-6659-D49165C44E48";
	setAttr ".re" -type "float2" 1.4687999 9.3851995 ;
	setAttr ".of" -type "float2" 4.2569313 2.8704677 ;
createNode fractal -n "StockRuledDaybookLeafFibreTips";
	rename -uid "6B6B9A46-8F4F-A8A6-3BB1-849E9B476E4B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockRuledDaybookLeafFibreTipsChart";
	rename -uid "4EFA87B7-144E-C982-4359-988E9085DB06";
	setAttr ".re" -type "float2" 133.56 133.56 ;
	setAttr ".of" -type "float2" 4.7035723 3.1716397 ;
createNode fractal -n "StockRuledDaybookLeafFeltSide";
	rename -uid "B524D8FE-CA45-048A-2123-0C95FF0E7DDA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockRuledDaybookLeafFeltSideChart";
	rename -uid "A0ECCD5C-104C-2E10-E266-4DA361FB0F8D";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 90.820801 44.074799 ;
	setAttr ".of" -type "float2" 5.1502137 3.4728117 ;
createNode ramp -n "StockRuledDaybookLeafFibreEnds";
	rename -uid "F3DFC89D-D042-766E-423C-68A2F229EFAF";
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
createNode plusMinusAverage -n "StockRuledDaybookLeafShortFibre";
	rename -uid "95F0FC37-294A-DAE1-C97C-72A71826342B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockRuledDaybookLeafShortFibre0";
	rename -uid "262A25EB-5240-C20B-78DF-ABAFFD960E2E";
	setAttr ".i2" 0.51;
createNode multDL -n "StockRuledDaybookLeafShortFibre1";
	rename -uid "611F2D7A-404D-5749-271B-47938A8A862B";
	setAttr ".i2" 0.32;
createNode multDL -n "StockRuledDaybookLeafShortFibre2";
	rename -uid "501CB06D-E34B-ED0A-AAB5-36AA5E940F93";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockRuledDaybookLeafBaselinesSpacing";
	rename -uid "6ADAE659-0248-9F27-D737-4F894AC5AE1D";
	setAttr ".re" -type "float2" 1 22 ;
createNode ramp -n "StockRuledDaybookLeafBaselines";
	rename -uid "05928A2D-7144-0B85-6AC3-04A8F9C65CB2";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.45500001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[2].ep" 0.48800000548362732;
	setAttr ".cel[2].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[3].ep" 0.51200002431869507;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.55000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockRuledDaybookLeafRulingPensSpacing";
	rename -uid "FBC03B50-324D-3044-CC27-57AB7A7D3B03";
createNode ramp -n "StockRuledDaybookLeafRulingPens";
	rename -uid "509E05A9-224E-4DA0-EDC7-E1BD9F881983";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 26 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.11100000143051147;
	setAttr ".cel[1].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[2].ep" 0.11299999803304672;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.11500000208616257;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.11699999868869781;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 0.125;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 0.12700000405311584;
	setAttr ".cel[6].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[7].ep" 0.1289999932050705;
	setAttr ".cel[7].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[8].ep" 0.13099999725818634;
	setAttr ".cel[8].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[9].ep" 0.68300002813339233;
	setAttr ".cel[9].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[10].ep" 0.68500000238418579;
	setAttr ".cel[10].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[11].ep" 0.68699997663497925;
	setAttr ".cel[11].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[12].ep" 0.68900001049041748;
	setAttr ".cel[12].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[13].ep" 0.79199999570846558;
	setAttr ".cel[13].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[14].ep" 0.79400002956390381;
	setAttr ".cel[14].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[15].ep" 0.79600000381469727;
	setAttr ".cel[15].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[16].ep" 0.79799997806549072;
	setAttr ".cel[16].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[17].ep" 0.89600002765655518;
	setAttr ".cel[17].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[18].ep" 0.89800000190734863;
	setAttr ".cel[18].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[19].ep" 0.89999997615814209;
	setAttr ".cel[19].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[20].ep" 0.90200001001358032;
	setAttr ".cel[20].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[21].ep" 0.9570000171661377;
	setAttr ".cel[21].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[22].ep" 0.95899999141693115;
	setAttr ".cel[22].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[23].ep" 0.96100002527236938;
	setAttr ".cel[23].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[24].ep" 0.96299999952316284;
	setAttr ".cel[24].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[25].ep" 1;
	setAttr ".cel[25].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
createNode place2dTexture -n "StockRuledDaybookLeafChaseSpacing";
	rename -uid "4886600E-3747-14DA-BC93-F99E754B9C8C";
createNode ramp -n "StockRuledDaybookLeafChase";
	rename -uid "3E1B76C6-694B-E247-7D75-9BABAF9186CE";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
	setAttr ".cel[1].ep" 0.93300002813339233;
	setAttr ".cel[1].ec" -type "float3" 0.98500001 0.98500001 0.98500001 ;
	setAttr ".cel[2].ep" 0.93699997663497925;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode ramp -n "StockRuledDaybookLeafIvory";
	rename -uid "7DB8FA5E-A94C-8646-F159-0396E17D43FE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.11999999731779099;
	setAttr ".cel[0].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[2].ep" 0.81999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
createNode ramp -n "StockRuledDaybookLeafBlue";
	rename -uid "09A9CCCD-D343-132C-664F-489A075D56A5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[1].ep" 0.37999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[2].ep" 0.68999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[3].ep" 0.82999998331069946;
	setAttr ".cel[3].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
createNode ramp -n "StockRuledDaybookLeafRed";
	rename -uid "DB4C81A1-4948-2384-8780-E18EE3BA6863";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.52999997 0.52999997 0.52999997 ;
	setAttr ".cel[2].ep" 0.52999997138977051;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.25600001 0.25600001 0.25600001 ;
createNode blendColors -n "StockRuledDaybookLeafDoubleEntry";
	rename -uid "64ABB5FD-3044-D606-C3A2-72BA15D92ED9";
createNode condition -n "StockRuledDaybookLeafRuling";
	rename -uid "95C08D18-994E-F13B-9D95-B8AF9EBC1593";
	setAttr ".op" 2;
createNode multiplyDivide -n "StockRuledDaybookLeafNib";
	rename -uid "B3CA1E56-ED4C-839D-A2FA-8FAA4B8F84FC";
createNode blendColors -n "StockRuledDaybookLeafWritingTable";
	rename -uid "563C1D74-F243-D1B5-FC09-FDBE2293C0FE";
createNode plusMinusAverage -n "StockRuledDaybookLeafFilm";
	rename -uid "2404118A-9349-A173-479D-4ABA61A30C89";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockRuledDaybookLeafFilm0";
	rename -uid "A935F5DA-A74E-B005-0F1A-088C51F85265";
	setAttr ".i2" 0.28;
createNode multDL -n "StockRuledDaybookLeafFilm1";
	rename -uid "1BF2C368-3C42-0A19-DD07-A89A6BD3ACD6";
	setAttr ".i2" 0.72;
createNode plusMinusAverage -n "StockRuledDaybookLeafImpression";
	rename -uid "661A15ED-BD41-8E9D-8FA8-68B8B19D2F89";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRuledDaybookLeafImpression0";
	rename -uid "F8661534-AE4E-CD6C-9F4D-19A3631431D4";
	setAttr ".i2" 0.7;
createNode multDL -n "StockRuledDaybookLeafImpression1";
	rename -uid "2D4D44F6-0749-0D52-FB5C-ED8515C8B54A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockRuledDaybookLeafImpression2";
	rename -uid "7A0F317D-A540-B8D5-2C3D-1BBEA27149D7";
	setAttr ".i2" 0.1;
createNode multDL -n "StockRuledDaybookLeafImpression3";
	rename -uid "F399FA1B-AF4B-97CA-C672-F99AC659BCBE";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockRuledDaybookLeafContact";
	rename -uid "04FA6BDF-2041-7E09-89C3-11A44924A228";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRuledDaybookLeafContact0";
	rename -uid "C507AF60-8349-6C2C-6179-78AFBA5A6AAC";
	setAttr ".i2" 0.66;
createNode multDL -n "StockRuledDaybookLeafContact1";
	rename -uid "C59ABFFE-3F44-3CA3-9B66-948CDAA75C7F";
	setAttr ".i2" 0.14;
createNode multDL -n "StockRuledDaybookLeafContact2";
	rename -uid "4B168860-6E41-3C7F-CAD6-7EBC1330D7F1";
	setAttr ".i2" 0.17;
createNode multDL -n "StockRuledDaybookLeafContact3";
	rename -uid "F97E5379-3A47-8F11-B675-7299A22D8F42";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockRuledDaybookLeafSizing";
	rename -uid "A6B0E448-7343-9E74-F0CC-0084615ADCEA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockRuledDaybookLeafSizing0";
	rename -uid "AF140F69-2C4A-E08E-5AF4-7189BDBC417F";
	setAttr ".i2" 0.56;
createNode multDL -n "StockRuledDaybookLeafSizing1";
	rename -uid "A4A8899F-F049-215E-FF5D-E2AAD9C95406";
	setAttr ".i2" 0.23;
createNode multDL -n "StockRuledDaybookLeafSizing2";
	rename -uid "1BE3CA1E-B048-DC1A-F0CF-95B06928BBDB";
	setAttr ".i2" 0.13;
createNode multDL -n "StockRuledDaybookLeafSizing3";
	rename -uid "6066AFE3-AE46-AD86-654B-91A101FE91CD";
	setAttr ".i2" 0.08;
createNode ramp -n "StockRuledDaybookLeafPigment";
	rename -uid "8F015262-7F48-D78A-96F5-B6B6674893AC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.030713445 0.066625938 0.14126329 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.27467731 0.05780543 0.035601314 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.66538727 0.56471151 0.36130679 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.79129791 0.67954248 0.53327638 ;
createNode ramp -n "StockRuledDaybookLeafScatter";
	rename -uid "B7FF9F2D-F844-2405-04C2-7B92DCBCAC49";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.65499997 0.65499997 0.65499997 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
createNode ramp -n "StockRuledDaybookLeafSection";
	rename -uid "745AD125-1745-DDED-F3F3-16BCE6ACBC6C";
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
createNode bump2d -n "StockRuledDaybookLeafStrike";
	rename -uid "F191DB65-1248-7C41-AC84-B5B98FAF0505";
	setAttr ".bd" 0.0040000001899898052;
createNode aiStandardSurface -n "StockRuledDaybookLeaf";
	rename -uid "4D41DA94-6845-05EF-9D96-298B95F6AE9A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 15 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 17.6 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.070000000298023224;
	setAttr ".sheen_roughness" 0.44850000739097595;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.029999999329447746;
	setAttr ".coat_roughness" 0.4699999988079071;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag paper and two ruling inks\", \"family\": \"accounting stock\", \"finish\": \"pen ruled\", \"key\": \"RuledDaybookLeaf\", \"name\": \"Ruled daybook leaf\", \"profile\": {\"chartCm\": [15.0, 17.6, 0.004], \"coat\": 0.03, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [4, 22, 0], \"palette\": [\"314969\", \"8f4435\", \"d5c6a2\", \"e6d7c1\"], \"repeat\": \"finite sample\", \"roughRange\": [0.47, 0.84], \"section\": \"sheet\", \"sheen\": 0.07, \"technique\": \"ledger\"}, \"source\": \"\", \"structure\": \"even blue rules cut by a double coloured margin and three figures columns\"}";
createNode shadingEngine -n "StockRuledDaybookLeafSG";
	rename -uid "D6B2E6EE-0A4C-39FE-31FE-F2B65F52FEC1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "04AC993C-AC45-3D9C-F9C9-768F8844FCCA";
createNode polyPlane -n "polyPlane18";
	rename -uid "F89A879D-EA42-54D2-9C57-8499028CE3E3";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex92";
	rename -uid "9EF1F9A2-924F-53A4-359C-0FA441603547";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.21120000000000003 0 ;
	setAttr ".rs" 1381342057;
createNode polyMoveVertex -n "polyMoveVertex93";
	rename -uid "D9742201-2346-8B02-C5A1-69855D3B5EF5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.088000000000000009 0 ;
	setAttr ".pvt" -type "float3" 0 0.2112 8.8000002 ;
	setAttr ".rs" 1347235172;
createNode polyMoveVertex -n "polyMoveVertex94";
	rename -uid "0629D58F-114E-20DC-D9DF-7696A32F458B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0352 0 ;
	setAttr ".pvt" -type "float3" 0 0.088 7.3333335 ;
	setAttr ".rs" 410792981;
createNode polyMoveVertex -n "polyMoveVertex95";
	rename -uid "E5A74142-5745-B499-2337-AF8D719A980B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0704 0 ;
	setAttr ".pvt" -type "float3" 0 0.0352 5.8666668 ;
	setAttr ".rs" 612474739;
createNode polyMoveVertex -n "polyMoveVertex96";
	rename -uid "0B4126FF-C94B-DAF5-686B-2EB58EC588AF";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.24640000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0704 -5.8666668 ;
	setAttr ".rs" 368650405;
createNode polyMoveVertex -n "polyMoveVertex97";
	rename -uid "FCBF6B94-474D-2140-A19D-A3A6E5F9513A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.6160000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 -0.2464 -7.333333 ;
	setAttr ".rs" 952506205;
createNode multiplyDivide -n "StockRuledDaybookLeafReading";
	rename -uid "9B87F776-FB48-6FF2-B9FA-4995C2D63D06";
	setAttr ".i1" -type "float3" 0.05065608 0.8324675 1 ;
createNode fractal -n "StockScallopedValentineLacePaperFormation";
	rename -uid "DFC00101-384B-7D4A-D70D-3F9CFFFC3199";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockScallopedValentineLacePaperFormationChart";
	rename -uid "A649AD54-4247-5150-F7B6-6B9941D87E29";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 3.696909 2.4928422 ;
createNode fractal -n "StockScallopedValentineLacePaperStriation";
	rename -uid "74148EBC-2149-2FC0-583A-C78A0FDD80F3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockScallopedValentineLacePaperStriationChart";
	rename -uid "AE35FE05-924B-FB2C-7850-0EB5622AA396";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 4.1435499 2.7940142 ;
createNode fractal -n "StockScallopedValentineLacePaperFibreTips";
	rename -uid "D5C253A2-C443-9C86-A96C-2A93C6280C3E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockScallopedValentineLacePaperFibreTipsChart";
	rename -uid "BFA88EA3-AB49-1EE9-715D-AAB98B18491E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 166 196 ;
	setAttr ".of" -type "float2" 4.5901909 3.095186 ;
createNode fractal -n "StockScallopedValentineLacePaperFeltSide";
	rename -uid "F991F1B8-FD4D-F427-7ECE-F2A60CD7302B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockScallopedValentineLacePaperFeltSideChart";
	rename -uid "AA017131-E542-810B-CF8F-9AB874A80915";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 112 66 ;
	setAttr ".of" -type "float2" 5.0368319 3.396358 ;
createNode ramp -n "StockScallopedValentineLacePaperFibreEnds";
	rename -uid "D10BE6D0-BA40-E1B0-E645-FDAAAEB72052";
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
createNode plusMinusAverage -n "StockScallopedValentineLacePaperShortFibre";
	rename -uid "C434D3A7-D84B-5290-C890-839FBE8E4125";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockScallopedValentineLacePaperShortFibre0";
	rename -uid "3A8BABCB-034F-CDAA-CE38-9187FD1D7A39";
	setAttr ".i2" 0.51;
createNode multDL -n "StockScallopedValentineLacePaperShortFibre1";
	rename -uid "6C82D41C-EF46-6348-2BF7-4A8495835D25";
	setAttr ".i2" 0.32;
createNode multDL -n "StockScallopedValentineLacePaperShortFibre2";
	rename -uid "63952BC0-524C-CC33-F4FF-F69B392D9104";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockScallopedValentineLacePaperPetalsSpacing";
	rename -uid "4C1FBEE8-7044-4750-722D-D593967CB9F7";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "StockScallopedValentineLacePaperPetals";
	rename -uid "051657BE-CA4A-E1F5-88FF-B5AB2F3E1896";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 11 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.064999998 0.064999998 0.064999998 ;
	setAttr ".cel[2].ep" 0.35199999809265137;
	setAttr ".cel[2].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[3].ep" 0.39500001072883606;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.43000000715255737;
	setAttr ".cel[4].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[6].ep" 0.62699997425079346;
	setAttr ".cel[6].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[7].ep" 0.69499999284744263;
	setAttr ".cel[7].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[8].ep" 0.74000000953674316;
	setAttr ".cel[8].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[9].ep" 0.79500001668930054;
	setAttr ".cel[9].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[10].ep" 1;
	setAttr ".cel[10].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode place2dTexture -n "StockScallopedValentineLacePaperEngravingSpacing";
	rename -uid "BD2C6FE6-5D40-DD4C-8DEA-39AAF2617B86";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "StockScallopedValentineLacePaperEngraving";
	rename -uid "907E8E51-D746-423F-4E1E-33B1DF07F5B2";
	setAttr ".t" 3;
	setAttr ".in" 2;
	setAttr -s 41 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.02500000037252903;
	setAttr ".cel[1].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[2].ep" 0.05000000074505806;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.082000002264976501;
	setAttr ".cel[3].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[4].ep" 0.10000000149011612;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 0.125;
	setAttr ".cel[5].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[6].ep" 0.15000000596046448;
	setAttr ".cel[6].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[7].ep" 0.18199999630451202;
	setAttr ".cel[7].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[8].ep" 0.20000000298023224;
	setAttr ".cel[8].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[9].ep" 0.22499999403953552;
	setAttr ".cel[9].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[10].ep" 0.25;
	setAttr ".cel[10].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[11].ep" 0.28200000524520874;
	setAttr ".cel[11].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[12].ep" 0.30000001192092896;
	setAttr ".cel[12].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[13].ep" 0.32499998807907104;
	setAttr ".cel[13].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[14].ep" 0.34999999403953552;
	setAttr ".cel[14].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[15].ep" 0.38199999928474426;
	setAttr ".cel[15].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[16].ep" 0.40000000596046448;
	setAttr ".cel[16].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[17].ep" 0.42500001192092896;
	setAttr ".cel[17].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[18].ep" 0.44999998807907104;
	setAttr ".cel[18].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[19].ep" 0.48199999332427979;
	setAttr ".cel[19].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[20].ep" 0.5;
	setAttr ".cel[20].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[21].ep" 0.52499997615814209;
	setAttr ".cel[21].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[22].ep" 0.55000001192092896;
	setAttr ".cel[22].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[23].ep" 0.5820000171661377;
	setAttr ".cel[23].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[24].ep" 0.60000002384185791;
	setAttr ".cel[24].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[25].ep" 0.625;
	setAttr ".cel[25].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[26].ep" 0.64999997615814209;
	setAttr ".cel[26].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[27].ep" 0.68199998140335083;
	setAttr ".cel[27].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[28].ep" 0.69999998807907104;
	setAttr ".cel[28].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[29].ep" 0.72500002384185791;
	setAttr ".cel[29].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[30].ep" 0.75;
	setAttr ".cel[30].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[31].ep" 0.78200000524520874;
	setAttr ".cel[31].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[32].ep" 0.80000001192092896;
	setAttr ".cel[32].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[33].ep" 0.82499998807907104;
	setAttr ".cel[33].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[34].ep" 0.85000002384185791;
	setAttr ".cel[34].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[35].ep" 0.88200002908706665;
	setAttr ".cel[35].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[36].ep" 0.89999997615814209;
	setAttr ".cel[36].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[37].ep" 0.92500001192092896;
	setAttr ".cel[37].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[38].ep" 0.94999998807907104;
	setAttr ".cel[38].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[39].ep" 0.98199999332427979;
	setAttr ".cel[39].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[40].ep" 1;
	setAttr ".cel[40].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockScallopedValentineLacePaperVeinStopSpacing";
	rename -uid "3818B8F8-B94A-5A20-A412-57968982C6F3";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "StockScallopedValentineLacePaperVeinStop";
	rename -uid "19B126F3-B842-9DFD-0D17-B8AF28B55AA4";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.67599999904632568;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.85000002384185791;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode multiplyDivide -n "StockScallopedValentineLacePaperVeins";
	rename -uid "9125AE2B-B14B-D218-CF10-2F8CB166809B";
createNode place2dTexture -n "StockScallopedValentineLacePaperTapeSpacing";
	rename -uid "526E485B-EA44-2AAF-D735-4BA4C5FC23C2";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockScallopedValentineLacePaperTape";
	rename -uid "F496126F-C04A-DF7F-A0BA-F58F93FC3E5F";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.37200000882148743;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.38991999626159668;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.42320001125335693;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.57039999961853027;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.6151999831199646;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.62800002098083496;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockScallopedValentineLacePaperBorderSpacing";
	rename -uid "867BDF25-D64B-4162-FAF4-8AA9E6FCDC0C";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0 0.5 ;
createNode ramp -n "StockScallopedValentineLacePaperBorder";
	rename -uid "80D727FD-684D-A1D3-3380-3894033022EA";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.38299998641014099;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.39937999844551086;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.42980000376701355;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.56435000896453857;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.60530000925064087;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.61699998378753662;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode condition -n "StockScallopedValentineLacePaperBanding";
	rename -uid "219E7430-FB4A-5F38-8781-21A3BAFE9D43";
	setAttr ".op" 2;
createNode place2dTexture -n "StockScallopedValentineLacePaperEyeletsSpacing";
	rename -uid "282FD470-A043-B00C-87D7-829AA7132965";
	setAttr ".re" -type "float2" 16 2 ;
	setAttr ".of" -type "float2" 0 0.5 ;
createNode ramp -n "StockScallopedValentineLacePaperEyelets";
	rename -uid "96745651-314B-CAC6-2C51-D09596C6CE6C";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93800002 0.93800002 0.93800002 ;
	setAttr ".cel[1].ep" 0.14399999380111694;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.20200000703334808;
	setAttr ".cel[2].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[3].ep" 0.95099997520446777;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode place2dTexture -n "StockScallopedValentineLacePaperTieSpacing";
	rename -uid "968B22B1-224A-8516-0F0E-C28C23C99464";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockScallopedValentineLacePaperTie";
	rename -uid "DBBB8D0B-9142-1027-8CE9-789116F3787F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.44299998879432678;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.45098000764846802;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.46579998731613159;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.53135001659393311;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.55129998922348022;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.55699998140335083;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode condition -n "StockScallopedValentineLacePaperLinks";
	rename -uid "58560B95-B948-2D31-6A16-E8BA35F7327B";
	setAttr ".op" 2;
createNode condition -n "StockScallopedValentineLacePaperScallops";
	rename -uid "5C074A75-904D-1B13-6566-41B2FA208B34";
	setAttr ".op" 2;
createNode condition -n "StockScallopedValentineLacePaperCut";
	rename -uid "A46D7702-094F-32B4-78A2-94A2C3E1A771";
	setAttr ".op" 2;
createNode ramp -n "StockScallopedValentineLacePaperPunchOut";
	rename -uid "E6029D11-0A4E-ECA9-7C6B-F5929FFEFC58";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.054999999701976776;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.87999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
createNode ramp -n "StockScallopedValentineLacePaperHole";
	rename -uid "D97D875F-1446-C57B-AA8E-83AF06C5C187";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[3].ep" 0.93999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode multiplyDivide -n "StockScallopedValentineLacePaperCutOut";
	rename -uid "2BD9D3B8-FE46-4B29-B241-0E850E7A5534";
createNode plusMinusAverage -n "StockScallopedValentineLacePaperPetalFace";
	rename -uid "C77B2312-D54D-8FF0-98D5-CBB932B60F14";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockScallopedValentineLacePaperPetalFace0";
	rename -uid "088B7729-AB40-6A4F-013D-3390FE48D39C";
	setAttr ".i2" 0.64;
createNode multDL -n "StockScallopedValentineLacePaperPetalFace1";
	rename -uid "9CAF068B-3E44-6006-68E3-C196BB312DB4";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "StockScallopedValentineLacePaperImpression";
	rename -uid "A75443B6-2249-7039-D58C-D4B2676CEAED";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockScallopedValentineLacePaperImpression0";
	rename -uid "486E9BE7-254B-21D7-2E3A-579E432025FE";
	setAttr ".i2" 0.7;
createNode multDL -n "StockScallopedValentineLacePaperImpression1";
	rename -uid "527EC402-2E4B-B974-8D8D-46A4C4BB8414";
	setAttr ".i2" 0.14;
createNode multDL -n "StockScallopedValentineLacePaperImpression2";
	rename -uid "CE9FDDAC-BF4F-082E-40C9-EEA262959CAA";
	setAttr ".i2" 0.1;
createNode multDL -n "StockScallopedValentineLacePaperImpression3";
	rename -uid "548C6882-4E4C-382B-7D58-4B8DC7C5F1F9";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockScallopedValentineLacePaperContact";
	rename -uid "F97C8DFA-C149-90AF-C2C0-238E9128AC9A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockScallopedValentineLacePaperContact0";
	rename -uid "74111361-C54A-ADF4-E497-3A9AAFE2D18E";
	setAttr ".i2" 0.66;
createNode multDL -n "StockScallopedValentineLacePaperContact1";
	rename -uid "35F643A3-B743-00DE-240A-C89B9FFAC2A8";
	setAttr ".i2" 0.14;
createNode multDL -n "StockScallopedValentineLacePaperContact2";
	rename -uid "D2E3219D-7544-DB3F-5DBE-D3A3EEE6101D";
	setAttr ".i2" 0.17;
createNode multDL -n "StockScallopedValentineLacePaperContact3";
	rename -uid "E7A28E3B-DF45-E39C-4FF6-308865E308F3";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockScallopedValentineLacePaperSizing";
	rename -uid "B0552A60-014D-F486-CBA1-DD99312D5ACA";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockScallopedValentineLacePaperSizing0";
	rename -uid "6A638FA8-BD4F-B5BA-D4C6-51BED5B1FEED";
	setAttr ".i2" 0.56;
createNode multDL -n "StockScallopedValentineLacePaperSizing1";
	rename -uid "B0958FEC-A34D-CDA3-F2D8-03891C21CA62";
	setAttr ".i2" 0.23;
createNode multDL -n "StockScallopedValentineLacePaperSizing2";
	rename -uid "588670F0-0F4E-3D09-DB85-D3B9246F0F29";
	setAttr ".i2" 0.13;
createNode multDL -n "StockScallopedValentineLacePaperSizing3";
	rename -uid "418B771F-2947-026A-0290-D9B7041A9CE8";
	setAttr ".i2" 0.08;
createNode ramp -n "StockScallopedValentineLacePaperPigment";
	rename -uid "DDD99248-8B4A-EDF2-41B6-BEB2DE68F4EB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.17464741 0.093058966 0.051269457 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.40197778 0.23839757 0.10702311 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.62396038 0.50888133 0.30498731 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.8307699 0.69387174 0.49693298 ;
createNode ramp -n "StockScallopedValentineLacePaperScatter";
	rename -uid "9D765390-7549-9F4C-5069-75BA22DF190B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
createNode ramp -n "StockScallopedValentineLacePaperSection";
	rename -uid "4C99EF65-D34C-6005-209D-459061B8C907";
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
createNode ramp -n "StockScallopedValentineLacePaperOpacity";
	rename -uid "5CA952C8-0243-28BE-D7BB-8080341CF6F0";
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
createNode bump2d -n "StockScallopedValentineLacePaperStrike";
	rename -uid "2FD29E62-FC4B-40AF-0D54-BDAE502626EA";
	setAttr ".bd" 0.054000001400709152;
createNode aiStandardSurface -n "StockScallopedValentineLacePaper";
	rename -uid "BF457BEB-9644-A263-F0AC-E7B722AA74C7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.4 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 4.8 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.10000000149011612;
	setAttr ".sheen_roughness" 0.46500000357627869;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.12999999523162842;
	setAttr ".coat_roughness" 0.43000000715255737;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"sized cream paper\", \"family\": \"fancy stationery\", \"finish\": \"blind embossed\", \"key\": \"ScallopedValentineLacePaper\", \"name\": \"Scalloped valentine lace paper\", \"profile\": {\"chartCm\": [6.4, 4.8, 0.054], \"coat\": 0.13, \"coverage\": 0.74, \"detail\": \"card\", \"formation\": [4, 2, 0], \"palette\": [\"745640\", \"aa865c\", \"cfbd96\", \"ebd9bb\"], \"repeat\": \"paired placements\", \"roughRange\": [0.43, 0.86], \"section\": \"panel\", \"sheen\": 0.1, \"technique\": \"valentine\"}, \"source\": \"\", \"structure\": \"pierced scalloped band with veined lobes and a string of eyelets\"}";
createNode shadingEngine -n "StockScallopedValentineLacePaperSG";
	rename -uid "6B70C128-5D47-5F0C-D090-D8B467A94A8C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "78FA24E4-6F42-45C5-4ADF-9C9E2567859A";
createNode polyPlane -n "polyPlane19";
	rename -uid "BA3C1BD1-9243-0C09-0B03-B7B66DFBB47B";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex98";
	rename -uid "F6219EB2-7349-D3D1-8318-12B2A5AAD361";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.10559999999999999 0 ;
	setAttr ".rs" 1994523980;
createNode polyMoveVertex -n "polyMoveVertex99";
	rename -uid "385ABD23-A94B-C948-A664-D1A7E78C613C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.043199999999999995 0 ;
	setAttr ".pvt" -type "float3" 2.3841858e-07 -0.1056 2.4000001 ;
	setAttr ".rs" 309481871;
createNode polyMoveVertex -n "polyMoveVertex100";
	rename -uid "76190DE7-5F4A-4D06-0F3D-2695CA2D63C5";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0096 0 ;
	setAttr ".pvt" -type "float3" 2.3841858e-07 -0.043200001 2 ;
	setAttr ".rs" 853345178;
createNode polyMoveVertex -n "polyMoveVertex101";
	rename -uid "B994C1F9-854E-3313-EE83-7699DD4E2A48";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.024 0 ;
	setAttr ".pvt" -type "float3" 2.3841858e-07 0.0096000005 -2 ;
	setAttr ".rs" 1873592509;
createNode multiplyDivide -n "StockScallopedValentineLacePaperReading";
	rename -uid "1164AC70-0147-9D8B-5D15-7D88F5666FF5";
createNode fractal -n "StockDutchGiltBrocadePaperFormation";
	rename -uid "1CE73F37-7C4B-9D56-A222-A5A83C49150A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockDutchGiltBrocadePaperFormationChart";
	rename -uid "C37602DD-4F47-F1EF-B0C5-39B03BACFEAA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.051342 0.70892459 ;
createNode fractal -n "StockDutchGiltBrocadePaperStriation";
	rename -uid "FE7764BB-DE45-E86C-7D13-A78D7A1D9350";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockDutchGiltBrocadePaperStriationChart";
	rename -uid "CB72D196-3146-C8AA-ECD7-7FA4704C1A13";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 1.497983 1.0100965 ;
createNode fractal -n "StockDutchGiltBrocadePaperFibreTips";
	rename -uid "ED067F79-4A4D-F762-32EE-10B71E590FCA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockDutchGiltBrocadePaperFibreTipsChart";
	rename -uid "066CFCE0-5548-47E4-6C81-AFA9FA962272";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 1.9446241 1.3112686 ;
createNode fractal -n "StockDutchGiltBrocadePaperCrushedDust";
	rename -uid "0A233C44-974A-49D4-06CA-AB8EE4FE13A2";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockDutchGiltBrocadePaperCrushedDustChart";
	rename -uid "84842473-A54D-012D-0CEE-06BF732821F6";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 2.3912649 1.6124406 ;
createNode ramp -n "StockDutchGiltBrocadePaperMineralEdges";
	rename -uid "D4741988-D440-A5EB-0D96-828DC691B1BA";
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
createNode blendColors -n "StockDutchGiltBrocadePaperFines";
	rename -uid "2E429643-194F-7AB5-23D8-3AB55D8F9934";
createNode place2dTexture -n "StockDutchGiltBrocadePaperMidribSpacing";
	rename -uid "B17479A7-E94E-D804-3554-C592D6090B80";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockDutchGiltBrocadePaperMidrib";
	rename -uid "91A051C2-F64B-B435-B999-B9AB538443BB";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.46500000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.46990001201629639;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.47900000214576721;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.51924997568130493;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.53149998188018799;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.5350000262260437;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockDutchGiltBrocadePaperLineSpacing";
	rename -uid "B4493A10-5248-916B-4F47-8792B8322587";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockDutchGiltBrocadePaperLine";
	rename -uid "C484AE41-3A47-275B-EFA1-20BA43D6ABD6";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 10 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.074000001 0.074000001 0.074000001 ;
	setAttr ".cel[1].ep" 0.43299999833106995;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.460999995470047;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[4].ep" 0.48500001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.51999998092651367;
	setAttr ".cel[5].ec" -type "float3" 0.063000001 0.063000001 0.063000001 ;
	setAttr ".cel[6].ep" 0.53700000047683716;
	setAttr ".cel[6].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[7].ep" 0.55000001192092896;
	setAttr ".cel[7].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[8].ep" 0.56000000238418579;
	setAttr ".cel[8].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[9].ep" 1;
	setAttr ".cel[9].ec" -type "float3" 0.074000001 0.074000001 0.074000001 ;
createNode place2dTexture -n "StockDutchGiltBrocadePaperRiseSpacing";
	rename -uid "04D7ECB3-3741-822D-E8D5-12898C2F4E31";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockDutchGiltBrocadePaperRise";
	rename -uid "720FEEA2-4B46-4C57-C6F5-C4978DEC9E1C";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[2].ep" 0.37000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.25099999 0.25099999 0.25099999 ;
	setAttr ".cel[4].ep" 0.6380000114440918;
	setAttr ".cel[4].ec" -type "float3" 0.34299999 0.34299999 0.34299999 ;
	setAttr ".cel[5].ep" 0.85699999332427979;
	setAttr ".cel[5].ec" -type "float3" 0.36899999 0.36899999 0.36899999 ;
	setAttr ".cel[6].ep" 0.95399999618530273;
	setAttr ".cel[6].ec" -type "float3" 0.35800001 0.35800001 0.35800001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
createNode place2dTexture -n "StockDutchGiltBrocadePaperTaperSpacing";
	rename -uid "89E398A9-2E4F-E267-DA62-D48494FFC091";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockDutchGiltBrocadePaperTaper";
	rename -uid "FE6A7EDC-5F4C-D902-D204-A6B9B4FDA7DE";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.093000002205371857;
	setAttr ".cel[1].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 0.7279999852180481;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.8190000057220459;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.875;
	setAttr ".cel[6].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.022 0.022 0.022 ;
createNode place2dTexture -n "StockDutchGiltBrocadePaperDawnSpacing";
	rename -uid "E7847968-164D-D74A-FB1E-CA853C629FAE";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockDutchGiltBrocadePaperDawn";
	rename -uid "A6BF576B-F64E-356E-E17F-708AA76162B6";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40700000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.42002001404762268;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44420000910758972;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55115002393722534;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58370000123977661;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59299999475479126;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperDawnArc";
	rename -uid "E03D8857-B54A-4117-5D42-F2AEE352FB54";
createNode multDL -n "StockDutchGiltBrocadePaperDawnArc0";
	rename -uid "B671D548-B84C-04F0-8894-8BAB75C990C3";
	setAttr ".i2" 1;
createNode place2dTexture -n "StockDutchGiltBrocadePaperDuskSpacing";
	rename -uid "0001303D-BC4D-79C8-3204-0F867E440F42";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockDutchGiltBrocadePaperDusk";
	rename -uid "4EEE10E1-9C44-290F-05D6-03883BBA4A85";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40700000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.42002001404762268;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44420000910758972;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55115002393722534;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58370000123977661;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59299999475479126;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperDuskArc";
	rename -uid "BB6FA2AC-1841-0472-5BD9-EFBB65B2FB33";
createNode multDL -n "StockDutchGiltBrocadePaperDuskArc0";
	rename -uid "314E3ABA-974D-776E-1AAF-EAB9D5B80F33";
	setAttr ".i2" -1;
createNode condition -n "StockDutchGiltBrocadePaperPlume";
	rename -uid "B9102D94-8846-3388-69B4-7280414BD4A9";
	setAttr ".op" 2;
createNode multiplyDivide -n "StockDutchGiltBrocadePaperFork";
	rename -uid "DE988E96-4740-6569-D52A-2DAC24198A57";
createNode condition -n "StockDutchGiltBrocadePaperStalk";
	rename -uid "A4F4CFE7-9A46-4041-7F9F-09BBD474C86D";
	setAttr ".op" 2;
createNode condition -n "StockDutchGiltBrocadePaperLeaves";
	rename -uid "335DB3B3-F04A-9FCA-0465-D7BD4399062C";
	setAttr ".op" 2;
createNode place2dTexture -n "StockDutchGiltBrocadePaperDivisionSpacing";
	rename -uid "4A961982-D149-1FA4-9CBF-83A1BEC713F3";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0 0.5 ;
createNode ramp -n "StockDutchGiltBrocadePaperDivision";
	rename -uid "9AB2B634-E54B-C33D-A15A-96AD4E9499EA";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.4779999852180481;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.48107999563217163;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.48679998517036438;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5120999813079834;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.51980000734329224;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.5220000147819519;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockDutchGiltBrocadePaperClusterSpacing";
	rename -uid "E20368E9-5345-6008-8489-86A3DDE129B3";
	setAttr ".re" -type "float2" 4 4 ;
createNode ramp -n "StockDutchGiltBrocadePaperCluster";
	rename -uid "C5CC244F-4849-518C-E652-2DAA802E997D";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.14000000059604645;
	setAttr ".cel[2].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[3].ep" 0.18500000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 0.27000001072883606;
	setAttr ".cel[4].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode condition -n "StockDutchGiltBrocadePaperDots";
	rename -uid "61106191-C548-AC7A-F773-72AEB42A0DFF";
	setAttr ".op" 2;
createNode condition -n "StockDutchGiltBrocadePaperHeel";
	rename -uid "73B50B07-014F-2986-29D6-7EB39CB50874";
	setAttr ".op" 2;
createNode ramp -n "StockDutchGiltBrocadePaperGold";
	rename -uid "A4176536-A242-59CE-53BF-F4B21F30FC95";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.54000002145767212;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode ramp -n "StockDutchGiltBrocadePaperDent";
	rename -uid "80D2CD30-A340-52B8-EC8B-36B68BE3EEC9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[3].ep" 0.80000001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.105 0.105 0.105 ;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperLeafPolish";
	rename -uid "5EB06B43-004A-4481-F5EE-2A8B9369A914";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockDutchGiltBrocadePaperLeafPolish0";
	rename -uid "B8DEAC58-B747-39C9-5BB4-D4BEC30EB3DE";
	setAttr ".i2" 0.78;
createNode multDL -n "StockDutchGiltBrocadePaperLeafPolish1";
	rename -uid "32844266-AA4A-05E0-1578-A8B467DCF15C";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperImpression";
	rename -uid "01F3EF5E-1741-7060-E53B-4E8B6C684CB6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockDutchGiltBrocadePaperImpression0";
	rename -uid "BEB306DE-604E-D1A8-F0DC-BFB8D2D43435";
	setAttr ".i2" 0.7;
createNode multDL -n "StockDutchGiltBrocadePaperImpression1";
	rename -uid "7CA70BCB-FE41-75CF-EEB9-9D83728FCC5C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockDutchGiltBrocadePaperImpression2";
	rename -uid "BD1989B8-C842-BE10-F70C-48B689556557";
	setAttr ".i2" 0.1;
createNode multDL -n "StockDutchGiltBrocadePaperImpression3";
	rename -uid "CF55B73D-CA4D-CB62-5B5E-5AB4489E8569";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperContact";
	rename -uid "210B1837-F246-A31D-7F51-4E85C8F703B9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockDutchGiltBrocadePaperContact0";
	rename -uid "246B0742-AD4B-66AB-3CF6-26A9FC302291";
	setAttr ".i2" 0.66;
createNode multDL -n "StockDutchGiltBrocadePaperContact1";
	rename -uid "A244BDD0-F444-113E-83DD-B29D0373C30F";
	setAttr ".i2" 0.14;
createNode multDL -n "StockDutchGiltBrocadePaperContact2";
	rename -uid "A61392E8-0E4A-E5BF-4636-F8B0AE5D1C94";
	setAttr ".i2" 0.17;
createNode multDL -n "StockDutchGiltBrocadePaperContact3";
	rename -uid "29F95648-1448-F388-6323-B4A5A82C365E";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockDutchGiltBrocadePaperSizing";
	rename -uid "87617BF8-654B-CF76-327D-55A2C0D1F2AB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockDutchGiltBrocadePaperSizing0";
	rename -uid "8F9B80E8-5D46-C376-5A0A-53B1944FECA0";
	setAttr ".i2" 0.56;
createNode multDL -n "StockDutchGiltBrocadePaperSizing1";
	rename -uid "06FD2119-7447-5704-7BF1-4D886DC342D8";
	setAttr ".i2" 0.23;
createNode multDL -n "StockDutchGiltBrocadePaperSizing2";
	rename -uid "6B6A7F06-DC47-2CC7-948B-ADAF19D37CD5";
	setAttr ".i2" 0.13;
createNode multDL -n "StockDutchGiltBrocadePaperSizing3";
	rename -uid "42102AD7-674E-0407-3139-C7A407242C75";
	setAttr ".i2" 0.08;
createNode ramp -n "StockDutchGiltBrocadePaperPigment";
	rename -uid "F28DE8C5-944C-0060-96BD-8F88D1FDE45A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.0097212177 0.010329823 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.088655584 0.017641954 0.015208514 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.3712377 0.14995979 0.027320892 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.55834037 0.17788842 ;
createNode ramp -n "StockDutchGiltBrocadePaperScatter";
	rename -uid "31CC67D4-0849-2A5D-FCDE-608EF8C5C6BF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode ramp -n "StockDutchGiltBrocadePaperSection";
	rename -uid "54257501-184A-E025-D750-C4A839D65431";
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
createNode bump2d -n "StockDutchGiltBrocadePaperStrike";
	rename -uid "2565F63C-2B4C-3C75-5FC6-0BB45D6AEE8C";
	setAttr ".bd" 0.016000000759959221;
createNode aiStandardSurface -n "StockDutchGiltBrocadePaper";
	rename -uid "4D017E28-754D-012D-8B76-E6A0F8624D05";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.016000000759959221;
	setAttr ".sheen_roughness" 0.4187999963760376;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.44999998807907104;
	setAttr ".coat_roughness" 0.18000000715255737;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"dyed paper, adhesive and metal leaf\", \"family\": \"decorated papers\", \"finish\": \"heated impression\", \"key\": \"DutchGiltBrocadePaper\", \"name\": \"Dutch gilt brocade paper\", \"profile\": {\"chartCm\": [13.0, 16.0, 0.016], \"coat\": 0.45, \"coverage\": 1.0, \"detail\": \"foil\", \"formation\": [2, 2, 0], \"palette\": [\"21191a\", \"542421\", \"a46c2e\", \"e5c575\"], \"repeat\": \"paired placements\", \"roughRange\": [0.18, 0.67], \"section\": \"panel\", \"sheen\": 0.016, \"technique\": \"brocade\"}, \"source\": \"\", \"structure\": \"stamped opposing palmettes around an incised spine\"}";
createNode shadingEngine -n "StockDutchGiltBrocadePaperSG";
	rename -uid "27BD2CE5-3A4F-627B-82AB-7B90012002F6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "E17C6861-714E-099D-EE73-5E8B75FC4FAF";
createNode polyPlane -n "polyPlane20";
	rename -uid "D0E6E994-954C-7D29-3345-99B76D1BD51F";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex102";
	rename -uid "438F0838-DC43-9747-95CF-F095277639B0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.352 0 ;
	setAttr ".rs" 420694461;
createNode polyMoveVertex -n "polyMoveVertex103";
	rename -uid "72DE0C5D-CE4C-F4CB-1058-A28F89E36455";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.144 0 ;
	setAttr ".pvt" -type "float3" 0 -0.352 8 ;
	setAttr ".rs" 1623686414;
createNode polyMoveVertex -n "polyMoveVertex104";
	rename -uid "7DC06DFD-3C4A-CBE6-CE40-74BD6629F2DF";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.032 0 ;
	setAttr ".pvt" -type "float3" 0 -0.14399999 6.6666665 ;
	setAttr ".rs" 1720802518;
createNode polyMoveVertex -n "polyMoveVertex105";
	rename -uid "A5A25F7B-8E4A-76F8-A8CB-56AFA6EE8F4D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.08 0 ;
	setAttr ".pvt" -type "float3" 0 0.032000002 -6.666667 ;
	setAttr ".rs" 1865690060;
createNode multiplyDivide -n "StockDutchGiltBrocadePaperReading";
	rename -uid "2AE25BB5-D74A-327C-BCC4-38AA6D5E7C6C";
	setAttr ".i1" -type "float3" 0.15644865 0.42269853 1 ;
createNode fractal -n "StockGildedReliefCanvasHangingFormation";
	rename -uid "54443FCE-B144-0F5A-D1BB-72A4ADBD70FF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockGildedReliefCanvasHangingFormationChart";
	rename -uid "EFE1B828-F04B-FADF-7681-07AD0DD18CCC";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 5.3913317 3.6353989 ;
createNode fractal -n "StockGildedReliefCanvasHangingStriation";
	rename -uid "A8050E0F-DA4C-BF6F-6E1E-8B84A89562E5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGildedReliefCanvasHangingStriationChart";
	rename -uid "8A77EFFF-5448-E2BF-F9FF-FAAF9D9C423B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 5.8379726 3.9365709 ;
createNode fractal -n "StockGildedReliefCanvasHangingFibreTips";
	rename -uid "5FE9D7BE-8E46-A78D-EBD4-6F85ED3FD1E5";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGildedReliefCanvasHangingFibreTipsChart";
	rename -uid "458D1C6B-FF4C-E935-D7ED-88826F78FB45";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 6.2846136 4.2377429 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingLoomEndSpacing";
	rename -uid "25E32AF5-314B-BCC1-958A-1F8C468A4F3F";
	setAttr ".re" -type "float2" 318 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingLoomEnd";
	rename -uid "A247D67F-B94A-4F7B-DF7F-FFA0874F9177";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingLoomPickSpacing";
	rename -uid "C829E2A7-BF4B-F919-1935-6892C64F8D61";
	setAttr ".re" -type "float2" 1 318 ;
createNode ramp -n "StockGildedReliefCanvasHangingLoomPick";
	rename -uid "3490DD7B-CC4C-D525-9EBA-BDBABD7E3126";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingTwillLift0Spacing";
	rename -uid "6B071F59-F946-F7EF-4529-27A7A78624EE";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingTwillLift0";
	rename -uid "2B64DF88-D74D-D007-7C47-27A863DCED80";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingTwillLift1Spacing";
	rename -uid "27BECC60-D34D-3EAE-5C9E-80809F28AF43";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingTwillLift1";
	rename -uid "3AA53D76-BE4E-2DE3-35A6-599CBD1DACF5";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingTwillLift2Spacing";
	rename -uid "806D9E41-2142-F48C-7BEB-C196258F72DA";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingTwillLift2";
	rename -uid "561B7FE2-5249-FE3B-F7C1-A1B805861B3F";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingTwillLift3Spacing";
	rename -uid "650D1BAC-9345-F61B-8690-439E40229B38";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingTwillLift3";
	rename -uid "F61F4622-364A-2E3F-96D7-AC9BA3219991";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingTwillShuttleSpacing";
	rename -uid "4047B38E-F14D-0C65-1B3F-01862C20A1D8";
	setAttr ".re" -type "float2" 1 80 ;
createNode ramp -n "StockGildedReliefCanvasHangingTwillShuttle";
	rename -uid "8CAC10A3-2C4D-9171-61A8-A18726DA9554";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockGildedReliefCanvasHangingFloat";
	rename -uid "BB6BE8E8-DB44-45A5-9B1A-24888E0A0C02";
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingThread";
	rename -uid "0BAE47F9-D244-6E70-9053-948337787F37";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingThread0";
	rename -uid "D3C15CEE-4746-AADB-B69F-D78CEE2E75D9";
	setAttr ".i2" 0.65;
createNode multDL -n "StockGildedReliefCanvasHangingThread1";
	rename -uid "B9735DE5-8C4B-B438-1485-23910891D3D4";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockGildedReliefCanvasHangingMidribSpacing";
	rename -uid "A498FF6D-974B-229B-D833-14B00EDAB7D1";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingMidrib";
	rename -uid "1BD5D755-A347-8FDB-80C1-6EBD9939E052";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.46500000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.46990001201629639;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.47900000214576721;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.51924997568130493;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.53149998188018799;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.5350000262260437;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingLineSpacing";
	rename -uid "7F74AD38-114E-6441-A5D6-54B762318844";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingLine";
	rename -uid "E0465E90-8140-DFB4-3C12-A2941012230F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 10 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.074000001 0.074000001 0.074000001 ;
	setAttr ".cel[1].ep" 0.43299999833106995;
	setAttr ".cel[1].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.460999995470047;
	setAttr ".cel[3].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[4].ep" 0.48500001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.51999998092651367;
	setAttr ".cel[5].ec" -type "float3" 0.063000001 0.063000001 0.063000001 ;
	setAttr ".cel[6].ep" 0.53700000047683716;
	setAttr ".cel[6].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[7].ep" 0.55000001192092896;
	setAttr ".cel[7].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[8].ep" 0.56000000238418579;
	setAttr ".cel[8].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[9].ep" 1;
	setAttr ".cel[9].ec" -type "float3" 0.074000001 0.074000001 0.074000001 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingRiseSpacing";
	rename -uid "75318A2E-044A-D82F-BB0D-E1A3B4478728";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockGildedReliefCanvasHangingRise";
	rename -uid "F6F04A70-CA44-A87C-4096-96A5F1A63C6E";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[2].ep" 0.37000000476837158;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.46000000834465027;
	setAttr ".cel[3].ec" -type "float3" 0.25099999 0.25099999 0.25099999 ;
	setAttr ".cel[4].ep" 0.6380000114440918;
	setAttr ".cel[4].ec" -type "float3" 0.34299999 0.34299999 0.34299999 ;
	setAttr ".cel[5].ep" 0.85699999332427979;
	setAttr ".cel[5].ec" -type "float3" 0.36899999 0.36899999 0.36899999 ;
	setAttr ".cel[6].ep" 0.95399999618530273;
	setAttr ".cel[6].ec" -type "float3" 0.35800001 0.35800001 0.35800001 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingTaperSpacing";
	rename -uid "C52224EF-0B4F-50F3-4A6D-E8A22B26554D";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockGildedReliefCanvasHangingTaper";
	rename -uid "A5AED09C-814B-8FD0-9513-BC8568F1BA64";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.093000002205371857;
	setAttr ".cel[1].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[2].ep" 0.23999999463558197;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.56000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 0.7279999852180481;
	setAttr ".cel[4].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[5].ep" 0.8190000057220459;
	setAttr ".cel[5].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[6].ep" 0.875;
	setAttr ".cel[6].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.022 0.022 0.022 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingDawnSpacing";
	rename -uid "8EE9E704-3549-09AF-7939-BF9E123D24F9";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingDawn";
	rename -uid "AEB44CD0-AD44-EC00-5B87-D880EE8E7A9D";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40700000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.42002001404762268;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44420000910758972;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55115002393722534;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58370000123977661;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59299999475479126;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingDawnArc";
	rename -uid "980EFDA6-664B-D2D7-2B73-08A245CEDC9A";
createNode multDL -n "StockGildedReliefCanvasHangingDawnArc0";
	rename -uid "68A9E7E9-9C4C-3B5A-5EFE-15964CDA17EE";
	setAttr ".i2" 1;
createNode place2dTexture -n "StockGildedReliefCanvasHangingDuskSpacing";
	rename -uid "9DFB4F21-2F47-B8A4-54C6-A2A7D2D3B1D4";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingDusk";
	rename -uid "C3BFF86D-3B4D-4C64-F4E7-75AF5058A47E";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.40700000524520874;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.42002001404762268;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.44420000910758972;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.55115002393722534;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.58370000123977661;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.59299999475479126;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingDuskArc";
	rename -uid "FFEB215E-0D49-5F09-67AB-F7831A178239";
createNode multDL -n "StockGildedReliefCanvasHangingDuskArc0";
	rename -uid "704FCC1D-1448-F6A5-F46F-A4A77B02E00A";
	setAttr ".i2" -1;
createNode condition -n "StockGildedReliefCanvasHangingPlume";
	rename -uid "9318947C-D34B-62C7-C64A-E5999F60985A";
	setAttr ".op" 2;
createNode multiplyDivide -n "StockGildedReliefCanvasHangingFork";
	rename -uid "AAF98458-C642-452A-16B9-00AA0738C618";
createNode condition -n "StockGildedReliefCanvasHangingStalk";
	rename -uid "B058C84C-4B4A-E4AF-415B-90B4898E8538";
	setAttr ".op" 2;
createNode condition -n "StockGildedReliefCanvasHangingLeaves";
	rename -uid "35C58F00-B045-92B2-F1B8-4781E756A539";
	setAttr ".op" 2;
createNode place2dTexture -n "StockGildedReliefCanvasHangingDivisionSpacing";
	rename -uid "518E659D-844C-1FD8-DD8B-01AA1519F7A4";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0 0.5 ;
createNode ramp -n "StockGildedReliefCanvasHangingDivision";
	rename -uid "10CE7372-2046-089A-3F67-82AF91978796";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[1].ep" 0.4779999852180481;
	setAttr ".cel[1].ec" -type "float3" 0.056000002 0.056000002 0.056000002 ;
	setAttr ".cel[2].ep" 0.48107999563217163;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[3].ep" 0.48679998517036438;
	setAttr ".cel[3].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[5].ep" 0.5120999813079834;
	setAttr ".cel[5].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[6].ep" 0.51980000734329224;
	setAttr ".cel[6].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[7].ep" 0.5220000147819519;
	setAttr ".cel[7].ec" -type "float3" 0.055 0.055 0.055 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingSailClothLiftLift0Spacing";
	rename -uid "BFE7EB5F-3C40-B31A-BD0D-6DB11E13EECE";
	setAttr ".re" -type "float2" 44 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingSailClothLiftLift0";
	rename -uid "F2386216-B94B-FC71-C210-0396DB37A77C";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingSailClothLiftLift1Spacing";
	rename -uid "C3497413-254B-DACD-3926-7B9AACA84745";
	setAttr ".re" -type "float2" 44 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingSailClothLiftLift1";
	rename -uid "8E796142-9F44-493E-02C3-D898DDB02BF2";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockGildedReliefCanvasHangingSailClothLiftShuttleSpacing";
	rename -uid "F6B477F7-0342-B6C4-F0F2-459535987C1E";
	setAttr ".re" -type "float2" 1 46 ;
createNode ramp -n "StockGildedReliefCanvasHangingSailClothLiftShuttle";
	rename -uid "9C5E4A9B-B849-621B-4C88-94934CF47C0A";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode place2dTexture -n "StockGildedReliefCanvasHangingSailClothEndSpacing";
	rename -uid "42B48204-2B42-F019-5152-E1B9B5FBB6E9";
	setAttr ".re" -type "float2" 88 1 ;
createNode ramp -n "StockGildedReliefCanvasHangingSailClothEnd";
	rename -uid "0675ED6E-DF48-E07A-FD4C-63A839DB5D8F";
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
createNode place2dTexture -n "StockGildedReliefCanvasHangingSailClothPickSpacing";
	rename -uid "A4ECE8CB-A94C-319F-B761-59AC7058269D";
	setAttr ".re" -type "float2" 1 92 ;
createNode ramp -n "StockGildedReliefCanvasHangingSailClothPick";
	rename -uid "B9908AF5-AC42-8D7B-3178-299D3C194E47";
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
createNode blendColors -n "StockGildedReliefCanvasHangingSailClothInterlace";
	rename -uid "3E65F438-FE49-1DFE-2C50-60BA248865CA";
createNode place2dTexture -n "StockGildedReliefCanvasHangingPearlingSpacing";
	rename -uid "309797EF-7E49-D430-B85E-3AB92B7C8B91";
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 16 18 ;
createNode ramp -n "StockGildedReliefCanvasHangingPearling";
	rename -uid "E732B684-CA41-D44F-5B24-1C999A0E799D";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[2].ep" 0.33000001311302185;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.41999998688697815;
	setAttr ".cel[3].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[4].ep" 0.68000000715255737;
	setAttr ".cel[4].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingChased";
	rename -uid "2E9D6062-6343-D3C5-33ED-79AE99E74AC9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingChased0";
	rename -uid "5767A592-B340-3DFD-907F-2BAF1B96C4FD";
	setAttr ".i2" 0.32;
createNode multDL -n "StockGildedReliefCanvasHangingChased1";
	rename -uid "CDC81869-1F47-0FA9-AEC4-1798EB930567";
	setAttr ".i2" 0.68;
createNode condition -n "StockGildedReliefCanvasHangingMoulding";
	rename -uid "04E228B8-5A41-4BAF-A1C7-D9B06DAE4557";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingPressedFace";
	rename -uid "A5F7F549-3E4D-1070-E82F-0CBDA905E186";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingPressedFace0";
	rename -uid "3204DBDA-A94E-0E8F-2D90-C2AC92FA81DE";
	setAttr ".i2" 0.77;
createNode multDL -n "StockGildedReliefCanvasHangingPressedFace1";
	rename -uid "4001AE38-0D4D-3C87-7643-908C43325F9E";
	setAttr ".i2" 0.23;
createNode ramp -n "StockGildedReliefCanvasHangingGild";
	rename -uid "41AB8B9D-5342-C868-CC00-B9A7F23CD049";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.62999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[2].ep" 0.85000002384185791;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.99500000476837158;
	setAttr ".cel[3].ec" -type "float3" 0.97500002 0.97500002 0.97500002 ;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingGilt";
	rename -uid "A559DAAF-364C-9C44-D0C8-8A8A280716FA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingGilt0";
	rename -uid "F8F76AC5-F34B-5DF7-176E-AEA12B4B0147";
	setAttr ".i2" 0.43;
createNode multDL -n "StockGildedReliefCanvasHangingGilt1";
	rename -uid "E1BEF618-EA48-0791-9932-2F9D61520257";
	setAttr ".i2" 0.57;
createNode blendColors -n "StockGildedReliefCanvasHangingVarnish";
	rename -uid "DD0621B8-D146-1B62-D8DB-CAAC4DC68F1D";
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingImpression";
	rename -uid "10200F08-D540-FE57-7A24-68986C916B76";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingImpression0";
	rename -uid "3FE9DA02-BA4F-5FA0-560C-1289FFF292A5";
	setAttr ".i2" 0.7;
createNode multDL -n "StockGildedReliefCanvasHangingImpression1";
	rename -uid "5B156DA5-324E-89F8-50B4-D1AE39F02664";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGildedReliefCanvasHangingImpression2";
	rename -uid "0B80D489-9948-E469-09D1-9DA976E3740B";
	setAttr ".i2" 0.1;
createNode multDL -n "StockGildedReliefCanvasHangingImpression3";
	rename -uid "E64BD798-A743-E0C7-15F3-E4B88EFC5D11";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingContact";
	rename -uid "906200F0-5845-D7C4-8A1A-DCA5AA816B05";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingContact0";
	rename -uid "17F60F95-C646-E17C-F9A3-57A3DAE611FA";
	setAttr ".i2" 0.66;
createNode multDL -n "StockGildedReliefCanvasHangingContact1";
	rename -uid "B4D3BD62-3344-CCCD-40C8-DC94C045EACB";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGildedReliefCanvasHangingContact2";
	rename -uid "E4E3C525-8B44-8D2C-9434-B1BE0F2ED481";
	setAttr ".i2" 0.17;
createNode multDL -n "StockGildedReliefCanvasHangingContact3";
	rename -uid "20D6F305-AE4B-C0E2-8EC0-06AD4964070A";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockGildedReliefCanvasHangingSizing";
	rename -uid "1E122313-4D4C-E8F7-3F30-D897406EFE87";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGildedReliefCanvasHangingSizing0";
	rename -uid "4F73EC35-A44A-A525-65AA-0D9C343F3142";
	setAttr ".i2" 0.56;
createNode multDL -n "StockGildedReliefCanvasHangingSizing1";
	rename -uid "A0D0B6EE-E546-B58D-7BDE-9BA5127A98F0";
	setAttr ".i2" 0.23;
createNode multDL -n "StockGildedReliefCanvasHangingSizing2";
	rename -uid "1A3D31BE-1B4F-8D2F-ADFD-7E809983CB30";
	setAttr ".i2" 0.13;
createNode multDL -n "StockGildedReliefCanvasHangingSizing3";
	rename -uid "71CC0555-D44F-D305-A2C8-D1AA83CAE54E";
	setAttr ".i2" 0.08;
createNode ramp -n "StockGildedReliefCanvasHangingPigment";
	rename -uid "D62222DB-C44F-5B94-49EB-2AA3002AF975";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.010329823 0.0065120906 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.08021982 0.034339808 0.014443844 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.23074006 0.084376208 0.025186859 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.67954248 0.39675522 0.086500458 ;
createNode ramp -n "StockGildedReliefCanvasHangingScatter";
	rename -uid "05BFFF4C-7043-333B-5C9C-D9AB565DA6F0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode ramp -n "StockGildedReliefCanvasHangingSection";
	rename -uid "EAEE9169-C842-9378-8973-CCB55F6ED3C1";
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
createNode bump2d -n "StockGildedReliefCanvasHangingStrike";
	rename -uid "B59DA5F6-1646-B9AB-78A4-0BA5E1469181";
	setAttr ".bd" 0.38999998569488525;
createNode aiStandardSurface -n "StockGildedReliefCanvasHanging";
	rename -uid "7F7C2688-3543-1660-07DA-F3A0E348A3ED";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 28 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.057999998331069946;
	setAttr ".sheen_roughness" 0.44190001487731934;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.54000002145767212;
	setAttr ".coat_roughness" 0.27000001072883606;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"sailcloth, paper, paint, gilding and varnish\", \"family\": \"wall covering\", \"finish\": \"embossed laminate\", \"key\": \"GildedReliefCanvasHanging\", \"name\": \"Gilded relief canvas hanging\", \"profile\": {\"chartCm\": [22.0, 28.0, 0.39], \"coat\": 0.54, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [2, 2, 0], \"palette\": [\"211a13\", \"503420\", \"84522c\", \"d7a953\"], \"repeat\": \"paired placements\", \"roughRange\": [0.27, 0.65], \"section\": \"panel\", \"sheen\": 0.058, \"technique\": \"relief\"}, \"source\": \"\", \"structure\": \"varnished branching fronds over a tooled background on a flexible backing\"}";
createNode shadingEngine -n "StockGildedReliefCanvasHangingSG";
	rename -uid "F6961D44-0241-2EF9-B254-168F1E958C62";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "E49B5330-D84B-2EB9-95F1-D780247A201A";
createNode polyPlane -n "polyPlane21";
	rename -uid "0051345B-774C-93F1-61EB-069238A01352";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex106";
	rename -uid "457AA421-2B49-E1E0-6595-F0AD9403BCC9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.616 0 ;
	setAttr ".rs" 1770117374;
createNode polyMoveVertex -n "polyMoveVertex107";
	rename -uid "7B8C861E-BF4F-1242-A3B1-1090D51A94CB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.252 0 ;
	setAttr ".pvt" -type "float3" 0 -0.616 14 ;
	setAttr ".rs" 704712606;
createNode polyMoveVertex -n "polyMoveVertex108";
	rename -uid "12D508B5-D84D-970D-ED3A-92AAC9F24552";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.056 0 ;
	setAttr ".pvt" -type "float3" 0 -0.252 11.666667 ;
	setAttr ".rs" 1226096262;
createNode polyMoveVertex -n "polyMoveVertex109";
	rename -uid "14BBD962-924A-E1C6-9782-26814942C015";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.14 0 ;
	setAttr ".pvt" -type "float3" 0 0.056000002 -11.666666 ;
	setAttr ".rs" 1295214020;
createNode multiplyDivide -n "StockGildedReliefCanvasHangingReading";
	rename -uid "17E8ACE8-3E40-4A47-2092-0DAB126FA512";
	setAttr ".i1" -type "float3" 0.3701449 0.61769211 1 ;
createNode fractal -n "StockFeatherCombedPasteboardFormation";
	rename -uid "9C6E5DE9-FA49-2EE6-A70B-ECA38A583B0D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockFeatherCombedPasteboardFormationChart";
	rename -uid "E831FAFA-8A45-ECDC-AC23-8DAFE9440E20";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 5.1771669 3.4909863 ;
createNode fractal -n "StockFeatherCombedPasteboardStriation";
	rename -uid "6CC080A7-7442-271E-E4A4-7993F0EB37AB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFeatherCombedPasteboardStriationChart";
	rename -uid "6F5851FC-CE42-7B21-B524-F3A9093B2719";
	setAttr ".rf" -9;
	setAttr ".re" -type "float2" 2.5704 5.1192002 ;
	setAttr ".of" -type "float2" 5.6238079 3.7921584 ;
createNode fractal -n "StockFeatherCombedPasteboardFibreTips";
	rename -uid "15920746-4348-2BFF-6687-B8A7437C9157";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFeatherCombedPasteboardFibreTipsChart";
	rename -uid "8379ECD3-1944-4ABA-4604-9EB5A2A6C2A4";
	setAttr ".rf" -9;
	setAttr ".re" -type "float2" 133.56 133.56 ;
	setAttr ".of" -type "float2" 6.0704489 4.0933304 ;
createNode fractal -n "StockFeatherCombedPasteboardFeltSide";
	rename -uid "420A6F9C-0043-7FF5-50D0-07B9C229111D";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockFeatherCombedPasteboardFeltSideChart";
	rename -uid "91247EC1-6B48-0BFD-3B37-108CF30229DE";
	setAttr ".rf" 54;
	setAttr ".re" -type "float2" 90.820801 44.074799 ;
	setAttr ".of" -type "float2" 6.5170898 4.3945026 ;
createNode ramp -n "StockFeatherCombedPasteboardFibreEnds";
	rename -uid "E03EDB5A-3940-7897-6E01-289755EB2DEB";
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
createNode plusMinusAverage -n "StockFeatherCombedPasteboardShortFibre";
	rename -uid "249A3B5B-B741-22E1-FAFB-50B0B168C913";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockFeatherCombedPasteboardShortFibre0";
	rename -uid "DEBA1835-464B-451F-801B-3AA23C78D2F5";
	setAttr ".i2" 0.51;
createNode multDL -n "StockFeatherCombedPasteboardShortFibre1";
	rename -uid "0398630C-3146-08DD-4D1F-E4B475D20438";
	setAttr ".i2" 0.32;
createNode multDL -n "StockFeatherCombedPasteboardShortFibre2";
	rename -uid "3946EBA1-3F45-9792-3C99-9183339594E3";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockFeatherCombedPasteboardToothOutSpacing";
	rename -uid "582AB822-D640-D12F-DFA3-B9ACEDDEA3D1";
	setAttr ".re" -type "float2" 7 12 ;
createNode ramp -n "StockFeatherCombedPasteboardToothOut";
	rename -uid "AA583663-5048-515B-B88F-8789AE37C44E";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.164000004529953;
	setAttr ".cel[1].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[2].ep" 0.2720000147819519;
	setAttr ".cel[2].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[3].ep" 0.61000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.76200002431869507;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.84799998998641968;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.91500002145767212;
	setAttr ".cel[6].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".vw" 0.39399999380111694;
createNode place2dTexture -n "StockFeatherCombedPasteboardToothBackSpacing";
	rename -uid "58532908-2449-FE67-2B5C-2F8A0A2C2B22";
	setAttr ".re" -type "float2" 7 12 ;
	setAttr ".of" -type "float2" 0.5 0 ;
createNode ramp -n "StockFeatherCombedPasteboardToothBack";
	rename -uid "BED48A0B-904F-5162-A473-7AB79A911A2B";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.164000004529953;
	setAttr ".cel[1].ec" -type "float3" 0.69999999 0.69999999 0.69999999 ;
	setAttr ".cel[2].ep" 0.2720000147819519;
	setAttr ".cel[2].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[3].ep" 0.61000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.76200002431869507;
	setAttr ".cel[4].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[5].ep" 0.84799998998641968;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.91500002145767212;
	setAttr ".cel[6].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".vw" 0.39399999380111694;
createNode place2dTexture -n "StockFeatherCombedPasteboardReturnSpacing";
	rename -uid "9C1B22B5-CE42-3999-7223-B8BD259E9569";
	setAttr ".re" -type "float2" 7 1 ;
createNode ramp -n "StockFeatherCombedPasteboardReturn";
	rename -uid "CC6F633E-F04D-E12B-85CD-0BB3C9D04FF9";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.059999998658895493;
	setAttr ".cel[1].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[2].ep" 0.44999998807907104;
	setAttr ".cel[2].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[3].ep" 0.49599999189376831;
	setAttr ".cel[3].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[4].ep" 0.55199998617172241;
	setAttr ".cel[4].ec" -type "float3" 0.035 0.035 0.035 ;
	setAttr ".cel[5].ep" 0.94199997186660767;
	setAttr ".cel[5].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
createNode blendColors -n "StockFeatherCombedPasteboardTrail";
	rename -uid "7BC2140F-A14B-30E5-08F1-D6A94DA66C52";
createNode fractal -n "StockFeatherCombedPasteboardSize";
	rename -uid "58E6943C-EC4D-ABBD-67BD-5C8D3DAD5B38";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockFeatherCombedPasteboardSizeChart";
	rename -uid "C612CC20-9342-5354-F98C-8D8E11044AFE";
	setAttr ".rf" -7;
	setAttr ".re" -type "float2" 0.72899997 0.972 ;
	setAttr ".of" -type "float2" 6.9637308 4.6956744 ;
createNode ramp -n "StockFeatherCombedPasteboardCarriedPaste";
	rename -uid "0CD5C8B0-584F-8A1E-528E-8BA873B380D8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[3].ep" 0.9100000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
createNode plusMinusAverage -n "StockFeatherCombedPasteboardCharge";
	rename -uid "397FD340-CB4D-1F47-7660-88AEA5E53A06";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFeatherCombedPasteboardCharge0";
	rename -uid "C50762A0-5541-F07B-2F38-32A1BC5DC2F5";
	setAttr ".i2" 0.78;
createNode multDL -n "StockFeatherCombedPasteboardCharge1";
	rename -uid "3BA385F6-1046-AB95-3FBB-B5A44FBDA0EC";
	setAttr ".i2" 0.22;
createNode blendColors -n "StockFeatherCombedPasteboardDrying";
	rename -uid "7760E3F0-5445-671C-4878-009273B2E5F0";
createNode plusMinusAverage -n "StockFeatherCombedPasteboardImpression";
	rename -uid "E860239C-A34B-9233-40A2-4493DB6BB0E1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFeatherCombedPasteboardImpression0";
	rename -uid "D55B5424-F34C-90FD-F75E-7F902F3D5C4A";
	setAttr ".i2" 0.7;
createNode multDL -n "StockFeatherCombedPasteboardImpression1";
	rename -uid "B5861EC6-FB46-D561-52AE-66A33655F0C8";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFeatherCombedPasteboardImpression2";
	rename -uid "A59EF613-D443-58DF-EC31-C6941F136EA1";
	setAttr ".i2" 0.1;
createNode multDL -n "StockFeatherCombedPasteboardImpression3";
	rename -uid "97D1A394-E24C-C530-8989-6E801678AC98";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockFeatherCombedPasteboardContact";
	rename -uid "22A0AEA5-0047-6767-00C5-CF85A3CA380B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFeatherCombedPasteboardContact0";
	rename -uid "B88A9409-C840-905B-6B26-AF9A88C605D1";
	setAttr ".i2" 0.66;
createNode multDL -n "StockFeatherCombedPasteboardContact1";
	rename -uid "3AA2B43D-6A4D-FA11-58E4-958E64975ABE";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFeatherCombedPasteboardContact2";
	rename -uid "7A497041-5C42-39CC-10E4-A18D644EEC36";
	setAttr ".i2" 0.17;
createNode multDL -n "StockFeatherCombedPasteboardContact3";
	rename -uid "743EE30A-BF42-E7B6-3805-63A9002202F0";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockFeatherCombedPasteboardSizing";
	rename -uid "B6D0B55E-2D43-78FF-0504-D88F36E7A74B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFeatherCombedPasteboardSizing0";
	rename -uid "626801BC-E648-1FDD-AECC-F6874AF9DBE8";
	setAttr ".i2" 0.56;
createNode multDL -n "StockFeatherCombedPasteboardSizing1";
	rename -uid "C558CC66-8747-611F-DF22-509086CFE973";
	setAttr ".i2" 0.23;
createNode multDL -n "StockFeatherCombedPasteboardSizing2";
	rename -uid "131F9C58-E74A-BB79-293D-17A63529676C";
	setAttr ".i2" 0.13;
createNode multDL -n "StockFeatherCombedPasteboardSizing3";
	rename -uid "BAE18646-B74E-92DE-EB62-DE815CA2EFE5";
	setAttr ".i2" 0.08;
createNode ramp -n "StockFeatherCombedPasteboardPigment";
	rename -uid "5356D77E-4849-DEDD-80A2-A69DDBC15F7D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0074990322 0.015996294 0.013702083 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.030713445 0.10224173 0.084376208 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.19461784 0.25015828 0.17144111 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65140563 0.55201143 0.29613826 ;
createNode ramp -n "StockFeatherCombedPasteboardScatter";
	rename -uid "58D61336-F44E-0C7A-9417-F9A691E9565F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.41 0.41 0.41 ;
createNode ramp -n "StockFeatherCombedPasteboardSection";
	rename -uid "3E08CE27-EF46-17D9-725C-508613FDB7D6";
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
createNode bump2d -n "StockFeatherCombedPasteboardStrike";
	rename -uid "6875D054-4449-A25B-41E5-7296ECC594A8";
	setAttr ".bd" 0.02500000037252903;
createNode aiStandardSurface -n "StockFeatherCombedPasteboard";
	rename -uid "6B622D0F-7F4E-83C2-1312-B2ACC081A2CD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 13.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.059999998658895493;
	setAttr ".sheen_roughness" 0.44299998879432678;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.12999999523162842;
	setAttr ".coat_roughness" 0.40999999642372131;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"card with pigmented starch paste\", \"family\": \"decorated papers\", \"finish\": \"dragged while wet\", \"key\": \"FeatherCombedPasteboard\", \"name\": \"Feather combed pasteboard\", \"profile\": {\"chartCm\": [13.8, 18.0, 0.025], \"coat\": 0.13, \"coverage\": 1.0, \"detail\": \"pulp\", \"formation\": [7, 12, -9], \"palette\": [\"15221f\", \"315a52\", \"7a8973\", \"d3c494\"], \"repeat\": \"finite sample\", \"roughRange\": [0.41, 0.75], \"section\": \"board\", \"sheen\": 0.06, \"technique\": \"feather\"}, \"source\": \"\", \"structure\": \"alternating drawn veins with a charged line on each side of the comb\"}";
createNode shadingEngine -n "StockFeatherCombedPasteboardSG";
	rename -uid "7A00FB70-FC4D-48A6-2DB4-2E9320F842B9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "65132138-D940-EC09-DE46-91990379E78C";
createNode polyPlane -n "polyPlane22";
	rename -uid "ACF54893-DE4B-6755-04A5-F3BA7EBD8879";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex110";
	rename -uid "35134C24-EB48-3B2D-D880-84BCBEA3661E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.16199999999999998 0 ;
	setAttr ".rs" 180934062;
createNode polyMoveVertex -n "polyMoveVertex111";
	rename -uid "ADE7643C-DC47-C21B-3559-2A9F4D8437F9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.054 0 ;
	setAttr ".pvt" -type "float3" -4.7683716e-07 -0.162 9 ;
	setAttr ".rs" 1730282168;
createNode polyMoveVertex -n "polyMoveVertex112";
	rename -uid "9E6B8B69-1F49-D670-30AB-FDB2FB158160";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.054 0 ;
	setAttr ".pvt" -type "float3" -4.7683716e-07 -0.054000001 7.5 ;
	setAttr ".rs" 234418935;
createNode multiplyDivide -n "StockFeatherCombedPasteboardReading";
	rename -uid "E53D71CC-7546-40C8-6CA2-1A9FD3147040";
	setAttr ".i1" -type "float3" 0.6200363 0.57475585 1 ;
createNode fractal -n "StockBlindRuledPhotographMountFormation";
	rename -uid "B34A5DF0-0442-0ADC-9891-168A95A6F26F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBlindRuledPhotographMountFormationChart";
	rename -uid "FE3BFB56-374D-1D2D-BE08-F1B9A5CEF24D";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 6.1346102 4.1365948 ;
createNode fractal -n "StockBlindRuledPhotographMountStriation";
	rename -uid "C9ACE087-434A-C9A7-93EA-E2925CBF51FD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBlindRuledPhotographMountStriationChart";
	rename -uid "B6D5923E-524B-6F59-A9D8-77B399C3AB76";
	setAttr ".re" -type "float2" 2.2032001 3.4128001 ;
	setAttr ".of" -type "float2" 6.5812511 4.4377666 ;
createNode fractal -n "StockBlindRuledPhotographMountFibreTips";
	rename -uid "370BD1D5-CB41-A668-336A-2398A434CB25";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBlindRuledPhotographMountFibreTipsChart";
	rename -uid "D34F79BF-BC4D-9978-34CC-B1B9C93BA67E";
	setAttr ".re" -type "float2" 115.92 133.56 ;
	setAttr ".of" -type "float2" 7.0278921 4.7389388 ;
createNode fractal -n "StockBlindRuledPhotographMountFeltSide";
	rename -uid "07DD5EF0-D847-B324-401A-C9BF69FB2B12";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockBlindRuledPhotographMountFeltSideChart";
	rename -uid "B02ED548-6B43-B851-8F8F-C4AB45F10E78";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 78.8256 44.074799 ;
	setAttr ".of" -type "float2" 7.4745331 5.0401106 ;
createNode ramp -n "StockBlindRuledPhotographMountFibreEnds";
	rename -uid "AD8C909C-3343-D4CF-64DA-9AAA820C6B01";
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
createNode plusMinusAverage -n "StockBlindRuledPhotographMountShortFibre";
	rename -uid "EF1F32CA-DA4C-5826-0987-DF9FCF923F55";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockBlindRuledPhotographMountShortFibre0";
	rename -uid "BF32A6CF-A94B-ECEA-F4D8-408151C01126";
	setAttr ".i2" 0.51;
createNode multDL -n "StockBlindRuledPhotographMountShortFibre1";
	rename -uid "C81C77B1-EE49-9AC9-7A1C-DC84413471AE";
	setAttr ".i2" 0.32;
createNode multDL -n "StockBlindRuledPhotographMountShortFibre2";
	rename -uid "68D9C1F8-114C-6C68-5CE5-11BFA4EC1A16";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockBlindRuledPhotographMountBlindRulesSpacing";
	rename -uid "868E9B81-5D4E-2AFF-80DF-C8BC2B7A38E2";
createNode ramp -n "StockBlindRuledPhotographMountBlindRules";
	rename -uid "859D5337-5840-0D49-203D-76814F747E87";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 13 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.63999999 0.63999999 0.63999999 ;
	setAttr ".cel[1].ep" 0.78799998760223389;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.80900001525878906;
	setAttr ".cel[2].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[3].ep" 0.82200002670288086;
	setAttr ".cel[3].ec" -type "float3" 0.131 0.131 0.131 ;
	setAttr ".cel[4].ep" 0.83399999141693115;
	setAttr ".cel[4].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[5].ep" 0.85500001907348633;
	setAttr ".cel[5].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".cel[6].ep" 0.87599998712539673;
	setAttr ".cel[6].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[7].ep" 0.88899999856948853;
	setAttr ".cel[7].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[8].ep" 0.90299999713897705;
	setAttr ".cel[8].ec" -type "float3" 0.56999999 0.56999999 0.56999999 ;
	setAttr ".cel[9].ep" 0.92699998617172241;
	setAttr ".cel[9].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
	setAttr ".cel[10].ep" 0.94800001382827759;
	setAttr ".cel[10].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
	setAttr ".cel[11].ep" 0.97500002384185791;
	setAttr ".cel[11].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[12].ep" 0.99900001287460327;
	setAttr ".cel[12].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
createNode ramp -n "StockBlindRuledPhotographMountBevel";
	rename -uid "27135C1C-F345-8F8B-BCB1-0299957DD136";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.14000000059604645;
	setAttr ".cel[1].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[2].ep" 0.49000000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[4].ep" 0.71899998188018799;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
createNode place2dTexture -n "StockBlindRuledPhotographMountCutEdgeSpacing";
	rename -uid "B89637F1-654E-38C5-E914-2BA4E9A9703F";
createNode ramp -n "StockBlindRuledPhotographMountCutEdge";
	rename -uid "9E49D920-AE44-6DB0-279B-5F8D5F98D57F";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.9570000171661377;
	setAttr ".cel[1].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
	setAttr ".cel[2].ep" 0.97399997711181641;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.20999999 0.20999999 0.20999999 ;
createNode condition -n "StockBlindRuledPhotographMountLaminate";
	rename -uid "E4A84739-C249-3F96-996C-5F95B1D5B4CC";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockBlindRuledPhotographMountPressure";
	rename -uid "C4E3A19B-FB47-DA13-B9CA-64ABE23BB8A4";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBlindRuledPhotographMountPressure0";
	rename -uid "1A07AFCE-B045-FBC4-5FA6-8983CB3C71C6";
	setAttr ".i2" 0.67;
createNode multDL -n "StockBlindRuledPhotographMountPressure1";
	rename -uid "D1CF21CD-B643-7BC4-363B-94B81F8C50B2";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "StockBlindRuledPhotographMountImpression";
	rename -uid "6CC054A3-5242-13FC-AD1F-14BB2FC37738";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBlindRuledPhotographMountImpression0";
	rename -uid "81E9A4F6-6143-FA22-5AC4-F08DE02E9A20";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBlindRuledPhotographMountImpression1";
	rename -uid "122A0ADA-4C4E-D817-5DCE-7986DF962B25";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBlindRuledPhotographMountImpression2";
	rename -uid "A6ABD51B-7D48-F6A8-168D-4C992BA75F62";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBlindRuledPhotographMountImpression3";
	rename -uid "255642F9-7D49-9BF3-0DDA-09966D53EDD3";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBlindRuledPhotographMountContact";
	rename -uid "FFEC835B-F64D-8B54-0161-D0819C318EAF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBlindRuledPhotographMountContact0";
	rename -uid "F68F62B8-DE43-7A3D-FBD1-ECAD93CC14C8";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBlindRuledPhotographMountContact1";
	rename -uid "2C99B47E-1347-1863-8024-62AFE4696F64";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBlindRuledPhotographMountContact2";
	rename -uid "0166636A-C545-92F4-BD4A-8DA994F30D05";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBlindRuledPhotographMountContact3";
	rename -uid "DA4EDBBB-D441-02A1-8CC3-0BB3921690B2";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBlindRuledPhotographMountSizing";
	rename -uid "9AA7BCF2-864A-03C9-79A4-D4AE31571732";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBlindRuledPhotographMountSizing0";
	rename -uid "FA342565-B649-AAEB-38BD-2BB4CC03AEFE";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBlindRuledPhotographMountSizing1";
	rename -uid "D535444D-BA47-3AD3-EE31-9B85BF05142F";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBlindRuledPhotographMountSizing2";
	rename -uid "B52ED757-A845-28E2-43BC-CF903E17D0C2";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBlindRuledPhotographMountSizing3";
	rename -uid "0FADF1D2-1440-45E5-F481-8694C30D9442";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBlindRuledPhotographMountPigment";
	rename -uid "DF98DCA2-F140-F863-0AFF-D39F1CAB90ED";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0085681258 0.013702083 0.016807375 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.030713445 0.036889449 0.043735031 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.15292615 0.1682694 0.16202937 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.3662526 0.35640013 0.30054379 ;
createNode ramp -n "StockBlindRuledPhotographMountScatter";
	rename -uid "8923FF7A-BB49-A5D8-6D32-0AA313A2072E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
createNode ramp -n "StockBlindRuledPhotographMountSection";
	rename -uid "B751E0FE-EF4E-9D1B-D248-8F9C2773F509";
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
createNode bump2d -n "StockBlindRuledPhotographMountStrike";
	rename -uid "B0E45FEB-5944-ED9C-26AE-1D99EC8444B4";
	setAttr ".bd" 0.081000000238418579;
createNode aiStandardSurface -n "StockBlindRuledPhotographMount";
	rename -uid "7BDBDD6B-2A4D-D8D9-0C0A-10A0491266C7";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10.6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16.4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.029999999329447746;
	setAttr ".sheen_roughness" 0.42649999260902405;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.31000000238418579;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"laminated card with dyed facing\", \"family\": \"photographic stock\", \"finish\": \"compressed window surround\", \"key\": \"BlindRuledPhotographMount\", \"name\": \"Blind ruled photograph mount\", \"profile\": {\"chartCm\": [10.6, 16.4, 0.081], \"coat\": 0.17, \"coverage\": 1.0, \"detail\": \"card\", \"formation\": [6, 8, 0], \"palette\": [\"171f23\", \"31363b\", \"6d7270\", \"a3a195\"], \"repeat\": \"finite sample\", \"roughRange\": [0.31, 0.71], \"section\": \"board\", \"sheen\": 0.03, \"technique\": \"mount\"}, \"source\": \"\", \"structure\": \"paired sunken rules surrounding a raised flat centre with cut bevels\"}";
createNode shadingEngine -n "StockBlindRuledPhotographMountSG";
	rename -uid "ABE1F664-7848-D173-AB9D-94A3C1DB63E8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "2F3A5F3A-5040-5DF4-6376-D18C8D71738D";
createNode polyPlane -n "polyPlane23";
	rename -uid "FF6CD67A-A642-73CE-240B-20AB8CE8355F";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex113";
	rename -uid "0CD7C19A-174A-34E0-0CD9-26B8C0DD95A7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.14759999999999998 0 ;
	setAttr ".rs" 896070550;
createNode polyMoveVertex -n "polyMoveVertex114";
	rename -uid "FF75EDE7-0E4F-709F-BB80-47BCDB71DBF4";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.049199999999999994 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1476 8.1999998 ;
	setAttr ".rs" 1598008739;
createNode polyMoveVertex -n "polyMoveVertex115";
	rename -uid "A74CE62F-E543-DEC4-A827-69A1DEED1563";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.049199999999999994 0 ;
	setAttr ".pvt" -type "float3" 0 -0.049199998 6.833333 ;
	setAttr ".rs" 694878990;
createNode multiplyDivide -n "StockBlindRuledPhotographMountReading";
	rename -uid "09976FCB-B747-DAFC-C070-6BB15577CAB4";
	setAttr ".i1" -type "float3" 0.10839726 0.59916776 1 ;
createNode fractal -n "StockPleatedFanLeafFormation";
	rename -uid "404D77E9-9846-ECF3-1FA2-1397542E0635";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockPleatedFanLeafFormationChart";
	rename -uid "652B33D2-C548-E1DD-31D8-2E876C4DE5FE";
	setAttr ".re" -type "float2" 0.56699997 0.7209 ;
	setAttr ".of" -type "float2" 1.3284967 0.8958112 ;
createNode fractal -n "StockPleatedFanLeafStriation";
	rename -uid "B6B2771C-2944-1CA1-C9E5-C7BDD4DED545";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 5;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPleatedFanLeafStriationChart";
	rename -uid "4FF46239-9747-0C07-90E8-75BA5DEC3345";
	setAttr ".re" -type "float2" 4.4064002 1.7064 ;
	setAttr ".of" -type "float2" 1.7751377 1.1969832 ;
createNode fractal -n "StockPleatedFanLeafFibreTips";
	rename -uid "FDBB69D0-BC4A-85A2-A065-1AA6575081B8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.33000001311302185;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPleatedFanLeafFibreTipsChart";
	rename -uid "99E3A656-F74D-17F6-E054-C99BD7436A5B";
	setAttr ".re" -type "float2" 133.56 133.56 ;
	setAttr ".of" -type "float2" 2.2217786 1.4981551 ;
createNode fractal -n "StockPleatedFanLeafFeltSide";
	rename -uid "D4B019B1-BC49-4B7D-0F70-F0B6BCED61C6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.43000000715255737;
	setAttr ".lmx" 4;
	setAttr ".fr" 1.9299999475479126;
createNode place2dTexture -n "StockPleatedFanLeafFeltSideChart";
	rename -uid "2CA38464-4242-0CAB-090F-3CAECDF13CE9";
	setAttr ".rf" 63;
	setAttr ".re" -type "float2" 90.820801 44.074799 ;
	setAttr ".of" -type "float2" 2.6684196 1.7993271 ;
createNode ramp -n "StockPleatedFanLeafFibreEnds";
	rename -uid "4E45547A-A247-6694-1FA7-87914403868A";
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
createNode plusMinusAverage -n "StockPleatedFanLeafShortFibre";
	rename -uid "D0DF3B93-FC46-8C47-4BCB-839B14C442E2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPleatedFanLeafShortFibre0";
	rename -uid "95CD2DAF-994E-0B22-A05D-E1A9A04A03DF";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPleatedFanLeafShortFibre1";
	rename -uid "7818C854-5045-7144-6CE3-68895C7CD413";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPleatedFanLeafShortFibre2";
	rename -uid "5187A62B-4F4F-40B1-60B0-37A48C98F5F4";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPleatedFanLeafPleatsSpacing";
	rename -uid "72F1C5E0-BC4E-C6E2-07DF-C4BD5399A92A";
	setAttr ".re" -type "float2" 12 1 ;
createNode ramp -n "StockPleatedFanLeafPleats";
	rename -uid "3F6C098B-7C46-BE41-B3F5-86AF374D6E73";
	setAttr ".t" 1;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[1].ep" 0.02500000037252903;
	setAttr ".cel[1].ec" -type "float3" 0.133 0.133 0.133 ;
	setAttr ".cel[2].ep" 0.47699999809265137;
	setAttr ".cel[2].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[3].ep" 0.5;
	setAttr ".cel[3].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[4].ep" 0.52300000190734863;
	setAttr ".cel[4].ec" -type "float3" 0.91399997 0.91399997 0.91399997 ;
	setAttr ".cel[5].ep" 0.97399997711181641;
	setAttr ".cel[5].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.07 0.07 0.07 ;
createNode place2dTexture -n "StockPleatedFanLeafGuardsSpacing";
	rename -uid "29C74D20-774F-75A0-DD98-4D942CA814CC";
createNode ramp -n "StockPleatedFanLeafGuards";
	rename -uid "FA8CE85D-4E44-07EE-286D-AD904212C015";
	setAttr ".in" 2;
	setAttr -s 15 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[1].ep" 0.039999999105930328;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.083999998867511749;
	setAttr ".cel[2].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[3].ep" 0.093000002205371857;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[4].ep" 0.11299999803304672;
	setAttr ".cel[4].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[5].ep" 0.1550000011920929;
	setAttr ".cel[5].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
	setAttr ".cel[6].ep" 0.17399999499320984;
	setAttr ".cel[6].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[7].ep" 0.19300000369548798;
	setAttr ".cel[7].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[8].ep" 0.80099999904632568;
	setAttr ".cel[8].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[9].ep" 0.82999998331069946;
	setAttr ".cel[9].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[10].ep" 0.86699998378753662;
	setAttr ".cel[10].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[11].ep" 0.91100001335144043;
	setAttr ".cel[11].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[12].ep" 0.94700002670288086;
	setAttr ".cel[12].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[13].ep" 0.98500001430511475;
	setAttr ".cel[13].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[14].ep" 1;
	setAttr ".cel[14].ec" -type "float3" 0.12 0.12 0.12 ;
createNode place2dTexture -n "StockPleatedFanLeafRoundelsSpacing";
	rename -uid "116943F1-DF44-17CD-23D6-67A86402060D";
	setAttr ".re" -type "float2" 6 4 ;
createNode ramp -n "StockPleatedFanLeafRoundels";
	rename -uid "7965CEDA-F44B-ED80-EB2E-3CB2EA780163";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.52999997138977051;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.70999997854232788;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode place2dTexture -n "StockPleatedFanLeafCutBackSpacing";
	rename -uid "573A034D-4C47-7023-0287-D68BB6F60812";
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 0.097000003 0.07 ;
createNode ramp -n "StockPleatedFanLeafCutBack";
	rename -uid "B92289D4-1640-F222-BF2E-77A3461F5D70";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0.055 0.055 0.055 ;
createNode ramp -n "StockPleatedFanLeafSpare";
	rename -uid "A0961134-4848-AD32-C0AD-A0B120F07ED7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.035000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.30000001192092896;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.60000002384185791;
	setAttr ".cel[2].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[3].ep" 0.98000001907348633;
	setAttr ".cel[3].ec" -type "float3" 0.02 0.02 0.02 ;
createNode multiplyDivide -n "StockPleatedFanLeafMoons";
	rename -uid "5620EB4D-9846-5703-EB9B-52BB552FA44B";
createNode condition -n "StockPleatedFanLeafHand";
	rename -uid "CDEA3033-5A4E-EF52-A680-F5AD4C3508C5";
	setAttr ".op" 2;
createNode plusMinusAverage -n "StockPleatedFanLeafRubbed";
	rename -uid "B9C7B7A0-0D44-8595-9BD5-1D9D951AD5A6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPleatedFanLeafRubbed0";
	rename -uid "8A45F8D7-C54F-650C-F58C-ACBECBFAF36F";
	setAttr ".i2" 0.6;
createNode multDL -n "StockPleatedFanLeafRubbed1";
	rename -uid "BEF0A09D-8C44-9531-E182-7885B4A900E4";
	setAttr ".i2" 0.4;
createNode plusMinusAverage -n "StockPleatedFanLeafImpression";
	rename -uid "6D812E9F-9F43-CE7A-EC75-DB961021B523";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPleatedFanLeafImpression0";
	rename -uid "D8867E0F-8244-E3CD-7726-47B03C8F638E";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPleatedFanLeafImpression1";
	rename -uid "E00E9F5F-AF43-FC7A-1C91-B3BB5E7E766A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPleatedFanLeafImpression2";
	rename -uid "F7E69676-1149-B044-DFBA-71810149CACE";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPleatedFanLeafImpression3";
	rename -uid "2C13552C-B745-6910-0823-06A30788011B";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPleatedFanLeafContact";
	rename -uid "CE777A73-1C44-4989-2D20-59817337D1B5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPleatedFanLeafContact0";
	rename -uid "E19BA009-7349-4545-2F11-499171302ABE";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPleatedFanLeafContact1";
	rename -uid "197902FE-1D4E-C5F5-F6DC-029981129D23";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPleatedFanLeafContact2";
	rename -uid "26702F97-B54C-811C-8369-9B9A74CC4BA7";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPleatedFanLeafContact3";
	rename -uid "1316CCD5-6841-D861-B7BB-368E7D520E6D";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPleatedFanLeafSizing";
	rename -uid "E1D568D3-1B44-BE80-2217-3FAE2F98CBF2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPleatedFanLeafSizing0";
	rename -uid "D2B5AAB1-A34B-4144-3EDE-D5B8CE17DEE7";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPleatedFanLeafSizing1";
	rename -uid "C112A534-764F-AD59-6CA5-2187E5956474";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPleatedFanLeafSizing2";
	rename -uid "7A090415-B949-8E5E-3D15-2FB30F5B35E3";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPleatedFanLeafSizing3";
	rename -uid "42CB7BDE-624C-672A-1528-6A97806831B8";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPleatedFanLeafPigment";
	rename -uid "CA4B9544-9049-A6D2-10BA-27BEA1FAE820";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.010960094 0.029556835 0.038204372 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.026241222 0.086500458 0.10702311 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.3277781 0.23455058 0.10224173 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.80695224 0.66538727 0.36130679 ;
createNode ramp -n "StockPleatedFanLeafScatter";
	rename -uid "92911677-D945-F8E7-A428-A9980E80CF29";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.55500001 0.55500001 0.55500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.37 0.37 0.37 ;
createNode ramp -n "StockPleatedFanLeafSection";
	rename -uid "286A26DC-E341-089F-12F4-65B754338250";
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
createNode bump2d -n "StockPleatedFanLeafStrike";
	rename -uid "7AFC0648-3D45-5568-0614-A69DF83F69A7";
	setAttr ".bd" 0.27000001072883606;
createNode aiStandardSurface -n "StockPleatedFanLeaf";
	rename -uid "1DAF5B03-6447-9BE9-1338-F7BA785B78B4";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.05000000074505806;
	setAttr ".sheen_roughness" 0.4375;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.14000000059604645;
	setAttr ".coat_roughness" 0.37000000476837158;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"paper, pigment and gum\", \"family\": \"printed paper goods\", \"finish\": \"creased by hand\", \"key\": \"PleatedFanLeaf\", \"name\": \"Pleated fan leaf\", \"profile\": {\"chartCm\": [22.0, 9.0, 0.27], \"coat\": 0.14, \"coverage\": 1.0, \"detail\": \"ink\", \"formation\": [12, 4, 0], \"palette\": [\"1b3037\", \"2d535c\", \"9b855a\", \"e8d5a2\"], \"repeat\": \"finite sample\", \"roughRange\": [0.37, 0.74], \"section\": \"sheet\", \"sheen\": 0.05, \"technique\": \"fan\"}, \"source\": \"\", \"structure\": \"painted guard stripes and crescents broken across alternating mountain and valley folds\"}";
createNode shadingEngine -n "StockPleatedFanLeafSG";
	rename -uid "F88791C0-0842-969E-E632-F6B4C05B3883";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "5C321825-DE43-3942-AD1E-F2A29CC4CA09";
createNode polyPlane -n "polyPlane24";
	rename -uid "60A4B729-D847-219D-52C6-A2BF23BF55B0";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex116";
	rename -uid "60B6AE56-C54F-6D94-12AD-D6BD71D76249";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.108 0 ;
	setAttr ".rs" 1416653413;
createNode polyMoveVertex -n "polyMoveVertex117";
	rename -uid "C169D2D9-3C49-FA8F-C46C-FBBF06579830";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.045 0 ;
	setAttr ".pvt" -type "float3" 0 0.108 4.5 ;
	setAttr ".rs" 1081886563;
createNode polyMoveVertex -n "polyMoveVertex118";
	rename -uid "95AA8F17-724E-239E-EE04-32847BD1397B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.018000000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 0.045000002 3.75 ;
	setAttr ".rs" 1088390199;
createNode polyMoveVertex -n "polyMoveVertex119";
	rename -uid "5F5C292A-874A-6B55-0012-C4AE36325307";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.036000000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 0.017999999 3 ;
	setAttr ".rs" 1929558671;
createNode polyMoveVertex -n "polyMoveVertex120";
	rename -uid "A3737B97-FF4A-07D9-24C9-739BCEF42516";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.126 0 ;
	setAttr ".pvt" -type "float3" 0 -0.035999998 -3 ;
	setAttr ".rs" 377535845;
createNode polyMoveVertex -n "polyMoveVertex121";
	rename -uid "26D71209-3949-73A8-9059-2FA70FBFEA3C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.31500000000000006 0 ;
	setAttr ".pvt" -type "float3" 0 -0.126 -3.75 ;
	setAttr ".rs" 972934808;
createNode multiplyDivide -n "StockPleatedFanLeafReading";
	rename -uid "775C3053-094C-A16E-40C7-1CB1D30EB3CD";
	setAttr ".i1" -type "float3" 0.057026573 0.62729818 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "0551D7EA-0F46-A068-7ABF-1DBA3EAB0F1A";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "52900B20-F74A-1B0F-30FF-1EBEB905F223";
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
	setAttr -s 26 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 30 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 933 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 373 ".tx";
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
connectAttr "polyMoveVertex3.out" "StockJacquardLiftCardBenchShape.i";
connectAttr "polyMoveVertex9.out" "StockWheatstoneTelegraphSlipBenchShape.i";
connectAttr "polyMoveVertex13.out" "StockPerforatedSewingCardBenchShape.i";
connectAttr "polyMoveVertex19.out" "StockElectricPenDuplicatingStencilBenchShape.i"
		;
connectAttr "polyMoveVertex22.out" "StockEnamelFacedCallingCardBenchShape.i";
connectAttr "polyMoveVertex28.out" "StockBarytaPhotographicBaseBenchShape.i";
connectAttr "polyMoveVertex34.out" "StockBrushCoatedArtPaperBenchShape.i";
connectAttr "polyMoveVertex40.out" "StockPreparedTracingLinenBenchShape.i";
connectAttr "polyMoveVertex46.out" "StockGlasspaperBenchShape.i";
connectAttr "polyMoveVertex52.out" "StockEmeryClothBenchShape.i";
connectAttr "polyMoveVertex58.out" "StockRougeChargedLeatherBuffBenchShape.i";
connectAttr "polyMoveVertex64.out" "StockBonnetStrawPlaitBenchShape.i";
connectAttr "polyMoveVertex67.out" "StockStrawMarquetrySunburstBenchShape.i";
connectAttr "polyMoveVertex73.out" "StockBrambleBoundSkepWallBenchShape.i";
connectAttr "polyMoveVertex79.out" "StockStrawBottleEnvelopeBenchShape.i";
connectAttr "polyMoveVertex85.out" "StockOpenCaneSeatBenchShape.i";
connectAttr "polyMoveVertex91.out" "StockCrimpedBottleWrapperBenchShape.i";
connectAttr "polyMoveVertex97.out" "StockRuledDaybookLeafBenchShape.i";
connectAttr "polyMoveVertex101.out" "StockScallopedValentineLacePaperBenchShape.i"
		;
connectAttr "polyMoveVertex105.out" "StockDutchGiltBrocadePaperBenchShape.i";
connectAttr "polyMoveVertex109.out" "StockGildedReliefCanvasHangingBenchShape.i"
		;
connectAttr "polyMoveVertex112.out" "StockFeatherCombedPasteboardBenchShape.i";
connectAttr "polyMoveVertex115.out" "StockBlindRuledPhotographMountBenchShape.i"
		;
connectAttr "polyMoveVertex121.out" "StockPleatedFanLeafBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockJacquardLiftCardSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockWheatstoneTelegraphSlipSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPerforatedSewingCardSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockElectricPenDuplicatingStencilSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEnamelFacedCallingCardSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBarytaPhotographicBaseSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBrushCoatedArtPaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPreparedTracingLinenSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockGlasspaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEmeryClothSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockRougeChargedLeatherBuffSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBonnetStrawPlaitSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockStrawMarquetrySunburstSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBrambleBoundSkepWallSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockStrawBottleEnvelopeSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockOpenCaneSeatSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockCrimpedBottleWrapperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockRuledDaybookLeafSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockScallopedValentineLacePaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockDutchGiltBrocadePaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockGildedReliefCanvasHangingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockFeatherCombedPasteboardSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBlindRuledPhotographMountSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPleatedFanLeafSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockJacquardLiftCardSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockWheatstoneTelegraphSlipSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPerforatedSewingCardSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockElectricPenDuplicatingStencilSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEnamelFacedCallingCardSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBarytaPhotographicBaseSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBrushCoatedArtPaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPreparedTracingLinenSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockGlasspaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEmeryClothSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockRougeChargedLeatherBuffSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBonnetStrawPlaitSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockStrawMarquetrySunburstSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBrambleBoundSkepWallSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockStrawBottleEnvelopeSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockOpenCaneSeatSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockCrimpedBottleWrapperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockRuledDaybookLeafSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockScallopedValentineLacePaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockDutchGiltBrocadePaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockGildedReliefCanvasHangingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockFeatherCombedPasteboardSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBlindRuledPhotographMountSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPleatedFanLeafSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "StockJacquardLiftCardFormationChart.o" "StockJacquardLiftCardFormation.uv"
		;
connectAttr "StockJacquardLiftCardFormationChart.ofs" "StockJacquardLiftCardFormation.fs"
		;
connectAttr "StockJacquardLiftCardStriationChart.o" "StockJacquardLiftCardStriation.uv"
		;
connectAttr "StockJacquardLiftCardStriationChart.ofs" "StockJacquardLiftCardStriation.fs"
		;
connectAttr "StockJacquardLiftCardFibreTipsChart.o" "StockJacquardLiftCardFibreTips.uv"
		;
connectAttr "StockJacquardLiftCardFibreTipsChart.ofs" "StockJacquardLiftCardFibreTips.fs"
		;
connectAttr "StockJacquardLiftCardFeltSideChart.o" "StockJacquardLiftCardFeltSide.uv"
		;
connectAttr "StockJacquardLiftCardFeltSideChart.ofs" "StockJacquardLiftCardFeltSide.fs"
		;
connectAttr "StockJacquardLiftCardFeltSide.ocr" "StockJacquardLiftCardFibreEnds.v"
		;
connectAttr "StockJacquardLiftCardShortFibre0.o" "StockJacquardLiftCardShortFibre.i1[0]"
		;
connectAttr "StockJacquardLiftCardShortFibre1.o" "StockJacquardLiftCardShortFibre.i1[1]"
		;
connectAttr "StockJacquardLiftCardShortFibre2.o" "StockJacquardLiftCardShortFibre.i1[2]"
		;
connectAttr "StockJacquardLiftCardFibreTips.ocr" "StockJacquardLiftCardShortFibre0.i1"
		;
connectAttr "StockJacquardLiftCardFibreEnds.ocr" "StockJacquardLiftCardShortFibre1.i1"
		;
connectAttr "StockJacquardLiftCardStriation.ocr" "StockJacquardLiftCardShortFibre2.i1"
		;
connectAttr "StockJacquardLiftCardLiftStripBand0Spacing.o" "StockJacquardLiftCardLiftStripBand0.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand0Spacing.ofs" "StockJacquardLiftCardLiftStripBand0.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand1Spacing.o" "StockJacquardLiftCardLiftStripBand1.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand1Spacing.ofs" "StockJacquardLiftCardLiftStripBand1.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand2Spacing.o" "StockJacquardLiftCardLiftStripBand2.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand2Spacing.ofs" "StockJacquardLiftCardLiftStripBand2.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand3Spacing.o" "StockJacquardLiftCardLiftStripBand3.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand3Spacing.ofs" "StockJacquardLiftCardLiftStripBand3.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand4Spacing.o" "StockJacquardLiftCardLiftStripBand4.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand4Spacing.ofs" "StockJacquardLiftCardLiftStripBand4.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand5Spacing.o" "StockJacquardLiftCardLiftStripBand5.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand5Spacing.ofs" "StockJacquardLiftCardLiftStripBand5.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand6Spacing.o" "StockJacquardLiftCardLiftStripBand6.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand6Spacing.ofs" "StockJacquardLiftCardLiftStripBand6.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand7Spacing.o" "StockJacquardLiftCardLiftStripBand7.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripBand7Spacing.ofs" "StockJacquardLiftCardLiftStripBand7.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripSpacing.o" "StockJacquardLiftCardLiftStrip.uv"
		;
connectAttr "StockJacquardLiftCardLiftStripSpacing.ofs" "StockJacquardLiftCardLiftStrip.fs"
		;
connectAttr "StockJacquardLiftCardLiftStripBand0.oc" "StockJacquardLiftCardLiftStrip.cel[0].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand1.oc" "StockJacquardLiftCardLiftStrip.cel[1].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand2.oc" "StockJacquardLiftCardLiftStrip.cel[2].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand3.oc" "StockJacquardLiftCardLiftStrip.cel[3].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand4.oc" "StockJacquardLiftCardLiftStrip.cel[4].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand5.oc" "StockJacquardLiftCardLiftStrip.cel[5].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand6.oc" "StockJacquardLiftCardLiftStrip.cel[6].ec"
		;
connectAttr "StockJacquardLiftCardLiftStripBand7.oc" "StockJacquardLiftCardLiftStrip.cel[7].ec"
		;
connectAttr "StockJacquardLiftCardPunchSpacing.o" "StockJacquardLiftCardPunch.uv"
		;
connectAttr "StockJacquardLiftCardPunchSpacing.ofs" "StockJacquardLiftCardPunch.fs"
		;
connectAttr "StockJacquardLiftCardPunch.ocr" "StockJacquardLiftCardLiftPattern.i1x"
		;
connectAttr "StockJacquardLiftCardLiftStrip.ocr" "StockJacquardLiftCardLiftPattern.i2x"
		;
connectAttr "StockJacquardLiftCardLiftPattern.ox" "StockJacquardLiftCardThrough.v"
		;
connectAttr "StockJacquardLiftCardLiftPattern.ox" "StockJacquardLiftCardDrawnRim.v"
		;
connectAttr "StockJacquardLiftCardLiftPattern.ox" "StockJacquardLiftCardCompress.v"
		;
connectAttr "StockJacquardLiftCardLiftPattern.ox" "StockJacquardLiftCardCutPulp.v"
		;
connectAttr "StockJacquardLiftCardPress0.o" "StockJacquardLiftCardPress.i1[0]";
connectAttr "StockJacquardLiftCardPress1.o" "StockJacquardLiftCardPress.i1[1]";
connectAttr "StockJacquardLiftCardDrawnRim.ocr" "StockJacquardLiftCardPress0.i1"
		;
connectAttr "StockJacquardLiftCardShortFibre.o1" "StockJacquardLiftCardPress1.i1"
		;
connectAttr "StockJacquardLiftCardImpression0.o" "StockJacquardLiftCardImpression.i1[0]"
		;
connectAttr "StockJacquardLiftCardImpression1.o" "StockJacquardLiftCardImpression.i1[1]"
		;
connectAttr "StockJacquardLiftCardImpression2.o" "StockJacquardLiftCardImpression.i1[2]"
		;
connectAttr "StockJacquardLiftCardImpression3.o" "StockJacquardLiftCardImpression.i1[3]"
		;
connectAttr "StockJacquardLiftCardCutPulp.ocr" "StockJacquardLiftCardImpression0.i1"
		;
connectAttr "StockJacquardLiftCardFormation.ocr" "StockJacquardLiftCardImpression1.i1"
		;
connectAttr "StockJacquardLiftCardStriation.ocr" "StockJacquardLiftCardImpression2.i1"
		;
connectAttr "StockJacquardLiftCardShortFibre.o1" "StockJacquardLiftCardImpression3.i1"
		;
connectAttr "StockJacquardLiftCardContact0.o" "StockJacquardLiftCardContact.i1[0]"
		;
connectAttr "StockJacquardLiftCardContact1.o" "StockJacquardLiftCardContact.i1[1]"
		;
connectAttr "StockJacquardLiftCardContact2.o" "StockJacquardLiftCardContact.i1[2]"
		;
connectAttr "StockJacquardLiftCardContact3.o" "StockJacquardLiftCardContact.i1[3]"
		;
connectAttr "StockJacquardLiftCardPress.o1" "StockJacquardLiftCardContact0.i1";
connectAttr "StockJacquardLiftCardStriation.ocr" "StockJacquardLiftCardContact1.i1"
		;
connectAttr "StockJacquardLiftCardShortFibre.o1" "StockJacquardLiftCardContact2.i1"
		;
connectAttr "StockJacquardLiftCardFormation.ocr" "StockJacquardLiftCardContact3.i1"
		;
connectAttr "StockJacquardLiftCardSizing0.o" "StockJacquardLiftCardSizing.i1[0]"
		;
connectAttr "StockJacquardLiftCardSizing1.o" "StockJacquardLiftCardSizing.i1[1]"
		;
connectAttr "StockJacquardLiftCardSizing2.o" "StockJacquardLiftCardSizing.i1[2]"
		;
connectAttr "StockJacquardLiftCardSizing3.o" "StockJacquardLiftCardSizing.i1[3]"
		;
connectAttr "StockJacquardLiftCardCompress.ocr" "StockJacquardLiftCardSizing0.i1"
		;
connectAttr "StockJacquardLiftCardShortFibre.o1" "StockJacquardLiftCardSizing1.i1"
		;
connectAttr "StockJacquardLiftCardFormation.ocr" "StockJacquardLiftCardSizing2.i1"
		;
connectAttr "StockJacquardLiftCardStriation.ocr" "StockJacquardLiftCardSizing3.i1"
		;
connectAttr "StockJacquardLiftCardImpression.o1" "StockJacquardLiftCardPigment.v"
		;
connectAttr "StockJacquardLiftCardSizing.o1" "StockJacquardLiftCardScatter.v";
connectAttr "StockJacquardLiftCardContact.o1" "StockJacquardLiftCardSection.v";
connectAttr "StockJacquardLiftCardThrough.ocr" "StockJacquardLiftCardOpacity.v";
connectAttr "StockJacquardLiftCardSection.ocr" "StockJacquardLiftCardStrike.bv";
connectAttr "StockJacquardLiftCardPigment.oc" "StockJacquardLiftCard.base_color"
		;
connectAttr "StockJacquardLiftCardScatter.ocr" "StockJacquardLiftCard.specular_roughness"
		;
connectAttr "StockJacquardLiftCardStrike.o" "StockJacquardLiftCard.n";
connectAttr "StockJacquardLiftCardOpacity.oc" "StockJacquardLiftCard.opacity";
connectAttr "StockJacquardLiftCard.out" "StockJacquardLiftCardSG.ss";
connectAttr "StockJacquardLiftCardBenchShape.iog" "StockJacquardLiftCardSG.dsm" 
		-na;
connectAttr "StockJacquardLiftCardSG.msg" "materialInfo1.sg";
connectAttr "StockJacquardLiftCard.widthCm" "polyPlane1.w";
connectAttr "StockJacquardLiftCard.heightCm" "polyPlane1.h";
connectAttr "polyPlane1.out" "polyMoveVertex1.ip";
connectAttr "StockJacquardLiftCardBenchShape.wm" "polyMoveVertex1.mp";
connectAttr "polyMoveVertex1.out" "polyMoveVertex2.ip";
connectAttr "StockJacquardLiftCardBenchShape.wm" "polyMoveVertex2.mp";
connectAttr "polyMoveVertex2.out" "polyMoveVertex3.ip";
connectAttr "StockJacquardLiftCardBenchShape.wm" "polyMoveVertex3.mp";
connectAttr "StockJacquardLiftCardSection.ocr" "StockJacquardLiftCardReading.i1x"
		;
connectAttr "StockJacquardLiftCardScatter.ocr" "StockJacquardLiftCardReading.i1y"
		;
connectAttr "StockJacquardLiftCardOpacity.ocr" "StockJacquardLiftCardReading.i1z"
		;
connectAttr "StockWheatstoneTelegraphSlipFormationChart.o" "StockWheatstoneTelegraphSlipFormation.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipFormationChart.ofs" "StockWheatstoneTelegraphSlipFormation.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipStriationChart.o" "StockWheatstoneTelegraphSlipStriation.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipStriationChart.ofs" "StockWheatstoneTelegraphSlipStriation.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipFibreTipsChart.o" "StockWheatstoneTelegraphSlipFibreTips.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipFibreTipsChart.ofs" "StockWheatstoneTelegraphSlipFibreTips.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipFeltSideChart.o" "StockWheatstoneTelegraphSlipFeltSide.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipFeltSideChart.ofs" "StockWheatstoneTelegraphSlipFeltSide.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipFeltSide.ocr" "StockWheatstoneTelegraphSlipFibreEnds.v"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre0.o" "StockWheatstoneTelegraphSlipShortFibre.i1[0]"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre1.o" "StockWheatstoneTelegraphSlipShortFibre.i1[1]"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre2.o" "StockWheatstoneTelegraphSlipShortFibre.i1[2]"
		;
connectAttr "StockWheatstoneTelegraphSlipFibreTips.ocr" "StockWheatstoneTelegraphSlipShortFibre0.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipFibreEnds.ocr" "StockWheatstoneTelegraphSlipShortFibre1.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipStriation.ocr" "StockWheatstoneTelegraphSlipShortFibre2.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand0Spacing.o" "StockWheatstoneTelegraphSlipHandPerforatorBand0.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand0Spacing.ofs" "StockWheatstoneTelegraphSlipHandPerforatorBand0.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand1Spacing.o" "StockWheatstoneTelegraphSlipHandPerforatorBand1.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand1Spacing.ofs" "StockWheatstoneTelegraphSlipHandPerforatorBand1.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand2Spacing.o" "StockWheatstoneTelegraphSlipHandPerforatorBand2.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand2Spacing.ofs" "StockWheatstoneTelegraphSlipHandPerforatorBand2.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorSpacing.o" "StockWheatstoneTelegraphSlipHandPerforator.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorSpacing.ofs" "StockWheatstoneTelegraphSlipHandPerforator.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand0.oc" "StockWheatstoneTelegraphSlipHandPerforator.cel[0].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand1.oc" "StockWheatstoneTelegraphSlipHandPerforator.cel[1].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand2.oc" "StockWheatstoneTelegraphSlipHandPerforator.cel[2].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipCodeSpacing.o" "StockWheatstoneTelegraphSlipCode.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipCodeSpacing.ofs" "StockWheatstoneTelegraphSlipCode.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipCode.ocr" "StockWheatstoneTelegraphSlipDataHoles.i1x"
		;
connectAttr "StockWheatstoneTelegraphSlipHandPerforator.ocr" "StockWheatstoneTelegraphSlipDataHoles.i2x"
		;
connectAttr "StockWheatstoneTelegraphSlipFeedSpacing.o" "StockWheatstoneTelegraphSlipFeed.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipFeedSpacing.ofs" "StockWheatstoneTelegraphSlipFeed.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0Spacing.o" "StockWheatstoneTelegraphSlipDriveBand0.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0Spacing.ofs" "StockWheatstoneTelegraphSlipDriveBand0.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand1Spacing.o" "StockWheatstoneTelegraphSlipDriveBand1.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand1Spacing.ofs" "StockWheatstoneTelegraphSlipDriveBand1.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveSpacing.o" "StockWheatstoneTelegraphSlipDrive.uv"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveSpacing.ofs" "StockWheatstoneTelegraphSlipDrive.fs"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0.oc" "StockWheatstoneTelegraphSlipDrive.cel[0].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand1.oc" "StockWheatstoneTelegraphSlipDrive.cel[1].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0.oc" "StockWheatstoneTelegraphSlipDrive.cel[2].ec"
		;
connectAttr "StockWheatstoneTelegraphSlipFeed.ocr" "StockWheatstoneTelegraphSlipFeedHoles.i1x"
		;
connectAttr "StockWheatstoneTelegraphSlipDrive.ocr" "StockWheatstoneTelegraphSlipFeedHoles.i2x"
		;
connectAttr "StockWheatstoneTelegraphSlipDataHoles.ox" "StockWheatstoneTelegraphSlipSlip.ft"
		;
connectAttr "StockWheatstoneTelegraphSlipFeedHoles.ox" "StockWheatstoneTelegraphSlipSlip.st"
		;
connectAttr "StockWheatstoneTelegraphSlipDataHoles.ox" "StockWheatstoneTelegraphSlipSlip.ctr"
		;
connectAttr "StockWheatstoneTelegraphSlipFeedHoles.ox" "StockWheatstoneTelegraphSlipSlip.cfr"
		;
connectAttr "StockWheatstoneTelegraphSlipSlip.ocr" "StockWheatstoneTelegraphSlipThrough.v"
		;
connectAttr "StockWheatstoneTelegraphSlipSlip.ocr" "StockWheatstoneTelegraphSlipDrawnRim.v"
		;
connectAttr "StockWheatstoneTelegraphSlipSlip.ocr" "StockWheatstoneTelegraphSlipCompress.v"
		;
connectAttr "StockWheatstoneTelegraphSlipSlip.ocr" "StockWheatstoneTelegraphSlipCutPulp.v"
		;
connectAttr "StockWheatstoneTelegraphSlipPress0.o" "StockWheatstoneTelegraphSlipPress.i1[0]"
		;
connectAttr "StockWheatstoneTelegraphSlipPress1.o" "StockWheatstoneTelegraphSlipPress.i1[1]"
		;
connectAttr "StockWheatstoneTelegraphSlipDrawnRim.ocr" "StockWheatstoneTelegraphSlipPress0.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre.o1" "StockWheatstoneTelegraphSlipPress1.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipImpression0.o" "StockWheatstoneTelegraphSlipImpression.i1[0]"
		;
connectAttr "StockWheatstoneTelegraphSlipImpression1.o" "StockWheatstoneTelegraphSlipImpression.i1[1]"
		;
connectAttr "StockWheatstoneTelegraphSlipImpression2.o" "StockWheatstoneTelegraphSlipImpression.i1[2]"
		;
connectAttr "StockWheatstoneTelegraphSlipImpression3.o" "StockWheatstoneTelegraphSlipImpression.i1[3]"
		;
connectAttr "StockWheatstoneTelegraphSlipCutPulp.ocr" "StockWheatstoneTelegraphSlipImpression0.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipFormation.ocr" "StockWheatstoneTelegraphSlipImpression1.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipStriation.ocr" "StockWheatstoneTelegraphSlipImpression2.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre.o1" "StockWheatstoneTelegraphSlipImpression3.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipContact0.o" "StockWheatstoneTelegraphSlipContact.i1[0]"
		;
connectAttr "StockWheatstoneTelegraphSlipContact1.o" "StockWheatstoneTelegraphSlipContact.i1[1]"
		;
connectAttr "StockWheatstoneTelegraphSlipContact2.o" "StockWheatstoneTelegraphSlipContact.i1[2]"
		;
connectAttr "StockWheatstoneTelegraphSlipContact3.o" "StockWheatstoneTelegraphSlipContact.i1[3]"
		;
connectAttr "StockWheatstoneTelegraphSlipPress.o1" "StockWheatstoneTelegraphSlipContact0.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipStriation.ocr" "StockWheatstoneTelegraphSlipContact1.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre.o1" "StockWheatstoneTelegraphSlipContact2.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipFormation.ocr" "StockWheatstoneTelegraphSlipContact3.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipSizing0.o" "StockWheatstoneTelegraphSlipSizing.i1[0]"
		;
connectAttr "StockWheatstoneTelegraphSlipSizing1.o" "StockWheatstoneTelegraphSlipSizing.i1[1]"
		;
connectAttr "StockWheatstoneTelegraphSlipSizing2.o" "StockWheatstoneTelegraphSlipSizing.i1[2]"
		;
connectAttr "StockWheatstoneTelegraphSlipSizing3.o" "StockWheatstoneTelegraphSlipSizing.i1[3]"
		;
connectAttr "StockWheatstoneTelegraphSlipCompress.ocr" "StockWheatstoneTelegraphSlipSizing0.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipShortFibre.o1" "StockWheatstoneTelegraphSlipSizing1.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipFormation.ocr" "StockWheatstoneTelegraphSlipSizing2.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipStriation.ocr" "StockWheatstoneTelegraphSlipSizing3.i1"
		;
connectAttr "StockWheatstoneTelegraphSlipImpression.o1" "StockWheatstoneTelegraphSlipPigment.v"
		;
connectAttr "StockWheatstoneTelegraphSlipSizing.o1" "StockWheatstoneTelegraphSlipScatter.v"
		;
connectAttr "StockWheatstoneTelegraphSlipContact.o1" "StockWheatstoneTelegraphSlipSection.v"
		;
connectAttr "StockWheatstoneTelegraphSlipThrough.ocr" "StockWheatstoneTelegraphSlipOpacity.v"
		;
connectAttr "StockWheatstoneTelegraphSlipSection.ocr" "StockWheatstoneTelegraphSlipStrike.bv"
		;
connectAttr "StockWheatstoneTelegraphSlipPigment.oc" "StockWheatstoneTelegraphSlip.base_color"
		;
connectAttr "StockWheatstoneTelegraphSlipScatter.ocr" "StockWheatstoneTelegraphSlip.specular_roughness"
		;
connectAttr "StockWheatstoneTelegraphSlipStrike.o" "StockWheatstoneTelegraphSlip.n"
		;
connectAttr "StockWheatstoneTelegraphSlipOpacity.oc" "StockWheatstoneTelegraphSlip.opacity"
		;
connectAttr "StockWheatstoneTelegraphSlip.out" "StockWheatstoneTelegraphSlipSG.ss"
		;
connectAttr "StockWheatstoneTelegraphSlipBenchShape.iog" "StockWheatstoneTelegraphSlipSG.dsm"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSG.msg" "materialInfo2.sg";
connectAttr "StockWheatstoneTelegraphSlip.widthCm" "polyPlane2.w";
connectAttr "StockWheatstoneTelegraphSlip.heightCm" "polyPlane2.h";
connectAttr "polyPlane2.out" "polyMoveVertex4.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex4.mp";
connectAttr "polyMoveVertex4.out" "polyMoveVertex5.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex5.mp";
connectAttr "polyMoveVertex5.out" "polyMoveVertex6.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex6.mp";
connectAttr "polyMoveVertex6.out" "polyMoveVertex7.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex7.mp";
connectAttr "polyMoveVertex7.out" "polyMoveVertex8.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex8.mp";
connectAttr "polyMoveVertex8.out" "polyMoveVertex9.ip";
connectAttr "StockWheatstoneTelegraphSlipBenchShape.wm" "polyMoveVertex9.mp";
connectAttr "StockWheatstoneTelegraphSlipSection.ocr" "StockWheatstoneTelegraphSlipReading.i1x"
		;
connectAttr "StockWheatstoneTelegraphSlipScatter.ocr" "StockWheatstoneTelegraphSlipReading.i1y"
		;
connectAttr "StockWheatstoneTelegraphSlipOpacity.ocr" "StockWheatstoneTelegraphSlipReading.i1z"
		;
connectAttr "StockPerforatedSewingCardFormationChart.o" "StockPerforatedSewingCardFormation.uv"
		;
connectAttr "StockPerforatedSewingCardFormationChart.ofs" "StockPerforatedSewingCardFormation.fs"
		;
connectAttr "StockPerforatedSewingCardStriationChart.o" "StockPerforatedSewingCardStriation.uv"
		;
connectAttr "StockPerforatedSewingCardStriationChart.ofs" "StockPerforatedSewingCardStriation.fs"
		;
connectAttr "StockPerforatedSewingCardFibreTipsChart.o" "StockPerforatedSewingCardFibreTips.uv"
		;
connectAttr "StockPerforatedSewingCardFibreTipsChart.ofs" "StockPerforatedSewingCardFibreTips.fs"
		;
connectAttr "StockPerforatedSewingCardFeltSideChart.o" "StockPerforatedSewingCardFeltSide.uv"
		;
connectAttr "StockPerforatedSewingCardFeltSideChart.ofs" "StockPerforatedSewingCardFeltSide.fs"
		;
connectAttr "StockPerforatedSewingCardFeltSide.ocr" "StockPerforatedSewingCardFibreEnds.v"
		;
connectAttr "StockPerforatedSewingCardShortFibre0.o" "StockPerforatedSewingCardShortFibre.i1[0]"
		;
connectAttr "StockPerforatedSewingCardShortFibre1.o" "StockPerforatedSewingCardShortFibre.i1[1]"
		;
connectAttr "StockPerforatedSewingCardShortFibre2.o" "StockPerforatedSewingCardShortFibre.i1[2]"
		;
connectAttr "StockPerforatedSewingCardFibreTips.ocr" "StockPerforatedSewingCardShortFibre0.i1"
		;
connectAttr "StockPerforatedSewingCardFibreEnds.ocr" "StockPerforatedSewingCardShortFibre1.i1"
		;
connectAttr "StockPerforatedSewingCardStriation.ocr" "StockPerforatedSewingCardShortFibre2.i1"
		;
connectAttr "StockPerforatedSewingCardPiercingSpacing.o" "StockPerforatedSewingCardPiercing.uv"
		;
connectAttr "StockPerforatedSewingCardPiercingSpacing.ofs" "StockPerforatedSewingCardPiercing.fs"
		;
connectAttr "StockPerforatedSewingCardPiercing.ocr" "StockPerforatedSewingCardThrough.v"
		;
connectAttr "StockPerforatedSewingCardPiercing.ocr" "StockPerforatedSewingCardDrawnRim.v"
		;
connectAttr "StockPerforatedSewingCardPiercing.ocr" "StockPerforatedSewingCardCompress.v"
		;
connectAttr "StockPerforatedSewingCardPiercing.ocr" "StockPerforatedSewingCardCutPulp.v"
		;
connectAttr "StockPerforatedSewingCardPress0.o" "StockPerforatedSewingCardPress.i1[0]"
		;
connectAttr "StockPerforatedSewingCardPress1.o" "StockPerforatedSewingCardPress.i1[1]"
		;
connectAttr "StockPerforatedSewingCardDrawnRim.ocr" "StockPerforatedSewingCardPress0.i1"
		;
connectAttr "StockPerforatedSewingCardShortFibre.o1" "StockPerforatedSewingCardPress1.i1"
		;
connectAttr "StockPerforatedSewingCardImpression0.o" "StockPerforatedSewingCardImpression.i1[0]"
		;
connectAttr "StockPerforatedSewingCardImpression1.o" "StockPerforatedSewingCardImpression.i1[1]"
		;
connectAttr "StockPerforatedSewingCardImpression2.o" "StockPerforatedSewingCardImpression.i1[2]"
		;
connectAttr "StockPerforatedSewingCardImpression3.o" "StockPerforatedSewingCardImpression.i1[3]"
		;
connectAttr "StockPerforatedSewingCardCutPulp.ocr" "StockPerforatedSewingCardImpression0.i1"
		;
connectAttr "StockPerforatedSewingCardFormation.ocr" "StockPerforatedSewingCardImpression1.i1"
		;
connectAttr "StockPerforatedSewingCardStriation.ocr" "StockPerforatedSewingCardImpression2.i1"
		;
connectAttr "StockPerforatedSewingCardShortFibre.o1" "StockPerforatedSewingCardImpression3.i1"
		;
connectAttr "StockPerforatedSewingCardContact0.o" "StockPerforatedSewingCardContact.i1[0]"
		;
connectAttr "StockPerforatedSewingCardContact1.o" "StockPerforatedSewingCardContact.i1[1]"
		;
connectAttr "StockPerforatedSewingCardContact2.o" "StockPerforatedSewingCardContact.i1[2]"
		;
connectAttr "StockPerforatedSewingCardContact3.o" "StockPerforatedSewingCardContact.i1[3]"
		;
connectAttr "StockPerforatedSewingCardPress.o1" "StockPerforatedSewingCardContact0.i1"
		;
connectAttr "StockPerforatedSewingCardStriation.ocr" "StockPerforatedSewingCardContact1.i1"
		;
connectAttr "StockPerforatedSewingCardShortFibre.o1" "StockPerforatedSewingCardContact2.i1"
		;
connectAttr "StockPerforatedSewingCardFormation.ocr" "StockPerforatedSewingCardContact3.i1"
		;
connectAttr "StockPerforatedSewingCardSizing0.o" "StockPerforatedSewingCardSizing.i1[0]"
		;
connectAttr "StockPerforatedSewingCardSizing1.o" "StockPerforatedSewingCardSizing.i1[1]"
		;
connectAttr "StockPerforatedSewingCardSizing2.o" "StockPerforatedSewingCardSizing.i1[2]"
		;
connectAttr "StockPerforatedSewingCardSizing3.o" "StockPerforatedSewingCardSizing.i1[3]"
		;
connectAttr "StockPerforatedSewingCardCompress.ocr" "StockPerforatedSewingCardSizing0.i1"
		;
connectAttr "StockPerforatedSewingCardShortFibre.o1" "StockPerforatedSewingCardSizing1.i1"
		;
connectAttr "StockPerforatedSewingCardFormation.ocr" "StockPerforatedSewingCardSizing2.i1"
		;
connectAttr "StockPerforatedSewingCardStriation.ocr" "StockPerforatedSewingCardSizing3.i1"
		;
connectAttr "StockPerforatedSewingCardImpression.o1" "StockPerforatedSewingCardPigment.v"
		;
connectAttr "StockPerforatedSewingCardSizing.o1" "StockPerforatedSewingCardScatter.v"
		;
connectAttr "StockPerforatedSewingCardContact.o1" "StockPerforatedSewingCardSection.v"
		;
connectAttr "StockPerforatedSewingCardThrough.ocr" "StockPerforatedSewingCardOpacity.v"
		;
connectAttr "StockPerforatedSewingCardSection.ocr" "StockPerforatedSewingCardStrike.bv"
		;
connectAttr "StockPerforatedSewingCardPigment.oc" "StockPerforatedSewingCard.base_color"
		;
connectAttr "StockPerforatedSewingCardScatter.ocr" "StockPerforatedSewingCard.specular_roughness"
		;
connectAttr "StockPerforatedSewingCardStrike.o" "StockPerforatedSewingCard.n";
connectAttr "StockPerforatedSewingCardOpacity.oc" "StockPerforatedSewingCard.opacity"
		;
connectAttr "StockPerforatedSewingCard.out" "StockPerforatedSewingCardSG.ss";
connectAttr "StockPerforatedSewingCardBenchShape.iog" "StockPerforatedSewingCardSG.dsm"
		 -na;
connectAttr "StockPerforatedSewingCardSG.msg" "materialInfo3.sg";
connectAttr "StockPerforatedSewingCard.widthCm" "polyPlane3.w";
connectAttr "StockPerforatedSewingCard.heightCm" "polyPlane3.h";
connectAttr "polyPlane3.out" "polyMoveVertex10.ip";
connectAttr "StockPerforatedSewingCardBenchShape.wm" "polyMoveVertex10.mp";
connectAttr "polyMoveVertex10.out" "polyMoveVertex11.ip";
connectAttr "StockPerforatedSewingCardBenchShape.wm" "polyMoveVertex11.mp";
connectAttr "polyMoveVertex11.out" "polyMoveVertex12.ip";
connectAttr "StockPerforatedSewingCardBenchShape.wm" "polyMoveVertex12.mp";
connectAttr "polyMoveVertex12.out" "polyMoveVertex13.ip";
connectAttr "StockPerforatedSewingCardBenchShape.wm" "polyMoveVertex13.mp";
connectAttr "StockPerforatedSewingCardSection.ocr" "StockPerforatedSewingCardReading.i1x"
		;
connectAttr "StockPerforatedSewingCardScatter.ocr" "StockPerforatedSewingCardReading.i1y"
		;
connectAttr "StockPerforatedSewingCardOpacity.ocr" "StockPerforatedSewingCardReading.i1z"
		;
connectAttr "StockElectricPenDuplicatingStencilFormationChart.o" "StockElectricPenDuplicatingStencilFormation.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilFormationChart.ofs" "StockElectricPenDuplicatingStencilFormation.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilStriationChart.o" "StockElectricPenDuplicatingStencilStriation.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilStriationChart.ofs" "StockElectricPenDuplicatingStencilStriation.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilFibreTipsChart.o" "StockElectricPenDuplicatingStencilFibreTips.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilFibreTipsChart.ofs" "StockElectricPenDuplicatingStencilFibreTips.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilFeltSideChart.o" "StockElectricPenDuplicatingStencilFeltSide.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilFeltSideChart.ofs" "StockElectricPenDuplicatingStencilFeltSide.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilFeltSide.ocr" "StockElectricPenDuplicatingStencilFibreEnds.v"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre0.o" "StockElectricPenDuplicatingStencilShortFibre.i1[0]"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre1.o" "StockElectricPenDuplicatingStencilShortFibre.i1[1]"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre2.o" "StockElectricPenDuplicatingStencilShortFibre.i1[2]"
		;
connectAttr "StockElectricPenDuplicatingStencilFibreTips.ocr" "StockElectricPenDuplicatingStencilShortFibre0.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilFibreEnds.ocr" "StockElectricPenDuplicatingStencilShortFibre1.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilStriation.ocr" "StockElectricPenDuplicatingStencilShortFibre2.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilPenStrokeSpacing.o" "StockElectricPenDuplicatingStencilPenStroke.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilPenStrokeSpacing.ofs" "StockElectricPenDuplicatingStencilPenStroke.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilPinSpacing.o" "StockElectricPenDuplicatingStencilPin.uv"
		;
connectAttr "StockElectricPenDuplicatingStencilPinSpacing.ofs" "StockElectricPenDuplicatingStencilPin.fs"
		;
connectAttr "StockElectricPenDuplicatingStencilPenStroke.ocr" "StockElectricPenDuplicatingStencilPath.v"
		;
connectAttr "StockElectricPenDuplicatingStencilPin.ocr" "StockElectricPenDuplicatingStencilTransfer.i1x"
		;
connectAttr "StockElectricPenDuplicatingStencilPath.ocr" "StockElectricPenDuplicatingStencilTransfer.i2x"
		;
connectAttr "StockElectricPenDuplicatingStencilTransfer.ox" "StockElectricPenDuplicatingStencilThrough.v"
		;
connectAttr "StockElectricPenDuplicatingStencilTransfer.ox" "StockElectricPenDuplicatingStencilDrawnRim.v"
		;
connectAttr "StockElectricPenDuplicatingStencilTransfer.ox" "StockElectricPenDuplicatingStencilCompress.v"
		;
connectAttr "StockElectricPenDuplicatingStencilTransfer.ox" "StockElectricPenDuplicatingStencilCutPulp.v"
		;
connectAttr "StockElectricPenDuplicatingStencilPress0.o" "StockElectricPenDuplicatingStencilPress.i1[0]"
		;
connectAttr "StockElectricPenDuplicatingStencilPress1.o" "StockElectricPenDuplicatingStencilPress.i1[1]"
		;
connectAttr "StockElectricPenDuplicatingStencilDrawnRim.ocr" "StockElectricPenDuplicatingStencilPress0.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre.o1" "StockElectricPenDuplicatingStencilPress1.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilImpression0.o" "StockElectricPenDuplicatingStencilImpression.i1[0]"
		;
connectAttr "StockElectricPenDuplicatingStencilImpression1.o" "StockElectricPenDuplicatingStencilImpression.i1[1]"
		;
connectAttr "StockElectricPenDuplicatingStencilImpression2.o" "StockElectricPenDuplicatingStencilImpression.i1[2]"
		;
connectAttr "StockElectricPenDuplicatingStencilImpression3.o" "StockElectricPenDuplicatingStencilImpression.i1[3]"
		;
connectAttr "StockElectricPenDuplicatingStencilCutPulp.ocr" "StockElectricPenDuplicatingStencilImpression0.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilFormation.ocr" "StockElectricPenDuplicatingStencilImpression1.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilStriation.ocr" "StockElectricPenDuplicatingStencilImpression2.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre.o1" "StockElectricPenDuplicatingStencilImpression3.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilContact0.o" "StockElectricPenDuplicatingStencilContact.i1[0]"
		;
connectAttr "StockElectricPenDuplicatingStencilContact1.o" "StockElectricPenDuplicatingStencilContact.i1[1]"
		;
connectAttr "StockElectricPenDuplicatingStencilContact2.o" "StockElectricPenDuplicatingStencilContact.i1[2]"
		;
connectAttr "StockElectricPenDuplicatingStencilContact3.o" "StockElectricPenDuplicatingStencilContact.i1[3]"
		;
connectAttr "StockElectricPenDuplicatingStencilPress.o1" "StockElectricPenDuplicatingStencilContact0.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilStriation.ocr" "StockElectricPenDuplicatingStencilContact1.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre.o1" "StockElectricPenDuplicatingStencilContact2.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilFormation.ocr" "StockElectricPenDuplicatingStencilContact3.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilSizing0.o" "StockElectricPenDuplicatingStencilSizing.i1[0]"
		;
connectAttr "StockElectricPenDuplicatingStencilSizing1.o" "StockElectricPenDuplicatingStencilSizing.i1[1]"
		;
connectAttr "StockElectricPenDuplicatingStencilSizing2.o" "StockElectricPenDuplicatingStencilSizing.i1[2]"
		;
connectAttr "StockElectricPenDuplicatingStencilSizing3.o" "StockElectricPenDuplicatingStencilSizing.i1[3]"
		;
connectAttr "StockElectricPenDuplicatingStencilCompress.ocr" "StockElectricPenDuplicatingStencilSizing0.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilShortFibre.o1" "StockElectricPenDuplicatingStencilSizing1.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilFormation.ocr" "StockElectricPenDuplicatingStencilSizing2.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilStriation.ocr" "StockElectricPenDuplicatingStencilSizing3.i1"
		;
connectAttr "StockElectricPenDuplicatingStencilImpression.o1" "StockElectricPenDuplicatingStencilPigment.v"
		;
connectAttr "StockElectricPenDuplicatingStencilSizing.o1" "StockElectricPenDuplicatingStencilScatter.v"
		;
connectAttr "StockElectricPenDuplicatingStencilContact.o1" "StockElectricPenDuplicatingStencilSection.v"
		;
connectAttr "StockElectricPenDuplicatingStencilThrough.ocr" "StockElectricPenDuplicatingStencilOpacity.v"
		;
connectAttr "StockElectricPenDuplicatingStencilSection.ocr" "StockElectricPenDuplicatingStencilStrike.bv"
		;
connectAttr "StockElectricPenDuplicatingStencilPigment.oc" "StockElectricPenDuplicatingStencil.base_color"
		;
connectAttr "StockElectricPenDuplicatingStencilScatter.ocr" "StockElectricPenDuplicatingStencil.specular_roughness"
		;
connectAttr "StockElectricPenDuplicatingStencilStrike.o" "StockElectricPenDuplicatingStencil.n"
		;
connectAttr "StockElectricPenDuplicatingStencilOpacity.oc" "StockElectricPenDuplicatingStencil.opacity"
		;
connectAttr "StockElectricPenDuplicatingStencil.out" "StockElectricPenDuplicatingStencilSG.ss"
		;
connectAttr "StockElectricPenDuplicatingStencilBenchShape.iog" "StockElectricPenDuplicatingStencilSG.dsm"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSG.msg" "materialInfo4.sg";
connectAttr "StockElectricPenDuplicatingStencil.widthCm" "polyPlane4.w";
connectAttr "StockElectricPenDuplicatingStencil.heightCm" "polyPlane4.h";
connectAttr "polyPlane4.out" "polyMoveVertex14.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex14.mp"
		;
connectAttr "polyMoveVertex14.out" "polyMoveVertex15.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex15.mp"
		;
connectAttr "polyMoveVertex15.out" "polyMoveVertex16.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex16.mp"
		;
connectAttr "polyMoveVertex16.out" "polyMoveVertex17.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex17.mp"
		;
connectAttr "polyMoveVertex17.out" "polyMoveVertex18.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex18.mp"
		;
connectAttr "polyMoveVertex18.out" "polyMoveVertex19.ip";
connectAttr "StockElectricPenDuplicatingStencilBenchShape.wm" "polyMoveVertex19.mp"
		;
connectAttr "StockElectricPenDuplicatingStencilSection.ocr" "StockElectricPenDuplicatingStencilReading.i1x"
		;
connectAttr "StockElectricPenDuplicatingStencilScatter.ocr" "StockElectricPenDuplicatingStencilReading.i1y"
		;
connectAttr "StockElectricPenDuplicatingStencilOpacity.ocr" "StockElectricPenDuplicatingStencilReading.i1z"
		;
connectAttr "StockEnamelFacedCallingCardFormationChart.o" "StockEnamelFacedCallingCardFormation.uv"
		;
connectAttr "StockEnamelFacedCallingCardFormationChart.ofs" "StockEnamelFacedCallingCardFormation.fs"
		;
connectAttr "StockEnamelFacedCallingCardStriationChart.o" "StockEnamelFacedCallingCardStriation.uv"
		;
connectAttr "StockEnamelFacedCallingCardStriationChart.ofs" "StockEnamelFacedCallingCardStriation.fs"
		;
connectAttr "StockEnamelFacedCallingCardFibreTipsChart.o" "StockEnamelFacedCallingCardFibreTips.uv"
		;
connectAttr "StockEnamelFacedCallingCardFibreTipsChart.ofs" "StockEnamelFacedCallingCardFibreTips.fs"
		;
connectAttr "StockEnamelFacedCallingCardFeltSideChart.o" "StockEnamelFacedCallingCardFeltSide.uv"
		;
connectAttr "StockEnamelFacedCallingCardFeltSideChart.ofs" "StockEnamelFacedCallingCardFeltSide.fs"
		;
connectAttr "StockEnamelFacedCallingCardFeltSide.ocr" "StockEnamelFacedCallingCardFibreEnds.v"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre0.o" "StockEnamelFacedCallingCardShortFibre.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre1.o" "StockEnamelFacedCallingCardShortFibre.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre2.o" "StockEnamelFacedCallingCardShortFibre.i1[2]"
		;
connectAttr "StockEnamelFacedCallingCardFibreTips.ocr" "StockEnamelFacedCallingCardShortFibre0.i1"
		;
connectAttr "StockEnamelFacedCallingCardFibreEnds.ocr" "StockEnamelFacedCallingCardShortFibre1.i1"
		;
connectAttr "StockEnamelFacedCallingCardStriation.ocr" "StockEnamelFacedCallingCardShortFibre2.i1"
		;
connectAttr "StockEnamelFacedCallingCardPlatenSpacing.o" "StockEnamelFacedCallingCardPlaten.uv"
		;
connectAttr "StockEnamelFacedCallingCardPlatenSpacing.ofs" "StockEnamelFacedCallingCardPlaten.fs"
		;
connectAttr "StockEnamelFacedCallingCardPigmentCloudChart.o" "StockEnamelFacedCallingCardPigmentCloud.uv"
		;
connectAttr "StockEnamelFacedCallingCardPigmentCloudChart.ofs" "StockEnamelFacedCallingCardPigmentCloud.fs"
		;
connectAttr "StockEnamelFacedCallingCardPigmentCloud.ocr" "StockEnamelFacedCallingCardVoids.v"
		;
connectAttr "StockEnamelFacedCallingCardIvory0.o" "StockEnamelFacedCallingCardIvory.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardIvory1.o" "StockEnamelFacedCallingCardIvory.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardPlaten.ocr" "StockEnamelFacedCallingCardIvory0.i1"
		;
connectAttr "StockEnamelFacedCallingCardVoids.ocr" "StockEnamelFacedCallingCardIvory1.i1"
		;
connectAttr "StockEnamelFacedCallingCardGlaze0.o" "StockEnamelFacedCallingCardGlaze.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardGlaze1.o" "StockEnamelFacedCallingCardGlaze.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardPlaten.ocr" "StockEnamelFacedCallingCardGlaze0.i1"
		;
connectAttr "StockEnamelFacedCallingCardVoids.ocr" "StockEnamelFacedCallingCardGlaze1.i1"
		;
connectAttr "StockEnamelFacedCallingCardImpression0.o" "StockEnamelFacedCallingCardImpression.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardImpression1.o" "StockEnamelFacedCallingCardImpression.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardImpression2.o" "StockEnamelFacedCallingCardImpression.i1[2]"
		;
connectAttr "StockEnamelFacedCallingCardImpression3.o" "StockEnamelFacedCallingCardImpression.i1[3]"
		;
connectAttr "StockEnamelFacedCallingCardIvory.o1" "StockEnamelFacedCallingCardImpression0.i1"
		;
connectAttr "StockEnamelFacedCallingCardFormation.ocr" "StockEnamelFacedCallingCardImpression1.i1"
		;
connectAttr "StockEnamelFacedCallingCardStriation.ocr" "StockEnamelFacedCallingCardImpression2.i1"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre.o1" "StockEnamelFacedCallingCardImpression3.i1"
		;
connectAttr "StockEnamelFacedCallingCardContact0.o" "StockEnamelFacedCallingCardContact.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardContact1.o" "StockEnamelFacedCallingCardContact.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardContact2.o" "StockEnamelFacedCallingCardContact.i1[2]"
		;
connectAttr "StockEnamelFacedCallingCardContact3.o" "StockEnamelFacedCallingCardContact.i1[3]"
		;
connectAttr "StockEnamelFacedCallingCardPlaten.ocr" "StockEnamelFacedCallingCardContact0.i1"
		;
connectAttr "StockEnamelFacedCallingCardStriation.ocr" "StockEnamelFacedCallingCardContact1.i1"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre.o1" "StockEnamelFacedCallingCardContact2.i1"
		;
connectAttr "StockEnamelFacedCallingCardFormation.ocr" "StockEnamelFacedCallingCardContact3.i1"
		;
connectAttr "StockEnamelFacedCallingCardSizing0.o" "StockEnamelFacedCallingCardSizing.i1[0]"
		;
connectAttr "StockEnamelFacedCallingCardSizing1.o" "StockEnamelFacedCallingCardSizing.i1[1]"
		;
connectAttr "StockEnamelFacedCallingCardSizing2.o" "StockEnamelFacedCallingCardSizing.i1[2]"
		;
connectAttr "StockEnamelFacedCallingCardSizing3.o" "StockEnamelFacedCallingCardSizing.i1[3]"
		;
connectAttr "StockEnamelFacedCallingCardGlaze.o1" "StockEnamelFacedCallingCardSizing0.i1"
		;
connectAttr "StockEnamelFacedCallingCardShortFibre.o1" "StockEnamelFacedCallingCardSizing1.i1"
		;
connectAttr "StockEnamelFacedCallingCardFormation.ocr" "StockEnamelFacedCallingCardSizing2.i1"
		;
connectAttr "StockEnamelFacedCallingCardStriation.ocr" "StockEnamelFacedCallingCardSizing3.i1"
		;
connectAttr "StockEnamelFacedCallingCardImpression.o1" "StockEnamelFacedCallingCardPigment.v"
		;
connectAttr "StockEnamelFacedCallingCardSizing.o1" "StockEnamelFacedCallingCardScatter.v"
		;
connectAttr "StockEnamelFacedCallingCardContact.o1" "StockEnamelFacedCallingCardSection.v"
		;
connectAttr "StockEnamelFacedCallingCardSection.ocr" "StockEnamelFacedCallingCardStrike.bv"
		;
connectAttr "StockEnamelFacedCallingCardPigment.oc" "StockEnamelFacedCallingCard.base_color"
		;
connectAttr "StockEnamelFacedCallingCardScatter.ocr" "StockEnamelFacedCallingCard.specular_roughness"
		;
connectAttr "StockEnamelFacedCallingCardStrike.o" "StockEnamelFacedCallingCard.n"
		;
connectAttr "StockEnamelFacedCallingCard.out" "StockEnamelFacedCallingCardSG.ss"
		;
connectAttr "StockEnamelFacedCallingCardBenchShape.iog" "StockEnamelFacedCallingCardSG.dsm"
		 -na;
connectAttr "StockEnamelFacedCallingCardSG.msg" "materialInfo5.sg";
connectAttr "StockEnamelFacedCallingCard.widthCm" "polyPlane5.w";
connectAttr "StockEnamelFacedCallingCard.heightCm" "polyPlane5.h";
connectAttr "polyPlane5.out" "polyMoveVertex20.ip";
connectAttr "StockEnamelFacedCallingCardBenchShape.wm" "polyMoveVertex20.mp";
connectAttr "polyMoveVertex20.out" "polyMoveVertex21.ip";
connectAttr "StockEnamelFacedCallingCardBenchShape.wm" "polyMoveVertex21.mp";
connectAttr "polyMoveVertex21.out" "polyMoveVertex22.ip";
connectAttr "StockEnamelFacedCallingCardBenchShape.wm" "polyMoveVertex22.mp";
connectAttr "StockEnamelFacedCallingCardSection.ocr" "StockEnamelFacedCallingCardReading.i1x"
		;
connectAttr "StockEnamelFacedCallingCardScatter.ocr" "StockEnamelFacedCallingCardReading.i1y"
		;
connectAttr "StockBarytaPhotographicBaseFormationChart.o" "StockBarytaPhotographicBaseFormation.uv"
		;
connectAttr "StockBarytaPhotographicBaseFormationChart.ofs" "StockBarytaPhotographicBaseFormation.fs"
		;
connectAttr "StockBarytaPhotographicBaseStriationChart.o" "StockBarytaPhotographicBaseStriation.uv"
		;
connectAttr "StockBarytaPhotographicBaseStriationChart.ofs" "StockBarytaPhotographicBaseStriation.fs"
		;
connectAttr "StockBarytaPhotographicBaseFibreTipsChart.o" "StockBarytaPhotographicBaseFibreTips.uv"
		;
connectAttr "StockBarytaPhotographicBaseFibreTipsChart.ofs" "StockBarytaPhotographicBaseFibreTips.fs"
		;
connectAttr "StockBarytaPhotographicBaseCrushedDustChart.o" "StockBarytaPhotographicBaseCrushedDust.uv"
		;
connectAttr "StockBarytaPhotographicBaseCrushedDustChart.ofs" "StockBarytaPhotographicBaseCrushedDust.fs"
		;
connectAttr "StockBarytaPhotographicBaseCrushedDust.ocr" "StockBarytaPhotographicBaseMineralEdges.v"
		;
connectAttr "StockBarytaPhotographicBaseMineralEdges.ocr" "StockBarytaPhotographicBaseFines.c1r"
		;
connectAttr "StockBarytaPhotographicBaseFibreTips.ocr" "StockBarytaPhotographicBaseFines.c2r"
		;
connectAttr "StockBarytaPhotographicBaseStriation.ocr" "StockBarytaPhotographicBaseFines.b"
		;
connectAttr "StockBarytaPhotographicBaseWhitingChart.o" "StockBarytaPhotographicBaseWhiting.uv"
		;
connectAttr "StockBarytaPhotographicBaseWhitingChart.ofs" "StockBarytaPhotographicBaseWhiting.fs"
		;
connectAttr "StockBarytaPhotographicBaseCoatingBathChart.o" "StockBarytaPhotographicBaseCoatingBath.uv"
		;
connectAttr "StockBarytaPhotographicBaseCoatingBathChart.ofs" "StockBarytaPhotographicBaseCoatingBath.fs"
		;
connectAttr "StockBarytaPhotographicBaseCoatingBath.ocr" "StockBarytaPhotographicBaseSuspension.v"
		;
connectAttr "StockBarytaPhotographicBaseDeposit0.o" "StockBarytaPhotographicBaseDeposit.i1[0]"
		;
connectAttr "StockBarytaPhotographicBaseDeposit1.o" "StockBarytaPhotographicBaseDeposit.i1[1]"
		;
connectAttr "StockBarytaPhotographicBaseSuspension.ocr" "StockBarytaPhotographicBaseDeposit0.i1"
		;
connectAttr "StockBarytaPhotographicBaseWhiting.ocr" "StockBarytaPhotographicBaseDeposit1.i1"
		;
connectAttr "StockBarytaPhotographicBaseDeposit.o1" "StockBarytaPhotographicBaseGelatin.v"
		;
connectAttr "StockBarytaPhotographicBaseSurface0.o" "StockBarytaPhotographicBaseSurface.i1[0]"
		;
connectAttr "StockBarytaPhotographicBaseSurface1.o" "StockBarytaPhotographicBaseSurface.i1[1]"
		;
connectAttr "StockBarytaPhotographicBaseWhiting.ocr" "StockBarytaPhotographicBaseSurface0.i1"
		;
connectAttr "StockBarytaPhotographicBaseSuspension.ocr" "StockBarytaPhotographicBaseSurface1.i1"
		;
connectAttr "StockBarytaPhotographicBaseImpression0.o" "StockBarytaPhotographicBaseImpression.i1[0]"
		;
connectAttr "StockBarytaPhotographicBaseImpression1.o" "StockBarytaPhotographicBaseImpression.i1[1]"
		;
connectAttr "StockBarytaPhotographicBaseImpression2.o" "StockBarytaPhotographicBaseImpression.i1[2]"
		;
connectAttr "StockBarytaPhotographicBaseImpression3.o" "StockBarytaPhotographicBaseImpression.i1[3]"
		;
connectAttr "StockBarytaPhotographicBaseDeposit.o1" "StockBarytaPhotographicBaseImpression0.i1"
		;
connectAttr "StockBarytaPhotographicBaseFormation.ocr" "StockBarytaPhotographicBaseImpression1.i1"
		;
connectAttr "StockBarytaPhotographicBaseStriation.ocr" "StockBarytaPhotographicBaseImpression2.i1"
		;
connectAttr "StockBarytaPhotographicBaseFines.opr" "StockBarytaPhotographicBaseImpression3.i1"
		;
connectAttr "StockBarytaPhotographicBaseContact0.o" "StockBarytaPhotographicBaseContact.i1[0]"
		;
connectAttr "StockBarytaPhotographicBaseContact1.o" "StockBarytaPhotographicBaseContact.i1[1]"
		;
connectAttr "StockBarytaPhotographicBaseContact2.o" "StockBarytaPhotographicBaseContact.i1[2]"
		;
connectAttr "StockBarytaPhotographicBaseContact3.o" "StockBarytaPhotographicBaseContact.i1[3]"
		;
connectAttr "StockBarytaPhotographicBaseGelatin.ocr" "StockBarytaPhotographicBaseContact0.i1"
		;
connectAttr "StockBarytaPhotographicBaseStriation.ocr" "StockBarytaPhotographicBaseContact1.i1"
		;
connectAttr "StockBarytaPhotographicBaseFines.opr" "StockBarytaPhotographicBaseContact2.i1"
		;
connectAttr "StockBarytaPhotographicBaseFormation.ocr" "StockBarytaPhotographicBaseContact3.i1"
		;
connectAttr "StockBarytaPhotographicBaseSizing0.o" "StockBarytaPhotographicBaseSizing.i1[0]"
		;
connectAttr "StockBarytaPhotographicBaseSizing1.o" "StockBarytaPhotographicBaseSizing.i1[1]"
		;
connectAttr "StockBarytaPhotographicBaseSizing2.o" "StockBarytaPhotographicBaseSizing.i1[2]"
		;
connectAttr "StockBarytaPhotographicBaseSizing3.o" "StockBarytaPhotographicBaseSizing.i1[3]"
		;
connectAttr "StockBarytaPhotographicBaseSurface.o1" "StockBarytaPhotographicBaseSizing0.i1"
		;
connectAttr "StockBarytaPhotographicBaseFines.opr" "StockBarytaPhotographicBaseSizing1.i1"
		;
connectAttr "StockBarytaPhotographicBaseFormation.ocr" "StockBarytaPhotographicBaseSizing2.i1"
		;
connectAttr "StockBarytaPhotographicBaseStriation.ocr" "StockBarytaPhotographicBaseSizing3.i1"
		;
connectAttr "StockBarytaPhotographicBaseImpression.o1" "StockBarytaPhotographicBasePigment.v"
		;
connectAttr "StockBarytaPhotographicBaseSizing.o1" "StockBarytaPhotographicBaseScatter.v"
		;
connectAttr "StockBarytaPhotographicBaseContact.o1" "StockBarytaPhotographicBaseSection.v"
		;
connectAttr "StockBarytaPhotographicBaseSection.ocr" "StockBarytaPhotographicBaseStrike.bv"
		;
connectAttr "StockBarytaPhotographicBasePigment.oc" "StockBarytaPhotographicBase.base_color"
		;
connectAttr "StockBarytaPhotographicBaseScatter.ocr" "StockBarytaPhotographicBase.specular_roughness"
		;
connectAttr "StockBarytaPhotographicBaseStrike.o" "StockBarytaPhotographicBase.n"
		;
connectAttr "StockBarytaPhotographicBase.out" "StockBarytaPhotographicBaseSG.ss"
		;
connectAttr "StockBarytaPhotographicBaseBenchShape.iog" "StockBarytaPhotographicBaseSG.dsm"
		 -na;
connectAttr "StockBarytaPhotographicBaseSG.msg" "materialInfo6.sg";
connectAttr "StockBarytaPhotographicBase.widthCm" "polyPlane6.w";
connectAttr "StockBarytaPhotographicBase.heightCm" "polyPlane6.h";
connectAttr "polyPlane6.out" "polyMoveVertex23.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex23.mp";
connectAttr "polyMoveVertex23.out" "polyMoveVertex24.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex24.mp";
connectAttr "polyMoveVertex24.out" "polyMoveVertex25.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex25.mp";
connectAttr "polyMoveVertex25.out" "polyMoveVertex26.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex26.mp";
connectAttr "polyMoveVertex26.out" "polyMoveVertex27.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex27.mp";
connectAttr "polyMoveVertex27.out" "polyMoveVertex28.ip";
connectAttr "StockBarytaPhotographicBaseBenchShape.wm" "polyMoveVertex28.mp";
connectAttr "StockBarytaPhotographicBaseSection.ocr" "StockBarytaPhotographicBaseReading.i1x"
		;
connectAttr "StockBarytaPhotographicBaseScatter.ocr" "StockBarytaPhotographicBaseReading.i1y"
		;
connectAttr "StockBrushCoatedArtPaperFormationChart.o" "StockBrushCoatedArtPaperFormation.uv"
		;
connectAttr "StockBrushCoatedArtPaperFormationChart.ofs" "StockBrushCoatedArtPaperFormation.fs"
		;
connectAttr "StockBrushCoatedArtPaperStriationChart.o" "StockBrushCoatedArtPaperStriation.uv"
		;
connectAttr "StockBrushCoatedArtPaperStriationChart.ofs" "StockBrushCoatedArtPaperStriation.fs"
		;
connectAttr "StockBrushCoatedArtPaperFibreTipsChart.o" "StockBrushCoatedArtPaperFibreTips.uv"
		;
connectAttr "StockBrushCoatedArtPaperFibreTipsChart.ofs" "StockBrushCoatedArtPaperFibreTips.fs"
		;
connectAttr "StockBrushCoatedArtPaperFeltSideChart.o" "StockBrushCoatedArtPaperFeltSide.uv"
		;
connectAttr "StockBrushCoatedArtPaperFeltSideChart.ofs" "StockBrushCoatedArtPaperFeltSide.fs"
		;
connectAttr "StockBrushCoatedArtPaperFeltSide.ocr" "StockBrushCoatedArtPaperFibreEnds.v"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre0.o" "StockBrushCoatedArtPaperShortFibre.i1[0]"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre1.o" "StockBrushCoatedArtPaperShortFibre.i1[1]"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre2.o" "StockBrushCoatedArtPaperShortFibre.i1[2]"
		;
connectAttr "StockBrushCoatedArtPaperFibreTips.ocr" "StockBrushCoatedArtPaperShortFibre0.i1"
		;
connectAttr "StockBrushCoatedArtPaperFibreEnds.ocr" "StockBrushCoatedArtPaperShortFibre1.i1"
		;
connectAttr "StockBrushCoatedArtPaperStriation.ocr" "StockBrushCoatedArtPaperShortFibre2.i1"
		;
connectAttr "StockBrushCoatedArtPaperOverlapSpacing.o" "StockBrushCoatedArtPaperOverlap.uv"
		;
connectAttr "StockBrushCoatedArtPaperOverlapSpacing.ofs" "StockBrushCoatedArtPaperOverlap.fs"
		;
connectAttr "StockBrushCoatedArtPaperDressingChart.o" "StockBrushCoatedArtPaperDressing.uv"
		;
connectAttr "StockBrushCoatedArtPaperDressingChart.ofs" "StockBrushCoatedArtPaperDressing.fs"
		;
connectAttr "StockBrushCoatedArtPaperOverlap.ocr" "StockBrushCoatedArtPaperCrests.v"
		;
connectAttr "StockBrushCoatedArtPaperCrests.ocr" "StockBrushCoatedArtPaperClay.c1r"
		;
connectAttr "StockBrushCoatedArtPaperDressing.ocr" "StockBrushCoatedArtPaperClay.c2r"
		;
connectAttr "StockBrushCoatedArtPaperFormation.ocr" "StockBrushCoatedArtPaperClay.b"
		;
connectAttr "StockBrushCoatedArtPaperBrushDraw0.o" "StockBrushCoatedArtPaperBrushDraw.i1[0]"
		;
connectAttr "StockBrushCoatedArtPaperBrushDraw1.o" "StockBrushCoatedArtPaperBrushDraw.i1[1]"
		;
connectAttr "StockBrushCoatedArtPaperClay.opr" "StockBrushCoatedArtPaperBrushDraw0.i1"
		;
connectAttr "StockBrushCoatedArtPaperOverlap.ocr" "StockBrushCoatedArtPaperBrushDraw1.i1"
		;
connectAttr "StockBrushCoatedArtPaperImpression0.o" "StockBrushCoatedArtPaperImpression.i1[0]"
		;
connectAttr "StockBrushCoatedArtPaperImpression1.o" "StockBrushCoatedArtPaperImpression.i1[1]"
		;
connectAttr "StockBrushCoatedArtPaperImpression2.o" "StockBrushCoatedArtPaperImpression.i1[2]"
		;
connectAttr "StockBrushCoatedArtPaperImpression3.o" "StockBrushCoatedArtPaperImpression.i1[3]"
		;
connectAttr "StockBrushCoatedArtPaperBrushDraw.o1" "StockBrushCoatedArtPaperImpression0.i1"
		;
connectAttr "StockBrushCoatedArtPaperFormation.ocr" "StockBrushCoatedArtPaperImpression1.i1"
		;
connectAttr "StockBrushCoatedArtPaperStriation.ocr" "StockBrushCoatedArtPaperImpression2.i1"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre.o1" "StockBrushCoatedArtPaperImpression3.i1"
		;
connectAttr "StockBrushCoatedArtPaperContact0.o" "StockBrushCoatedArtPaperContact.i1[0]"
		;
connectAttr "StockBrushCoatedArtPaperContact1.o" "StockBrushCoatedArtPaperContact.i1[1]"
		;
connectAttr "StockBrushCoatedArtPaperContact2.o" "StockBrushCoatedArtPaperContact.i1[2]"
		;
connectAttr "StockBrushCoatedArtPaperContact3.o" "StockBrushCoatedArtPaperContact.i1[3]"
		;
connectAttr "StockBrushCoatedArtPaperClay.opr" "StockBrushCoatedArtPaperContact0.i1"
		;
connectAttr "StockBrushCoatedArtPaperStriation.ocr" "StockBrushCoatedArtPaperContact1.i1"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre.o1" "StockBrushCoatedArtPaperContact2.i1"
		;
connectAttr "StockBrushCoatedArtPaperFormation.ocr" "StockBrushCoatedArtPaperContact3.i1"
		;
connectAttr "StockBrushCoatedArtPaperSizing0.o" "StockBrushCoatedArtPaperSizing.i1[0]"
		;
connectAttr "StockBrushCoatedArtPaperSizing1.o" "StockBrushCoatedArtPaperSizing.i1[1]"
		;
connectAttr "StockBrushCoatedArtPaperSizing2.o" "StockBrushCoatedArtPaperSizing.i1[2]"
		;
connectAttr "StockBrushCoatedArtPaperSizing3.o" "StockBrushCoatedArtPaperSizing.i1[3]"
		;
connectAttr "StockBrushCoatedArtPaperCrests.ocr" "StockBrushCoatedArtPaperSizing0.i1"
		;
connectAttr "StockBrushCoatedArtPaperShortFibre.o1" "StockBrushCoatedArtPaperSizing1.i1"
		;
connectAttr "StockBrushCoatedArtPaperFormation.ocr" "StockBrushCoatedArtPaperSizing2.i1"
		;
connectAttr "StockBrushCoatedArtPaperStriation.ocr" "StockBrushCoatedArtPaperSizing3.i1"
		;
connectAttr "StockBrushCoatedArtPaperImpression.o1" "StockBrushCoatedArtPaperPigment.v"
		;
connectAttr "StockBrushCoatedArtPaperSizing.o1" "StockBrushCoatedArtPaperScatter.v"
		;
connectAttr "StockBrushCoatedArtPaperContact.o1" "StockBrushCoatedArtPaperSection.v"
		;
connectAttr "StockBrushCoatedArtPaperSection.ocr" "StockBrushCoatedArtPaperStrike.bv"
		;
connectAttr "StockBrushCoatedArtPaperPigment.oc" "StockBrushCoatedArtPaper.base_color"
		;
connectAttr "StockBrushCoatedArtPaperScatter.ocr" "StockBrushCoatedArtPaper.specular_roughness"
		;
connectAttr "StockBrushCoatedArtPaperStrike.o" "StockBrushCoatedArtPaper.n";
connectAttr "StockBrushCoatedArtPaper.out" "StockBrushCoatedArtPaperSG.ss";
connectAttr "StockBrushCoatedArtPaperBenchShape.iog" "StockBrushCoatedArtPaperSG.dsm"
		 -na;
connectAttr "StockBrushCoatedArtPaperSG.msg" "materialInfo7.sg";
connectAttr "StockBrushCoatedArtPaper.widthCm" "polyPlane7.w";
connectAttr "StockBrushCoatedArtPaper.heightCm" "polyPlane7.h";
connectAttr "polyPlane7.out" "polyMoveVertex29.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex29.mp";
connectAttr "polyMoveVertex29.out" "polyMoveVertex30.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex30.mp";
connectAttr "polyMoveVertex30.out" "polyMoveVertex31.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex31.mp";
connectAttr "polyMoveVertex31.out" "polyMoveVertex32.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex32.mp";
connectAttr "polyMoveVertex32.out" "polyMoveVertex33.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex33.mp";
connectAttr "polyMoveVertex33.out" "polyMoveVertex34.ip";
connectAttr "StockBrushCoatedArtPaperBenchShape.wm" "polyMoveVertex34.mp";
connectAttr "StockBrushCoatedArtPaperSection.ocr" "StockBrushCoatedArtPaperReading.i1x"
		;
connectAttr "StockBrushCoatedArtPaperScatter.ocr" "StockBrushCoatedArtPaperReading.i1y"
		;
connectAttr "StockPreparedTracingLinenFormationChart.o" "StockPreparedTracingLinenFormation.uv"
		;
connectAttr "StockPreparedTracingLinenFormationChart.ofs" "StockPreparedTracingLinenFormation.fs"
		;
connectAttr "StockPreparedTracingLinenStriationChart.o" "StockPreparedTracingLinenStriation.uv"
		;
connectAttr "StockPreparedTracingLinenStriationChart.ofs" "StockPreparedTracingLinenStriation.fs"
		;
connectAttr "StockPreparedTracingLinenFibreTipsChart.o" "StockPreparedTracingLinenFibreTips.uv"
		;
connectAttr "StockPreparedTracingLinenFibreTipsChart.ofs" "StockPreparedTracingLinenFibreTips.fs"
		;
connectAttr "StockPreparedTracingLinenLoomEndSpacing.o" "StockPreparedTracingLinenLoomEnd.uv"
		;
connectAttr "StockPreparedTracingLinenLoomEndSpacing.ofs" "StockPreparedTracingLinenLoomEnd.fs"
		;
connectAttr "StockPreparedTracingLinenLoomPickSpacing.o" "StockPreparedTracingLinenLoomPick.uv"
		;
connectAttr "StockPreparedTracingLinenLoomPickSpacing.ofs" "StockPreparedTracingLinenLoomPick.fs"
		;
connectAttr "StockPreparedTracingLinenTwillLift0Spacing.o" "StockPreparedTracingLinenTwillLift0.uv"
		;
connectAttr "StockPreparedTracingLinenTwillLift0Spacing.ofs" "StockPreparedTracingLinenTwillLift0.fs"
		;
connectAttr "StockPreparedTracingLinenTwillLift1Spacing.o" "StockPreparedTracingLinenTwillLift1.uv"
		;
connectAttr "StockPreparedTracingLinenTwillLift1Spacing.ofs" "StockPreparedTracingLinenTwillLift1.fs"
		;
connectAttr "StockPreparedTracingLinenTwillLift2Spacing.o" "StockPreparedTracingLinenTwillLift2.uv"
		;
connectAttr "StockPreparedTracingLinenTwillLift2Spacing.ofs" "StockPreparedTracingLinenTwillLift2.fs"
		;
connectAttr "StockPreparedTracingLinenTwillLift3Spacing.o" "StockPreparedTracingLinenTwillLift3.uv"
		;
connectAttr "StockPreparedTracingLinenTwillLift3Spacing.ofs" "StockPreparedTracingLinenTwillLift3.fs"
		;
connectAttr "StockPreparedTracingLinenTwillShuttleSpacing.o" "StockPreparedTracingLinenTwillShuttle.uv"
		;
connectAttr "StockPreparedTracingLinenTwillShuttleSpacing.ofs" "StockPreparedTracingLinenTwillShuttle.fs"
		;
connectAttr "StockPreparedTracingLinenTwillLift0.oc" "StockPreparedTracingLinenTwillShuttle.cel[0].ec"
		;
connectAttr "StockPreparedTracingLinenTwillLift1.oc" "StockPreparedTracingLinenTwillShuttle.cel[1].ec"
		;
connectAttr "StockPreparedTracingLinenTwillLift2.oc" "StockPreparedTracingLinenTwillShuttle.cel[2].ec"
		;
connectAttr "StockPreparedTracingLinenTwillLift3.oc" "StockPreparedTracingLinenTwillShuttle.cel[3].ec"
		;
connectAttr "StockPreparedTracingLinenLoomEnd.ocr" "StockPreparedTracingLinenFloat.c1r"
		;
connectAttr "StockPreparedTracingLinenLoomPick.ocr" "StockPreparedTracingLinenFloat.c2r"
		;
connectAttr "StockPreparedTracingLinenTwillShuttle.ocr" "StockPreparedTracingLinenFloat.b"
		;
connectAttr "StockPreparedTracingLinenThread0.o" "StockPreparedTracingLinenThread.i1[0]"
		;
connectAttr "StockPreparedTracingLinenThread1.o" "StockPreparedTracingLinenThread.i1[1]"
		;
connectAttr "StockPreparedTracingLinenFloat.opr" "StockPreparedTracingLinenThread0.i1"
		;
connectAttr "StockPreparedTracingLinenFibreTips.ocr" "StockPreparedTracingLinenThread1.i1"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift0Spacing.o" "StockPreparedTracingLinenLinenLiftLift0.uv"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift0Spacing.ofs" "StockPreparedTracingLinenLinenLiftLift0.fs"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift1Spacing.o" "StockPreparedTracingLinenLinenLiftLift1.uv"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift1Spacing.ofs" "StockPreparedTracingLinenLinenLiftLift1.fs"
		;
connectAttr "StockPreparedTracingLinenLinenLiftShuttleSpacing.o" "StockPreparedTracingLinenLinenLiftShuttle.uv"
		;
connectAttr "StockPreparedTracingLinenLinenLiftShuttleSpacing.ofs" "StockPreparedTracingLinenLinenLiftShuttle.fs"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift0.oc" "StockPreparedTracingLinenLinenLiftShuttle.cel[0].ec"
		;
connectAttr "StockPreparedTracingLinenLinenLiftLift1.oc" "StockPreparedTracingLinenLinenLiftShuttle.cel[1].ec"
		;
connectAttr "StockPreparedTracingLinenLinenEndSpacing.o" "StockPreparedTracingLinenLinenEnd.uv"
		;
connectAttr "StockPreparedTracingLinenLinenEndSpacing.ofs" "StockPreparedTracingLinenLinenEnd.fs"
		;
connectAttr "StockPreparedTracingLinenLinenPickSpacing.o" "StockPreparedTracingLinenLinenPick.uv"
		;
connectAttr "StockPreparedTracingLinenLinenPickSpacing.ofs" "StockPreparedTracingLinenLinenPick.fs"
		;
connectAttr "StockPreparedTracingLinenLinenEnd.ocr" "StockPreparedTracingLinenLinenInterlace.c1r"
		;
connectAttr "StockPreparedTracingLinenLinenPick.ocr" "StockPreparedTracingLinenLinenInterlace.c2r"
		;
connectAttr "StockPreparedTracingLinenLinenLiftShuttle.ocr" "StockPreparedTracingLinenLinenInterlace.b"
		;
connectAttr "StockPreparedTracingLinenLinenInterlace.opr" "StockPreparedTracingLinenFilling.v"
		;
connectAttr "StockPreparedTracingLinenStarchChart.o" "StockPreparedTracingLinenStarch.uv"
		;
connectAttr "StockPreparedTracingLinenStarchChart.ofs" "StockPreparedTracingLinenStarch.fs"
		;
connectAttr "StockPreparedTracingLinenCalender0.o" "StockPreparedTracingLinenCalender.i1[0]"
		;
connectAttr "StockPreparedTracingLinenCalender1.o" "StockPreparedTracingLinenCalender.i1[1]"
		;
connectAttr "StockPreparedTracingLinenFilling.ocr" "StockPreparedTracingLinenCalender0.i1"
		;
connectAttr "StockPreparedTracingLinenStarch.ocr" "StockPreparedTracingLinenCalender1.i1"
		;
connectAttr "StockPreparedTracingLinenStarch.ocr" "StockPreparedTracingLinenDressed.c1r"
		;
connectAttr "StockPreparedTracingLinenFilling.ocr" "StockPreparedTracingLinenDressed.c2r"
		;
connectAttr "StockPreparedTracingLinenLinenInterlace.opr" "StockPreparedTracingLinenDressed.b"
		;
connectAttr "StockPreparedTracingLinenImpression0.o" "StockPreparedTracingLinenImpression.i1[0]"
		;
connectAttr "StockPreparedTracingLinenImpression1.o" "StockPreparedTracingLinenImpression.i1[1]"
		;
connectAttr "StockPreparedTracingLinenImpression2.o" "StockPreparedTracingLinenImpression.i1[2]"
		;
connectAttr "StockPreparedTracingLinenImpression3.o" "StockPreparedTracingLinenImpression.i1[3]"
		;
connectAttr "StockPreparedTracingLinenLinenInterlace.opr" "StockPreparedTracingLinenImpression0.i1"
		;
connectAttr "StockPreparedTracingLinenFormation.ocr" "StockPreparedTracingLinenImpression1.i1"
		;
connectAttr "StockPreparedTracingLinenStriation.ocr" "StockPreparedTracingLinenImpression2.i1"
		;
connectAttr "StockPreparedTracingLinenThread.o1" "StockPreparedTracingLinenImpression3.i1"
		;
connectAttr "StockPreparedTracingLinenContact0.o" "StockPreparedTracingLinenContact.i1[0]"
		;
connectAttr "StockPreparedTracingLinenContact1.o" "StockPreparedTracingLinenContact.i1[1]"
		;
connectAttr "StockPreparedTracingLinenContact2.o" "StockPreparedTracingLinenContact.i1[2]"
		;
connectAttr "StockPreparedTracingLinenContact3.o" "StockPreparedTracingLinenContact.i1[3]"
		;
connectAttr "StockPreparedTracingLinenCalender.o1" "StockPreparedTracingLinenContact0.i1"
		;
connectAttr "StockPreparedTracingLinenStriation.ocr" "StockPreparedTracingLinenContact1.i1"
		;
connectAttr "StockPreparedTracingLinenThread.o1" "StockPreparedTracingLinenContact2.i1"
		;
connectAttr "StockPreparedTracingLinenFormation.ocr" "StockPreparedTracingLinenContact3.i1"
		;
connectAttr "StockPreparedTracingLinenSizing0.o" "StockPreparedTracingLinenSizing.i1[0]"
		;
connectAttr "StockPreparedTracingLinenSizing1.o" "StockPreparedTracingLinenSizing.i1[1]"
		;
connectAttr "StockPreparedTracingLinenSizing2.o" "StockPreparedTracingLinenSizing.i1[2]"
		;
connectAttr "StockPreparedTracingLinenSizing3.o" "StockPreparedTracingLinenSizing.i1[3]"
		;
connectAttr "StockPreparedTracingLinenDressed.opr" "StockPreparedTracingLinenSizing0.i1"
		;
connectAttr "StockPreparedTracingLinenThread.o1" "StockPreparedTracingLinenSizing1.i1"
		;
connectAttr "StockPreparedTracingLinenFormation.ocr" "StockPreparedTracingLinenSizing2.i1"
		;
connectAttr "StockPreparedTracingLinenStriation.ocr" "StockPreparedTracingLinenSizing3.i1"
		;
connectAttr "StockPreparedTracingLinenImpression.o1" "StockPreparedTracingLinenPigment.v"
		;
connectAttr "StockPreparedTracingLinenSizing.o1" "StockPreparedTracingLinenScatter.v"
		;
connectAttr "StockPreparedTracingLinenContact.o1" "StockPreparedTracingLinenSection.v"
		;
connectAttr "StockPreparedTracingLinenClarity0.o" "StockPreparedTracingLinenClarity.i1[0]"
		;
connectAttr "StockPreparedTracingLinenClarity1.o" "StockPreparedTracingLinenClarity.i1[1]"
		;
connectAttr "StockPreparedTracingLinenClarity2.o" "StockPreparedTracingLinenClarity.i1[2]"
		;
connectAttr "StockPreparedTracingLinenFormation.ocr" "StockPreparedTracingLinenClarity0.i1"
		;
connectAttr "StockPreparedTracingLinenStriation.ocr" "StockPreparedTracingLinenClarity1.i1"
		;
connectAttr "StockPreparedTracingLinenCalender.o1" "StockPreparedTracingLinenClarity2.i1"
		;
connectAttr "StockPreparedTracingLinenClarity.o1" "StockPreparedTracingLinenOpacity.v"
		;
connectAttr "StockPreparedTracingLinenSection.ocr" "StockPreparedTracingLinenStrike.bv"
		;
connectAttr "StockPreparedTracingLinenPigment.oc" "StockPreparedTracingLinen.base_color"
		;
connectAttr "StockPreparedTracingLinenScatter.ocr" "StockPreparedTracingLinen.specular_roughness"
		;
connectAttr "StockPreparedTracingLinenStrike.o" "StockPreparedTracingLinen.n";
connectAttr "StockPreparedTracingLinenOpacity.oc" "StockPreparedTracingLinen.opacity"
		;
connectAttr "StockPreparedTracingLinen.out" "StockPreparedTracingLinenSG.ss";
connectAttr "StockPreparedTracingLinenBenchShape.iog" "StockPreparedTracingLinenSG.dsm"
		 -na;
connectAttr "StockPreparedTracingLinenSG.msg" "materialInfo8.sg";
connectAttr "StockPreparedTracingLinen.widthCm" "polyPlane8.w";
connectAttr "StockPreparedTracingLinen.heightCm" "polyPlane8.h";
connectAttr "polyPlane8.out" "polyMoveVertex35.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex35.mp";
connectAttr "polyMoveVertex35.out" "polyMoveVertex36.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex36.mp";
connectAttr "polyMoveVertex36.out" "polyMoveVertex37.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex37.mp";
connectAttr "polyMoveVertex37.out" "polyMoveVertex38.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex38.mp";
connectAttr "polyMoveVertex38.out" "polyMoveVertex39.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex39.mp";
connectAttr "polyMoveVertex39.out" "polyMoveVertex40.ip";
connectAttr "StockPreparedTracingLinenBenchShape.wm" "polyMoveVertex40.mp";
connectAttr "StockPreparedTracingLinenSection.ocr" "StockPreparedTracingLinenReading.i1x"
		;
connectAttr "StockPreparedTracingLinenScatter.ocr" "StockPreparedTracingLinenReading.i1y"
		;
connectAttr "StockPreparedTracingLinenOpacity.ocr" "StockPreparedTracingLinenReading.i1z"
		;
connectAttr "StockGlasspaperFormationChart.o" "StockGlasspaperFormation.uv";
connectAttr "StockGlasspaperFormationChart.ofs" "StockGlasspaperFormation.fs";
connectAttr "StockGlasspaperStriationChart.o" "StockGlasspaperStriation.uv";
connectAttr "StockGlasspaperStriationChart.ofs" "StockGlasspaperStriation.fs";
connectAttr "StockGlasspaperFibreTipsChart.o" "StockGlasspaperFibreTips.uv";
connectAttr "StockGlasspaperFibreTipsChart.ofs" "StockGlasspaperFibreTips.fs";
connectAttr "StockGlasspaperFeltSideChart.o" "StockGlasspaperFeltSide.uv";
connectAttr "StockGlasspaperFeltSideChart.ofs" "StockGlasspaperFeltSide.fs";
connectAttr "StockGlasspaperFeltSide.ocr" "StockGlasspaperFibreEnds.v";
connectAttr "StockGlasspaperShortFibre0.o" "StockGlasspaperShortFibre.i1[0]";
connectAttr "StockGlasspaperShortFibre1.o" "StockGlasspaperShortFibre.i1[1]";
connectAttr "StockGlasspaperShortFibre2.o" "StockGlasspaperShortFibre.i1[2]";
connectAttr "StockGlasspaperFibreTips.ocr" "StockGlasspaperShortFibre0.i1";
connectAttr "StockGlasspaperFibreEnds.ocr" "StockGlasspaperShortFibre1.i1";
connectAttr "StockGlasspaperStriation.ocr" "StockGlasspaperShortFibre2.i1";
connectAttr "StockGlasspaperFacetSpacing.o" "StockGlasspaperFacet.uv";
connectAttr "StockGlasspaperFacetSpacing.ofs" "StockGlasspaperFacet.fs";
connectAttr "StockGlasspaperCleavageSpacing.o" "StockGlasspaperCleavage.uv";
connectAttr "StockGlasspaperCleavageSpacing.ofs" "StockGlasspaperCleavage.fs";
connectAttr "StockGlasspaperFacet.ocr" "StockGlasspaperFracture.ft";
connectAttr "StockGlasspaperCleavage.ocr" "StockGlasspaperFracture.st";
connectAttr "StockGlasspaperFacet.ocr" "StockGlasspaperFracture.ctr";
connectAttr "StockGlasspaperCleavage.ocr" "StockGlasspaperFracture.cfr";
connectAttr "StockGlasspaperFacet.ocr" "StockGlasspaperGrit.c1r";
connectAttr "StockGlasspaperFracture.ocr" "StockGlasspaperGrit.c2r";
connectAttr "StockGlasspaperFormation.ocr" "StockGlasspaperGrit.b";
connectAttr "StockGlasspaperGrit.opr" "StockGlasspaperSplinters.v";
connectAttr "StockGlasspaperSizeChart.o" "StockGlasspaperSize.uv";
connectAttr "StockGlasspaperSizeChart.ofs" "StockGlasspaperSize.fs";
connectAttr "StockGlasspaperGrit.opr" "StockGlasspaperEmbedded.c1r";
connectAttr "StockGlasspaperCleavage.ocr" "StockGlasspaperEmbedded.c2r";
connectAttr "StockGlasspaperSize.ocr" "StockGlasspaperEmbedded.b";
connectAttr "StockGlasspaperGlass0.o" "StockGlasspaperGlass.i1[0]";
connectAttr "StockGlasspaperGlass1.o" "StockGlasspaperGlass.i1[1]";
connectAttr "StockGlasspaperEmbedded.opr" "StockGlasspaperGlass0.i1";
connectAttr "StockGlasspaperSplinters.ocr" "StockGlasspaperGlass1.i1";
connectAttr "StockGlasspaperImpression0.o" "StockGlasspaperImpression.i1[0]";
connectAttr "StockGlasspaperImpression1.o" "StockGlasspaperImpression.i1[1]";
connectAttr "StockGlasspaperImpression2.o" "StockGlasspaperImpression.i1[2]";
connectAttr "StockGlasspaperImpression3.o" "StockGlasspaperImpression.i1[3]";
connectAttr "StockGlasspaperGlass.o1" "StockGlasspaperImpression0.i1";
connectAttr "StockGlasspaperFormation.ocr" "StockGlasspaperImpression1.i1";
connectAttr "StockGlasspaperStriation.ocr" "StockGlasspaperImpression2.i1";
connectAttr "StockGlasspaperShortFibre.o1" "StockGlasspaperImpression3.i1";
connectAttr "StockGlasspaperContact0.o" "StockGlasspaperContact.i1[0]";
connectAttr "StockGlasspaperContact1.o" "StockGlasspaperContact.i1[1]";
connectAttr "StockGlasspaperContact2.o" "StockGlasspaperContact.i1[2]";
connectAttr "StockGlasspaperContact3.o" "StockGlasspaperContact.i1[3]";
connectAttr "StockGlasspaperEmbedded.opr" "StockGlasspaperContact0.i1";
connectAttr "StockGlasspaperStriation.ocr" "StockGlasspaperContact1.i1";
connectAttr "StockGlasspaperShortFibre.o1" "StockGlasspaperContact2.i1";
connectAttr "StockGlasspaperFormation.ocr" "StockGlasspaperContact3.i1";
connectAttr "StockGlasspaperSizing0.o" "StockGlasspaperSizing.i1[0]";
connectAttr "StockGlasspaperSizing1.o" "StockGlasspaperSizing.i1[1]";
connectAttr "StockGlasspaperSizing2.o" "StockGlasspaperSizing.i1[2]";
connectAttr "StockGlasspaperSizing3.o" "StockGlasspaperSizing.i1[3]";
connectAttr "StockGlasspaperSplinters.ocr" "StockGlasspaperSizing0.i1";
connectAttr "StockGlasspaperShortFibre.o1" "StockGlasspaperSizing1.i1";
connectAttr "StockGlasspaperFormation.ocr" "StockGlasspaperSizing2.i1";
connectAttr "StockGlasspaperStriation.ocr" "StockGlasspaperSizing3.i1";
connectAttr "StockGlasspaperImpression.o1" "StockGlasspaperPigment.v";
connectAttr "StockGlasspaperSizing.o1" "StockGlasspaperScatter.v";
connectAttr "StockGlasspaperContact.o1" "StockGlasspaperSection.v";
connectAttr "StockGlasspaperSection.ocr" "StockGlasspaperStrike.bv";
connectAttr "StockGlasspaperPigment.oc" "StockGlasspaper.base_color";
connectAttr "StockGlasspaperScatter.ocr" "StockGlasspaper.specular_roughness";
connectAttr "StockGlasspaperStrike.o" "StockGlasspaper.n";
connectAttr "StockGlasspaper.out" "StockGlasspaperSG.ss";
connectAttr "StockGlasspaperBenchShape.iog" "StockGlasspaperSG.dsm" -na;
connectAttr "StockGlasspaperSG.msg" "materialInfo9.sg";
connectAttr "StockGlasspaper.widthCm" "polyPlane9.w";
connectAttr "StockGlasspaper.heightCm" "polyPlane9.h";
connectAttr "polyPlane9.out" "polyMoveVertex41.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex41.mp";
connectAttr "polyMoveVertex41.out" "polyMoveVertex42.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex42.mp";
connectAttr "polyMoveVertex42.out" "polyMoveVertex43.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex43.mp";
connectAttr "polyMoveVertex43.out" "polyMoveVertex44.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex44.mp";
connectAttr "polyMoveVertex44.out" "polyMoveVertex45.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex45.mp";
connectAttr "polyMoveVertex45.out" "polyMoveVertex46.ip";
connectAttr "StockGlasspaperBenchShape.wm" "polyMoveVertex46.mp";
connectAttr "StockGlasspaperSection.ocr" "StockGlasspaperReading.i1x";
connectAttr "StockGlasspaperScatter.ocr" "StockGlasspaperReading.i1y";
connectAttr "StockEmeryClothFormationChart.o" "StockEmeryClothFormation.uv";
connectAttr "StockEmeryClothFormationChart.ofs" "StockEmeryClothFormation.fs";
connectAttr "StockEmeryClothStriationChart.o" "StockEmeryClothStriation.uv";
connectAttr "StockEmeryClothStriationChart.ofs" "StockEmeryClothStriation.fs";
connectAttr "StockEmeryClothFibreTipsChart.o" "StockEmeryClothFibreTips.uv";
connectAttr "StockEmeryClothFibreTipsChart.ofs" "StockEmeryClothFibreTips.fs";
connectAttr "StockEmeryClothLoomEndSpacing.o" "StockEmeryClothLoomEnd.uv";
connectAttr "StockEmeryClothLoomEndSpacing.ofs" "StockEmeryClothLoomEnd.fs";
connectAttr "StockEmeryClothLoomPickSpacing.o" "StockEmeryClothLoomPick.uv";
connectAttr "StockEmeryClothLoomPickSpacing.ofs" "StockEmeryClothLoomPick.fs";
connectAttr "StockEmeryClothTwillLift0Spacing.o" "StockEmeryClothTwillLift0.uv";
connectAttr "StockEmeryClothTwillLift0Spacing.ofs" "StockEmeryClothTwillLift0.fs"
		;
connectAttr "StockEmeryClothTwillLift1Spacing.o" "StockEmeryClothTwillLift1.uv";
connectAttr "StockEmeryClothTwillLift1Spacing.ofs" "StockEmeryClothTwillLift1.fs"
		;
connectAttr "StockEmeryClothTwillLift2Spacing.o" "StockEmeryClothTwillLift2.uv";
connectAttr "StockEmeryClothTwillLift2Spacing.ofs" "StockEmeryClothTwillLift2.fs"
		;
connectAttr "StockEmeryClothTwillLift3Spacing.o" "StockEmeryClothTwillLift3.uv";
connectAttr "StockEmeryClothTwillLift3Spacing.ofs" "StockEmeryClothTwillLift3.fs"
		;
connectAttr "StockEmeryClothTwillShuttleSpacing.o" "StockEmeryClothTwillShuttle.uv"
		;
connectAttr "StockEmeryClothTwillShuttleSpacing.ofs" "StockEmeryClothTwillShuttle.fs"
		;
connectAttr "StockEmeryClothTwillLift0.oc" "StockEmeryClothTwillShuttle.cel[0].ec"
		;
connectAttr "StockEmeryClothTwillLift1.oc" "StockEmeryClothTwillShuttle.cel[1].ec"
		;
connectAttr "StockEmeryClothTwillLift2.oc" "StockEmeryClothTwillShuttle.cel[2].ec"
		;
connectAttr "StockEmeryClothTwillLift3.oc" "StockEmeryClothTwillShuttle.cel[3].ec"
		;
connectAttr "StockEmeryClothLoomEnd.ocr" "StockEmeryClothFloat.c1r";
connectAttr "StockEmeryClothLoomPick.ocr" "StockEmeryClothFloat.c2r";
connectAttr "StockEmeryClothTwillShuttle.ocr" "StockEmeryClothFloat.b";
connectAttr "StockEmeryClothThread0.o" "StockEmeryClothThread.i1[0]";
connectAttr "StockEmeryClothThread1.o" "StockEmeryClothThread.i1[1]";
connectAttr "StockEmeryClothFloat.opr" "StockEmeryClothThread0.i1";
connectAttr "StockEmeryClothFibreTips.ocr" "StockEmeryClothThread1.i1";
connectAttr "StockEmeryClothFacetSpacing.o" "StockEmeryClothFacet.uv";
connectAttr "StockEmeryClothFacetSpacing.ofs" "StockEmeryClothFacet.fs";
connectAttr "StockEmeryClothCleavageSpacing.o" "StockEmeryClothCleavage.uv";
connectAttr "StockEmeryClothCleavageSpacing.ofs" "StockEmeryClothCleavage.fs";
connectAttr "StockEmeryClothFacet.ocr" "StockEmeryClothFracture.ft";
connectAttr "StockEmeryClothCleavage.ocr" "StockEmeryClothFracture.st";
connectAttr "StockEmeryClothFacet.ocr" "StockEmeryClothFracture.ctr";
connectAttr "StockEmeryClothCleavage.ocr" "StockEmeryClothFracture.cfr";
connectAttr "StockEmeryClothFacet.ocr" "StockEmeryClothGrit.c1r";
connectAttr "StockEmeryClothFracture.ocr" "StockEmeryClothGrit.c2r";
connectAttr "StockEmeryClothFormation.ocr" "StockEmeryClothGrit.b";
connectAttr "StockEmeryClothBackingLiftLift0Spacing.o" "StockEmeryClothBackingLiftLift0.uv"
		;
connectAttr "StockEmeryClothBackingLiftLift0Spacing.ofs" "StockEmeryClothBackingLiftLift0.fs"
		;
connectAttr "StockEmeryClothBackingLiftLift1Spacing.o" "StockEmeryClothBackingLiftLift1.uv"
		;
connectAttr "StockEmeryClothBackingLiftLift1Spacing.ofs" "StockEmeryClothBackingLiftLift1.fs"
		;
connectAttr "StockEmeryClothBackingLiftShuttleSpacing.o" "StockEmeryClothBackingLiftShuttle.uv"
		;
connectAttr "StockEmeryClothBackingLiftShuttleSpacing.ofs" "StockEmeryClothBackingLiftShuttle.fs"
		;
connectAttr "StockEmeryClothBackingLiftLift0.oc" "StockEmeryClothBackingLiftShuttle.cel[0].ec"
		;
connectAttr "StockEmeryClothBackingLiftLift1.oc" "StockEmeryClothBackingLiftShuttle.cel[1].ec"
		;
connectAttr "StockEmeryClothBackingEndSpacing.o" "StockEmeryClothBackingEnd.uv";
connectAttr "StockEmeryClothBackingEndSpacing.ofs" "StockEmeryClothBackingEnd.fs"
		;
connectAttr "StockEmeryClothBackingPickSpacing.o" "StockEmeryClothBackingPick.uv"
		;
connectAttr "StockEmeryClothBackingPickSpacing.ofs" "StockEmeryClothBackingPick.fs"
		;
connectAttr "StockEmeryClothBackingEnd.ocr" "StockEmeryClothBackingInterlace.c1r"
		;
connectAttr "StockEmeryClothBackingPick.ocr" "StockEmeryClothBackingInterlace.c2r"
		;
connectAttr "StockEmeryClothBackingLiftShuttle.ocr" "StockEmeryClothBackingInterlace.b"
		;
connectAttr "StockEmeryClothAdhesive0.o" "StockEmeryClothAdhesive.i1[0]";
connectAttr "StockEmeryClothAdhesive1.o" "StockEmeryClothAdhesive.i1[1]";
connectAttr "StockEmeryClothBackingInterlace.opr" "StockEmeryClothAdhesive0.i1";
connectAttr "StockEmeryClothFormation.ocr" "StockEmeryClothAdhesive1.i1";
connectAttr "StockEmeryClothGrit.opr" "StockEmeryClothAbrasive.ft";
connectAttr "StockEmeryClothCleavage.ocr" "StockEmeryClothAbrasive.st";
connectAttr "StockEmeryClothGrit.opr" "StockEmeryClothAbrasive.ctr";
connectAttr "StockEmeryClothCleavage.ocr" "StockEmeryClothAbrasive.cfr";
connectAttr "StockEmeryClothTooth0.o" "StockEmeryClothTooth.i1[0]";
connectAttr "StockEmeryClothTooth1.o" "StockEmeryClothTooth.i1[1]";
connectAttr "StockEmeryClothAdhesive.o1" "StockEmeryClothTooth0.i1";
connectAttr "StockEmeryClothAbrasive.ocr" "StockEmeryClothTooth1.i1";
connectAttr "StockEmeryClothAbrasive.ocr" "StockEmeryClothEmery.c1r";
connectAttr "StockEmeryClothFracture.ocr" "StockEmeryClothEmery.c2r";
connectAttr "StockEmeryClothAdhesive.o1" "StockEmeryClothEmery.b";
connectAttr "StockEmeryClothGrit.opr" "StockEmeryClothSplits.v";
connectAttr "StockEmeryClothImpression0.o" "StockEmeryClothImpression.i1[0]";
connectAttr "StockEmeryClothImpression1.o" "StockEmeryClothImpression.i1[1]";
connectAttr "StockEmeryClothImpression2.o" "StockEmeryClothImpression.i1[2]";
connectAttr "StockEmeryClothImpression3.o" "StockEmeryClothImpression.i1[3]";
connectAttr "StockEmeryClothEmery.opr" "StockEmeryClothImpression0.i1";
connectAttr "StockEmeryClothFormation.ocr" "StockEmeryClothImpression1.i1";
connectAttr "StockEmeryClothStriation.ocr" "StockEmeryClothImpression2.i1";
connectAttr "StockEmeryClothThread.o1" "StockEmeryClothImpression3.i1";
connectAttr "StockEmeryClothContact0.o" "StockEmeryClothContact.i1[0]";
connectAttr "StockEmeryClothContact1.o" "StockEmeryClothContact.i1[1]";
connectAttr "StockEmeryClothContact2.o" "StockEmeryClothContact.i1[2]";
connectAttr "StockEmeryClothContact3.o" "StockEmeryClothContact.i1[3]";
connectAttr "StockEmeryClothTooth.o1" "StockEmeryClothContact0.i1";
connectAttr "StockEmeryClothStriation.ocr" "StockEmeryClothContact1.i1";
connectAttr "StockEmeryClothThread.o1" "StockEmeryClothContact2.i1";
connectAttr "StockEmeryClothFormation.ocr" "StockEmeryClothContact3.i1";
connectAttr "StockEmeryClothSizing0.o" "StockEmeryClothSizing.i1[0]";
connectAttr "StockEmeryClothSizing1.o" "StockEmeryClothSizing.i1[1]";
connectAttr "StockEmeryClothSizing2.o" "StockEmeryClothSizing.i1[2]";
connectAttr "StockEmeryClothSizing3.o" "StockEmeryClothSizing.i1[3]";
connectAttr "StockEmeryClothSplits.ocr" "StockEmeryClothSizing0.i1";
connectAttr "StockEmeryClothThread.o1" "StockEmeryClothSizing1.i1";
connectAttr "StockEmeryClothFormation.ocr" "StockEmeryClothSizing2.i1";
connectAttr "StockEmeryClothStriation.ocr" "StockEmeryClothSizing3.i1";
connectAttr "StockEmeryClothImpression.o1" "StockEmeryClothPigment.v";
connectAttr "StockEmeryClothSizing.o1" "StockEmeryClothScatter.v";
connectAttr "StockEmeryClothContact.o1" "StockEmeryClothSection.v";
connectAttr "StockEmeryClothSection.ocr" "StockEmeryClothStrike.bv";
connectAttr "StockEmeryClothPigment.oc" "StockEmeryCloth.base_color";
connectAttr "StockEmeryClothScatter.ocr" "StockEmeryCloth.specular_roughness";
connectAttr "StockEmeryClothStrike.o" "StockEmeryCloth.n";
connectAttr "StockEmeryCloth.out" "StockEmeryClothSG.ss";
connectAttr "StockEmeryClothBenchShape.iog" "StockEmeryClothSG.dsm" -na;
connectAttr "StockEmeryClothSG.msg" "materialInfo10.sg";
connectAttr "StockEmeryCloth.widthCm" "polyPlane10.w";
connectAttr "StockEmeryCloth.heightCm" "polyPlane10.h";
connectAttr "polyPlane10.out" "polyMoveVertex47.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex47.mp";
connectAttr "polyMoveVertex47.out" "polyMoveVertex48.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex48.mp";
connectAttr "polyMoveVertex48.out" "polyMoveVertex49.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex49.mp";
connectAttr "polyMoveVertex49.out" "polyMoveVertex50.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex50.mp";
connectAttr "polyMoveVertex50.out" "polyMoveVertex51.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex51.mp";
connectAttr "polyMoveVertex51.out" "polyMoveVertex52.ip";
connectAttr "StockEmeryClothBenchShape.wm" "polyMoveVertex52.mp";
connectAttr "StockEmeryClothSection.ocr" "StockEmeryClothReading.i1x";
connectAttr "StockEmeryClothScatter.ocr" "StockEmeryClothReading.i1y";
connectAttr "StockRougeChargedLeatherBuffFormationChart.o" "StockRougeChargedLeatherBuffFormation.uv"
		;
connectAttr "StockRougeChargedLeatherBuffFormationChart.ofs" "StockRougeChargedLeatherBuffFormation.fs"
		;
connectAttr "StockRougeChargedLeatherBuffStriationChart.o" "StockRougeChargedLeatherBuffStriation.uv"
		;
connectAttr "StockRougeChargedLeatherBuffStriationChart.ofs" "StockRougeChargedLeatherBuffStriation.fs"
		;
connectAttr "StockRougeChargedLeatherBuffFibreTipsChart.o" "StockRougeChargedLeatherBuffFibreTips.uv"
		;
connectAttr "StockRougeChargedLeatherBuffFibreTipsChart.ofs" "StockRougeChargedLeatherBuffFibreTips.fs"
		;
connectAttr "StockRougeChargedLeatherBuffGuardHairSpacing.o" "StockRougeChargedLeatherBuffGuardHair.uv"
		;
connectAttr "StockRougeChargedLeatherBuffGuardHairSpacing.ofs" "StockRougeChargedLeatherBuffGuardHair.fs"
		;
connectAttr "StockRougeChargedLeatherBuffUndercoatChart.o" "StockRougeChargedLeatherBuffUndercoat.uv"
		;
connectAttr "StockRougeChargedLeatherBuffUndercoatChart.ofs" "StockRougeChargedLeatherBuffUndercoat.fs"
		;
connectAttr "StockRougeChargedLeatherBuffPoints0.o" "StockRougeChargedLeatherBuffPoints.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffPoints1.o" "StockRougeChargedLeatherBuffPoints.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffGuardHair.ocr" "StockRougeChargedLeatherBuffPoints0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffFibreTips.ocr" "StockRougeChargedLeatherBuffPoints1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffPoints.o1" "StockRougeChargedLeatherBuffCombDirection.c1r"
		;
connectAttr "StockRougeChargedLeatherBuffUndercoat.ocr" "StockRougeChargedLeatherBuffCombDirection.c2r"
		;
connectAttr "StockRougeChargedLeatherBuffFormation.ocr" "StockRougeChargedLeatherBuffCombDirection.b"
		;
connectAttr "StockRougeChargedLeatherBuffRougeChart.o" "StockRougeChargedLeatherBuffRouge.uv"
		;
connectAttr "StockRougeChargedLeatherBuffRougeChart.ofs" "StockRougeChargedLeatherBuffRouge.fs"
		;
connectAttr "StockRougeChargedLeatherBuffSkinNapChart.o" "StockRougeChargedLeatherBuffSkinNap.uv"
		;
connectAttr "StockRougeChargedLeatherBuffSkinNapChart.ofs" "StockRougeChargedLeatherBuffSkinNap.fs"
		;
connectAttr "StockRougeChargedLeatherBuffAgainstNap0.o" "StockRougeChargedLeatherBuffAgainstNap.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffAgainstNap1.o" "StockRougeChargedLeatherBuffAgainstNap.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffRouge.ocr" "StockRougeChargedLeatherBuffAgainstNap0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffSkinNap.ocr" "StockRougeChargedLeatherBuffAgainstNap1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffAgainstNap.o1" "StockRougeChargedLeatherBuffCharge.v"
		;
connectAttr "StockRougeChargedLeatherBuffPassSpacing.o" "StockRougeChargedLeatherBuffPass.uv"
		;
connectAttr "StockRougeChargedLeatherBuffPassSpacing.ofs" "StockRougeChargedLeatherBuffPass.fs"
		;
connectAttr "StockRougeChargedLeatherBuffCharge.ocr" "StockRougeChargedLeatherBuffLaidPile.c1r"
		;
connectAttr "StockRougeChargedLeatherBuffSkinNap.ocr" "StockRougeChargedLeatherBuffLaidPile.c2r"
		;
connectAttr "StockRougeChargedLeatherBuffPass.ocr" "StockRougeChargedLeatherBuffLaidPile.b"
		;
connectAttr "StockRougeChargedLeatherBuffSwept0.o" "StockRougeChargedLeatherBuffSwept.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffSwept1.o" "StockRougeChargedLeatherBuffSwept.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffPass.ocr" "StockRougeChargedLeatherBuffSwept0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffStriation.ocr" "StockRougeChargedLeatherBuffSwept1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffImpression0.o" "StockRougeChargedLeatherBuffImpression.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffImpression1.o" "StockRougeChargedLeatherBuffImpression.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffImpression2.o" "StockRougeChargedLeatherBuffImpression.i1[2]"
		;
connectAttr "StockRougeChargedLeatherBuffImpression3.o" "StockRougeChargedLeatherBuffImpression.i1[3]"
		;
connectAttr "StockRougeChargedLeatherBuffCharge.ocr" "StockRougeChargedLeatherBuffImpression0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffFormation.ocr" "StockRougeChargedLeatherBuffImpression1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffStriation.ocr" "StockRougeChargedLeatherBuffImpression2.i1"
		;
connectAttr "StockRougeChargedLeatherBuffCombDirection.opr" "StockRougeChargedLeatherBuffImpression3.i1"
		;
connectAttr "StockRougeChargedLeatherBuffContact0.o" "StockRougeChargedLeatherBuffContact.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffContact1.o" "StockRougeChargedLeatherBuffContact.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffContact2.o" "StockRougeChargedLeatherBuffContact.i1[2]"
		;
connectAttr "StockRougeChargedLeatherBuffContact3.o" "StockRougeChargedLeatherBuffContact.i1[3]"
		;
connectAttr "StockRougeChargedLeatherBuffLaidPile.opr" "StockRougeChargedLeatherBuffContact0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffStriation.ocr" "StockRougeChargedLeatherBuffContact1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffCombDirection.opr" "StockRougeChargedLeatherBuffContact2.i1"
		;
connectAttr "StockRougeChargedLeatherBuffFormation.ocr" "StockRougeChargedLeatherBuffContact3.i1"
		;
connectAttr "StockRougeChargedLeatherBuffSizing0.o" "StockRougeChargedLeatherBuffSizing.i1[0]"
		;
connectAttr "StockRougeChargedLeatherBuffSizing1.o" "StockRougeChargedLeatherBuffSizing.i1[1]"
		;
connectAttr "StockRougeChargedLeatherBuffSizing2.o" "StockRougeChargedLeatherBuffSizing.i1[2]"
		;
connectAttr "StockRougeChargedLeatherBuffSizing3.o" "StockRougeChargedLeatherBuffSizing.i1[3]"
		;
connectAttr "StockRougeChargedLeatherBuffSwept.o1" "StockRougeChargedLeatherBuffSizing0.i1"
		;
connectAttr "StockRougeChargedLeatherBuffCombDirection.opr" "StockRougeChargedLeatherBuffSizing1.i1"
		;
connectAttr "StockRougeChargedLeatherBuffFormation.ocr" "StockRougeChargedLeatherBuffSizing2.i1"
		;
connectAttr "StockRougeChargedLeatherBuffStriation.ocr" "StockRougeChargedLeatherBuffSizing3.i1"
		;
connectAttr "StockRougeChargedLeatherBuffImpression.o1" "StockRougeChargedLeatherBuffPigment.v"
		;
connectAttr "StockRougeChargedLeatherBuffSizing.o1" "StockRougeChargedLeatherBuffScatter.v"
		;
connectAttr "StockRougeChargedLeatherBuffContact.o1" "StockRougeChargedLeatherBuffSection.v"
		;
connectAttr "StockRougeChargedLeatherBuffSection.ocr" "StockRougeChargedLeatherBuffStrike.bv"
		;
connectAttr "StockRougeChargedLeatherBuffPigment.oc" "StockRougeChargedLeatherBuff.base_color"
		;
connectAttr "StockRougeChargedLeatherBuffScatter.ocr" "StockRougeChargedLeatherBuff.specular_roughness"
		;
connectAttr "StockRougeChargedLeatherBuffStrike.o" "StockRougeChargedLeatherBuff.n"
		;
connectAttr "StockRougeChargedLeatherBuff.out" "StockRougeChargedLeatherBuffSG.ss"
		;
connectAttr "StockRougeChargedLeatherBuffBenchShape.iog" "StockRougeChargedLeatherBuffSG.dsm"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSG.msg" "materialInfo11.sg";
connectAttr "StockRougeChargedLeatherBuff.widthCm" "polyPlane11.w";
connectAttr "StockRougeChargedLeatherBuff.heightCm" "polyPlane11.h";
connectAttr "polyPlane11.out" "polyMoveVertex53.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex53.mp";
connectAttr "polyMoveVertex53.out" "polyMoveVertex54.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex54.mp";
connectAttr "polyMoveVertex54.out" "polyMoveVertex55.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex55.mp";
connectAttr "polyMoveVertex55.out" "polyMoveVertex56.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex56.mp";
connectAttr "polyMoveVertex56.out" "polyMoveVertex57.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex57.mp";
connectAttr "polyMoveVertex57.out" "polyMoveVertex58.ip";
connectAttr "StockRougeChargedLeatherBuffBenchShape.wm" "polyMoveVertex58.mp";
connectAttr "StockRougeChargedLeatherBuffSection.ocr" "StockRougeChargedLeatherBuffReading.i1x"
		;
connectAttr "StockRougeChargedLeatherBuffScatter.ocr" "StockRougeChargedLeatherBuffReading.i1y"
		;
connectAttr "StockBonnetStrawPlaitFormationChart.o" "StockBonnetStrawPlaitFormation.uv"
		;
connectAttr "StockBonnetStrawPlaitFormationChart.ofs" "StockBonnetStrawPlaitFormation.fs"
		;
connectAttr "StockBonnetStrawPlaitStriationChart.o" "StockBonnetStrawPlaitStriation.uv"
		;
connectAttr "StockBonnetStrawPlaitStriationChart.ofs" "StockBonnetStrawPlaitStriation.fs"
		;
connectAttr "StockBonnetStrawPlaitFibreTipsChart.o" "StockBonnetStrawPlaitFibreTips.uv"
		;
connectAttr "StockBonnetStrawPlaitFibreTipsChart.ofs" "StockBonnetStrawPlaitFibreTips.fs"
		;
connectAttr "StockBonnetStrawPlaitGuardHairSpacing.o" "StockBonnetStrawPlaitGuardHair.uv"
		;
connectAttr "StockBonnetStrawPlaitGuardHairSpacing.ofs" "StockBonnetStrawPlaitGuardHair.fs"
		;
connectAttr "StockBonnetStrawPlaitUndercoatChart.o" "StockBonnetStrawPlaitUndercoat.uv"
		;
connectAttr "StockBonnetStrawPlaitUndercoatChart.ofs" "StockBonnetStrawPlaitUndercoat.fs"
		;
connectAttr "StockBonnetStrawPlaitPoints0.o" "StockBonnetStrawPlaitPoints.i1[0]"
		;
connectAttr "StockBonnetStrawPlaitPoints1.o" "StockBonnetStrawPlaitPoints.i1[1]"
		;
connectAttr "StockBonnetStrawPlaitGuardHair.ocr" "StockBonnetStrawPlaitPoints0.i1"
		;
connectAttr "StockBonnetStrawPlaitFibreTips.ocr" "StockBonnetStrawPlaitPoints1.i1"
		;
connectAttr "StockBonnetStrawPlaitPoints.o1" "StockBonnetStrawPlaitCombDirection.c1r"
		;
connectAttr "StockBonnetStrawPlaitUndercoat.ocr" "StockBonnetStrawPlaitCombDirection.c2r"
		;
connectAttr "StockBonnetStrawPlaitFormation.ocr" "StockBonnetStrawPlaitCombDirection.b"
		;
connectAttr "StockBonnetStrawPlaitRightRibbonSpacing.o" "StockBonnetStrawPlaitRightRibbon.uv"
		;
connectAttr "StockBonnetStrawPlaitRightRibbonSpacing.ofs" "StockBonnetStrawPlaitRightRibbon.fs"
		;
connectAttr "StockBonnetStrawPlaitLeftRibbonSpacing.o" "StockBonnetStrawPlaitLeftRibbon.uv"
		;
connectAttr "StockBonnetStrawPlaitLeftRibbonSpacing.ofs" "StockBonnetStrawPlaitLeftRibbon.fs"
		;
connectAttr "StockBonnetStrawPlaitJoinSpacing.o" "StockBonnetStrawPlaitJoin.uv";
connectAttr "StockBonnetStrawPlaitJoinSpacing.ofs" "StockBonnetStrawPlaitJoin.fs"
		;
connectAttr "StockBonnetStrawPlaitRightRibbon.ocr" "StockBonnetStrawPlaitStraw.c1r"
		;
connectAttr "StockBonnetStrawPlaitLeftRibbon.ocr" "StockBonnetStrawPlaitStraw.c2r"
		;
connectAttr "StockBonnetStrawPlaitJoin.ocr" "StockBonnetStrawPlaitStraw.b";
connectAttr "StockBonnetStrawPlaitLockSpacing.o" "StockBonnetStrawPlaitLock.uv";
connectAttr "StockBonnetStrawPlaitLockSpacing.ofs" "StockBonnetStrawPlaitLock.fs"
		;
connectAttr "StockBonnetStrawPlaitJoinThreadSpacing.o" "StockBonnetStrawPlaitJoinThread.uv"
		;
connectAttr "StockBonnetStrawPlaitJoinThreadSpacing.ofs" "StockBonnetStrawPlaitJoinThread.fs"
		;
connectAttr "StockBonnetStrawPlaitSeam0.o" "StockBonnetStrawPlaitSeam.i1[0]";
connectAttr "StockBonnetStrawPlaitSeam1.o" "StockBonnetStrawPlaitSeam.i1[1]";
connectAttr "StockBonnetStrawPlaitLock.ocr" "StockBonnetStrawPlaitSeam0.i1";
connectAttr "StockBonnetStrawPlaitJoinThread.ocr" "StockBonnetStrawPlaitSeam1.i1"
		;
connectAttr "StockBonnetStrawPlaitStraw.opr" "StockBonnetStrawPlaitFace.c1r";
connectAttr "StockBonnetStrawPlaitSeam.o1" "StockBonnetStrawPlaitFace.c2r";
connectAttr "StockBonnetStrawPlaitSeam.o1" "StockBonnetStrawPlaitFace.b";
connectAttr "StockBonnetStrawPlaitSilicaRibsChart.o" "StockBonnetStrawPlaitSilicaRibs.uv"
		;
connectAttr "StockBonnetStrawPlaitSilicaRibsChart.ofs" "StockBonnetStrawPlaitSilicaRibs.fs"
		;
connectAttr "StockBonnetStrawPlaitSilicaRibs.ocr" "StockBonnetStrawPlaitSplit.c1r"
		;
connectAttr "StockBonnetStrawPlaitCombDirection.opr" "StockBonnetStrawPlaitSplit.c2r"
		;
connectAttr "StockBonnetStrawPlaitJoin.ocr" "StockBonnetStrawPlaitSplit.b";
connectAttr "StockBonnetStrawPlaitRolled0.o" "StockBonnetStrawPlaitRolled.i1[0]"
		;
connectAttr "StockBonnetStrawPlaitRolled1.o" "StockBonnetStrawPlaitRolled.i1[1]"
		;
connectAttr "StockBonnetStrawPlaitFace.opr" "StockBonnetStrawPlaitRolled0.i1";
connectAttr "StockBonnetStrawPlaitStraw.opr" "StockBonnetStrawPlaitRolled1.i1";
connectAttr "StockBonnetStrawPlaitImpression0.o" "StockBonnetStrawPlaitImpression.i1[0]"
		;
connectAttr "StockBonnetStrawPlaitImpression1.o" "StockBonnetStrawPlaitImpression.i1[1]"
		;
connectAttr "StockBonnetStrawPlaitImpression2.o" "StockBonnetStrawPlaitImpression.i1[2]"
		;
connectAttr "StockBonnetStrawPlaitImpression3.o" "StockBonnetStrawPlaitImpression.i1[3]"
		;
connectAttr "StockBonnetStrawPlaitFace.opr" "StockBonnetStrawPlaitImpression0.i1"
		;
connectAttr "StockBonnetStrawPlaitFormation.ocr" "StockBonnetStrawPlaitImpression1.i1"
		;
connectAttr "StockBonnetStrawPlaitStriation.ocr" "StockBonnetStrawPlaitImpression2.i1"
		;
connectAttr "StockBonnetStrawPlaitCombDirection.opr" "StockBonnetStrawPlaitImpression3.i1"
		;
connectAttr "StockBonnetStrawPlaitContact0.o" "StockBonnetStrawPlaitContact.i1[0]"
		;
connectAttr "StockBonnetStrawPlaitContact1.o" "StockBonnetStrawPlaitContact.i1[1]"
		;
connectAttr "StockBonnetStrawPlaitContact2.o" "StockBonnetStrawPlaitContact.i1[2]"
		;
connectAttr "StockBonnetStrawPlaitContact3.o" "StockBonnetStrawPlaitContact.i1[3]"
		;
connectAttr "StockBonnetStrawPlaitRolled.o1" "StockBonnetStrawPlaitContact0.i1";
connectAttr "StockBonnetStrawPlaitStriation.ocr" "StockBonnetStrawPlaitContact1.i1"
		;
connectAttr "StockBonnetStrawPlaitCombDirection.opr" "StockBonnetStrawPlaitContact2.i1"
		;
connectAttr "StockBonnetStrawPlaitFormation.ocr" "StockBonnetStrawPlaitContact3.i1"
		;
connectAttr "StockBonnetStrawPlaitSizing0.o" "StockBonnetStrawPlaitSizing.i1[0]"
		;
connectAttr "StockBonnetStrawPlaitSizing1.o" "StockBonnetStrawPlaitSizing.i1[1]"
		;
connectAttr "StockBonnetStrawPlaitSizing2.o" "StockBonnetStrawPlaitSizing.i1[2]"
		;
connectAttr "StockBonnetStrawPlaitSizing3.o" "StockBonnetStrawPlaitSizing.i1[3]"
		;
connectAttr "StockBonnetStrawPlaitSplit.opr" "StockBonnetStrawPlaitSizing0.i1";
connectAttr "StockBonnetStrawPlaitCombDirection.opr" "StockBonnetStrawPlaitSizing1.i1"
		;
connectAttr "StockBonnetStrawPlaitFormation.ocr" "StockBonnetStrawPlaitSizing2.i1"
		;
connectAttr "StockBonnetStrawPlaitStriation.ocr" "StockBonnetStrawPlaitSizing3.i1"
		;
connectAttr "StockBonnetStrawPlaitImpression.o1" "StockBonnetStrawPlaitPigment.v"
		;
connectAttr "StockBonnetStrawPlaitSizing.o1" "StockBonnetStrawPlaitScatter.v";
connectAttr "StockBonnetStrawPlaitContact.o1" "StockBonnetStrawPlaitSection.v";
connectAttr "StockBonnetStrawPlaitSection.ocr" "StockBonnetStrawPlaitStrike.bv";
connectAttr "StockBonnetStrawPlaitPigment.oc" "StockBonnetStrawPlait.base_color"
		;
connectAttr "StockBonnetStrawPlaitScatter.ocr" "StockBonnetStrawPlait.specular_roughness"
		;
connectAttr "StockBonnetStrawPlaitStrike.o" "StockBonnetStrawPlait.n";
connectAttr "StockBonnetStrawPlait.out" "StockBonnetStrawPlaitSG.ss";
connectAttr "StockBonnetStrawPlaitBenchShape.iog" "StockBonnetStrawPlaitSG.dsm" 
		-na;
connectAttr "StockBonnetStrawPlaitSG.msg" "materialInfo12.sg";
connectAttr "StockBonnetStrawPlait.widthCm" "polyPlane12.w";
connectAttr "StockBonnetStrawPlait.heightCm" "polyPlane12.h";
connectAttr "polyPlane12.out" "polyMoveVertex59.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex59.mp";
connectAttr "polyMoveVertex59.out" "polyMoveVertex60.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex60.mp";
connectAttr "polyMoveVertex60.out" "polyMoveVertex61.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex61.mp";
connectAttr "polyMoveVertex61.out" "polyMoveVertex62.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex62.mp";
connectAttr "polyMoveVertex62.out" "polyMoveVertex63.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex63.mp";
connectAttr "polyMoveVertex63.out" "polyMoveVertex64.ip";
connectAttr "StockBonnetStrawPlaitBenchShape.wm" "polyMoveVertex64.mp";
connectAttr "StockBonnetStrawPlaitSection.ocr" "StockBonnetStrawPlaitReading.i1x"
		;
connectAttr "StockBonnetStrawPlaitScatter.ocr" "StockBonnetStrawPlaitReading.i1y"
		;
connectAttr "StockStrawMarquetrySunburstFormationChart.o" "StockStrawMarquetrySunburstFormation.uv"
		;
connectAttr "StockStrawMarquetrySunburstFormationChart.ofs" "StockStrawMarquetrySunburstFormation.fs"
		;
connectAttr "StockStrawMarquetrySunburstStriationChart.o" "StockStrawMarquetrySunburstStriation.uv"
		;
connectAttr "StockStrawMarquetrySunburstStriationChart.ofs" "StockStrawMarquetrySunburstStriation.fs"
		;
connectAttr "StockStrawMarquetrySunburstFibreTipsChart.o" "StockStrawMarquetrySunburstFibreTips.uv"
		;
connectAttr "StockStrawMarquetrySunburstFibreTipsChart.ofs" "StockStrawMarquetrySunburstFibreTips.fs"
		;
connectAttr "StockStrawMarquetrySunburstGuardHairSpacing.o" "StockStrawMarquetrySunburstGuardHair.uv"
		;
connectAttr "StockStrawMarquetrySunburstGuardHairSpacing.ofs" "StockStrawMarquetrySunburstGuardHair.fs"
		;
connectAttr "StockStrawMarquetrySunburstUndercoatChart.o" "StockStrawMarquetrySunburstUndercoat.uv"
		;
connectAttr "StockStrawMarquetrySunburstUndercoatChart.ofs" "StockStrawMarquetrySunburstUndercoat.fs"
		;
connectAttr "StockStrawMarquetrySunburstPoints0.o" "StockStrawMarquetrySunburstPoints.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstPoints1.o" "StockStrawMarquetrySunburstPoints.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstGuardHair.ocr" "StockStrawMarquetrySunburstPoints0.i1"
		;
connectAttr "StockStrawMarquetrySunburstFibreTips.ocr" "StockStrawMarquetrySunburstPoints1.i1"
		;
connectAttr "StockStrawMarquetrySunburstPoints.o1" "StockStrawMarquetrySunburstCombDirection.c1r"
		;
connectAttr "StockStrawMarquetrySunburstUndercoat.ocr" "StockStrawMarquetrySunburstCombDirection.c2r"
		;
connectAttr "StockStrawMarquetrySunburstFormation.ocr" "StockStrawMarquetrySunburstCombDirection.b"
		;
connectAttr "StockStrawMarquetrySunburstVeneerSpacing.o" "StockStrawMarquetrySunburstVeneer.uv"
		;
connectAttr "StockStrawMarquetrySunburstVeneerSpacing.ofs" "StockStrawMarquetrySunburstVeneer.fs"
		;
connectAttr "StockStrawMarquetrySunburstHubSpacing.o" "StockStrawMarquetrySunburstHub.uv"
		;
connectAttr "StockStrawMarquetrySunburstHubSpacing.ofs" "StockStrawMarquetrySunburstHub.fs"
		;
connectAttr "StockStrawMarquetrySunburstSpokesSpacing.o" "StockStrawMarquetrySunburstSpokes.uv"
		;
connectAttr "StockStrawMarquetrySunburstSpokesSpacing.ofs" "StockStrawMarquetrySunburstSpokes.fs"
		;
connectAttr "StockStrawMarquetrySunburstRadialSplitSpacing.o" "StockStrawMarquetrySunburstRadialSplit.uv"
		;
connectAttr "StockStrawMarquetrySunburstRadialSplitSpacing.ofs" "StockStrawMarquetrySunburstRadialSplit.fs"
		;
connectAttr "StockStrawMarquetrySunburstBandSpacing.o" "StockStrawMarquetrySunburstBand.uv"
		;
connectAttr "StockStrawMarquetrySunburstBandSpacing.ofs" "StockStrawMarquetrySunburstBand.fs"
		;
connectAttr "StockStrawMarquetrySunburstFigures0.o" "StockStrawMarquetrySunburstFigures.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstFigures1.o" "StockStrawMarquetrySunburstFigures.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstVeneer.ocr" "StockStrawMarquetrySunburstFigures0.i1"
		;
connectAttr "StockStrawMarquetrySunburstRadialSplit.ocr" "StockStrawMarquetrySunburstFigures1.i1"
		;
connectAttr "StockStrawMarquetrySunburstHub.ocr" "StockStrawMarquetrySunburstInlaid.c1r"
		;
connectAttr "StockStrawMarquetrySunburstFigures.o1" "StockStrawMarquetrySunburstInlaid.c2r"
		;
connectAttr "StockStrawMarquetrySunburstHub.ocr" "StockStrawMarquetrySunburstInlaid.b"
		;
connectAttr "StockStrawMarquetrySunburstBand.ocr" "StockStrawMarquetrySunburstBorder.ft"
		;
connectAttr "StockStrawMarquetrySunburstInlaid.opr" "StockStrawMarquetrySunburstBorder.st"
		;
connectAttr "StockStrawMarquetrySunburstBand.ocr" "StockStrawMarquetrySunburstBorder.ctr"
		;
connectAttr "StockStrawMarquetrySunburstInlaid.opr" "StockStrawMarquetrySunburstBorder.cfr"
		;
connectAttr "StockStrawMarquetrySunburstPressed0.o" "StockStrawMarquetrySunburstPressed.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstPressed1.o" "StockStrawMarquetrySunburstPressed.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstPressed2.o" "StockStrawMarquetrySunburstPressed.i1[2]"
		;
connectAttr "StockStrawMarquetrySunburstSpokes.ocr" "StockStrawMarquetrySunburstPressed0.i1"
		;
connectAttr "StockStrawMarquetrySunburstHub.ocr" "StockStrawMarquetrySunburstPressed1.i1"
		;
connectAttr "StockStrawMarquetrySunburstBand.ocr" "StockStrawMarquetrySunburstPressed2.i1"
		;
connectAttr "StockStrawMarquetrySunburstImpression0.o" "StockStrawMarquetrySunburstImpression.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstImpression1.o" "StockStrawMarquetrySunburstImpression.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstImpression2.o" "StockStrawMarquetrySunburstImpression.i1[2]"
		;
connectAttr "StockStrawMarquetrySunburstImpression3.o" "StockStrawMarquetrySunburstImpression.i1[3]"
		;
connectAttr "StockStrawMarquetrySunburstBorder.ocr" "StockStrawMarquetrySunburstImpression0.i1"
		;
connectAttr "StockStrawMarquetrySunburstFormation.ocr" "StockStrawMarquetrySunburstImpression1.i1"
		;
connectAttr "StockStrawMarquetrySunburstStriation.ocr" "StockStrawMarquetrySunburstImpression2.i1"
		;
connectAttr "StockStrawMarquetrySunburstCombDirection.opr" "StockStrawMarquetrySunburstImpression3.i1"
		;
connectAttr "StockStrawMarquetrySunburstContact0.o" "StockStrawMarquetrySunburstContact.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstContact1.o" "StockStrawMarquetrySunburstContact.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstContact2.o" "StockStrawMarquetrySunburstContact.i1[2]"
		;
connectAttr "StockStrawMarquetrySunburstContact3.o" "StockStrawMarquetrySunburstContact.i1[3]"
		;
connectAttr "StockStrawMarquetrySunburstPressed.o1" "StockStrawMarquetrySunburstContact0.i1"
		;
connectAttr "StockStrawMarquetrySunburstStriation.ocr" "StockStrawMarquetrySunburstContact1.i1"
		;
connectAttr "StockStrawMarquetrySunburstCombDirection.opr" "StockStrawMarquetrySunburstContact2.i1"
		;
connectAttr "StockStrawMarquetrySunburstFormation.ocr" "StockStrawMarquetrySunburstContact3.i1"
		;
connectAttr "StockStrawMarquetrySunburstSizing0.o" "StockStrawMarquetrySunburstSizing.i1[0]"
		;
connectAttr "StockStrawMarquetrySunburstSizing1.o" "StockStrawMarquetrySunburstSizing.i1[1]"
		;
connectAttr "StockStrawMarquetrySunburstSizing2.o" "StockStrawMarquetrySunburstSizing.i1[2]"
		;
connectAttr "StockStrawMarquetrySunburstSizing3.o" "StockStrawMarquetrySunburstSizing.i1[3]"
		;
connectAttr "StockStrawMarquetrySunburstFigures.o1" "StockStrawMarquetrySunburstSizing0.i1"
		;
connectAttr "StockStrawMarquetrySunburstCombDirection.opr" "StockStrawMarquetrySunburstSizing1.i1"
		;
connectAttr "StockStrawMarquetrySunburstFormation.ocr" "StockStrawMarquetrySunburstSizing2.i1"
		;
connectAttr "StockStrawMarquetrySunburstStriation.ocr" "StockStrawMarquetrySunburstSizing3.i1"
		;
connectAttr "StockStrawMarquetrySunburstImpression.o1" "StockStrawMarquetrySunburstPigment.v"
		;
connectAttr "StockStrawMarquetrySunburstSizing.o1" "StockStrawMarquetrySunburstScatter.v"
		;
connectAttr "StockStrawMarquetrySunburstContact.o1" "StockStrawMarquetrySunburstSection.v"
		;
connectAttr "StockStrawMarquetrySunburstSection.ocr" "StockStrawMarquetrySunburstStrike.bv"
		;
connectAttr "StockStrawMarquetrySunburstPigment.oc" "StockStrawMarquetrySunburst.base_color"
		;
connectAttr "StockStrawMarquetrySunburstScatter.ocr" "StockStrawMarquetrySunburst.specular_roughness"
		;
connectAttr "StockStrawMarquetrySunburstStrike.o" "StockStrawMarquetrySunburst.n"
		;
connectAttr "StockStrawMarquetrySunburst.out" "StockStrawMarquetrySunburstSG.ss"
		;
connectAttr "StockStrawMarquetrySunburstBenchShape.iog" "StockStrawMarquetrySunburstSG.dsm"
		 -na;
connectAttr "StockStrawMarquetrySunburstSG.msg" "materialInfo13.sg";
connectAttr "StockStrawMarquetrySunburst.widthCm" "polyPlane13.w";
connectAttr "StockStrawMarquetrySunburst.heightCm" "polyPlane13.h";
connectAttr "polyPlane13.out" "polyMoveVertex65.ip";
connectAttr "StockStrawMarquetrySunburstBenchShape.wm" "polyMoveVertex65.mp";
connectAttr "polyMoveVertex65.out" "polyMoveVertex66.ip";
connectAttr "StockStrawMarquetrySunburstBenchShape.wm" "polyMoveVertex66.mp";
connectAttr "polyMoveVertex66.out" "polyMoveVertex67.ip";
connectAttr "StockStrawMarquetrySunburstBenchShape.wm" "polyMoveVertex67.mp";
connectAttr "StockStrawMarquetrySunburstSection.ocr" "StockStrawMarquetrySunburstReading.i1x"
		;
connectAttr "StockStrawMarquetrySunburstScatter.ocr" "StockStrawMarquetrySunburstReading.i1y"
		;
connectAttr "StockBrambleBoundSkepWallFormationChart.o" "StockBrambleBoundSkepWallFormation.uv"
		;
connectAttr "StockBrambleBoundSkepWallFormationChart.ofs" "StockBrambleBoundSkepWallFormation.fs"
		;
connectAttr "StockBrambleBoundSkepWallStriationChart.o" "StockBrambleBoundSkepWallStriation.uv"
		;
connectAttr "StockBrambleBoundSkepWallStriationChart.ofs" "StockBrambleBoundSkepWallStriation.fs"
		;
connectAttr "StockBrambleBoundSkepWallFibreTipsChart.o" "StockBrambleBoundSkepWallFibreTips.uv"
		;
connectAttr "StockBrambleBoundSkepWallFibreTipsChart.ofs" "StockBrambleBoundSkepWallFibreTips.fs"
		;
connectAttr "StockBrambleBoundSkepWallGuardHairSpacing.o" "StockBrambleBoundSkepWallGuardHair.uv"
		;
connectAttr "StockBrambleBoundSkepWallGuardHairSpacing.ofs" "StockBrambleBoundSkepWallGuardHair.fs"
		;
connectAttr "StockBrambleBoundSkepWallUndercoatChart.o" "StockBrambleBoundSkepWallUndercoat.uv"
		;
connectAttr "StockBrambleBoundSkepWallUndercoatChart.ofs" "StockBrambleBoundSkepWallUndercoat.fs"
		;
connectAttr "StockBrambleBoundSkepWallPoints0.o" "StockBrambleBoundSkepWallPoints.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallPoints1.o" "StockBrambleBoundSkepWallPoints.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallGuardHair.ocr" "StockBrambleBoundSkepWallPoints0.i1"
		;
connectAttr "StockBrambleBoundSkepWallFibreTips.ocr" "StockBrambleBoundSkepWallPoints1.i1"
		;
connectAttr "StockBrambleBoundSkepWallPoints.o1" "StockBrambleBoundSkepWallCombDirection.c1r"
		;
connectAttr "StockBrambleBoundSkepWallUndercoat.ocr" "StockBrambleBoundSkepWallCombDirection.c2r"
		;
connectAttr "StockBrambleBoundSkepWallFormation.ocr" "StockBrambleBoundSkepWallCombDirection.b"
		;
connectAttr "StockBrambleBoundSkepWallCoilSpacing.o" "StockBrambleBoundSkepWallCoil.uv"
		;
connectAttr "StockBrambleBoundSkepWallCoilSpacing.ofs" "StockBrambleBoundSkepWallCoil.fs"
		;
connectAttr "StockBrambleBoundSkepWallSplitsChart.o" "StockBrambleBoundSkepWallSplits.uv"
		;
connectAttr "StockBrambleBoundSkepWallSplitsChart.ofs" "StockBrambleBoundSkepWallSplits.fs"
		;
connectAttr "StockBrambleBoundSkepWallBentEndsSpacing.o" "StockBrambleBoundSkepWallBentEnds.uv"
		;
connectAttr "StockBrambleBoundSkepWallBentEndsSpacing.ofs" "StockBrambleBoundSkepWallBentEnds.fs"
		;
connectAttr "StockBrambleBoundSkepWallBrambleSpacing.o" "StockBrambleBoundSkepWallBramble.uv"
		;
connectAttr "StockBrambleBoundSkepWallBrambleSpacing.ofs" "StockBrambleBoundSkepWallBramble.fs"
		;
connectAttr "StockBrambleBoundSkepWallBarkSpacing.o" "StockBrambleBoundSkepWallBark.uv"
		;
connectAttr "StockBrambleBoundSkepWallBarkSpacing.ofs" "StockBrambleBoundSkepWallBark.fs"
		;
connectAttr "StockBrambleBoundSkepWallTie0.o" "StockBrambleBoundSkepWallTie.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallTie1.o" "StockBrambleBoundSkepWallTie.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallBramble.ocr" "StockBrambleBoundSkepWallTie0.i1"
		;
connectAttr "StockBrambleBoundSkepWallBark.ocr" "StockBrambleBoundSkepWallTie1.i1"
		;
connectAttr "StockBrambleBoundSkepWallBundle0.o" "StockBrambleBoundSkepWallBundle.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallBundle1.o" "StockBrambleBoundSkepWallBundle.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallBundle2.o" "StockBrambleBoundSkepWallBundle.i1[2]"
		;
connectAttr "StockBrambleBoundSkepWallCoil.ocr" "StockBrambleBoundSkepWallBundle0.i1"
		;
connectAttr "StockBrambleBoundSkepWallBentEnds.ocr" "StockBrambleBoundSkepWallBundle1.i1"
		;
connectAttr "StockBrambleBoundSkepWallSplits.ocr" "StockBrambleBoundSkepWallBundle2.i1"
		;
connectAttr "StockBrambleBoundSkepWallWrap0.o" "StockBrambleBoundSkepWallWrap.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallWrap1.o" "StockBrambleBoundSkepWallWrap.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallCoil.ocr" "StockBrambleBoundSkepWallWrap0.i1"
		;
connectAttr "StockBrambleBoundSkepWallTie.o1" "StockBrambleBoundSkepWallWrap1.i1"
		;
connectAttr "StockBrambleBoundSkepWallTie.o1" "StockBrambleBoundSkepWallBinding.c1r"
		;
connectAttr "StockBrambleBoundSkepWallBundle.o1" "StockBrambleBoundSkepWallBinding.c2r"
		;
connectAttr "StockBrambleBoundSkepWallBramble.ocr" "StockBrambleBoundSkepWallBinding.b"
		;
connectAttr "StockBrambleBoundSkepWallWrap.o1" "StockBrambleBoundSkepWallHold.c1r"
		;
connectAttr "StockBrambleBoundSkepWallBundle.o1" "StockBrambleBoundSkepWallHold.c2r"
		;
connectAttr "StockBrambleBoundSkepWallBramble.ocr" "StockBrambleBoundSkepWallHold.b"
		;
connectAttr "StockBrambleBoundSkepWallImpression0.o" "StockBrambleBoundSkepWallImpression.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallImpression1.o" "StockBrambleBoundSkepWallImpression.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallImpression2.o" "StockBrambleBoundSkepWallImpression.i1[2]"
		;
connectAttr "StockBrambleBoundSkepWallImpression3.o" "StockBrambleBoundSkepWallImpression.i1[3]"
		;
connectAttr "StockBrambleBoundSkepWallBinding.opr" "StockBrambleBoundSkepWallImpression0.i1"
		;
connectAttr "StockBrambleBoundSkepWallFormation.ocr" "StockBrambleBoundSkepWallImpression1.i1"
		;
connectAttr "StockBrambleBoundSkepWallStriation.ocr" "StockBrambleBoundSkepWallImpression2.i1"
		;
connectAttr "StockBrambleBoundSkepWallCombDirection.opr" "StockBrambleBoundSkepWallImpression3.i1"
		;
connectAttr "StockBrambleBoundSkepWallContact0.o" "StockBrambleBoundSkepWallContact.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallContact1.o" "StockBrambleBoundSkepWallContact.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallContact2.o" "StockBrambleBoundSkepWallContact.i1[2]"
		;
connectAttr "StockBrambleBoundSkepWallContact3.o" "StockBrambleBoundSkepWallContact.i1[3]"
		;
connectAttr "StockBrambleBoundSkepWallHold.opr" "StockBrambleBoundSkepWallContact0.i1"
		;
connectAttr "StockBrambleBoundSkepWallStriation.ocr" "StockBrambleBoundSkepWallContact1.i1"
		;
connectAttr "StockBrambleBoundSkepWallCombDirection.opr" "StockBrambleBoundSkepWallContact2.i1"
		;
connectAttr "StockBrambleBoundSkepWallFormation.ocr" "StockBrambleBoundSkepWallContact3.i1"
		;
connectAttr "StockBrambleBoundSkepWallSizing0.o" "StockBrambleBoundSkepWallSizing.i1[0]"
		;
connectAttr "StockBrambleBoundSkepWallSizing1.o" "StockBrambleBoundSkepWallSizing.i1[1]"
		;
connectAttr "StockBrambleBoundSkepWallSizing2.o" "StockBrambleBoundSkepWallSizing.i1[2]"
		;
connectAttr "StockBrambleBoundSkepWallSizing3.o" "StockBrambleBoundSkepWallSizing.i1[3]"
		;
connectAttr "StockBrambleBoundSkepWallSplits.ocr" "StockBrambleBoundSkepWallSizing0.i1"
		;
connectAttr "StockBrambleBoundSkepWallCombDirection.opr" "StockBrambleBoundSkepWallSizing1.i1"
		;
connectAttr "StockBrambleBoundSkepWallFormation.ocr" "StockBrambleBoundSkepWallSizing2.i1"
		;
connectAttr "StockBrambleBoundSkepWallStriation.ocr" "StockBrambleBoundSkepWallSizing3.i1"
		;
connectAttr "StockBrambleBoundSkepWallImpression.o1" "StockBrambleBoundSkepWallPigment.v"
		;
connectAttr "StockBrambleBoundSkepWallSizing.o1" "StockBrambleBoundSkepWallScatter.v"
		;
connectAttr "StockBrambleBoundSkepWallContact.o1" "StockBrambleBoundSkepWallSection.v"
		;
connectAttr "StockBrambleBoundSkepWallSection.ocr" "StockBrambleBoundSkepWallStrike.bv"
		;
connectAttr "StockBrambleBoundSkepWallPigment.oc" "StockBrambleBoundSkepWall.base_color"
		;
connectAttr "StockBrambleBoundSkepWallScatter.ocr" "StockBrambleBoundSkepWall.specular_roughness"
		;
connectAttr "StockBrambleBoundSkepWallStrike.o" "StockBrambleBoundSkepWall.n";
connectAttr "StockBrambleBoundSkepWall.out" "StockBrambleBoundSkepWallSG.ss";
connectAttr "StockBrambleBoundSkepWallBenchShape.iog" "StockBrambleBoundSkepWallSG.dsm"
		 -na;
connectAttr "StockBrambleBoundSkepWallSG.msg" "materialInfo14.sg";
connectAttr "StockBrambleBoundSkepWall.widthCm" "polyPlane14.w";
connectAttr "StockBrambleBoundSkepWall.heightCm" "polyPlane14.h";
connectAttr "polyPlane14.out" "polyMoveVertex68.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex68.mp";
connectAttr "polyMoveVertex68.out" "polyMoveVertex69.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex69.mp";
connectAttr "polyMoveVertex69.out" "polyMoveVertex70.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex70.mp";
connectAttr "polyMoveVertex70.out" "polyMoveVertex71.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex71.mp";
connectAttr "polyMoveVertex71.out" "polyMoveVertex72.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex72.mp";
connectAttr "polyMoveVertex72.out" "polyMoveVertex73.ip";
connectAttr "StockBrambleBoundSkepWallBenchShape.wm" "polyMoveVertex73.mp";
connectAttr "StockBrambleBoundSkepWallSection.ocr" "StockBrambleBoundSkepWallReading.i1x"
		;
connectAttr "StockBrambleBoundSkepWallScatter.ocr" "StockBrambleBoundSkepWallReading.i1y"
		;
connectAttr "StockStrawBottleEnvelopeFormationChart.o" "StockStrawBottleEnvelopeFormation.uv"
		;
connectAttr "StockStrawBottleEnvelopeFormationChart.ofs" "StockStrawBottleEnvelopeFormation.fs"
		;
connectAttr "StockStrawBottleEnvelopeStriationChart.o" "StockStrawBottleEnvelopeStriation.uv"
		;
connectAttr "StockStrawBottleEnvelopeStriationChart.ofs" "StockStrawBottleEnvelopeStriation.fs"
		;
connectAttr "StockStrawBottleEnvelopeFibreTipsChart.o" "StockStrawBottleEnvelopeFibreTips.uv"
		;
connectAttr "StockStrawBottleEnvelopeFibreTipsChart.ofs" "StockStrawBottleEnvelopeFibreTips.fs"
		;
connectAttr "StockStrawBottleEnvelopeGuardHairSpacing.o" "StockStrawBottleEnvelopeGuardHair.uv"
		;
connectAttr "StockStrawBottleEnvelopeGuardHairSpacing.ofs" "StockStrawBottleEnvelopeGuardHair.fs"
		;
connectAttr "StockStrawBottleEnvelopeUndercoatChart.o" "StockStrawBottleEnvelopeUndercoat.uv"
		;
connectAttr "StockStrawBottleEnvelopeUndercoatChart.ofs" "StockStrawBottleEnvelopeUndercoat.fs"
		;
connectAttr "StockStrawBottleEnvelopePoints0.o" "StockStrawBottleEnvelopePoints.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopePoints1.o" "StockStrawBottleEnvelopePoints.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeGuardHair.ocr" "StockStrawBottleEnvelopePoints0.i1"
		;
connectAttr "StockStrawBottleEnvelopeFibreTips.ocr" "StockStrawBottleEnvelopePoints1.i1"
		;
connectAttr "StockStrawBottleEnvelopePoints.o1" "StockStrawBottleEnvelopeCombDirection.c1r"
		;
connectAttr "StockStrawBottleEnvelopeUndercoat.ocr" "StockStrawBottleEnvelopeCombDirection.c2r"
		;
connectAttr "StockStrawBottleEnvelopeFormation.ocr" "StockStrawBottleEnvelopeCombDirection.b"
		;
connectAttr "StockStrawBottleEnvelopeRushSpacing.o" "StockStrawBottleEnvelopeRush.uv"
		;
connectAttr "StockStrawBottleEnvelopeRushSpacing.ofs" "StockStrawBottleEnvelopeRush.fs"
		;
connectAttr "StockStrawBottleEnvelopeNodesSpacing.o" "StockStrawBottleEnvelopeNodes.uv"
		;
connectAttr "StockStrawBottleEnvelopeNodesSpacing.ofs" "StockStrawBottleEnvelopeNodes.fs"
		;
connectAttr "StockStrawBottleEnvelopeStems0.o" "StockStrawBottleEnvelopeStems.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopeStems1.o" "StockStrawBottleEnvelopeStems.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeRush.ocr" "StockStrawBottleEnvelopeStems0.i1"
		;
connectAttr "StockStrawBottleEnvelopeNodes.ocr" "StockStrawBottleEnvelopeStems1.i1"
		;
connectAttr "StockStrawBottleEnvelopeLashingSpacing.o" "StockStrawBottleEnvelopeLashing.uv"
		;
connectAttr "StockStrawBottleEnvelopeLashingSpacing.ofs" "StockStrawBottleEnvelopeLashing.fs"
		;
connectAttr "StockStrawBottleEnvelopeTurnSpacing.o" "StockStrawBottleEnvelopeTurn.uv"
		;
connectAttr "StockStrawBottleEnvelopeTurnSpacing.ofs" "StockStrawBottleEnvelopeTurn.fs"
		;
connectAttr "StockStrawBottleEnvelopeLashing.ocr" "StockStrawBottleEnvelopeBind.ft"
		;
connectAttr "StockStrawBottleEnvelopeTurn.ocr" "StockStrawBottleEnvelopeBind.st"
		;
connectAttr "StockStrawBottleEnvelopeLashing.ocr" "StockStrawBottleEnvelopeBind.ctr"
		;
connectAttr "StockStrawBottleEnvelopeTurn.ocr" "StockStrawBottleEnvelopeBind.cfr"
		;
connectAttr "StockStrawBottleEnvelopeTwistSpacing.o" "StockStrawBottleEnvelopeTwist.uv"
		;
connectAttr "StockStrawBottleEnvelopeTwistSpacing.ofs" "StockStrawBottleEnvelopeTwist.fs"
		;
connectAttr "StockStrawBottleEnvelopeTwine0.o" "StockStrawBottleEnvelopeTwine.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopeTwine1.o" "StockStrawBottleEnvelopeTwine.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeTwist.ocr" "StockStrawBottleEnvelopeTwine0.i1"
		;
connectAttr "StockStrawBottleEnvelopeBind.ocr" "StockStrawBottleEnvelopeTwine1.i1"
		;
connectAttr "StockStrawBottleEnvelopePinchSpacing.o" "StockStrawBottleEnvelopePinch.uv"
		;
connectAttr "StockStrawBottleEnvelopePinchSpacing.ofs" "StockStrawBottleEnvelopePinch.fs"
		;
connectAttr "StockStrawBottleEnvelopePinch.ocr" "StockStrawBottleEnvelopeNip.v";
connectAttr "StockStrawBottleEnvelopeNip.ocr" "StockStrawBottleEnvelopeCompression.i1x"
		;
connectAttr "StockStrawBottleEnvelopeStems.o1" "StockStrawBottleEnvelopeCompression.i2x"
		;
connectAttr "StockStrawBottleEnvelopeTwine.o1" "StockStrawBottleEnvelopeKnot.c1r"
		;
connectAttr "StockStrawBottleEnvelopeStems.o1" "StockStrawBottleEnvelopeKnot.c2r"
		;
connectAttr "StockStrawBottleEnvelopeBind.ocr" "StockStrawBottleEnvelopeKnot.b";
connectAttr "StockStrawBottleEnvelopeCompression.ox" "StockStrawBottleEnvelopeRope.ft"
		;
connectAttr "StockStrawBottleEnvelopeTwine.o1" "StockStrawBottleEnvelopeRope.st"
		;
connectAttr "StockStrawBottleEnvelopeCompression.ox" "StockStrawBottleEnvelopeRope.ctr"
		;
connectAttr "StockStrawBottleEnvelopeTwine.o1" "StockStrawBottleEnvelopeRope.cfr"
		;
connectAttr "StockStrawBottleEnvelopeImpression0.o" "StockStrawBottleEnvelopeImpression.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopeImpression1.o" "StockStrawBottleEnvelopeImpression.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeImpression2.o" "StockStrawBottleEnvelopeImpression.i1[2]"
		;
connectAttr "StockStrawBottleEnvelopeImpression3.o" "StockStrawBottleEnvelopeImpression.i1[3]"
		;
connectAttr "StockStrawBottleEnvelopeKnot.opr" "StockStrawBottleEnvelopeImpression0.i1"
		;
connectAttr "StockStrawBottleEnvelopeFormation.ocr" "StockStrawBottleEnvelopeImpression1.i1"
		;
connectAttr "StockStrawBottleEnvelopeStriation.ocr" "StockStrawBottleEnvelopeImpression2.i1"
		;
connectAttr "StockStrawBottleEnvelopeCombDirection.opr" "StockStrawBottleEnvelopeImpression3.i1"
		;
connectAttr "StockStrawBottleEnvelopeContact0.o" "StockStrawBottleEnvelopeContact.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopeContact1.o" "StockStrawBottleEnvelopeContact.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeContact2.o" "StockStrawBottleEnvelopeContact.i1[2]"
		;
connectAttr "StockStrawBottleEnvelopeContact3.o" "StockStrawBottleEnvelopeContact.i1[3]"
		;
connectAttr "StockStrawBottleEnvelopeRope.ocr" "StockStrawBottleEnvelopeContact0.i1"
		;
connectAttr "StockStrawBottleEnvelopeStriation.ocr" "StockStrawBottleEnvelopeContact1.i1"
		;
connectAttr "StockStrawBottleEnvelopeCombDirection.opr" "StockStrawBottleEnvelopeContact2.i1"
		;
connectAttr "StockStrawBottleEnvelopeFormation.ocr" "StockStrawBottleEnvelopeContact3.i1"
		;
connectAttr "StockStrawBottleEnvelopeSizing0.o" "StockStrawBottleEnvelopeSizing.i1[0]"
		;
connectAttr "StockStrawBottleEnvelopeSizing1.o" "StockStrawBottleEnvelopeSizing.i1[1]"
		;
connectAttr "StockStrawBottleEnvelopeSizing2.o" "StockStrawBottleEnvelopeSizing.i1[2]"
		;
connectAttr "StockStrawBottleEnvelopeSizing3.o" "StockStrawBottleEnvelopeSizing.i1[3]"
		;
connectAttr "StockStrawBottleEnvelopeRush.ocr" "StockStrawBottleEnvelopeSizing0.i1"
		;
connectAttr "StockStrawBottleEnvelopeCombDirection.opr" "StockStrawBottleEnvelopeSizing1.i1"
		;
connectAttr "StockStrawBottleEnvelopeFormation.ocr" "StockStrawBottleEnvelopeSizing2.i1"
		;
connectAttr "StockStrawBottleEnvelopeStriation.ocr" "StockStrawBottleEnvelopeSizing3.i1"
		;
connectAttr "StockStrawBottleEnvelopeImpression.o1" "StockStrawBottleEnvelopePigment.v"
		;
connectAttr "StockStrawBottleEnvelopeSizing.o1" "StockStrawBottleEnvelopeScatter.v"
		;
connectAttr "StockStrawBottleEnvelopeContact.o1" "StockStrawBottleEnvelopeSection.v"
		;
connectAttr "StockStrawBottleEnvelopeSection.ocr" "StockStrawBottleEnvelopeStrike.bv"
		;
connectAttr "StockStrawBottleEnvelopePigment.oc" "StockStrawBottleEnvelope.base_color"
		;
connectAttr "StockStrawBottleEnvelopeScatter.ocr" "StockStrawBottleEnvelope.specular_roughness"
		;
connectAttr "StockStrawBottleEnvelopeStrike.o" "StockStrawBottleEnvelope.n";
connectAttr "StockStrawBottleEnvelope.out" "StockStrawBottleEnvelopeSG.ss";
connectAttr "StockStrawBottleEnvelopeBenchShape.iog" "StockStrawBottleEnvelopeSG.dsm"
		 -na;
connectAttr "StockStrawBottleEnvelopeSG.msg" "materialInfo15.sg";
connectAttr "StockStrawBottleEnvelope.widthCm" "polyPlane15.w";
connectAttr "StockStrawBottleEnvelope.heightCm" "polyPlane15.h";
connectAttr "polyPlane15.out" "polyMoveVertex74.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex74.mp";
connectAttr "polyMoveVertex74.out" "polyMoveVertex75.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex75.mp";
connectAttr "polyMoveVertex75.out" "polyMoveVertex76.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex76.mp";
connectAttr "polyMoveVertex76.out" "polyMoveVertex77.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex77.mp";
connectAttr "polyMoveVertex77.out" "polyMoveVertex78.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex78.mp";
connectAttr "polyMoveVertex78.out" "polyMoveVertex79.ip";
connectAttr "StockStrawBottleEnvelopeBenchShape.wm" "polyMoveVertex79.mp";
connectAttr "StockStrawBottleEnvelopeSection.ocr" "StockStrawBottleEnvelopeReading.i1x"
		;
connectAttr "StockStrawBottleEnvelopeScatter.ocr" "StockStrawBottleEnvelopeReading.i1y"
		;
connectAttr "StockOpenCaneSeatFormationChart.o" "StockOpenCaneSeatFormation.uv";
connectAttr "StockOpenCaneSeatFormationChart.ofs" "StockOpenCaneSeatFormation.fs"
		;
connectAttr "StockOpenCaneSeatStriationChart.o" "StockOpenCaneSeatStriation.uv";
connectAttr "StockOpenCaneSeatStriationChart.ofs" "StockOpenCaneSeatStriation.fs"
		;
connectAttr "StockOpenCaneSeatFibreTipsChart.o" "StockOpenCaneSeatFibreTips.uv";
connectAttr "StockOpenCaneSeatFibreTipsChart.ofs" "StockOpenCaneSeatFibreTips.fs"
		;
connectAttr "StockOpenCaneSeatGuardHairSpacing.o" "StockOpenCaneSeatGuardHair.uv"
		;
connectAttr "StockOpenCaneSeatGuardHairSpacing.ofs" "StockOpenCaneSeatGuardHair.fs"
		;
connectAttr "StockOpenCaneSeatUndercoatChart.o" "StockOpenCaneSeatUndercoat.uv";
connectAttr "StockOpenCaneSeatUndercoatChart.ofs" "StockOpenCaneSeatUndercoat.fs"
		;
connectAttr "StockOpenCaneSeatPoints0.o" "StockOpenCaneSeatPoints.i1[0]";
connectAttr "StockOpenCaneSeatPoints1.o" "StockOpenCaneSeatPoints.i1[1]";
connectAttr "StockOpenCaneSeatGuardHair.ocr" "StockOpenCaneSeatPoints0.i1";
connectAttr "StockOpenCaneSeatFibreTips.ocr" "StockOpenCaneSeatPoints1.i1";
connectAttr "StockOpenCaneSeatPoints.o1" "StockOpenCaneSeatCombDirection.c1r";
connectAttr "StockOpenCaneSeatUndercoat.ocr" "StockOpenCaneSeatCombDirection.c2r"
		;
connectAttr "StockOpenCaneSeatFormation.ocr" "StockOpenCaneSeatCombDirection.b";
connectAttr "StockOpenCaneSeatLeadSpacing.o" "StockOpenCaneSeatLead.uv";
connectAttr "StockOpenCaneSeatLeadSpacing.ofs" "StockOpenCaneSeatLead.fs";
connectAttr "StockOpenCaneSeatTrailSpacing.o" "StockOpenCaneSeatTrail.uv";
connectAttr "StockOpenCaneSeatTrailSpacing.ofs" "StockOpenCaneSeatTrail.fs";
connectAttr "StockOpenCaneSeatLead.ocr" "StockOpenCaneSeatPairVertical.ft";
connectAttr "StockOpenCaneSeatTrail.ocr" "StockOpenCaneSeatPairVertical.st";
connectAttr "StockOpenCaneSeatLead.ocr" "StockOpenCaneSeatPairVertical.ctr";
connectAttr "StockOpenCaneSeatTrail.ocr" "StockOpenCaneSeatPairVertical.cfr";
connectAttr "StockOpenCaneSeatTopSpacing.o" "StockOpenCaneSeatTop.uv";
connectAttr "StockOpenCaneSeatTopSpacing.ofs" "StockOpenCaneSeatTop.fs";
connectAttr "StockOpenCaneSeatBottomSpacing.o" "StockOpenCaneSeatBottom.uv";
connectAttr "StockOpenCaneSeatBottomSpacing.ofs" "StockOpenCaneSeatBottom.fs";
connectAttr "StockOpenCaneSeatTop.ocr" "StockOpenCaneSeatPairLateral.ft";
connectAttr "StockOpenCaneSeatBottom.ocr" "StockOpenCaneSeatPairLateral.st";
connectAttr "StockOpenCaneSeatTop.ocr" "StockOpenCaneSeatPairLateral.ctr";
connectAttr "StockOpenCaneSeatBottom.ocr" "StockOpenCaneSeatPairLateral.cfr";
connectAttr "StockOpenCaneSeatCourseSpacing.o" "StockOpenCaneSeatCourse.uv";
connectAttr "StockOpenCaneSeatCourseSpacing.ofs" "StockOpenCaneSeatCourse.fs";
connectAttr "StockOpenCaneSeatAdvance.o1" "StockOpenCaneSeatRiserSpacing.ofu";
connectAttr "StockOpenCaneSeatRiserSpacing.o" "StockOpenCaneSeatRiser.uv";
connectAttr "StockOpenCaneSeatRiserSpacing.ofs" "StockOpenCaneSeatRiser.fs";
connectAttr "StockOpenCaneSeatRetreat.o1" "StockOpenCaneSeatFallerSpacing.ofu";
connectAttr "StockOpenCaneSeatFallerSpacing.o" "StockOpenCaneSeatFaller.uv";
connectAttr "StockOpenCaneSeatFallerSpacing.ofs" "StockOpenCaneSeatFaller.fs";
connectAttr "StockOpenCaneSeatAdvance0.o" "StockOpenCaneSeatAdvance.i1[0]";
connectAttr "StockOpenCaneSeatCourse.ocr" "StockOpenCaneSeatAdvance0.i1";
connectAttr "StockOpenCaneSeatRetreat0.o" "StockOpenCaneSeatRetreat.i1[0]";
connectAttr "StockOpenCaneSeatCourse.ocr" "StockOpenCaneSeatRetreat0.i1";
connectAttr "StockOpenCaneSeatRiser.ocr" "StockOpenCaneSeatDiamond.ft";
connectAttr "StockOpenCaneSeatFaller.ocr" "StockOpenCaneSeatDiamond.st";
connectAttr "StockOpenCaneSeatRiser.ocr" "StockOpenCaneSeatDiamond.ctr";
connectAttr "StockOpenCaneSeatFaller.ocr" "StockOpenCaneSeatDiamond.cfr";
connectAttr "StockOpenCaneSeatPairVertical.ocr" "StockOpenCaneSeatSplints.ft";
connectAttr "StockOpenCaneSeatPairLateral.ocr" "StockOpenCaneSeatSplints.st";
connectAttr "StockOpenCaneSeatPairVertical.ocr" "StockOpenCaneSeatSplints.ctr";
connectAttr "StockOpenCaneSeatPairLateral.ocr" "StockOpenCaneSeatSplints.cfr";
connectAttr "StockOpenCaneSeatSplints.ocr" "StockOpenCaneSeatSixWays.ft";
connectAttr "StockOpenCaneSeatDiamond.ocr" "StockOpenCaneSeatSixWays.st";
connectAttr "StockOpenCaneSeatSplints.ocr" "StockOpenCaneSeatSixWays.ctr";
connectAttr "StockOpenCaneSeatDiamond.ocr" "StockOpenCaneSeatSixWays.cfr";
connectAttr "StockOpenCaneSeatStaggerLift0Spacing.o" "StockOpenCaneSeatStaggerLift0.uv"
		;
connectAttr "StockOpenCaneSeatStaggerLift0Spacing.ofs" "StockOpenCaneSeatStaggerLift0.fs"
		;
connectAttr "StockOpenCaneSeatStaggerLift1Spacing.o" "StockOpenCaneSeatStaggerLift1.uv"
		;
connectAttr "StockOpenCaneSeatStaggerLift1Spacing.ofs" "StockOpenCaneSeatStaggerLift1.fs"
		;
connectAttr "StockOpenCaneSeatStaggerShuttleSpacing.o" "StockOpenCaneSeatStaggerShuttle.uv"
		;
connectAttr "StockOpenCaneSeatStaggerShuttleSpacing.ofs" "StockOpenCaneSeatStaggerShuttle.fs"
		;
connectAttr "StockOpenCaneSeatStaggerLift0.oc" "StockOpenCaneSeatStaggerShuttle.cel[0].ec"
		;
connectAttr "StockOpenCaneSeatStaggerLift1.oc" "StockOpenCaneSeatStaggerShuttle.cel[1].ec"
		;
connectAttr "StockOpenCaneSeatPairVertical.ocr" "StockOpenCaneSeatHigh.c1r";
connectAttr "StockOpenCaneSeatPairLateral.ocr" "StockOpenCaneSeatHigh.c2r";
connectAttr "StockOpenCaneSeatStaggerShuttle.ocr" "StockOpenCaneSeatHigh.b";
connectAttr "StockOpenCaneSeatOver0.o" "StockOpenCaneSeatOver.i1[0]";
connectAttr "StockOpenCaneSeatOver1.o" "StockOpenCaneSeatOver.i1[1]";
connectAttr "StockOpenCaneSeatSplints.ocr" "StockOpenCaneSeatOver0.i1";
connectAttr "StockOpenCaneSeatHigh.opr" "StockOpenCaneSeatOver1.i1";
connectAttr "StockOpenCaneSeatLevel0.o" "StockOpenCaneSeatLevel.i1[0]";
connectAttr "StockOpenCaneSeatLevel1.o" "StockOpenCaneSeatLevel.i1[1]";
connectAttr "StockOpenCaneSeatDiamond.ocr" "StockOpenCaneSeatLevel0.i1";
connectAttr "StockOpenCaneSeatSplints.ocr" "StockOpenCaneSeatLevel1.i1";
connectAttr "StockOpenCaneSeatDiamond.ocr" "StockOpenCaneSeatRind.c1r";
connectAttr "StockOpenCaneSeatOver.o1" "StockOpenCaneSeatRind.c2r";
connectAttr "StockOpenCaneSeatDiamond.ocr" "StockOpenCaneSeatRind.b";
connectAttr "StockOpenCaneSeatOver.o1" "StockOpenCaneSeatRises.ft";
connectAttr "StockOpenCaneSeatLevel.o1" "StockOpenCaneSeatRises.st";
connectAttr "StockOpenCaneSeatOver.o1" "StockOpenCaneSeatRises.ctr";
connectAttr "StockOpenCaneSeatLevel.o1" "StockOpenCaneSeatRises.cfr";
connectAttr "StockOpenCaneSeatShine0.o" "StockOpenCaneSeatShine.i1[0]";
connectAttr "StockOpenCaneSeatShine1.o" "StockOpenCaneSeatShine.i1[1]";
connectAttr "StockOpenCaneSeatRind.opr" "StockOpenCaneSeatShine0.i1";
connectAttr "StockOpenCaneSeatCombDirection.opr" "StockOpenCaneSeatShine1.i1";
connectAttr "StockOpenCaneSeatImpression0.o" "StockOpenCaneSeatImpression.i1[0]"
		;
connectAttr "StockOpenCaneSeatImpression1.o" "StockOpenCaneSeatImpression.i1[1]"
		;
connectAttr "StockOpenCaneSeatImpression2.o" "StockOpenCaneSeatImpression.i1[2]"
		;
connectAttr "StockOpenCaneSeatImpression3.o" "StockOpenCaneSeatImpression.i1[3]"
		;
connectAttr "StockOpenCaneSeatRind.opr" "StockOpenCaneSeatImpression0.i1";
connectAttr "StockOpenCaneSeatFormation.ocr" "StockOpenCaneSeatImpression1.i1";
connectAttr "StockOpenCaneSeatStriation.ocr" "StockOpenCaneSeatImpression2.i1";
connectAttr "StockOpenCaneSeatCombDirection.opr" "StockOpenCaneSeatImpression3.i1"
		;
connectAttr "StockOpenCaneSeatContact0.o" "StockOpenCaneSeatContact.i1[0]";
connectAttr "StockOpenCaneSeatContact1.o" "StockOpenCaneSeatContact.i1[1]";
connectAttr "StockOpenCaneSeatContact2.o" "StockOpenCaneSeatContact.i1[2]";
connectAttr "StockOpenCaneSeatContact3.o" "StockOpenCaneSeatContact.i1[3]";
connectAttr "StockOpenCaneSeatRises.ocr" "StockOpenCaneSeatContact0.i1";
connectAttr "StockOpenCaneSeatStriation.ocr" "StockOpenCaneSeatContact1.i1";
connectAttr "StockOpenCaneSeatCombDirection.opr" "StockOpenCaneSeatContact2.i1";
connectAttr "StockOpenCaneSeatFormation.ocr" "StockOpenCaneSeatContact3.i1";
connectAttr "StockOpenCaneSeatSizing0.o" "StockOpenCaneSeatSizing.i1[0]";
connectAttr "StockOpenCaneSeatSizing1.o" "StockOpenCaneSeatSizing.i1[1]";
connectAttr "StockOpenCaneSeatSizing2.o" "StockOpenCaneSeatSizing.i1[2]";
connectAttr "StockOpenCaneSeatSizing3.o" "StockOpenCaneSeatSizing.i1[3]";
connectAttr "StockOpenCaneSeatShine.o1" "StockOpenCaneSeatSizing0.i1";
connectAttr "StockOpenCaneSeatCombDirection.opr" "StockOpenCaneSeatSizing1.i1";
connectAttr "StockOpenCaneSeatFormation.ocr" "StockOpenCaneSeatSizing2.i1";
connectAttr "StockOpenCaneSeatStriation.ocr" "StockOpenCaneSeatSizing3.i1";
connectAttr "StockOpenCaneSeatImpression.o1" "StockOpenCaneSeatPigment.v";
connectAttr "StockOpenCaneSeatSizing.o1" "StockOpenCaneSeatScatter.v";
connectAttr "StockOpenCaneSeatContact.o1" "StockOpenCaneSeatSection.v";
connectAttr "StockOpenCaneSeatSixWays.ocr" "StockOpenCaneSeatOpacity.v";
connectAttr "StockOpenCaneSeatSection.ocr" "StockOpenCaneSeatStrike.bv";
connectAttr "StockOpenCaneSeatPigment.oc" "StockOpenCaneSeat.base_color";
connectAttr "StockOpenCaneSeatScatter.ocr" "StockOpenCaneSeat.specular_roughness"
		;
connectAttr "StockOpenCaneSeatStrike.o" "StockOpenCaneSeat.n";
connectAttr "StockOpenCaneSeatOpacity.oc" "StockOpenCaneSeat.opacity";
connectAttr "StockOpenCaneSeat.out" "StockOpenCaneSeatSG.ss";
connectAttr "StockOpenCaneSeatBenchShape.iog" "StockOpenCaneSeatSG.dsm" -na;
connectAttr "StockOpenCaneSeatSG.msg" "materialInfo16.sg";
connectAttr "StockOpenCaneSeat.widthCm" "polyPlane16.w";
connectAttr "StockOpenCaneSeat.heightCm" "polyPlane16.h";
connectAttr "polyPlane16.out" "polyMoveVertex80.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex80.mp";
connectAttr "polyMoveVertex80.out" "polyMoveVertex81.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex81.mp";
connectAttr "polyMoveVertex81.out" "polyMoveVertex82.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex82.mp";
connectAttr "polyMoveVertex82.out" "polyMoveVertex83.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex83.mp";
connectAttr "polyMoveVertex83.out" "polyMoveVertex84.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex84.mp";
connectAttr "polyMoveVertex84.out" "polyMoveVertex85.ip";
connectAttr "StockOpenCaneSeatBenchShape.wm" "polyMoveVertex85.mp";
connectAttr "StockOpenCaneSeatSection.ocr" "StockOpenCaneSeatReading.i1x";
connectAttr "StockOpenCaneSeatScatter.ocr" "StockOpenCaneSeatReading.i1y";
connectAttr "StockOpenCaneSeatOpacity.ocr" "StockOpenCaneSeatReading.i1z";
connectAttr "StockCrimpedBottleWrapperFormationChart.o" "StockCrimpedBottleWrapperFormation.uv"
		;
connectAttr "StockCrimpedBottleWrapperFormationChart.ofs" "StockCrimpedBottleWrapperFormation.fs"
		;
connectAttr "StockCrimpedBottleWrapperStriationChart.o" "StockCrimpedBottleWrapperStriation.uv"
		;
connectAttr "StockCrimpedBottleWrapperStriationChart.ofs" "StockCrimpedBottleWrapperStriation.fs"
		;
connectAttr "StockCrimpedBottleWrapperFibreTipsChart.o" "StockCrimpedBottleWrapperFibreTips.uv"
		;
connectAttr "StockCrimpedBottleWrapperFibreTipsChart.ofs" "StockCrimpedBottleWrapperFibreTips.fs"
		;
connectAttr "StockCrimpedBottleWrapperFeltSideChart.o" "StockCrimpedBottleWrapperFeltSide.uv"
		;
connectAttr "StockCrimpedBottleWrapperFeltSideChart.ofs" "StockCrimpedBottleWrapperFeltSide.fs"
		;
connectAttr "StockCrimpedBottleWrapperFeltSide.ocr" "StockCrimpedBottleWrapperFibreEnds.v"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre0.o" "StockCrimpedBottleWrapperShortFibre.i1[0]"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre1.o" "StockCrimpedBottleWrapperShortFibre.i1[1]"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre2.o" "StockCrimpedBottleWrapperShortFibre.i1[2]"
		;
connectAttr "StockCrimpedBottleWrapperFibreTips.ocr" "StockCrimpedBottleWrapperShortFibre0.i1"
		;
connectAttr "StockCrimpedBottleWrapperFibreEnds.ocr" "StockCrimpedBottleWrapperShortFibre1.i1"
		;
connectAttr "StockCrimpedBottleWrapperStriation.ocr" "StockCrimpedBottleWrapperShortFibre2.i1"
		;
connectAttr "StockCrimpedBottleWrapperRollersSpacing.o" "StockCrimpedBottleWrapperRollers.uv"
		;
connectAttr "StockCrimpedBottleWrapperRollersSpacing.ofs" "StockCrimpedBottleWrapperRollers.fs"
		;
connectAttr "StockCrimpedBottleWrapperRollers.ocr" "StockCrimpedBottleWrapperPressure.v"
		;
connectAttr "StockCrimpedBottleWrapperCrest0.o" "StockCrimpedBottleWrapperCrest.i1[0]"
		;
connectAttr "StockCrimpedBottleWrapperCrest1.o" "StockCrimpedBottleWrapperCrest.i1[1]"
		;
connectAttr "StockCrimpedBottleWrapperCrest2.o" "StockCrimpedBottleWrapperCrest.i1[2]"
		;
connectAttr "StockCrimpedBottleWrapperRollers.ocr" "StockCrimpedBottleWrapperCrest0.i1"
		;
connectAttr "StockCrimpedBottleWrapperPressure.ocr" "StockCrimpedBottleWrapperCrest1.i1"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre.o1" "StockCrimpedBottleWrapperCrest2.i1"
		;
connectAttr "StockCrimpedBottleWrapperImpression0.o" "StockCrimpedBottleWrapperImpression.i1[0]"
		;
connectAttr "StockCrimpedBottleWrapperImpression1.o" "StockCrimpedBottleWrapperImpression.i1[1]"
		;
connectAttr "StockCrimpedBottleWrapperImpression2.o" "StockCrimpedBottleWrapperImpression.i1[2]"
		;
connectAttr "StockCrimpedBottleWrapperImpression3.o" "StockCrimpedBottleWrapperImpression.i1[3]"
		;
connectAttr "StockCrimpedBottleWrapperCrest.o1" "StockCrimpedBottleWrapperImpression0.i1"
		;
connectAttr "StockCrimpedBottleWrapperFormation.ocr" "StockCrimpedBottleWrapperImpression1.i1"
		;
connectAttr "StockCrimpedBottleWrapperStriation.ocr" "StockCrimpedBottleWrapperImpression2.i1"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre.o1" "StockCrimpedBottleWrapperImpression3.i1"
		;
connectAttr "StockCrimpedBottleWrapperContact0.o" "StockCrimpedBottleWrapperContact.i1[0]"
		;
connectAttr "StockCrimpedBottleWrapperContact1.o" "StockCrimpedBottleWrapperContact.i1[1]"
		;
connectAttr "StockCrimpedBottleWrapperContact2.o" "StockCrimpedBottleWrapperContact.i1[2]"
		;
connectAttr "StockCrimpedBottleWrapperContact3.o" "StockCrimpedBottleWrapperContact.i1[3]"
		;
connectAttr "StockCrimpedBottleWrapperRollers.ocr" "StockCrimpedBottleWrapperContact0.i1"
		;
connectAttr "StockCrimpedBottleWrapperStriation.ocr" "StockCrimpedBottleWrapperContact1.i1"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre.o1" "StockCrimpedBottleWrapperContact2.i1"
		;
connectAttr "StockCrimpedBottleWrapperFormation.ocr" "StockCrimpedBottleWrapperContact3.i1"
		;
connectAttr "StockCrimpedBottleWrapperSizing0.o" "StockCrimpedBottleWrapperSizing.i1[0]"
		;
connectAttr "StockCrimpedBottleWrapperSizing1.o" "StockCrimpedBottleWrapperSizing.i1[1]"
		;
connectAttr "StockCrimpedBottleWrapperSizing2.o" "StockCrimpedBottleWrapperSizing.i1[2]"
		;
connectAttr "StockCrimpedBottleWrapperSizing3.o" "StockCrimpedBottleWrapperSizing.i1[3]"
		;
connectAttr "StockCrimpedBottleWrapperPressure.ocr" "StockCrimpedBottleWrapperSizing0.i1"
		;
connectAttr "StockCrimpedBottleWrapperShortFibre.o1" "StockCrimpedBottleWrapperSizing1.i1"
		;
connectAttr "StockCrimpedBottleWrapperFormation.ocr" "StockCrimpedBottleWrapperSizing2.i1"
		;
connectAttr "StockCrimpedBottleWrapperStriation.ocr" "StockCrimpedBottleWrapperSizing3.i1"
		;
connectAttr "StockCrimpedBottleWrapperImpression.o1" "StockCrimpedBottleWrapperPigment.v"
		;
connectAttr "StockCrimpedBottleWrapperSizing.o1" "StockCrimpedBottleWrapperScatter.v"
		;
connectAttr "StockCrimpedBottleWrapperContact.o1" "StockCrimpedBottleWrapperSection.v"
		;
connectAttr "StockCrimpedBottleWrapperSection.ocr" "StockCrimpedBottleWrapperStrike.bv"
		;
connectAttr "StockCrimpedBottleWrapperPigment.oc" "StockCrimpedBottleWrapper.base_color"
		;
connectAttr "StockCrimpedBottleWrapperScatter.ocr" "StockCrimpedBottleWrapper.specular_roughness"
		;
connectAttr "StockCrimpedBottleWrapperStrike.o" "StockCrimpedBottleWrapper.n";
connectAttr "StockCrimpedBottleWrapper.out" "StockCrimpedBottleWrapperSG.ss";
connectAttr "StockCrimpedBottleWrapperBenchShape.iog" "StockCrimpedBottleWrapperSG.dsm"
		 -na;
connectAttr "StockCrimpedBottleWrapperSG.msg" "materialInfo17.sg";
connectAttr "StockCrimpedBottleWrapper.widthCm" "polyPlane17.w";
connectAttr "StockCrimpedBottleWrapper.heightCm" "polyPlane17.h";
connectAttr "polyPlane17.out" "polyMoveVertex86.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex86.mp";
connectAttr "polyMoveVertex86.out" "polyMoveVertex87.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex87.mp";
connectAttr "polyMoveVertex87.out" "polyMoveVertex88.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex88.mp";
connectAttr "polyMoveVertex88.out" "polyMoveVertex89.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex89.mp";
connectAttr "polyMoveVertex89.out" "polyMoveVertex90.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex90.mp";
connectAttr "polyMoveVertex90.out" "polyMoveVertex91.ip";
connectAttr "StockCrimpedBottleWrapperBenchShape.wm" "polyMoveVertex91.mp";
connectAttr "StockCrimpedBottleWrapperSection.ocr" "StockCrimpedBottleWrapperReading.i1x"
		;
connectAttr "StockCrimpedBottleWrapperScatter.ocr" "StockCrimpedBottleWrapperReading.i1y"
		;
connectAttr "StockRuledDaybookLeafFormationChart.o" "StockRuledDaybookLeafFormation.uv"
		;
connectAttr "StockRuledDaybookLeafFormationChart.ofs" "StockRuledDaybookLeafFormation.fs"
		;
connectAttr "StockRuledDaybookLeafStriationChart.o" "StockRuledDaybookLeafStriation.uv"
		;
connectAttr "StockRuledDaybookLeafStriationChart.ofs" "StockRuledDaybookLeafStriation.fs"
		;
connectAttr "StockRuledDaybookLeafFibreTipsChart.o" "StockRuledDaybookLeafFibreTips.uv"
		;
connectAttr "StockRuledDaybookLeafFibreTipsChart.ofs" "StockRuledDaybookLeafFibreTips.fs"
		;
connectAttr "StockRuledDaybookLeafFeltSideChart.o" "StockRuledDaybookLeafFeltSide.uv"
		;
connectAttr "StockRuledDaybookLeafFeltSideChart.ofs" "StockRuledDaybookLeafFeltSide.fs"
		;
connectAttr "StockRuledDaybookLeafFeltSide.ocr" "StockRuledDaybookLeafFibreEnds.v"
		;
connectAttr "StockRuledDaybookLeafShortFibre0.o" "StockRuledDaybookLeafShortFibre.i1[0]"
		;
connectAttr "StockRuledDaybookLeafShortFibre1.o" "StockRuledDaybookLeafShortFibre.i1[1]"
		;
connectAttr "StockRuledDaybookLeafShortFibre2.o" "StockRuledDaybookLeafShortFibre.i1[2]"
		;
connectAttr "StockRuledDaybookLeafFibreTips.ocr" "StockRuledDaybookLeafShortFibre0.i1"
		;
connectAttr "StockRuledDaybookLeafFibreEnds.ocr" "StockRuledDaybookLeafShortFibre1.i1"
		;
connectAttr "StockRuledDaybookLeafStriation.ocr" "StockRuledDaybookLeafShortFibre2.i1"
		;
connectAttr "StockRuledDaybookLeafBaselinesSpacing.o" "StockRuledDaybookLeafBaselines.uv"
		;
connectAttr "StockRuledDaybookLeafBaselinesSpacing.ofs" "StockRuledDaybookLeafBaselines.fs"
		;
connectAttr "StockRuledDaybookLeafRulingPensSpacing.o" "StockRuledDaybookLeafRulingPens.uv"
		;
connectAttr "StockRuledDaybookLeafRulingPensSpacing.ofs" "StockRuledDaybookLeafRulingPens.fs"
		;
connectAttr "StockRuledDaybookLeafChaseSpacing.o" "StockRuledDaybookLeafChase.uv"
		;
connectAttr "StockRuledDaybookLeafChaseSpacing.ofs" "StockRuledDaybookLeafChase.fs"
		;
connectAttr "StockRuledDaybookLeafFormation.ocr" "StockRuledDaybookLeafIvory.v";
connectAttr "StockRuledDaybookLeafBaselines.ocr" "StockRuledDaybookLeafBlue.v";
connectAttr "StockRuledDaybookLeafRulingPens.ocr" "StockRuledDaybookLeafRed.v";
connectAttr "StockRuledDaybookLeafRed.ocr" "StockRuledDaybookLeafDoubleEntry.c1r"
		;
connectAttr "StockRuledDaybookLeafBlue.ocr" "StockRuledDaybookLeafDoubleEntry.c2r"
		;
connectAttr "StockRuledDaybookLeafRulingPens.ocr" "StockRuledDaybookLeafDoubleEntry.b"
		;
connectAttr "StockRuledDaybookLeafRulingPens.ocr" "StockRuledDaybookLeafRuling.ft"
		;
connectAttr "StockRuledDaybookLeafBaselines.ocr" "StockRuledDaybookLeafRuling.st"
		;
connectAttr "StockRuledDaybookLeafRulingPens.ocr" "StockRuledDaybookLeafRuling.ctr"
		;
connectAttr "StockRuledDaybookLeafBaselines.ocr" "StockRuledDaybookLeafRuling.cfr"
		;
connectAttr "StockRuledDaybookLeafChase.ocr" "StockRuledDaybookLeafNib.i1x";
connectAttr "StockRuledDaybookLeafRuling.ocr" "StockRuledDaybookLeafNib.i2x";
connectAttr "StockRuledDaybookLeafDoubleEntry.opr" "StockRuledDaybookLeafWritingTable.c1r"
		;
connectAttr "StockRuledDaybookLeafIvory.ocr" "StockRuledDaybookLeafWritingTable.c2r"
		;
connectAttr "StockRuledDaybookLeafChase.ocr" "StockRuledDaybookLeafWritingTable.b"
		;
connectAttr "StockRuledDaybookLeafFilm0.o" "StockRuledDaybookLeafFilm.i1[0]";
connectAttr "StockRuledDaybookLeafFilm1.o" "StockRuledDaybookLeafFilm.i1[1]";
connectAttr "StockRuledDaybookLeafNib.ox" "StockRuledDaybookLeafFilm0.i1";
connectAttr "StockRuledDaybookLeafShortFibre.o1" "StockRuledDaybookLeafFilm1.i1"
		;
connectAttr "StockRuledDaybookLeafImpression0.o" "StockRuledDaybookLeafImpression.i1[0]"
		;
connectAttr "StockRuledDaybookLeafImpression1.o" "StockRuledDaybookLeafImpression.i1[1]"
		;
connectAttr "StockRuledDaybookLeafImpression2.o" "StockRuledDaybookLeafImpression.i1[2]"
		;
connectAttr "StockRuledDaybookLeafImpression3.o" "StockRuledDaybookLeafImpression.i1[3]"
		;
connectAttr "StockRuledDaybookLeafWritingTable.opr" "StockRuledDaybookLeafImpression0.i1"
		;
connectAttr "StockRuledDaybookLeafFormation.ocr" "StockRuledDaybookLeafImpression1.i1"
		;
connectAttr "StockRuledDaybookLeafStriation.ocr" "StockRuledDaybookLeafImpression2.i1"
		;
connectAttr "StockRuledDaybookLeafShortFibre.o1" "StockRuledDaybookLeafImpression3.i1"
		;
connectAttr "StockRuledDaybookLeafContact0.o" "StockRuledDaybookLeafContact.i1[0]"
		;
connectAttr "StockRuledDaybookLeafContact1.o" "StockRuledDaybookLeafContact.i1[1]"
		;
connectAttr "StockRuledDaybookLeafContact2.o" "StockRuledDaybookLeafContact.i1[2]"
		;
connectAttr "StockRuledDaybookLeafContact3.o" "StockRuledDaybookLeafContact.i1[3]"
		;
connectAttr "StockRuledDaybookLeafFilm.o1" "StockRuledDaybookLeafContact0.i1";
connectAttr "StockRuledDaybookLeafStriation.ocr" "StockRuledDaybookLeafContact1.i1"
		;
connectAttr "StockRuledDaybookLeafShortFibre.o1" "StockRuledDaybookLeafContact2.i1"
		;
connectAttr "StockRuledDaybookLeafFormation.ocr" "StockRuledDaybookLeafContact3.i1"
		;
connectAttr "StockRuledDaybookLeafSizing0.o" "StockRuledDaybookLeafSizing.i1[0]"
		;
connectAttr "StockRuledDaybookLeafSizing1.o" "StockRuledDaybookLeafSizing.i1[1]"
		;
connectAttr "StockRuledDaybookLeafSizing2.o" "StockRuledDaybookLeafSizing.i1[2]"
		;
connectAttr "StockRuledDaybookLeafSizing3.o" "StockRuledDaybookLeafSizing.i1[3]"
		;
connectAttr "StockRuledDaybookLeafNib.ox" "StockRuledDaybookLeafSizing0.i1";
connectAttr "StockRuledDaybookLeafShortFibre.o1" "StockRuledDaybookLeafSizing1.i1"
		;
connectAttr "StockRuledDaybookLeafFormation.ocr" "StockRuledDaybookLeafSizing2.i1"
		;
connectAttr "StockRuledDaybookLeafStriation.ocr" "StockRuledDaybookLeafSizing3.i1"
		;
connectAttr "StockRuledDaybookLeafImpression.o1" "StockRuledDaybookLeafPigment.v"
		;
connectAttr "StockRuledDaybookLeafSizing.o1" "StockRuledDaybookLeafScatter.v";
connectAttr "StockRuledDaybookLeafContact.o1" "StockRuledDaybookLeafSection.v";
connectAttr "StockRuledDaybookLeafSection.ocr" "StockRuledDaybookLeafStrike.bv";
connectAttr "StockRuledDaybookLeafPigment.oc" "StockRuledDaybookLeaf.base_color"
		;
connectAttr "StockRuledDaybookLeafScatter.ocr" "StockRuledDaybookLeaf.specular_roughness"
		;
connectAttr "StockRuledDaybookLeafStrike.o" "StockRuledDaybookLeaf.n";
connectAttr "StockRuledDaybookLeaf.out" "StockRuledDaybookLeafSG.ss";
connectAttr "StockRuledDaybookLeafBenchShape.iog" "StockRuledDaybookLeafSG.dsm" 
		-na;
connectAttr "StockRuledDaybookLeafSG.msg" "materialInfo18.sg";
connectAttr "StockRuledDaybookLeaf.widthCm" "polyPlane18.w";
connectAttr "StockRuledDaybookLeaf.heightCm" "polyPlane18.h";
connectAttr "polyPlane18.out" "polyMoveVertex92.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex92.mp";
connectAttr "polyMoveVertex92.out" "polyMoveVertex93.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex93.mp";
connectAttr "polyMoveVertex93.out" "polyMoveVertex94.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex94.mp";
connectAttr "polyMoveVertex94.out" "polyMoveVertex95.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex95.mp";
connectAttr "polyMoveVertex95.out" "polyMoveVertex96.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex96.mp";
connectAttr "polyMoveVertex96.out" "polyMoveVertex97.ip";
connectAttr "StockRuledDaybookLeafBenchShape.wm" "polyMoveVertex97.mp";
connectAttr "StockRuledDaybookLeafSection.ocr" "StockRuledDaybookLeafReading.i1x"
		;
connectAttr "StockRuledDaybookLeafScatter.ocr" "StockRuledDaybookLeafReading.i1y"
		;
connectAttr "StockScallopedValentineLacePaperFormationChart.o" "StockScallopedValentineLacePaperFormation.uv"
		;
connectAttr "StockScallopedValentineLacePaperFormationChart.ofs" "StockScallopedValentineLacePaperFormation.fs"
		;
connectAttr "StockScallopedValentineLacePaperStriationChart.o" "StockScallopedValentineLacePaperStriation.uv"
		;
connectAttr "StockScallopedValentineLacePaperStriationChart.ofs" "StockScallopedValentineLacePaperStriation.fs"
		;
connectAttr "StockScallopedValentineLacePaperFibreTipsChart.o" "StockScallopedValentineLacePaperFibreTips.uv"
		;
connectAttr "StockScallopedValentineLacePaperFibreTipsChart.ofs" "StockScallopedValentineLacePaperFibreTips.fs"
		;
connectAttr "StockScallopedValentineLacePaperFeltSideChart.o" "StockScallopedValentineLacePaperFeltSide.uv"
		;
connectAttr "StockScallopedValentineLacePaperFeltSideChart.ofs" "StockScallopedValentineLacePaperFeltSide.fs"
		;
connectAttr "StockScallopedValentineLacePaperFeltSide.ocr" "StockScallopedValentineLacePaperFibreEnds.v"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre0.o" "StockScallopedValentineLacePaperShortFibre.i1[0]"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre1.o" "StockScallopedValentineLacePaperShortFibre.i1[1]"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre2.o" "StockScallopedValentineLacePaperShortFibre.i1[2]"
		;
connectAttr "StockScallopedValentineLacePaperFibreTips.ocr" "StockScallopedValentineLacePaperShortFibre0.i1"
		;
connectAttr "StockScallopedValentineLacePaperFibreEnds.ocr" "StockScallopedValentineLacePaperShortFibre1.i1"
		;
connectAttr "StockScallopedValentineLacePaperStriation.ocr" "StockScallopedValentineLacePaperShortFibre2.i1"
		;
connectAttr "StockScallopedValentineLacePaperPetalsSpacing.o" "StockScallopedValentineLacePaperPetals.uv"
		;
connectAttr "StockScallopedValentineLacePaperPetalsSpacing.ofs" "StockScallopedValentineLacePaperPetals.fs"
		;
connectAttr "StockScallopedValentineLacePaperEngravingSpacing.o" "StockScallopedValentineLacePaperEngraving.uv"
		;
connectAttr "StockScallopedValentineLacePaperEngravingSpacing.ofs" "StockScallopedValentineLacePaperEngraving.fs"
		;
connectAttr "StockScallopedValentineLacePaperVeinStopSpacing.o" "StockScallopedValentineLacePaperVeinStop.uv"
		;
connectAttr "StockScallopedValentineLacePaperVeinStopSpacing.ofs" "StockScallopedValentineLacePaperVeinStop.fs"
		;
connectAttr "StockScallopedValentineLacePaperEngraving.ocr" "StockScallopedValentineLacePaperVeins.i1x"
		;
connectAttr "StockScallopedValentineLacePaperVeinStop.ocr" "StockScallopedValentineLacePaperVeins.i2x"
		;
connectAttr "StockScallopedValentineLacePaperTapeSpacing.o" "StockScallopedValentineLacePaperTape.uv"
		;
connectAttr "StockScallopedValentineLacePaperTapeSpacing.ofs" "StockScallopedValentineLacePaperTape.fs"
		;
connectAttr "StockScallopedValentineLacePaperBorderSpacing.o" "StockScallopedValentineLacePaperBorder.uv"
		;
connectAttr "StockScallopedValentineLacePaperBorderSpacing.ofs" "StockScallopedValentineLacePaperBorder.fs"
		;
connectAttr "StockScallopedValentineLacePaperTape.ocr" "StockScallopedValentineLacePaperBanding.ft"
		;
connectAttr "StockScallopedValentineLacePaperBorder.ocr" "StockScallopedValentineLacePaperBanding.st"
		;
connectAttr "StockScallopedValentineLacePaperTape.ocr" "StockScallopedValentineLacePaperBanding.ctr"
		;
connectAttr "StockScallopedValentineLacePaperBorder.ocr" "StockScallopedValentineLacePaperBanding.cfr"
		;
connectAttr "StockScallopedValentineLacePaperEyeletsSpacing.o" "StockScallopedValentineLacePaperEyelets.uv"
		;
connectAttr "StockScallopedValentineLacePaperEyeletsSpacing.ofs" "StockScallopedValentineLacePaperEyelets.fs"
		;
connectAttr "StockScallopedValentineLacePaperTieSpacing.o" "StockScallopedValentineLacePaperTie.uv"
		;
connectAttr "StockScallopedValentineLacePaperTieSpacing.ofs" "StockScallopedValentineLacePaperTie.fs"
		;
connectAttr "StockScallopedValentineLacePaperBanding.ocr" "StockScallopedValentineLacePaperLinks.ft"
		;
connectAttr "StockScallopedValentineLacePaperTie.ocr" "StockScallopedValentineLacePaperLinks.st"
		;
connectAttr "StockScallopedValentineLacePaperBanding.ocr" "StockScallopedValentineLacePaperLinks.ctr"
		;
connectAttr "StockScallopedValentineLacePaperTie.ocr" "StockScallopedValentineLacePaperLinks.cfr"
		;
connectAttr "StockScallopedValentineLacePaperVeins.ox" "StockScallopedValentineLacePaperScallops.ft"
		;
connectAttr "StockScallopedValentineLacePaperPetals.ocr" "StockScallopedValentineLacePaperScallops.st"
		;
connectAttr "StockScallopedValentineLacePaperVeins.ox" "StockScallopedValentineLacePaperScallops.ctr"
		;
connectAttr "StockScallopedValentineLacePaperPetals.ocr" "StockScallopedValentineLacePaperScallops.cfr"
		;
connectAttr "StockScallopedValentineLacePaperLinks.ocr" "StockScallopedValentineLacePaperCut.ft"
		;
connectAttr "StockScallopedValentineLacePaperScallops.ocr" "StockScallopedValentineLacePaperCut.st"
		;
connectAttr "StockScallopedValentineLacePaperLinks.ocr" "StockScallopedValentineLacePaperCut.ctr"
		;
connectAttr "StockScallopedValentineLacePaperScallops.ocr" "StockScallopedValentineLacePaperCut.cfr"
		;
connectAttr "StockScallopedValentineLacePaperCut.ocr" "StockScallopedValentineLacePaperPunchOut.v"
		;
connectAttr "StockScallopedValentineLacePaperEyelets.ocr" "StockScallopedValentineLacePaperHole.v"
		;
connectAttr "StockScallopedValentineLacePaperPunchOut.ocr" "StockScallopedValentineLacePaperCutOut.i1x"
		;
connectAttr "StockScallopedValentineLacePaperHole.ocr" "StockScallopedValentineLacePaperCutOut.i2x"
		;
connectAttr "StockScallopedValentineLacePaperPetalFace0.o" "StockScallopedValentineLacePaperPetalFace.i1[0]"
		;
connectAttr "StockScallopedValentineLacePaperPetalFace1.o" "StockScallopedValentineLacePaperPetalFace.i1[1]"
		;
connectAttr "StockScallopedValentineLacePaperCut.ocr" "StockScallopedValentineLacePaperPetalFace0.i1"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre.o1" "StockScallopedValentineLacePaperPetalFace1.i1"
		;
connectAttr "StockScallopedValentineLacePaperImpression0.o" "StockScallopedValentineLacePaperImpression.i1[0]"
		;
connectAttr "StockScallopedValentineLacePaperImpression1.o" "StockScallopedValentineLacePaperImpression.i1[1]"
		;
connectAttr "StockScallopedValentineLacePaperImpression2.o" "StockScallopedValentineLacePaperImpression.i1[2]"
		;
connectAttr "StockScallopedValentineLacePaperImpression3.o" "StockScallopedValentineLacePaperImpression.i1[3]"
		;
connectAttr "StockScallopedValentineLacePaperPetalFace.o1" "StockScallopedValentineLacePaperImpression0.i1"
		;
connectAttr "StockScallopedValentineLacePaperFormation.ocr" "StockScallopedValentineLacePaperImpression1.i1"
		;
connectAttr "StockScallopedValentineLacePaperStriation.ocr" "StockScallopedValentineLacePaperImpression2.i1"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre.o1" "StockScallopedValentineLacePaperImpression3.i1"
		;
connectAttr "StockScallopedValentineLacePaperContact0.o" "StockScallopedValentineLacePaperContact.i1[0]"
		;
connectAttr "StockScallopedValentineLacePaperContact1.o" "StockScallopedValentineLacePaperContact.i1[1]"
		;
connectAttr "StockScallopedValentineLacePaperContact2.o" "StockScallopedValentineLacePaperContact.i1[2]"
		;
connectAttr "StockScallopedValentineLacePaperContact3.o" "StockScallopedValentineLacePaperContact.i1[3]"
		;
connectAttr "StockScallopedValentineLacePaperCut.ocr" "StockScallopedValentineLacePaperContact0.i1"
		;
connectAttr "StockScallopedValentineLacePaperStriation.ocr" "StockScallopedValentineLacePaperContact1.i1"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre.o1" "StockScallopedValentineLacePaperContact2.i1"
		;
connectAttr "StockScallopedValentineLacePaperFormation.ocr" "StockScallopedValentineLacePaperContact3.i1"
		;
connectAttr "StockScallopedValentineLacePaperSizing0.o" "StockScallopedValentineLacePaperSizing.i1[0]"
		;
connectAttr "StockScallopedValentineLacePaperSizing1.o" "StockScallopedValentineLacePaperSizing.i1[1]"
		;
connectAttr "StockScallopedValentineLacePaperSizing2.o" "StockScallopedValentineLacePaperSizing.i1[2]"
		;
connectAttr "StockScallopedValentineLacePaperSizing3.o" "StockScallopedValentineLacePaperSizing.i1[3]"
		;
connectAttr "StockScallopedValentineLacePaperVeins.ox" "StockScallopedValentineLacePaperSizing0.i1"
		;
connectAttr "StockScallopedValentineLacePaperShortFibre.o1" "StockScallopedValentineLacePaperSizing1.i1"
		;
connectAttr "StockScallopedValentineLacePaperFormation.ocr" "StockScallopedValentineLacePaperSizing2.i1"
		;
connectAttr "StockScallopedValentineLacePaperStriation.ocr" "StockScallopedValentineLacePaperSizing3.i1"
		;
connectAttr "StockScallopedValentineLacePaperImpression.o1" "StockScallopedValentineLacePaperPigment.v"
		;
connectAttr "StockScallopedValentineLacePaperSizing.o1" "StockScallopedValentineLacePaperScatter.v"
		;
connectAttr "StockScallopedValentineLacePaperContact.o1" "StockScallopedValentineLacePaperSection.v"
		;
connectAttr "StockScallopedValentineLacePaperCutOut.ox" "StockScallopedValentineLacePaperOpacity.v"
		;
connectAttr "StockScallopedValentineLacePaperSection.ocr" "StockScallopedValentineLacePaperStrike.bv"
		;
connectAttr "StockScallopedValentineLacePaperPigment.oc" "StockScallopedValentineLacePaper.base_color"
		;
connectAttr "StockScallopedValentineLacePaperScatter.ocr" "StockScallopedValentineLacePaper.specular_roughness"
		;
connectAttr "StockScallopedValentineLacePaperStrike.o" "StockScallopedValentineLacePaper.n"
		;
connectAttr "StockScallopedValentineLacePaperOpacity.oc" "StockScallopedValentineLacePaper.opacity"
		;
connectAttr "StockScallopedValentineLacePaper.out" "StockScallopedValentineLacePaperSG.ss"
		;
connectAttr "StockScallopedValentineLacePaperBenchShape.iog" "StockScallopedValentineLacePaperSG.dsm"
		 -na;
connectAttr "StockScallopedValentineLacePaperSG.msg" "materialInfo19.sg";
connectAttr "StockScallopedValentineLacePaper.widthCm" "polyPlane19.w";
connectAttr "StockScallopedValentineLacePaper.heightCm" "polyPlane19.h";
connectAttr "polyPlane19.out" "polyMoveVertex98.ip";
connectAttr "StockScallopedValentineLacePaperBenchShape.wm" "polyMoveVertex98.mp"
		;
connectAttr "polyMoveVertex98.out" "polyMoveVertex99.ip";
connectAttr "StockScallopedValentineLacePaperBenchShape.wm" "polyMoveVertex99.mp"
		;
connectAttr "polyMoveVertex99.out" "polyMoveVertex100.ip";
connectAttr "StockScallopedValentineLacePaperBenchShape.wm" "polyMoveVertex100.mp"
		;
connectAttr "polyMoveVertex100.out" "polyMoveVertex101.ip";
connectAttr "StockScallopedValentineLacePaperBenchShape.wm" "polyMoveVertex101.mp"
		;
connectAttr "StockScallopedValentineLacePaperSection.ocr" "StockScallopedValentineLacePaperReading.i1x"
		;
connectAttr "StockScallopedValentineLacePaperScatter.ocr" "StockScallopedValentineLacePaperReading.i1y"
		;
connectAttr "StockScallopedValentineLacePaperOpacity.ocr" "StockScallopedValentineLacePaperReading.i1z"
		;
connectAttr "StockDutchGiltBrocadePaperFormationChart.o" "StockDutchGiltBrocadePaperFormation.uv"
		;
connectAttr "StockDutchGiltBrocadePaperFormationChart.ofs" "StockDutchGiltBrocadePaperFormation.fs"
		;
connectAttr "StockDutchGiltBrocadePaperStriationChart.o" "StockDutchGiltBrocadePaperStriation.uv"
		;
connectAttr "StockDutchGiltBrocadePaperStriationChart.ofs" "StockDutchGiltBrocadePaperStriation.fs"
		;
connectAttr "StockDutchGiltBrocadePaperFibreTipsChart.o" "StockDutchGiltBrocadePaperFibreTips.uv"
		;
connectAttr "StockDutchGiltBrocadePaperFibreTipsChart.ofs" "StockDutchGiltBrocadePaperFibreTips.fs"
		;
connectAttr "StockDutchGiltBrocadePaperCrushedDustChart.o" "StockDutchGiltBrocadePaperCrushedDust.uv"
		;
connectAttr "StockDutchGiltBrocadePaperCrushedDustChart.ofs" "StockDutchGiltBrocadePaperCrushedDust.fs"
		;
connectAttr "StockDutchGiltBrocadePaperCrushedDust.ocr" "StockDutchGiltBrocadePaperMineralEdges.v"
		;
connectAttr "StockDutchGiltBrocadePaperMineralEdges.ocr" "StockDutchGiltBrocadePaperFines.c1r"
		;
connectAttr "StockDutchGiltBrocadePaperFibreTips.ocr" "StockDutchGiltBrocadePaperFines.c2r"
		;
connectAttr "StockDutchGiltBrocadePaperStriation.ocr" "StockDutchGiltBrocadePaperFines.b"
		;
connectAttr "StockDutchGiltBrocadePaperMidribSpacing.o" "StockDutchGiltBrocadePaperMidrib.uv"
		;
connectAttr "StockDutchGiltBrocadePaperMidribSpacing.ofs" "StockDutchGiltBrocadePaperMidrib.fs"
		;
connectAttr "StockDutchGiltBrocadePaperLineSpacing.o" "StockDutchGiltBrocadePaperLine.uv"
		;
connectAttr "StockDutchGiltBrocadePaperLineSpacing.ofs" "StockDutchGiltBrocadePaperLine.fs"
		;
connectAttr "StockDutchGiltBrocadePaperRiseSpacing.o" "StockDutchGiltBrocadePaperRise.uv"
		;
connectAttr "StockDutchGiltBrocadePaperRiseSpacing.ofs" "StockDutchGiltBrocadePaperRise.fs"
		;
connectAttr "StockDutchGiltBrocadePaperTaperSpacing.o" "StockDutchGiltBrocadePaperTaper.uv"
		;
connectAttr "StockDutchGiltBrocadePaperTaperSpacing.ofs" "StockDutchGiltBrocadePaperTaper.fs"
		;
connectAttr "StockDutchGiltBrocadePaperDawnArc.o1" "StockDutchGiltBrocadePaperDawnSpacing.ofu"
		;
connectAttr "StockDutchGiltBrocadePaperDawnSpacing.o" "StockDutchGiltBrocadePaperDawn.uv"
		;
connectAttr "StockDutchGiltBrocadePaperDawnSpacing.ofs" "StockDutchGiltBrocadePaperDawn.fs"
		;
connectAttr "StockDutchGiltBrocadePaperDawnArc0.o" "StockDutchGiltBrocadePaperDawnArc.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperRise.ocr" "StockDutchGiltBrocadePaperDawnArc0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperDuskArc.o1" "StockDutchGiltBrocadePaperDuskSpacing.ofu"
		;
connectAttr "StockDutchGiltBrocadePaperDuskSpacing.o" "StockDutchGiltBrocadePaperDusk.uv"
		;
connectAttr "StockDutchGiltBrocadePaperDuskSpacing.ofs" "StockDutchGiltBrocadePaperDusk.fs"
		;
connectAttr "StockDutchGiltBrocadePaperDuskArc0.o" "StockDutchGiltBrocadePaperDuskArc.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperRise.ocr" "StockDutchGiltBrocadePaperDuskArc0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperDawn.ocr" "StockDutchGiltBrocadePaperPlume.ft"
		;
connectAttr "StockDutchGiltBrocadePaperDusk.ocr" "StockDutchGiltBrocadePaperPlume.st"
		;
connectAttr "StockDutchGiltBrocadePaperDawn.ocr" "StockDutchGiltBrocadePaperPlume.ctr"
		;
connectAttr "StockDutchGiltBrocadePaperDusk.ocr" "StockDutchGiltBrocadePaperPlume.cfr"
		;
connectAttr "StockDutchGiltBrocadePaperPlume.ocr" "StockDutchGiltBrocadePaperFork.i1x"
		;
connectAttr "StockDutchGiltBrocadePaperTaper.ocr" "StockDutchGiltBrocadePaperFork.i2x"
		;
connectAttr "StockDutchGiltBrocadePaperMidrib.ocr" "StockDutchGiltBrocadePaperStalk.ft"
		;
connectAttr "StockDutchGiltBrocadePaperLine.ocr" "StockDutchGiltBrocadePaperStalk.st"
		;
connectAttr "StockDutchGiltBrocadePaperMidrib.ocr" "StockDutchGiltBrocadePaperStalk.ctr"
		;
connectAttr "StockDutchGiltBrocadePaperLine.ocr" "StockDutchGiltBrocadePaperStalk.cfr"
		;
connectAttr "StockDutchGiltBrocadePaperFork.ox" "StockDutchGiltBrocadePaperLeaves.ft"
		;
connectAttr "StockDutchGiltBrocadePaperStalk.ocr" "StockDutchGiltBrocadePaperLeaves.st"
		;
connectAttr "StockDutchGiltBrocadePaperFork.ox" "StockDutchGiltBrocadePaperLeaves.ctr"
		;
connectAttr "StockDutchGiltBrocadePaperStalk.ocr" "StockDutchGiltBrocadePaperLeaves.cfr"
		;
connectAttr "StockDutchGiltBrocadePaperDivisionSpacing.o" "StockDutchGiltBrocadePaperDivision.uv"
		;
connectAttr "StockDutchGiltBrocadePaperDivisionSpacing.ofs" "StockDutchGiltBrocadePaperDivision.fs"
		;
connectAttr "StockDutchGiltBrocadePaperClusterSpacing.o" "StockDutchGiltBrocadePaperCluster.uv"
		;
connectAttr "StockDutchGiltBrocadePaperClusterSpacing.ofs" "StockDutchGiltBrocadePaperCluster.fs"
		;
connectAttr "StockDutchGiltBrocadePaperCluster.ocr" "StockDutchGiltBrocadePaperDots.ft"
		;
connectAttr "StockDutchGiltBrocadePaperLeaves.ocr" "StockDutchGiltBrocadePaperDots.st"
		;
connectAttr "StockDutchGiltBrocadePaperCluster.ocr" "StockDutchGiltBrocadePaperDots.ctr"
		;
connectAttr "StockDutchGiltBrocadePaperLeaves.ocr" "StockDutchGiltBrocadePaperDots.cfr"
		;
connectAttr "StockDutchGiltBrocadePaperDots.ocr" "StockDutchGiltBrocadePaperHeel.ft"
		;
connectAttr "StockDutchGiltBrocadePaperDivision.ocr" "StockDutchGiltBrocadePaperHeel.st"
		;
connectAttr "StockDutchGiltBrocadePaperDots.ocr" "StockDutchGiltBrocadePaperHeel.ctr"
		;
connectAttr "StockDutchGiltBrocadePaperDivision.ocr" "StockDutchGiltBrocadePaperHeel.cfr"
		;
connectAttr "StockDutchGiltBrocadePaperHeel.ocr" "StockDutchGiltBrocadePaperGold.v"
		;
connectAttr "StockDutchGiltBrocadePaperHeel.ocr" "StockDutchGiltBrocadePaperDent.v"
		;
connectAttr "StockDutchGiltBrocadePaperLeafPolish0.o" "StockDutchGiltBrocadePaperLeafPolish.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperLeafPolish1.o" "StockDutchGiltBrocadePaperLeafPolish.i1[1]"
		;
connectAttr "StockDutchGiltBrocadePaperHeel.ocr" "StockDutchGiltBrocadePaperLeafPolish0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFines.opr" "StockDutchGiltBrocadePaperLeafPolish1.i1"
		;
connectAttr "StockDutchGiltBrocadePaperImpression0.o" "StockDutchGiltBrocadePaperImpression.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperImpression1.o" "StockDutchGiltBrocadePaperImpression.i1[1]"
		;
connectAttr "StockDutchGiltBrocadePaperImpression2.o" "StockDutchGiltBrocadePaperImpression.i1[2]"
		;
connectAttr "StockDutchGiltBrocadePaperImpression3.o" "StockDutchGiltBrocadePaperImpression.i1[3]"
		;
connectAttr "StockDutchGiltBrocadePaperGold.ocr" "StockDutchGiltBrocadePaperImpression0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFormation.ocr" "StockDutchGiltBrocadePaperImpression1.i1"
		;
connectAttr "StockDutchGiltBrocadePaperStriation.ocr" "StockDutchGiltBrocadePaperImpression2.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFines.opr" "StockDutchGiltBrocadePaperImpression3.i1"
		;
connectAttr "StockDutchGiltBrocadePaperContact0.o" "StockDutchGiltBrocadePaperContact.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperContact1.o" "StockDutchGiltBrocadePaperContact.i1[1]"
		;
connectAttr "StockDutchGiltBrocadePaperContact2.o" "StockDutchGiltBrocadePaperContact.i1[2]"
		;
connectAttr "StockDutchGiltBrocadePaperContact3.o" "StockDutchGiltBrocadePaperContact.i1[3]"
		;
connectAttr "StockDutchGiltBrocadePaperDent.ocr" "StockDutchGiltBrocadePaperContact0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperStriation.ocr" "StockDutchGiltBrocadePaperContact1.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFines.opr" "StockDutchGiltBrocadePaperContact2.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFormation.ocr" "StockDutchGiltBrocadePaperContact3.i1"
		;
connectAttr "StockDutchGiltBrocadePaperSizing0.o" "StockDutchGiltBrocadePaperSizing.i1[0]"
		;
connectAttr "StockDutchGiltBrocadePaperSizing1.o" "StockDutchGiltBrocadePaperSizing.i1[1]"
		;
connectAttr "StockDutchGiltBrocadePaperSizing2.o" "StockDutchGiltBrocadePaperSizing.i1[2]"
		;
connectAttr "StockDutchGiltBrocadePaperSizing3.o" "StockDutchGiltBrocadePaperSizing.i1[3]"
		;
connectAttr "StockDutchGiltBrocadePaperLeafPolish.o1" "StockDutchGiltBrocadePaperSizing0.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFines.opr" "StockDutchGiltBrocadePaperSizing1.i1"
		;
connectAttr "StockDutchGiltBrocadePaperFormation.ocr" "StockDutchGiltBrocadePaperSizing2.i1"
		;
connectAttr "StockDutchGiltBrocadePaperStriation.ocr" "StockDutchGiltBrocadePaperSizing3.i1"
		;
connectAttr "StockDutchGiltBrocadePaperImpression.o1" "StockDutchGiltBrocadePaperPigment.v"
		;
connectAttr "StockDutchGiltBrocadePaperSizing.o1" "StockDutchGiltBrocadePaperScatter.v"
		;
connectAttr "StockDutchGiltBrocadePaperContact.o1" "StockDutchGiltBrocadePaperSection.v"
		;
connectAttr "StockDutchGiltBrocadePaperSection.ocr" "StockDutchGiltBrocadePaperStrike.bv"
		;
connectAttr "StockDutchGiltBrocadePaperPigment.oc" "StockDutchGiltBrocadePaper.base_color"
		;
connectAttr "StockDutchGiltBrocadePaperScatter.ocr" "StockDutchGiltBrocadePaper.specular_roughness"
		;
connectAttr "StockDutchGiltBrocadePaperStrike.o" "StockDutchGiltBrocadePaper.n";
connectAttr "StockDutchGiltBrocadePaper.out" "StockDutchGiltBrocadePaperSG.ss";
connectAttr "StockDutchGiltBrocadePaperBenchShape.iog" "StockDutchGiltBrocadePaperSG.dsm"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSG.msg" "materialInfo20.sg";
connectAttr "StockDutchGiltBrocadePaper.widthCm" "polyPlane20.w";
connectAttr "StockDutchGiltBrocadePaper.heightCm" "polyPlane20.h";
connectAttr "polyPlane20.out" "polyMoveVertex102.ip";
connectAttr "StockDutchGiltBrocadePaperBenchShape.wm" "polyMoveVertex102.mp";
connectAttr "polyMoveVertex102.out" "polyMoveVertex103.ip";
connectAttr "StockDutchGiltBrocadePaperBenchShape.wm" "polyMoveVertex103.mp";
connectAttr "polyMoveVertex103.out" "polyMoveVertex104.ip";
connectAttr "StockDutchGiltBrocadePaperBenchShape.wm" "polyMoveVertex104.mp";
connectAttr "polyMoveVertex104.out" "polyMoveVertex105.ip";
connectAttr "StockDutchGiltBrocadePaperBenchShape.wm" "polyMoveVertex105.mp";
connectAttr "StockDutchGiltBrocadePaperSection.ocr" "StockDutchGiltBrocadePaperReading.i1x"
		;
connectAttr "StockDutchGiltBrocadePaperScatter.ocr" "StockDutchGiltBrocadePaperReading.i1y"
		;
connectAttr "StockGildedReliefCanvasHangingFormationChart.o" "StockGildedReliefCanvasHangingFormation.uv"
		;
connectAttr "StockGildedReliefCanvasHangingFormationChart.ofs" "StockGildedReliefCanvasHangingFormation.fs"
		;
connectAttr "StockGildedReliefCanvasHangingStriationChart.o" "StockGildedReliefCanvasHangingStriation.uv"
		;
connectAttr "StockGildedReliefCanvasHangingStriationChart.ofs" "StockGildedReliefCanvasHangingStriation.fs"
		;
connectAttr "StockGildedReliefCanvasHangingFibreTipsChart.o" "StockGildedReliefCanvasHangingFibreTips.uv"
		;
connectAttr "StockGildedReliefCanvasHangingFibreTipsChart.ofs" "StockGildedReliefCanvasHangingFibreTips.fs"
		;
connectAttr "StockGildedReliefCanvasHangingLoomEndSpacing.o" "StockGildedReliefCanvasHangingLoomEnd.uv"
		;
connectAttr "StockGildedReliefCanvasHangingLoomEndSpacing.ofs" "StockGildedReliefCanvasHangingLoomEnd.fs"
		;
connectAttr "StockGildedReliefCanvasHangingLoomPickSpacing.o" "StockGildedReliefCanvasHangingLoomPick.uv"
		;
connectAttr "StockGildedReliefCanvasHangingLoomPickSpacing.ofs" "StockGildedReliefCanvasHangingLoomPick.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift0Spacing.o" "StockGildedReliefCanvasHangingTwillLift0.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift0Spacing.ofs" "StockGildedReliefCanvasHangingTwillLift0.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift1Spacing.o" "StockGildedReliefCanvasHangingTwillLift1.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift1Spacing.ofs" "StockGildedReliefCanvasHangingTwillLift1.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift2Spacing.o" "StockGildedReliefCanvasHangingTwillLift2.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift2Spacing.ofs" "StockGildedReliefCanvasHangingTwillLift2.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift3Spacing.o" "StockGildedReliefCanvasHangingTwillLift3.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift3Spacing.ofs" "StockGildedReliefCanvasHangingTwillLift3.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillShuttleSpacing.o" "StockGildedReliefCanvasHangingTwillShuttle.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTwillShuttleSpacing.ofs" "StockGildedReliefCanvasHangingTwillShuttle.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift0.oc" "StockGildedReliefCanvasHangingTwillShuttle.cel[0].ec"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift1.oc" "StockGildedReliefCanvasHangingTwillShuttle.cel[1].ec"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift2.oc" "StockGildedReliefCanvasHangingTwillShuttle.cel[2].ec"
		;
connectAttr "StockGildedReliefCanvasHangingTwillLift3.oc" "StockGildedReliefCanvasHangingTwillShuttle.cel[3].ec"
		;
connectAttr "StockGildedReliefCanvasHangingLoomEnd.ocr" "StockGildedReliefCanvasHangingFloat.c1r"
		;
connectAttr "StockGildedReliefCanvasHangingLoomPick.ocr" "StockGildedReliefCanvasHangingFloat.c2r"
		;
connectAttr "StockGildedReliefCanvasHangingTwillShuttle.ocr" "StockGildedReliefCanvasHangingFloat.b"
		;
connectAttr "StockGildedReliefCanvasHangingThread0.o" "StockGildedReliefCanvasHangingThread.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingThread1.o" "StockGildedReliefCanvasHangingThread.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingFloat.opr" "StockGildedReliefCanvasHangingThread0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingFibreTips.ocr" "StockGildedReliefCanvasHangingThread1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingMidribSpacing.o" "StockGildedReliefCanvasHangingMidrib.uv"
		;
connectAttr "StockGildedReliefCanvasHangingMidribSpacing.ofs" "StockGildedReliefCanvasHangingMidrib.fs"
		;
connectAttr "StockGildedReliefCanvasHangingLineSpacing.o" "StockGildedReliefCanvasHangingLine.uv"
		;
connectAttr "StockGildedReliefCanvasHangingLineSpacing.ofs" "StockGildedReliefCanvasHangingLine.fs"
		;
connectAttr "StockGildedReliefCanvasHangingRiseSpacing.o" "StockGildedReliefCanvasHangingRise.uv"
		;
connectAttr "StockGildedReliefCanvasHangingRiseSpacing.ofs" "StockGildedReliefCanvasHangingRise.fs"
		;
connectAttr "StockGildedReliefCanvasHangingTaperSpacing.o" "StockGildedReliefCanvasHangingTaper.uv"
		;
connectAttr "StockGildedReliefCanvasHangingTaperSpacing.ofs" "StockGildedReliefCanvasHangingTaper.fs"
		;
connectAttr "StockGildedReliefCanvasHangingDawnArc.o1" "StockGildedReliefCanvasHangingDawnSpacing.ofu"
		;
connectAttr "StockGildedReliefCanvasHangingDawnSpacing.o" "StockGildedReliefCanvasHangingDawn.uv"
		;
connectAttr "StockGildedReliefCanvasHangingDawnSpacing.ofs" "StockGildedReliefCanvasHangingDawn.fs"
		;
connectAttr "StockGildedReliefCanvasHangingDawnArc0.o" "StockGildedReliefCanvasHangingDawnArc.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingRise.ocr" "StockGildedReliefCanvasHangingDawnArc0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingDuskArc.o1" "StockGildedReliefCanvasHangingDuskSpacing.ofu"
		;
connectAttr "StockGildedReliefCanvasHangingDuskSpacing.o" "StockGildedReliefCanvasHangingDusk.uv"
		;
connectAttr "StockGildedReliefCanvasHangingDuskSpacing.ofs" "StockGildedReliefCanvasHangingDusk.fs"
		;
connectAttr "StockGildedReliefCanvasHangingDuskArc0.o" "StockGildedReliefCanvasHangingDuskArc.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingRise.ocr" "StockGildedReliefCanvasHangingDuskArc0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingDawn.ocr" "StockGildedReliefCanvasHangingPlume.ft"
		;
connectAttr "StockGildedReliefCanvasHangingDusk.ocr" "StockGildedReliefCanvasHangingPlume.st"
		;
connectAttr "StockGildedReliefCanvasHangingDawn.ocr" "StockGildedReliefCanvasHangingPlume.ctr"
		;
connectAttr "StockGildedReliefCanvasHangingDusk.ocr" "StockGildedReliefCanvasHangingPlume.cfr"
		;
connectAttr "StockGildedReliefCanvasHangingPlume.ocr" "StockGildedReliefCanvasHangingFork.i1x"
		;
connectAttr "StockGildedReliefCanvasHangingTaper.ocr" "StockGildedReliefCanvasHangingFork.i2x"
		;
connectAttr "StockGildedReliefCanvasHangingMidrib.ocr" "StockGildedReliefCanvasHangingStalk.ft"
		;
connectAttr "StockGildedReliefCanvasHangingLine.ocr" "StockGildedReliefCanvasHangingStalk.st"
		;
connectAttr "StockGildedReliefCanvasHangingMidrib.ocr" "StockGildedReliefCanvasHangingStalk.ctr"
		;
connectAttr "StockGildedReliefCanvasHangingLine.ocr" "StockGildedReliefCanvasHangingStalk.cfr"
		;
connectAttr "StockGildedReliefCanvasHangingFork.ox" "StockGildedReliefCanvasHangingLeaves.ft"
		;
connectAttr "StockGildedReliefCanvasHangingStalk.ocr" "StockGildedReliefCanvasHangingLeaves.st"
		;
connectAttr "StockGildedReliefCanvasHangingFork.ox" "StockGildedReliefCanvasHangingLeaves.ctr"
		;
connectAttr "StockGildedReliefCanvasHangingStalk.ocr" "StockGildedReliefCanvasHangingLeaves.cfr"
		;
connectAttr "StockGildedReliefCanvasHangingDivisionSpacing.o" "StockGildedReliefCanvasHangingDivision.uv"
		;
connectAttr "StockGildedReliefCanvasHangingDivisionSpacing.ofs" "StockGildedReliefCanvasHangingDivision.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift0Spacing.o" "StockGildedReliefCanvasHangingSailClothLiftLift0.uv"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift0Spacing.ofs" "StockGildedReliefCanvasHangingSailClothLiftLift0.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift1Spacing.o" "StockGildedReliefCanvasHangingSailClothLiftLift1.uv"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift1Spacing.ofs" "StockGildedReliefCanvasHangingSailClothLiftLift1.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftShuttleSpacing.o" "StockGildedReliefCanvasHangingSailClothLiftShuttle.uv"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftShuttleSpacing.ofs" "StockGildedReliefCanvasHangingSailClothLiftShuttle.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift0.oc" "StockGildedReliefCanvasHangingSailClothLiftShuttle.cel[0].ec"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift1.oc" "StockGildedReliefCanvasHangingSailClothLiftShuttle.cel[1].ec"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothEndSpacing.o" "StockGildedReliefCanvasHangingSailClothEnd.uv"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothEndSpacing.ofs" "StockGildedReliefCanvasHangingSailClothEnd.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothPickSpacing.o" "StockGildedReliefCanvasHangingSailClothPick.uv"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothPickSpacing.ofs" "StockGildedReliefCanvasHangingSailClothPick.fs"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothEnd.ocr" "StockGildedReliefCanvasHangingSailClothInterlace.c1r"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothPick.ocr" "StockGildedReliefCanvasHangingSailClothInterlace.c2r"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftShuttle.ocr" "StockGildedReliefCanvasHangingSailClothInterlace.b"
		;
connectAttr "StockGildedReliefCanvasHangingPearlingSpacing.o" "StockGildedReliefCanvasHangingPearling.uv"
		;
connectAttr "StockGildedReliefCanvasHangingPearlingSpacing.ofs" "StockGildedReliefCanvasHangingPearling.fs"
		;
connectAttr "StockGildedReliefCanvasHangingChased0.o" "StockGildedReliefCanvasHangingChased.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingChased1.o" "StockGildedReliefCanvasHangingChased.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingSailClothInterlace.opr" "StockGildedReliefCanvasHangingChased0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingPearling.ocr" "StockGildedReliefCanvasHangingChased1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingLeaves.ocr" "StockGildedReliefCanvasHangingMoulding.ft"
		;
connectAttr "StockGildedReliefCanvasHangingDivision.ocr" "StockGildedReliefCanvasHangingMoulding.st"
		;
connectAttr "StockGildedReliefCanvasHangingLeaves.ocr" "StockGildedReliefCanvasHangingMoulding.ctr"
		;
connectAttr "StockGildedReliefCanvasHangingDivision.ocr" "StockGildedReliefCanvasHangingMoulding.cfr"
		;
connectAttr "StockGildedReliefCanvasHangingPressedFace0.o" "StockGildedReliefCanvasHangingPressedFace.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingPressedFace1.o" "StockGildedReliefCanvasHangingPressedFace.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingMoulding.ocr" "StockGildedReliefCanvasHangingPressedFace0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingChased.o1" "StockGildedReliefCanvasHangingPressedFace1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingMoulding.ocr" "StockGildedReliefCanvasHangingGild.v"
		;
connectAttr "StockGildedReliefCanvasHangingGilt0.o" "StockGildedReliefCanvasHangingGilt.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingGilt1.o" "StockGildedReliefCanvasHangingGilt.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingGild.ocr" "StockGildedReliefCanvasHangingGilt0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingPressedFace.o1" "StockGildedReliefCanvasHangingGilt1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingGild.ocr" "StockGildedReliefCanvasHangingVarnish.c1r"
		;
connectAttr "StockGildedReliefCanvasHangingChased.o1" "StockGildedReliefCanvasHangingVarnish.c2r"
		;
connectAttr "StockGildedReliefCanvasHangingLeaves.ocr" "StockGildedReliefCanvasHangingVarnish.b"
		;
connectAttr "StockGildedReliefCanvasHangingImpression0.o" "StockGildedReliefCanvasHangingImpression.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingImpression1.o" "StockGildedReliefCanvasHangingImpression.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingImpression2.o" "StockGildedReliefCanvasHangingImpression.i1[2]"
		;
connectAttr "StockGildedReliefCanvasHangingImpression3.o" "StockGildedReliefCanvasHangingImpression.i1[3]"
		;
connectAttr "StockGildedReliefCanvasHangingGilt.o1" "StockGildedReliefCanvasHangingImpression0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingFormation.ocr" "StockGildedReliefCanvasHangingImpression1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingStriation.ocr" "StockGildedReliefCanvasHangingImpression2.i1"
		;
connectAttr "StockGildedReliefCanvasHangingThread.o1" "StockGildedReliefCanvasHangingImpression3.i1"
		;
connectAttr "StockGildedReliefCanvasHangingContact0.o" "StockGildedReliefCanvasHangingContact.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingContact1.o" "StockGildedReliefCanvasHangingContact.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingContact2.o" "StockGildedReliefCanvasHangingContact.i1[2]"
		;
connectAttr "StockGildedReliefCanvasHangingContact3.o" "StockGildedReliefCanvasHangingContact.i1[3]"
		;
connectAttr "StockGildedReliefCanvasHangingPressedFace.o1" "StockGildedReliefCanvasHangingContact0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingStriation.ocr" "StockGildedReliefCanvasHangingContact1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingThread.o1" "StockGildedReliefCanvasHangingContact2.i1"
		;
connectAttr "StockGildedReliefCanvasHangingFormation.ocr" "StockGildedReliefCanvasHangingContact3.i1"
		;
connectAttr "StockGildedReliefCanvasHangingSizing0.o" "StockGildedReliefCanvasHangingSizing.i1[0]"
		;
connectAttr "StockGildedReliefCanvasHangingSizing1.o" "StockGildedReliefCanvasHangingSizing.i1[1]"
		;
connectAttr "StockGildedReliefCanvasHangingSizing2.o" "StockGildedReliefCanvasHangingSizing.i1[2]"
		;
connectAttr "StockGildedReliefCanvasHangingSizing3.o" "StockGildedReliefCanvasHangingSizing.i1[3]"
		;
connectAttr "StockGildedReliefCanvasHangingVarnish.opr" "StockGildedReliefCanvasHangingSizing0.i1"
		;
connectAttr "StockGildedReliefCanvasHangingThread.o1" "StockGildedReliefCanvasHangingSizing1.i1"
		;
connectAttr "StockGildedReliefCanvasHangingFormation.ocr" "StockGildedReliefCanvasHangingSizing2.i1"
		;
connectAttr "StockGildedReliefCanvasHangingStriation.ocr" "StockGildedReliefCanvasHangingSizing3.i1"
		;
connectAttr "StockGildedReliefCanvasHangingImpression.o1" "StockGildedReliefCanvasHangingPigment.v"
		;
connectAttr "StockGildedReliefCanvasHangingSizing.o1" "StockGildedReliefCanvasHangingScatter.v"
		;
connectAttr "StockGildedReliefCanvasHangingContact.o1" "StockGildedReliefCanvasHangingSection.v"
		;
connectAttr "StockGildedReliefCanvasHangingSection.ocr" "StockGildedReliefCanvasHangingStrike.bv"
		;
connectAttr "StockGildedReliefCanvasHangingPigment.oc" "StockGildedReliefCanvasHanging.base_color"
		;
connectAttr "StockGildedReliefCanvasHangingScatter.ocr" "StockGildedReliefCanvasHanging.specular_roughness"
		;
connectAttr "StockGildedReliefCanvasHangingStrike.o" "StockGildedReliefCanvasHanging.n"
		;
connectAttr "StockGildedReliefCanvasHanging.out" "StockGildedReliefCanvasHangingSG.ss"
		;
connectAttr "StockGildedReliefCanvasHangingBenchShape.iog" "StockGildedReliefCanvasHangingSG.dsm"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSG.msg" "materialInfo21.sg";
connectAttr "StockGildedReliefCanvasHanging.widthCm" "polyPlane21.w";
connectAttr "StockGildedReliefCanvasHanging.heightCm" "polyPlane21.h";
connectAttr "polyPlane21.out" "polyMoveVertex106.ip";
connectAttr "StockGildedReliefCanvasHangingBenchShape.wm" "polyMoveVertex106.mp"
		;
connectAttr "polyMoveVertex106.out" "polyMoveVertex107.ip";
connectAttr "StockGildedReliefCanvasHangingBenchShape.wm" "polyMoveVertex107.mp"
		;
connectAttr "polyMoveVertex107.out" "polyMoveVertex108.ip";
connectAttr "StockGildedReliefCanvasHangingBenchShape.wm" "polyMoveVertex108.mp"
		;
connectAttr "polyMoveVertex108.out" "polyMoveVertex109.ip";
connectAttr "StockGildedReliefCanvasHangingBenchShape.wm" "polyMoveVertex109.mp"
		;
connectAttr "StockGildedReliefCanvasHangingSection.ocr" "StockGildedReliefCanvasHangingReading.i1x"
		;
connectAttr "StockGildedReliefCanvasHangingScatter.ocr" "StockGildedReliefCanvasHangingReading.i1y"
		;
connectAttr "StockFeatherCombedPasteboardFormationChart.o" "StockFeatherCombedPasteboardFormation.uv"
		;
connectAttr "StockFeatherCombedPasteboardFormationChart.ofs" "StockFeatherCombedPasteboardFormation.fs"
		;
connectAttr "StockFeatherCombedPasteboardStriationChart.o" "StockFeatherCombedPasteboardStriation.uv"
		;
connectAttr "StockFeatherCombedPasteboardStriationChart.ofs" "StockFeatherCombedPasteboardStriation.fs"
		;
connectAttr "StockFeatherCombedPasteboardFibreTipsChart.o" "StockFeatherCombedPasteboardFibreTips.uv"
		;
connectAttr "StockFeatherCombedPasteboardFibreTipsChart.ofs" "StockFeatherCombedPasteboardFibreTips.fs"
		;
connectAttr "StockFeatherCombedPasteboardFeltSideChart.o" "StockFeatherCombedPasteboardFeltSide.uv"
		;
connectAttr "StockFeatherCombedPasteboardFeltSideChart.ofs" "StockFeatherCombedPasteboardFeltSide.fs"
		;
connectAttr "StockFeatherCombedPasteboardFeltSide.ocr" "StockFeatherCombedPasteboardFibreEnds.v"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre0.o" "StockFeatherCombedPasteboardShortFibre.i1[0]"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre1.o" "StockFeatherCombedPasteboardShortFibre.i1[1]"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre2.o" "StockFeatherCombedPasteboardShortFibre.i1[2]"
		;
connectAttr "StockFeatherCombedPasteboardFibreTips.ocr" "StockFeatherCombedPasteboardShortFibre0.i1"
		;
connectAttr "StockFeatherCombedPasteboardFibreEnds.ocr" "StockFeatherCombedPasteboardShortFibre1.i1"
		;
connectAttr "StockFeatherCombedPasteboardStriation.ocr" "StockFeatherCombedPasteboardShortFibre2.i1"
		;
connectAttr "StockFeatherCombedPasteboardToothOutSpacing.o" "StockFeatherCombedPasteboardToothOut.uv"
		;
connectAttr "StockFeatherCombedPasteboardToothOutSpacing.ofs" "StockFeatherCombedPasteboardToothOut.fs"
		;
connectAttr "StockFeatherCombedPasteboardToothBackSpacing.o" "StockFeatherCombedPasteboardToothBack.uv"
		;
connectAttr "StockFeatherCombedPasteboardToothBackSpacing.ofs" "StockFeatherCombedPasteboardToothBack.fs"
		;
connectAttr "StockFeatherCombedPasteboardReturnSpacing.o" "StockFeatherCombedPasteboardReturn.uv"
		;
connectAttr "StockFeatherCombedPasteboardReturnSpacing.ofs" "StockFeatherCombedPasteboardReturn.fs"
		;
connectAttr "StockFeatherCombedPasteboardToothOut.ocr" "StockFeatherCombedPasteboardTrail.c1r"
		;
connectAttr "StockFeatherCombedPasteboardToothBack.ocr" "StockFeatherCombedPasteboardTrail.c2r"
		;
connectAttr "StockFeatherCombedPasteboardReturn.ocr" "StockFeatherCombedPasteboardTrail.b"
		;
connectAttr "StockFeatherCombedPasteboardSizeChart.o" "StockFeatherCombedPasteboardSize.uv"
		;
connectAttr "StockFeatherCombedPasteboardSizeChart.ofs" "StockFeatherCombedPasteboardSize.fs"
		;
connectAttr "StockFeatherCombedPasteboardTrail.opr" "StockFeatherCombedPasteboardCarriedPaste.v"
		;
connectAttr "StockFeatherCombedPasteboardCharge0.o" "StockFeatherCombedPasteboardCharge.i1[0]"
		;
connectAttr "StockFeatherCombedPasteboardCharge1.o" "StockFeatherCombedPasteboardCharge.i1[1]"
		;
connectAttr "StockFeatherCombedPasteboardTrail.opr" "StockFeatherCombedPasteboardCharge0.i1"
		;
connectAttr "StockFeatherCombedPasteboardSize.ocr" "StockFeatherCombedPasteboardCharge1.i1"
		;
connectAttr "StockFeatherCombedPasteboardSize.ocr" "StockFeatherCombedPasteboardDrying.c1r"
		;
connectAttr "StockFeatherCombedPasteboardCarriedPaste.ocr" "StockFeatherCombedPasteboardDrying.c2r"
		;
connectAttr "StockFeatherCombedPasteboardReturn.ocr" "StockFeatherCombedPasteboardDrying.b"
		;
connectAttr "StockFeatherCombedPasteboardImpression0.o" "StockFeatherCombedPasteboardImpression.i1[0]"
		;
connectAttr "StockFeatherCombedPasteboardImpression1.o" "StockFeatherCombedPasteboardImpression.i1[1]"
		;
connectAttr "StockFeatherCombedPasteboardImpression2.o" "StockFeatherCombedPasteboardImpression.i1[2]"
		;
connectAttr "StockFeatherCombedPasteboardImpression3.o" "StockFeatherCombedPasteboardImpression.i1[3]"
		;
connectAttr "StockFeatherCombedPasteboardCharge.o1" "StockFeatherCombedPasteboardImpression0.i1"
		;
connectAttr "StockFeatherCombedPasteboardFormation.ocr" "StockFeatherCombedPasteboardImpression1.i1"
		;
connectAttr "StockFeatherCombedPasteboardStriation.ocr" "StockFeatherCombedPasteboardImpression2.i1"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre.o1" "StockFeatherCombedPasteboardImpression3.i1"
		;
connectAttr "StockFeatherCombedPasteboardContact0.o" "StockFeatherCombedPasteboardContact.i1[0]"
		;
connectAttr "StockFeatherCombedPasteboardContact1.o" "StockFeatherCombedPasteboardContact.i1[1]"
		;
connectAttr "StockFeatherCombedPasteboardContact2.o" "StockFeatherCombedPasteboardContact.i1[2]"
		;
connectAttr "StockFeatherCombedPasteboardContact3.o" "StockFeatherCombedPasteboardContact.i1[3]"
		;
connectAttr "StockFeatherCombedPasteboardCarriedPaste.ocr" "StockFeatherCombedPasteboardContact0.i1"
		;
connectAttr "StockFeatherCombedPasteboardStriation.ocr" "StockFeatherCombedPasteboardContact1.i1"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre.o1" "StockFeatherCombedPasteboardContact2.i1"
		;
connectAttr "StockFeatherCombedPasteboardFormation.ocr" "StockFeatherCombedPasteboardContact3.i1"
		;
connectAttr "StockFeatherCombedPasteboardSizing0.o" "StockFeatherCombedPasteboardSizing.i1[0]"
		;
connectAttr "StockFeatherCombedPasteboardSizing1.o" "StockFeatherCombedPasteboardSizing.i1[1]"
		;
connectAttr "StockFeatherCombedPasteboardSizing2.o" "StockFeatherCombedPasteboardSizing.i1[2]"
		;
connectAttr "StockFeatherCombedPasteboardSizing3.o" "StockFeatherCombedPasteboardSizing.i1[3]"
		;
connectAttr "StockFeatherCombedPasteboardDrying.opr" "StockFeatherCombedPasteboardSizing0.i1"
		;
connectAttr "StockFeatherCombedPasteboardShortFibre.o1" "StockFeatherCombedPasteboardSizing1.i1"
		;
connectAttr "StockFeatherCombedPasteboardFormation.ocr" "StockFeatherCombedPasteboardSizing2.i1"
		;
connectAttr "StockFeatherCombedPasteboardStriation.ocr" "StockFeatherCombedPasteboardSizing3.i1"
		;
connectAttr "StockFeatherCombedPasteboardImpression.o1" "StockFeatherCombedPasteboardPigment.v"
		;
connectAttr "StockFeatherCombedPasteboardSizing.o1" "StockFeatherCombedPasteboardScatter.v"
		;
connectAttr "StockFeatherCombedPasteboardContact.o1" "StockFeatherCombedPasteboardSection.v"
		;
connectAttr "StockFeatherCombedPasteboardSection.ocr" "StockFeatherCombedPasteboardStrike.bv"
		;
connectAttr "StockFeatherCombedPasteboardPigment.oc" "StockFeatherCombedPasteboard.base_color"
		;
connectAttr "StockFeatherCombedPasteboardScatter.ocr" "StockFeatherCombedPasteboard.specular_roughness"
		;
connectAttr "StockFeatherCombedPasteboardStrike.o" "StockFeatherCombedPasteboard.n"
		;
connectAttr "StockFeatherCombedPasteboard.out" "StockFeatherCombedPasteboardSG.ss"
		;
connectAttr "StockFeatherCombedPasteboardBenchShape.iog" "StockFeatherCombedPasteboardSG.dsm"
		 -na;
connectAttr "StockFeatherCombedPasteboardSG.msg" "materialInfo22.sg";
connectAttr "StockFeatherCombedPasteboard.widthCm" "polyPlane22.w";
connectAttr "StockFeatherCombedPasteboard.heightCm" "polyPlane22.h";
connectAttr "polyPlane22.out" "polyMoveVertex110.ip";
connectAttr "StockFeatherCombedPasteboardBenchShape.wm" "polyMoveVertex110.mp";
connectAttr "polyMoveVertex110.out" "polyMoveVertex111.ip";
connectAttr "StockFeatherCombedPasteboardBenchShape.wm" "polyMoveVertex111.mp";
connectAttr "polyMoveVertex111.out" "polyMoveVertex112.ip";
connectAttr "StockFeatherCombedPasteboardBenchShape.wm" "polyMoveVertex112.mp";
connectAttr "StockFeatherCombedPasteboardSection.ocr" "StockFeatherCombedPasteboardReading.i1x"
		;
connectAttr "StockFeatherCombedPasteboardScatter.ocr" "StockFeatherCombedPasteboardReading.i1y"
		;
connectAttr "StockBlindRuledPhotographMountFormationChart.o" "StockBlindRuledPhotographMountFormation.uv"
		;
connectAttr "StockBlindRuledPhotographMountFormationChart.ofs" "StockBlindRuledPhotographMountFormation.fs"
		;
connectAttr "StockBlindRuledPhotographMountStriationChart.o" "StockBlindRuledPhotographMountStriation.uv"
		;
connectAttr "StockBlindRuledPhotographMountStriationChart.ofs" "StockBlindRuledPhotographMountStriation.fs"
		;
connectAttr "StockBlindRuledPhotographMountFibreTipsChart.o" "StockBlindRuledPhotographMountFibreTips.uv"
		;
connectAttr "StockBlindRuledPhotographMountFibreTipsChart.ofs" "StockBlindRuledPhotographMountFibreTips.fs"
		;
connectAttr "StockBlindRuledPhotographMountFeltSideChart.o" "StockBlindRuledPhotographMountFeltSide.uv"
		;
connectAttr "StockBlindRuledPhotographMountFeltSideChart.ofs" "StockBlindRuledPhotographMountFeltSide.fs"
		;
connectAttr "StockBlindRuledPhotographMountFeltSide.ocr" "StockBlindRuledPhotographMountFibreEnds.v"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre0.o" "StockBlindRuledPhotographMountShortFibre.i1[0]"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre1.o" "StockBlindRuledPhotographMountShortFibre.i1[1]"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre2.o" "StockBlindRuledPhotographMountShortFibre.i1[2]"
		;
connectAttr "StockBlindRuledPhotographMountFibreTips.ocr" "StockBlindRuledPhotographMountShortFibre0.i1"
		;
connectAttr "StockBlindRuledPhotographMountFibreEnds.ocr" "StockBlindRuledPhotographMountShortFibre1.i1"
		;
connectAttr "StockBlindRuledPhotographMountStriation.ocr" "StockBlindRuledPhotographMountShortFibre2.i1"
		;
connectAttr "StockBlindRuledPhotographMountBlindRulesSpacing.o" "StockBlindRuledPhotographMountBlindRules.uv"
		;
connectAttr "StockBlindRuledPhotographMountBlindRulesSpacing.ofs" "StockBlindRuledPhotographMountBlindRules.fs"
		;
connectAttr "StockBlindRuledPhotographMountBlindRules.ocr" "StockBlindRuledPhotographMountBevel.v"
		;
connectAttr "StockBlindRuledPhotographMountCutEdgeSpacing.o" "StockBlindRuledPhotographMountCutEdge.uv"
		;
connectAttr "StockBlindRuledPhotographMountCutEdgeSpacing.ofs" "StockBlindRuledPhotographMountCutEdge.fs"
		;
connectAttr "StockBlindRuledPhotographMountBevel.ocr" "StockBlindRuledPhotographMountLaminate.ft"
		;
connectAttr "StockBlindRuledPhotographMountCutEdge.ocr" "StockBlindRuledPhotographMountLaminate.st"
		;
connectAttr "StockBlindRuledPhotographMountBevel.ocr" "StockBlindRuledPhotographMountLaminate.ctr"
		;
connectAttr "StockBlindRuledPhotographMountCutEdge.ocr" "StockBlindRuledPhotographMountLaminate.cfr"
		;
connectAttr "StockBlindRuledPhotographMountPressure0.o" "StockBlindRuledPhotographMountPressure.i1[0]"
		;
connectAttr "StockBlindRuledPhotographMountPressure1.o" "StockBlindRuledPhotographMountPressure.i1[1]"
		;
connectAttr "StockBlindRuledPhotographMountBevel.ocr" "StockBlindRuledPhotographMountPressure0.i1"
		;
connectAttr "StockBlindRuledPhotographMountFormation.ocr" "StockBlindRuledPhotographMountPressure1.i1"
		;
connectAttr "StockBlindRuledPhotographMountImpression0.o" "StockBlindRuledPhotographMountImpression.i1[0]"
		;
connectAttr "StockBlindRuledPhotographMountImpression1.o" "StockBlindRuledPhotographMountImpression.i1[1]"
		;
connectAttr "StockBlindRuledPhotographMountImpression2.o" "StockBlindRuledPhotographMountImpression.i1[2]"
		;
connectAttr "StockBlindRuledPhotographMountImpression3.o" "StockBlindRuledPhotographMountImpression.i1[3]"
		;
connectAttr "StockBlindRuledPhotographMountLaminate.ocr" "StockBlindRuledPhotographMountImpression0.i1"
		;
connectAttr "StockBlindRuledPhotographMountFormation.ocr" "StockBlindRuledPhotographMountImpression1.i1"
		;
connectAttr "StockBlindRuledPhotographMountStriation.ocr" "StockBlindRuledPhotographMountImpression2.i1"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre.o1" "StockBlindRuledPhotographMountImpression3.i1"
		;
connectAttr "StockBlindRuledPhotographMountContact0.o" "StockBlindRuledPhotographMountContact.i1[0]"
		;
connectAttr "StockBlindRuledPhotographMountContact1.o" "StockBlindRuledPhotographMountContact.i1[1]"
		;
connectAttr "StockBlindRuledPhotographMountContact2.o" "StockBlindRuledPhotographMountContact.i1[2]"
		;
connectAttr "StockBlindRuledPhotographMountContact3.o" "StockBlindRuledPhotographMountContact.i1[3]"
		;
connectAttr "StockBlindRuledPhotographMountBlindRules.ocr" "StockBlindRuledPhotographMountContact0.i1"
		;
connectAttr "StockBlindRuledPhotographMountStriation.ocr" "StockBlindRuledPhotographMountContact1.i1"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre.o1" "StockBlindRuledPhotographMountContact2.i1"
		;
connectAttr "StockBlindRuledPhotographMountFormation.ocr" "StockBlindRuledPhotographMountContact3.i1"
		;
connectAttr "StockBlindRuledPhotographMountSizing0.o" "StockBlindRuledPhotographMountSizing.i1[0]"
		;
connectAttr "StockBlindRuledPhotographMountSizing1.o" "StockBlindRuledPhotographMountSizing.i1[1]"
		;
connectAttr "StockBlindRuledPhotographMountSizing2.o" "StockBlindRuledPhotographMountSizing.i1[2]"
		;
connectAttr "StockBlindRuledPhotographMountSizing3.o" "StockBlindRuledPhotographMountSizing.i1[3]"
		;
connectAttr "StockBlindRuledPhotographMountPressure.o1" "StockBlindRuledPhotographMountSizing0.i1"
		;
connectAttr "StockBlindRuledPhotographMountShortFibre.o1" "StockBlindRuledPhotographMountSizing1.i1"
		;
connectAttr "StockBlindRuledPhotographMountFormation.ocr" "StockBlindRuledPhotographMountSizing2.i1"
		;
connectAttr "StockBlindRuledPhotographMountStriation.ocr" "StockBlindRuledPhotographMountSizing3.i1"
		;
connectAttr "StockBlindRuledPhotographMountImpression.o1" "StockBlindRuledPhotographMountPigment.v"
		;
connectAttr "StockBlindRuledPhotographMountSizing.o1" "StockBlindRuledPhotographMountScatter.v"
		;
connectAttr "StockBlindRuledPhotographMountContact.o1" "StockBlindRuledPhotographMountSection.v"
		;
connectAttr "StockBlindRuledPhotographMountSection.ocr" "StockBlindRuledPhotographMountStrike.bv"
		;
connectAttr "StockBlindRuledPhotographMountPigment.oc" "StockBlindRuledPhotographMount.base_color"
		;
connectAttr "StockBlindRuledPhotographMountScatter.ocr" "StockBlindRuledPhotographMount.specular_roughness"
		;
connectAttr "StockBlindRuledPhotographMountStrike.o" "StockBlindRuledPhotographMount.n"
		;
connectAttr "StockBlindRuledPhotographMount.out" "StockBlindRuledPhotographMountSG.ss"
		;
connectAttr "StockBlindRuledPhotographMountBenchShape.iog" "StockBlindRuledPhotographMountSG.dsm"
		 -na;
connectAttr "StockBlindRuledPhotographMountSG.msg" "materialInfo23.sg";
connectAttr "StockBlindRuledPhotographMount.widthCm" "polyPlane23.w";
connectAttr "StockBlindRuledPhotographMount.heightCm" "polyPlane23.h";
connectAttr "polyPlane23.out" "polyMoveVertex113.ip";
connectAttr "StockBlindRuledPhotographMountBenchShape.wm" "polyMoveVertex113.mp"
		;
connectAttr "polyMoveVertex113.out" "polyMoveVertex114.ip";
connectAttr "StockBlindRuledPhotographMountBenchShape.wm" "polyMoveVertex114.mp"
		;
connectAttr "polyMoveVertex114.out" "polyMoveVertex115.ip";
connectAttr "StockBlindRuledPhotographMountBenchShape.wm" "polyMoveVertex115.mp"
		;
connectAttr "StockBlindRuledPhotographMountSection.ocr" "StockBlindRuledPhotographMountReading.i1x"
		;
connectAttr "StockBlindRuledPhotographMountScatter.ocr" "StockBlindRuledPhotographMountReading.i1y"
		;
connectAttr "StockPleatedFanLeafFormationChart.o" "StockPleatedFanLeafFormation.uv"
		;
connectAttr "StockPleatedFanLeafFormationChart.ofs" "StockPleatedFanLeafFormation.fs"
		;
connectAttr "StockPleatedFanLeafStriationChart.o" "StockPleatedFanLeafStriation.uv"
		;
connectAttr "StockPleatedFanLeafStriationChart.ofs" "StockPleatedFanLeafStriation.fs"
		;
connectAttr "StockPleatedFanLeafFibreTipsChart.o" "StockPleatedFanLeafFibreTips.uv"
		;
connectAttr "StockPleatedFanLeafFibreTipsChart.ofs" "StockPleatedFanLeafFibreTips.fs"
		;
connectAttr "StockPleatedFanLeafFeltSideChart.o" "StockPleatedFanLeafFeltSide.uv"
		;
connectAttr "StockPleatedFanLeafFeltSideChart.ofs" "StockPleatedFanLeafFeltSide.fs"
		;
connectAttr "StockPleatedFanLeafFeltSide.ocr" "StockPleatedFanLeafFibreEnds.v";
connectAttr "StockPleatedFanLeafShortFibre0.o" "StockPleatedFanLeafShortFibre.i1[0]"
		;
connectAttr "StockPleatedFanLeafShortFibre1.o" "StockPleatedFanLeafShortFibre.i1[1]"
		;
connectAttr "StockPleatedFanLeafShortFibre2.o" "StockPleatedFanLeafShortFibre.i1[2]"
		;
connectAttr "StockPleatedFanLeafFibreTips.ocr" "StockPleatedFanLeafShortFibre0.i1"
		;
connectAttr "StockPleatedFanLeafFibreEnds.ocr" "StockPleatedFanLeafShortFibre1.i1"
		;
connectAttr "StockPleatedFanLeafStriation.ocr" "StockPleatedFanLeafShortFibre2.i1"
		;
connectAttr "StockPleatedFanLeafPleatsSpacing.o" "StockPleatedFanLeafPleats.uv";
connectAttr "StockPleatedFanLeafPleatsSpacing.ofs" "StockPleatedFanLeafPleats.fs"
		;
connectAttr "StockPleatedFanLeafGuardsSpacing.o" "StockPleatedFanLeafGuards.uv";
connectAttr "StockPleatedFanLeafGuardsSpacing.ofs" "StockPleatedFanLeafGuards.fs"
		;
connectAttr "StockPleatedFanLeafRoundelsSpacing.o" "StockPleatedFanLeafRoundels.uv"
		;
connectAttr "StockPleatedFanLeafRoundelsSpacing.ofs" "StockPleatedFanLeafRoundels.fs"
		;
connectAttr "StockPleatedFanLeafCutBackSpacing.o" "StockPleatedFanLeafCutBack.uv"
		;
connectAttr "StockPleatedFanLeafCutBackSpacing.ofs" "StockPleatedFanLeafCutBack.fs"
		;
connectAttr "StockPleatedFanLeafCutBack.ocr" "StockPleatedFanLeafSpare.v";
connectAttr "StockPleatedFanLeafRoundels.ocr" "StockPleatedFanLeafMoons.i1x";
connectAttr "StockPleatedFanLeafSpare.ocr" "StockPleatedFanLeafMoons.i2x";
connectAttr "StockPleatedFanLeafMoons.ox" "StockPleatedFanLeafHand.ft";
connectAttr "StockPleatedFanLeafGuards.ocr" "StockPleatedFanLeafHand.st";
connectAttr "StockPleatedFanLeafMoons.ox" "StockPleatedFanLeafHand.ctr";
connectAttr "StockPleatedFanLeafGuards.ocr" "StockPleatedFanLeafHand.cfr";
connectAttr "StockPleatedFanLeafRubbed0.o" "StockPleatedFanLeafRubbed.i1[0]";
connectAttr "StockPleatedFanLeafRubbed1.o" "StockPleatedFanLeafRubbed.i1[1]";
connectAttr "StockPleatedFanLeafPleats.ocr" "StockPleatedFanLeafRubbed0.i1";
connectAttr "StockPleatedFanLeafHand.ocr" "StockPleatedFanLeafRubbed1.i1";
connectAttr "StockPleatedFanLeafImpression0.o" "StockPleatedFanLeafImpression.i1[0]"
		;
connectAttr "StockPleatedFanLeafImpression1.o" "StockPleatedFanLeafImpression.i1[1]"
		;
connectAttr "StockPleatedFanLeafImpression2.o" "StockPleatedFanLeafImpression.i1[2]"
		;
connectAttr "StockPleatedFanLeafImpression3.o" "StockPleatedFanLeafImpression.i1[3]"
		;
connectAttr "StockPleatedFanLeafHand.ocr" "StockPleatedFanLeafImpression0.i1";
connectAttr "StockPleatedFanLeafFormation.ocr" "StockPleatedFanLeafImpression1.i1"
		;
connectAttr "StockPleatedFanLeafStriation.ocr" "StockPleatedFanLeafImpression2.i1"
		;
connectAttr "StockPleatedFanLeafShortFibre.o1" "StockPleatedFanLeafImpression3.i1"
		;
connectAttr "StockPleatedFanLeafContact0.o" "StockPleatedFanLeafContact.i1[0]";
connectAttr "StockPleatedFanLeafContact1.o" "StockPleatedFanLeafContact.i1[1]";
connectAttr "StockPleatedFanLeafContact2.o" "StockPleatedFanLeafContact.i1[2]";
connectAttr "StockPleatedFanLeafContact3.o" "StockPleatedFanLeafContact.i1[3]";
connectAttr "StockPleatedFanLeafPleats.ocr" "StockPleatedFanLeafContact0.i1";
connectAttr "StockPleatedFanLeafStriation.ocr" "StockPleatedFanLeafContact1.i1";
connectAttr "StockPleatedFanLeafShortFibre.o1" "StockPleatedFanLeafContact2.i1";
connectAttr "StockPleatedFanLeafFormation.ocr" "StockPleatedFanLeafContact3.i1";
connectAttr "StockPleatedFanLeafSizing0.o" "StockPleatedFanLeafSizing.i1[0]";
connectAttr "StockPleatedFanLeafSizing1.o" "StockPleatedFanLeafSizing.i1[1]";
connectAttr "StockPleatedFanLeafSizing2.o" "StockPleatedFanLeafSizing.i1[2]";
connectAttr "StockPleatedFanLeafSizing3.o" "StockPleatedFanLeafSizing.i1[3]";
connectAttr "StockPleatedFanLeafRubbed.o1" "StockPleatedFanLeafSizing0.i1";
connectAttr "StockPleatedFanLeafShortFibre.o1" "StockPleatedFanLeafSizing1.i1";
connectAttr "StockPleatedFanLeafFormation.ocr" "StockPleatedFanLeafSizing2.i1";
connectAttr "StockPleatedFanLeafStriation.ocr" "StockPleatedFanLeafSizing3.i1";
connectAttr "StockPleatedFanLeafImpression.o1" "StockPleatedFanLeafPigment.v";
connectAttr "StockPleatedFanLeafSizing.o1" "StockPleatedFanLeafScatter.v";
connectAttr "StockPleatedFanLeafContact.o1" "StockPleatedFanLeafSection.v";
connectAttr "StockPleatedFanLeafSection.ocr" "StockPleatedFanLeafStrike.bv";
connectAttr "StockPleatedFanLeafPigment.oc" "StockPleatedFanLeaf.base_color";
connectAttr "StockPleatedFanLeafScatter.ocr" "StockPleatedFanLeaf.specular_roughness"
		;
connectAttr "StockPleatedFanLeafStrike.o" "StockPleatedFanLeaf.n";
connectAttr "StockPleatedFanLeaf.out" "StockPleatedFanLeafSG.ss";
connectAttr "StockPleatedFanLeafBenchShape.iog" "StockPleatedFanLeafSG.dsm" -na;
connectAttr "StockPleatedFanLeafSG.msg" "materialInfo24.sg";
connectAttr "StockPleatedFanLeaf.widthCm" "polyPlane24.w";
connectAttr "StockPleatedFanLeaf.heightCm" "polyPlane24.h";
connectAttr "polyPlane24.out" "polyMoveVertex116.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex116.mp";
connectAttr "polyMoveVertex116.out" "polyMoveVertex117.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex117.mp";
connectAttr "polyMoveVertex117.out" "polyMoveVertex118.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex118.mp";
connectAttr "polyMoveVertex118.out" "polyMoveVertex119.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex119.mp";
connectAttr "polyMoveVertex119.out" "polyMoveVertex120.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex120.mp";
connectAttr "polyMoveVertex120.out" "polyMoveVertex121.ip";
connectAttr "StockPleatedFanLeafBenchShape.wm" "polyMoveVertex121.mp";
connectAttr "StockPleatedFanLeafSection.ocr" "StockPleatedFanLeafReading.i1x";
connectAttr "StockPleatedFanLeafScatter.ocr" "StockPleatedFanLeafReading.i1y";
connectAttr "StockJacquardLiftCardSG.pa" ":renderPartition.st" -na;
connectAttr "StockWheatstoneTelegraphSlipSG.pa" ":renderPartition.st" -na;
connectAttr "StockPerforatedSewingCardSG.pa" ":renderPartition.st" -na;
connectAttr "StockElectricPenDuplicatingStencilSG.pa" ":renderPartition.st" -na;
connectAttr "StockEnamelFacedCallingCardSG.pa" ":renderPartition.st" -na;
connectAttr "StockBarytaPhotographicBaseSG.pa" ":renderPartition.st" -na;
connectAttr "StockBrushCoatedArtPaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockPreparedTracingLinenSG.pa" ":renderPartition.st" -na;
connectAttr "StockGlasspaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockEmeryClothSG.pa" ":renderPartition.st" -na;
connectAttr "StockRougeChargedLeatherBuffSG.pa" ":renderPartition.st" -na;
connectAttr "StockBonnetStrawPlaitSG.pa" ":renderPartition.st" -na;
connectAttr "StockStrawMarquetrySunburstSG.pa" ":renderPartition.st" -na;
connectAttr "StockBrambleBoundSkepWallSG.pa" ":renderPartition.st" -na;
connectAttr "StockStrawBottleEnvelopeSG.pa" ":renderPartition.st" -na;
connectAttr "StockOpenCaneSeatSG.pa" ":renderPartition.st" -na;
connectAttr "StockCrimpedBottleWrapperSG.pa" ":renderPartition.st" -na;
connectAttr "StockRuledDaybookLeafSG.pa" ":renderPartition.st" -na;
connectAttr "StockScallopedValentineLacePaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockDutchGiltBrocadePaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockGildedReliefCanvasHangingSG.pa" ":renderPartition.st" -na;
connectAttr "StockFeatherCombedPasteboardSG.pa" ":renderPartition.st" -na;
connectAttr "StockBlindRuledPhotographMountSG.pa" ":renderPartition.st" -na;
connectAttr "StockPleatedFanLeafSG.pa" ":renderPartition.st" -na;
connectAttr "StockJacquardLiftCard.msg" ":defaultShaderList1.s" -na;
connectAttr "StockWheatstoneTelegraphSlip.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPerforatedSewingCard.msg" ":defaultShaderList1.s" -na;
connectAttr "StockElectricPenDuplicatingStencil.msg" ":defaultShaderList1.s" -na
		;
connectAttr "StockEnamelFacedCallingCard.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBarytaPhotographicBase.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBrushCoatedArtPaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPreparedTracingLinen.msg" ":defaultShaderList1.s" -na;
connectAttr "StockGlasspaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockEmeryCloth.msg" ":defaultShaderList1.s" -na;
connectAttr "StockRougeChargedLeatherBuff.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBonnetStrawPlait.msg" ":defaultShaderList1.s" -na;
connectAttr "StockStrawMarquetrySunburst.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBrambleBoundSkepWall.msg" ":defaultShaderList1.s" -na;
connectAttr "StockStrawBottleEnvelope.msg" ":defaultShaderList1.s" -na;
connectAttr "StockOpenCaneSeat.msg" ":defaultShaderList1.s" -na;
connectAttr "StockCrimpedBottleWrapper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockRuledDaybookLeaf.msg" ":defaultShaderList1.s" -na;
connectAttr "StockScallopedValentineLacePaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockDutchGiltBrocadePaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockGildedReliefCanvasHanging.msg" ":defaultShaderList1.s" -na;
connectAttr "StockFeatherCombedPasteboard.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBlindRuledPhotographMount.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPleatedFanLeaf.msg" ":defaultShaderList1.s" -na;
connectAttr "StockJacquardLiftCardFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand4Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand5Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand6Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripBand7Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftStripSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardPunchSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardLiftPattern.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardPress.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockJacquardLiftCardPress0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardPress1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockJacquardLiftCardContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockJacquardLiftCardReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockWheatstoneTelegraphSlipFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipCodeSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDataHoles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFeedSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDriveBand1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDriveSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFeedHoles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSlip.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipPress.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipPress0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipPress1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardPiercingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardPress.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPerforatedSewingCardPress0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardPress1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPerforatedSewingCardReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPenStrokeSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPinSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilTransfer.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPress.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPress0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPress1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardPlatenSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardPigmentCloudChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardIvory.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardIvory0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardIvory1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardGlaze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardGlaze0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardGlaze1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEnamelFacedCallingCardReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseWhitingChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseCoatingBathChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseDeposit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseDeposit0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseDeposit1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSurface.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSurface0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSurface1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBarytaPhotographicBaseReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperOverlapSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperDressingChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperClay.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrushCoatedArtPaperBrushDraw.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperBrushDraw0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperBrushDraw1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperSizing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBrushCoatedArtPaperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrushCoatedArtPaperStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBrushCoatedArtPaperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenFloat.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPreparedTracingLinenThread.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenThread0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenThread1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenLinenInterlace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenStarchChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenCalender.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenCalender0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenCalender1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenDressed.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenClarity.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenClarity0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenClarity1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenClarity2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPreparedTracingLinenReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGlasspaperFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGlasspaperStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGlasspaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGlasspaperFeltSideChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGlasspaperShortFibre.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperShortFibre0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperShortFibre1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperShortFibre2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperFacetSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGlasspaperCleavageSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockGlasspaperFracture.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperGrit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizeChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperEmbedded.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperGlass.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperGlass0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperGlass1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGlasspaperReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmeryClothStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmeryClothFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmeryClothLoomEndSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmeryClothLoomPickSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockEmeryClothTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothFloat.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothThread.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothThread0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothThread1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothFacetSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmeryClothCleavageSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockEmeryClothFracture.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothGrit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothBackingLiftLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothBackingLiftLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothBackingLiftShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothBackingEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothBackingPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothBackingInterlace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmeryClothAdhesive.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothAdhesive0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothAdhesive1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothAbrasive.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothTooth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothTooth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothTooth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothEmery.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmeryClothReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockRougeChargedLeatherBuffFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffPoints.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffPoints0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffPoints1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffRougeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSkinNapChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffAgainstNap.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffAgainstNap0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffAgainstNap1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffPassSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffLaidPile.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSwept.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSwept0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSwept1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRougeChargedLeatherBuffReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitPoints.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitPoints0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitPoints1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitRightRibbonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitLeftRibbonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitJoinSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitStraw.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitLockSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitJoinThreadSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitSeam.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitSeam0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitSeam1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitFace.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitSilicaRibsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitSplit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBonnetStrawPlaitRolled.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitRolled0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitRolled1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBonnetStrawPlaitContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBonnetStrawPlaitReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawMarquetrySunburstFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPoints.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPoints0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPoints1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstVeneerSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstHubSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSpokesSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstRadialSplitSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstBandSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstFigures.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstFigures0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstFigures1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstInlaid.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstBorder.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPressed.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPressed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPressed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstPressed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawMarquetrySunburstReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallPoints.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallPoints0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallPoints1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallCoilSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSplitsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBentEndsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBrambleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBarkSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallTie.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrambleBoundSkepWallTie0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrambleBoundSkepWallTie1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrambleBoundSkepWallBundle.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBundle0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBundle1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallBundle2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallWrap.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrambleBoundSkepWallWrap0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBrambleBoundSkepWallWrap1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBrambleBoundSkepWallBinding.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallHold.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBrambleBoundSkepWallImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBrambleBoundSkepWallReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopePoints.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopePoints0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopePoints1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeRushSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeNodesSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeStems.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawBottleEnvelopeStems0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopeStems1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopeLashingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeTurnSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeBind.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawBottleEnvelopeTwistSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeTwine.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawBottleEnvelopeTwine0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopeTwine1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopePinchSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeCompression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeKnot.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawBottleEnvelopeRope.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockStrawBottleEnvelopeImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeSizing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopeSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockStrawBottleEnvelopeStrike.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockStrawBottleEnvelopeReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatPoints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatPoints0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatPoints1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatCombDirection.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockOpenCaneSeatLeadSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatTrailSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatPairVertical.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatTopSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatBottomSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockOpenCaneSeatPairLateral.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatCourseSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockOpenCaneSeatRiserSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatFallerSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockOpenCaneSeatAdvance.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatAdvance0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatRetreat.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatRetreat0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatDiamond.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSplints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSixWays.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatStaggerLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatStaggerLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatStaggerShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockOpenCaneSeatHigh.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatOver.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatOver0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatOver1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatLevel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatLevel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatLevel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatRind.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatRises.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatShine.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatShine0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatShine1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatImpression0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatImpression1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatImpression2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatImpression3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockOpenCaneSeatContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockOpenCaneSeatReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockCrimpedBottleWrapperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperRollersSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperCrest.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockCrimpedBottleWrapperCrest0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperCrest1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperCrest2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockCrimpedBottleWrapperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafBaselinesSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafRulingPensSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafChaseSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafDoubleEntry.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafRuling.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafNib.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockRuledDaybookLeafWritingTable.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafFilm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockRuledDaybookLeafFilm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockRuledDaybookLeafFilm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockRuledDaybookLeafImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockRuledDaybookLeafContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockRuledDaybookLeafReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockScallopedValentineLacePaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperPetalsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperEngravingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperVeinStopSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperVeins.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperTapeSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperBorderSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperBanding.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperEyeletsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperTieSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperLinks.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperScallops.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperCut.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperCutOut.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperPetalFace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperPetalFace0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperPetalFace1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockScallopedValentineLacePaperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperMidribSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperLineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperRiseSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperTaperSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDawnSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDawnArc.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDawnArc0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDuskSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDuskArc.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDuskArc0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperPlume.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperFork.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockDutchGiltBrocadePaperStalk.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperLeaves.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDivisionSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperClusterSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperDots.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockDutchGiltBrocadePaperHeel.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockDutchGiltBrocadePaperLeafPolish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperLeafPolish0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperLeafPolish1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockDutchGiltBrocadePaperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingFloat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingThread.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingThread0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingThread1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingMidribSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingRiseSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTaperSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDawnSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDawnArc.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDawnArc0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDuskSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDuskArc.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDuskArc0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPlume.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingFork.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingStalk.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLeaves.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingDivisionSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothInterlace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPearlingSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingChased.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingChased0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingChased1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingMoulding.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPressedFace.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPressedFace0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPressedFace1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingGilt.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingGilt0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingGilt1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingVarnish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGildedReliefCanvasHangingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardToothOutSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardToothBackSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardReturnSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardTrail.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizeChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardCharge.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardCharge0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardCharge1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardDrying.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFeatherCombedPasteboardReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountBlindRulesSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountCutEdgeSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountLaminate.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountPressure.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountPressure0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountPressure1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBlindRuledPhotographMountReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafShortFibre.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafShortFibre0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafShortFibre1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafShortFibre2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafPleatsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafGuardsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafRoundelsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafCutBackSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPleatedFanLeafMoons.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafHand.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafRubbed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafRubbed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafRubbed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafImpression3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPleatedFanLeafContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPleatedFanLeafSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPleatedFanLeafReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "StockJacquardLiftCardFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardLiftStripBand0.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand1.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand2.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand3.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand4.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand5.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand6.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStripBand7.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockJacquardLiftCardLiftStrip.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardPunch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardThrough.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardDrawnRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardCompress.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardCutPulp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockJacquardLiftCardOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockWheatstoneTelegraphSlipFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFeltSide.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforatorBand2.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipHandPerforator.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipCode.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWheatstoneTelegraphSlipFeed.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWheatstoneTelegraphSlipDriveBand0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDriveBand1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipDrive.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWheatstoneTelegraphSlipThrough.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWheatstoneTelegraphSlipDrawnRim.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipCompress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWheatstoneTelegraphSlipCutPulp.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWheatstoneTelegraphSlipPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWheatstoneTelegraphSlipScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWheatstoneTelegraphSlipSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWheatstoneTelegraphSlipOpacity.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPerforatedSewingCardFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardFeltSide.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardFibreEnds.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardPiercing.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardThrough.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardDrawnRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardCompress.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardCutPulp.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPerforatedSewingCardOpacity.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElectricPenDuplicatingStencilFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFeltSide.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPenStroke.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPin.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPath.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilThrough.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilDrawnRim.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilCompress.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilCutPulp.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElectricPenDuplicatingStencilOpacity.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardFeltSide.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockEnamelFacedCallingCardFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardPlaten.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEnamelFacedCallingCardPigmentCloud.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEnamelFacedCallingCardVoids.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEnamelFacedCallingCardPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEnamelFacedCallingCardScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEnamelFacedCallingCardSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBarytaPhotographicBaseFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseWhiting.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBarytaPhotographicBaseCoatingBath.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseSuspension.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBarytaPhotographicBaseGelatin.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBarytaPhotographicBasePigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBarytaPhotographicBaseScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBarytaPhotographicBaseSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperFeltSide.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperFibreEnds.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperOverlap.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrushCoatedArtPaperDressing.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrushCoatedArtPaperCrests.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrushCoatedArtPaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrushCoatedArtPaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrushCoatedArtPaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPreparedTracingLinenFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenLoomEnd.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenLoomPick.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenTwillLift0.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPreparedTracingLinenTwillLift1.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPreparedTracingLinenTwillLift2.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPreparedTracingLinenTwillLift3.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPreparedTracingLinenTwillShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPreparedTracingLinenLinenLiftShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPreparedTracingLinenLinenEnd.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenLinenPick.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenFilling.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenStarch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPreparedTracingLinenPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPreparedTracingLinenOpacity.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGlasspaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperFacet.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperCleavage.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperSplinters.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperSize.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGlasspaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothTwillLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothTwillLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothTwillLift2.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothTwillLift3.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothTwillShuttle.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothFacet.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothCleavage.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothBackingLiftLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothBackingLiftLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothBackingLiftShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEmeryClothBackingEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothBackingPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothSplits.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmeryClothSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRougeChargedLeatherBuffFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockRougeChargedLeatherBuffStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockRougeChargedLeatherBuffFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockRougeChargedLeatherBuffGuardHair.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockRougeChargedLeatherBuffUndercoat.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockRougeChargedLeatherBuffRouge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockRougeChargedLeatherBuffSkinNap.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockRougeChargedLeatherBuffCharge.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockRougeChargedLeatherBuffPass.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockRougeChargedLeatherBuffPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockRougeChargedLeatherBuffScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockRougeChargedLeatherBuffSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockBonnetStrawPlaitFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitRightRibbon.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBonnetStrawPlaitLeftRibbon.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitLock.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitJoinThread.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitSilicaRibs.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBonnetStrawPlaitSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawMarquetrySunburstFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstGuardHair.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstUndercoat.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstVeneer.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawMarquetrySunburstHub.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawMarquetrySunburstSpokes.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawMarquetrySunburstRadialSplit.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockStrawMarquetrySunburstBand.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawMarquetrySunburstPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawMarquetrySunburstScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawMarquetrySunburstSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallGuardHair.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallUndercoat.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallCoil.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrambleBoundSkepWallSplits.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrambleBoundSkepWallBentEnds.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallBramble.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallBark.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBrambleBoundSkepWallPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBrambleBoundSkepWallSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeGuardHair.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeUndercoat.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockStrawBottleEnvelopeRush.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeNodes.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeLashing.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeTurn.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeTwist.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopePinch.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeNip.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopePigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockStrawBottleEnvelopeSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatLead.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatTrail.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatTop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatBottom.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatCourse.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatRiser.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatFaller.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatStaggerLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatStaggerLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatStaggerShuttle.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockOpenCaneSeatOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockCrimpedBottleWrapperFormation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperStriation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperFibreTips.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperFeltSide.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperFibreEnds.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperRollers.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperPressure.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockCrimpedBottleWrapperSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockRuledDaybookLeafFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafBaselines.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafRulingPens.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafChase.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafIvory.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafBlue.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafRed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockRuledDaybookLeafSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockScallopedValentineLacePaperFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperFeltSide.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperPetals.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperEngraving.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperVeinStop.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperTape.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperBorder.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperEyelets.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperTie.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockScallopedValentineLacePaperPunchOut.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperHole.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockScallopedValentineLacePaperOpacity.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockDutchGiltBrocadePaperFormation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockDutchGiltBrocadePaperStriation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockDutchGiltBrocadePaperFibreTips.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockDutchGiltBrocadePaperCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockDutchGiltBrocadePaperMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockDutchGiltBrocadePaperMidrib.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockDutchGiltBrocadePaperLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperRise.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperTaper.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperDawn.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperDusk.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperDivision.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockDutchGiltBrocadePaperCluster.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockDutchGiltBrocadePaperGold.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperDent.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockDutchGiltBrocadePaperPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockDutchGiltBrocadePaperScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockDutchGiltBrocadePaperSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLoomEnd.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLoomPick.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift2.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillLift3.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingTwillShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingMidrib.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingLine.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingRise.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingTaper.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockGildedReliefCanvasHangingDawn.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingDusk.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingDivision.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothLiftShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothEnd.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSailClothPick.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingPearling.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingGild.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGildedReliefCanvasHangingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockGildedReliefCanvasHangingSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardFeltSide.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardToothOut.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardToothBack.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardReturn.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockFeatherCombedPasteboardSize.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockFeatherCombedPasteboardCarriedPaste.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockFeatherCombedPasteboardPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockFeatherCombedPasteboardScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockFeatherCombedPasteboardSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockBlindRuledPhotographMountFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountFeltSide.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountBlindRules.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountBevel.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockBlindRuledPhotographMountCutEdge.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockBlindRuledPhotographMountSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPleatedFanLeafFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafPleats.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafGuards.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafRoundels.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafCutBack.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafSpare.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPleatedFanLeafSection.msg" ":defaultTextureList1.tx" -na;
// End of Workshop.ma
