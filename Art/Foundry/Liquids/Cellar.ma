//Maya ASCII 2027ff03 scene
//Name: Cellar.ma
//Last modified: Wed, Dec 16, 2026 01:24:28 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "25D05020-2C4B-4E0A-2421-99A49EB4A3E9";
createNode transform -s -n "persp";
	rename -uid "DD953461-7246-D0F6-E423-AEA8CDE4F7E4";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "F537E43E-004F-A59F-A97C-12B5A0C11D25";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "A1B8CBFC-EB4A-4DC0-1E27-5D83730FD3E4";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "D04C2436-8847-C55D-2F92-8FA5701FC2DD";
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
	rename -uid "1B2C90E3-B245-75D1-B03A-E6BCB6FE4D96";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "B148785C-A241-F999-4D9F-D88391799FFA";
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
	rename -uid "113C56B0-1141-469B-CEF4-68851F7236C2";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "E723F63B-D444-3BF7-39A9-848A825C149D";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "MaterialGingerFrothCoupon";
	rename -uid "F5CD9277-4945-2D13-4ADA-578DBB2E2AA7";
	setAttr ".t" -type "double3" 0 -2.05 0 ;
createNode mesh -n "MaterialGingerFrothCouponShape" -p "MaterialGingerFrothCoupon";
	rename -uid "5DC1989C-E84F-ACC8-FFF2-51AD2BAD9E71";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialGingerLeesCoupon";
	rename -uid "838B198B-EE40-A6DE-5319-1B8702B1E96D";
	setAttr ".t" -type "double3" 95 -1.95 0 ;
createNode mesh -n "MaterialGingerLeesCouponShape" -p "MaterialGingerLeesCoupon";
	rename -uid "8A1DAE5A-B24F-A97D-C81F-E49E2C862325";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialBarrelLemonadeCoupon";
	rename -uid "97BE6E6D-DA4F-98F3-1EC6-329F06B59529";
	setAttr ".t" -type "double3" 190 -3 0 ;
createNode mesh -n "MaterialBarrelLemonadeCouponShape" -p "MaterialBarrelLemonadeCoupon";
	rename -uid "95816A35-B54B-611F-8C59-4196255B8927";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialLemonSherbetCoupon";
	rename -uid "3B098325-DE4E-16E2-6706-DF84F6BDD3D7";
	setAttr ".t" -type "double3" 285 -1.6 0 ;
createNode mesh -n "MaterialLemonSherbetCouponShape" -p "MaterialLemonSherbetCoupon";
	rename -uid "06A426EA-6045-96F3-E54A-329D5F54C1FE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialElderCupCoupon";
	rename -uid "36BC76A1-BD47-D4A2-24F8-28B8B19F3C26";
	setAttr ".t" -type "double3" 380 -1.775 0 ;
createNode mesh -n "MaterialElderCupCouponShape" -p "MaterialElderCupCoupon";
	rename -uid "B47286CD-E548-2F17-06F4-1B83E4808DC8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSaloopCupCoupon";
	rename -uid "4E666FA7-1C43-4794-0D75-AAAB59697B15";
	setAttr ".t" -type "double3" 475 -2 0 ;
createNode mesh -n "MaterialSaloopCupCouponShape" -p "MaterialSaloopCupCoupon";
	rename -uid "D6860F28-2844-75BB-D8BD-FF93A88186B2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSodaBottleCoupon";
	rename -uid "CB9DBAD3-7A40-CC99-CB78-A8834172C68D";
	setAttr ".t" -type "double3" 0 -1.4 58 ;
createNode mesh -n "MaterialSodaBottleCouponShape" -p "MaterialSodaBottleCoupon";
	rename -uid "78C48F3E-7C48-62E1-FF43-149933CFF9CE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialOrgeatCoupon";
	rename -uid "32B099AD-684C-41F4-CACA-FBAB8F6495DE";
	setAttr ".t" -type "double3" 95 -2.5 58 ;
createNode mesh -n "MaterialOrgeatCouponShape" -p "MaterialOrgeatCoupon";
	rename -uid "30F9AE85-994B-5DC7-EC50-F18709A60315";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialDarkPorterCoupon";
	rename -uid "44C15720-D142-2EAA-1C60-FDA524F59D7F";
	setAttr ".t" -type "double3" 190 -3.05 58 ;
createNode mesh -n "MaterialDarkPorterCouponShape" -p "MaterialDarkPorterCoupon";
	rename -uid "DCBFC721-8C47-9E04-4D62-37B56B1A6BD5";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialPaleAleBodyCoupon";
	rename -uid "2F66D542-EF4D-1B8E-1ACD-B49760AEB5DC";
	setAttr ".t" -type "double3" 285 -2.7 58 ;
createNode mesh -n "MaterialPaleAleBodyCouponShape" -p "MaterialPaleAleBodyCoupon";
	rename -uid "6CA8DFF1-E842-C378-2D34-F182BAA50495";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialBrownAleHeelCoupon";
	rename -uid "2DF814B3-5449-F164-3B8F-5F9158B20CF6";
	setAttr ".t" -type "double3" 380 -3.3 58 ;
createNode mesh -n "MaterialBrownAleHeelCouponShape" -p "MaterialBrownAleHeelCoupon";
	rename -uid "140EC3FC-2E42-EBB6-B002-EAB8B2268109";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialBlackStoutTopCoupon";
	rename -uid "478B79BE-1745-2F6A-91E0-018FCB07048E";
	setAttr ".t" -type "double3" 475 -2.3 58 ;
createNode mesh -n "MaterialBlackStoutTopCouponShape" -p "MaterialBlackStoutTopCoupon";
	rename -uid "51EE9E64-6C42-FBC6-7F48-14B1B6583681";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialPerryCoupon";
	rename -uid "F3E5B5C2-EE4C-1215-6D96-AF89EFEF50E6";
	setAttr ".t" -type "double3" 0 -2.05 116 ;
createNode mesh -n "MaterialPerryCouponShape" -p "MaterialPerryCoupon";
	rename -uid "700CEAE5-9443-01C0-02C9-7B828621C82B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialCiderTurbidCoupon";
	rename -uid "8B1FD0E9-4943-4109-E97F-A5A01833A880";
	setAttr ".t" -type "double3" 95 -3.8 116 ;
createNode mesh -n "MaterialCiderTurbidCouponShape" -p "MaterialCiderTurbidCoupon";
	rename -uid "79D7588C-7B4E-9171-50A3-4491843896D8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialTawnyPortCoupon";
	rename -uid "236436C5-C74C-C812-C3EC-50B33BB6630A";
	setAttr ".t" -type "double3" 190 -1.95 116 ;
createNode mesh -n "MaterialTawnyPortCouponShape" -p "MaterialTawnyPortCoupon";
	rename -uid "6CB9CEAD-F646-AA15-F43D-E7BEECFABADE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSherryDryCoupon";
	rename -uid "F39B51FE-D24A-3165-FA9A-88B90999165A";
	setAttr ".t" -type "double3" 285 -1.625 116 ;
createNode mesh -n "MaterialSherryDryCouponShape" -p "MaterialSherryDryCoupon";
	rename -uid "4500A999-0C4E-F48D-C267-028FEF38E15D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialBlackberryWineCoupon";
	rename -uid "4AA7C17E-2044-E571-5845-6BB4487F975C";
	setAttr ".t" -type "double3" 380 -2.45 116 ;
createNode mesh -n "MaterialBlackberryWineCouponShape" -p "MaterialBlackberryWineCoupon";
	rename -uid "160197FC-EE49-21DD-25A7-DEBF81BBC150";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialCurrantCordialCoupon";
	rename -uid "CE2CD665-8A4E-98B7-A6B3-E380BBC5610C";
	setAttr ".t" -type "double3" 475 -1.3 116 ;
createNode mesh -n "MaterialCurrantCordialCouponShape" -p "MaterialCurrantCordialCoupon";
	rename -uid "5B251113-364B-C2CA-ECF8-CA8306CCE6BA";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialBrandyGoldCoupon";
	rename -uid "E9D1ABEF-FA45-F365-3956-2D83C9F8AAFD";
	setAttr ".t" -type "double3" 0 -3.22 174 ;
createNode mesh -n "MaterialBrandyGoldCouponShape" -p "MaterialBrandyGoldCoupon";
	rename -uid "1B96C062-094C-7457-9E71-72990023DD75";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialJuniperSpiritCoupon";
	rename -uid "59C2D30D-9141-49B0-C873-2BAB1DF1BE69";
	setAttr ".t" -type "double3" 95 -2.335 174 ;
createNode mesh -n "MaterialJuniperSpiritCouponShape" -p "MaterialJuniperSpiritCoupon";
	rename -uid "68BE8770-5B49-131A-F3C8-D49DD66ABFBC";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSloeSpiritCoupon";
	rename -uid "B38FE197-FF46-6FDC-68FA-92B99D2AD6F5";
	setAttr ".t" -type "double3" 190 -2.09 174 ;
createNode mesh -n "MaterialSloeSpiritCouponShape" -p "MaterialSloeSpiritCoupon";
	rename -uid "C3C72360-0141-8900-ECAF-1599DA8D9C6F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialCloudedWhiskyCoupon";
	rename -uid "8AC1DC12-3448-C429-80F7-AD8090BEDA1F";
	setAttr ".t" -type "double3" 285 -2 174 ;
createNode mesh -n "MaterialCloudedWhiskyCouponShape" -p "MaterialCloudedWhiskyCoupon";
	rename -uid "1C2359FF-9640-DDA9-CB6F-FA9B62B749BB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialMeadClearCoupon";
	rename -uid "0C2CC216-E94B-2D8B-7DC2-41A45E6D7E71";
	setAttr ".t" -type "double3" 380 -2.6 174 ;
createNode mesh -n "MaterialMeadClearCouponShape" -p "MaterialMeadClearCoupon";
	rename -uid "CE40700C-3042-9607-FF8F-979C1427BE60";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialPearBarleyWaterCoupon";
	rename -uid "B8B86E83-8C42-0AAB-F42B-77A8AEC5979D";
	setAttr ".t" -type "double3" 475 -3.4 174 ;
createNode mesh -n "MaterialPearBarleyWaterCouponShape" -p "MaterialPearBarleyWaterCoupon";
	rename -uid "E9D808E9-BD4B-A7AF-A7AA-588C4C7DC930";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode lightLinker -s -n "lightLinker1";
	rename -uid "7AA4D6CF-E64F-6D18-26B6-C0ABF9671C45";
	setAttr -s 26 ".lnk";
	setAttr -s 26 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "CA5CC34B-4046-65D4-A8F8-8E9540A87DBB";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "D01D3E25-AA46-4BF2-F89C-EB94DB3B6626";
createNode displayLayerManager -n "layerManager";
	rename -uid "031E5C4B-1246-2D3E-6CA4-42A457A4D924";
createNode displayLayer -n "defaultLayer";
	rename -uid "E691F9AE-DF42-8808-69CF-2F911C6EE9BA";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "55D488BE-BA4B-866E-2649-7C80A017386B";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "9FAE8E1E-7743-0BB2-972D-07AA31F76302";
	setAttr ".g" yes;
createNode ramp -n "MaterialGingerFrothTransverse";
	rename -uid "B39CD777-9E45-3B2B-B339-0BA52807FE0B";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGingerFrothTransverseFrame";
	rename -uid "1C8B0D8B-554F-F4ED-751E-3FA8B8105249";
createNode ramp -n "MaterialGingerFrothUpward";
	rename -uid "2B39651E-DE4E-EB51-C736-75A94374E2B0";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGingerFrothUpwardFrame";
	rename -uid "99F53E52-A247-19B1-76ED-44A3CF01167C";
createNode noise -n "MaterialGingerFrothStrata";
	rename -uid "300FEAA7-7246-F309-AB52-3D9BC6F592E8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothStrataMatrix";
	rename -uid "EAAF6068-7A46-DB6A-2A16-DF891D628160";
	setAttr ".of" -type "float2" 0.86427307 0.55491638 ;
createNode noise -n "MaterialGingerFrothTurbidity";
	rename -uid "541E094C-9846-D40C-37F0-6C910BDD94D7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothTurbidityMatrix";
	rename -uid "8DD9606C-0942-2C92-0BE3-8EB30E2D4B57";
	setAttr ".re" -type "float2" 14 19 ;
	setAttr ".of" -type "float2" 0.63117981 0.55586243 ;
createNode noise -n "MaterialGingerFrothFine";
	rename -uid "EBE30E69-FC45-08EE-F62D-EC93AA2534BB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothFineMatrix";
	rename -uid "163D362A-6D44-824E-4623-76B8C6DA4B6D";
	setAttr ".re" -type "float2" 91 145 ;
	setAttr ".of" -type "float2" 0.70669556 0.80690002 ;
createNode noise -n "MaterialGingerFrothInterfaces";
	rename -uid "517AFD70-984D-E65C-B4EB-319E7D8BC90E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.68999999761581421;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerFrothInterfacesMatrix";
	rename -uid "10F3CA9F-5D46-6F69-9124-0EBA8DB6F391";
	setAttr ".re" -type "float2" 13 21 ;
	setAttr ".of" -type "float2" 0.397995 0.30302429 ;
createNode ramp -n "MaterialGingerFrothSection";
	rename -uid "5CE20755-0C4D-A7EF-ACBF-618DF559EA20";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialGingerFrothUpper";
	rename -uid "8D48572A-B84C-C4BC-8F2C-70BDAF92080C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialGingerFrothLower";
	rename -uid "760EC4B9-2543-39A4-0C18-7C91E1DCFF6C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialGingerFrothEnclosedRim";
	rename -uid "D9BF6C6E-334D-662E-B1E7-8DA96BA69F83";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialGingerFrothInclusion";
	rename -uid "2B672DD4-A14E-DD86-B88B-A09ADD0ECA50";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialGingerFrothSolution";
	rename -uid "01AD1A82-DE4B-B46A-F6CA-80BE1783EEDD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerFrothSolution0";
	rename -uid "AC647690-3840-4F1C-4E92-9F8CC416341D";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialGingerFrothSolution1";
	rename -uid "A319C6D1-914A-10E3-9DF1-8090BABC6EFA";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialGingerFrothSolution2";
	rename -uid "B269BE4C-5040-7BE6-1A4D-02A741BC0593";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialGingerFrothSolution3";
	rename -uid "300DCF24-D14A-B703-435A-A49DAAB0DBBA";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialGingerFrothDepth";
	rename -uid "0CCBAF6E-344B-03B9-E6D9-15A2F359B1A0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerFrothDepth0";
	rename -uid "06611BA6-7044-1EC0-C476-78894C6EE170";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialGingerFrothDepth1";
	rename -uid "0C2AD704-744B-8388-08E3-C3B439D0DF1B";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialGingerFrothDepth2";
	rename -uid "BFD1FF75-3A4A-F533-7D35-1D8DB0B0AD12";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialGingerFrothBubbles";
	rename -uid "DA5130DB-4841-D87C-C933-4BB2361738EC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerFrothBubblesMatrix";
	rename -uid "E2592261-6546-8E07-A27A-7E93882B7F65";
	setAttr ".re" -type "float2" 43 76 ;
	setAttr ".of" -type "float2" 0.97923279 0.080596924 ;
createNode ramp -n "MaterialGingerFrothLamella";
	rename -uid "DC0E6A39-794A-4136-6D26-D59CA934F36D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialGingerFrothCrown";
	rename -uid "45969DB9-B543-44A6-ED0C-F9A622F767F7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerFrothCrown0";
	rename -uid "CDD9C4F8-BB4D-ECC0-CC57-90970FA5E97F";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialGingerFrothCrown1";
	rename -uid "FB1A77B9-5C47-F4D6-AA09-179BF2C26879";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialGingerFrothCrown2";
	rename -uid "CEE30BDA-C746-6085-0505-1CAD26BEA996";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialGingerFrothCrown3";
	rename -uid "294A13F0-C043-7AAF-AA0C-4C8193D4C85A";
	setAttr ".i2" 0.121;
createNode noise -n "MaterialGingerFrothDrainage";
	rename -uid "8EABE771-9A43-FE9C-95BB-EEA67296B143";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothDrainageMatrix";
	rename -uid "8089F87D-3648-10C3-C667-F3B5D362F2AF";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.64619446 0.84577942 ;
createNode noise -n "MaterialGingerFrothHeadMass";
	rename -uid "FBDB411A-2247-5E8A-C2B8-5FA0EF141870";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothHeadMassMatrix";
	rename -uid "2F4119A3-D940-02B5-0A4F-CBB0AA3A98A8";
	setAttr ".re" -type "float2" 5 4 ;
	setAttr ".of" -type "float2" 0.70323181 0.73922729 ;
createNode ramp -n "MaterialGingerFrothAtGlass";
	rename -uid "D09B372E-2649-99B1-3EC8-9493972B6A67";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.98500001 0.98500001 0.98500001 ;
	setAttr ".cel[1].ep" 0.017999999225139618;
	setAttr ".cel[1].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[2].ep" 0.065999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.046999998 0.046999998 0.046999998 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.014 0.014 0.014 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[5].ep" 0.97399997711181641;
	setAttr ".cel[5].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.991 0.991 0.991 ;
createNode plusMinusAverage -n "MaterialGingerFrothWetLine";
	rename -uid "7F3BFC3C-9442-F322-B3C4-328532E8B60A";
	setAttr -s 5 ".i1[4]"  0.075272724;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerFrothWetLine0";
	rename -uid "E3999E05-A74F-6809-53EF-A9A8A4434802";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialGingerFrothWetLine1";
	rename -uid "72575F06-5341-9E8A-087C-12BA938B3C7C";
	setAttr ".i2" 0.038574545454545459;
createNode multDL -n "MaterialGingerFrothWetLine2";
	rename -uid "A10B7C4E-DC4D-F0A5-E56A-BFA7895F1C48";
	setAttr ".i2" 0.01088;
createNode multDL -n "MaterialGingerFrothWetLine3";
	rename -uid "3AE05C99-F24C-A303-1FFD-E8A0A01A666A";
	setAttr ".i2" 0.026909090909090914;
createNode ramp -n "MaterialGingerFrothCrownLine";
	rename -uid "B2941C06-4F45-BB41-D843-FF92AFCAE4EF";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.82625454664230347;
	setAttr ".cel[1].ec" -type "float3" 0.0040000002 0.0040000002 0.0040000002 ;
	setAttr ".cel[2].ep" 0.83527272939682007;
	setAttr ".cel[2].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[3].ep" 0.83978182077407837;
	setAttr ".cel[3].ec" -type "float3" 0.98199999 0.98199999 0.98199999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode ramp -n "MaterialGingerFrothDrainFront";
	rename -uid "EFEDEDE4-B34F-C877-05C8-19B047B98341";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[1].ep" 0.83076363801956177;
	setAttr ".cel[1].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
	setAttr ".cel[2].ep" 0.85927271842956543;
	setAttr ".cel[2].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode ramp -n "MaterialGingerFrothIncompleteHead";
	rename -uid "8D5A62DA-E947-24E1-830C-FEAB1610B7B7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.96600002 0.96600002 0.96600002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode plusMinusAverage -n "MaterialGingerFrothCompactness";
	rename -uid "38557C3F-344E-FD25-3800-BF8C88CB9006";
	setAttr -s 2 ".i1[1]"  0.079999998;
createNode multDL -n "MaterialGingerFrothCompactness0";
	rename -uid "B3DEA422-2640-5E92-5D32-B89D1EAABE89";
	setAttr ".i2" 0.91999999999999993;
createNode multDL -n "MaterialGingerFrothFront";
	rename -uid "A9865904-6343-6F10-3428-06A97E048244";
createNode noise -n "MaterialGingerFrothNewFoam";
	rename -uid "3728C2CD-0442-94B9-1B5D-CE93337EB80E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 1;
	setAttr ".d" 0.68999999761581421;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerFrothNewFoamMatrix";
	rename -uid "17D67C38-6F4C-C9B8-4510-189EB0807DE7";
	setAttr ".re" -type "float2" 194 345 ;
	setAttr ".of" -type "float2" 0.95661926 0.79542542 ;
createNode noise -n "MaterialGingerFrothOpenFoam";
	rename -uid "68ECD101-F045-D07C-41D9-7BAE5A885F45";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 23;
	setAttr ".d" 0.54000002145767212;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerFrothOpenFoamMatrix";
	rename -uid "C6FB329A-744A-7413-99AD-C8AD895BF1A3";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.70109558 0.048217773 ;
createNode blendColors -n "MaterialGingerFrothWalls";
	rename -uid "1ECEEC5D-324E-2295-931B-E89C065122BC";
createNode ramp -n "MaterialGingerFrothValve";
	rename -uid "A32D2FD1-1C49-34D2-8B33-B38A09F749B7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[1].ep" 0.079000003635883331;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.15700000524520874;
	setAttr ".cel[2].ec" -type "float3" 0.995 0.995 0.995 ;
	setAttr ".cel[3].ep" 0.29899999499320984;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.5820000171661377;
	setAttr ".cel[4].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode noise -n "MaterialGingerFrothTails";
	rename -uid "BC6F2DD3-C540-663B-EC93-B9B60411AC21";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerFrothTailsMatrix";
	rename -uid "C5CEBD34-A44B-24CD-3B55-CC87BB8A215E";
	setAttr ".re" -type "float2" 13 7 ;
	setAttr ".of" -type "float2" 0.078491211 0.31259155 ;
createNode ramp -n "MaterialGingerFrothScatteredStrings";
	rename -uid "93951D10-DF4C-24C4-EC3E-B893ECC9A446";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.23600000143051147;
	setAttr ".cel[1].ec" -type "float3" 0.021 0.021 0.021 ;
	setAttr ".cel[2].ep" 0.37299999594688416;
	setAttr ".cel[2].ec" -type "float3" 0.085000001 0.085000001 0.085000001 ;
	setAttr ".cel[3].ep" 0.6119999885559082;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99199998 0.99199998 0.99199998 ;
createNode multDL -n "MaterialGingerFrothFreeClusters";
	rename -uid "5F6A5FAB-5248-7E2B-4FC9-0FB84B8801BE";
createNode plusMinusAverage -n "MaterialGingerFrothDeepColour";
	rename -uid "7EDDD710-6D46-972C-E03E-4AB75F3787AF";
	setAttr -s 4 ".i1[3]"  0.041999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerFrothDeepColour0";
	rename -uid "2DBC1735-FF40-44E4-B2F5-9A958A9244B1";
	setAttr ".i2" 0.577;
createNode multDL -n "MaterialGingerFrothDeepColour1";
	rename -uid "5F30E553-D44A-24B4-7F52-A7A38206A0BB";
	setAttr ".i2" 0.31755;
createNode multDL -n "MaterialGingerFrothDeepColour2";
	rename -uid "24A57EF4-B64D-2F1B-525C-8B96429937E3";
	setAttr ".i2" 0.017;
createNode ramp -n "MaterialGingerFrothDyeTransfer";
	rename -uid "1590F9D2-F441-A7ED-64B1-72BDDF8E05F5";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.041000001 0.041000001 0.041000001 ;
	setAttr ".cel[1].ep" 0.19300000369548798;
	setAttr ".cel[1].ec" -type "float3" 0.126 0.126 0.126 ;
	setAttr ".cel[2].ep" 0.34900000691413879;
	setAttr ".cel[2].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[3].ep" 0.53600001335144043;
	setAttr ".cel[3].ec" -type "float3" 0.48100001 0.48100001 0.48100001 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.528 0.528 0.528 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode plusMinusAverage -n "MaterialGingerFrothBubbleLayer";
	rename -uid "DA2007C1-6D46-75DB-5E13-029288597695";
	setAttr -s 4 ".i1[3]"  0.53100002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerFrothBubbleLayer0";
	rename -uid "1A4A62BE-764E-394E-866D-FAA494B9B450";
	setAttr ".i2" 0.293;
createNode multDL -n "MaterialGingerFrothBubbleLayer1";
	rename -uid "28CAE238-614E-C60A-11A9-C197BCB2E46A";
	setAttr ".i2" 0.096;
createNode multDL -n "MaterialGingerFrothBubbleLayer2";
	rename -uid "9FE0BBC6-8449-B6D6-1FA8-92BD4863B958";
	setAttr ".i2" 0.067;
createNode blendColors -n "MaterialGingerFrothHead";
	rename -uid "05A4DA8E-1E43-4BFD-C1B3-4DA093B45F49";
createNode plusMinusAverage -n "MaterialGingerFrothThinVoids";
	rename -uid "93FCB2B0-A342-2582-50F3-45BB54D90069";
	setAttr -s 4 ".i1[3]"  0.067000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerFrothThinVoids0";
	rename -uid "293BCAF9-2047-9E3C-E446-ED9D13CEC1E2";
	setAttr ".i2" 0.143;
createNode multDL -n "MaterialGingerFrothThinVoids1";
	rename -uid "003D6975-384B-7558-679B-1382C33FD380";
	setAttr ".i2" 0.098;
createNode multDL -n "MaterialGingerFrothThinVoids2";
	rename -uid "829C6068-3E47-7030-9595-1EB5A9B2296F";
	setAttr ".i2" 0.047;
createNode plusMinusAverage -n "MaterialGingerFrothDeepPath";
	rename -uid "93981B8F-5446-0A25-3E0E-8FB7132E990D";
	setAttr -s 3 ".i1[2]"  0.082999997;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGingerFrothDeepPath0";
	rename -uid "9E8DBF29-5449-9B52-195B-AF87E8C4CB8E";
	setAttr ".i2" 0.847;
createNode multDL -n "MaterialGingerFrothDeepPath1";
	rename -uid "84C26B40-DC44-9382-6304-FDB51E36798F";
	setAttr ".i2" -0.052559999999999996;
createNode blendColors -n "MaterialGingerFrothVoids";
	rename -uid "7B0DEEE4-CE4E-9C4F-8369-668DA9915A0D";
createNode plusMinusAverage -n "MaterialGingerFrothFluidFilm";
	rename -uid "8192F84A-1B44-86FA-D521-86BA378515BA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGingerFrothFluidFilm0";
	rename -uid "4DA4460F-B247-B03C-D194-0B9FBE477250";
	setAttr ".i2" 0.72;
createNode multDL -n "MaterialGingerFrothFluidFilm1";
	rename -uid "2D3DD1FE-1F4E-1355-8BC9-B9A3F6860485";
	setAttr ".i2" 0.28;
createNode plusMinusAverage -n "MaterialGingerFrothBelowHead";
	rename -uid "6E1D63EE-0042-BFF4-1698-468EE6079771";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerFrothBelowHead0";
	rename -uid "3DEF9CF2-8E47-2926-AAAD-5694566860DD";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialGingerFrothBelowHead1";
	rename -uid "C008B043-1147-BC34-A41A-0BB91CAB98BD";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialGingerFrothBelowHead2";
	rename -uid "8C08EEDF-9A49-F7E1-F4E0-888E86C23663";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialGingerFrothBelowHead3";
	rename -uid "04B41263-5D4C-7AA0-173A-07BDC42FFD14";
	setAttr ".i2" 0.18;
createNode blendColors -n "MaterialGingerFrothBetweenBubbles";
	rename -uid "7BCEDE26-5E44-FE95-EF6B-3195FD0E7C5A";
createNode ramp -n "MaterialGingerFrothBody";
	rename -uid "CF2DE69A-F047-463B-018B-908119D1757C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.028000000864267349;
	setAttr ".cel[0].ec" -type "float3" 0.2624611 0.1023436 0.01678131 ;
	setAttr ".cel[1].ep" 0.20499999821186066;
	setAttr ".cel[1].ec" -type "float3" 0.44520119 0.2195262 0.036889449 ;
	setAttr ".cel[2].ep" 0.39899998903274536;
	setAttr ".cel[2].ec" -type "float3" 0.64773548 0.40397993 0.1257388 ;
	setAttr ".cel[3].ep" 0.54799997806549072;
	setAttr ".cel[3].ec" -type "float3" 0.75953376 0.55631155 0.23362993 ;
	setAttr ".cel[4].ep" 0.64999997615814209;
	setAttr ".cel[4].ec" -type "float3" 0.93868572 0.78353781 0.50888133 ;
	setAttr ".cel[5].ep" 0.92599999904632568;
	setAttr ".cel[5].ec" -type "float3" 1 0.95597333 0.8307699 ;
createNode ramp -n "MaterialGingerFrothFinish";
	rename -uid "C15AED1B-5C47-8025-974D-FDA01EB5F2E2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.219 0.219 0.219 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1355 0.1355 0.1355 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
createNode ramp -n "MaterialGingerFrothFieldSection";
	rename -uid "E35D2F5E-0C49-ED76-FB64-BFBD68288AF5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialGingerFroth";
	rename -uid "185D499B-9841-BB32-BA9E-08B3CB1FE2E1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 26 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3459999561309814;
	setAttr ".transmission" 0.72000002861022949;
	setAttr ".transmission_depth" 3.5;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [6.0, 11.0, 4.1], \"composition\": \"Water + ginger liquor + sugar + entrained gas\", \"depthCm\": 4.1, \"digest\": \"dbe377397d0134de22ebef109a63439b3bca4ad7f96fe0b652590db173f55f2e\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law. Material sections, represented from the base upwards. Modern foam imagery informs the distinction between a changing liquid fraction, a wet rim and cellular voids. All lengths, extinction and colour targets are an artistic specification for this batch. No elapsed time, gas mass or carbonation rate is assigned.\", \"family\": \"Street refreshments\", \"fineMm\": 0.22, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 11.0, \"high\": 0.219, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.346, \"key\": \"GingerFroth\", \"largeMm\": 26.0, \"liquid\": true, \"loading\": 0.69, \"low\": 0.052, \"midMm\": 2.3, \"name\": \"Ginger beer, cork drawn\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ginger liquor\", \"sugar\", \"entrained gas\"], \"phase\": \"liquid\", \"placement\": \"Stone bottle pouring neck and opened tumbler\", \"process\": \"froth\", \"settings\": {\"contrast\": 0.71, \"froth\": {\"brokenEdgeMm\": 6.8, \"clumpMm\": 10.2, \"coarseCellMm\": 2.64, \"crestCover\": 0.54, \"crown\": [\"f8e5bd\", \"fffaeb\"], \"entrainment\": 0.73, \"fineCellMm\": 0.31, \"glassCreepMm\": 3.7, \"headMm\": 8.9, \"plumeSpacingMm\": 14.2, \"stock\": \"GingerFroth\"}, \"referenceDepthCm\": 3.5, \"scatter\": 0.44, \"transmission\": 0.72}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://www.mdpi.com/2306-5710/5/2/38#fig_body_display_beverages-05-00038-f014\", \"https://www.mdpi.com/2306-5710/3/3/38\"], \"stretch\": 1.9, \"structure\": \"Patchy crown above pale cloudy liquid\", \"tones\": [\"784217\", \"b28136\", \"deb870\", \"f2d998\"], \"uuid\": \"c3fcfaba-5167-5f4e-bc14-5c86a126903f\", \"widthCm\": 6.0}");
createNode ramp -n "MaterialGingerFrothCloudiness";
	rename -uid "08DB080B-7045-BC79-B85A-AF9DE0C4C6BE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.088 0.088 0.088 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.32140273 0.21090089 0.071292922 ;
createNode shadingEngine -n "MaterialGingerFrothCasting";
	rename -uid "1B8CD517-314E-67E5-2B0C-9D8230AE44FA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "ABF6A39D-E443-4F3F-DCA5-D0BFFA4D5FE2";
createNode polyCube -n "polyCube1";
	rename -uid "0D1ED8AC-0240-E949-21ED-5E89D8C37A3E";
	setAttr ".w" 6;
	setAttr ".h" 4.1;
	setAttr ".d" 11;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel1";
	rename -uid "7F73894C-F44D-C9F0-3283-89B03572B336";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialGingerFrothRead";
	rename -uid "D6EC938B-5649-9C39-F050-8DBE2217AD9D";
	setAttr ".i1" -type "float3" 0.09998972 0.17796507 1 ;
createNode ramp -n "MaterialGingerLeesTransverse";
	rename -uid "7AEC7E34-6646-5B79-C6F6-F7BBD52D52CB";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGingerLeesTransverseFrame";
	rename -uid "55EE8D00-004E-B3FA-1A3C-C690C9F971BE";
createNode ramp -n "MaterialGingerLeesUpward";
	rename -uid "448B17FA-1244-2F1E-AAB5-BC8618EE4BFD";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGingerLeesUpwardFrame";
	rename -uid "39566FC4-544B-363A-D910-BEAC610DB5BD";
createNode noise -n "MaterialGingerLeesStrata";
	rename -uid "B53BF12E-B34B-C46B-45D1-61B31BD49A90";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerLeesStrataMatrix";
	rename -uid "C4B181ED-6540-8975-C642-8BBB94041BCE";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.06880188 0.28715515 ;
createNode noise -n "MaterialGingerLeesTurbidity";
	rename -uid "BE2305C9-E749-9C5C-9872-4AA4EEFCF6F3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 24;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerLeesTurbidityMatrix";
	rename -uid "9484691E-9C48-91A7-82F3-66BCB812FC6E";
	setAttr ".of" -type "float2" 0.22776794 0.5375824 ;
createNode noise -n "MaterialGingerLeesFine";
	rename -uid "8B95079E-3D41-E494-AC80-189FA78236D1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerLeesFineMatrix";
	rename -uid "205CFC7A-5848-A4EE-4C36-9DBBBF07C99F";
	setAttr ".re" -type "float2" 550 399 ;
	setAttr ".of" -type "float2" 0.8216095 0.45445251 ;
createNode noise -n "MaterialGingerLeesInterfaces";
	rename -uid "26B97AEE-AB4F-ED8C-B3B0-1F933A626966";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.73000001907348633;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerLeesInterfacesMatrix";
	rename -uid "B5CD3CA0-6D45-BC2B-09B5-6D9E0AF4190E";
	setAttr ".re" -type "float2" 23 17 ;
	setAttr ".of" -type "float2" 0.54959106 0.17019653 ;
createNode ramp -n "MaterialGingerLeesSection";
	rename -uid "278B7504-7B40-B078-F7FF-BFB454FD1803";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialGingerLeesUpper";
	rename -uid "F1DBC84B-9844-963A-6F98-68AB857C3949";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialGingerLeesLower";
	rename -uid "35880671-134B-B9D8-8FB7-CFB4AD95D8DF";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialGingerLeesEnclosedRim";
	rename -uid "8D1BCBF8-534A-C48D-3270-59898C390FBC";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialGingerLeesInclusion";
	rename -uid "146EB1D0-FD45-E362-545C-588E921B761B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialGingerLeesSolution";
	rename -uid "A5C29B2F-1F46-B137-9418-2B9B341CC084";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerLeesSolution0";
	rename -uid "4AF0FD7A-2D4B-A0A7-BC7A-E190D89F2679";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialGingerLeesSolution1";
	rename -uid "2BCD5A12-3147-2512-AE2B-EEA814D00524";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialGingerLeesSolution2";
	rename -uid "10D27565-A948-0ADF-DF27-F5AD60AAA830";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialGingerLeesSolution3";
	rename -uid "55B10743-A44E-A240-8C03-81A9B8F90BB7";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialGingerLeesDepth";
	rename -uid "3E8DBC1B-F642-B82E-6E5F-679342653889";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerLeesDepth0";
	rename -uid "783DB314-5244-14D1-11F1-17988B0A6E51";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialGingerLeesDepth1";
	rename -uid "9AFE8305-5446-746A-0748-9699B6E5B261";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialGingerLeesDepth2";
	rename -uid "6B952FEB-8D41-86FB-6AE9-E692916C9F74";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialGingerLeesCloud";
	rename -uid "9A65BEE8-D04B-F03C-5CCB-709694323CCF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGingerLeesCloudMatrix";
	rename -uid "D89E2D18-D74D-2A36-59CD-17A5BB1A27E6";
	setAttr ".re" -type "float2" 33 41 ;
	setAttr ".of" -type "float2" 0.74708557 0.21713257 ;
createNode noise -n "MaterialGingerLeesSuspended";
	rename -uid "072B4366-1C42-F2B3-E83E-79A0268A4138";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.73000001907348633;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGingerLeesSuspendedMatrix";
	rename -uid "CA081DA2-874D-CF1C-A019-D59F9E3F7548";
	setAttr ".re" -type "float2" 244 169 ;
	setAttr ".of" -type "float2" 0.18110657 0.59321594 ;
createNode plusMinusAverage -n "MaterialGingerLeesLowerCloud";
	rename -uid "5C0602A6-FD4C-A0AF-8FE1-67A16C5D3584";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerLeesLowerCloud0";
	rename -uid "DD66822D-594C-D10B-2A30-C3812D2A8269";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialGingerLeesLowerCloud1";
	rename -uid "D4FFCC26-E940-BB66-701A-20A150BA5E07";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialGingerLeesLowerCloud2";
	rename -uid "2C7B6CE7-6741-97D6-B2BB-28ADBA2FBAB3";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialGingerLeesSediment";
	rename -uid "D64E1CAB-034A-C317-5245-618557719B6A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialGingerLeesSediment0";
	rename -uid "8B155EBF-2E4B-9F5A-D6C6-29A32D316C7E";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialGingerLeesSediment1";
	rename -uid "57262D83-F046-8BC3-997B-FBAC688EBB00";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialGingerLeesSediment2";
	rename -uid "6B03DF19-D64D-AFCB-D080-48A000B9A866";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialGingerLeesSediment3";
	rename -uid "DB76D955-BF42-D049-1B12-839A708F6572";
	setAttr ".i2" 0.133;
createNode multDL -n "MaterialGingerLeesDregs";
	rename -uid "A692C5EF-B046-D1AB-2AA8-D4B62E7C684D";
createNode plusMinusAverage -n "MaterialGingerLeesTransmitted";
	rename -uid "7C18AF91-8949-AFD6-C93A-F58CCCE1EE65";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerLeesTransmitted0";
	rename -uid "2067014A-3E4F-442A-2D0F-719DDBCE103E";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialGingerLeesTransmitted1";
	rename -uid "86CCA901-494A-641F-ADB9-B582F32B139F";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialGingerLeesTransmitted2";
	rename -uid "CA5487D2-A44D-9DD8-3E0F-30B311A2051F";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialGingerLeesPath";
	rename -uid "D28BD590-9A48-84A4-CB57-25928407FFC6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGingerLeesPath0";
	rename -uid "B5B28FA2-DB44-6BF1-BD10-5EBBF0AD7239";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialGingerLeesPath1";
	rename -uid "259CF5DA-E147-D853-73F2-F59091DABFDF";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialGingerLeesSuspendedBody";
	rename -uid "E085EED3-FE44-3B13-CCCF-1BAB213ABCC6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGingerLeesSuspendedBody0";
	rename -uid "99F2B4B5-ED46-4A94-CB84-B0935E7CEEEB";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialGingerLeesSuspendedBody1";
	rename -uid "61025C7B-6C4F-03A9-5174-8A866FE104B1";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialGingerLeesSuspendedBody2";
	rename -uid "687BFA91-A549-DD30-5815-FAB1ABE18852";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialGingerLeesBody";
	rename -uid "29AED857-BD47-F000-DD7D-79B8E3AE925C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.22410201 0.15116008 0.053241491 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.51068425 0.35545439 0.12710856 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.74172813 0.56933916 0.21420193 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.79910272 0.63075715 0.25015828 ;
createNode ramp -n "MaterialGingerLeesFinish";
	rename -uid "6BCFEC8C-6F46-6E2C-9CC2-62B0BCDC72C9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.169 0.169 0.169 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.071000002 0.071000002 0.071000002 ;
createNode ramp -n "MaterialGingerLeesFieldSection";
	rename -uid "BE052124-9440-DA13-CDCF-3FA02215D4F8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialGingerLees";
	rename -uid "6EC865A2-EF42-8D9A-528D-F9AD1A170651";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 3.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 29 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.109 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3480000495910645;
	setAttr ".transmission" 0.51999998092651367;
	setAttr ".transmission_depth" 1.64;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [6.0, 5.0, 3.9], \"composition\": \"Water + ginger solids + sugar + lees\", \"depthCm\": 3.9, \"digest\": \"ba37114e32ee6a10e1a79e39948e8ebe9eb616f25c5e047eeb3b2e83a3846f48\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.109, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 5.0, \"high\": 0.267, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.348, \"key\": \"GingerLees\", \"largeMm\": 29.0, \"liquid\": true, \"loading\": 0.73, \"low\": 0.071, \"midMm\": 1.3, \"name\": \"Ginger beer, bottom pour\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ginger solids\", \"sugar\", \"lees\"], \"phase\": \"liquid\", \"placement\": \"Base of thick bottle\", \"process\": \"grounds\", \"settings\": {\"contrast\": 0.86, \"referenceDepthCm\": 1.64, \"scatter\": 0.57, \"transmission\": 0.52}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 1.2, \"structure\": \"Dense sediment with loose pale threads\", \"tones\": [\"573b18\", \"8b5f26\", \"c4a357\", \"e7d089\"], \"uuid\": \"161fd38e-e068-51d0-b1f0-123d573e6df1\", \"widthCm\": 6.0}");
createNode ramp -n "MaterialGingerLeesCloudiness";
	rename -uid "835DE912-744E-D140-565F-158034BE320C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.114 0.114 0.114 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.31464651 0.20876399 0.054325256 ;
createNode shadingEngine -n "MaterialGingerLeesCasting";
	rename -uid "CF938A38-6340-D1F6-39CB-DF9FEEF5F961";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "FC70C89D-764E-9E87-2487-F893E3C0E17A";
createNode polyCube -n "polyCube2";
	rename -uid "4221FAA8-8E4E-8726-BFF9-F5AC47A6B481";
	setAttr ".w" 6;
	setAttr ".h" 3.9;
	setAttr ".d" 5;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel2";
	rename -uid "27C77A6D-AA41-1997-4494-4F9E28E9641A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialGingerLeesRead";
	rename -uid "D6B08228-C049-A338-7EA9-2587CBD14486";
	setAttr ".i1" -type "float3" 0.15674922 0.16417789 1 ;
createNode ramp -n "MaterialBarrelLemonadeTransverse";
	rename -uid "7E7C25C5-4140-95B1-1D50-B2A8F11D294E";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBarrelLemonadeTransverseFrame";
	rename -uid "BBF35B62-114A-E30D-F6C4-6A91A6ED5EA1";
createNode ramp -n "MaterialBarrelLemonadeUpward";
	rename -uid "5BE3B54A-DA44-5093-EAB4-C7A3BB68C840";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBarrelLemonadeUpwardFrame";
	rename -uid "EEE2397F-E34F-5113-71E3-528D547AAB49";
createNode noise -n "MaterialBarrelLemonadeStrata";
	rename -uid "73CBD762-1242-EDDC-0067-26BDF2312EA2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBarrelLemonadeStrataMatrix";
	rename -uid "0B753DEA-F64F-7E12-2889-D3B385C3E507";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.2359314 0.91781616 ;
createNode noise -n "MaterialBarrelLemonadeTurbidity";
	rename -uid "98725779-C549-D573-36ED-59AC6DEDB2BC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBarrelLemonadeTurbidityMatrix";
	rename -uid "265E9F56-4449-6870-5DA8-9F92F70EAF44";
	setAttr ".re" -type "float2" 20 19 ;
	setAttr ".of" -type "float2" 0.47462463 0.18864441 ;
createNode noise -n "MaterialBarrelLemonadeFine";
	rename -uid "BF1016DC-1148-D1E4-7BD2-94967EF5397E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBarrelLemonadeFineMatrix";
	rename -uid "73D0EFFC-8348-10B0-6891-7A8E626D14FB";
	setAttr ".re" -type "float2" 185 193 ;
	setAttr ".of" -type "float2" 0.21151733 0.33581543 ;
createNode noise -n "MaterialBarrelLemonadeInterfaces";
	rename -uid "3E3A62D8-574E-FD4E-97A4-B5B8E7AC0221";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.43999999761581421;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBarrelLemonadeInterfacesMatrix";
	rename -uid "9C850A8D-CC42-7AD1-B845-0397D1A17B47";
	setAttr ".re" -type "float2" 19 20 ;
	setAttr ".of" -type "float2" 0.71591187 0.34361267 ;
createNode ramp -n "MaterialBarrelLemonadeSection";
	rename -uid "8C8E9AC1-0146-7DD0-A4FC-F2A562FCB10D";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialBarrelLemonadeUpper";
	rename -uid "2D859E65-2E49-A3EF-3247-A0A0A8F947F7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialBarrelLemonadeLower";
	rename -uid "F736ABDD-884C-E3C3-EFBF-F2995BB08F86";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialBarrelLemonadeEnclosedRim";
	rename -uid "052E5428-DA4B-6195-52A1-C393CD6055B9";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialBarrelLemonadeInclusion";
	rename -uid "B9E396B2-A041-423F-8934-728125F27549";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialBarrelLemonadeSolution";
	rename -uid "0DDFA841-2B43-07ED-2109-58BD6382667E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBarrelLemonadeSolution0";
	rename -uid "606A8B83-0045-ADB3-1CAE-BFA399CE5A6D";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialBarrelLemonadeSolution1";
	rename -uid "5F040932-F445-471D-91ED-31A65B747182";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialBarrelLemonadeSolution2";
	rename -uid "E8E757E3-C445-0921-BCF7-8492C02CD037";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialBarrelLemonadeSolution3";
	rename -uid "D700A587-E14C-9C6D-1829-6D9F055BD0B1";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialBarrelLemonadeDepth";
	rename -uid "1761D269-DD40-C5FD-60BF-5A9313DFE071";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBarrelLemonadeDepth0";
	rename -uid "0CDD26FE-E648-3F6A-84BC-DCA1E37416D4";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialBarrelLemonadeDepth1";
	rename -uid "8B073640-9246-1661-9303-599636405C41";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBarrelLemonadeDepth2";
	rename -uid "DCDC1339-6444-C83E-E266-908620E1A7BE";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialBarrelLemonadeCloud";
	rename -uid "9ECBD7DB-3B41-BE32-A3BE-FFA79AF5A189";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBarrelLemonadeCloudMatrix";
	rename -uid "06F8A9E1-4A41-9C5F-B2DA-A7830BC4BF1B";
	setAttr ".re" -type "float2" 14 25 ;
	setAttr ".of" -type "float2" 0.18803406 0.99504089 ;
createNode noise -n "MaterialBarrelLemonadeSuspended";
	rename -uid "FC5C6690-DC44-DA24-E9EB-32B41CA24722";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.43999999761581421;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBarrelLemonadeSuspendedMatrix";
	rename -uid "9AA797FB-2844-E45E-05B5-6DBFF97ED4E1";
	setAttr ".re" -type "float2" 82 55 ;
	setAttr ".of" -type "float2" 0.42802429 0.17982483 ;
createNode plusMinusAverage -n "MaterialBarrelLemonadeLowerCloud";
	rename -uid "B0FB4885-0944-F2E4-DDA3-3CB0978F10CA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBarrelLemonadeLowerCloud0";
	rename -uid "77A3ABA6-C54A-2E00-0CB5-F6997B09EC98";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialBarrelLemonadeLowerCloud1";
	rename -uid "8791313C-5B46-3D56-B8D2-EB9161A86063";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialBarrelLemonadeLowerCloud2";
	rename -uid "24FE91B8-FE42-4DD4-52FC-E9BEC2C5FD82";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialBarrelLemonadeSediment";
	rename -uid "5400619A-D147-598B-99A3-4DBA9AC86335";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBarrelLemonadeSediment0";
	rename -uid "22A22CAA-E84D-AC8A-1333-B8888417CB58";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialBarrelLemonadeSediment1";
	rename -uid "DAE3B036-F84E-456A-4822-D2B01F4E97E3";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBarrelLemonadeSediment2";
	rename -uid "4D59072D-1143-7D9D-0917-27824ECF8182";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialBarrelLemonadeSediment3";
	rename -uid "8C268770-104A-7E41-08F4-9E8C82CA77E0";
	setAttr ".i2" 0.133;
createNode plusMinusAverage -n "MaterialBarrelLemonadeFloating";
	rename -uid "CBC9D1F9-4B4A-46AD-D47D-E5B38C73C9A5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBarrelLemonadeFloating0";
	rename -uid "247CEE9C-9248-ED3F-7D9F-1F9A0189318C";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialBarrelLemonadeFloating1";
	rename -uid "5D241E65-274D-5F51-893C-B1B40C937C9D";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialBarrelLemonadeFloating2";
	rename -uid "50AE0161-DF4A-1713-6664-3EA8E4099300";
	setAttr ".i2" 0.247;
createNode multDL -n "MaterialBarrelLemonadeFloating3";
	rename -uid "314BB37A-C542-8B97-5D8A-FA8BE67DBB1E";
	setAttr ".i2" 0.213;
createNode plusMinusAverage -n "MaterialBarrelLemonadeTransmitted";
	rename -uid "8CBD4778-A446-2849-58E3-4DB58644FF63";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBarrelLemonadeTransmitted0";
	rename -uid "AD5E1714-664E-3700-38E3-01AE2CBBB7D7";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialBarrelLemonadeTransmitted1";
	rename -uid "F5C9D7C1-7D41-09AC-3CE8-6B9A70E76085";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialBarrelLemonadeTransmitted2";
	rename -uid "B824F7EB-AA4A-C8CF-14DE-FE9DB6591BB1";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialBarrelLemonadePath";
	rename -uid "2972506C-734D-3C47-E06D-A1A87D66155B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBarrelLemonadePath0";
	rename -uid "5D6BAD5C-0A45-0E2F-0A09-49BDE1F1C8B5";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialBarrelLemonadePath1";
	rename -uid "9EB8C5DF-EE46-D101-C8EC-799EE6CA1957";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialBarrelLemonadeSuspendedBody";
	rename -uid "7747B12D-4B40-A105-5090-149FFCDD393A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBarrelLemonadeSuspendedBody0";
	rename -uid "A932531B-6541-B403-664C-628A8494B28B";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialBarrelLemonadeSuspendedBody1";
	rename -uid "683E15C9-7740-1A3B-B786-23B3EFE0BA68";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialBarrelLemonadeSuspendedBody2";
	rename -uid "36015BE3-7643-D7DB-A298-918252BA94D2";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialBarrelLemonadeBody";
	rename -uid "ABD113D6-D546-8701-1DB6-CA99FD5712F0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.49605775 0.36329639 0.12128513 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.72235 0.60365301 0.23282315 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.88686258 0.78115594 0.34692991 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.91309863 0.82278574 0.40197778 ;
createNode ramp -n "MaterialBarrelLemonadeFinish";
	rename -uid "24E8BF28-254D-F453-4C36-B69699DAE22B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.164 0.164 0.164 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.104 0.104 0.104 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.044 0.044 0.044 ;
createNode ramp -n "MaterialBarrelLemonadeFieldSection";
	rename -uid "947972B5-AA43-785E-7AD8-2BA33512D462";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBarrelLemonade";
	rename -uid "50D2322A-574C-00EC-C6C9-418240566E3D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 6 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 31 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.27 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.343999981880188;
	setAttr ".transmission" 0.81000000238418579;
	setAttr ".transmission_depth" 3.6;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [10.0, 12.0, 6.0], \"composition\": \"Water + lemon juice + suspended pith + sugar\", \"depthCm\": 6.0, \"digest\": \"3cd651d5c96ca764127ed475d05a374ebbdc5e435f7c330e88550e07298edf85\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.27, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 12.0, \"high\": 0.164, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.344, \"key\": \"BarrelLemonade\", \"largeMm\": 31.0, \"liquid\": true, \"loading\": 0.44, \"low\": 0.044, \"midMm\": 2.6, \"name\": \"Lemonade with pulp\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"lemon juice\", \"suspended pith\", \"sugar\"], \"phase\": \"liquid\", \"placement\": \"Stall jar near dipper\", \"process\": \"pips\", \"settings\": {\"contrast\": 0.75, \"referenceDepthCm\": 3.6, \"scatter\": 0.21, \"transmission\": 0.81}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 1.79, \"structure\": \"Pale flocs and translucent strands\", \"tones\": [\"9b7516\", \"bca037\", \"e5ce65\", \"f5eaaa\"], \"uuid\": \"22be39b8-1cbd-5ae1-a764-88ca329d6a98\", \"widthCm\": 10.0}");
createNode ramp -n "MaterialBarrelLemonadeCloudiness";
	rename -uid "45BD8140-BE44-9025-9DDB-A4A18EAB3578";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.041999999 0.041999999 0.041999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.105 0.105 0.105 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.16454294 0.12961338 0.027328661 ;
createNode shadingEngine -n "MaterialBarrelLemonadeCasting";
	rename -uid "1B2B903D-0640-2C95-7F55-238C8B54DE4C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "5FAA9348-1D41-3D51-C2CF-76BA53BEA5E2";
createNode polyCube -n "polyCube3";
	rename -uid "EF657648-C44B-0493-FDD2-35B02F4C1747";
	setAttr ".w" 10;
	setAttr ".h" 6;
	setAttr ".d" 12;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel3";
	rename -uid "FE6212BA-8645-4288-F789-F0841F92A0E9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBarrelLemonadeRead";
	rename -uid "E295FC25-9C48-4A08-1C58-1BBFC0ACE717";
	setAttr ".i1" -type "float3" 0.10543104 0.10397427 1 ;
createNode ramp -n "MaterialLemonSherbetTransverse";
	rename -uid "E59420EB-5646-A7DD-3FE0-8D9B672785AF";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLemonSherbetTransverseFrame";
	rename -uid "4D3220EE-7243-992E-3429-86BF350C64BC";
createNode ramp -n "MaterialLemonSherbetUpward";
	rename -uid "02EEAF58-F644-A766-78DA-5B9015A8BD27";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLemonSherbetUpwardFrame";
	rename -uid "EF92AB80-1243-BDFE-911D-3F84A27E9DDC";
createNode noise -n "MaterialLemonSherbetStrata";
	rename -uid "AA38B5C3-EE46-7237-C936-7196B123D7CE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLemonSherbetStrataMatrix";
	rename -uid "750B6857-EC40-AD9A-91F2-7F829A3E1C8C";
	setAttr ".of" -type "float2" 0.30982971 0.33973694 ;
createNode noise -n "MaterialLemonSherbetTurbidity";
	rename -uid "A5450C65-0145-7898-7FF9-9CA4ECC9ACD9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLemonSherbetTurbidityMatrix";
	rename -uid "B862DF1E-4343-3157-7DBE-3D99F6E1548A";
	setAttr ".re" -type "float2" 5 6 ;
	setAttr ".of" -type "float2" 0.74041748 0.52249146 ;
createNode noise -n "MaterialLemonSherbetFine";
	rename -uid "D0615EA3-5B47-1AFF-C5D0-33A59E5636F9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLemonSherbetFineMatrix";
	rename -uid "A5EB9B7D-F74E-E3C5-6F90-6AAB95911A1C";
	setAttr ".re" -type "float2" 169 201 ;
	setAttr ".of" -type "float2" 0.47541809 0.6370697 ;
createNode noise -n "MaterialLemonSherbetInterfaces";
	rename -uid "E162B466-704A-2E7B-BDCD-48BDD9FBBA90";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.47999998927116394;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLemonSherbetInterfacesMatrix";
	rename -uid "878325C9-2449-A61A-FA91-E6A3AB0EA2D0";
	setAttr ".re" -type "float2" 39 47 ;
	setAttr ".of" -type "float2" 0.2587738 0.16386414 ;
createNode ramp -n "MaterialLemonSherbetSection";
	rename -uid "9945F110-2740-C979-DB6E-02ABC400F3A6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialLemonSherbetUpper";
	rename -uid "5E20B6E0-DF40-6626-5119-7A8258E1DEEF";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialLemonSherbetLower";
	rename -uid "3F9B821A-D14D-E248-2006-1691F72CB21F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialLemonSherbetEnclosedRim";
	rename -uid "CC8F0391-534F-DD82-98F3-0FAFD3C882F9";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialLemonSherbetInclusion";
	rename -uid "1246E4D4-6D46-993B-0361-0B9BEDCC3FBB";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialLemonSherbetSolution";
	rename -uid "52372FC3-DF40-35C7-2C58-2ABFC8DA685A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLemonSherbetSolution0";
	rename -uid "E4DF4EFD-8C43-95D1-62A8-AD975989B695";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialLemonSherbetSolution1";
	rename -uid "44ED9D48-454D-0E7B-7B3F-9CAADA79FE5F";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialLemonSherbetSolution2";
	rename -uid "463AB177-3449-5386-2154-3881F137E17B";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialLemonSherbetSolution3";
	rename -uid "B03AA764-BE4E-52D7-781E-12B33F452C9A";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialLemonSherbetDepth";
	rename -uid "7CE7EF33-294C-3325-243C-F78DBC2CC769";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLemonSherbetDepth0";
	rename -uid "5844764D-5547-A514-BDF1-84859292B6E3";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialLemonSherbetDepth1";
	rename -uid "E06B32F9-4442-2548-0E28-E8ABCA66022C";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialLemonSherbetDepth2";
	rename -uid "B6108BDE-8D49-E70E-75C4-A0AA4D523E91";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialLemonSherbetBubbles";
	rename -uid "9B16350B-694F-6D22-7B00-BCB4701A2A48";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLemonSherbetBubblesMatrix";
	rename -uid "E85712F5-A841-4418-DE6E-5FB5A69D18F3";
	setAttr ".re" -type "float2" 160 211 ;
	setAttr ".of" -type "float2" 0.11073303 0.038284302 ;
createNode ramp -n "MaterialLemonSherbetLamella";
	rename -uid "D3F13294-C145-5227-C867-948EE794DD1E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialLemonSherbetCrown";
	rename -uid "34562C7B-2342-2A7A-D04A-EBB007D17C0B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLemonSherbetCrown0";
	rename -uid "6E2E0FB2-E346-2178-9CD4-61B3F08E3DC8";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialLemonSherbetCrown1";
	rename -uid "A9966A76-0548-FFF0-5A6A-9CB8FD282584";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialLemonSherbetCrown2";
	rename -uid "5DFEA91B-C945-7571-FE4C-CB942EE07498";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialLemonSherbetCrown3";
	rename -uid "D085A9F6-394C-0C61-2F75-91BEDE09C040";
	setAttr ".i2" 0.121;
createNode plusMinusAverage -n "MaterialLemonSherbetCap";
	rename -uid "B115FE53-7B42-BECD-B923-758664160B6A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLemonSherbetCap0";
	rename -uid "48D21F33-A44D-BFFF-4706-049F798FA3F5";
	setAttr ".i2" 0.66;
createNode multDL -n "MaterialLemonSherbetCap1";
	rename -uid "47A1BC23-044C-36C1-2536-97BFF7847BA9";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialLemonSherbetCap2";
	rename -uid "457417FA-CE43-B43C-D458-4D8B9765065C";
	setAttr ".i2" 0.08;
createNode multDL -n "MaterialLemonSherbetIndividualBubbles";
	rename -uid "BA3911B9-034D-28CC-D210-B7B2ECFFFE3E";
createNode plusMinusAverage -n "MaterialLemonSherbetGas";
	rename -uid "0984560B-9B43-BF17-8D01-E7A3AF13AF10";
	setAttr -s 4 ".i1[3]"  0.106;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLemonSherbetGas0";
	rename -uid "9BA87E3D-F54F-509E-8987-62AC57F0D169";
	setAttr ".i2" 0.621;
createNode multDL -n "MaterialLemonSherbetGas1";
	rename -uid "760E920F-5043-EEB0-D202-4883C89B73D7";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialLemonSherbetGas2";
	rename -uid "3EA66958-2446-B199-0768-48A85EB4B902";
	setAttr ".i2" -0.078;
createNode plusMinusAverage -n "MaterialLemonSherbetInterrupted";
	rename -uid "20D2F4C7-8945-D0FA-743D-CCAEBFCA9DAD";
	setAttr -s 4 ".i1[3]"  0.13600001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLemonSherbetInterrupted0";
	rename -uid "4E46FB64-5244-0823-9D6A-18B6B09299E5";
	setAttr ".i2" 0.756;
createNode multDL -n "MaterialLemonSherbetInterrupted1";
	rename -uid "531AD22D-3547-B938-DD54-F8AA8F96F6DE";
	setAttr ".i2" -0.107;
createNode multDL -n "MaterialLemonSherbetInterrupted2";
	rename -uid "EBD47210-784C-6765-6A99-D9A1521AFB9A";
	setAttr ".i2" 0.076;
createNode plusMinusAverage -n "MaterialLemonSherbetBurst";
	rename -uid "FDBA5A3F-F74F-B4F0-F372-3F834A54A1BC";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLemonSherbetBurst0";
	rename -uid "121B7C48-EC4E-2176-9A66-E18A8C2F1F11";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialLemonSherbetBurst1";
	rename -uid "F8C68631-C24C-B3D6-4FAE-7E9B63D124F1";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialLemonSherbetBurst2";
	rename -uid "E0B801C4-6544-5DA6-1E54-1BB948C0ED19";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialLemonSherbetBurst3";
	rename -uid "2651568D-0646-2E0D-9E4B-13A0428D21D6";
	setAttr ".i2" 0.32;
createNode ramp -n "MaterialLemonSherbetBody";
	rename -uid "358C7E8A-5042-1F91-BFEC-A995A3E074A1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.5430969 0.43325049 0.19691749 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.76691616 0.64811236 0.30104893 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.89073414 0.77280134 0.41372192 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.90466118 0.79910272 0.46778381 ;
createNode ramp -n "MaterialLemonSherbetFinish";
	rename -uid "9CD0F603-5442-D580-E74E-93B5B0D0D640";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.198 0.198 0.198 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.041999999 0.041999999 0.041999999 ;
createNode ramp -n "MaterialLemonSherbetFieldSection";
	rename -uid "23FA8D09-724C-3E9E-B0DB-19B359E0434B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialLemonSherbet";
	rename -uid "0965D245-BB48-4EB3-F117-729693226784";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 3.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 16 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.37 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3509999513626099;
	setAttr ".transmission" 0.8529999852180481;
	setAttr ".transmission_depth" 4;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [5.4, 7.4, 3.2], \"composition\": \"Water + citrus syrup + gas\", \"depthCm\": 3.2, \"digest\": \"fd7666df44996209e26cd27c74120ebe505ecc00852a23fa88f3aad71a9e81ed\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.16, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 7.4, \"high\": 0.198, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.351, \"key\": \"LemonSherbet\", \"largeMm\": 16.0, \"liquid\": true, \"loading\": 0.48, \"low\": 0.042, \"midMm\": 1.37, \"name\": \"Sherbet, aerated portion\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"citrus syrup\", \"gas\"], \"phase\": \"liquid\", \"placement\": \"Tall fluted glasses, short service\", \"process\": \"sparkle\", \"settings\": {\"contrast\": 0.63, \"referenceDepthCm\": 4.0, \"scatter\": 0.135, \"transmission\": 0.853}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 1.64, \"structure\": \"Fine clusters with thin translucent rims\", \"tones\": [\"957821\", \"c4ac39\", \"ead26c\", \"f4e7b6\"], \"uuid\": \"7cbc24e6-790e-5df4-b149-1868324a621a\", \"widthCm\": 5.4}");
createNode ramp -n "MaterialLemonSherbetCloudiness";
	rename -uid "52F42626-4740-9418-EDF3-85BBA9E4AEE9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.067500003 0.067500003 0.067500003 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.11107608 0.087004758 0.020244572 ;
createNode shadingEngine -n "MaterialLemonSherbetCasting";
	rename -uid "6EF23E15-3143-203E-40A5-6AA6C2DD0361";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "D19E0D03-0543-5D91-6FDE-E2A176A302F2";
createNode polyCube -n "polyCube4";
	rename -uid "C45B1EDE-5E44-0B0E-BF44-E5A59DB140EE";
	setAttr ".w" 5.4;
	setAttr ".h" 3.2;
	setAttr ".d" 7.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel4";
	rename -uid "A6887800-3348-483D-AB03-FAA6671DF822";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialLemonSherbetRead";
	rename -uid "2FB9CFE5-4245-ECAB-9942-719A8452F241";
	setAttr ".i1" -type "float3" 0.1476624 0.19168209 1 ;
createNode ramp -n "MaterialElderCupTransverse";
	rename -uid "0C2FAB2D-7349-3C9D-5DCE-1DB37AE79CC0";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialElderCupTransverseFrame";
	rename -uid "E1F559FB-8346-BBDC-B561-E1A228FDAB46";
createNode ramp -n "MaterialElderCupUpward";
	rename -uid "5EBCF337-2C4C-F913-5402-BE9D46ED3028";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialElderCupUpwardFrame";
	rename -uid "CFF5C0A2-F140-A535-F6C9-C5A39D8AED12";
createNode noise -n "MaterialElderCupStrata";
	rename -uid "0457F0DD-C042-A3B7-D360-3B936851103D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialElderCupStrataMatrix";
	rename -uid "F2078BCA-9A4F-D3C2-A9F1-169078987828";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.47399902 0.80871582 ;
createNode noise -n "MaterialElderCupTurbidity";
	rename -uid "6F0793CE-734B-8FE0-8634-658D5230DCF4";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialElderCupTurbidityMatrix";
	rename -uid "4BF31B3F-EA48-89CD-A620-EFA6AA94496C";
	setAttr ".re" -type "float2" 27 16 ;
	setAttr ".of" -type "float2" 0.83357239 0.78791809 ;
createNode noise -n "MaterialElderCupFine";
	rename -uid "9FC55543-5A43-3132-E2A0-1DBAB7F6A7EB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialElderCupFineMatrix";
	rename -uid "4F98EA19-DD47-8B8F-46E9-BF8CF3FA9538";
	setAttr ".re" -type "float2" 189 169 ;
	setAttr ".of" -type "float2" 0.075805664 0.64859009 ;
createNode noise -n "MaterialElderCupInterfaces";
	rename -uid "F079E5F1-964C-FB8C-2539-0584DD00BC53";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.17000000178813934;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialElderCupInterfacesMatrix";
	rename -uid "4F24443E-9347-AB7E-DDB8-CE912A8C50AA";
	setAttr ".re" -type "float2" 52 47 ;
	setAttr ".of" -type "float2" 0.43571472 0.93910217 ;
createNode ramp -n "MaterialElderCupSection";
	rename -uid "338CCC9C-E14E-0B50-974B-D9981D609DB6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialElderCupUpper";
	rename -uid "8768E853-9745-B3C2-3431-478CBD7311A8";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialElderCupLower";
	rename -uid "81A5820A-B94C-E89B-FE08-5CB862D9F5D1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialElderCupEnclosedRim";
	rename -uid "F649B6AB-4541-22C2-A1BF-A98A87E9A642";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialElderCupInclusion";
	rename -uid "81560B1F-984E-66C9-FDE6-618062D3EA0A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialElderCupSolution";
	rename -uid "92DD9667-B941-6AF0-98AA-58B4E2DB741A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialElderCupSolution0";
	rename -uid "9F717D0B-4C47-91E5-D7E8-8A802FAFBD99";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialElderCupSolution1";
	rename -uid "7183A870-9D48-EB6D-B767-DA83C58D87CF";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialElderCupSolution2";
	rename -uid "CA22B2B5-E24D-DFFB-D7D9-EB9DA4EAD218";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialElderCupSolution3";
	rename -uid "1F7C4401-AC41-1CA8-56D3-0F9F7A49293B";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialElderCupDepth";
	rename -uid "E1EE4780-8549-13A8-39CC-E1B60C200866";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialElderCupDepth0";
	rename -uid "6EC85080-D043-2263-C017-DE99E48469E0";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialElderCupDepth1";
	rename -uid "5809D236-B84E-4082-47F6-39AF2873AAC6";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialElderCupDepth2";
	rename -uid "4CF66F28-A544-DCCB-8932-1495A9D51DB1";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialElderCupWisps";
	rename -uid "062B150D-4F44-9337-1603-989D48E20A39";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialElderCupWispsMatrix";
	rename -uid "1EAF3C2B-DB40-BB19-F1FD-2DA6E1F15351";
	setAttr ".re" -type "float2" 52 21 ;
	setAttr ".of" -type "float2" 0.2674408 0.14859009 ;
createNode plusMinusAverage -n "MaterialElderCupInfusion";
	rename -uid "8012607A-0E45-8ADD-7C88-08B3C97901E1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialElderCupInfusion0";
	rename -uid "1CDDB4E7-0844-D562-A6AC-1D801125E6AF";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialElderCupInfusion1";
	rename -uid "125FEA5E-9748-FAC1-9C0A-7D88F4BF0033";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialElderCupInfusion2";
	rename -uid "D4F3EEEE-384C-D265-4D80-288B9BED7EB5";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialElderCupPigment";
	rename -uid "844A1F66-7146-99C9-8AEF-5786DBAA48EB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialElderCupPigment0";
	rename -uid "9D5D4CED-134C-BEE3-E5B7-72B41043FF90";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialElderCupPigment1";
	rename -uid "DD97FB1F-7541-5332-E2D7-20B99705E723";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialElderCupPigment2";
	rename -uid "E00E1A6C-AB44-BB75-AA87-3BB206352219";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialElderCupLens";
	rename -uid "B3EF62CC-2C47-8D6D-3F2D-E5A1FDDDCD6C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialElderCupLens0";
	rename -uid "2DA1A563-2C4C-FE34-ED80-709B51D3D25D";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialElderCupLens1";
	rename -uid "0B0A047B-BC40-73A4-9052-E9A5888E88C8";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialElderCupBalm";
	rename -uid "A53EF8EB-EE44-CF5E-9688-05A0807D2566";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialElderCupBalm0";
	rename -uid "AA204F7E-D141-342F-1A06-C183F09C474E";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialElderCupBalm1";
	rename -uid "1F01B62B-5F4F-0C52-FD9C-49B5D7E359EB";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialElderCupBalm2";
	rename -uid "04240C6A-1C45-8BAE-3A72-E2A2C1A70215";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialElderCupBalm3";
	rename -uid "6A2C4E51-764D-F61F-FF1A-44B218C44714";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialElderCupBody";
	rename -uid "578D493E-9146-B4C0-604B-F291E513CBA2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.12828732 0.021306705 0.021058813 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.22308002 0.03529292 0.036179598 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.32166296 0.051167272 0.048115466 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.35153261 0.05780543 0.051269457 ;
createNode ramp -n "MaterialElderCupFinish";
	rename -uid "46C1A6EC-3043-6F26-A6C3-068540C59969";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.101 0.101 0.101 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
createNode ramp -n "MaterialElderCupFieldSection";
	rename -uid "1B3319A7-E24B-FA59-9266-069E0BC7AE5E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialElderCup";
	rename -uid "449AD3C8-DF4B-86D0-291D-3B9E7356E8A6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 3.55 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 24 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.31 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.12 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3500000238418579;
	setAttr ".transmission" 0.79600000381469727;
	setAttr ".transmission_depth" 2.3;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [6.8, 7.0, 3.55], \"composition\": \"Water + ethanol + elderberry extract + spice\", \"depthCm\": 3.55, \"digest\": \"ebcfe4d0905abd42772e1d5bfa96914e75a3d6184c42a4f94cc598e151281721\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.12, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 7.0, \"high\": 0.15, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.35, \"key\": \"ElderCup\", \"largeMm\": 24.0, \"liquid\": true, \"loading\": 0.17, \"low\": 0.052, \"midMm\": 1.31, \"name\": \"Hot elder wine\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"elderberry extract\", \"spice\"], \"phase\": \"liquid\", \"placement\": \"Serving mug at winter stall\", \"process\": \"extract\", \"settings\": {\"contrast\": 0.69, \"referenceDepthCm\": 2.3, \"scatter\": 0.067, \"transmission\": 0.796}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 2.5, \"structure\": \"Fine sinking solids in transparent red body\", \"tones\": [\"1b0710\", \"401022\", \"792934\", \"a04440\"], \"uuid\": \"a974b883-286e-53ae-bcbe-91b642d4b34c\", \"widthCm\": 6.8}");
createNode ramp -n "MaterialElderCupCloudiness";
	rename -uid "76C09572-0D41-52C0-AE17-FDBB86E24391";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0134 0.0134 0.0134 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.033500001 0.033500001 0.033500001 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.012810512 0.0014856503 0.002300767 ;
createNode shadingEngine -n "MaterialElderCupCasting";
	rename -uid "19BC32D6-1D4D-E219-1A42-33B69FAF4748";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "9E1A1D65-ED4F-A32C-6B15-D785F41D11C2";
createNode polyCube -n "polyCube5";
	rename -uid "333CDD06-6F47-ABE8-0AE5-DDBA29AB3FE3";
	setAttr ".w" 6.8;
	setAttr ".h" 3.55;
	setAttr ".d" 7;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel5";
	rename -uid "3E32B7E5-8F46-07A0-6AFC-E2BEA45EE3B7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialElderCupRead";
	rename -uid "B0EF4EB4-924A-6CC6-5BE1-ECB9EAC22D21";
	setAttr ".i1" -type "float3" 0.11045713 0.092702672 1 ;
createNode ramp -n "MaterialSaloopCupTransverse";
	rename -uid "BA082C82-244A-D6C9-7447-7993320A40A0";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSaloopCupTransverseFrame";
	rename -uid "B7E02139-184C-E069-9BFF-EABDE485E2F4";
createNode ramp -n "MaterialSaloopCupUpward";
	rename -uid "E472BDE9-3940-2489-D4D4-4DBBBAE2B4B1";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSaloopCupUpwardFrame";
	rename -uid "7CC4966F-E240-1FAA-229F-C592020E2081";
createNode noise -n "MaterialSaloopCupStrata";
	rename -uid "45E2A398-364C-3A54-50C3-4AA1C1DDBC1D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSaloopCupStrataMatrix";
	rename -uid "26C38662-AD4D-E085-1D71-C9AC77C6208D";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.95330811 0.10832214 ;
createNode noise -n "MaterialSaloopCupTurbidity";
	rename -uid "AA19E2F3-0F41-A941-6F7B-B59D739F636A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSaloopCupTurbidityMatrix";
	rename -uid "15B927D6-854A-6B72-6E06-B6A643F57514";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.34346008 0.49324036 ;
createNode noise -n "MaterialSaloopCupFine";
	rename -uid "EAF67A4F-6C4A-E879-2C4B-D6A0132DC9FD";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSaloopCupFineMatrix";
	rename -uid "6C1CA5A7-C64F-3420-04C6-ABA66F8E5000";
	setAttr ".re" -type "float2" 383 295 ;
	setAttr ".of" -type "float2" 0.36384583 0.46290588 ;
createNode noise -n "MaterialSaloopCupInterfaces";
	rename -uid "D62C48B3-D541-4D3A-2758-3F88D83CA62C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.55000001192092896;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSaloopCupInterfacesMatrix";
	rename -uid "A979E6F3-4842-024E-D808-E7BC6ECE5716";
	setAttr ".re" -type "float2" 19 15 ;
	setAttr ".of" -type "float2" 0.57853699 0.077102661 ;
createNode ramp -n "MaterialSaloopCupSection";
	rename -uid "EFA103EB-744B-5B05-47FE-6DBF043DEA7A";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialSaloopCupUpper";
	rename -uid "F00D1A07-124E-E9B5-F171-86B60F9F8146";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialSaloopCupLower";
	rename -uid "52EB84DC-3841-F6D1-8619-4CA80EBF9A8E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialSaloopCupEnclosedRim";
	rename -uid "D74CFBB3-2340-A59D-14BF-9996FB85CD01";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialSaloopCupInclusion";
	rename -uid "705F2E2F-5B43-84DD-C05C-3DADF359C2DB";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialSaloopCupSolution";
	rename -uid "47999F1F-BC43-C2F7-B029-44BD91426282";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSaloopCupSolution0";
	rename -uid "BBF7A2D9-9A4A-2C6D-C57C-118309FFDFB2";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialSaloopCupSolution1";
	rename -uid "117306AC-954D-2259-9CF2-B58F309BA135";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSaloopCupSolution2";
	rename -uid "74A6AA2B-404C-3EAB-2477-16AC83947B2D";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialSaloopCupSolution3";
	rename -uid "40E61208-6D43-9C70-632C-188CB8B98D81";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialSaloopCupDepth";
	rename -uid "6D0F007F-F74F-B331-470C-AB9B7E6184E5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSaloopCupDepth0";
	rename -uid "2AFD85E1-DD43-4F74-E1C1-A68E59D0A1B0";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialSaloopCupDepth1";
	rename -uid "BFCEBE0C-BC4A-7407-94D6-AA9215590EFE";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSaloopCupDepth2";
	rename -uid "ADAEF87A-3342-8409-2CAC-D5B9B60B05A4";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialSaloopCupGlobules";
	rename -uid "816BE85D-9946-6FEE-74BE-A783E7160852";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.55000001192092896;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSaloopCupGlobulesMatrix";
	rename -uid "99128D4E-BD4B-7370-C9EF-E190D8125316";
	setAttr ".re" -type "float2" 137 111 ;
	setAttr ".of" -type "float2" 0.74197388 0.38461304 ;
createNode noise -n "MaterialSaloopCupDispersed";
	rename -uid "278834AB-A94A-2026-AE8B-0A92F90110D8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSaloopCupDispersedMatrix";
	rename -uid "9B608F5E-4442-2974-D757-0291C10E1E15";
	setAttr ".re" -type "float2" 19 5 ;
	setAttr ".of" -type "float2" 0.085708618 0.50030518 ;
createNode plusMinusAverage -n "MaterialSaloopCupUnmixed";
	rename -uid "29FF29BF-E04F-7FB8-017F-87A4C559F948";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSaloopCupUnmixed0";
	rename -uid "0072810C-E349-2A0C-2BF2-4AAFFC6FF4BB";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialSaloopCupUnmixed1";
	rename -uid "062D1678-AD44-FCC3-012E-E7A1378B1DBB";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialSaloopCupUnmixed2";
	rename -uid "FE5CD2AB-F84D-003E-8E08-82906957857D";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialSaloopCupUnmixed3";
	rename -uid "A9040AB7-E84F-94E8-165D-0E94A6B26017";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialSaloopCupContinuous";
	rename -uid "75C82F28-3C44-4DD1-CED1-74A98E188AB0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSaloopCupContinuous0";
	rename -uid "F6DF9FD6-874A-A50E-9528-AEAE4E795059";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSaloopCupContinuous1";
	rename -uid "00758B2A-5A4E-8486-68E3-1AAD0B13346E";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialSaloopCupContinuous2";
	rename -uid "50132F41-1741-2B98-2781-1D9FBB5AA077";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialSaloopCupContinuous3";
	rename -uid "9D2DCE50-F041-10FA-94A8-F69A904C3336";
	setAttr ".i2" 0.2;
createNode ramp -n "MaterialSaloopCupCoils";
	rename -uid "45EC9DD1-E04C-487E-A587-0F87E31D2897";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.27799999713897705;
	setAttr ".cel[1].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[2].ep" 0.34299999475479126;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.44100001454353333;
	setAttr ".cel[3].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[4].ep" 0.58399999141693115;
	setAttr ".cel[4].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode blendColors -n "MaterialSaloopCupMarbling";
	rename -uid "44DC58CB-3A45-0C6F-BA77-DC8121BC1407";
createNode plusMinusAverage -n "MaterialSaloopCupOilAndWater";
	rename -uid "2FEB0F60-6B46-4AA6-EC10-D8B29854B5F7";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSaloopCupOilAndWater0";
	rename -uid "FA1C46FD-4F45-D95E-E634-3C818F1F5A63";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialSaloopCupOilAndWater1";
	rename -uid "DF9586D9-0E46-543A-87EA-DEB8FE904804";
	setAttr ".i2" 0.63;
createNode plusMinusAverage -n "MaterialSaloopCupTurbid";
	rename -uid "99A26729-D04E-3090-C8B3-AE9A34A595F2";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSaloopCupTurbid0";
	rename -uid "CADF42C1-E048-14BE-0DF9-2E91AE8F288D";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialSaloopCupTurbid1";
	rename -uid "0CE4A4F3-014C-7CF6-112C-A2A51A7639C9";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialSaloopCupTurbid2";
	rename -uid "B62F99D9-B94F-B7C3-BAE5-E98FB7F1CFEE";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "MaterialSaloopCupClarity";
	rename -uid "8529E6EC-1247-B5DA-3488-D5A2B6321CCF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSaloopCupClarity0";
	rename -uid "15DD8340-0F4F-740D-41F6-8990310EEC16";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialSaloopCupClarity1";
	rename -uid "FBABCBD1-3C4B-B80A-47CA-1C9423B944D8";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialSaloopCupClarity2";
	rename -uid "58A3291D-FD4D-2810-03A2-65A6389D8732";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSaloopCupClarity3";
	rename -uid "F831F6B0-9D43-5F57-94D3-67A807C8476B";
	setAttr ".i2" 0.16;
createNode ramp -n "MaterialSaloopCupBody";
	rename -uid "E39B7335-3E47-9665-74C4-61AF460F08AA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.20121868 0.11789221 0.060981896 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.47564882 0.27891177 0.13972798 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.66843414 0.43160155 0.22055343 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.72305512 0.48514995 0.26225066 ;
createNode ramp -n "MaterialSaloopCupFinish";
	rename -uid "DA19CABE-B241-A0F8-C626-1D9DB7FABC71";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1715 0.1715 0.1715 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.082999997 0.082999997 0.082999997 ;
createNode ramp -n "MaterialSaloopCupFieldSection";
	rename -uid "19279D6F-584E-E01F-A0AA-249E5B7CF560";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSaloopCup";
	rename -uid "042CF4EC-234D-F875-F7A8-E4A6304DCBD8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 34 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.183 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3600000143051147;
	setAttr ".transmission" 0.49000000953674316;
	setAttr ".transmission_depth" 1.38;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [7.0, 6.2, 4.0], \"composition\": \"Water + herbal extract + milk solids\", \"depthCm\": 4.0, \"digest\": \"0970af60156057aa2e6ba1bbd86aed80f6f0ee06928fd4bc4118bd579fd16480\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.183, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 6.2, \"high\": 0.26, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.36, \"key\": \"SaloopCup\", \"largeMm\": 34.0, \"liquid\": true, \"loading\": 0.55, \"low\": 0.083, \"midMm\": 3.6, \"name\": \"Saloop, spiced infusion\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"herbal extract\", \"milk solids\"], \"phase\": \"liquid\", \"placement\": \"Open cup below rim\", \"process\": \"marble\", \"settings\": {\"contrast\": 0.83, \"referenceDepthCm\": 1.38, \"scatter\": 0.433, \"transmission\": 0.49}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 3.45, \"structure\": \"Soft drifting cream with bark fines\", \"tones\": [\"462614\", \"87522b\", \"b8884e\", \"ddb98c\"], \"uuid\": \"ec774579-55fd-5e4d-bf33-0f8a3f1fd024\", \"widthCm\": 7.0}");
createNode ramp -n "MaterialSaloopCupCloudiness";
	rename -uid "50A68868-5A46-6EE9-91CD-19ADCB75B767";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.086599998 0.086599998 0.086599998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.2165 0.2165 0.2165 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.20754564 0.10660517 0.032988269 ;
createNode shadingEngine -n "MaterialSaloopCupCasting";
	rename -uid "49E77B20-AD45-6BDB-4DEF-DA9BD16998F5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "5DC3C198-8142-BF96-66A1-9DB93CC5FF20";
createNode polyCube -n "polyCube6";
	rename -uid "5E91FB9D-B744-4BD3-F5AA-339704405128";
	setAttr ".w" 7;
	setAttr ".h" 4;
	setAttr ".d" 6.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel6";
	rename -uid "8FA23CB1-FB46-8368-B63B-20A58C521CAC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSaloopCupRead";
	rename -uid "6772EF35-0B46-FC69-F255-CF9EFA1C7E2D";
	setAttr ".i1" -type "float3" 0.092709847 0.14891315 1 ;
createNode ramp -n "MaterialSodaBottleTransverse";
	rename -uid "7F559FD5-5446-08A5-C586-8C96ACEDF833";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSodaBottleTransverseFrame";
	rename -uid "1A457629-374D-3CA9-512B-57A0A5A3231A";
createNode ramp -n "MaterialSodaBottleUpward";
	rename -uid "BC933555-CF41-ABE1-ABED-09812B418622";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSodaBottleUpwardFrame";
	rename -uid "86EB9586-4145-2628-7472-B6B0A559E42A";
createNode noise -n "MaterialSodaBottleStrata";
	rename -uid "CC1D0B11-E743-34B0-DDDF-829D2DB172E3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSodaBottleStrataMatrix";
	rename -uid "1205F402-3746-38CF-D73E-BEAD522779B3";
	setAttr ".of" -type "float2" 0.18618774 0.97521973 ;
createNode noise -n "MaterialSodaBottleTurbidity";
	rename -uid "BA0C9045-8E4C-5C88-3452-7D8E375CEDD6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSodaBottleTurbidityMatrix";
	rename -uid "8ECCBD85-BA41-3C24-1CE8-4294786D1B70";
	setAttr ".re" -type "float2" 9 14 ;
	setAttr ".of" -type "float2" 0.17124939 0.27249146 ;
createNode noise -n "MaterialSodaBottleFine";
	rename -uid "A5FE4047-1744-61D8-FD57-78B665C0BF28";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSodaBottleFineMatrix";
	rename -uid "98471CB2-3A44-838F-2E5E-B69D654B6EA4";
	setAttr ".re" -type "float2" 373 1036 ;
	setAttr ".of" -type "float2" 0.80093384 0.023651123 ;
createNode noise -n "MaterialSodaBottleInterfaces";
	rename -uid "6CE99D65-5543-643F-5CDF-A6BF7101152C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.20999999344348907;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSodaBottleInterfacesMatrix";
	rename -uid "E8E258F9-504C-932E-DAAF-05A61D8633C5";
	setAttr ".re" -type "float2" 34 95 ;
	setAttr ".of" -type "float2" 0.79231262 0.83413696 ;
createNode ramp -n "MaterialSodaBottleSection";
	rename -uid "74EF91A7-8247-26F9-BA91-22B76A5807E2";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialSodaBottleUpper";
	rename -uid "9AB58077-0E4C-432F-BEB5-CE879D028D9E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialSodaBottleLower";
	rename -uid "1FBF6413-0C46-D64D-EEDF-5D896B43B66F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialSodaBottleEnclosedRim";
	rename -uid "AB1774D6-5F4F-033D-12AB-57B1C680AE95";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialSodaBottleInclusion";
	rename -uid "45613E1B-6344-38C6-8BA4-9DA7F6074300";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialSodaBottleSolution";
	rename -uid "67CAD5E8-CB47-A255-78BD-4CAB2BA2DBDD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSodaBottleSolution0";
	rename -uid "C228E289-1A4A-B377-8400-3D9F22901502";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialSodaBottleSolution1";
	rename -uid "B57423A6-2445-398C-E5BD-9EBF172AB71F";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSodaBottleSolution2";
	rename -uid "306BC91B-B94B-47FF-3914-BA89FF01A15D";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialSodaBottleSolution3";
	rename -uid "97D02F66-8D4B-4179-421E-E88FE97B3463";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialSodaBottleDepth";
	rename -uid "1F1F4503-7F41-F12D-3BE8-9E9A0E29B302";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSodaBottleDepth0";
	rename -uid "2A7A052A-2C49-8790-3E43-E49D0568FDFE";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialSodaBottleDepth1";
	rename -uid "607A8015-1E43-6206-8CEC-64A9432590B8";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSodaBottleDepth2";
	rename -uid "578CA159-0D41-15F5-F60F-5AB251EC2676";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialSodaBottleBubbles";
	rename -uid "B4AE3B62-B849-3772-09B2-AD8D0484B133";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSodaBottleBubblesMatrix";
	rename -uid "404E7EC2-6048-E654-ADD4-70A8DFE71255";
	setAttr ".re" -type "float2" 59 181 ;
	setAttr ".of" -type "float2" 0.40107727 0.13691711 ;
createNode ramp -n "MaterialSodaBottleLamella";
	rename -uid "C96E23C0-EE49-2914-E381-07824FE659B9";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialSodaBottleCrown";
	rename -uid "C11E329F-0F49-F478-7DF8-ECB4735DA1D8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSodaBottleCrown0";
	rename -uid "FE8E96A6-544C-96A7-E3C6-3288D2B1207E";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialSodaBottleCrown1";
	rename -uid "2482240C-3C4F-2065-7784-48BFD9D235D5";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialSodaBottleCrown2";
	rename -uid "E52C8D48-794F-8810-BEE4-F7824EB7693A";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialSodaBottleCrown3";
	rename -uid "AF96C452-004E-D035-8878-90918269782F";
	setAttr ".i2" 0.121;
createNode plusMinusAverage -n "MaterialSodaBottleCap";
	rename -uid "B1D86234-9646-D5C4-7EFA-0ABE1D42AC42";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSodaBottleCap0";
	rename -uid "E3831D4F-7346-9D3D-36EA-60831C70230D";
	setAttr ".i2" 0.66;
createNode multDL -n "MaterialSodaBottleCap1";
	rename -uid "CFE99DD7-4F4F-4E08-4DB4-4092EA1038F0";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialSodaBottleCap2";
	rename -uid "72FC23C9-3B40-F69E-F093-55B1E1D6B72F";
	setAttr ".i2" 0.08;
createNode multDL -n "MaterialSodaBottleIndividualBubbles";
	rename -uid "37AF62AB-3249-E251-1B23-858B8FAE5F2D";
createNode plusMinusAverage -n "MaterialSodaBottleGas";
	rename -uid "30E2CEB9-8441-3628-8B07-E6A35FB0702B";
	setAttr -s 4 ".i1[3]"  0.106;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSodaBottleGas0";
	rename -uid "F2EC8058-DE48-1B0D-51C7-428D820202DE";
	setAttr ".i2" 0.621;
createNode multDL -n "MaterialSodaBottleGas1";
	rename -uid "D0F541E5-024E-673F-7D69-E1995FC58368";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSodaBottleGas2";
	rename -uid "2CC44A14-3B46-1708-710B-A5AA8CA053F4";
	setAttr ".i2" -0.078;
createNode plusMinusAverage -n "MaterialSodaBottleInterrupted";
	rename -uid "D21D69EB-C74B-4627-D1B7-BF9840CC7C38";
	setAttr -s 4 ".i1[3]"  0.13600001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSodaBottleInterrupted0";
	rename -uid "280A9E37-934F-1012-1864-71925ED4C2FF";
	setAttr ".i2" 0.756;
createNode multDL -n "MaterialSodaBottleInterrupted1";
	rename -uid "A8E51050-3B4D-F5D2-5928-F4BBE54584B1";
	setAttr ".i2" -0.107;
createNode multDL -n "MaterialSodaBottleInterrupted2";
	rename -uid "5036DFFA-2646-496E-B4A4-98A97D4EC4D3";
	setAttr ".i2" 0.076;
createNode plusMinusAverage -n "MaterialSodaBottleBurst";
	rename -uid "705E397E-0C41-4BBC-E2C9-01A3991A6510";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSodaBottleBurst0";
	rename -uid "37A3455F-754E-76B3-41CF-82952486CFEB";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialSodaBottleBurst1";
	rename -uid "14FF5C93-B24E-3622-724F-A2B1B5DC628D";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSodaBottleBurst2";
	rename -uid "E1700AF1-EE4E-4A32-42E3-648C6125CF41";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialSodaBottleBurst3";
	rename -uid "FDB3521D-E34B-F24E-D5C3-48B4F3982760";
	setAttr ".i2" 0.32;
createNode ramp -n "MaterialSodaBottleBody";
	rename -uid "95542B9C-F942-62B1-8325-3A8DE81D14F2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.59480512 0.67093825 0.62486303 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.77474022 0.85300887 0.80961812 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.86818063 0.9267388 0.90035403 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.89626938 0.94730651 0.93011087 ;
createNode ramp -n "MaterialSodaBottleFinish";
	rename -uid "35E796CC-6547-B850-F255-269524515A1D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.13600001 0.13600001 0.13600001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.083999999 0.083999999 0.083999999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.032000002 0.032000002 0.032000002 ;
createNode ramp -n "MaterialSodaBottleFieldSection";
	rename -uid "5B9B45A6-BA40-1FDD-1AE1-169A873F6BC9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSodaBottle";
	rename -uid "9217BA11-5147-FDAD-F507-2DA10538B6B5";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 2.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 33 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.21 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.11 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3359999656677246;
	setAttr ".transmission" 0.98100000619888306;
	setAttr ".transmission_depth" 8;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [4.1, 13.1, 2.8], \"composition\": \"Water + dissolved mineral salts + carbon dioxide inclusions\", \"depthCm\": 2.8, \"digest\": \"a81c0f182b6c7dd7b4d24d7655927e7f81da55e9de5926aff4fd72d47bfde955\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.11, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 13.1, \"high\": 0.136, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.336, \"key\": \"SodaBottle\", \"largeMm\": 33.0, \"liquid\": true, \"loading\": 0.21, \"low\": 0.032, \"midMm\": 1.21, \"name\": \"Soda water, disturbed\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"dissolved mineral salts\", \"carbon dioxide inclusions\"], \"phase\": \"liquid\", \"placement\": \"Side of sealed bottle after handling\", \"process\": \"sparkle\", \"settings\": {\"contrast\": 0.514, \"referenceDepthCm\": 8.0, \"scatter\": 0.035, \"transmission\": 0.981}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 2.87, \"structure\": \"Clear column with isolated gas lenses\", \"tones\": [\"90a696\", \"bed3c4\", \"d9e7dc\", \"f3f9f7\"], \"uuid\": \"24cce538-eaaa-5cc9-9d81-774451f78a99\", \"widthCm\": 4.1}");
createNode ramp -n "MaterialSodaBottleCloudiness";
	rename -uid "3CD98C33-0942-E18B-FFE9-F1AEAB2872A1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0070000002 0.0070000002 0.0070000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.0175 0.0175 0.0175 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.024285512 0.027968597 0.025049273 ;
createNode shadingEngine -n "MaterialSodaBottleCasting";
	rename -uid "ECC0DC24-1A40-48B4-B609-D2BEE9CD3874";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "D5EEF9C2-4643-E994-F3C3-99BAC335B6D4";
createNode polyCube -n "polyCube7";
	rename -uid "21B0B8DB-CF46-0FB3-407A-0FA16EBC34CF";
	setAttr ".w" 4.1;
	setAttr ".h" 2.8;
	setAttr ".d" 13.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel7";
	rename -uid "B761C9DC-2842-7EC1-35F1-539385A23DBE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSodaBottleRead";
	rename -uid "1B6E5518-7D42-34E1-BF9D-FDB4675E9B62";
	setAttr ".i1" -type "float3" 0.18568212 0.097264215 1 ;
createNode ramp -n "MaterialOrgeatTransverse";
	rename -uid "09238B9F-FC4C-8548-8C24-41AE0C21210F";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialOrgeatTransverseFrame";
	rename -uid "8A5C7395-3641-FC52-3C32-AB85BE82C4E8";
createNode ramp -n "MaterialOrgeatUpward";
	rename -uid "87155F53-2945-1003-8C67-4492B487E416";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialOrgeatUpwardFrame";
	rename -uid "25306D83-404A-2CF9-8C81-1B99052611AD";
createNode noise -n "MaterialOrgeatStrata";
	rename -uid "54A287FE-F54C-40D9-CB55-5A9E64708321";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialOrgeatStrataMatrix";
	rename -uid "824D0F19-6548-8180-6AE3-DEAD608A3D99";
	setAttr ".of" -type "float2" 0.26055908 0.14875793 ;
createNode noise -n "MaterialOrgeatTurbidity";
	rename -uid "0BDEACAA-5243-20A2-BDE3-A4964EE43C7B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialOrgeatTurbidityMatrix";
	rename -uid "302B08D8-384C-2196-4394-4499E438BB0C";
	setAttr ".re" -type "float2" 17 18 ;
	setAttr ".of" -type "float2" 0.49867249 0.21473694 ;
createNode noise -n "MaterialOrgeatFine";
	rename -uid "5C9B1A25-4E49-8F87-C31A-CABFB97B9113";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialOrgeatFineMatrix";
	rename -uid "737E3302-534E-FFCC-288E-8FA5250D56CA";
	setAttr ".re" -type "float2" 346 319 ;
	setAttr ".of" -type "float2" 0.65779114 0.53782654 ;
createNode noise -n "MaterialOrgeatInterfaces";
	rename -uid "6618338C-934F-C90C-180F-23BD65BD6A48";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialOrgeatInterfacesMatrix";
	rename -uid "398EBC61-0943-AD3C-656F-C781CA84213D";
	setAttr ".re" -type "float2" 33 31 ;
	setAttr ".of" -type "float2" 0.67861938 0.3838501 ;
createNode ramp -n "MaterialOrgeatSection";
	rename -uid "C90051AD-AD4D-770F-BD95-C3A985090780";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialOrgeatUpper";
	rename -uid "86D0DE3E-E942-CE1C-F529-75BB146B8D80";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialOrgeatLower";
	rename -uid "6D44F11E-6E4D-6BF3-9A72-0291EA109009";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialOrgeatEnclosedRim";
	rename -uid "4EB184DB-6C47-C415-BA57-9C8D57ACACE8";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialOrgeatInclusion";
	rename -uid "9EDC571B-1143-96B0-288B-B69A58C7A5C6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialOrgeatSolution";
	rename -uid "A9FD0C53-2D4E-DE48-C691-AF897B63B4F2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialOrgeatSolution0";
	rename -uid "46159590-BF49-94E0-1E65-F2B7E2C98767";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialOrgeatSolution1";
	rename -uid "864EA8CC-2C46-1232-1789-C492C8F075EC";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialOrgeatSolution2";
	rename -uid "ED119E0F-A849-398F-4FE5-178718606910";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialOrgeatSolution3";
	rename -uid "403535F3-C347-1AB6-310C-5299811536ED";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialOrgeatDepth";
	rename -uid "2BB33911-244D-73D6-68CC-9BA12A9C3BC1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialOrgeatDepth0";
	rename -uid "A144B71D-6E48-8DD7-5004-8184041418B3";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialOrgeatDepth1";
	rename -uid "29CBF70A-2849-6970-000A-28BB18F4F9BC";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialOrgeatDepth2";
	rename -uid "D7EDC865-F145-9733-DBCC-46BEE5D1B03E";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialOrgeatGlobules";
	rename -uid "9A424A70-7647-B24C-6806-C2A6531F131B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 4;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialOrgeatGlobulesMatrix";
	rename -uid "411DC388-6148-80BA-5B2A-65AA396261D7";
	setAttr ".re" -type "float2" 31 30 ;
	setAttr ".of" -type "float2" 0.6966095 0.42346191 ;
createNode noise -n "MaterialOrgeatDispersed";
	rename -uid "91B910E7-2C43-F0B0-E350-228087675FA6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialOrgeatDispersedMatrix";
	rename -uid "50163ABB-8D49-FC8A-1143-BF8AB5893285";
	setAttr ".re" -type "float2" 33 25 ;
	setAttr ".of" -type "float2" 0.24104309 0.78381348 ;
createNode plusMinusAverage -n "MaterialOrgeatUnmixed";
	rename -uid "BBB0DD31-3840-A5D5-5843-F7A3D224218D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialOrgeatUnmixed0";
	rename -uid "47C2E9DB-9544-4574-C52A-AA8FBB2F758F";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialOrgeatUnmixed1";
	rename -uid "5EFCAA29-4942-A788-49AA-C396C2658842";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialOrgeatUnmixed2";
	rename -uid "8F5A8E5F-4D4A-6C99-087B-56A3CA4654ED";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialOrgeatUnmixed3";
	rename -uid "913201F9-F540-46A0-0210-DAB784CA82EF";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialOrgeatContinuous";
	rename -uid "F0206720-BE4A-A6FB-005B-86B69C4E44F5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialOrgeatContinuous0";
	rename -uid "59780CAD-EF47-6F3D-0D25-42974FE6BD50";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialOrgeatContinuous1";
	rename -uid "5871A19A-6C48-4EB1-EAB9-C7A690141226";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialOrgeatContinuous2";
	rename -uid "16ACADC5-974E-8AEE-99C5-EBB3720D5E02";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialOrgeatContinuous3";
	rename -uid "893BD656-D44E-497E-D24A-9DAE41697445";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialOrgeatOilAndWater";
	rename -uid "5683A1C7-8E43-4A8D-E337-B8A74B6C1683";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialOrgeatOilAndWater0";
	rename -uid "83DE32D4-6240-136A-F982-4686CEC98218";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialOrgeatOilAndWater1";
	rename -uid "E5D56D2C-D948-4ADA-9E4B-71B6156F1DB3";
	setAttr ".i2" 0.63;
createNode plusMinusAverage -n "MaterialOrgeatTurbid";
	rename -uid "BDEFB2DB-F145-D94E-4D7C-DFBC921E2341";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialOrgeatTurbid0";
	rename -uid "1BF7DD5D-394A-2130-F1BE-1E89E9DA2B72";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialOrgeatTurbid1";
	rename -uid "97AC676C-9F43-5A1F-8DB7-4ABD997EB36D";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialOrgeatTurbid2";
	rename -uid "470E66A6-6A47-C5B0-FC8A-1E93A2D5C857";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "MaterialOrgeatClarity";
	rename -uid "53454B61-3D45-052D-F064-B5B3FE08B9F0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialOrgeatClarity0";
	rename -uid "1C093143-0C45-76E6-52C7-918CABC464E9";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialOrgeatClarity1";
	rename -uid "A5C63E17-FF4A-C1F2-4C9B-3B981E75D179";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialOrgeatClarity2";
	rename -uid "67D9DC3D-EE44-0EFC-D9DB-32B8603CD63C";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialOrgeatClarity3";
	rename -uid "0DC0BD80-794D-CB0B-3464-AE9B112D07A7";
	setAttr ".i2" 0.16;
createNode ramp -n "MaterialOrgeatBody";
	rename -uid "700FFD3D-8444-B596-E97B-08A64C05D1C3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.49975604 0.42879349 0.30480945 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.75119722 0.66103286 0.49042937 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.8575182 0.7616111 0.57928234 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.8713671 0.78353781 0.61049557 ;
createNode ramp -n "MaterialOrgeatFinish";
	rename -uid "7AAA1CAA-C342-B010-793E-C1AC62A500CF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.24699999 0.24699999 0.24699999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.093000002 0.093000002 0.093000002 ;
createNode ramp -n "MaterialOrgeatFieldSection";
	rename -uid "2BC3A902-2542-0CF5-4B43-0D9A4219409A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialOrgeat";
	rename -uid "D0AB8B14-AF4B-7536-2307-D985A812912C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 5 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 38 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.48 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3669999837875366;
	setAttr ".transmission" 0.2800000011920929;
	setAttr ".transmission_depth" 0.82;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [8.3, 8.8, 5.0], \"composition\": \"Water + almond emulsion + sugar\", \"depthCm\": 5.0, \"digest\": \"6d7d524496408cacf55d3a262e9eafb00118b0a4b05f189cc1bc829466e2fc68\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Street refreshments\", \"fineMm\": 0.24, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 8.8, \"high\": 0.247, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.367, \"key\": \"Orgeat\", \"largeMm\": 38.0, \"liquid\": true, \"loading\": 0.68, \"low\": 0.093, \"midMm\": 2.48, \"name\": \"Almond syrup in water\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"almond emulsion\", \"sugar\"], \"phase\": \"liquid\", \"placement\": \"Milk-glass jug and serving glass\", \"process\": \"cream\", \"settings\": {\"contrast\": 0.584, \"referenceDepthCm\": 0.82, \"scatter\": 0.74, \"transmission\": 0.28}, \"sources\": [\"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\"], \"stretch\": 1.44, \"structure\": \"Creamy pale phase and suspended fat\", \"tones\": [\"7c6a45\", \"c2b290\", \"e5d2ac\", \"f0e5cd\"], \"uuid\": \"32215dae-0b7e-5f49-9d3e-fae1d883112a\", \"widthCm\": 8.3}");
createNode ramp -n "MaterialOrgeatCloudiness";
	rename -uid "0FAA552F-7441-AFEE-2969-9AB70B7CFCBC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.148 0.148 0.148 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.57981795 0.47691497 0.30528152 ;
createNode shadingEngine -n "MaterialOrgeatCasting";
	rename -uid "6E7CE180-8643-8DDF-9575-45995FBF6579";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "C0083C46-B347-D5FE-6D28-EDA376D2298B";
createNode polyCube -n "polyCube8";
	rename -uid "8F6780B7-A247-2116-E527-71B726BDBE29";
	setAttr ".w" 8.3;
	setAttr ".h" 5;
	setAttr ".d" 8.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel8";
	rename -uid "A557D6D1-5B43-3010-9320-EDBE008A0C45";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialOrgeatRead";
	rename -uid "3AA7AF5A-9D42-911F-C277-D6A049C84FA1";
	setAttr ".i1" -type "float3" 0.10136091 0.20283142 1 ;
createNode ramp -n "MaterialDarkPorterTransverse";
	rename -uid "9F6D5514-EA4D-DD1B-ADA4-3DB62CFD7AE5";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDarkPorterTransverseFrame";
	rename -uid "730F6E9C-CD4B-46F6-2D80-968B09EBD3C3";
createNode ramp -n "MaterialDarkPorterUpward";
	rename -uid "2AD2AC56-5541-A40E-E793-C59C889FF98A";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDarkPorterUpwardFrame";
	rename -uid "4A0A91EE-FF4F-8CAA-2ABA-3AA48675C6F9";
createNode noise -n "MaterialDarkPorterStrata";
	rename -uid "349517F2-CF47-D0DC-63CF-C492B936A763";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterStrataMatrix";
	rename -uid "F773181E-5B49-4FBD-7459-9E9BFE05D2FE";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.35362244 0.98097229 ;
createNode noise -n "MaterialDarkPorterTurbidity";
	rename -uid "6ACB7F6F-4F4A-D450-573B-ACBD08560C39";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterTurbidityMatrix";
	rename -uid "A748B5A3-4F4E-577F-5F7C-FB8EE82E0985";
	setAttr ".re" -type "float2" 13 10 ;
	setAttr ".of" -type "float2" 0.28248596 0.70109558 ;
createNode noise -n "MaterialDarkPorterFine";
	rename -uid "BC83BE79-C845-665F-68FF-1BB8A958757E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterFineMatrix";
	rename -uid "FDEC9267-CB4C-78C9-532B-E5B2C8EED176";
	setAttr ".re" -type "float2" 321 404 ;
	setAttr ".of" -type "float2" 0.021575928 0.93319702 ;
createNode noise -n "MaterialDarkPorterInterfaces";
	rename -uid "242AA8E7-FC43-5005-0A22-BAB56BD30870";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDarkPorterInterfacesMatrix";
	rename -uid "1161E3D4-0347-731A-61E0-4FBE0A4A150D";
	setAttr ".re" -type "float2" 24 31 ;
	setAttr ".of" -type "float2" 0.33451843 0.81895447 ;
createNode ramp -n "MaterialDarkPorterSection";
	rename -uid "DB0BD783-CB42-CC34-156E-8A8310C8CC4B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialDarkPorterUpper";
	rename -uid "4CB26150-1D49-EB99-DFD0-D5854DDC7586";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialDarkPorterLower";
	rename -uid "15A85859-8947-E8CE-BEB8-45B66B10967C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialDarkPorterEnclosedRim";
	rename -uid "D520BDDA-D34C-CFC1-1817-8F8482DA11CF";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialDarkPorterInclusion";
	rename -uid "9EA5D9BD-9E4B-2F77-4724-4DBDE6E01D75";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialDarkPorterSolution";
	rename -uid "DA046D48-A34E-EDFF-F827-E6A69A0B4336";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDarkPorterSolution0";
	rename -uid "69353BE1-E244-35F5-B482-038D3E73A114";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialDarkPorterSolution1";
	rename -uid "33E1904E-9F4F-841D-FCB3-EF98F8FD9E8D";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialDarkPorterSolution2";
	rename -uid "FD5FFE7D-1B4C-D28F-184C-CEA1B7FA8A1C";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialDarkPorterSolution3";
	rename -uid "BBBB6F36-BA4A-06F6-2657-5491EB0E61DB";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialDarkPorterDepth";
	rename -uid "4F686790-004C-689C-FD7B-E5A8020DAD02";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDarkPorterDepth0";
	rename -uid "403263B2-DD49-76CD-C314-9F8D9DA3030D";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialDarkPorterDepth1";
	rename -uid "48C3BF1F-2047-485B-0798-87B54183AC14";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialDarkPorterDepth2";
	rename -uid "BB21EFEC-6448-EEEF-2F44-89A02BC23012";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialDarkPorterBubbles";
	rename -uid "B4D539D4-7946-A444-567C-F88761BA2B6A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 4;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDarkPorterBubblesMatrix";
	rename -uid "333DC7BA-D743-EAC6-017E-CA871F9E8197";
	setAttr ".re" -type "float2" 38 53 ;
	setAttr ".of" -type "float2" 0.70185852 0.40161133 ;
createNode ramp -n "MaterialDarkPorterLamella";
	rename -uid "B0D1589A-334B-108B-DA38-6DA4A14369B5";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialDarkPorterCrown";
	rename -uid "73443E19-B047-272E-D981-1081773BC564";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDarkPorterCrown0";
	rename -uid "CEFFCF4C-1F4E-4BF8-462E-E9919FD410A5";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialDarkPorterCrown1";
	rename -uid "EB8E02C5-B24B-800A-0CF4-B5ACEC801FC1";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialDarkPorterCrown2";
	rename -uid "6D9EF19A-3843-3D5C-8A9F-A9A9FC719739";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialDarkPorterCrown3";
	rename -uid "431169C7-4B46-B406-4DE0-229CA3676DF3";
	setAttr ".i2" 0.121;
createNode noise -n "MaterialDarkPorterDrainage";
	rename -uid "A23A7BE3-D04B-C489-17DD-13B710FA9938";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterDrainageMatrix";
	rename -uid "B4590481-264D-F9B6-B628-34AC06856C0E";
	setAttr ".re" -type "float2" 13 15 ;
	setAttr ".of" -type "float2" 0.71105957 0.21473694 ;
createNode noise -n "MaterialDarkPorterHeadMass";
	rename -uid "275226D6-0141-3F74-B4CF-78B8BE14BF24";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterHeadMassMatrix";
	rename -uid "7EE9F99F-EC4E-FA9A-E638-08950E3154C9";
	setAttr ".re" -type "float2" 11 7 ;
	setAttr ".of" -type "float2" 0.65383911 0.32522583 ;
createNode ramp -n "MaterialDarkPorterAtGlass";
	rename -uid "9159C224-674E-BF03-51F7-298753938C76";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.98500001 0.98500001 0.98500001 ;
	setAttr ".cel[1].ep" 0.017999999225139618;
	setAttr ".cel[1].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[2].ep" 0.065999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.046999998 0.046999998 0.046999998 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.014 0.014 0.014 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[5].ep" 0.97399997711181641;
	setAttr ".cel[5].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.991 0.991 0.991 ;
createNode plusMinusAverage -n "MaterialDarkPorterWetLine";
	rename -uid "3E7D671B-294A-2A8F-F238-DB8E3B4D1126";
	setAttr -s 5 ".i1[4]"  0.094400004;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDarkPorterWetLine0";
	rename -uid "92784230-0A41-3967-602B-8BB5B4CF1B84";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialDarkPorterWetLine1";
	rename -uid "D4BAB451-5A4C-5D11-10FD-339A83428AD8";
	setAttr ".i2" 0.008736;
createNode multDL -n "MaterialDarkPorterWetLine2";
	rename -uid "321E1EE4-3B4B-B9FF-AA5E-83B60B3426EB";
	setAttr ".i2" 0.0024640000000000005;
createNode multDL -n "MaterialDarkPorterWetLine3";
	rename -uid "B7EB815F-CF40-CC31-5BCD-7D9154B8968A";
	setAttr ".i2" 0.03323076923076923;
createNode ramp -n "MaterialDarkPorterCrownLine";
	rename -uid "F19B1993-CE4D-4FFF-DC84-BC9D3B19C068";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.70590770244598389;
	setAttr ".cel[1].ec" -type "float3" 0.0040000002 0.0040000002 0.0040000002 ;
	setAttr ".cel[2].ep" 0.71107691526412964;
	setAttr ".cel[2].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[3].ep" 0.7136615514755249;
	setAttr ".cel[3].ec" -type "float3" 0.98199999 0.98199999 0.98199999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode ramp -n "MaterialDarkPorterDrainFront";
	rename -uid "1018B9D4-E74F-B44C-D575-A18547296008";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[1].ep" 0.70849227905273438;
	setAttr ".cel[1].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
	setAttr ".cel[2].ep" 0.735076904296875;
	setAttr ".cel[2].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode ramp -n "MaterialDarkPorterIncompleteHead";
	rename -uid "53736514-7243-A395-B642-54A1AB748144";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.96600002 0.96600002 0.96600002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode plusMinusAverage -n "MaterialDarkPorterCompactness";
	rename -uid "E0DC72E3-404A-C907-F3F6-9291CC8F6B29";
	setAttr -s 2 ".i1[1]"  0.94;
createNode multDL -n "MaterialDarkPorterCompactness0";
	rename -uid "9E336C8B-AC42-FC0B-A819-2D8E6128BF48";
	setAttr ".i2" 0.060000000000000053;
createNode multDL -n "MaterialDarkPorterFront";
	rename -uid "5D710EC6-C44D-CA61-7F04-E4BA30E20C6F";
createNode noise -n "MaterialDarkPorterNewFoam";
	rename -uid "49676DE0-EF4B-6447-D0AC-479D6493D123";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 1;
	setAttr ".d" 0.87999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDarkPorterNewFoamMatrix";
	rename -uid "981F8D74-5B4C-8200-E58A-6C86DB5ACA54";
	setAttr ".re" -type "float2" 429 601 ;
	setAttr ".of" -type "float2" 0.74180603 0.72587585 ;
createNode noise -n "MaterialDarkPorterOpenFoam";
	rename -uid "4EB71CBD-5048-AB1A-7C08-31BF18FE3412";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 2;
	setAttr ".d" 0.97000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDarkPorterOpenFoamMatrix";
	rename -uid "DB691AC1-0742-4A16-8BB5-21AFCE03386B";
	setAttr ".re" -type "float2" 33 52 ;
	setAttr ".of" -type "float2" 0.62545776 0.88336182 ;
createNode blendColors -n "MaterialDarkPorterWalls";
	rename -uid "52207A64-914F-138A-1394-6E840C168EAF";
createNode ramp -n "MaterialDarkPorterValve";
	rename -uid "B9636E1A-AE4D-7BD8-D910-3A86EAF8DB76";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[1].ep" 0.079000003635883331;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.15700000524520874;
	setAttr ".cel[2].ec" -type "float3" 0.995 0.995 0.995 ;
	setAttr ".cel[3].ep" 0.29899999499320984;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.5820000171661377;
	setAttr ".cel[4].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode noise -n "MaterialDarkPorterTails";
	rename -uid "EDE638B8-CD4C-288F-E77A-A9BCE92800A2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDarkPorterTailsMatrix";
	rename -uid "E42B0A0A-B745-0C57-DBC2-96A6EDC38A79";
	setAttr ".re" -type "float2" 11 3 ;
	setAttr ".of" -type "float2" 0.30801392 0.078643799 ;
createNode ramp -n "MaterialDarkPorterScatteredStrings";
	rename -uid "A5246111-3E4E-7AD8-116C-13BC4A5903EA";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.23600000143051147;
	setAttr ".cel[1].ec" -type "float3" 0.021 0.021 0.021 ;
	setAttr ".cel[2].ep" 0.37299999594688416;
	setAttr ".cel[2].ec" -type "float3" 0.085000001 0.085000001 0.085000001 ;
	setAttr ".cel[3].ep" 0.6119999885559082;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99199998 0.99199998 0.99199998 ;
createNode multDL -n "MaterialDarkPorterFreeClusters";
	rename -uid "9DBCBD80-914C-D831-52FB-48ADEA981FDE";
createNode plusMinusAverage -n "MaterialDarkPorterDeepColour";
	rename -uid "595AA766-0C48-87F6-38FB-85B8FA6C333F";
	setAttr -s 4 ".i1[3]"  0.041999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDarkPorterDeepColour0";
	rename -uid "2A1D227C-AF4C-8C69-3852-FD98F0D1B67F";
	setAttr ".i2" 0.577;
createNode multDL -n "MaterialDarkPorterDeepColour1";
	rename -uid "236A72D6-2C48-F763-674B-1FBB7AAD0637";
	setAttr ".i2" 0.052199999999999996;
createNode multDL -n "MaterialDarkPorterDeepColour2";
	rename -uid "AF4E75EB-5045-BA12-20FC-10956F0C7C57";
	setAttr ".i2" 0.017;
createNode ramp -n "MaterialDarkPorterDyeTransfer";
	rename -uid "FA04BA0B-C741-C7D6-8A10-139BCE4EC9EB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.041000001 0.041000001 0.041000001 ;
	setAttr ".cel[1].ep" 0.19300000369548798;
	setAttr ".cel[1].ec" -type "float3" 0.126 0.126 0.126 ;
	setAttr ".cel[2].ep" 0.34900000691413879;
	setAttr ".cel[2].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[3].ep" 0.53600001335144043;
	setAttr ".cel[3].ec" -type "float3" 0.48100001 0.48100001 0.48100001 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.528 0.528 0.528 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode plusMinusAverage -n "MaterialDarkPorterBubbleLayer";
	rename -uid "E640297B-4747-54C9-83C0-3D9616E7EF7B";
	setAttr -s 4 ".i1[3]"  0.53100002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDarkPorterBubbleLayer0";
	rename -uid "1B9F8CC4-F249-D5D9-FFBA-7B8A22614ED3";
	setAttr ".i2" 0.293;
createNode multDL -n "MaterialDarkPorterBubbleLayer1";
	rename -uid "0CEB4339-5849-853A-5798-2EAEB21A3649";
	setAttr ".i2" 0.096;
createNode multDL -n "MaterialDarkPorterBubbleLayer2";
	rename -uid "E2CBCC19-8E4B-10E1-B95C-878E0F17F284";
	setAttr ".i2" 0.067;
createNode blendColors -n "MaterialDarkPorterHead";
	rename -uid "CC607FEA-4740-3452-C6DF-D69B98A6D00B";
createNode plusMinusAverage -n "MaterialDarkPorterThinVoids";
	rename -uid "03FB3427-2041-A5C2-FEC2-B1998FE110A1";
	setAttr -s 4 ".i1[3]"  0.067000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDarkPorterThinVoids0";
	rename -uid "492CAECF-2642-6AE2-1B0E-88BDCD1E4A4F";
	setAttr ".i2" 0.143;
createNode multDL -n "MaterialDarkPorterThinVoids1";
	rename -uid "29FBB434-184A-CFD1-9AFC-7880B5D2C4EE";
	setAttr ".i2" 0.098;
createNode multDL -n "MaterialDarkPorterThinVoids2";
	rename -uid "DE497D69-144F-D408-4446-6BB743B33C13";
	setAttr ".i2" 0.047;
createNode plusMinusAverage -n "MaterialDarkPorterDeepPath";
	rename -uid "33C3F434-3F49-C688-A28D-DE99087E6D52";
	setAttr -s 3 ".i1[2]"  0.082999997;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDarkPorterDeepPath0";
	rename -uid "336CF1C5-FD4F-E8C3-13BC-7C9D8B607A46";
	setAttr ".i2" 0.847;
createNode multDL -n "MaterialDarkPorterDeepPath1";
	rename -uid "B92F364C-D849-D251-F7E7-B7AC6F84FD0F";
	setAttr ".i2" -0.0086399999999999984;
createNode blendColors -n "MaterialDarkPorterVoids";
	rename -uid "728D0E97-0A40-AD08-3A1F-10BC99CD4F6E";
createNode plusMinusAverage -n "MaterialDarkPorterFluidFilm";
	rename -uid "7EE06860-D442-CE5D-26CF-558C931FD16D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDarkPorterFluidFilm0";
	rename -uid "A9E98E79-794A-A1CA-0AB5-5DB8E4E68E3C";
	setAttr ".i2" 0.72;
createNode multDL -n "MaterialDarkPorterFluidFilm1";
	rename -uid "23930170-5249-9002-7669-D5A63D930997";
	setAttr ".i2" 0.28;
createNode plusMinusAverage -n "MaterialDarkPorterBelowHead";
	rename -uid "39F658F0-5C4D-6D04-CD3B-DA86965CFAA9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDarkPorterBelowHead0";
	rename -uid "D1527300-B94F-5C45-1449-A995DE726EBE";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialDarkPorterBelowHead1";
	rename -uid "5A5D2A79-FB4A-D24F-2CEC-1093D63CEDFE";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialDarkPorterBelowHead2";
	rename -uid "7C6705DB-E843-3235-1992-FF8B6D1360D8";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialDarkPorterBelowHead3";
	rename -uid "6BFDB30F-FF40-B8DE-B0AA-97AA842F691D";
	setAttr ".i2" 0.18;
createNode blendColors -n "MaterialDarkPorterBetweenBubbles";
	rename -uid "1DF9FEB5-A749-DD02-F41C-99A283A56214";
createNode ramp -n "MaterialDarkPorterBody";
	rename -uid "F9F42E5D-D54A-03C2-A1B5-38941B0E447A";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.028000000864267349;
	setAttr ".cel[0].ec" -type "float3" 0.01264597 0.0035783749 0.0019668548 ;
	setAttr ".cel[1].ep" 0.20499999821186066;
	setAttr ".cel[1].ec" -type "float3" 0.042311411 0.0080231931 0.0027317428 ;
	setAttr ".cel[2].ep" 0.39899998903274536;
	setAttr ".cel[2].ec" -type "float3" 0.12543099 0.028076379 0.0086029014 ;
	setAttr ".cel[3].ep" 0.54799997806549072;
	setAttr ".cel[3].ec" -type "float3" 0.36231467 0.14529423 0.042190593 ;
	setAttr ".cel[4].ep" 0.64999997615814209;
	setAttr ".cel[4].ec" -type "float3" 0.67954248 0.31398872 0.088655584 ;
	setAttr ".cel[5].ep" 0.92599999904632568;
	setAttr ".cel[5].ec" -type "float3" 1 0.71569347 0.31854677 ;
createNode ramp -n "MaterialDarkPorterFinish";
	rename -uid "05A7F352-D84D-8E36-DE73-66BB3E7FDA1A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.241 0.241 0.241 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1525 0.1525 0.1525 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
createNode ramp -n "MaterialDarkPorterFieldSection";
	rename -uid "18AF1371-ED40-553E-23F3-48B93215B4E0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialDarkPorter";
	rename -uid "C7899DE0-2C42-64A0-AC95-0CB74FACCC7E";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 6.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 47 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.71 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.28 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3500000238418579;
	setAttr ".transmission" 0.46000000834465027;
	setAttr ".transmission_depth" 0.87;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [9.0, 13.0, 6.1], \"composition\": \"Water + ethanol + roasted malt extract + gas\", \"depthCm\": 6.1, \"digest\": \"43711eac1bf2a4b79ad35c88c3e33f7015cc76aedcef04583892a1bce72a9f57\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law. Material sections, represented from the base upwards. Modern foam imagery informs the distinction between a changing liquid fraction, a wet rim and cellular voids. All lengths, extinction and colour targets are an artistic specification for this batch. No elapsed time, gas mass or carbonation rate is assigned.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.28, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 13.0, \"high\": 0.241, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.35, \"key\": \"DarkPorter\", \"largeMm\": 47.0, \"liquid\": true, \"loading\": 0.88, \"low\": 0.064, \"midMm\": 3.71, \"name\": \"Dark porter, collar\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"roasted malt extract\", \"gas\"], \"phase\": \"liquid\", \"placement\": \"Near upper edge, stone jug\", \"process\": \"froth\", \"settings\": {\"contrast\": 0.84, \"froth\": {\"brokenEdgeMm\": 1.82, \"clumpMm\": 6.9, \"coarseCellMm\": 1.37, \"crestCover\": 0.97, \"crown\": [\"d79854\", \"ffdc99\"], \"entrainment\": 0.12, \"fineCellMm\": 0.21, \"glassCreepMm\": 5.4, \"headMm\": 30.7, \"plumeSpacingMm\": 26.4, \"stock\": \"DarkPorter\"}, \"referenceDepthCm\": 0.87, \"scatter\": 0.37, \"transmission\": 0.46}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.mdpi.com/2306-5710/5/2/38#fig_body_display_beverages-05-00038-f014\", \"https://www.mdpi.com/2306-5710/3/3/38\"], \"stretch\": 2.6, \"structure\": \"Dense collar and a dark clear centre\", \"tones\": [\"140906\", \"3a1609\", \"693219\", \"ae733f\"], \"uuid\": \"7f976b1a-701b-55a5-b01d-051e7a11050b\", \"widthCm\": 9.0}");
createNode ramp -n "MaterialDarkPorterCloudiness";
	rename -uid "C9C3FED7-C54C-6AED-3385-9BBF88745D79";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.074000001 0.074000001 0.074000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.185 0.185 0.185 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.052267417 0.011801532 0.0035968504 ;
createNode shadingEngine -n "MaterialDarkPorterCasting";
	rename -uid "DB413B3D-CC4A-F904-1647-30A140E793BA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "615A155C-EA4E-2767-A82A-9E89676B66C9";
createNode polyCube -n "polyCube9";
	rename -uid "C4AF6011-7444-5401-6883-E3A73D125172";
	setAttr ".w" 9;
	setAttr ".h" 6.1;
	setAttr ".d" 13;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel9";
	rename -uid "DDE68EFA-6347-42CC-ACD9-A1A158BC5881";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialDarkPorterRead";
	rename -uid "FA76D820-E246-6F71-6EAD-ACA7C64A35FA";
	setAttr ".i1" -type "float3" 0.14514026 0.14519095 1 ;
createNode ramp -n "MaterialPaleAleBodyTransverse";
	rename -uid "D3D3601C-3847-81C0-7CB8-97A02373DF78";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPaleAleBodyTransverseFrame";
	rename -uid "84489906-A64F-2642-880C-6E8BD3270DBE";
createNode ramp -n "MaterialPaleAleBodyUpward";
	rename -uid "2ABE44BA-E043-931C-F8FE-9D8E319A484B";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPaleAleBodyUpwardFrame";
	rename -uid "199A521A-8B4E-501F-9920-0D9E5956D736";
createNode noise -n "MaterialPaleAleBodyStrata";
	rename -uid "4718E03C-CD44-BF54-08E4-06976C0CE340";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleAleBodyStrataMatrix";
	rename -uid "DCD4FC91-1442-5B2F-7546-519A6869967B";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.00088500977 0.87216187 ;
createNode noise -n "MaterialPaleAleBodyTurbidity";
	rename -uid "543429A2-854A-85D4-C0F3-DDA81D2B8E35";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleAleBodyTurbidityMatrix";
	rename -uid "8C65FCB5-584F-8F1C-5870-629ED86E2717";
	setAttr ".re" -type "float2" 23 20 ;
	setAttr ".of" -type "float2" 0.39091492 0.92771912 ;
createNode noise -n "MaterialPaleAleBodyFine";
	rename -uid "FDAA4915-564A-8341-6280-FCBF42405259";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleAleBodyFineMatrix";
	rename -uid "D43B260F-574C-8D3E-FB94-9A9B74B80816";
	setAttr ".re" -type "float2" 157 277 ;
	setAttr ".of" -type "float2" 0.054214478 0.75404358 ;
createNode noise -n "MaterialPaleAleBodyInterfaces";
	rename -uid "889EB908-4748-84D9-2B5B-E6A286D40CE9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.33500000834465027;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleAleBodyInterfacesMatrix";
	rename -uid "0B055729-714D-D13B-4BE5-F588A0AC1662";
	setAttr ".re" -type "float2" 45 79 ;
	setAttr ".of" -type "float2" 0.44218445 0.28581238 ;
createNode ramp -n "MaterialPaleAleBodySection";
	rename -uid "B4B7CC81-8E49-04F9-4EC6-6082E3A4D0A5";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialPaleAleBodyUpper";
	rename -uid "59D95FC1-9944-6FD8-09CE-358D05C22BFE";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialPaleAleBodyLower";
	rename -uid "08A0B513-7E4E-7359-F738-8CA5AFA784B6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialPaleAleBodyEnclosedRim";
	rename -uid "7FBA57FE-0346-5D51-923E-088116760B42";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialPaleAleBodyInclusion";
	rename -uid "5E372470-AC41-ED38-F0E5-82B54ABDC549";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialPaleAleBodySolution";
	rename -uid "08488696-5547-2AFB-89E9-B9865A982A28";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleAleBodySolution0";
	rename -uid "3A949BB2-214B-5175-1F1C-1099515B51DA";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialPaleAleBodySolution1";
	rename -uid "206F76CF-4342-9782-23BF-92B9A9EF6854";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialPaleAleBodySolution2";
	rename -uid "5692B328-2544-DE45-ED46-F7B114704A83";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialPaleAleBodySolution3";
	rename -uid "71486290-9E47-5F13-A6C1-75B4B8E086E5";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialPaleAleBodyDepth";
	rename -uid "C8233B42-4741-8C8D-D8B6-00AB56818FBB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleAleBodyDepth0";
	rename -uid "AEC299DC-E843-DA35-B4F6-C5ACD0298F88";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialPaleAleBodyDepth1";
	rename -uid "68B037FA-2D48-3B10-FB18-F7A47C2DBF67";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialPaleAleBodyDepth2";
	rename -uid "536A54D4-8742-4234-360F-4ABFC77B31B6";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialPaleAleBodyBubbles";
	rename -uid "27B8B581-704C-0DBF-4CD1-608EC12B994A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleAleBodyBubblesMatrix";
	rename -uid "FC60ADEE-6C41-4F66-8716-3CA6831C3B40";
	setAttr ".re" -type "float2" 223 435 ;
	setAttr ".of" -type "float2" 0.10848999 0.82476807 ;
createNode ramp -n "MaterialPaleAleBodyLamella";
	rename -uid "0785B073-3B4A-67AA-ED43-E589A822752E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialPaleAleBodyCrown";
	rename -uid "C8907F25-4C41-6B46-F636-5198D13E2550";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleAleBodyCrown0";
	rename -uid "C3851972-DD4A-FD62-276A-72BC643166D7";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialPaleAleBodyCrown1";
	rename -uid "2E73AE9D-4043-140F-E644-3C886A59C0EF";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialPaleAleBodyCrown2";
	rename -uid "3D6FAE38-0C42-C4C1-01E9-10A035485D63";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialPaleAleBodyCrown3";
	rename -uid "20197F6D-3F47-B59E-C24C-8B95DBCFB9FA";
	setAttr ".i2" 0.121;
createNode plusMinusAverage -n "MaterialPaleAleBodyCap";
	rename -uid "9D4DADBA-014C-45B8-F8D1-44B61CB4E205";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleAleBodyCap0";
	rename -uid "C80597E6-F349-DE5B-1D0F-ADA45F7C10FB";
	setAttr ".i2" 0.66;
createNode multDL -n "MaterialPaleAleBodyCap1";
	rename -uid "C4FD5186-A54F-FDCD-7E21-8E9ACD9D1531";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialPaleAleBodyCap2";
	rename -uid "533FC8D4-5445-2EA5-9230-D183B091EAE0";
	setAttr ".i2" 0.08;
createNode multDL -n "MaterialPaleAleBodyIndividualBubbles";
	rename -uid "1C592A82-024B-D4DE-7041-F599DE337723";
createNode plusMinusAverage -n "MaterialPaleAleBodyGas";
	rename -uid "7096561B-AF4A-9AEC-0BCB-188BC076AB8B";
	setAttr -s 4 ".i1[3]"  0.106;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleAleBodyGas0";
	rename -uid "9B82A3D5-C045-29A1-38BC-5FB90D4CC4D4";
	setAttr ".i2" 0.621;
createNode multDL -n "MaterialPaleAleBodyGas1";
	rename -uid "88A9EEB7-3844-F9ED-2EFC-C282159641B2";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialPaleAleBodyGas2";
	rename -uid "64C735A9-A64B-3057-5EB6-3F803A1C9862";
	setAttr ".i2" -0.078;
createNode plusMinusAverage -n "MaterialPaleAleBodyInterrupted";
	rename -uid "40662CFB-FF41-B118-0A1F-86919D464A2E";
	setAttr -s 4 ".i1[3]"  0.13600001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleAleBodyInterrupted0";
	rename -uid "E1D7C19D-2E46-0C55-1EE6-22A2F8FFD3B1";
	setAttr ".i2" 0.756;
createNode multDL -n "MaterialPaleAleBodyInterrupted1";
	rename -uid "AA3FFEB4-A447-D8F0-9792-6EB59B1E6560";
	setAttr ".i2" -0.107;
createNode multDL -n "MaterialPaleAleBodyInterrupted2";
	rename -uid "13278249-0D40-4016-C947-949D9FF33E1E";
	setAttr ".i2" 0.076;
createNode plusMinusAverage -n "MaterialPaleAleBodyBurst";
	rename -uid "44E3636E-A346-C5E8-CBF7-838089FAA33F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleAleBodyBurst0";
	rename -uid "78EE4B76-944F-2D78-CD00-A59637B5815D";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialPaleAleBodyBurst1";
	rename -uid "F34E019A-AA48-4455-CDC1-4D9374794570";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialPaleAleBodyBurst2";
	rename -uid "4265BD9E-1749-DFBD-161A-4B918252D968";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialPaleAleBodyBurst3";
	rename -uid "3BE3953E-D049-BDC3-965F-B58E2EA4AED7";
	setAttr ".i2" 0.32;
createNode ramp -n "MaterialPaleAleBodyBody";
	rename -uid "EEB1A487-314F-E067-7F32-7C8C45956730";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.3607766 0.16742259 0.032854661 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.61457521 0.28885752 0.054821149 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.76944119 0.41267169 0.078555427 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.81484658 0.45078579 0.093058966 ;
createNode ramp -n "MaterialPaleAleBodyFinish";
	rename -uid "9828D364-1B4C-E35F-8CBA-89801B2F5717";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.17200001 0.17200001 0.17200001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.109 0.109 0.109 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.046 0.046 0.046 ;
createNode ramp -n "MaterialPaleAleBodyFieldSection";
	rename -uid "6D426AB8-2F48-A549-5273-36ADDBA4A164";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPaleAleBody";
	rename -uid "912FA5CE-DF4D-621C-0DA6-E2A0663DC704";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 5.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 48 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.66 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.157 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3450000286102295;
	setAttr ".transmission" 0.89800000190734863;
	setAttr ".transmission_depth" 4.2;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [7.4, 15.0, 5.4], \"composition\": \"Water + ethanol + malt sugars + hop extract + carbon dioxide\", \"depthCm\": 5.4, \"digest\": \"895ab5e5d028548a97ed6fd6b3f9aefa3fdd16209d68ffa5e2cf0c8c13d65779\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.157, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 15.0, \"high\": 0.172, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.345, \"key\": \"PaleAleBody\", \"largeMm\": 48.0, \"liquid\": true, \"loading\": 0.335, \"low\": 0.046, \"midMm\": 1.66, \"name\": \"Pale ale, clear draw\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"malt sugars\", \"hop extract\", \"carbon dioxide\"], \"phase\": \"liquid\", \"placement\": \"Conical beer glass below froth\", \"process\": \"sparkle\", \"settings\": {\"contrast\": 0.69, \"referenceDepthCm\": 4.2, \"scatter\": 0.081, \"transmission\": 0.898}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 3.42, \"structure\": \"Bright ale with intermittent rising globules\", \"tones\": [\"622504\", \"9f4c0c\", \"c78821\", \"e9b356\"], \"uuid\": \"c4572aa8-15f4-57ca-81fc-8fd44fc19617\", \"widthCm\": 7.4}");
createNode ramp -n "MaterialPaleAleBodyCloudiness";
	rename -uid "264F0010-E34B-A998-F01E-0FABAF7BF7EA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0162 0.0162 0.0162 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.0405 0.0405 0.0405 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.046261109 0.019942308 0.0012318897 ;
createNode shadingEngine -n "MaterialPaleAleBodyCasting";
	rename -uid "B6CEC929-B34A-5CDF-EB47-7EA30E8FA9D3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "547E3026-7A4A-C86C-45C8-878C075E7A28";
createNode polyCube -n "polyCube10";
	rename -uid "9515BBD7-3F46-C1C5-507C-1BA1EAF21B6E";
	setAttr ".w" 7.4;
	setAttr ".h" 5.4;
	setAttr ".d" 15;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel10";
	rename -uid "6AE47F46-6D4C-D722-EADF-9CA5B8F15F2A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPaleAleBodyRead";
	rename -uid "3DF3D968-4246-73CF-C11B-BA9CB2048043";
	setAttr ".i1" -type "float3" 0.14629194 0.16014099 1 ;
createNode ramp -n "MaterialBrownAleHeelTransverse";
	rename -uid "6ABCAA46-B442-6C1C-A02A-D8B9E1C1C7CA";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBrownAleHeelTransverseFrame";
	rename -uid "C46A4A11-E849-DFB0-88AB-A089C700B927";
createNode ramp -n "MaterialBrownAleHeelUpward";
	rename -uid "0C2CECF7-3640-0BEC-6AA8-319698144E98";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBrownAleHeelUpwardFrame";
	rename -uid "E8FFB57E-BE42-2678-2A98-008660F4FEB9";
createNode noise -n "MaterialBrownAleHeelStrata";
	rename -uid "08E1BF3B-5B46-486B-3B3E-11BE3044C8E8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrownAleHeelStrataMatrix";
	rename -uid "5EBCBD69-D748-2485-A67A-82903B8AEC53";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.29385376 0.92382812 ;
createNode noise -n "MaterialBrownAleHeelTurbidity";
	rename -uid "C7DAEDCB-6049-A193-10CA-159459775ED0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrownAleHeelTurbidityMatrix";
	rename -uid "6C215C1F-684B-BC78-9833-CDBC76895884";
	setAttr ".re" -type "float2" 23 10 ;
	setAttr ".of" -type "float2" 0.58366394 0.5506134 ;
createNode noise -n "MaterialBrownAleHeelFine";
	rename -uid "F028ACCB-9A44-748C-B887-DBB954E1F1D2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrownAleHeelFineMatrix";
	rename -uid "0BCCB34E-564E-F78F-9B8E-E2AB0B128BD9";
	setAttr ".re" -type "float2" 79 48 ;
	setAttr ".of" -type "float2" 0.86854553 0.17906189 ;
createNode noise -n "MaterialBrownAleHeelInterfaces";
	rename -uid "CD5121C6-CB4B-B665-D984-BA939F86E636";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.34700000286102295;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBrownAleHeelInterfacesMatrix";
	rename -uid "64B0D757-5B4C-980A-E1BE-45BB51132208";
	setAttr ".re" -type "float2" 44 27 ;
	setAttr ".of" -type "float2" 0.010925293 0.092102051 ;
createNode ramp -n "MaterialBrownAleHeelSection";
	rename -uid "2D83BD05-2146-3678-154B-658F890A3428";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialBrownAleHeelUpper";
	rename -uid "4ABF2227-BB4C-2D1B-B2B1-F5B45349DF9F";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialBrownAleHeelLower";
	rename -uid "FBA1A357-E844-1D7A-0A70-85A171BD3C1F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialBrownAleHeelEnclosedRim";
	rename -uid "0FC6E011-1140-6485-BAE6-ADAF66966119";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialBrownAleHeelInclusion";
	rename -uid "70AFB6AA-4548-FCE0-6CFD-4E8C98331A6E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialBrownAleHeelSolution";
	rename -uid "97CE56C6-144F-0B28-3B96-CBA998173681";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBrownAleHeelSolution0";
	rename -uid "47995A1F-E44E-A2F5-3584-A18695710852";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialBrownAleHeelSolution1";
	rename -uid "9C51AFA6-904E-6CE6-15C8-D184B8614311";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialBrownAleHeelSolution2";
	rename -uid "42B402AD-644D-56CE-5113-079FEB1A0800";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialBrownAleHeelSolution3";
	rename -uid "FFC01F85-A340-49D3-6756-66B2DC995E81";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialBrownAleHeelDepth";
	rename -uid "C1DD50DE-224E-2DEA-271D-278A2992BCFD";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrownAleHeelDepth0";
	rename -uid "551FEAFD-7245-6A1D-A798-A3AE399E8406";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialBrownAleHeelDepth1";
	rename -uid "45352B07-6E49-194F-BCC0-AE84C836B881";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBrownAleHeelDepth2";
	rename -uid "B1B33867-7B4E-99C4-8B12-ECAAE271F898";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialBrownAleHeelCloud";
	rename -uid "9EEAEECB-E74C-E57B-521E-FA845926324F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrownAleHeelCloudMatrix";
	rename -uid "953F5BA5-F34A-1789-8A72-9AA6C35F23BD";
	setAttr ".re" -type "float2" 32 33 ;
	setAttr ".of" -type "float2" 0.45077515 0.24403381 ;
createNode noise -n "MaterialBrownAleHeelSuspended";
	rename -uid "D45F1CD2-AE49-ED20-D767-5C96BA8C3824";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.34700000286102295;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBrownAleHeelSuspendedMatrix";
	rename -uid "9BD3853A-8B46-FAD2-F4EA-72BDC0679524";
	setAttr ".re" -type "float2" 279 88 ;
	setAttr ".of" -type "float2" 0.50575256 0.57310486 ;
createNode plusMinusAverage -n "MaterialBrownAleHeelLowerCloud";
	rename -uid "73C4F344-2249-07EC-7379-A0BED2968811";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrownAleHeelLowerCloud0";
	rename -uid "7606D077-4645-7F9B-1CC9-F0A74E368E94";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialBrownAleHeelLowerCloud1";
	rename -uid "7AC7AA1E-BF47-369A-03A2-7988C651E969";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialBrownAleHeelLowerCloud2";
	rename -uid "59E8EB82-B440-30B6-1B63-BEB69FF62FF9";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialBrownAleHeelSediment";
	rename -uid "6F74925A-1E48-30A8-8DF9-77945724C059";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBrownAleHeelSediment0";
	rename -uid "3E3C176C-5248-9DAE-5B0D-108BCD89A012";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialBrownAleHeelSediment1";
	rename -uid "224C386C-354C-9392-63B9-99A4A93C9AEF";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBrownAleHeelSediment2";
	rename -uid "5D2680B7-4E4B-94CB-E96F-6DB58943C222";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialBrownAleHeelSediment3";
	rename -uid "2BFB45E8-D549-2506-91BF-B39854519844";
	setAttr ".i2" 0.133;
createNode plusMinusAverage -n "MaterialBrownAleHeelTransmitted";
	rename -uid "4F6E0CF6-764B-C549-33A4-D59D1D1FB897";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrownAleHeelTransmitted0";
	rename -uid "44A317EF-8343-7B6C-7D9D-3B9635F5ABFC";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialBrownAleHeelTransmitted1";
	rename -uid "20F88757-DB4F-EC5F-4720-E7B08303395E";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialBrownAleHeelTransmitted2";
	rename -uid "58E79FE3-064B-34E1-DC63-3B8BF62BA4DD";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialBrownAleHeelPath";
	rename -uid "67AF4F5B-0944-A9C6-A4E6-F88952C0CEDB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBrownAleHeelPath0";
	rename -uid "FF8A1C45-0941-5059-2C2C-CFA029EEB3ED";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialBrownAleHeelPath1";
	rename -uid "8F34F639-AF4B-CBA3-1D13-E4A3D7D030C9";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialBrownAleHeelSuspendedBody";
	rename -uid "78AF2917-6D43-8C02-FE58-5EABB3F47152";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrownAleHeelSuspendedBody0";
	rename -uid "520AAB8D-694B-27E9-393B-DB8DA72A9082";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialBrownAleHeelSuspendedBody1";
	rename -uid "3C65A977-6541-0BA9-62B6-54A90173FABE";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialBrownAleHeelSuspendedBody2";
	rename -uid "C31485A7-3648-6B15-EBB0-3DA78CECE018";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialBrownAleHeelBody";
	rename -uid "B87AFFCC-D14B-1057-6DC9-6483976ECF34";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.20953311 0.078646228 0.0070588351 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.37289557 0.13640578 0.012011466 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.52941859 0.19910213 0.016994404 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.58407843 0.23074006 0.019382361 ;
createNode ramp -n "MaterialBrownAleHeelFinish";
	rename -uid "2E90C8B1-A24A-0E01-ECC3-B594B9142537";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.243 0.243 0.243 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1575 0.1575 0.1575 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.071999997 0.071999997 0.071999997 ;
createNode ramp -n "MaterialBrownAleHeelFieldSection";
	rename -uid "2FB33A21-024C-4BEA-0127-3A9E5B630CB4";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBrownAleHeel";
	rename -uid "41E19056-BA49-3E54-AE93-B89D6BD7D318";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 6.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 35 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.72 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.19 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3500000238418579;
	setAttr ".transmission" 0.56699997186660767;
	setAttr ".transmission_depth" 1.64;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [12.0, 8.4, 6.6], \"composition\": \"Water + ethanol + malt extract + cask fines\", \"depthCm\": 6.6, \"digest\": \"d328c65e1ed6ab303d588828f182254035e056a005e436eaf9f18df35dcacd89\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.19, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 8.4, \"high\": 0.243, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.35, \"key\": \"BrownAleHeel\", \"largeMm\": 35.0, \"liquid\": true, \"loading\": 0.347, \"low\": 0.072, \"midMm\": 2.72, \"name\": \"Brown ale, cask end\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"malt extract\", \"cask fines\"], \"phase\": \"liquid\", \"placement\": \"Last pour, heel of cask\", \"process\": \"silt\", \"settings\": {\"contrast\": 0.714, \"referenceDepthCm\": 1.64, \"scatter\": 0.32, \"transmission\": 0.567}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.22, \"structure\": \"Dark scattered sediment and thin pocketed fringe\", \"tones\": [\"321304\", \"5c2409\", \"954914\", \"c98426\"], \"uuid\": \"21bfe78a-c647-5d91-a83d-d61207db2027\", \"widthCm\": 12.0}");
createNode ramp -n "MaterialBrownAleHeelCloudiness";
	rename -uid "E470619C-2247-1AC9-85FE-91BB8C64AD6A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.096174017 0.0213203 0.0022385314 ;
createNode shadingEngine -n "MaterialBrownAleHeelCasting";
	rename -uid "5B2DAF58-3343-22FF-6B64-CDA4DEAC77F1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "2E50B2B8-5446-94D1-31CC-828658F1DCF5";
createNode polyCube -n "polyCube11";
	rename -uid "62DB2C78-E743-8ACC-A13F-ED867AA5CCE0";
	setAttr ".w" 12;
	setAttr ".h" 6.6;
	setAttr ".d" 8.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel11";
	rename -uid "2B1A2377-9045-1E5A-F125-659C024AC82F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBrownAleHeelRead";
	rename -uid "9CABB4BD-AC45-8F50-E7B4-A7B90232A7AC";
	setAttr ".i1" -type "float3" 0.22793439 0.10386032 1 ;
createNode ramp -n "MaterialBlackStoutTopTransverse";
	rename -uid "07E55882-7948-354A-A959-FD9B496B07A2";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBlackStoutTopTransverseFrame";
	rename -uid "78FE855F-4547-D6DA-CAED-DB903BBE25EC";
createNode ramp -n "MaterialBlackStoutTopUpward";
	rename -uid "41B81892-4843-47B0-7E94-5EA0C44C13BD";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBlackStoutTopUpwardFrame";
	rename -uid "CE0641FF-D84A-3DA6-9F77-BA82A6B6E345";
createNode noise -n "MaterialBlackStoutTopStrata";
	rename -uid "B5E54377-BB41-91B9-A713-859E35383F06";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopStrataMatrix";
	rename -uid "F952C94A-A549-722D-5C55-649D2D38B5B5";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.35678101 0.26019287 ;
createNode noise -n "MaterialBlackStoutTopTurbidity";
	rename -uid "345D7808-C046-FF96-5014-B8AAB4AF3197";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopTurbidityMatrix";
	rename -uid "BCEB92EB-E24F-96A5-71D7-90AAB433A011";
	setAttr ".re" -type "float2" 7 4 ;
	setAttr ".of" -type "float2" 0.9125824 0.57804871 ;
createNode noise -n "MaterialBlackStoutTopFine";
	rename -uid "B0AB37F5-E546-A3C0-6F7C-7398CBD340FD";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopFineMatrix";
	rename -uid "8470FD22-E049-BF6B-FA57-07A87B249F42";
	setAttr ".re" -type "float2" 584 343 ;
	setAttr ".of" -type "float2" 0.64715576 0.50376892 ;
createNode noise -n "MaterialBlackStoutTopInterfaces";
	rename -uid "6B5EB7AD-7242-B3F4-0B31-9F9F7E28A97C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.87000000476837158;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBlackStoutTopInterfacesMatrix";
	rename -uid "A2492BCE-6C42-538F-C223-C190E6F07654";
	setAttr ".re" -type "float2" 41 24 ;
	setAttr ".of" -type "float2" 0.22932434 0.6771698 ;
createNode ramp -n "MaterialBlackStoutTopSection";
	rename -uid "932AF3C1-F243-67F6-6F85-B8861810505A";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialBlackStoutTopUpper";
	rename -uid "6FADF7C5-4942-1A00-C31B-DFAEC7E663C4";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialBlackStoutTopLower";
	rename -uid "EB27F4BC-D54A-B7F5-BB71-31A325859F94";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialBlackStoutTopEnclosedRim";
	rename -uid "AB661DAB-194F-5A9E-C89C-018AFC9BBC9F";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialBlackStoutTopInclusion";
	rename -uid "2F7A3150-1C4B-3811-0E71-CF86071A4463";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialBlackStoutTopSolution";
	rename -uid "66E10B9C-5548-BFBC-2DEB-41BBCC6B933F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackStoutTopSolution0";
	rename -uid "A46C881D-3746-EE69-E003-4AB188F35F0F";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialBlackStoutTopSolution1";
	rename -uid "F3C8E6A6-B14C-BB6C-15CA-4E9E4055853B";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialBlackStoutTopSolution2";
	rename -uid "DD73C7DF-D64C-5323-A7B0-3FBCA5B5CC26";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialBlackStoutTopSolution3";
	rename -uid "3C89465C-5244-DFFE-86DA-04A8BB9BA227";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialBlackStoutTopDepth";
	rename -uid "5E764C09-F34B-6E6B-CF2E-5BAB50937302";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackStoutTopDepth0";
	rename -uid "5A257C66-6A4B-F084-DE30-088EF5569028";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialBlackStoutTopDepth1";
	rename -uid "F99E3E91-FD4D-2D42-581A-E2A51CF522AD";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBlackStoutTopDepth2";
	rename -uid "E8BF4A00-804E-035A-F130-C5A55968FADF";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialBlackStoutTopBubbles";
	rename -uid "E572C5B2-AE43-CE3A-746A-1C961283DCEE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.62999999523162842;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBlackStoutTopBubblesMatrix";
	rename -uid "773E7A19-344F-3E81-A31F-49AE90874DB2";
	setAttr ".re" -type "float2" 277 180 ;
	setAttr ".of" -type "float2" 0.92550659 0.59272766 ;
createNode ramp -n "MaterialBlackStoutTopLamella";
	rename -uid "8BBEB000-8F4A-25D6-A354-1783D1C3C80E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.11599999666213989;
	setAttr ".cel[1].ec" -type "float3" 0.162 0.162 0.162 ;
	setAttr ".cel[2].ep" 0.17900000512599945;
	setAttr ".cel[2].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[3].ep" 0.21899999678134918;
	setAttr ".cel[3].ec" -type "float3" 0.47999999 0.47999999 0.47999999 ;
	setAttr ".cel[4].ep" 0.34099999070167542;
	setAttr ".cel[4].ec" -type "float3" 0.072999999 0.072999999 0.072999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.02 0.02 0.02 ;
createNode plusMinusAverage -n "MaterialBlackStoutTopCrown";
	rename -uid "8FC999E5-C14F-C64B-3CB9-80BF8404570A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackStoutTopCrown0";
	rename -uid "9635600D-6C4A-4F91-CFD5-8BB9C5E3BA0F";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialBlackStoutTopCrown1";
	rename -uid "80F74C06-394D-9831-4BA5-BD9A6811A3AE";
	setAttr ".i2" 0.289;
createNode multDL -n "MaterialBlackStoutTopCrown2";
	rename -uid "0A7FA157-7A4A-1E82-0B13-8382D222AD52";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBlackStoutTopCrown3";
	rename -uid "E3BA4177-5047-CBDC-0875-72B37FA9F03C";
	setAttr ".i2" 0.121;
createNode noise -n "MaterialBlackStoutTopDrainage";
	rename -uid "64FC44C0-CA47-80BB-BB7D-3890B3F22E33";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopDrainageMatrix";
	rename -uid "569A3720-0546-1DBC-B33D-709F37B2354D";
	setAttr ".re" -type "float2" 17 9 ;
	setAttr ".of" -type "float2" 0.7948761 0.85102844 ;
createNode noise -n "MaterialBlackStoutTopHeadMass";
	rename -uid "2F935A20-2041-1C03-443E-FE86B834CAF2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopHeadMassMatrix";
	rename -uid "CE41AF28-8143-8462-F11C-7984A5FB0F7E";
	setAttr ".re" -type "float2" 7 2 ;
	setAttr ".of" -type "float2" 0.85191345 0.7359314 ;
createNode ramp -n "MaterialBlackStoutTopAtGlass";
	rename -uid "0BEE16A4-6B4C-CA56-EB6F-5EB3A69D933B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.98500001 0.98500001 0.98500001 ;
	setAttr ".cel[1].ep" 0.017999999225139618;
	setAttr ".cel[1].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[2].ep" 0.065999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.046999998 0.046999998 0.046999998 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.014 0.014 0.014 ;
	setAttr ".cel[4].ep" 0.86000001430511475;
	setAttr ".cel[4].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[5].ep" 0.97399997711181641;
	setAttr ".cel[5].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.991 0.991 0.991 ;
createNode plusMinusAverage -n "MaterialBlackStoutTopWetLine";
	rename -uid "441DCE2C-D946-1F4E-7536-1C842EDA1D81";
	setAttr -s 5 ".i1[4]"  0.074814811;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackStoutTopWetLine0";
	rename -uid "8FB718DE-4E4C-AC16-0FF6-1D9908FFE7AF";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialBlackStoutTopWetLine1";
	rename -uid "E57495A4-1F4A-30E7-92CF-8A86F185A0CD";
	setAttr ".i2" 0.039288888888888894;
createNode multDL -n "MaterialBlackStoutTopWetLine2";
	rename -uid "E4CA3FB7-A343-367A-1909-2991BE42F7F8";
	setAttr ".i2" 0.011081481481481482;
createNode multDL -n "MaterialBlackStoutTopWetLine3";
	rename -uid "B035802F-454C-6D26-8E5B-C88851781A90";
	setAttr ".i2" 0.036296296296296299;
createNode ramp -n "MaterialBlackStoutTopCrownLine";
	rename -uid "44A08361-FE45-EE80-F6B5-6EA23F184E37";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.51599997282028198;
	setAttr ".cel[1].ec" -type "float3" 0.0040000002 0.0040000002 0.0040000002 ;
	setAttr ".cel[2].ep" 0.52370369434356689;
	setAttr ".cel[2].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[3].ep" 0.52755558490753174;
	setAttr ".cel[3].ec" -type "float3" 0.98199999 0.98199999 0.98199999 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode ramp -n "MaterialBlackStoutTopDrainFront";
	rename -uid "D2E1488D-6F40-1DE0-18C7-20A458F70ED8";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.0099999998 0.0099999998 0.0099999998 ;
	setAttr ".cel[1].ep" 0.51985186338424683;
	setAttr ".cel[1].ec" -type "float3" 0.028999999 0.028999999 0.028999999 ;
	setAttr ".cel[2].ep" 0.54770368337631226;
	setAttr ".cel[2].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[3].ep" 0.89999997615814209;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode ramp -n "MaterialBlackStoutTopIncompleteHead";
	rename -uid "EA553AB8-F74C-4C5F-7984-998CD8300957";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.15000000596046448;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.96600002 0.96600002 0.96600002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.995 0.995 0.995 ;
createNode plusMinusAverage -n "MaterialBlackStoutTopCompactness";
	rename -uid "04206396-0D4D-CAEB-AAA6-8CBB40BCA0FE";
	setAttr -s 2 ".i1[1]"  0.83999997;
createNode multDL -n "MaterialBlackStoutTopCompactness0";
	rename -uid "C42E3784-B846-1761-D616-59A32C70872C";
	setAttr ".i2" 0.15999999999999992;
createNode multDL -n "MaterialBlackStoutTopFront";
	rename -uid "076A4F66-BA44-6D1C-F988-2EB3F31DBB31";
createNode noise -n "MaterialBlackStoutTopNewFoam";
	rename -uid "F4269BC1-3443-D50D-A761-6B8A21183FA0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 1;
	setAttr ".d" 0.87000000476837158;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBlackStoutTopNewFoamMatrix";
	rename -uid "B38F1706-B74D-5D39-1E12-608FD0728B33";
	setAttr ".re" -type "float2" 615 403 ;
	setAttr ".of" -type "float2" 0.88531494 0.28414917 ;
createNode noise -n "MaterialBlackStoutTopOpenFoam";
	rename -uid "647DD967-334D-0532-E124-56BDC529A4C2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 1;
	setAttr ".fq" 2;
	setAttr ".d" 0.92000001668930054;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBlackStoutTopOpenFoamMatrix";
	rename -uid "D8E756F4-EB4E-182F-BD3A-0999E9D70CBB";
	setAttr ".re" -type "float2" 47 35 ;
	setAttr ".of" -type "float2" 0.86491394 0.05078125 ;
createNode blendColors -n "MaterialBlackStoutTopWalls";
	rename -uid "F03BD5F5-6D4E-2BBE-2105-B1998874D0C9";
createNode ramp -n "MaterialBlackStoutTopValve";
	rename -uid "29C82895-1746-4551-FE85-5CAFC3CCED15";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.56 0.56 0.56 ;
	setAttr ".cel[1].ep" 0.079000003635883331;
	setAttr ".cel[1].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[2].ep" 0.15700000524520874;
	setAttr ".cel[2].ec" -type "float3" 0.995 0.995 0.995 ;
	setAttr ".cel[3].ep" 0.29899999499320984;
	setAttr ".cel[3].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[4].ep" 0.5820000171661377;
	setAttr ".cel[4].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode noise -n "MaterialBlackStoutTopTails";
	rename -uid "66092E54-784C-BD71-E3F5-2DB5818CF3E1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackStoutTopTailsMatrix";
	rename -uid "16E0D36F-CB49-8479-BCF7-5D9685A99F03";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".of" -type "float2" 0.58856201 0.81236267 ;
createNode ramp -n "MaterialBlackStoutTopScatteredStrings";
	rename -uid "03273D09-E94F-2E07-03BC-85AB18934237";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.23600000143051147;
	setAttr ".cel[1].ec" -type "float3" 0.021 0.021 0.021 ;
	setAttr ".cel[2].ep" 0.37299999594688416;
	setAttr ".cel[2].ec" -type "float3" 0.085000001 0.085000001 0.085000001 ;
	setAttr ".cel[3].ep" 0.6119999885559082;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99199998 0.99199998 0.99199998 ;
createNode multDL -n "MaterialBlackStoutTopFreeClusters";
	rename -uid "0B7BCDB1-784E-E455-6A93-C4A19CE0D740";
createNode plusMinusAverage -n "MaterialBlackStoutTopDeepColour";
	rename -uid "2D91CB46-2745-D585-28FD-61A0BE44EFDA";
	setAttr -s 4 ".i1[3]"  0.041999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackStoutTopDeepColour0";
	rename -uid "D5B386DC-F044-07A8-EB73-099B6F1321CB";
	setAttr ".i2" 0.577;
createNode multDL -n "MaterialBlackStoutTopDeepColour1";
	rename -uid "70DD89DF-F940-DB30-2DF9-089265FDC5D1";
	setAttr ".i2" 0.1566;
createNode multDL -n "MaterialBlackStoutTopDeepColour2";
	rename -uid "CC5B590B-7547-6701-53C6-68AD3ABBF96C";
	setAttr ".i2" 0.017;
createNode ramp -n "MaterialBlackStoutTopDyeTransfer";
	rename -uid "DCCA0427-5349-DC87-749C-0D9EC418FDEB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.041000001 0.041000001 0.041000001 ;
	setAttr ".cel[1].ep" 0.19300000369548798;
	setAttr ".cel[1].ec" -type "float3" 0.126 0.126 0.126 ;
	setAttr ".cel[2].ep" 0.34900000691413879;
	setAttr ".cel[2].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[3].ep" 0.53600001335144043;
	setAttr ".cel[3].ec" -type "float3" 0.48100001 0.48100001 0.48100001 ;
	setAttr ".cel[4].ep" 0.81000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.528 0.528 0.528 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.54000002 0.54000002 0.54000002 ;
createNode plusMinusAverage -n "MaterialBlackStoutTopBubbleLayer";
	rename -uid "8C8C151A-5844-29C2-4F0E-E68B63A2F19F";
	setAttr -s 4 ".i1[3]"  0.53100002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackStoutTopBubbleLayer0";
	rename -uid "9E67E5AD-9D41-97BA-7798-9CBA21B0D18A";
	setAttr ".i2" 0.293;
createNode multDL -n "MaterialBlackStoutTopBubbleLayer1";
	rename -uid "20A9267F-9849-BC81-9C73-AD8DA4A0CB57";
	setAttr ".i2" 0.096;
createNode multDL -n "MaterialBlackStoutTopBubbleLayer2";
	rename -uid "5F52836F-D245-DC5A-86DD-51A5EF3B7822";
	setAttr ".i2" 0.067;
createNode blendColors -n "MaterialBlackStoutTopHead";
	rename -uid "56AC4527-8244-D62D-F76E-48A2E360CD9D";
createNode plusMinusAverage -n "MaterialBlackStoutTopThinVoids";
	rename -uid "425A310C-9940-11D8-6B48-2C99D37D8E32";
	setAttr -s 4 ".i1[3]"  0.067000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackStoutTopThinVoids0";
	rename -uid "64848370-3242-46FE-84EF-779C5024E1E6";
	setAttr ".i2" 0.143;
createNode multDL -n "MaterialBlackStoutTopThinVoids1";
	rename -uid "80A5DA83-D749-9B4B-085D-9F81C4356C39";
	setAttr ".i2" 0.098;
createNode multDL -n "MaterialBlackStoutTopThinVoids2";
	rename -uid "ADAFEB43-354E-7B79-77D9-C781977C12F7";
	setAttr ".i2" 0.047;
createNode plusMinusAverage -n "MaterialBlackStoutTopDeepPath";
	rename -uid "19FE2B18-3C42-B91B-DBAE-37AC08EB0B10";
	setAttr -s 3 ".i1[2]"  0.082999997;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBlackStoutTopDeepPath0";
	rename -uid "9CF86195-CE4C-7543-0ABE-C3A99010AD32";
	setAttr ".i2" 0.847;
createNode multDL -n "MaterialBlackStoutTopDeepPath1";
	rename -uid "4D3ACC97-4C47-5FF8-EC01-4586591A5DC9";
	setAttr ".i2" -0.02592;
createNode blendColors -n "MaterialBlackStoutTopVoids";
	rename -uid "9EEC8A4E-BC45-0BC8-B922-0F9CB1D641F1";
createNode plusMinusAverage -n "MaterialBlackStoutTopFluidFilm";
	rename -uid "7CA19419-4A4B-B9D7-4302-30A687ADFDAA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBlackStoutTopFluidFilm0";
	rename -uid "BF98DAC7-E14A-9895-9CAA-D1AA79E4B7D6";
	setAttr ".i2" 0.72;
createNode multDL -n "MaterialBlackStoutTopFluidFilm1";
	rename -uid "3C45FEED-6F46-CCED-1C5A-ABBD44D0D613";
	setAttr ".i2" 0.28;
createNode plusMinusAverage -n "MaterialBlackStoutTopBelowHead";
	rename -uid "6C2F3715-E545-DD53-9DB5-AF9EDE7318E7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackStoutTopBelowHead0";
	rename -uid "F66E7ABD-0C49-2697-F19F-9DA6C4D782EC";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialBlackStoutTopBelowHead1";
	rename -uid "8445CD77-2040-EBFE-767C-71BC9839CEBC";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialBlackStoutTopBelowHead2";
	rename -uid "1DB3D7DC-B04B-3104-142C-4AB27E2E71D1";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialBlackStoutTopBelowHead3";
	rename -uid "EA5754F4-D946-96B4-9C33-538F1F71CBB4";
	setAttr ".i2" 0.18;
createNode blendColors -n "MaterialBlackStoutTopBetweenBubbles";
	rename -uid "359C6897-5748-9E97-E32F-2EBD22C8C7D8";
createNode ramp -n "MaterialBlackStoutTopBody";
	rename -uid "0A43EE50-A54F-FE45-DC55-8C9DDC621BA4";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0.028000000864267349;
	setAttr ".cel[0].ec" -type "float3" 0.12524132 0.047971532 0.020507503 ;
	setAttr ".cel[1].ep" 0.20499999821186066;
	setAttr ".cel[1].ec" -type "float3" 0.3277781 0.1682694 0.08021982 ;
	setAttr ".cel[2].ep" 0.39899998903274536;
	setAttr ".cel[2].ec" -type "float3" 0.54486448 0.43172941 0.25210062 ;
	setAttr ".cel[3].ep" 0.54799997806549072;
	setAttr ".cel[3].ec" -type "float3" 0.76061279 0.61345458 0.40365285 ;
	setAttr ".cel[4].ep" 0.64999997615814209;
	setAttr ".cel[4].ec" -type "float3" 0.85499263 0.66538727 0.43415365 ;
	setAttr ".cel[5].ep" 0.92599999904632568;
	setAttr ".cel[5].ec" -type "float3" 1 0.88792312 0.71569347 ;
createNode ramp -n "MaterialBlackStoutTopFinish";
	rename -uid "8360CD6A-B64F-C509-B197-4195437E6BA0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.38100001 0.38100001 0.38100001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.25049999 0.25049999 0.25049999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.12 0.12 0.12 ;
createNode ramp -n "MaterialBlackStoutTopFieldSection";
	rename -uid "95E86C1B-0F41-32FE-34BE-04A075AFEBFF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBlackStoutTop";
	rename -uid "D8FADA30-FD47-2DAC-1D64-F7B9472121CA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 5.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 23 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.94 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.137 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3459999561309814;
	setAttr ".transmission" 0.13500000536441803;
	setAttr ".transmission_depth" 0.427;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [8.0, 5.4, 4.6], \"composition\": \"Water + ethanol + dark malt extract + fine foam\", \"depthCm\": 4.6, \"digest\": \"ea0d21b947f940fa5b4b41fdfa2749fb3910328dfe90026e6a46b0b85369aebe\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law. Material sections, represented from the base upwards. Modern foam imagery informs the distinction between a changing liquid fraction, a wet rim and cellular voids. All lengths, extinction and colour targets are an artistic specification for this batch. No elapsed time, gas mass or carbonation rate is assigned.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.137, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 5.4, \"high\": 0.381, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.346, \"key\": \"BlackStoutTop\", \"largeMm\": 23.0, \"liquid\": true, \"loading\": 0.87, \"low\": 0.12, \"midMm\": 1.94, \"name\": \"Stout, thick head\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"dark malt extract\", \"fine foam\"], \"phase\": \"liquid\", \"placement\": \"Band between dark liquid and tankard lip\", \"process\": \"foam\", \"settings\": {\"contrast\": 0.847, \"froth\": {\"brokenEdgeMm\": 3.4, \"clumpMm\": 4.72, \"coarseCellMm\": 0.85, \"crestCover\": 0.92, \"crown\": [\"eed5b0\", \"fff2dc\"], \"entrainment\": 0.36, \"fineCellMm\": 0.13, \"glassCreepMm\": 2.45, \"headMm\": 25.4, \"plumeSpacingMm\": 6.26, \"stock\": \"BlackStoutTop\"}, \"referenceDepthCm\": 0.427, \"scatter\": 0.844, \"transmission\": 0.135}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\", \"https://www.mdpi.com/2306-5710/5/2/38#fig_body_display_beverages-05-00038-f014\", \"https://www.mdpi.com/2306-5710/3/3/38\"], \"stretch\": 1.67, \"structure\": \"Multiple sizes of gas cells in a creamy band\", \"tones\": [\"542d19\", \"9b7250\", \"c9b891\", \"ecd9b5\"], \"uuid\": \"4d6fe7c4-96a1-5812-b0bd-876e016507b3\", \"widthCm\": 8.0}");
createNode ramp -n "MaterialBlackStoutTopCloudiness";
	rename -uid "D9CCF0D1-1849-97E6-6457-B497A144C9FA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.1688 0.1688 0.1688 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42199999 0.42199999 0.42199999 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.49296218 0.40454623 0.23897754 ;
createNode shadingEngine -n "MaterialBlackStoutTopCasting";
	rename -uid "41173DF1-8E4B-4C24-9CEE-5192955565F7";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "F22CDAA5-9649-2EBA-EEA8-6AB899B41523";
createNode polyCube -n "polyCube12";
	rename -uid "533FDB4C-9A41-BB81-DB92-C9A968AEA477";
	setAttr ".w" 8;
	setAttr ".h" 4.6;
	setAttr ".d" 5.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel12";
	rename -uid "800FB22A-F646-46BA-D168-1E8A92E7EA31";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBlackStoutTopRead";
	rename -uid "35D48C04-B54A-B7B6-E798-3F9D8740FF61";
	setAttr ".i1" -type "float3" 0.10560241 0.31521216 1 ;
createNode ramp -n "MaterialPerryTransverse";
	rename -uid "8578586D-014D-5A05-C97B-19878DE67FB8";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPerryTransverseFrame";
	rename -uid "C8169F3F-7346-10DE-8286-46925C689FAF";
createNode ramp -n "MaterialPerryUpward";
	rename -uid "4DB82C33-C144-D7E5-68B6-819839A25804";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPerryUpwardFrame";
	rename -uid "4B44FF07-E747-3448-9FC2-FB8CCA20AC8B";
createNode noise -n "MaterialPerryStrata";
	rename -uid "CFB88A24-1C4F-0DE2-34DB-FE9028D5174C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPerryStrataMatrix";
	rename -uid "B555692C-BD41-220E-8D35-929680E0605A";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.6635437 0.96617126 ;
createNode noise -n "MaterialPerryTurbidity";
	rename -uid "A278EE3D-1A4F-0254-6AA1-5BBF3A5EB618";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPerryTurbidityMatrix";
	rename -uid "2F65F6AB-CA45-2438-57A6-D1962D93A888";
	setAttr ".re" -type "float2" 7 5 ;
	setAttr ".of" -type "float2" 0.23078918 0.33937073 ;
createNode noise -n "MaterialPerryFine";
	rename -uid "F8672D49-494E-D26D-8667-C6B818776B43";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPerryFineMatrix";
	rename -uid "B66D32D7-3140-F222-EBB8-9F9E8222B370";
	setAttr ".re" -type "float2" 243 292 ;
	setAttr ".of" -type "float2" 0.39051819 0.73796082 ;
createNode noise -n "MaterialPerryInterfaces";
	rename -uid "28C9FCEF-C44B-7D47-4BBF-85B5A78A9470";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.37099999189376831;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPerryInterfacesMatrix";
	rename -uid "BEA0D817-0F4C-878E-D504-3894622BAF64";
	setAttr ".re" -type "float2" 40 49 ;
	setAttr ".of" -type "float2" 0.29042053 0.62870789 ;
createNode ramp -n "MaterialPerrySection";
	rename -uid "076092C1-7644-6271-0103-759BDA542DCF";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialPerryUpper";
	rename -uid "00177153-BA4C-01EF-EACC-70831F80B6A9";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialPerryLower";
	rename -uid "615844F5-9D4A-D4F2-2FEE-9BB1535E0EE3";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialPerryEnclosedRim";
	rename -uid "8CB01F96-6C4E-5F4C-B45C-028F89CA1378";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialPerryInclusion";
	rename -uid "C6BBE985-F94B-DF0F-22A3-009D8BC1D7F2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialPerrySolution";
	rename -uid "1E6B41F7-9644-EAA5-87E4-FE81C52ADC72";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPerrySolution0";
	rename -uid "DB241F51-BA47-714B-993A-52ACCD1EFF29";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialPerrySolution1";
	rename -uid "1EB937AE-2944-D8A8-D156-EBA728D06B70";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialPerrySolution2";
	rename -uid "F87623F0-B445-3BD2-4438-4B98A7528D6B";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialPerrySolution3";
	rename -uid "1313A494-5A44-33C4-4C38-A1AC9E7C1AB7";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialPerryDepth";
	rename -uid "D5E16D05-9242-51E3-EB2C-3CB97A8052B8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPerryDepth0";
	rename -uid "ABBED0BD-B444-7726-2E71-7299671934E9";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialPerryDepth1";
	rename -uid "12493604-7442-28E8-8066-B9827D49039E";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialPerryDepth2";
	rename -uid "1F20DA1A-8246-7FC0-1B0D-1A9E067EDC92";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialPerryCloud";
	rename -uid "FCEFCFF1-3B47-E07E-5841-8A8D03635ECA";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPerryCloudMatrix";
	rename -uid "057E777C-DB4E-D913-90B3-E694EBC5B42F";
	setAttr ".re" -type "float2" 29 60 ;
	setAttr ".of" -type "float2" 0.9226532 0.90719604 ;
createNode noise -n "MaterialPerrySuspended";
	rename -uid "36F8C134-C047-BEEC-C7F5-FCB2A22923E6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.37099999189376831;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPerrySuspendedMatrix";
	rename -uid "B7D0A902-ED40-9D5D-7E15-0284BED5FAE4";
	setAttr ".re" -type "float2" 215 107 ;
	setAttr ".of" -type "float2" 0.18370056 0.28373718 ;
createNode plusMinusAverage -n "MaterialPerryLowerCloud";
	rename -uid "C5AF8B9C-B344-72C7-DE5C-CBAAD2C7475A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPerryLowerCloud0";
	rename -uid "EFF1B700-1249-3796-44D6-F3BA0C3270CD";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialPerryLowerCloud1";
	rename -uid "382CC6A9-C84D-8F3F-2967-B080DEF9AC06";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialPerryLowerCloud2";
	rename -uid "FDD3B655-B542-18D1-E882-F694FCECEF30";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialPerrySediment";
	rename -uid "461E8624-5146-D6D2-43F9-E493D904CD96";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPerrySediment0";
	rename -uid "CB87C1E9-0C41-A3C0-9D7E-1A857C45513E";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialPerrySediment1";
	rename -uid "AA68FD66-344A-0F96-FC58-3A9FB41140F0";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialPerrySediment2";
	rename -uid "0113A85F-A249-2597-1DFA-E4A82ED3BB41";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialPerrySediment3";
	rename -uid "57165071-184F-A977-8A7B-AAB58F17057B";
	setAttr ".i2" 0.133;
createNode plusMinusAverage -n "MaterialPerrySettledFines";
	rename -uid "7DBBA5DD-5C48-4A53-4061-7CAE89F8E88A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPerrySettledFines0";
	rename -uid "EF1D37C2-F541-80F7-C024-69A342DFB3B3";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialPerrySettledFines1";
	rename -uid "8473568F-934E-8E15-0553-F48D16736A0D";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialPerrySettledFines2";
	rename -uid "FC0D816A-DB4A-9E89-BC8A-A8A14539DAA4";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialPerrySettledFines3";
	rename -uid "C5577AD8-BE4D-3286-8713-8A8EB4536EE5";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialPerryTransmitted";
	rename -uid "5AD337D5-B24C-1E81-712D-CB9FD53989DD";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPerryTransmitted0";
	rename -uid "793686EC-D14B-2905-E1D2-19B53FF880B4";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialPerryTransmitted1";
	rename -uid "F79BB392-A349-B1CF-20E2-3A877CDD79FC";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialPerryTransmitted2";
	rename -uid "F049FAE5-6A46-7BD1-EB48-0EBDAA7C1061";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialPerryPath";
	rename -uid "A5F53267-E842-8120-6961-57A4ACEEAB7F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPerryPath0";
	rename -uid "B161B455-B745-910E-F420-578EADB4CB91";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialPerryPath1";
	rename -uid "FC66E0C1-D140-44A3-D4A1-44A7A6E71264";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialPerrySuspendedBody";
	rename -uid "D078E6F8-5444-68D2-F3ED-568745E67209";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPerrySuspendedBody0";
	rename -uid "DBC151D4-A443-BF9C-04EF-FCA7E639B64F";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialPerrySuspendedBody1";
	rename -uid "E61EAA9B-C04E-5D41-4872-F591DBBBA063";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialPerrySuspendedBody2";
	rename -uid "CD37790C-404E-2F80-515A-AEBF7F78B434";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialPerryBody";
	rename -uid "5C67FC57-C847-D959-AC99-759884036978";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.50601751 0.38404685 0.19105735 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.71234411 0.58412808 0.30845311 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.84845895 0.7231738 0.42604008 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.8796224 0.76815116 0.46778381 ;
createNode ramp -n "MaterialPerryFinish";
	rename -uid "3C6728C0-0F46-20A4-0CB1-028C74157C89";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.147 0.147 0.147 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.092 0.092 0.092 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.037 0.037 0.037 ;
createNode ramp -n "MaterialPerryFieldSection";
	rename -uid "FEFFB755-BD4D-8F5A-E11F-E591F1BE77BD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPerry";
	rename -uid "08C552CD-2D4F-8DB6-F038-B8965957EFA1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 24 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3470000028610229;
	setAttr ".transmission" 0.80099999904632568;
	setAttr ".transmission_depth" 3.73;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [6.8, 9.4, 4.1], \"composition\": \"Water + ethanol + pear solids\", \"depthCm\": 4.1, \"digest\": \"759763991dc96c6ac1baef4266bdf8d84fa3da7607bd41f7d578ea2aa015154e\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.14, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 9.4, \"high\": 0.147, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.347, \"key\": \"Perry\", \"largeMm\": 24.0, \"liquid\": true, \"loading\": 0.371, \"low\": 0.037, \"midMm\": 1.7, \"name\": \"Pear perry\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"pear solids\"], \"phase\": \"liquid\", \"placement\": \"Pale field in green bottle\", \"process\": \"fines\", \"settings\": {\"contrast\": 0.674, \"referenceDepthCm\": 3.73, \"scatter\": 0.19, \"transmission\": 0.801}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.78, \"structure\": \"Clouded straw body with settling solids\", \"tones\": [\"947235\", \"b89b53\", \"dbbf86\", \"f1e3b6\"], \"uuid\": \"8bd0694e-acf4-5240-8876-c144b77a1031\", \"widthCm\": 6.8}");
createNode ramp -n "MaterialPerryCloudiness";
	rename -uid "6926A764-3340-2038-981D-36BB74891601";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.037999999 0.037999999 0.037999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.1345914 0.098989159 0.04529554 ;
createNode shadingEngine -n "MaterialPerryCasting";
	rename -uid "85EF87FE-DA4E-C073-434F-6C8B94ED9940";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "CF457638-9649-9E48-F47F-DB8F1E6BDB28";
createNode polyCube -n "polyCube13";
	rename -uid "F9192254-8D4E-87D0-F2F2-0E99F073428C";
	setAttr ".w" 6.8;
	setAttr ".h" 4.1;
	setAttr ".d" 9.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel13";
	rename -uid "4CE019B6-374A-2F83-BAC6-7798C2CDD479";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPerryRead";
	rename -uid "E4516384-8A47-D891-0AD1-F8B8EA7A3C66";
	setAttr ".i1" -type "float3" 0.19926035 0.089039341 1 ;
createNode ramp -n "MaterialCiderTurbidTransverse";
	rename -uid "083F6A5A-F942-0D31-D562-23976843BC83";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCiderTurbidTransverseFrame";
	rename -uid "CB427238-F144-F52C-DB1F-5DBF35CEFA02";
createNode ramp -n "MaterialCiderTurbidUpward";
	rename -uid "AF2D4D70-E44B-79F0-BA46-76A269C9A49F";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCiderTurbidUpwardFrame";
	rename -uid "92F9312C-9C4C-8347-2808-DAA8CFABB565";
createNode noise -n "MaterialCiderTurbidStrata";
	rename -uid "AADB269B-654C-C12B-2B1A-978B567E2F36";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCiderTurbidStrataMatrix";
	rename -uid "44B7F903-E74E-5E4F-9267-B79CD133B131";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.09928894 0.14756775 ;
createNode noise -n "MaterialCiderTurbidTurbidity";
	rename -uid "88FAFC70-8742-8E48-646A-AF90B0EB4E80";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCiderTurbidTurbidityMatrix";
	rename -uid "409BCDF1-204A-E790-2B8D-A695265206ED";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.22949219 0.50680542 ;
createNode noise -n "MaterialCiderTurbidFine";
	rename -uid "7B095783-0B4B-492E-EE31-D5B729D980F7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCiderTurbidFineMatrix";
	rename -uid "F5E0C26F-6447-8824-FC6C-BC8096C537DB";
	setAttr ".re" -type "float2" 473 329 ;
	setAttr ".of" -type "float2" 0.91595459 0.35870361 ;
createNode noise -n "MaterialCiderTurbidInterfaces";
	rename -uid "0923A40C-D44A-1186-D986-1295197EDB5C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.55299997329711914;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCiderTurbidInterfacesMatrix";
	rename -uid "D45F5D80-134C-67D1-A049-D7A962EE0EC1";
	setAttr ".re" -type "float2" 10 7 ;
	setAttr ".of" -type "float2" 0.19926453 0.33833313 ;
createNode ramp -n "MaterialCiderTurbidSection";
	rename -uid "6DFE86ED-ED4A-FE0A-50DF-85BA5A4039D6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialCiderTurbidUpper";
	rename -uid "BDD040DE-7B4D-A8C3-1110-2C84C83A1C2D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialCiderTurbidLower";
	rename -uid "0C07380F-9043-C4DE-70C3-25BD0E2B76E7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialCiderTurbidEnclosedRim";
	rename -uid "F3260531-9A44-299C-EB07-A4A325AD0B62";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialCiderTurbidInclusion";
	rename -uid "D1B568EC-5942-741F-F9DF-CE8782FD7F5F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialCiderTurbidSolution";
	rename -uid "6065FAE3-1C47-53BD-5CF3-85BD5E7D1573";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCiderTurbidSolution0";
	rename -uid "CFAE0238-EA46-164F-7031-88AA03EC2845";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialCiderTurbidSolution1";
	rename -uid "A8C63962-644F-65D1-358D-809DBCC1A45E";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCiderTurbidSolution2";
	rename -uid "1E02159D-8348-97C3-78E9-228AADCEEEC4";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialCiderTurbidSolution3";
	rename -uid "380594A4-724D-8E2E-C29F-CA99C2548192";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialCiderTurbidDepth";
	rename -uid "E1B2A668-954D-B376-522B-7AA69038E7F5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCiderTurbidDepth0";
	rename -uid "75042375-E143-B320-03BB-0C8F4C545EAF";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialCiderTurbidDepth1";
	rename -uid "84F8F1D9-784F-0A41-A70F-3EB47E673397";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialCiderTurbidDepth2";
	rename -uid "2F555567-7246-7D49-B29C-D99305E7418E";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialCiderTurbidCloud";
	rename -uid "CA64541A-254B-3D09-C5A3-85A9A3FD0CC5";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCiderTurbidCloudMatrix";
	rename -uid "B6CBF756-E840-76D1-806C-F6A19319DFE8";
	setAttr ".re" -type "float2" 21 26 ;
	setAttr ".of" -type "float2" 0.64094543 0.4571991 ;
createNode noise -n "MaterialCiderTurbidSuspended";
	rename -uid "C95AB9A4-904F-769F-32D9-04A506A5D200";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.55299997329711914;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCiderTurbidSuspendedMatrix";
	rename -uid "4E27E749-7146-6D83-11F0-759CBE1292AE";
	setAttr ".re" -type "float2" 105 23 ;
	setAttr ".of" -type "float2" 0.18289185 0.62493896 ;
createNode plusMinusAverage -n "MaterialCiderTurbidLowerCloud";
	rename -uid "67A1D53B-6D4E-BC86-9471-B09CF6381DCC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCiderTurbidLowerCloud0";
	rename -uid "8C279D06-4E43-AFC1-8990-64B7CCE0616B";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialCiderTurbidLowerCloud1";
	rename -uid "E5C210D2-0943-752C-821F-279FA35CC1E0";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialCiderTurbidLowerCloud2";
	rename -uid "07A764AA-8342-CCE6-69C6-6D808A19ED3C";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialCiderTurbidSediment";
	rename -uid "D4F33414-E446-4AF3-C631-E5B29272A25F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCiderTurbidSediment0";
	rename -uid "D9C41A5C-4E46-9CC3-DD31-7C86D8DCB96E";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialCiderTurbidSediment1";
	rename -uid "F773B38D-BC46-5214-7AA9-16BC92682C33";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialCiderTurbidSediment2";
	rename -uid "FCA93203-0B4D-ACFE-A804-A5A05350C806";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialCiderTurbidSediment3";
	rename -uid "1DCAA14B-6D4B-62D3-E6CC-6AB01DBEE6A1";
	setAttr ".i2" 0.133;
createNode plusMinusAverage -n "MaterialCiderTurbidFloating";
	rename -uid "627AF2BA-3D47-A31C-845C-08A546ED234F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCiderTurbidFloating0";
	rename -uid "9DF81FDA-D948-00BC-60EC-23A8417730FA";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialCiderTurbidFloating1";
	rename -uid "49F04DE3-9545-EFFE-2CF5-F29F8D2095E8";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialCiderTurbidFloating2";
	rename -uid "FD2E11E9-044E-7539-4582-11BC460AF1DA";
	setAttr ".i2" 0.247;
createNode multDL -n "MaterialCiderTurbidFloating3";
	rename -uid "458E3A70-0246-2916-603A-9D96671CF6E8";
	setAttr ".i2" 0.213;
createNode plusMinusAverage -n "MaterialCiderTurbidTransmitted";
	rename -uid "B16CDDA2-724F-9AEE-F56B-0B9D9179FABF";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCiderTurbidTransmitted0";
	rename -uid "CFE4D708-A349-524E-8A21-A2B37C6B0F9A";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialCiderTurbidTransmitted1";
	rename -uid "6A8F5254-6146-FAE2-E5B3-EEB7055A051C";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialCiderTurbidTransmitted2";
	rename -uid "4CC1F850-1946-0E17-2640-D1B5EA09A176";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialCiderTurbidPath";
	rename -uid "67230DB7-2548-1D85-55C6-6AAC73F72D62";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCiderTurbidPath0";
	rename -uid "5B2528CB-F845-139F-1471-E2B5151D1C87";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialCiderTurbidPath1";
	rename -uid "1E090D3F-0343-39DF-D83D-978B50786AB9";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialCiderTurbidSuspendedBody";
	rename -uid "CA80191C-914D-5084-AA5C-EA962D587E33";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCiderTurbidSuspendedBody0";
	rename -uid "081BB0FC-024C-938D-F1C1-AC85CB6081F1";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialCiderTurbidSuspendedBody1";
	rename -uid "5B141055-034F-9A8D-889D-C2B7DB0C11E5";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialCiderTurbidSuspendedBody2";
	rename -uid "016CC848-4F42-3BF7-2765-B28C4F8D9311";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialCiderTurbidBody";
	rename -uid "B0766392-1B4D-8A5B-90AA-329F4F25905A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.27883133 0.16895224 0.045625005 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.52311599 0.34228066 0.098626964 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.69314331 0.47710264 0.14793216 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.73046076 0.52099556 0.17144111 ;
createNode ramp -n "MaterialCiderTurbidFinish";
	rename -uid "9BC1966E-9442-D474-07B3-62BD6B0FCE44";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.25 0.25 0.25 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.15350001 0.15350001 0.15350001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.057 0.057 0.057 ;
createNode ramp -n "MaterialCiderTurbidFieldSection";
	rename -uid "87720C41-444B-6DC8-D9BC-DA9A6DF7B6D7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCiderTurbid";
	rename -uid "0DA29F8F-1844-7592-0FF2-76BFC9A2FA88";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 7.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 53 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 4.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.264 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3580000400543213;
	setAttr ".transmission" 0.67000001668930054;
	setAttr ".transmission_depth" 2.2;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [12.5, 10.0, 7.6], \"composition\": \"Water + apple juice + fibrous pulp + pectin\", \"depthCm\": 7.6, \"digest\": \"535a08e9991cb608408518d33e4e0308f7eebc67082cdf9beb6cf6cdf6160c9e\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.264, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 10.0, \"high\": 0.25, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.358, \"key\": \"CiderTurbid\", \"largeMm\": 53.0, \"liquid\": true, \"loading\": 0.553, \"low\": 0.057, \"midMm\": 4.2, \"name\": \"Pressed apple must\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"apple juice\", \"fibrous pulp\", \"pectin\"], \"phase\": \"liquid\", \"placement\": \"Inside press catch and jug\", \"process\": \"pips\", \"settings\": {\"contrast\": 0.803, \"referenceDepthCm\": 2.2, \"scatter\": 0.373, \"transmission\": 0.67}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 3.62, \"structure\": \"Dense fragments inside cloudy ochre bands\", \"tones\": [\"684513\", \"98702c\", \"c59947\", \"debf73\"], \"uuid\": \"f84ee134-bcda-58d5-896a-7ca336c07ffd\", \"widthCm\": 12.5}");
createNode ramp -n "MaterialCiderTurbidCloudiness";
	rename -uid "3B26BD21-BD42-479B-163C-1AB038A0F58C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.074600004 0.074600004 0.074600004 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.1865 0.1865 0.1865 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.20826097 0.11881795 0.023502737 ;
createNode shadingEngine -n "MaterialCiderTurbidCasting";
	rename -uid "EDDF9C66-AC45-088F-E7F5-729E69C49C3F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "B7461185-AC48-405C-CF73-07864C4C5F09";
createNode polyCube -n "polyCube14";
	rename -uid "8166429B-9E4E-1C81-EA22-A7AF04E0587D";
	setAttr ".w" 12.5;
	setAttr ".h" 7.6;
	setAttr ".d" 10;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel14";
	rename -uid "5FC368B8-ED46-0570-BD81-38A2F7A3FAF1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCiderTurbidRead";
	rename -uid "DE76B380-9942-F674-A682-939C5CF014D9";
	setAttr ".i1" -type "float3" 0.063798182 0.15273114 1 ;
createNode ramp -n "MaterialTawnyPortTransverse";
	rename -uid "1042EB3B-164B-D6C4-9510-69B2208C2C4D";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialTawnyPortTransverseFrame";
	rename -uid "22AA1F5C-E34C-7027-54D0-4EB857D8FB90";
createNode ramp -n "MaterialTawnyPortUpward";
	rename -uid "76E713A4-EC4B-93B4-E0F8-17BF2DFD0B17";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialTawnyPortUpwardFrame";
	rename -uid "E0ECE356-4347-8131-9E37-3D8D0DA056C1";
createNode noise -n "MaterialTawnyPortStrata";
	rename -uid "18977515-CE48-1B37-8F11-8E86F931620C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialTawnyPortStrataMatrix";
	rename -uid "E204DF1E-D741-975E-02D8-A1B165593B13";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.99958801 0.85742188 ;
createNode noise -n "MaterialTawnyPortTurbidity";
	rename -uid "16398593-EE4A-735F-2740-0B83892A2150";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialTawnyPortTurbidityMatrix";
	rename -uid "FC9495B9-D345-7886-984F-A8912F6C3434";
	setAttr ".re" -type "float2" 9 4 ;
	setAttr ".of" -type "float2" 0.55049133 0.54115295 ;
createNode noise -n "MaterialTawnyPortFine";
	rename -uid "7052247D-FA48-7232-FC80-00BAF13E6453";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialTawnyPortFineMatrix";
	rename -uid "CFEF3333-BF49-5A15-F7FC-3ABF9A636064";
	setAttr ".re" -type "float2" 369 391 ;
	setAttr ".of" -type "float2" 0.93727112 0.68681335 ;
createNode noise -n "MaterialTawnyPortInterfaces";
	rename -uid "B7FE944D-2949-9A11-95BD-8295E026AB75";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.15600000321865082;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialTawnyPortInterfacesMatrix";
	rename -uid "67DFB0F5-AC47-F91A-29A1-168E1B6A9B8C";
	setAttr ".re" -type "float2" 51 55 ;
	setAttr ".of" -type "float2" 0.34667969 0.075332642 ;
createNode ramp -n "MaterialTawnyPortSection";
	rename -uid "224213CE-6443-D49A-8598-ACB34784D2B5";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialTawnyPortUpper";
	rename -uid "E6E7CE29-8B44-AA1C-35CB-B0AC79C11BA7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialTawnyPortLower";
	rename -uid "B8C5AA05-3947-1AB9-819C-35AFDBBBD930";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialTawnyPortEnclosedRim";
	rename -uid "F5193AB8-0945-6B01-0864-C093A4D7B7A6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialTawnyPortInclusion";
	rename -uid "7F429AE4-114A-A1A5-1D64-BF8213827B31";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialTawnyPortSolution";
	rename -uid "140F58E3-6F40-7222-C5BA-44A8422D3F1B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialTawnyPortSolution0";
	rename -uid "57048C3A-1A4C-07FF-A36D-92BCF4534DCE";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialTawnyPortSolution1";
	rename -uid "7C48CAAE-8245-4011-AC97-8A92DF89BAD1";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialTawnyPortSolution2";
	rename -uid "44B82D69-5146-AA51-453E-1B937E151BD0";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialTawnyPortSolution3";
	rename -uid "8FABEF2C-4548-2399-8043-DF8CBEF75060";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialTawnyPortDepth";
	rename -uid "43E3EA8D-2C44-17D8-D9E8-A68445DCC9BC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialTawnyPortDepth0";
	rename -uid "A4203966-764E-CECF-7B2C-689FAB3D3649";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialTawnyPortDepth1";
	rename -uid "CEC014F6-E241-B3E0-AA90-3D9A11A65CC7";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialTawnyPortDepth2";
	rename -uid "14EAFA54-054B-8B5E-B7FE-E19136A28FFE";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialTawnyPortWisps";
	rename -uid "332797A4-4149-736B-4445-2FBB27A21F6C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialTawnyPortWispsMatrix";
	rename -uid "F7DFD3F9-6D4A-ED26-459D-1DB365B331FF";
	setAttr ".re" -type "float2" 51 16 ;
	setAttr ".of" -type "float2" 0.71257019 0.68676758 ;
createNode plusMinusAverage -n "MaterialTawnyPortInfusion";
	rename -uid "EB403E40-8C44-0F87-15EC-328BD64406AE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialTawnyPortInfusion0";
	rename -uid "6B3BFE69-E240-F40E-55F9-63B75D44A3F5";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialTawnyPortInfusion1";
	rename -uid "D204580A-8E4E-B4A8-FE77-999192847414";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialTawnyPortInfusion2";
	rename -uid "8417B6A3-0449-D0FE-D5ED-889938321404";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialTawnyPortPigment";
	rename -uid "DBAE8316-E74D-B752-4977-469F5F1BE0DF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialTawnyPortPigment0";
	rename -uid "8585FB9E-4A42-505F-0629-E3B500EF2E00";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialTawnyPortPigment1";
	rename -uid "0955AD1E-3C49-45DA-47EF-C7ABEE2BBDE0";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialTawnyPortPigment2";
	rename -uid "2F1E0557-114A-1BD0-14C6-86ABF2E1A640";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialTawnyPortLens";
	rename -uid "F8F63958-6C4D-53D7-E8B1-D6B3E94DCFC8";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialTawnyPortLens0";
	rename -uid "A80A7228-9A43-0F37-21BA-029F3466C3CA";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialTawnyPortLens1";
	rename -uid "3F9756E9-7743-A04D-B819-4D839B182A2D";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialTawnyPortBalm";
	rename -uid "96745666-384B-96B8-2C81-9CB9B07670F7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialTawnyPortBalm0";
	rename -uid "E51D82AB-8D49-89D7-ABDC-F1A5F93FDED6";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialTawnyPortBalm1";
	rename -uid "E4FF8863-2E4B-7510-D424-DF85B99C6F13";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialTawnyPortBalm2";
	rename -uid "D2AD63D4-F042-4508-F847-1E8117AF5BA6";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialTawnyPortBalm3";
	rename -uid "96FFEA46-8C46-381A-00A2-919D159A5671";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialTawnyPortBody";
	rename -uid "CFA541D6-1F45-E88D-85D6-84B0B38122BB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.16809787 0.038621314 0.012003071 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.30827314 0.065903045 0.019333828 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.42482781 0.094195575 0.02716643 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.46778381 0.10946171 0.031896032 ;
createNode ramp -n "MaterialTawnyPortFinish";
	rename -uid "A3E46685-A748-040D-5551-FBB4374894CE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.12800001 0.12800001 0.12800001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.081 0.081 0.081 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.034000002 0.034000002 0.034000002 ;
createNode ramp -n "MaterialTawnyPortFieldSection";
	rename -uid "803CAF5C-AF47-FB96-AF3E-14BBEE90CEAC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialTawnyPort";
	rename -uid "8DE9BDCA-F742-D965-11E6-1EB3D09E7C87";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 3.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 24 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.15 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3550000190734863;
	setAttr ".transmission" 0.89999997615814209;
	setAttr ".transmission_depth" 2.09;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [5.9, 7.2, 3.9], \"composition\": \"Water + ethanol + aged grape extract\", \"depthCm\": 3.9, \"digest\": \"eff364eaee2dac4c90731d5faccfc1d5bc4ba19aac779626829143695ea32375\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.16, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 7.2, \"high\": 0.128, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.355, \"key\": \"TawnyPort\", \"largeMm\": 24.0, \"liquid\": true, \"loading\": 0.156, \"low\": 0.034, \"midMm\": 1.15, \"name\": \"Tawny fortified wine\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"aged grape extract\"], \"phase\": \"liquid\", \"placement\": \"Decanter and small glass\", \"process\": \"extract\", \"settings\": {\"contrast\": 0.718, \"referenceDepthCm\": 2.09, \"scatter\": 0.038, \"transmission\": 0.9}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 3.87, \"structure\": \"Clear brown edge around darker wine body\", \"tones\": [\"2f1109\", \"5d1c0c\", \"883115\", \"b65d32\"], \"uuid\": \"cd5b0412-9eb9-5cbb-8d16-5e4e33c1cd72\", \"widthCm\": 5.9}");
createNode ramp -n "MaterialTawnyPortCloudiness";
	rename -uid "00B6D4A9-E84B-63A6-914F-60A767672DDB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0076000001 0.0076000001 0.0076000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.0093556503 0.0011671109 0.00028496323 ;
createNode shadingEngine -n "MaterialTawnyPortCasting";
	rename -uid "82C60F53-DB4E-0C28-C3FD-3DAAE4BC2589";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "687E05B5-6F49-6B25-77C0-EEA15B3745BF";
createNode polyCube -n "polyCube15";
	rename -uid "EAE982C4-B448-7936-AFD3-9988E7229C6D";
	setAttr ".w" 5.9;
	setAttr ".h" 3.9;
	setAttr ".d" 7.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel15";
	rename -uid "B1FEBB15-084F-43F8-9D43-EAAE8BBE1ADB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialTawnyPortRead";
	rename -uid "4ED863B3-CC42-91E7-BC36-C290328A0ED3";
	setAttr ".i1" -type "float3" 0.064681694 0.080145031 1 ;
createNode ramp -n "MaterialSherryDryTransverse";
	rename -uid "6168730F-B44C-48EA-68A7-8394F3824D12";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSherryDryTransverseFrame";
	rename -uid "82BFA5F5-4341-7880-61B5-D1B50BED7F0E";
createNode ramp -n "MaterialSherryDryUpward";
	rename -uid "3E20A7E5-F049-B557-ADC8-BEAA214807A3";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSherryDryUpwardFrame";
	rename -uid "5DFDCAA6-B648-52A1-84CB-F2B939C5F726";
createNode noise -n "MaterialSherryDryStrata";
	rename -uid "5697A501-0248-535E-3DE0-7CAEF9BC0EF2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSherryDryStrataMatrix";
	rename -uid "95C45196-344A-6BBA-F43F-E28A2A955487";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.43241882 0.75982666 ;
createNode noise -n "MaterialSherryDryTurbidity";
	rename -uid "C873ABF3-E042-108F-0B9B-B09B5AAF3F11";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSherryDryTurbidityMatrix";
	rename -uid "86043FB5-5440-01CD-CA50-8F81F9F13E81";
	setAttr ".re" -type "float2" 5 4 ;
	setAttr ".of" -type "float2" 0.63165283 0.55296326 ;
createNode noise -n "MaterialSherryDryFine";
	rename -uid "BEDBF599-2E45-2A56-9F30-8E8C46BCB44B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSherryDryFineMatrix";
	rename -uid "E554A997-114F-F3E8-2B13-368ED0A71A25";
	setAttr ".re" -type "float2" 53 59 ;
	setAttr ".of" -type "float2" 0.50444031 0.83311462 ;
createNode noise -n "MaterialSherryDryInterfaces";
	rename -uid "47B266CF-334B-3AF8-AE30-45AE03821E2C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 4;
	setAttr ".d" 0.085000000894069672;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSherryDryInterfacesMatrix";
	rename -uid "CC2032C9-8149-BE2C-FEFD-B5A9C0B554FF";
	setAttr ".re" -type "float2" 7 8 ;
	setAttr ".of" -type "float2" 0.71772766 0.0077056885 ;
createNode ramp -n "MaterialSherryDrySection";
	rename -uid "4386692F-3B49-FC31-2AAC-E8A7B0DD4F69";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialSherryDryUpper";
	rename -uid "08A83DCC-0849-F3CA-1B76-54B30CC5B4C7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialSherryDryLower";
	rename -uid "D537DC95-844D-AAB6-1ECC-B0A5D10D85E6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialSherryDryEnclosedRim";
	rename -uid "3D4BA79E-BA41-C940-448E-C8A1BE10E203";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialSherryDryInclusion";
	rename -uid "C8EE16E4-F240-9CE6-0240-C5A4CA64301C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialSherryDrySolution";
	rename -uid "A7EA0DCC-344E-CF4D-C9F7-02998FF456B1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSherryDrySolution0";
	rename -uid "A986BECE-7F48-1B28-2D6B-5CA75CB2DE71";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialSherryDrySolution1";
	rename -uid "0A80F227-5642-B7C1-7277-B39EFB982530";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSherryDrySolution2";
	rename -uid "D27BDA1A-0D4D-7DB1-8F81-AB9E8BD01B52";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialSherryDrySolution3";
	rename -uid "4E382A35-6E40-8A3E-FFE9-A2A032008C9D";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialSherryDryDepth";
	rename -uid "80594E6B-4340-6006-7DAB-99BCFD738EBF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSherryDryDepth0";
	rename -uid "CFE2DFE3-6543-EC87-90E8-D29F2CE423E9";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialSherryDryDepth1";
	rename -uid "6D6A086A-3644-D610-568A-E7A442FE7D93";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSherryDryDepth2";
	rename -uid "1F386E5F-DF4A-ACB8-B9EC-ADB7064BA804";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialSherryDryWisps";
	rename -uid "E0AC6F5B-994E-FBB3-A459-CDA775F5BFB5";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 4;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSherryDryWispsMatrix";
	rename -uid "F416E3AD-3A4E-0396-AC61-05A5A683F914";
	setAttr ".re" -type "float2" 7 4 ;
	setAttr ".of" -type "float2" 0.57026672 0.77915955 ;
createNode plusMinusAverage -n "MaterialSherryDryInfusion";
	rename -uid "82D70045-334C-7775-9B67-9B98B890CAA5";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSherryDryInfusion0";
	rename -uid "EED405B4-5A48-CE41-0591-93AF8A03EE2E";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialSherryDryInfusion1";
	rename -uid "68F3056F-9240-CCBD-4A3B-CF8EDCAE6B44";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialSherryDryInfusion2";
	rename -uid "1706797B-B446-FC11-B6DA-EF9FC0671F9C";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialSherryDryLens";
	rename -uid "8A45E744-9F47-C11A-8A95-1B90CABE08B6";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSherryDryLens0";
	rename -uid "4767B9A0-E74B-2022-2C7C-78AD105F790F";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialSherryDryLens1";
	rename -uid "68D91C82-B74E-E3B9-F452-7298D84B4C0E";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialSherryDryBalm";
	rename -uid "9278DE90-1548-AA26-920C-5DAB60B3BB33";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSherryDryBalm0";
	rename -uid "0209869E-B843-9334-7860-CE920383F55C";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialSherryDryBalm1";
	rename -uid "29AE55E2-484E-9CF8-E750-9CBCB87CEB0A";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialSherryDryBalm2";
	rename -uid "7F39FB7D-2E45-1785-D286-E5826599E5F3";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialSherryDryBalm3";
	rename -uid "BB4C2CEA-3E49-5917-15A4-FC8398C53D22";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialSherryDryBody";
	rename -uid "4977D517-A94D-496C-387E-3CB0702AA1C9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.56076527 0.39883682 0.19758268 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.71213186 0.54657036 0.27834436 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.8105793 0.64013064 0.3417227 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.8307699 0.66538727 0.3662526 ;
createNode ramp -n "MaterialSherryDryFinish";
	rename -uid "F225E2FB-5E47-96DA-3C3B-7CA3125E3506";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.102 0.102 0.102 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.067000002 0.067000002 0.067000002 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.032000002 0.032000002 0.032000002 ;
createNode ramp -n "MaterialSherryDryFieldSection";
	rename -uid "86E105F9-2C47-DEA3-5C08-97A96FA22F09";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSherryDry";
	rename -uid "30D2F224-FF45-7008-0815-98B094AC61D2";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 3.25 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 19 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.77 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.118 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3500000238418579;
	setAttr ".transmission" 0.94300001859664917;
	setAttr ".transmission_depth" 5.64;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [5.0, 6.4, 3.25], \"composition\": \"Water + ethanol + grape extract\", \"depthCm\": 3.25, \"digest\": \"d4c3c1765a22afb59365789ec93ac4e800c580a8b391ca71726cf0b0c7398604\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.118, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 6.4, \"high\": 0.102, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.35, \"key\": \"SherryDry\", \"largeMm\": 19.0, \"liquid\": true, \"loading\": 0.085, \"low\": 0.032, \"midMm\": 1.77, \"name\": \"Dry pale sherry\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"grape extract\"], \"phase\": \"liquid\", \"placement\": \"Fine stemmed dining glass\", \"process\": \"clear\", \"settings\": {\"contrast\": 0.519, \"referenceDepthCm\": 5.64, \"scatter\": 0.03, \"transmission\": 0.943}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.26, \"structure\": \"Clear amber with a faint deeper band\", \"tones\": [\"91632b\", \"b59456\", \"d8b979\", \"ebd5a3\"], \"uuid\": \"e25f599b-3b52-5fc0-bdc5-f2d18e0ee9e4\", \"widthCm\": 5.0}");
createNode ramp -n "MaterialSherryDryCloudiness";
	rename -uid "9832F61D-7E49-694E-65C9-EE828A83FB95";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0060000001 0.0060000001 0.0060000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.015 0.015 0.015 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.020600559 0.014554498 0.0057360507 ;
createNode shadingEngine -n "MaterialSherryDryCasting";
	rename -uid "593FB0FD-914B-75BD-BE40-E8A57F859E70";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "0781C762-2444-9D67-52A7-79A94045FE06";
createNode polyCube -n "polyCube16";
	rename -uid "8CF69E51-604E-704F-A763-E9810F103D53";
	setAttr ".w" 5;
	setAttr ".h" 3.25;
	setAttr ".d" 6.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel16";
	rename -uid "FBDEBD39-B843-F4EF-D8AE-DBBD662BCB18";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSherryDryRead";
	rename -uid "E799091E-DC44-8045-022E-119BF1BE939D";
	setAttr ".i1" -type "float3" 0.089360714 0.056531712 1 ;
createNode ramp -n "MaterialBlackberryWineTransverse";
	rename -uid "628D397E-F048-9839-5F37-D5A1C8C66949";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBlackberryWineTransverseFrame";
	rename -uid "85533B42-1041-8C52-A960-9187C0AA9C70";
createNode ramp -n "MaterialBlackberryWineUpward";
	rename -uid "92407417-E84F-F74B-A599-C6AC17C05747";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBlackberryWineUpwardFrame";
	rename -uid "7780E1FF-D14B-DC33-90A1-DE99802FE52B";
createNode noise -n "MaterialBlackberryWineStrata";
	rename -uid "A9F5E656-BD49-077C-1667-8FB67BC5C952";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackberryWineStrataMatrix";
	rename -uid "2D2709B1-1C4B-93C2-C6C7-14AFEC8C6676";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.86715698 0.40834045 ;
createNode noise -n "MaterialBlackberryWineTurbidity";
	rename -uid "DC024BE1-9940-7382-A7C1-03B519082FBF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackberryWineTurbidityMatrix";
	rename -uid "10CBB182-404C-60AD-B4C6-1F9BEF9D476E";
	setAttr ".re" -type "float2" 25 14 ;
	setAttr ".of" -type "float2" 0.24333191 0.2678833 ;
createNode noise -n "MaterialBlackberryWineFine";
	rename -uid "84DEF042-9A47-D790-26E3-4591A21C20D7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackberryWineFineMatrix";
	rename -uid "9E3FF5D4-064F-C4F3-F175-12B6C0105540";
	setAttr ".re" -type "float2" 321 319 ;
	setAttr ".of" -type "float2" 0.96153259 0.27955627 ;
createNode noise -n "MaterialBlackberryWineInterfaces";
	rename -uid "172337DB-EB47-C8B8-B4E9-19A908193AC2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 48;
	setAttr ".d" 0.26399999856948853;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBlackberryWineInterfacesMatrix";
	rename -uid "A619FD6E-8C47-E006-C2B6-35AD62FED150";
	setAttr ".of" -type "float2" 0.26438904 0.17263794 ;
createNode ramp -n "MaterialBlackberryWineSection";
	rename -uid "A9F367F4-0141-E0C4-B08F-0897DC519825";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialBlackberryWineUpper";
	rename -uid "B30439A6-EB44-F261-DFFD-09AA82AE4C19";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialBlackberryWineLower";
	rename -uid "29C7879E-4245-0309-FDDB-0D8713B51634";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialBlackberryWineEnclosedRim";
	rename -uid "147AC500-2143-FFBB-9DD8-ECBD75054902";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialBlackberryWineInclusion";
	rename -uid "B7C677DF-334A-1253-3712-08B076E307D8";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialBlackberryWineSolution";
	rename -uid "824A4180-3A40-5DCA-80D0-2EA5C7E477C0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackberryWineSolution0";
	rename -uid "EFDA8615-6D44-E2D7-B6C7-F0AFF68A25CF";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialBlackberryWineSolution1";
	rename -uid "D9618F14-544A-CB26-FA3B-2C91600579B0";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialBlackberryWineSolution2";
	rename -uid "A6AC7464-1F4C-D4DB-890F-5DB79D1F6C48";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialBlackberryWineSolution3";
	rename -uid "BF8F2DE8-0841-2739-CF30-83849DEAAE35";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialBlackberryWineDepth";
	rename -uid "DC48309B-8446-B2CD-410C-44832292F341";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackberryWineDepth0";
	rename -uid "1A00D90D-B845-3E80-EEC2-9585E51A2617";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialBlackberryWineDepth1";
	rename -uid "C5F1B5A7-0841-F274-4929-A99399212F9A";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBlackberryWineDepth2";
	rename -uid "ACA9F4BC-2243-F514-D7E6-36BFC5562FB2";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialBlackberryWineWisps";
	rename -uid "E794E4B4-E144-5058-CF0D-2588087A0733";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBlackberryWineWispsMatrix";
	rename -uid "6020E566-F348-C29D-6EFD-8C8C94F63C78";
	setAttr ".re" -type "float2" 48 19 ;
	setAttr ".of" -type "float2" 0.51396179 0.7520752 ;
createNode plusMinusAverage -n "MaterialBlackberryWineInfusion";
	rename -uid "3F7B5541-0449-B464-ECE8-9F8FAFBC3898";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackberryWineInfusion0";
	rename -uid "1A48A478-E14E-361F-1A46-11930A55D1A4";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialBlackberryWineInfusion1";
	rename -uid "EE338278-B944-AD10-B755-7680E0D513B9";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialBlackberryWineInfusion2";
	rename -uid "96E6F7BA-3047-8AB3-67D5-02A783C58F8A";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialBlackberryWineSpots";
	rename -uid "B1280A2A-F346-195F-AA25-60A904FC81FA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBlackberryWineSpots0";
	rename -uid "A644C5D3-4F4A-1679-45E7-A8ACA6BD540D";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialBlackberryWineSpots1";
	rename -uid "90D9D617-F34A-F19B-3BB4-A78508C53EB9";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialBlackberryWineSpots2";
	rename -uid "E393F455-9A4C-8180-4C9A-97A8EF930A53";
	setAttr ".i2" 0.56;
createNode plusMinusAverage -n "MaterialBlackberryWineLens";
	rename -uid "ADBAB869-BF4F-EE21-07F4-1EAA51723151";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBlackberryWineLens0";
	rename -uid "B01693D3-A043-6E36-02B3-8795B4298690";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialBlackberryWineLens1";
	rename -uid "39104B02-4B4E-0E56-4E8B-81A1902CC3C9";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialBlackberryWineBalm";
	rename -uid "1D41EC74-7A46-E330-FCDE-2DB630F370F9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBlackberryWineBalm0";
	rename -uid "904DFCCC-9D4F-D312-72B2-EFAC203BB970";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialBlackberryWineBalm1";
	rename -uid "AB86131E-4D41-9EA3-09E9-82A0B5B0A74C";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialBlackberryWineBalm2";
	rename -uid "3BD5774E-F546-9929-794E-40803FBC7BDB";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialBlackberryWineBalm3";
	rename -uid "D866CA06-2A46-D885-3172-ACA6FD895A04";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialBlackberryWineBody";
	rename -uid "9B9D1634-E044-53B1-B47F-9AA941B66BE4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.066814736 0.0085547594 0.025322303 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.14240535 0.015368599 0.050219156 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.21378791 0.023235954 0.070246503 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.23839757 0.027320892 0.08021982 ;
createNode ramp -n "MaterialBlackberryWineFinish";
	rename -uid "BB7A8B46-9E44-4A58-815B-CB9618270098";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1095 0.1095 0.1095 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.048999999 0.048999999 0.048999999 ;
createNode ramp -n "MaterialBlackberryWineFieldSection";
	rename -uid "1C484A72-5944-3C50-2F77-88841F96DF10";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBlackberryWine";
	rename -uid "E8E8B3FC-E144-C936-B1CE-26B64AB446F6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 25 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.47 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.109 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3569999933242798;
	setAttr ".transmission" 0.74000000953674316;
	setAttr ".transmission_depth" 1.55;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [7.0, 8.0, 4.9], \"composition\": \"Water + ethanol + bramble pigment + pectin\", \"depthCm\": 4.9, \"digest\": \"911cba651d770307c77814ff47bcbd3926af823b1a4e60c2b2a7aa312087509d\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.109, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 8.0, \"high\": 0.17, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.357, \"key\": \"BlackberryWine\", \"largeMm\": 25.0, \"liquid\": true, \"loading\": 0.264, \"low\": 0.049, \"midMm\": 1.47, \"name\": \"Bramble wine\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"bramble pigment\", \"pectin\"], \"phase\": \"liquid\", \"placement\": \"Domestic cellar bottle\", \"process\": \"suspension\", \"settings\": {\"contrast\": 0.784, \"referenceDepthCm\": 1.55, \"scatter\": 0.143, \"transmission\": 0.74}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.94, \"structure\": \"Suspended dark red flocs\", \"tones\": [\"160713\", \"390925\", \"621633\", \"862e50\"], \"uuid\": \"60440c22-4a99-5cca-8c14-6830801a6e2d\", \"widthCm\": 7.0}");
createNode ramp -n "MaterialBlackberryWineCloudiness";
	rename -uid "767F451C-BC44-A94A-19F1-3695E4494AF4";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0286 0.0286 0.0286 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.071500003 0.071500003 0.071500003 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.017465845 0.0011473167 0.0047339816 ;
createNode shadingEngine -n "MaterialBlackberryWineCasting";
	rename -uid "7360D765-DC4E-31F8-71A6-5E8BAB4B41FD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo17";
	rename -uid "C9ACDBE1-CE4F-ABBF-7B20-F0BB0696A10B";
createNode polyCube -n "polyCube17";
	rename -uid "2A552326-6841-3820-DC03-70A42601110D";
	setAttr ".w" 7;
	setAttr ".h" 4.9;
	setAttr ".d" 8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel17";
	rename -uid "5E73EDFE-284D-00ED-3D83-9A91B02D88EB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBlackberryWineRead";
	rename -uid "5A0ECDF5-2140-9A24-DD42-2CBD13F9274A";
	setAttr ".i1" -type "float3" 0.053332087 0.10947315 1 ;
createNode ramp -n "MaterialCurrantCordialTransverse";
	rename -uid "3EEE68DE-3349-1765-2E54-0795A32B9905";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCurrantCordialTransverseFrame";
	rename -uid "83FDC865-264B-4385-4766-598744E9A46B";
createNode ramp -n "MaterialCurrantCordialUpward";
	rename -uid "CDF76DAD-3B4B-4128-1856-629EA195E354";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCurrantCordialUpwardFrame";
	rename -uid "0413691A-B34D-F1E6-91FD-52AD7FDF49D1";
createNode noise -n "MaterialCurrantCordialStrata";
	rename -uid "BD9764E1-8245-BB5E-2A97-72B9369C3EDA";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCurrantCordialStrataMatrix";
	rename -uid "BF40FF46-FB4C-F6CA-7C37-A483612FF668";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.42286682 0.47953796 ;
createNode noise -n "MaterialCurrantCordialTurbidity";
	rename -uid "F6DBD564-884A-8C18-B6FB-25B468B82087";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCurrantCordialTurbidityMatrix";
	rename -uid "F212BF34-A844-0FA8-3370-54A6B88A9E27";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.68754578 0.87989807 ;
createNode noise -n "MaterialCurrantCordialFine";
	rename -uid "F17B6378-894F-6D97-7A2A-ED9AFE1BEB4D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCurrantCordialFineMatrix";
	rename -uid "FC2B77DF-2C47-2D4C-3741-05943240C6BF";
	setAttr ".re" -type "float2" 224 367 ;
	setAttr ".of" -type "float2" 0.83296204 0.49034119 ;
createNode noise -n "MaterialCurrantCordialInterfaces";
	rename -uid "A1F5F9A2-1244-1A38-9695-8A9F910D2625";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.125;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCurrantCordialInterfacesMatrix";
	rename -uid "98C477A0-6A46-CF09-20B8-57BC045D1132";
	setAttr ".re" -type "float2" 19 31 ;
	setAttr ".of" -type "float2" 0.37309265 0.33032227 ;
createNode ramp -n "MaterialCurrantCordialSection";
	rename -uid "001B6622-6241-A46D-C007-9980BADBB395";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialCurrantCordialUpper";
	rename -uid "3C6628CA-CB49-4A5B-1597-A2927F3D0A9C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialCurrantCordialLower";
	rename -uid "9E4FA838-9244-9613-ECF6-47A6370173B8";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialCurrantCordialEnclosedRim";
	rename -uid "1CB2D417-1348-7F16-AD21-F1A424562DA5";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialCurrantCordialInclusion";
	rename -uid "3B1D152D-614C-F83E-2724-E79CEEBC0BC4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialCurrantCordialSolution";
	rename -uid "4E1339A6-9E49-A075-BFDF-F6B26042A702";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCurrantCordialSolution0";
	rename -uid "940500C4-5E46-D429-0C6D-79BA583BA685";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialCurrantCordialSolution1";
	rename -uid "9FBA5B0D-3D40-CCA0-273B-18B88D74D5F9";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCurrantCordialSolution2";
	rename -uid "BE6214EB-9341-10B0-3AFF-6EBB2740243C";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialCurrantCordialSolution3";
	rename -uid "4DB5179F-D74F-3E8F-FC52-08BBDAC93F3D";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialCurrantCordialDepth";
	rename -uid "33278EC5-FD4F-0764-6A92-F2BBACD15992";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCurrantCordialDepth0";
	rename -uid "3A2949B7-9C47-3135-AEFE-31AC42705F47";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialCurrantCordialDepth1";
	rename -uid "B6180A10-214B-8A87-451A-58BDB358C44B";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialCurrantCordialDepth2";
	rename -uid "9F8A1C9F-B045-3BAD-575F-5F955E4A718C";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialCurrantCordialStretch";
	rename -uid "472D3515-4146-9DBF-8268-3EAFCD748761";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 7;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCurrantCordialStretchMatrix";
	rename -uid "3BB0981A-2542-118A-6131-F29D0A7C06EB";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.25524902 0.17819214 ;
createNode plusMinusAverage -n "MaterialCurrantCordialTwist";
	rename -uid "4FC93F8F-D74A-C2D0-5344-B29E0511AFD6";
	setAttr -s 5 ".i1[4]"  0.057;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCurrantCordialTwist0";
	rename -uid "D8A6F6CF-5442-5BBD-B67E-15A0B5C185BD";
	setAttr ".i2" 0.67;
createNode multDL -n "MaterialCurrantCordialTwist1";
	rename -uid "1664DB74-BB48-5671-F33E-89BE4BB04CB2";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialCurrantCordialTwist2";
	rename -uid "0E30B56E-F841-02D3-2FA9-19B1D50F642F";
	setAttr ".i2" 0.143;
createNode multDL -n "MaterialCurrantCordialTwist3";
	rename -uid "4C070DD1-DD40-6F9E-8AA8-3BB5DA79521B";
	setAttr ".i2" 0.054;
createNode ramp -n "MaterialCurrantCordialStrings";
	rename -uid "50DF93A2-F749-2A7C-84ED-F8863BF36A5E";
	setAttr ".in" 2;
	setAttr -s 52 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.043250784277915955;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.059012472629547119;
	setAttr ".cel[2].ec" -type "float3" 0.67162693 0.67162693 0.67162693 ;
	setAttr ".cel[3].ep" 0.064948692917823792;
	setAttr ".cel[3].ec" -type "float3" 0.89550257 0.89550257 0.89550257 ;
	setAttr ".cel[4].ep" 0.07190839946269989;
	setAttr ".cel[4].ec" -type "float3" 0.57312167 0.57312167 0.57312167 ;
	setAttr ".cel[5].ep" 0.088898271322250366;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.11738041788339615;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.13223300874233246;
	setAttr ".cel[7].ec" -type "float3" 0.68315852 0.68315852 0.68315852 ;
	setAttr ".cel[8].ep" 0.1378268301486969;
	setAttr ".cel[8].ec" -type "float3" 0.910878 0.910878 0.910878 ;
	setAttr ".cel[9].ep" 0.14438511431217194;
	setAttr ".cel[9].ec" -type "float3" 0.58296192 0.58296192 0.58296192 ;
	setAttr ".cel[10].ep" 0.16039504110813141;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.23004133999347687;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.23967604339122772;
	setAttr ".cel[12].ec" -type "float3" 0.65079653 0.65079653 0.65079653 ;
	setAttr ".cel[13].ep" 0.24330469965934753;
	setAttr ".cel[13].ec" -type "float3" 0.86772871 0.86772871 0.86772871 ;
	setAttr ".cel[14].ep" 0.24755899608135223;
	setAttr ".cel[14].ec" -type "float3" 0.55534637 0.55534637 0.55534637 ;
	setAttr ".cel[15].ep" 0.25794443488121033;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.34291636943817139;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.35901394486427307;
	setAttr ".cel[17].ec" -type "float3" 0.70023459 0.70023459 0.70023459 ;
	setAttr ".cel[18].ep" 0.3650766909122467;
	setAttr ".cel[18].ec" -type "float3" 0.93364614 0.93364614 0.93364614 ;
	setAttr ".cel[19].ep" 0.37218472361564636;
	setAttr ".cel[19].ec" -type "float3" 0.59753352 0.59753352 0.59753352 ;
	setAttr ".cel[20].ep" 0.38953667879104614;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.41983291506767273;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.4340568482875824;
	setAttr ".cel[22].ec" -type "float3" 0.63004035 0.63004035 0.63004035 ;
	setAttr ".cel[23].ep" 0.43941393494606018;
	setAttr ".cel[23].ec" -type "float3" 0.8400538 0.8400538 0.8400538 ;
	setAttr ".cel[24].ep" 0.44569462537765503;
	setAttr ".cel[24].ec" -type "float3" 0.53763443 0.53763443 0.53763443 ;
	setAttr ".cel[25].ep" 0.46102693676948547;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.53251880407333374;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.54354077577590942;
	setAttr ".cel[27].ec" -type "float3" 0.55673653 0.55673653 0.55673653 ;
	setAttr ".cel[28].ep" 0.54769188165664673;
	setAttr ".cel[28].ec" -type "float3" 0.74231535 0.74231535 0.74231535 ;
	setAttr ".cel[29].ep" 0.55255872011184692;
	setAttr ".cel[29].ec" -type "float3" 0.47508183 0.47508183 0.47508183 ;
	setAttr ".cel[30].ep" 0.56443947553634644;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.64302533864974976;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.65341252088546753;
	setAttr ".cel[32].ec" -type "float3" 0.57171392 0.57171392 0.57171392 ;
	setAttr ".cel[33].ep" 0.65732461214065552;
	setAttr ".cel[33].ec" -type "float3" 0.76228523 0.76228523 0.76228523 ;
	setAttr ".cel[34].ep" 0.66191112995147705;
	setAttr ".cel[34].ec" -type "float3" 0.48786256 0.48786256 0.48786256 ;
	setAttr ".cel[35].ep" 0.67310774326324463;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.73026323318481445;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.74604851007461548;
	setAttr ".cel[37].ec" -type "float3" 0.57629025 0.57629025 0.57629025 ;
	setAttr ".cel[38].ep" 0.75199365615844727;
	setAttr ".cel[38].ec" -type "float3" 0.76838702 0.76838702 0.76838702 ;
	setAttr ".cel[39].ep" 0.75896376371383667;
	setAttr ".cel[39].ec" -type "float3" 0.4917677 0.4917677 0.4917677 ;
	setAttr ".cel[40].ep" 0.77597910165786743;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.84638911485671997;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.85959154367446899;
	setAttr ".cel[42].ec" -type "float3" 0.59565926 0.59565926 0.59565926 ;
	setAttr ".cel[43].ep" 0.86456388235092163;
	setAttr ".cel[43].ec" -type "float3" 0.7942124 0.7942124 0.7942124 ;
	setAttr ".cel[44].ep" 0.87039351463317871;
	setAttr ".cel[44].ec" -type "float3" 0.50829589 0.50829589 0.50829589 ;
	setAttr ".cel[45].ep" 0.88462471961975098;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.93576925992965698;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.94934654235839844;
	setAttr ".cel[47].ec" -type "float3" 0.6134553 0.6134553 0.6134553 ;
	setAttr ".cel[48].ep" 0.9544600248336792;
	setAttr ".cel[48].ec" -type "float3" 0.81794041 0.81794041 0.81794041 ;
	setAttr ".cel[49].ep" 0.96045517921447754;
	setAttr ".cel[49].ec" -type "float3" 0.52348191 0.52348191 0.52348191 ;
	setAttr ".cel[50].ep" 0.97509044408798218;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 1;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialCurrantCordialRopes";
	rename -uid "69404942-2648-B74A-5843-77978D6EF4E9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCurrantCordialRopes0";
	rename -uid "D811965C-A248-0065-10D0-759FA249FBC7";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialCurrantCordialRopes1";
	rename -uid "B30DEAC0-3944-6CFC-634B-38843A5F9F0C";
	setAttr ".i2" 0.3;
createNode multDL -n "MaterialCurrantCordialRopes2";
	rename -uid "C93C4578-9A48-520B-5F9F-2CB2188FDC75";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "MaterialCurrantCordialThick";
	rename -uid "F78B17C5-7649-66D5-C2B5-8B939EAFD380";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCurrantCordialThick0";
	rename -uid "01D2797C-914F-5ED5-89D3-93AA8DEBEB60";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialCurrantCordialThick1";
	rename -uid "69671906-4B45-A42F-285C-6088FEBE1F8C";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialCurrantCordialThick2";
	rename -uid "241BD101-5D43-1329-BC9C-BF8FF6FFD165";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialCurrantCordialAbsorption";
	rename -uid "2346E749-CE4D-8CAD-290D-50A305B1EF25";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCurrantCordialAbsorption0";
	rename -uid "5D4CA672-5247-E06A-6F89-7A8BFD1AFCE5";
	setAttr ".i2" 0.47;
createNode multDL -n "MaterialCurrantCordialAbsorption1";
	rename -uid "B73E8F27-B74E-EEC4-F2F3-E4A9127B6E3D";
	setAttr ".i2" 0.53;
createNode plusMinusAverage -n "MaterialCurrantCordialTravel";
	rename -uid "BA80ED6E-1642-8DEB-1096-FBB06C0DE789";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCurrantCordialTravel0";
	rename -uid "6F5270C4-3849-54EB-4997-8B886FDD3711";
	setAttr ".i2" 0.68;
createNode multDL -n "MaterialCurrantCordialTravel1";
	rename -uid "A48A9FEB-A14A-23DB-6435-5DB26C73BD40";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialCurrantCordialTravel2";
	rename -uid "8BCD6E9F-7A4A-8A29-BEB9-11BAA409224B";
	setAttr ".i2" 0.07;
createNode plusMinusAverage -n "MaterialCurrantCordialPores";
	rename -uid "2AEC9999-BE42-ADEB-792A-C8B3ECA87C3A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCurrantCordialPores0";
	rename -uid "51B37713-2645-2997-D75B-2395BD57A995";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialCurrantCordialPores1";
	rename -uid "4DE67085-9D48-7033-EDCC-69A92FD7A484";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialCurrantCordialPores2";
	rename -uid "E72F420C-414A-45DD-EB6A-5295E009A879";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialCurrantCordialPores3";
	rename -uid "02933597-C84D-5AE2-6C7B-B583282014A8";
	setAttr ".i2" 0.15;
createNode ramp -n "MaterialCurrantCordialBody";
	rename -uid "B9F9E170-F143-F1C0-C487-72A1F64B4ED2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.053735912 0.0040334444 0.011932272 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.13189666 0.0073010782 0.026729709 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.21699221 0.010862261 0.041536089 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.25015828 0.012983033 0.046665087 ;
createNode ramp -n "MaterialCurrantCordialFinish";
	rename -uid "6DCFC9DD-C043-3537-770B-16A6C56A0759";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.21699999 0.21699999 0.21699999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.14049999 0.14049999 0.14049999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
createNode ramp -n "MaterialCurrantCordialFieldSection";
	rename -uid "F06FC6EC-1149-2730-B46C-36B25EF3F2DE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCurrantCordial";
	rename -uid "4C3D4B84-EC42-4ED2-17B8-F497781341B8";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 2.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 17 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.28 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.096 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3980000019073486;
	setAttr ".transmission" 0.63999998569488525;
	setAttr ".transmission_depth" 1.04;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [4.3, 8.1, 2.6], \"composition\": \"Water + dark fruit syrup + crushed fruit solids\", \"depthCm\": 2.6, \"digest\": \"11379fda4aed2dd38f5199dcb7ce6bfaf7705d5d55ceed9a81fddaef0f17b28b\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.096, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 8.1, \"high\": 0.217, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.398, \"key\": \"CurrantCordial\", \"largeMm\": 17.0, \"liquid\": true, \"loading\": 0.125, \"low\": 0.064, \"midMm\": 2.28, \"name\": \"Blackcurrant cordial\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"dark fruit syrup\", \"crushed fruit solids\"], \"phase\": \"liquid\", \"placement\": \"Small fluted bottle and syrup drape\", \"process\": \"cords\", \"settings\": {\"contrast\": 0.844, \"referenceDepthCm\": 1.04, \"scatter\": 0.165, \"transmission\": 0.64}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 5.88, \"structure\": \"Viscous purple laminae with light edges\", \"tones\": [\"10060b\", \"2b0717\", \"5b0c2b\", \"891e3d\"], \"uuid\": \"934a3a24-5087-5792-8d39-19144f9b721b\", \"widthCm\": 4.3}");
createNode ramp -n "MaterialCurrantCordialCloudiness";
	rename -uid "62B9533B-4146-7ED4-FE0A-199AC27A3873";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.033 0.033 0.033 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.082500003 0.082500003 0.082500003 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.017261719 0.00060662371 0.0039860094 ;
createNode shadingEngine -n "MaterialCurrantCordialCasting";
	rename -uid "DCFC75EA-5046-CB97-91FE-AF94D70DE6E3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo18";
	rename -uid "AC538149-CC49-AE23-5CDE-CA8123161B8C";
createNode polyCube -n "polyCube18";
	rename -uid "7E2A6FB8-324A-F1A1-FC7D-E1A5C09FF6C1";
	setAttr ".w" 4.3;
	setAttr ".h" 2.6;
	setAttr ".d" 8.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel18";
	rename -uid "32F722FE-BE49-CE5B-6B0C-00ADF2C1643B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCurrantCordialRead";
	rename -uid "C74DB57B-5648-F37F-7855-5EBFCC95FEEF";
	setAttr ".i1" -type "float3" 0.07114692 0.17198357 1 ;
createNode ramp -n "MaterialBrandyGoldTransverse";
	rename -uid "0557388A-8544-F5BD-615F-48BDEEAA1168";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBrandyGoldTransverseFrame";
	rename -uid "DDB47DEC-654D-9C47-EA11-D3B123E83DA7";
createNode ramp -n "MaterialBrandyGoldUpward";
	rename -uid "97765A63-3941-381D-E2BB-30B38E6B7FB8";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBrandyGoldUpwardFrame";
	rename -uid "C698070A-0C4C-4897-12EB-ABB749A15737";
createNode noise -n "MaterialBrandyGoldStrata";
	rename -uid "D062994A-304F-C6A1-2F1E-9CB627E6A342";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrandyGoldStrataMatrix";
	rename -uid "28BB3730-DC4B-553E-8133-9EAAA7C886BE";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.28144836 0.063247681 ;
createNode noise -n "MaterialBrandyGoldTurbidity";
	rename -uid "3724972C-624B-9F52-1087-45B2C40B88D4";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrandyGoldTurbidityMatrix";
	rename -uid "EB512A31-684C-3104-4867-4DAEDB3D0FD0";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.71232605 0.22891235 ;
createNode noise -n "MaterialBrandyGoldFine";
	rename -uid "3324FC0E-8E44-B0A1-8B3F-859BE4D8180C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrandyGoldFineMatrix";
	rename -uid "1A445B80-4F40-285F-E492-698D1457403F";
	setAttr ".re" -type "float2" 638 641 ;
	setAttr ".of" -type "float2" 0.65655518 0.79542542 ;
createNode noise -n "MaterialBrandyGoldInterfaces";
	rename -uid "E69BE0E0-7248-6207-A474-A68CD1A10FCE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.090000003576278687;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBrandyGoldInterfacesMatrix";
	rename -uid "8E717BA8-9D44-6E96-1524-8D8A8715F63E";
	setAttr ".re" -type "float2" 46 47 ;
	setAttr ".of" -type "float2" 0.36430359 0.19523621 ;
createNode ramp -n "MaterialBrandyGoldSection";
	rename -uid "663E79D6-BE40-8DD4-09DC-DEADB26F0421";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialBrandyGoldUpper";
	rename -uid "73B74E69-9342-8690-D557-9190F21AC172";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialBrandyGoldLower";
	rename -uid "095515B3-CA4A-7C7D-BAFB-62B7EC67071D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialBrandyGoldEnclosedRim";
	rename -uid "1128BD7B-404F-69B0-EF09-D687A4AF41E2";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialBrandyGoldInclusion";
	rename -uid "2E7D9DFC-014B-23CB-8A00-82BC10858DA4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialBrandyGoldSolution";
	rename -uid "92FBFC45-AB41-C659-B5A2-148278C130F8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBrandyGoldSolution0";
	rename -uid "A2309535-5043-0CF8-3BE7-259D9DA0A6EC";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialBrandyGoldSolution1";
	rename -uid "D6BF7976-C846-3930-EDD5-31AA3C29AD43";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialBrandyGoldSolution2";
	rename -uid "CB9B86E7-F647-AEF5-B3B0-C6B14E136477";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialBrandyGoldSolution3";
	rename -uid "DE4C231E-F04D-55CE-38AD-6EA8094F0B37";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialBrandyGoldDepth";
	rename -uid "9FEB1088-7048-CA9A-B4CE-DEBB1D238F28";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrandyGoldDepth0";
	rename -uid "521F49EB-9044-1E84-906C-7E8D1FE7F163";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialBrandyGoldDepth1";
	rename -uid "1E7C568C-C34A-36A8-CECA-78866B26A2CE";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBrandyGoldDepth2";
	rename -uid "AB0B6FF0-F845-C7DD-DC84-AE9AC48375FB";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialBrandyGoldWisps";
	rename -uid "5B0C7419-8C40-53DD-F2B2-EE83C3160C54";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBrandyGoldWispsMatrix";
	rename -uid "4909D773-244E-4378-5BB9-41ABF9FF48DB";
	setAttr ".re" -type "float2" 23 12 ;
	setAttr ".of" -type "float2" 0.82365417 0.49932861 ;
createNode plusMinusAverage -n "MaterialBrandyGoldInfusion";
	rename -uid "38371F04-DD49-3FE1-0D4D-CE82FC2D6C06";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBrandyGoldInfusion0";
	rename -uid "2641CE6F-2843-2EAC-2C02-6D828A1AAF1C";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialBrandyGoldInfusion1";
	rename -uid "0A0EF87C-164C-E80E-95E3-4AAEAA7ED601";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialBrandyGoldInfusion2";
	rename -uid "80E8E82D-5F4A-F1E8-3E82-ABB5974E0D8D";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialBrandyGoldLens";
	rename -uid "2AF37FF0-D74C-E220-EBEA-7D96734A4A7C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBrandyGoldLens0";
	rename -uid "23581B2D-4048-7801-68D2-988F18ED4F1E";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialBrandyGoldLens1";
	rename -uid "2640040D-7245-EA43-DB64-5FA7F58FF413";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialBrandyGoldBalm";
	rename -uid "21A02ADF-624B-64FB-8284-D784EF14DECD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBrandyGoldBalm0";
	rename -uid "C9E68326-2643-BEC9-8900-298513A7F5DA";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialBrandyGoldBalm1";
	rename -uid "7F01854D-9E4A-9A83-C0CE-43B4F8B8196A";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialBrandyGoldBalm2";
	rename -uid "5E5B68B2-CE44-8B2F-7A6D-2A80CD0EE971";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialBrandyGoldBalm3";
	rename -uid "13653D1E-E14E-6023-D042-74B7AEC60733";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialBrandyGoldBody";
	rename -uid "B7510860-AC41-074E-D37E-C595F4D6D060";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.39175415 0.18902679 0.036029059 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.62079525 0.29973334 0.05534083 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.76206577 0.40184915 0.077213004 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.79129791 0.43965718 0.088655584 ;
createNode ramp -n "MaterialBrandyGoldFinish";
	rename -uid "F382672F-0043-1C96-9D2C-539D85BD5FAE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.123 0.123 0.123 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.077500001 0.077500001 0.077500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.032000002 0.032000002 0.032000002 ;
createNode ramp -n "MaterialBrandyGoldFieldSection";
	rename -uid "E40E6FCD-9E44-C69E-2E99-109560BEA53F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBrandyGold";
	rename -uid "24A55312-CE44-8094-062D-D08AD06DA788";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 6.44 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 39 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.11 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.152 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3580000400543213;
	setAttr ".transmission" 0.93999999761581421;
	setAttr ".transmission_depth" 4.77;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [9.7, 11.2, 6.44], \"composition\": \"Water + ethanol + cask extract\", \"depthCm\": 6.44, \"digest\": \"826122b6779f6d700b40f99c79dd3022e65ce37a655dfcc2f6c69c01a26d1c8d\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.152, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 11.2, \"high\": 0.123, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.358, \"key\": \"BrandyGold\", \"largeMm\": 39.0, \"liquid\": true, \"loading\": 0.09, \"low\": 0.032, \"midMm\": 2.11, \"name\": \"Mature brandy\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"cask extract\"], \"phase\": \"liquid\", \"placement\": \"Bulb of decanter\", \"process\": \"clear\", \"settings\": {\"contrast\": 0.647, \"referenceDepthCm\": 4.77, \"scatter\": 0.022, \"transmission\": 0.94}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.2, \"structure\": \"Gentle optical depth gradient through clear bronze\", \"tones\": [\"69320a\", \"a35511\", \"cf822a\", \"e6b154\"], \"uuid\": \"bf5cebf6-2c1e-5b23-ba0b-5c3fd69759ed\", \"widthCm\": 9.7}");
createNode ramp -n "MaterialBrandyGoldCloudiness";
	rename -uid "FBE786C1-AB48-7D3E-C2F5-F89DFD5F388D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0044 0.0044 0.0044 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.013727129 0.0049110153 0.00050937408 ;
createNode shadingEngine -n "MaterialBrandyGoldCasting";
	rename -uid "7D10824D-DB43-1DD8-BA47-3B9D8345C8D6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo19";
	rename -uid "D4EA8A86-074F-FFBB-BFF2-61B50BE2C5C5";
createNode polyCube -n "polyCube19";
	rename -uid "57368112-944E-EFE9-D160-2DBF0676ADB3";
	setAttr ".w" 9.7;
	setAttr ".h" 6.44;
	setAttr ".d" 11.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel19";
	rename -uid "FB6384A8-BF43-5D85-6D7F-22A3CC32A66A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBrandyGoldRead";
	rename -uid "3B7EEF0F-3846-80A9-EE2D-CFB81EC6E77D";
	setAttr ".i1" -type "float3" 0.040276609 0.077475287 1 ;
createNode ramp -n "MaterialJuniperSpiritTransverse";
	rename -uid "0F63C47A-6549-8513-315C-888031C7CF55";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialJuniperSpiritTransverseFrame";
	rename -uid "3A53A75A-6946-C1A6-6AE3-2195A2137685";
createNode ramp -n "MaterialJuniperSpiritUpward";
	rename -uid "BEB69518-D543-602E-CE88-D1A5629BBC2F";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialJuniperSpiritUpwardFrame";
	rename -uid "F22AAB18-C047-2119-06F8-EFB2A2423B04";
createNode noise -n "MaterialJuniperSpiritStrata";
	rename -uid "2C1B6D5E-D440-59C8-362C-28B1B189B2F6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJuniperSpiritStrataMatrix";
	rename -uid "B947292A-4548-04EE-32E9-ACB332C84586";
	setAttr ".of" -type "float2" 0.41239929 0.71539307 ;
createNode noise -n "MaterialJuniperSpiritTurbidity";
	rename -uid "F1151253-1A4C-BB6D-7E4F-15A854182D6B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJuniperSpiritTurbidityMatrix";
	rename -uid "117E3DE0-BC44-6773-EE97-D1B0CB725397";
	setAttr ".re" -type "float2" 13 15 ;
	setAttr ".of" -type "float2" 0.82052612 0.173172 ;
createNode noise -n "MaterialJuniperSpiritFine";
	rename -uid "B062A07C-4248-34E3-96DF-E39F3DBDC11E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJuniperSpiritFineMatrix";
	rename -uid "8B430CAA-754A-80B8-6735-878775175436";
	setAttr ".re" -type "float2" 631 1175 ;
	setAttr ".of" -type "float2" 0.7883606 0.7938385 ;
createNode noise -n "MaterialJuniperSpiritInterfaces";
	rename -uid "3F9E4E2B-F447-21DD-8DEE-B19607C43956";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 5;
	setAttr ".d" 0.079999998211860657;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialJuniperSpiritInterfacesMatrix";
	rename -uid "BDC8C300-9845-055F-FBCC-D590B17A2D98";
	setAttr ".re" -type "float2" 10 19 ;
	setAttr ".of" -type "float2" 0.21624756 0.16766357 ;
createNode ramp -n "MaterialJuniperSpiritSection";
	rename -uid "E6D609AB-514B-A3D0-BEFC-5CA8C5C93A4E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialJuniperSpiritUpper";
	rename -uid "232C2E53-AF40-8A1D-47AC-1D8B52947706";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialJuniperSpiritLower";
	rename -uid "876C7ADF-3348-9A7D-C2B1-F991BBC1B0E6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialJuniperSpiritEnclosedRim";
	rename -uid "8574CFB6-E544-0895-A9B3-4FBAA1AF3D2E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialJuniperSpiritInclusion";
	rename -uid "F759836B-D340-AEAF-5AAF-57A9AC1696C2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialJuniperSpiritSolution";
	rename -uid "75F5AAD4-0C46-19C2-4A40-9B9AC341F0B0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialJuniperSpiritSolution0";
	rename -uid "77612F04-5D4F-9774-16D3-5989F7F85375";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialJuniperSpiritSolution1";
	rename -uid "A62615E5-4C4D-F39A-5299-EE953EE90AFC";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialJuniperSpiritSolution2";
	rename -uid "F7B1793A-0144-813D-DA3C-F0882A618FE9";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialJuniperSpiritSolution3";
	rename -uid "2EB16403-F949-567A-9ADF-339EAFC60834";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialJuniperSpiritDepth";
	rename -uid "2A6A4AB7-7646-C845-ADB2-91AF521E7F16";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialJuniperSpiritDepth0";
	rename -uid "E5661DCD-6243-6ACA-5AD8-ABA91C26384A";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialJuniperSpiritDepth1";
	rename -uid "0E1A6D06-C340-8FA8-F833-4E95F7F24ECB";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialJuniperSpiritDepth2";
	rename -uid "5722BB10-5541-6F11-8D8D-D2B368A7DFA0";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialJuniperSpiritWisps";
	rename -uid "099A44C5-A04B-2920-034B-1DA293A4E30D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJuniperSpiritWispsMatrix";
	rename -uid "3E583205-9743-F310-524F-0AA9C2B980A5";
	setAttr ".re" -type "float2" 50 41 ;
	setAttr ".of" -type "float2" 0.17674255 0.054000854 ;
createNode plusMinusAverage -n "MaterialJuniperSpiritInfusion";
	rename -uid "F95B74C4-D149-F82F-AE95-14A9C850D199";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialJuniperSpiritInfusion0";
	rename -uid "83C8FF04-1D4F-B8B0-26B4-A59BA36C6B64";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialJuniperSpiritInfusion1";
	rename -uid "51FC6339-BA49-82A8-5B5A-B5BCE59C16CC";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialJuniperSpiritInfusion2";
	rename -uid "B368DE4D-474D-B9C8-8A9E-0BAA03AF2A53";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialJuniperSpiritLens";
	rename -uid "8CDA54BE-BA47-7256-99F2-8D93589FDD26";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialJuniperSpiritLens0";
	rename -uid "CFC09D16-094A-85DA-F62D-84A1CCDF57FE";
	setAttr ".i2" 0.907;
createNode multDL -n "MaterialJuniperSpiritLens1";
	rename -uid "56E5559C-5346-39C2-F74D-3283BF53E011";
	setAttr ".i2" 0.093;
createNode plusMinusAverage -n "MaterialJuniperSpiritBalm";
	rename -uid "374A305B-C74F-F83A-C11E-BEA286E806D7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialJuniperSpiritBalm0";
	rename -uid "D04360EB-EA4B-77CE-9ECF-8F99E3AC0266";
	setAttr ".i2" 0.213;
createNode multDL -n "MaterialJuniperSpiritBalm1";
	rename -uid "48932494-BD4D-96B0-A234-82B8C42F1E5E";
	setAttr ".i2" 0.216;
createNode multDL -n "MaterialJuniperSpiritBalm2";
	rename -uid "05B7C9BB-4E4D-5875-C309-7697B186C990";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialJuniperSpiritBalm3";
	rename -uid "678C7F35-EB45-A4F1-A86F-769AE08B745F";
	setAttr ".i2" 0.311;
createNode ramp -n "MaterialJuniperSpiritBody";
	rename -uid "83B50A7D-8F46-8317-9CF9-859EEA9C856A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.72957873 0.74804276 0.69684583 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.83025151 0.83642596 0.77624851 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.89830148 0.89440346 0.83189118 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.91309863 0.90466118 0.84687322 ;
createNode ramp -n "MaterialJuniperSpiritFinish";
	rename -uid "1586C500-C94E-D39A-59E4-4AB394428608";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.097999997 0.097999997 0.097999997 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.057999998 0.057999998 0.057999998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
createNode ramp -n "MaterialJuniperSpiritFieldSection";
	rename -uid "505C7596-9F45-869E-CD5A-A8B03501E240";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialJuniperSpirit";
	rename -uid "FD9FDD5A-5940-E283-E020-87A59F076E40";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.67 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 29 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.39 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.111 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3569999933242798;
	setAttr ".transmission" 0.99699997901916504;
	setAttr ".transmission_depth" 12.08;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [7.0, 15.0, 4.67], \"composition\": \"Water + ethanol + juniper extract\", \"depthCm\": 4.67, \"digest\": \"0d7c4a533f4668292ebbf6fab91cc3c08d82e3603bd60c5c26b09e38e3be4a54\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.111, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 15.0, \"high\": 0.098, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.357, \"key\": \"JuniperSpirit\", \"largeMm\": 29.0, \"liquid\": true, \"loading\": 0.08, \"low\": 0.018, \"midMm\": 1.39, \"name\": \"Clear gin\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"juniper extract\"], \"phase\": \"liquid\", \"placement\": \"Tavern bottle, glass colour separate\", \"process\": \"clear\", \"settings\": {\"contrast\": 0.423, \"referenceDepthCm\": 12.08, \"scatter\": 0.01, \"transmission\": 0.997}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.63, \"structure\": \"Nearly colourless section under glass\", \"tones\": [\"b4beb7\", \"cbd2c8\", \"e5e9dc\", \"f5f4ed\"], \"uuid\": \"2488256b-1313-5734-b98d-23985f4b1454\", \"widthCm\": 7.0}");
createNode ramp -n "MaterialJuniperSpiritCloudiness";
	rename -uid "FA64058D-7B45-B59A-0832-AD8CED6DFC0F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0020000001 0.0020000001 0.0020000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.0049999999 0.0049999999 0.0049999999 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.0078353779 0.0081484653 0.0071569351 ;
createNode shadingEngine -n "MaterialJuniperSpiritCasting";
	rename -uid "CD202EC6-CD46-54FE-125D-39AF848DF4DB";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo20";
	rename -uid "548D848A-3C49-0119-0544-1A8DF8949D68";
createNode polyCube -n "polyCube20";
	rename -uid "4E387CB2-A842-56F9-503D-90AFD5CDC0C3";
	setAttr ".w" 7;
	setAttr ".h" 4.67;
	setAttr ".d" 15;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel20";
	rename -uid "34F7302D-F640-92F0-2167-C99459E34C88";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialJuniperSpiritRead";
	rename -uid "44260D0A-2B46-BE5F-F3CE-669AF0209FDE";
	setAttr ".i1" -type "float3" 0.12646934 0.041847616 1 ;
createNode ramp -n "MaterialSloeSpiritTransverse";
	rename -uid "D40CCF0C-4141-7C8E-3C96-5C9E1602B50F";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSloeSpiritTransverseFrame";
	rename -uid "BE4063D2-844A-BC05-4542-32B452CFDAFB";
createNode ramp -n "MaterialSloeSpiritUpward";
	rename -uid "15049A95-0546-D172-5D99-49BA96A00919";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSloeSpiritUpwardFrame";
	rename -uid "2F4C3BA0-5248-0AC9-0963-E79E1AA1EB25";
createNode noise -n "MaterialSloeSpiritStrata";
	rename -uid "613DA398-4B40-A87A-8185-F9806B284FF2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSloeSpiritStrataMatrix";
	rename -uid "BA89D904-6D47-FA0D-BB9D-B8AFD7538249";
	setAttr ".of" -type "float2" 0.43740845 0.89801025 ;
createNode noise -n "MaterialSloeSpiritTurbidity";
	rename -uid "B41C4C4C-4948-B6D6-0EE2-71AC916F00C8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSloeSpiritTurbidityMatrix";
	rename -uid "79ED0398-EA46-1088-6B45-FD9B27F31292";
	setAttr ".re" -type "float2" 32 33 ;
	setAttr ".of" -type "float2" 0.28034973 0.65010071 ;
createNode noise -n "MaterialSloeSpiritFine";
	rename -uid "10EEC50C-C844-8F1C-29EB-50819F694043";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSloeSpiritFineMatrix";
	rename -uid "A2BD6FAF-5149-83C0-D8A9-71B687926ABD";
	setAttr ".re" -type "float2" 232 413 ;
	setAttr ".of" -type "float2" 0.18553162 0.28407288 ;
createNode noise -n "MaterialSloeSpiritInterfaces";
	rename -uid "59C68AE7-CE4C-B216-3338-7C97B5FA10D9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.23399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSloeSpiritInterfacesMatrix";
	rename -uid "41B1671C-804A-9FEC-AC18-A58D442DAE0F";
	setAttr ".re" -type "float2" 62 111 ;
	setAttr ".of" -type "float2" 0.081802368 0.15161133 ;
createNode ramp -n "MaterialSloeSpiritSection";
	rename -uid "C3759C86-E547-6D71-1BBC-6395F78DA369";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialSloeSpiritUpper";
	rename -uid "B34AE45E-CB42-B1AC-C753-D8B218274009";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialSloeSpiritLower";
	rename -uid "14B37B57-8E4A-B594-578E-41B5E150B916";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialSloeSpiritEnclosedRim";
	rename -uid "63613FCE-DE4E-FF82-19DF-84B17A1BF58D";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialSloeSpiritInclusion";
	rename -uid "EF8D8452-3045-B281-F06B-45919A791135";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialSloeSpiritSolution";
	rename -uid "C3CB5D40-F14D-4721-3823-75A0C8DB6FBE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSloeSpiritSolution0";
	rename -uid "4C884733-554A-0877-454E-78A1E83106E2";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialSloeSpiritSolution1";
	rename -uid "73DB5F6C-AC47-23AF-D881-56AAFB2ED300";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSloeSpiritSolution2";
	rename -uid "7795AB60-324C-7526-0D21-24A22370CDD2";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialSloeSpiritSolution3";
	rename -uid "2784FDF7-8B48-A69E-9AB4-4CAAE76D7ADD";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialSloeSpiritDepth";
	rename -uid "CD7D78DF-794E-EB3F-D2F6-DC8C5719F81E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSloeSpiritDepth0";
	rename -uid "D40F4857-7142-E9E2-D9BB-7D8F13A4916D";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialSloeSpiritDepth1";
	rename -uid "A05C0AB4-6A42-D574-3FE1-CE883911D941";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSloeSpiritDepth2";
	rename -uid "89BA5C17-2E48-91A7-CAFB-D7B3025F76E0";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialSloeSpiritCloud";
	rename -uid "710CBB7C-C747-29CC-D1AE-41B59B68CDD9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSloeSpiritCloudMatrix";
	rename -uid "B121DCF5-C345-A39C-F2BF-B1890D4EB5E0";
	setAttr ".re" -type "float2" 45 137 ;
	setAttr ".of" -type "float2" 0.59536743 0.9221344 ;
createNode noise -n "MaterialSloeSpiritSuspended";
	rename -uid "A14C4355-2E49-34A7-6211-A29264C83E7A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.23399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSloeSpiritSuspendedMatrix";
	rename -uid "018E9C65-FE43-4C34-720C-3BA7C92DB5B9";
	setAttr ".re" -type "float2" 205 148 ;
	setAttr ".of" -type "float2" 0.32749939 0.71946716 ;
createNode plusMinusAverage -n "MaterialSloeSpiritLowerCloud";
	rename -uid "83B6FA29-4249-ED70-D6CD-A180064696CB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSloeSpiritLowerCloud0";
	rename -uid "FF3F2850-8A4A-25F9-878A-49BD0394D337";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialSloeSpiritLowerCloud1";
	rename -uid "EA81C49A-A941-D97B-CF18-1787C153CA75";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialSloeSpiritLowerCloud2";
	rename -uid "9EFA3B2F-3A4A-C42F-7572-7C94FEF32A59";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialSloeSpiritSediment";
	rename -uid "7186AD01-4C46-B47B-520E-01B85132E895";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSloeSpiritSediment0";
	rename -uid "5ADA81EB-0A44-9BED-5C0C-85A525B6A131";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSloeSpiritSediment1";
	rename -uid "9C3EEF61-CA49-AC79-BCD6-4A816C1D819A";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialSloeSpiritSediment2";
	rename -uid "BF0F9570-4A41-C3C1-C815-89B80BBA1BCF";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialSloeSpiritSediment3";
	rename -uid "A14A2032-1747-ABA6-DDBB-278EBE113972";
	setAttr ".i2" 0.133;
createNode multDL -n "MaterialSloeSpiritDregs";
	rename -uid "1AEF9F7B-9742-F28E-62C2-D2A20396450C";
createNode plusMinusAverage -n "MaterialSloeSpiritTransmitted";
	rename -uid "97336483-934F-413F-8614-559366AC700E";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSloeSpiritTransmitted0";
	rename -uid "34A2B517-6147-EB41-6D24-199994B5CAD5";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialSloeSpiritTransmitted1";
	rename -uid "C5B3735A-BD47-39F0-A60E-F6850547F21A";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialSloeSpiritTransmitted2";
	rename -uid "6438A5B3-7246-2C2D-E0AE-ECAB38BAFB90";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialSloeSpiritPath";
	rename -uid "8FE32BE8-3A4E-89E4-6A6C-BF812A66B3E8";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSloeSpiritPath0";
	rename -uid "2A9E7398-3A41-F8F6-38BF-F8A53259AAA9";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialSloeSpiritPath1";
	rename -uid "EEBA0092-A14E-BDC3-9898-5BB3D4D6D96B";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialSloeSpiritSuspendedBody";
	rename -uid "42457C86-B543-6E06-55CC-7D9F3E9667E9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSloeSpiritSuspendedBody0";
	rename -uid "DDDDB8CF-8B47-92E7-D8A0-90A83615B36A";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialSloeSpiritSuspendedBody1";
	rename -uid "35A10790-604E-F13F-89C4-90BA1C623FC7";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialSloeSpiritSuspendedBody2";
	rename -uid "C4D58809-F94F-0DCD-A22A-B2BFB0118090";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialSloeSpiritBody";
	rename -uid "D3FC0407-554A-4171-7F82-C788FC39640A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.10763507 0.010645096 0.015888683 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.22549921 0.019601267 0.0294229 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.31832966 0.0288899 0.039207023 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.35153261 0.034339808 0.042311411 ;
createNode ramp -n "MaterialSloeSpiritFinish";
	rename -uid "E1188B5A-464B-12D4-053F-D3BCE4CC3B22";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.154 0.154 0.154 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.097499996 0.097499996 0.097499996 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.041000001 0.041000001 0.041000001 ;
createNode ramp -n "MaterialSloeSpiritFieldSection";
	rename -uid "D23248D9-E242-9C2D-4299-739C6DA1FC01";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSloeSpirit";
	rename -uid "6A683987-0349-5141-7646-79AD2FFACEFA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4.18 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 31 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.05 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3869999647140503;
	setAttr ".transmission" 0.78100001811981201;
	setAttr ".transmission_depth" 2.28;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [6.5, 13.3, 4.18], \"composition\": \"Water + ethanol + sloe pigment + sugar\", \"depthCm\": 4.18, \"digest\": \"6f50f17aa109e4f98ccf7473335920ece4f2c09d1981623307318908e07cfb88\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.14, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 13.3, \"high\": 0.154, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.387, \"key\": \"SloeSpirit\", \"largeMm\": 31.0, \"liquid\": true, \"loading\": 0.234, \"low\": 0.041, \"midMm\": 1.05, \"name\": \"Sloe gin\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"sloe pigment\", \"sugar\"], \"phase\": \"liquid\", \"placement\": \"Lower bottle, sloe skins distinct\", \"process\": \"grounds\", \"settings\": {\"contrast\": 0.767, \"referenceDepthCm\": 2.28, \"scatter\": 0.061, \"transmission\": 0.781}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 2.84, \"structure\": \"Clear ruby liquid with deep lees at foot\", \"tones\": [\"230612\", \"530b21\", \"79162e\", \"a0343a\"], \"uuid\": \"62c5e41b-1379-5ceb-99c2-8921ee6848e9\", \"widthCm\": 6.5}");
createNode ramp -n "MaterialSloeSpiritCloudiness";
	rename -uid "241AFF12-784C-6F99-11D3-90BAEF6813C0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.0122 0.0122 0.0122 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.0305 0.0305 0.0305 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.011663303 0.00048941479 0.0016665744 ;
createNode shadingEngine -n "MaterialSloeSpiritCasting";
	rename -uid "59D0548E-1142-C25A-A187-E7B294123E6E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo21";
	rename -uid "7643A7D0-C248-AEAE-A838-E7B85E98D65B";
createNode polyCube -n "polyCube21";
	rename -uid "8E6F6D4A-3F40-107D-7B21-F99C399E714D";
	setAttr ".w" 6.5;
	setAttr ".h" 4.18;
	setAttr ".d" 13.3;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel21";
	rename -uid "BE9C518A-8140-A7B9-F327-80B17717A912";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSloeSpiritRead";
	rename -uid "2FA7679D-1449-A23B-1F15-B3A9F98466AF";
	setAttr ".i1" -type "float3" 0.16003561 0.096723527 1 ;
createNode ramp -n "MaterialCloudedWhiskyTransverse";
	rename -uid "366CAD9B-2346-03BE-A223-B2A6E27CFEEF";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCloudedWhiskyTransverseFrame";
	rename -uid "0EE435F0-9940-CE98-5DF1-939673D704D7";
createNode ramp -n "MaterialCloudedWhiskyUpward";
	rename -uid "25E34C02-0748-FBDF-D0DD-F69B695A4594";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCloudedWhiskyUpwardFrame";
	rename -uid "C6EB56EC-6043-3D7C-B466-4AB64A091F08";
createNode noise -n "MaterialCloudedWhiskyStrata";
	rename -uid "7119E3DF-9C45-9DEA-9F1E-FC868AEACCB7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCloudedWhiskyStrataMatrix";
	rename -uid "D58C53B9-1643-A28B-09D1-D6A18BE99B20";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.47476196 0.5005188 ;
createNode noise -n "MaterialCloudedWhiskyTurbidity";
	rename -uid "9C880F1E-7F42-6B35-CECD-14879BC4FDC7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCloudedWhiskyTurbidityMatrix";
	rename -uid "157785A6-6945-8243-3EE7-05BCB32A49E7";
	setAttr ".re" -type "float2" 14 5 ;
	setAttr ".of" -type "float2" 0.99075317 0.60942078 ;
createNode noise -n "MaterialCloudedWhiskyFine";
	rename -uid "F0DE043B-4A4E-34A0-5132-EEA5C4890817";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCloudedWhiskyFineMatrix";
	rename -uid "1E1AE5CC-6E41-C8F0-DC66-29B74AC9A51E";
	setAttr ".re" -type "float2" 91 75 ;
	setAttr ".of" -type "float2" 0.90330505 0.35665894 ;
createNode noise -n "MaterialCloudedWhiskyInterfaces";
	rename -uid "E9CE0167-A94F-606F-5A31-CDB3DAAA9367";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 9;
	setAttr ".d" 0.38299998641014099;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCloudedWhiskyInterfacesMatrix";
	rename -uid "9E991341-BC47-CF2B-2195-8587893C8DA3";
	setAttr ".re" -type "float2" 6 5 ;
	setAttr ".of" -type "float2" 0.55737305 0.95794678 ;
createNode ramp -n "MaterialCloudedWhiskySection";
	rename -uid "B77150EC-7543-A773-DD2F-2D921B19CE0E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialCloudedWhiskyUpper";
	rename -uid "D51C2730-4241-4111-38A2-E1A4C7EF9C2C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialCloudedWhiskyLower";
	rename -uid "4DC30E23-724B-93BB-9B3C-4A98E563A282";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialCloudedWhiskyEnclosedRim";
	rename -uid "DFF59B20-9344-F493-112E-78BC8C4ABD62";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialCloudedWhiskyInclusion";
	rename -uid "0966C55F-B44B-762E-847D-46BD614CA2CB";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialCloudedWhiskySolution";
	rename -uid "98598C67-804C-3761-9741-CA9A04691BBD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCloudedWhiskySolution0";
	rename -uid "0D49CB37-9049-8AED-798F-148DCA775024";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialCloudedWhiskySolution1";
	rename -uid "281033D7-A640-5BD0-5873-F98BD638E5E5";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCloudedWhiskySolution2";
	rename -uid "3823F998-F148-6705-5628-CA9CEB79F4D4";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialCloudedWhiskySolution3";
	rename -uid "6728AADA-484F-8669-F407-E5802DF11C89";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialCloudedWhiskyDepth";
	rename -uid "2CA91E7A-4542-024B-A937-24A8C584506A";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCloudedWhiskyDepth0";
	rename -uid "D80A590A-584F-7017-47BE-E1B7C45F5260";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialCloudedWhiskyDepth1";
	rename -uid "19AD02AD-444E-46D8-CE2A-90B06E752D58";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialCloudedWhiskyDepth2";
	rename -uid "AD2ACC10-8E4A-0260-C171-2EA8104AB590";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialCloudedWhiskyGlobules";
	rename -uid "ACD8B00D-1740-1CAF-C35E-01B5E4AA8C79";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.38299998641014099;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCloudedWhiskyGlobulesMatrix";
	rename -uid "AB5F380A-C340-DF4C-9F18-E9BF6FE18F74";
	setAttr ".re" -type "float2" 130 113 ;
	setAttr ".of" -type "float2" 0.89933777 0.61190796 ;
createNode noise -n "MaterialCloudedWhiskyDispersed";
	rename -uid "12DF1E7E-2F46-D2A4-DC87-C0AEADF09ECB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCloudedWhiskyDispersedMatrix";
	rename -uid "B7ACF356-0648-5700-EA68-9DA55F68EB71";
	setAttr ".re" -type "float2" 27 7 ;
	setAttr ".of" -type "float2" 0.74899292 0.38406372 ;
createNode plusMinusAverage -n "MaterialCloudedWhiskyUnmixed";
	rename -uid "A1113444-9847-C03A-58DF-FB88AD2734CB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCloudedWhiskyUnmixed0";
	rename -uid "F070D06C-7047-440C-C4D8-10B3EC785969";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialCloudedWhiskyUnmixed1";
	rename -uid "8293CD42-BE4F-35DE-51FF-E9A3303DCBEC";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialCloudedWhiskyUnmixed2";
	rename -uid "BE6F2787-F34F-1890-84A2-48B4A6EA9DBA";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialCloudedWhiskyUnmixed3";
	rename -uid "48716CA8-A541-B5F4-9DE3-BE9C8CB0A60D";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialCloudedWhiskyContinuous";
	rename -uid "74022614-BB49-2D0C-2F92-37AEFDE5A149";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCloudedWhiskyContinuous0";
	rename -uid "614F923D-CD42-A032-0618-BEB618474C55";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialCloudedWhiskyContinuous1";
	rename -uid "14E93D5D-5542-751D-82A5-AD9F33020527";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialCloudedWhiskyContinuous2";
	rename -uid "A060F573-6146-74D1-00C8-69ABEEEDCA13";
	setAttr ".i2" 0.33;
createNode multDL -n "MaterialCloudedWhiskyContinuous3";
	rename -uid "4BD7B5B1-5249-6A7B-14D6-269CE9C44BFE";
	setAttr ".i2" 0.2;
createNode ramp -n "MaterialCloudedWhiskyCoils";
	rename -uid "7432D895-5448-D5A5-4CCB-3784ABE947B7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.27799999713897705;
	setAttr ".cel[1].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[2].ep" 0.34299999475479126;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.44100001454353333;
	setAttr ".cel[3].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[4].ep" 0.58399999141693115;
	setAttr ".cel[4].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
createNode blendColors -n "MaterialCloudedWhiskyMarbling";
	rename -uid "DBA27D2C-FD44-E881-2FE3-23B0A293EF92";
createNode plusMinusAverage -n "MaterialCloudedWhiskyOilAndWater";
	rename -uid "8FCAB167-3444-DEF3-265A-2AB2FAA012B1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCloudedWhiskyOilAndWater0";
	rename -uid "A40DA063-C143-92BE-77D5-01BA9B307E08";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialCloudedWhiskyOilAndWater1";
	rename -uid "A48316BC-EF4F-F9CB-1236-C3A90BCA6DCA";
	setAttr ".i2" 0.63;
createNode plusMinusAverage -n "MaterialCloudedWhiskyTurbid";
	rename -uid "E4F13640-3C46-F4C9-B350-1DA5389B0365";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCloudedWhiskyTurbid0";
	rename -uid "150FB7CC-3943-04C9-A546-B792EC9A203F";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialCloudedWhiskyTurbid1";
	rename -uid "F59EE871-9648-4E57-3A54-B5A0ECBC58F9";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialCloudedWhiskyTurbid2";
	rename -uid "AEA4CC8C-E948-9180-A808-7FBF17F6DC1C";
	setAttr ".i2" 0.1;
createNode plusMinusAverage -n "MaterialCloudedWhiskyClarity";
	rename -uid "DC3A2807-B84F-73DC-32AC-118099B5BCB8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCloudedWhiskyClarity0";
	rename -uid "706EC4C3-1544-4D35-93EF-3ABE240D490B";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialCloudedWhiskyClarity1";
	rename -uid "3EF8AF0F-E848-BAB3-38A4-948BE63A7D72";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialCloudedWhiskyClarity2";
	rename -uid "B9D23094-6B4E-9882-5453-A88E1EAF931A";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCloudedWhiskyClarity3";
	rename -uid "E8346CC0-624E-4CD8-11E9-9EB1AB1CADB5";
	setAttr ".i2" 0.16;
createNode ramp -n "MaterialCloudedWhiskyBody";
	rename -uid "1BB58E53-8649-ECE1-27B3-8380780BAC99";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.37072641 0.2134469 0.076782979 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.59337962 0.35873678 0.12509236 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.75673383 0.49201858 0.18133669 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.80695224 0.54572445 0.20863687 ;
createNode ramp -n "MaterialCloudedWhiskyFinish";
	rename -uid "9D4E2907-BC44-899B-D52A-2BB3F82DC38D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.17200001 0.17200001 0.17200001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.112 0.112 0.112 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.052000001 0.052000001 0.052000001 ;
createNode ramp -n "MaterialCloudedWhiskyFieldSection";
	rename -uid "58A44C3A-7B45-07A5-76BB-A0BB511270D3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCloudedWhisky";
	rename -uid "F6C15B3B-DC41-E73E-0E87-2EBB0D55A745";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.33 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 4 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 24 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.17 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.087 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3509999513626099;
	setAttr ".transmission" 0.82999998331069946;
	setAttr ".transmission_depth" 4.36;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [6.33, 6.0, 4.0], \"composition\": \"Water + ethanol + cask oils\", \"depthCm\": 4.0, \"digest\": \"5ab200e59d86293d491d994319fc3f02542c64ba8712b0fb738fdcb0fa69a31f\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.087, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 6.0, \"high\": 0.172, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.351, \"key\": \"CloudedWhisky\", \"largeMm\": 24.0, \"liquid\": true, \"loading\": 0.383, \"low\": 0.052, \"midMm\": 1.17, \"name\": \"Whisky, diluted\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"cask oils\"], \"phase\": \"liquid\", \"placement\": \"Shallow drinking glass\", \"process\": \"marble\", \"settings\": {\"contrast\": 0.712, \"referenceDepthCm\": 4.36, \"scatter\": 0.162, \"transmission\": 0.83}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 3.65, \"structure\": \"Pale amber oil curls in a clearer body\", \"tones\": [\"70421f\", \"9a6226\", \"c38d49\", \"e8c37e\"], \"uuid\": \"dc22c5f5-3f4f-5242-bd6e-91dca9c80b9a\", \"widthCm\": 6.33}");
createNode ramp -n "MaterialCloudedWhiskyCloudiness";
	rename -uid "56F23F38-FC44-AB26-C421-338DC4E7666C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.032400001 0.032400001 0.032400001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.081 0.081 0.081 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.08840736 0.043149609 0.010793402 ;
createNode shadingEngine -n "MaterialCloudedWhiskyCasting";
	rename -uid "135C7E60-9644-35F1-41A9-77A95F7F8050";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo22";
	rename -uid "05B7DC72-D84D-D016-92E4-FFBB456A5A02";
createNode polyCube -n "polyCube22";
	rename -uid "33C15D58-7C4C-07F8-FA95-41A33218218E";
	setAttr ".w" 6.33;
	setAttr ".h" 4;
	setAttr ".d" 6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel22";
	rename -uid "DC5EFE5B-0F4D-07E7-2009-519226E2967C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCloudedWhiskyRead";
	rename -uid "4DB57EA9-244E-D5BB-AD14-D58C8143D90F";
	setAttr ".i1" -type "float3" 0.12757468 0.13926218 1 ;
createNode ramp -n "MaterialMeadClearTransverse";
	rename -uid "B1A85F8F-684E-F43B-0F00-04BE7D4C77A3";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialMeadClearTransverseFrame";
	rename -uid "7281859B-0745-FC64-651A-F98FDA5CE6E0";
createNode ramp -n "MaterialMeadClearUpward";
	rename -uid "598BBCD5-3547-F006-95B6-82A313A44AB4";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialMeadClearUpwardFrame";
	rename -uid "43403054-5F46-54C3-A888-0D9ADEC5C9B2";
createNode noise -n "MaterialMeadClearStrata";
	rename -uid "B00BB824-EF47-B0BA-952B-8984BB77DDF9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMeadClearStrataMatrix";
	rename -uid "1F1CDD91-4B44-81AE-98C9-5CBD7706A5B4";
	setAttr ".of" -type "float2" 0.57022095 0.69593811 ;
createNode noise -n "MaterialMeadClearTurbidity";
	rename -uid "767D6775-1447-A197-754A-F28A34797279";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMeadClearTurbidityMatrix";
	rename -uid "F20978D3-B148-5878-1E44-22AD34AAAF8E";
	setAttr ".re" -type "float2" 13 15 ;
	setAttr ".of" -type "float2" 0.20965576 0.78721619 ;
createNode noise -n "MaterialMeadClearFine";
	rename -uid "9B682911-5A45-B4E8-E268-2D88FCB25AC7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMeadClearFineMatrix";
	rename -uid "A2FDC823-D448-1D4A-58A7-B5B8D827CEA5";
	setAttr ".re" -type "float2" 593 702 ;
	setAttr ".of" -type "float2" 0.18884277 0.03578186 ;
createNode noise -n "MaterialMeadClearInterfaces";
	rename -uid "3D9C24B7-B74A-AB4A-377C-A9AAAD6F6576";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.18700000643730164;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialMeadClearInterfacesMatrix";
	rename -uid "AEB91987-CF4B-CFF3-5772-BAB488479909";
	setAttr ".re" -type "float2" 50 59 ;
	setAttr ".of" -type "float2" 0.15428162 0.073501587 ;
createNode ramp -n "MaterialMeadClearSection";
	rename -uid "BEBCFF63-FD48-CBDE-32B8-6F9EE70F0D1B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialMeadClearUpper";
	rename -uid "60B68FD2-3742-5207-3EF8-79A483E17A0F";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialMeadClearLower";
	rename -uid "DCEA87C1-D348-87BE-A6D5-D2B369CBA412";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialMeadClearEnclosedRim";
	rename -uid "70368B65-6C40-9730-E087-A8A056856666";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialMeadClearInclusion";
	rename -uid "C18235F1-C845-51D6-89C9-578B247B1488";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialMeadClearSolution";
	rename -uid "898AA83A-CB49-2B05-A6A6-769CBB577A56";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMeadClearSolution0";
	rename -uid "0E297E07-1644-1E89-2A29-29B9C713C650";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialMeadClearSolution1";
	rename -uid "228C34AD-3446-669D-B60E-CC9994EB79B3";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialMeadClearSolution2";
	rename -uid "98A4B06A-A249-A21A-B9A1-B596F3FC01EB";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialMeadClearSolution3";
	rename -uid "0A03BD32-5243-7EF0-6A4C-6581036F3845";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialMeadClearDepth";
	rename -uid "617F42E3-4C4F-4180-0F5A-6E9F92D27580";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMeadClearDepth0";
	rename -uid "4E011123-2A4B-B413-9AFF-64A300723ED4";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialMeadClearDepth1";
	rename -uid "5ADD0A43-8645-C507-CD04-F78D79E3A0ED";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialMeadClearDepth2";
	rename -uid "0C57E052-5244-35C5-0C90-318549125AAE";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialMeadClearStretch";
	rename -uid "F5F582AF-F243-81D5-2EA0-72A9AA1EDB1E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMeadClearStretchMatrix";
	rename -uid "2349FD48-D044-7DC4-E098-C4B18C9883E4";
	setAttr ".re" -type "float2" 27 22 ;
	setAttr ".of" -type "float2" 0.75636292 0.44490051 ;
createNode plusMinusAverage -n "MaterialMeadClearTwist";
	rename -uid "9B3A1358-614D-20ED-F745-058FB5C0AC3A";
	setAttr -s 5 ".i1[4]"  0.057;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMeadClearTwist0";
	rename -uid "2C3825F4-8743-1DAD-787B-ACBD30E95906";
	setAttr ".i2" 0.67;
createNode multDL -n "MaterialMeadClearTwist1";
	rename -uid "DF712543-A04C-4005-C3C7-8DA0E6D85983";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialMeadClearTwist2";
	rename -uid "FAF4B1E2-EA4B-AB87-6F2C-009CFF06D818";
	setAttr ".i2" 0.143;
createNode multDL -n "MaterialMeadClearTwist3";
	rename -uid "68130FD9-DF42-A6D3-0A6F-E4943B99889C";
	setAttr ".i2" 0.054;
createNode ramp -n "MaterialMeadClearStrings";
	rename -uid "04035D09-A345-61DF-C88C-B58755C43A05";
	setAttr ".in" 2;
	setAttr -s 132 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.010617725551128387;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.016646536067128181;
	setAttr ".cel[2].ec" -type "float3" 0.61211044 0.61211044 0.61211044 ;
	setAttr ".cel[3].ep" 0.018917128443717957;
	setAttr ".cel[3].ec" -type "float3" 0.81614721 0.81614721 0.81614721 ;
	setAttr ".cel[4].ep" 0.021579200401902199;
	setAttr ".cel[4].ec" -type "float3" 0.52233422 0.52233422 0.52233422 ;
	setAttr ".cel[5].ep" 0.028077788650989532;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.047430180013179779;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.053579382598400116;
	setAttr ".cel[7].ec" -type "float3" 0.51295662 0.51295662 0.51295662 ;
	setAttr ".cel[8].ep" 0.05589531734585762;
	setAttr ".cel[8].ec" -type "float3" 0.6839422 0.6839422 0.6839422 ;
	setAttr ".cel[9].ep" 0.058610551059246063;
	setAttr ".cel[9].ec" -type "float3" 0.43772298 0.43772298 0.43772298 ;
	setAttr ".cel[10].ep" 0.065238915383815765;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.093725286424160004;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.097445152699947357;
	setAttr ".cel[12].ec" -type "float3" 0.61570603 0.61570603 0.61570603 ;
	setAttr ".cel[13].ep" 0.09884614497423172;
	setAttr ".cel[13].ec" -type "float3" 0.82094139 0.82094139 0.82094139 ;
	setAttr ".cel[14].ep" 0.10048868507146835;
	setAttr ".cel[14].ec" -type "float3" 0.52540249 0.52540249 0.52540249 ;
	setAttr ".cel[15].ep" 0.10449841618537903;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.13364724814891815;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.1381288468837738;
	setAttr ".cel[17].ec" -type "float3" 0.59854281 0.59854281 0.59854281 ;
	setAttr ".cel[18].ep" 0.13981673121452332;
	setAttr ".cel[18].ec" -type "float3" 0.79805708 0.79805708 0.79805708 ;
	setAttr ".cel[19].ep" 0.14179562032222748;
	setAttr ".cel[19].ec" -type "float3" 0.51075655 0.51075655 0.51075655 ;
	setAttr ".cel[20].ep" 0.14662644267082214;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.16320312023162842;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.16726371645927429;
	setAttr ".cel[22].ec" -type "float3" 0.53890902 0.53890902 0.53890902 ;
	setAttr ".cel[23].ep" 0.16879303753376007;
	setAttr ".cel[23].ec" -type "float3" 0.71854538 0.71854538 0.71854538 ;
	setAttr ".cel[24].ep" 0.17058603465557098;
	setAttr ".cel[24].ec" -type "float3" 0.45986906 0.45986906 0.45986906 ;
	setAttr ".cel[25].ep" 0.17496305704116821;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.20578140020370483;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.2104661762714386;
	setAttr ".cel[27].ec" -type "float3" 0.5458529 0.5458529 0.5458529 ;
	setAttr ".cel[28].ep" 0.21223057806491852;
	setAttr ".cel[28].ec" -type "float3" 0.72780389 0.72780389 0.72780389 ;
	setAttr ".cel[29].ep" 0.21429917216300964;
	setAttr ".cel[29].ec" -type "float3" 0.46579447 0.46579447 0.46579447 ;
	setAttr ".cel[30].ep" 0.21934899687767029;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.24648971855640411;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.25037339329719543;
	setAttr ".cel[32].ec" -type "float3" 0.60361636 0.60361636 0.60361636 ;
	setAttr ".cel[33].ep" 0.25183606147766113;
	setAttr ".cel[33].ec" -type "float3" 0.80482179 0.80482179 0.80482179 ;
	setAttr ".cel[34].ep" 0.25355091691017151;
	setAttr ".cel[34].ec" -type "float3" 0.51508594 0.51508594 0.51508594 ;
	setAttr ".cel[35].ep" 0.25773718953132629;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.2778155505657196;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.28278249502182007;
	setAttr ".cel[37].ec" -type "float3" 0.60259748 0.60259748 0.60259748 ;
	setAttr ".cel[38].ep" 0.28465315699577332;
	setAttr ".cel[38].ec" -type "float3" 0.80346328 0.80346328 0.80346328 ;
	setAttr ".cel[39].ep" 0.2868463397026062;
	setAttr ".cel[39].ec" -type "float3" 0.51421648 0.51421648 0.51421648 ;
	setAttr ".cel[40].ep" 0.29220032691955566;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.31698676943778992;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.3220868706703186;
	setAttr ".cel[42].ec" -type "float3" 0.5463351 0.5463351 0.5463351 ;
	setAttr ".cel[43].ep" 0.32400766015052795;
	setAttr ".cel[43].ec" -type "float3" 0.72844684 0.72844684 0.72844684 ;
	setAttr ".cel[44].ep" 0.32625964283943176;
	setAttr ".cel[44].ec" -type "float3" 0.46620595 0.46620595 0.46620595 ;
	setAttr ".cel[45].ep" 0.33175712823867798;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.35366281867027283;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.35941913723945618;
	setAttr ".cel[47].ec" -type "float3" 0.68207419 0.68207419 0.68207419 ;
	setAttr ".cel[48].ep" 0.36158710718154907;
	setAttr ".cel[48].ec" -type "float3" 0.90943223 0.90943223 0.90943223 ;
	setAttr ".cel[49].ep" 0.36412882804870605;
	setAttr ".cel[49].ec" -type "float3" 0.58203661 0.58203661 0.58203661 ;
	setAttr ".cel[50].ep" 0.37033370137214661;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.40440830588340759;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.40838164091110229;
	setAttr ".cel[52].ec" -type "float3" 0.5893029 0.5893029 0.5893029 ;
	setAttr ".cel[53].ep" 0.40987810492515564;
	setAttr ".cel[53].ec" -type "float3" 0.78573722 0.78573722 0.78573722 ;
	setAttr ".cel[54].ep" 0.41163256764411926;
	setAttr ".cel[54].ec" -type "float3" 0.50287181 0.50287181 0.50287181 ;
	setAttr ".cel[55].ep" 0.41591551899909973;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.43019917607307434;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.43565112352371216;
	setAttr ".cel[57].ec" -type "float3" 0.53565472 0.53565472 0.53565472 ;
	setAttr ".cel[58].ep" 0.43770447373390198;
	setAttr ".cel[58].ec" -type "float3" 0.71420628 0.71420628 0.71420628 ;
	setAttr ".cel[59].ep" 0.44011181592941284;
	setAttr ".cel[59].ec" -type "float3" 0.45709202 0.45709202 0.45709202 ;
	setAttr ".cel[60].ep" 0.44598859548568726;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.47397562861442566;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.47983214259147644;
	setAttr ".cel[62].ec" -type "float3" 0.70408386 0.70408386 0.70408386 ;
	setAttr ".cel[63].ep" 0.48203781247138977;
	setAttr ".cel[63].ec" -type "float3" 0.93877846 0.93877846 0.93877846 ;
	setAttr ".cel[64].ep" 0.48462381958961487;
	setAttr ".cel[64].ec" -type "float3" 0.60081822 0.60081822 0.60081822 ;
	setAttr ".cel[65].ep" 0.49093666672706604;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.51125228404998779;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.51639550924301147;
	setAttr ".cel[67].ec" -type "float3" 0.51334047 0.51334047 0.51334047 ;
	setAttr ".cel[68].ep" 0.51833260059356689;
	setAttr ".cel[68].ec" -type "float3" 0.68445396 0.68445396 0.68445396 ;
	setAttr ".cel[69].ep" 0.52060365676879883;
	setAttr ".cel[69].ec" -type "float3" 0.43805057 0.43805057 0.43805057 ;
	setAttr ".cel[70].ep" 0.52614772319793701;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.55651932954788208;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.5613134503364563;
	setAttr ".cel[72].ec" -type "float3" 0.50933915 0.50933915 0.50933915 ;
	setAttr ".cel[73].ep" 0.56311899423599243;
	setAttr ".cel[73].ec" -type "float3" 0.67911887 0.67911887 0.67911887 ;
	setAttr ".cel[74].ep" 0.56523585319519043;
	setAttr ".cel[74].ec" -type "float3" 0.43463609 0.43463609 0.43463609 ;
	setAttr ".cel[75].ep" 0.57040351629257202;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.59055542945861816;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.5959356427192688;
	setAttr ".cel[77].ec" -type "float3" 0.51736909 0.51736909 0.51736909 ;
	setAttr ".cel[78].ep" 0.59796196222305298;
	setAttr ".cel[78].ec" -type "float3" 0.68982542 0.68982542 0.68982542 ;
	setAttr ".cel[79].ep" 0.60033762454986572;
	setAttr ".cel[79].ec" -type "float3" 0.44148827 0.44148827 0.44148827 ;
	setAttr ".cel[80].ep" 0.60613709688186646;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.62727057933807373;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.6316077709197998;
	setAttr ".cel[82].ec" -type "float3" 0.71191221 0.71191221 0.71191221 ;
	setAttr ".cel[83].ep" 0.63324123620986938;
	setAttr ".cel[83].ec" -type "float3" 0.94921625 0.94921625 0.94921625 ;
	setAttr ".cel[84].ep" 0.63515633344650269;
	setAttr ".cel[84].ec" -type "float3" 0.60749841 0.60749841 0.60749841 ;
	setAttr ".cel[85].ep" 0.63983148336410522;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.67211794853210449;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.67614954710006714;
	setAttr ".cel[87].ec" -type "float3" 0.68434542 0.68434542 0.68434542 ;
	setAttr ".cel[88].ep" 0.67766791582107544;
	setAttr ".cel[88].ec" -type "float3" 0.91246063 0.91246063 0.91246063 ;
	setAttr ".cel[89].ep" 0.67944812774658203;
	setAttr ".cel[89].ec" -type "float3" 0.58397478 0.58397478 0.58397478 ;
	setAttr ".cel[90].ep" 0.68379384279251099;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.70248186588287354;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.70675426721572876;
	setAttr ".cel[92].ec" -type "float3" 0.53595263 0.53595263 0.53595263 ;
	setAttr ".cel[93].ep" 0.70836329460144043;
	setAttr ".cel[93].ec" -type "float3" 0.71460348 0.71460348 0.71460348 ;
	setAttr ".cel[94].ep" 0.71024984121322632;
	setAttr ".cel[94].ec" -type "float3" 0.45734623 0.45734623 0.45734623 ;
	setAttr ".cel[95].ep" 0.7148551344871521;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.74583005905151367;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.75124591588973999;
	setAttr ".cel[97].ec" -type "float3" 0.6772306 0.6772306 0.6772306 ;
	setAttr ".cel[98].ep" 0.75328564643859863;
	setAttr ".cel[98].ec" -type "float3" 0.90297413 0.90297413 0.90297413 ;
	setAttr ".cel[99].ep" 0.75567704439163208;
	setAttr ".cel[99].ec" -type "float3" 0.57790345 0.57790345 0.57790345 ;
	setAttr ".cel[100].ep" 0.76151496171951294;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.7784234881401062;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.78379911184310913;
	setAttr ".cel[102].ec" -type "float3" 0.54201418 0.54201418 0.54201418 ;
	setAttr ".cel[103].ep" 0.78582370281219482;
	setAttr ".cel[103].ec" -type "float3" 0.72268558 0.72268558 0.72268558 ;
	setAttr ".cel[104].ep" 0.78819733858108521;
	setAttr ".cel[104].ec" -type "float3" 0.46251878 0.46251878 0.46251878 ;
	setAttr ".cel[105].ep" 0.79399186372756958;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.82251161336898804;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.82824069261550903;
	setAttr ".cel[107].ec" -type "float3" 0.59926099 0.59926099 0.59926099 ;
	setAttr ".cel[108].ep" 0.83039838075637817;
	setAttr ".cel[108].ec" -type "float3" 0.79901469 0.79901469 0.79901469 ;
	setAttr ".cel[109].ep" 0.8329281210899353;
	setAttr ".cel[109].ec" -type "float3" 0.51136941 0.51136941 0.51136941 ;
	setAttr ".cel[110].ep" 0.8391035795211792;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.86111354827880859;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.86651241779327393;
	setAttr ".cel[112].ec" -type "float3" 0.5306769 0.5306769 0.5306769 ;
	setAttr ".cel[113].ep" 0.8685457706451416;
	setAttr ".cel[113].ec" -type "float3" 0.70756918 0.70756918 0.70756918 ;
	setAttr ".cel[114].ep" 0.87092971801757812;
	setAttr ".cel[114].ec" -type "float3" 0.45284426 0.45284426 0.45284426 ;
	setAttr ".cel[115].ep" 0.87674927711486816;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.89655756950378418;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.90168923139572144;
	setAttr ".cel[117].ec" -type "float3" 0.68527716 0.68527716 0.68527716 ;
	setAttr ".cel[118].ep" 0.90362197160720825;
	setAttr ".cel[118].ec" -type "float3" 0.91370285 0.91370285 0.91370285 ;
	setAttr ".cel[119].ep" 0.9058879017829895;
	setAttr ".cel[119].ec" -type "float3" 0.58476985 0.58476985 0.58476985 ;
	setAttr ".cel[120].ep" 0.91141939163208008;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.94100826978683472;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.94628936052322388;
	setAttr ".cel[122].ec" -type "float3" 0.64236635 0.64236635 0.64236635 ;
	setAttr ".cel[123].ep" 0.94827830791473389;
	setAttr ".cel[123].ec" -type "float3" 0.85648847 0.85648847 0.85648847 ;
	setAttr ".cel[124].ep" 0.95061022043228149;
	setAttr ".cel[124].ec" -type "float3" 0.54815263 0.54815263 0.54815263 ;
	setAttr ".cel[125].ep" 0.95630282163619995;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.97789311408996582;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.98178166151046753;
	setAttr ".cel[127].ec" -type "float3" 0.67648607 0.67648607 0.67648607 ;
	setAttr ".cel[128].ep" 0.98324614763259888;
	setAttr ".cel[128].ec" -type "float3" 0.90198141 0.90198141 0.90198141 ;
	setAttr ".cel[129].ep" 0.98496317863464355;
	setAttr ".cel[129].ec" -type "float3" 0.57726812 0.57726812 0.57726812 ;
	setAttr ".cel[130].ep" 0.9891546368598938;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 1;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialMeadClearRopes";
	rename -uid "A10FEF2C-7143-DB8D-20D5-C9A12FDEE773";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMeadClearRopes0";
	rename -uid "FFA6285B-964C-29CC-D412-1DB7A6BC6CBC";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialMeadClearRopes1";
	rename -uid "C57983FF-E648-59A5-350B-9B86F7115DC5";
	setAttr ".i2" 0.3;
createNode multDL -n "MaterialMeadClearRopes2";
	rename -uid "8202508C-C042-F605-C6BC-FFB7DA6B8826";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "MaterialMeadClearSlow";
	rename -uid "B9F02B2D-B34E-F215-E67F-38889F2CFAEE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMeadClearSlow0";
	rename -uid "CBF30756-A04C-967B-0079-C8B8035B3BB1";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialMeadClearSlow1";
	rename -uid "A84A4E38-E142-7162-FDB0-ECBB32579C8C";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialMeadClearSlow2";
	rename -uid "D0F2FAAD-9948-64AA-8457-C48288AEF5C2";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialMeadClearSlow3";
	rename -uid "F59E3BB2-2C42-6F85-B48B-208E047FB8A9";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialMeadClearAbsorption";
	rename -uid "77D21D36-7541-AC25-80DF-44BA8EA5DFE9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMeadClearAbsorption0";
	rename -uid "515E9E6A-3C4F-4193-94AC-119C3501EB02";
	setAttr ".i2" 0.47;
createNode multDL -n "MaterialMeadClearAbsorption1";
	rename -uid "C97EA485-064B-3E45-C641-21979E80CC6E";
	setAttr ".i2" 0.53;
createNode plusMinusAverage -n "MaterialMeadClearTravel";
	rename -uid "576E7B11-7348-72A2-3113-4295A61809BB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMeadClearTravel0";
	rename -uid "0F808FFD-8846-CDE4-7BF0-46A9A34A80C5";
	setAttr ".i2" 0.68;
createNode multDL -n "MaterialMeadClearTravel1";
	rename -uid "CC8A2C98-8D46-5DCF-8AAC-C780E33EBFDA";
	setAttr ".i2" 0.25;
createNode multDL -n "MaterialMeadClearTravel2";
	rename -uid "5B89F3F7-1F49-8733-922E-27B8A24E0618";
	setAttr ".i2" 0.07;
createNode plusMinusAverage -n "MaterialMeadClearPores";
	rename -uid "5EFC8C07-FB49-232D-3F43-E29DF3322684";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMeadClearPores0";
	rename -uid "867EA1E7-834B-0642-05EA-20ABA8035EF9";
	setAttr ".i2" 0.37;
createNode multDL -n "MaterialMeadClearPores1";
	rename -uid "11C0FB82-2D46-DA13-5ADA-C59DB9ED2D54";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialMeadClearPores2";
	rename -uid "1CBDD8B6-CD43-1F57-BCE7-7E92DC0BE071";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialMeadClearPores3";
	rename -uid "B615D970-6548-9005-4F40-F5AC57A37226";
	setAttr ".i2" 0.15;
createNode ramp -n "MaterialMeadClearBody";
	rename -uid "B8869EF1-F848-A9A0-B05D-62A4B5A14532";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.50196642 0.32493716 0.10573101 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.65803474 0.47222692 0.16380101 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.77745533 0.57575721 0.21677756 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.79910272 0.61049557 0.24228112 ;
createNode ramp -n "MaterialMeadClearFinish";
	rename -uid "442D16E5-1E46-AC71-2E50-5D86911058E5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.192 0.192 0.192 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.119 0.119 0.119 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.046 0.046 0.046 ;
createNode ramp -n "MaterialMeadClearFieldSection";
	rename -uid "2B03C8E2-A74B-24E2-CEF4-25841D661924";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialMeadClear";
	rename -uid "C386FE55-664E-979F-4C93-F8927ECC1C75";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 5.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 38 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.67 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.14 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3680000305175781;
	setAttr ".transmission" 0.77999997138977051;
	setAttr ".transmission_depth" 3.77;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\", \"86bdad40-f890-4def-9265-ab58f726decb\"], \"cm\": [8.3, 11.3, 5.2], \"composition\": \"Water + ethanol + honey sugars + honey fines\", \"depthCm\": 5.2, \"digest\": \"5823a4d10f3c8c3f9ed39f0ae494906d4cac957f7f80ae903c443b8ac528ea9a\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.14, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 11.3, \"high\": 0.192, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.368, \"key\": \"MeadClear\", \"largeMm\": 38.0, \"liquid\": true, \"loading\": 0.187, \"low\": 0.046, \"midMm\": 1.67, \"name\": \"Honey mead\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"ethanol\", \"honey sugars\", \"honey fines\"], \"phase\": \"liquid\", \"placement\": \"Kitchen cellar flask\", \"process\": \"colloid\", \"settings\": {\"contrast\": 0.633, \"referenceDepthCm\": 3.77, \"scatter\": 0.14, \"transmission\": 0.78}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 1.67, \"structure\": \"Pale translucent clumps across warm gold\", \"tones\": [\"966721\", \"b18b3a\", \"d6ab56\", \"e7cd87\"], \"uuid\": \"279b3b78-86db-5f20-bfe0-22b2d8924118\", \"widthCm\": 8.3}");
createNode ramp -n "MaterialMeadClearCloudiness";
	rename -uid "3D2475C1-0240-E778-3156-FB9A48E11636";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.028000001 0.028000001 0.028000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.094142042 0.057013631 0.013028255 ;
createNode shadingEngine -n "MaterialMeadClearCasting";
	rename -uid "CBFC0873-4D4D-4441-DEC2-408D7DC0C8D9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo23";
	rename -uid "2E131E61-DF42-8C94-EAF4-86A43D9657B4";
createNode polyCube -n "polyCube23";
	rename -uid "E55EEE72-5A45-8B33-7EC0-1F97FA900786";
	setAttr ".w" 8.3;
	setAttr ".h" 5.2;
	setAttr ".d" 11.3;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel23";
	rename -uid "CCA00718-3240-C67E-82E5-ACBD81994D01";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialMeadClearRead";
	rename -uid "3A63A0F6-8444-C50F-57A9-C5A3D0305B82";
	setAttr ".i1" -type "float3" 0.11659928 0.11899567 1 ;
createNode ramp -n "MaterialPearBarleyWaterTransverse";
	rename -uid "D666A3F0-724F-6A17-AB3C-B3AE01960144";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPearBarleyWaterTransverseFrame";
	rename -uid "1E963ED1-C24C-F08D-1F9A-7CB09B7ABE4E";
createNode ramp -n "MaterialPearBarleyWaterUpward";
	rename -uid "652BBF89-D343-41B3-FAE1-408AD69E4EA0";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPearBarleyWaterUpwardFrame";
	rename -uid "689DA66C-954D-FA7D-6ABC-3E9C07D36340";
createNode noise -n "MaterialPearBarleyWaterStrata";
	rename -uid "992E1E39-0245-902C-7915-F8B3418186BA";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPearBarleyWaterStrataMatrix";
	rename -uid "A0DFAECC-EF47-3E68-51CF-CC9EC48F13C4";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.63311768 0.25283813 ;
createNode noise -n "MaterialPearBarleyWaterTurbidity";
	rename -uid "7AF73A4C-CD42-1B48-7C26-C790C03C4F3A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPearBarleyWaterTurbidityMatrix";
	rename -uid "74D4F2C4-8B41-5213-28A7-92B6A9C615FF";
	setAttr ".re" -type "float2" 29 23 ;
	setAttr ".of" -type "float2" 0.43447876 0.96713257 ;
createNode noise -n "MaterialPearBarleyWaterFine";
	rename -uid "BD87B3E9-1542-52AE-AA06-68BB12DBD503";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPearBarleyWaterFineMatrix";
	rename -uid "8B23C662-434C-99A2-305A-02AC915C3924";
	setAttr ".re" -type "float2" 669 631 ;
	setAttr ".of" -type "float2" 0.1309967 0.93132019 ;
createNode noise -n "MaterialPearBarleyWaterInterfaces";
	rename -uid "48892BD9-7248-85E9-7BCF-86B1FA2A21C8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.36000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPearBarleyWaterInterfacesMatrix";
	rename -uid "A6DF141E-6B46-B252-3A4A-AA9BD845A70C";
	setAttr ".re" -type "float2" 56 53 ;
	setAttr ".of" -type "float2" 0.0012817383 0.044967651 ;
createNode ramp -n "MaterialPearBarleyWaterSection";
	rename -uid "F0139DF4-3344-E29F-C563-DDA7DB8B5556";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.037 0.037 0.037 ;
	setAttr ".cel[1].ep" 0.090000003576278687;
	setAttr ".cel[1].ec" -type "float3" 0.48699999 0.48699999 0.48699999 ;
	setAttr ".cel[2].ep" 0.28600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0.81900001 0.81900001 0.81900001 ;
	setAttr ".cel[3].ep" 0.50999999046325684;
	setAttr ".cel[3].ec" -type "float3" 0.92699999 0.92699999 0.92699999 ;
	setAttr ".cel[4].ep" 0.77999997138977051;
	setAttr ".cel[4].ec" -type "float3" 0.741 0.741 0.741 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.45699999 0.45699999 0.45699999 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
createNode ramp -n "MaterialPearBarleyWaterUpper";
	rename -uid "1E2881AE-524F-3609-A569-DABD187DCAAB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.018999999 0.018999999 0.018999999 ;
	setAttr ".cel[1].ep" 0.43000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.027000001 0.027000001 0.027000001 ;
	setAttr ".cel[2].ep" 0.76999998092651367;
	setAttr ".cel[2].ec" -type "float3" 0.153 0.153 0.153 ;
	setAttr ".cel[3].ep" 0.93000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.64200002 0.64200002 0.64200002 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.96399999 0.96399999 0.96399999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.97299999 0.97299999 0.97299999 ;
createNode ramp -n "MaterialPearBarleyWaterLower";
	rename -uid "692212DC-904C-0451-CA06-6ABECE7DAECE";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.97600001 0.97600001 0.97600001 ;
	setAttr ".cel[1].ep" 0.067000001668930054;
	setAttr ".cel[1].ec" -type "float3" 0.71899998 0.71899998 0.71899998 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.186 0.186 0.186 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.015 0.015 0.015 ;
createNode ramp -n "MaterialPearBarleyWaterEnclosedRim";
	rename -uid "358BCB1A-8645-9CFE-B52F-C986E2799077";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.064999997615814209;
	setAttr ".cel[1].ec" -type "float3" 0.035999998 0.035999998 0.035999998 ;
	setAttr ".cel[2].ep" 0.11900000274181366;
	setAttr ".cel[2].ec" -type "float3" 0.366 0.366 0.366 ;
	setAttr ".cel[3].ep" 0.18999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[4].ep" 0.26100000739097595;
	setAttr ".cel[4].ec" -type "float3" 0.285 0.285 0.285 ;
	setAttr ".cel[5].ep" 0.41200000047683716;
	setAttr ".cel[5].ec" -type "float3" 0.024 0.024 0.024 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.012 0.012 0.012 ;
createNode ramp -n "MaterialPearBarleyWaterInclusion";
	rename -uid "E727CFFA-8B45-12E1-0804-D9BA351B4505";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.011 0.011 0.011 ;
	setAttr ".cel[1].ep" 0.11999999731779099;
	setAttr ".cel[1].ec" -type "float3" 0.050999999 0.050999999 0.050999999 ;
	setAttr ".cel[2].ep" 0.19300000369548798;
	setAttr ".cel[2].ec" -type "float3" 0.26699999 0.26699999 0.26699999 ;
	setAttr ".cel[3].ep" 0.36000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0.99299997 0.99299997 0.99299997 ;
createNode plusMinusAverage -n "MaterialPearBarleyWaterSolution";
	rename -uid "06E46414-EB41-DA5B-BFD6-2493BE32ED19";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPearBarleyWaterSolution0";
	rename -uid "9403CE4A-D44A-6653-9B8A-579AAA16AA2C";
	setAttr ".i2" 0.363;
createNode multDL -n "MaterialPearBarleyWaterSolution1";
	rename -uid "430D763C-864A-43A8-EE54-D2B435AB9FF6";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialPearBarleyWaterSolution2";
	rename -uid "371C4909-7E4E-38CF-5D8F-508105273554";
	setAttr ".i2" 0.249;
createNode multDL -n "MaterialPearBarleyWaterSolution3";
	rename -uid "AA26B4C0-494C-FFFA-34D0-519667A43DA1";
	setAttr ".i2" 0.108;
createNode plusMinusAverage -n "MaterialPearBarleyWaterDepth";
	rename -uid "204BFDB1-CA4E-3406-9DC7-B9842EF4BF80";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPearBarleyWaterDepth0";
	rename -uid "1C492508-AE40-2C8A-605E-F1BD51CA1ABD";
	setAttr ".i2" 0.78;
createNode multDL -n "MaterialPearBarleyWaterDepth1";
	rename -uid "F638C642-EA42-04BC-C6B3-A7BCFA352BDD";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialPearBarleyWaterDepth2";
	rename -uid "7162FE23-254B-3630-CDBC-379ADB368E24";
	setAttr ".i2" 0.08;
createNode noise -n "MaterialPearBarleyWaterCloud";
	rename -uid "A25B674C-4F42-F7E5-3CEB-1FAD1562935E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 5;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPearBarleyWaterCloudMatrix";
	rename -uid "5BB9AFA9-2F4F-2C0A-6ACF-8C9F36BE9130";
	setAttr ".re" -type "float2" 8 13 ;
	setAttr ".of" -type "float2" 0.11445618 0.72035217 ;
createNode noise -n "MaterialPearBarleyWaterSuspended";
	rename -uid "56F98F44-A94E-A49F-38E8-BDA2A3AFE9CB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.36000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPearBarleyWaterSuspendedMatrix";
	rename -uid "B4D798DA-234C-9143-7B7A-62997D486956";
	setAttr ".re" -type "float2" 148 81 ;
	setAttr ".of" -type "float2" 0.4810791 0.91339111 ;
createNode plusMinusAverage -n "MaterialPearBarleyWaterLowerCloud";
	rename -uid "5B4F9E4C-D34A-DB59-EE28-A6B5649B43B9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPearBarleyWaterLowerCloud0";
	rename -uid "101BF340-3141-D50F-CC55-B38088A07D63";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialPearBarleyWaterLowerCloud1";
	rename -uid "FF16716D-184D-5B06-39DF-A0BA7F66346C";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialPearBarleyWaterLowerCloud2";
	rename -uid "78FA701E-CA42-C17A-A011-47A1BE60C6C1";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialPearBarleyWaterSediment";
	rename -uid "729B7C7E-1F4C-1872-C3EF-57BA8CECF588";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPearBarleyWaterSediment0";
	rename -uid "9C660490-BE43-C071-D411-0E93BB69C968";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialPearBarleyWaterSediment1";
	rename -uid "25B0526A-5E40-F424-A208-3B9C81331985";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialPearBarleyWaterSediment2";
	rename -uid "0E3CC1E0-C74F-E8F1-97D6-CEAAE4B718C4";
	setAttr ".i2" 0.367;
createNode multDL -n "MaterialPearBarleyWaterSediment3";
	rename -uid "2FB5A3D4-9149-2745-C8AF-FAA3F7D0FB59";
	setAttr ".i2" 0.133;
createNode plusMinusAverage -n "MaterialPearBarleyWaterRafts";
	rename -uid "11F63D41-2E4B-0EA6-EBC7-DDA19832EC3B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPearBarleyWaterRafts0";
	rename -uid "0F60D810-D648-2E91-670C-AF95291CB9F2";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialPearBarleyWaterRafts1";
	rename -uid "73C25083-DD45-02BF-9E91-4FBABC88D5AF";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialPearBarleyWaterRafts2";
	rename -uid "3C583BC2-4443-A5DC-0A44-DB887FD0AD37";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialPearBarleyWaterRafts3";
	rename -uid "57E5197F-4B42-47EF-66F0-43A60710462F";
	setAttr ".i2" 0.16;
createNode plusMinusAverage -n "MaterialPearBarleyWaterTransmitted";
	rename -uid "9D2A046F-164E-9830-1119-DCA93FF4A43A";
	setAttr -s 4 ".i1[3]"  0.347;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPearBarleyWaterTransmitted0";
	rename -uid "782B9686-FD49-AEFA-E275-D8A6AF672346";
	setAttr ".i2" 0.559;
createNode multDL -n "MaterialPearBarleyWaterTransmitted1";
	rename -uid "7F94BF02-5E46-F6BA-0FD8-0D9EBE765541";
	setAttr ".i2" -0.315;
createNode multDL -n "MaterialPearBarleyWaterTransmitted2";
	rename -uid "48805F44-4D4A-C457-7F7E-46A4BD070F55";
	setAttr ".i2" 0.085;
createNode plusMinusAverage -n "MaterialPearBarleyWaterPath";
	rename -uid "B78ECEFF-8A40-9877-14E6-9F9B2FDBE472";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPearBarleyWaterPath0";
	rename -uid "275692EC-3947-0AA4-CC06-5596DFCD072C";
	setAttr ".i2" 0.646;
createNode multDL -n "MaterialPearBarleyWaterPath1";
	rename -uid "F47174AE-BC49-3242-24C5-6AB12854CE56";
	setAttr ".i2" 0.354;
createNode plusMinusAverage -n "MaterialPearBarleyWaterSuspendedBody";
	rename -uid "4B1C4644-4A41-E81B-A554-D48F74FD30B9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPearBarleyWaterSuspendedBody0";
	rename -uid "339D02ED-264B-BEC3-72F3-8EA4737D4CBB";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialPearBarleyWaterSuspendedBody1";
	rename -uid "540F38A4-944B-B9C1-8ACB-20ADA5EFF27A";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialPearBarleyWaterSuspendedBody2";
	rename -uid "A6D847F2-2F4D-F248-85D4-6FB7EF24A517";
	setAttr ".i2" 0.25;
createNode ramp -n "MaterialPearBarleyWaterBody";
	rename -uid "86B05B32-F141-CE01-8E14-128C61A53E05";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.52088058 0.4468388 0.25470144 ;
	setAttr ".cel[1].ep" 0.36000001430511475;
	setAttr ".cel[1].ec" -type "float3" 0.67249197 0.61990321 0.38059646 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79550231 0.73336262 0.48590308 ;
	setAttr ".cel[3].ep" 0.86000001430511475;
	setAttr ".cel[3].ec" -type "float3" 0.82278574 0.76052451 0.52099556 ;
createNode ramp -n "MaterialPearBarleyWaterFinish";
	rename -uid "5B4753DB-F343-28BF-5069-36B8811A64E5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.221 0.221 0.221 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.1445 0.1445 0.1445 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.068000004 0.068000004 0.068000004 ;
createNode ramp -n "MaterialPearBarleyWaterFieldSection";
	rename -uid "0AF25E7B-364C-8454-D989-7B8B0ACF1352";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPearBarleyWater";
	rename -uid "D31E8FD4-DD47-A3BD-449A-D7AC2D97EB95";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 6.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 34 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.71 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.142 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.340999960899353;
	setAttr ".transmission" 0.62300002574920654;
	setAttr ".transmission_depth" 2.92;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Cellar\", \"calibration\": \"provisional\", \"carrierComponentUuids\": [\"39c62f93-26bd-4ba6-b149-d83f7612a537\"], \"cm\": [9.5, 10.3, 6.8], \"composition\": \"Water + barley starch + lemon extract\", \"depthCm\": 6.8, \"digest\": \"40bf531b349857d003ba16a96718c681481e77c6d5eda3e450e31d87ff0e89d8\", \"domain\": \"opticalThickness\", \"evidence\": \"Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.\", \"family\": \"Cellar and barrel stock\", \"fineMm\": 0.142, \"finish\": \"Vessel section, excluding air boundary\", \"forbidden\": [\"freeSurfaceLift\", \"extraWaterMass\", \"emission\", \"assumePureCarrierLaw\"], \"heightCm\": 10.3, \"high\": 0.221, \"hydraulics\": \"unresolvedMixture\", \"ior\": 1.341, \"key\": \"PearBarleyWater\", \"largeMm\": 34.0, \"liquid\": true, \"loading\": 0.36, \"low\": 0.068, \"midMm\": 1.71, \"name\": \"Pearl barley water\", \"opacity\": 1.0, \"orientation\": \"U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.\", \"partNames\": [\"Water\", \"barley starch\", \"lemon extract\"], \"phase\": \"liquid\", \"placement\": \"Bedside carafe\", \"process\": \"curd\", \"settings\": {\"contrast\": 0.642, \"referenceDepthCm\": 2.92, \"scatter\": 0.521, \"transmission\": 0.623}, \"sources\": [\"https://www.gutenberg.org/cache/epub/10136/pg10136-images.html\", \"https://victorianlondon.org/publications/mayhew1-9b.htm\"], \"stretch\": 1.98, \"structure\": \"Pearly floc and suspended starch thickening below\", \"tones\": [\"9b8852\", \"b2ab72\", \"d5cc99\", \"eae2bf\"], \"uuid\": \"09499244-6917-5ea5-8939-8a12725668ee\", \"widthCm\": 9.5}");
createNode ramp -n "MaterialPearBarleyWaterCloudiness";
	rename -uid "25641CA8-D24C-9104-A8EE-6596D7FDD4E8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.05000000074505806;
	setAttr ".cel[0].ec" -type "float3" 0.1042 0.1042 0.1042 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.26050001 0.26050001 0.26050001 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 0.34666678 0.31459403 0.16596287 ;
createNode shadingEngine -n "MaterialPearBarleyWaterCasting";
	rename -uid "BB11CD7B-C04D-8B4A-8149-00B759A87785";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo24";
	rename -uid "E2A83B02-E643-DF66-54B4-E2BEBBD2E018";
createNode polyCube -n "polyCube24";
	rename -uid "86A89EAA-FB4B-1A10-04D8-FBBB6BB1A523";
	setAttr ".w" 9.5;
	setAttr ".h" 6.8;
	setAttr ".d" 10.3;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel24";
	rename -uid "2E1EF26C-CA44-50EC-ADC4-30BC67C35518";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.034;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPearBarleyWaterRead";
	rename -uid "5788CCD6-6343-C0C5-260A-D5B3EA6A61C5";
	setAttr ".i1" -type "float3" 0.090428263 0.14418095 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "EC29703D-3A46-289E-3A79-4DA03CD3D0D5";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "79600EBA-9440-C55B-6AE1-DAAA6D16E9E3";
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
	setAttr -s 990 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 440 ".tx";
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
connectAttr "polyBevel1.out" "MaterialGingerFrothCouponShape.i";
connectAttr "polyBevel2.out" "MaterialGingerLeesCouponShape.i";
connectAttr "polyBevel3.out" "MaterialBarrelLemonadeCouponShape.i";
connectAttr "polyBevel4.out" "MaterialLemonSherbetCouponShape.i";
connectAttr "polyBevel5.out" "MaterialElderCupCouponShape.i";
connectAttr "polyBevel6.out" "MaterialSaloopCupCouponShape.i";
connectAttr "polyBevel7.out" "MaterialSodaBottleCouponShape.i";
connectAttr "polyBevel8.out" "MaterialOrgeatCouponShape.i";
connectAttr "polyBevel9.out" "MaterialDarkPorterCouponShape.i";
connectAttr "polyBevel10.out" "MaterialPaleAleBodyCouponShape.i";
connectAttr "polyBevel11.out" "MaterialBrownAleHeelCouponShape.i";
connectAttr "polyBevel12.out" "MaterialBlackStoutTopCouponShape.i";
connectAttr "polyBevel13.out" "MaterialPerryCouponShape.i";
connectAttr "polyBevel14.out" "MaterialCiderTurbidCouponShape.i";
connectAttr "polyBevel15.out" "MaterialTawnyPortCouponShape.i";
connectAttr "polyBevel16.out" "MaterialSherryDryCouponShape.i";
connectAttr "polyBevel17.out" "MaterialBlackberryWineCouponShape.i";
connectAttr "polyBevel18.out" "MaterialCurrantCordialCouponShape.i";
connectAttr "polyBevel19.out" "MaterialBrandyGoldCouponShape.i";
connectAttr "polyBevel20.out" "MaterialJuniperSpiritCouponShape.i";
connectAttr "polyBevel21.out" "MaterialSloeSpiritCouponShape.i";
connectAttr "polyBevel22.out" "MaterialCloudedWhiskyCouponShape.i";
connectAttr "polyBevel23.out" "MaterialMeadClearCouponShape.i";
connectAttr "polyBevel24.out" "MaterialPearBarleyWaterCouponShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialGingerFrothCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialGingerLeesCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBarrelLemonadeCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialLemonSherbetCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialElderCupCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSaloopCupCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSodaBottleCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialOrgeatCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialDarkPorterCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPaleAleBodyCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBrownAleHeelCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBlackStoutTopCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPerryCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCiderTurbidCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialTawnyPortCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSherryDryCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBlackberryWineCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCurrantCordialCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBrandyGoldCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialJuniperSpiritCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSloeSpiritCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCloudedWhiskyCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialMeadClearCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPearBarleyWaterCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialGingerFrothCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialGingerLeesCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBarrelLemonadeCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialLemonSherbetCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialElderCupCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSaloopCupCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSodaBottleCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialOrgeatCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialDarkPorterCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPaleAleBodyCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBrownAleHeelCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBlackStoutTopCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPerryCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCiderTurbidCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialTawnyPortCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSherryDryCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBlackberryWineCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCurrantCordialCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBrandyGoldCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialJuniperSpiritCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSloeSpiritCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCloudedWhiskyCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialMeadClearCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPearBarleyWaterCasting.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "MaterialGingerFrothTransverseFrame.o" "MaterialGingerFrothTransverse.uv"
		;
connectAttr "MaterialGingerFrothTransverseFrame.ofs" "MaterialGingerFrothTransverse.fs"
		;
connectAttr "MaterialGingerFrothUpwardFrame.o" "MaterialGingerFrothUpward.uv";
connectAttr "MaterialGingerFrothUpwardFrame.ofs" "MaterialGingerFrothUpward.fs";
connectAttr "MaterialGingerFrothStrataMatrix.o" "MaterialGingerFrothStrata.uv";
connectAttr "MaterialGingerFrothStrataMatrix.ofs" "MaterialGingerFrothStrata.fs"
		;
connectAttr "MaterialGingerFrothTurbidityMatrix.o" "MaterialGingerFrothTurbidity.uv"
		;
connectAttr "MaterialGingerFrothTurbidityMatrix.ofs" "MaterialGingerFrothTurbidity.fs"
		;
connectAttr "MaterialGingerFrothFineMatrix.o" "MaterialGingerFrothFine.uv";
connectAttr "MaterialGingerFrothFineMatrix.ofs" "MaterialGingerFrothFine.fs";
connectAttr "MaterialGingerFrothInterfacesMatrix.o" "MaterialGingerFrothInterfaces.uv"
		;
connectAttr "MaterialGingerFrothInterfacesMatrix.ofs" "MaterialGingerFrothInterfaces.fs"
		;
connectAttr "MaterialGingerFrothTransverse.ocr" "MaterialGingerFrothSection.v";
connectAttr "MaterialGingerFrothUpward.ocr" "MaterialGingerFrothUpper.v";
connectAttr "MaterialGingerFrothUpward.ocr" "MaterialGingerFrothLower.v";
connectAttr "MaterialGingerFrothInterfaces.ocr" "MaterialGingerFrothEnclosedRim.v"
		;
connectAttr "MaterialGingerFrothInterfaces.ocr" "MaterialGingerFrothInclusion.v"
		;
connectAttr "MaterialGingerFrothSolution0.o" "MaterialGingerFrothSolution.i1[0]"
		;
connectAttr "MaterialGingerFrothSolution1.o" "MaterialGingerFrothSolution.i1[1]"
		;
connectAttr "MaterialGingerFrothSolution2.o" "MaterialGingerFrothSolution.i1[2]"
		;
connectAttr "MaterialGingerFrothSolution3.o" "MaterialGingerFrothSolution.i1[3]"
		;
connectAttr "MaterialGingerFrothStrata.ocr" "MaterialGingerFrothSolution0.i1";
connectAttr "MaterialGingerFrothTurbidity.ocr" "MaterialGingerFrothSolution1.i1"
		;
connectAttr "MaterialGingerFrothSection.ocr" "MaterialGingerFrothSolution2.i1";
connectAttr "MaterialGingerFrothFine.ocr" "MaterialGingerFrothSolution3.i1";
connectAttr "MaterialGingerFrothDepth0.o" "MaterialGingerFrothDepth.i1[0]";
connectAttr "MaterialGingerFrothDepth1.o" "MaterialGingerFrothDepth.i1[1]";
connectAttr "MaterialGingerFrothDepth2.o" "MaterialGingerFrothDepth.i1[2]";
connectAttr "MaterialGingerFrothSection.ocr" "MaterialGingerFrothDepth0.i1";
connectAttr "MaterialGingerFrothStrata.ocr" "MaterialGingerFrothDepth1.i1";
connectAttr "MaterialGingerFrothTurbidity.ocr" "MaterialGingerFrothDepth2.i1";
connectAttr "MaterialGingerFrothBubblesMatrix.o" "MaterialGingerFrothBubbles.uv"
		;
connectAttr "MaterialGingerFrothBubblesMatrix.ofs" "MaterialGingerFrothBubbles.fs"
		;
connectAttr "MaterialGingerFrothBubbles.ocr" "MaterialGingerFrothLamella.v";
connectAttr "MaterialGingerFrothCrown0.o" "MaterialGingerFrothCrown.i1[0]";
connectAttr "MaterialGingerFrothCrown1.o" "MaterialGingerFrothCrown.i1[1]";
connectAttr "MaterialGingerFrothCrown2.o" "MaterialGingerFrothCrown.i1[2]";
connectAttr "MaterialGingerFrothCrown3.o" "MaterialGingerFrothCrown.i1[3]";
connectAttr "MaterialGingerFrothInclusion.ocr" "MaterialGingerFrothCrown0.i1";
connectAttr "MaterialGingerFrothEnclosedRim.ocr" "MaterialGingerFrothCrown1.i1";
connectAttr "MaterialGingerFrothLamella.ocr" "MaterialGingerFrothCrown2.i1";
connectAttr "MaterialGingerFrothTurbidity.ocr" "MaterialGingerFrothCrown3.i1";
connectAttr "MaterialGingerFrothDrainageMatrix.o" "MaterialGingerFrothDrainage.uv"
		;
connectAttr "MaterialGingerFrothDrainageMatrix.ofs" "MaterialGingerFrothDrainage.fs"
		;
connectAttr "MaterialGingerFrothHeadMassMatrix.o" "MaterialGingerFrothHeadMass.uv"
		;
connectAttr "MaterialGingerFrothHeadMassMatrix.ofs" "MaterialGingerFrothHeadMass.fs"
		;
connectAttr "MaterialGingerFrothTransverse.ocr" "MaterialGingerFrothAtGlass.v";
connectAttr "MaterialGingerFrothWetLine0.o" "MaterialGingerFrothWetLine.i1[0]";
connectAttr "MaterialGingerFrothWetLine1.o" "MaterialGingerFrothWetLine.i1[1]";
connectAttr "MaterialGingerFrothWetLine2.o" "MaterialGingerFrothWetLine.i1[2]";
connectAttr "MaterialGingerFrothWetLine3.o" "MaterialGingerFrothWetLine.i1[3]";
connectAttr "MaterialGingerFrothUpward.ocr" "MaterialGingerFrothWetLine0.i1";
connectAttr "MaterialGingerFrothDrainage.ocr" "MaterialGingerFrothWetLine1.i1";
connectAttr "MaterialGingerFrothStrata.ocr" "MaterialGingerFrothWetLine2.i1";
connectAttr "MaterialGingerFrothAtGlass.ocr" "MaterialGingerFrothWetLine3.i1";
connectAttr "MaterialGingerFrothWetLine.o1" "MaterialGingerFrothCrownLine.v";
connectAttr "MaterialGingerFrothWetLine.o1" "MaterialGingerFrothDrainFront.v";
connectAttr "MaterialGingerFrothHeadMass.ocr" "MaterialGingerFrothIncompleteHead.v"
		;
connectAttr "MaterialGingerFrothCompactness0.o" "MaterialGingerFrothCompactness.i1[0]"
		;
connectAttr "MaterialGingerFrothIncompleteHead.ocr" "MaterialGingerFrothCompactness0.i1"
		;
connectAttr "MaterialGingerFrothCompactness.o1" "MaterialGingerFrothFront.i1";
connectAttr "MaterialGingerFrothCrownLine.ocr" "MaterialGingerFrothFront.i2";
connectAttr "MaterialGingerFrothNewFoamMatrix.o" "MaterialGingerFrothNewFoam.uv"
		;
connectAttr "MaterialGingerFrothNewFoamMatrix.ofs" "MaterialGingerFrothNewFoam.fs"
		;
connectAttr "MaterialGingerFrothOpenFoamMatrix.o" "MaterialGingerFrothOpenFoam.uv"
		;
connectAttr "MaterialGingerFrothOpenFoamMatrix.ofs" "MaterialGingerFrothOpenFoam.fs"
		;
connectAttr "MaterialGingerFrothOpenFoam.ocr" "MaterialGingerFrothWalls.c1r";
connectAttr "MaterialGingerFrothNewFoam.ocr" "MaterialGingerFrothWalls.c2r";
connectAttr "MaterialGingerFrothDrainFront.ocr" "MaterialGingerFrothWalls.b";
connectAttr "MaterialGingerFrothWalls.opr" "MaterialGingerFrothValve.v";
connectAttr "MaterialGingerFrothTailsMatrix.o" "MaterialGingerFrothTails.uv";
connectAttr "MaterialGingerFrothTailsMatrix.ofs" "MaterialGingerFrothTails.fs";
connectAttr "MaterialGingerFrothTails.ocr" "MaterialGingerFrothScatteredStrings.v"
		;
connectAttr "MaterialGingerFrothCrown.o1" "MaterialGingerFrothFreeClusters.i1";
connectAttr "MaterialGingerFrothScatteredStrings.ocr" "MaterialGingerFrothFreeClusters.i2"
		;
connectAttr "MaterialGingerFrothDeepColour0.o" "MaterialGingerFrothDeepColour.i1[0]"
		;
connectAttr "MaterialGingerFrothDeepColour1.o" "MaterialGingerFrothDeepColour.i1[1]"
		;
connectAttr "MaterialGingerFrothDeepColour2.o" "MaterialGingerFrothDeepColour.i1[2]"
		;
connectAttr "MaterialGingerFrothSolution.o1" "MaterialGingerFrothDeepColour0.i1"
		;
connectAttr "MaterialGingerFrothFreeClusters.o" "MaterialGingerFrothDeepColour1.i1"
		;
connectAttr "MaterialGingerFrothFine.ocr" "MaterialGingerFrothDeepColour2.i1";
connectAttr "MaterialGingerFrothDeepColour.o1" "MaterialGingerFrothDyeTransfer.v"
		;
connectAttr "MaterialGingerFrothBubbleLayer0.o" "MaterialGingerFrothBubbleLayer.i1[0]"
		;
connectAttr "MaterialGingerFrothBubbleLayer1.o" "MaterialGingerFrothBubbleLayer.i1[1]"
		;
connectAttr "MaterialGingerFrothBubbleLayer2.o" "MaterialGingerFrothBubbleLayer.i1[2]"
		;
connectAttr "MaterialGingerFrothValve.ocr" "MaterialGingerFrothBubbleLayer0.i1";
connectAttr "MaterialGingerFrothHeadMass.ocr" "MaterialGingerFrothBubbleLayer1.i1"
		;
connectAttr "MaterialGingerFrothCrown.o1" "MaterialGingerFrothBubbleLayer2.i1";
connectAttr "MaterialGingerFrothBubbleLayer.o1" "MaterialGingerFrothHead.c1r";
connectAttr "MaterialGingerFrothDyeTransfer.ocr" "MaterialGingerFrothHead.c2r";
connectAttr "MaterialGingerFrothFront.o" "MaterialGingerFrothHead.b";
connectAttr "MaterialGingerFrothThinVoids0.o" "MaterialGingerFrothThinVoids.i1[0]"
		;
connectAttr "MaterialGingerFrothThinVoids1.o" "MaterialGingerFrothThinVoids.i1[1]"
		;
connectAttr "MaterialGingerFrothThinVoids2.o" "MaterialGingerFrothThinVoids.i1[2]"
		;
connectAttr "MaterialGingerFrothWalls.opr" "MaterialGingerFrothThinVoids0.i1";
connectAttr "MaterialGingerFrothCrown.o1" "MaterialGingerFrothThinVoids1.i1";
connectAttr "MaterialGingerFrothDrainage.ocr" "MaterialGingerFrothThinVoids2.i1"
		;
connectAttr "MaterialGingerFrothDeepPath0.o" "MaterialGingerFrothDeepPath.i1[0]"
		;
connectAttr "MaterialGingerFrothDeepPath1.o" "MaterialGingerFrothDeepPath.i1[1]"
		;
connectAttr "MaterialGingerFrothDepth.o1" "MaterialGingerFrothDeepPath0.i1";
connectAttr "MaterialGingerFrothFreeClusters.o" "MaterialGingerFrothDeepPath1.i1"
		;
connectAttr "MaterialGingerFrothThinVoids.o1" "MaterialGingerFrothVoids.c1r";
connectAttr "MaterialGingerFrothDeepPath.o1" "MaterialGingerFrothVoids.c2r";
connectAttr "MaterialGingerFrothFront.o" "MaterialGingerFrothVoids.b";
connectAttr "MaterialGingerFrothFluidFilm0.o" "MaterialGingerFrothFluidFilm.i1[0]"
		;
connectAttr "MaterialGingerFrothFluidFilm1.o" "MaterialGingerFrothFluidFilm.i1[1]"
		;
connectAttr "MaterialGingerFrothValve.ocr" "MaterialGingerFrothFluidFilm0.i1";
connectAttr "MaterialGingerFrothFine.ocr" "MaterialGingerFrothFluidFilm1.i1";
connectAttr "MaterialGingerFrothBelowHead0.o" "MaterialGingerFrothBelowHead.i1[0]"
		;
connectAttr "MaterialGingerFrothBelowHead1.o" "MaterialGingerFrothBelowHead.i1[1]"
		;
connectAttr "MaterialGingerFrothBelowHead2.o" "MaterialGingerFrothBelowHead.i1[2]"
		;
connectAttr "MaterialGingerFrothBelowHead3.o" "MaterialGingerFrothBelowHead.i1[3]"
		;
connectAttr "MaterialGingerFrothTurbidity.ocr" "MaterialGingerFrothBelowHead0.i1"
		;
connectAttr "MaterialGingerFrothDepth.o1" "MaterialGingerFrothBelowHead1.i1";
connectAttr "MaterialGingerFrothScatteredStrings.ocr" "MaterialGingerFrothBelowHead2.i1"
		;
connectAttr "MaterialGingerFrothSolution.o1" "MaterialGingerFrothBelowHead3.i1";
connectAttr "MaterialGingerFrothFluidFilm.o1" "MaterialGingerFrothBetweenBubbles.c1r"
		;
connectAttr "MaterialGingerFrothBelowHead.o1" "MaterialGingerFrothBetweenBubbles.c2r"
		;
connectAttr "MaterialGingerFrothFront.o" "MaterialGingerFrothBetweenBubbles.b";
connectAttr "MaterialGingerFrothHead.opr" "MaterialGingerFrothBody.v";
connectAttr "MaterialGingerFrothBetweenBubbles.opr" "MaterialGingerFrothFinish.v"
		;
connectAttr "MaterialGingerFrothVoids.opr" "MaterialGingerFrothFieldSection.v";
connectAttr "MaterialGingerFrothBody.oc" "MaterialGingerFroth.base_color";
connectAttr "MaterialGingerFrothFinish.ocr" "MaterialGingerFroth.specular_roughness"
		;
connectAttr "MaterialGingerFrothBody.oc" "MaterialGingerFroth.transmission_color"
		;
connectAttr "MaterialGingerFrothCloudiness.oc" "MaterialGingerFroth.transmission_scatter"
		;
connectAttr "MaterialGingerFrothFieldSection.ocr" "MaterialGingerFrothCloudiness.v"
		;
connectAttr "MaterialGingerFroth.out" "MaterialGingerFrothCasting.ss";
connectAttr "MaterialGingerFrothCouponShape.iog" "MaterialGingerFrothCasting.dsm"
		 -na;
connectAttr "MaterialGingerFrothCasting.msg" "materialInfo1.sg";
connectAttr "polyCube1.out" "polyBevel1.ip";
connectAttr "MaterialGingerFrothCouponShape.wm" "polyBevel1.mp";
connectAttr "MaterialGingerFrothFieldSection.ocr" "MaterialGingerFrothRead.i1x";
connectAttr "MaterialGingerFrothFinish.ocr" "MaterialGingerFrothRead.i1y";
connectAttr "MaterialGingerLeesTransverseFrame.o" "MaterialGingerLeesTransverse.uv"
		;
connectAttr "MaterialGingerLeesTransverseFrame.ofs" "MaterialGingerLeesTransverse.fs"
		;
connectAttr "MaterialGingerLeesUpwardFrame.o" "MaterialGingerLeesUpward.uv";
connectAttr "MaterialGingerLeesUpwardFrame.ofs" "MaterialGingerLeesUpward.fs";
connectAttr "MaterialGingerLeesStrataMatrix.o" "MaterialGingerLeesStrata.uv";
connectAttr "MaterialGingerLeesStrataMatrix.ofs" "MaterialGingerLeesStrata.fs";
connectAttr "MaterialGingerLeesTurbidityMatrix.o" "MaterialGingerLeesTurbidity.uv"
		;
connectAttr "MaterialGingerLeesTurbidityMatrix.ofs" "MaterialGingerLeesTurbidity.fs"
		;
connectAttr "MaterialGingerLeesFineMatrix.o" "MaterialGingerLeesFine.uv";
connectAttr "MaterialGingerLeesFineMatrix.ofs" "MaterialGingerLeesFine.fs";
connectAttr "MaterialGingerLeesInterfacesMatrix.o" "MaterialGingerLeesInterfaces.uv"
		;
connectAttr "MaterialGingerLeesInterfacesMatrix.ofs" "MaterialGingerLeesInterfaces.fs"
		;
connectAttr "MaterialGingerLeesTransverse.ocr" "MaterialGingerLeesSection.v";
connectAttr "MaterialGingerLeesUpward.ocr" "MaterialGingerLeesUpper.v";
connectAttr "MaterialGingerLeesUpward.ocr" "MaterialGingerLeesLower.v";
connectAttr "MaterialGingerLeesInterfaces.ocr" "MaterialGingerLeesEnclosedRim.v"
		;
connectAttr "MaterialGingerLeesInterfaces.ocr" "MaterialGingerLeesInclusion.v";
connectAttr "MaterialGingerLeesSolution0.o" "MaterialGingerLeesSolution.i1[0]";
connectAttr "MaterialGingerLeesSolution1.o" "MaterialGingerLeesSolution.i1[1]";
connectAttr "MaterialGingerLeesSolution2.o" "MaterialGingerLeesSolution.i1[2]";
connectAttr "MaterialGingerLeesSolution3.o" "MaterialGingerLeesSolution.i1[3]";
connectAttr "MaterialGingerLeesStrata.ocr" "MaterialGingerLeesSolution0.i1";
connectAttr "MaterialGingerLeesTurbidity.ocr" "MaterialGingerLeesSolution1.i1";
connectAttr "MaterialGingerLeesSection.ocr" "MaterialGingerLeesSolution2.i1";
connectAttr "MaterialGingerLeesFine.ocr" "MaterialGingerLeesSolution3.i1";
connectAttr "MaterialGingerLeesDepth0.o" "MaterialGingerLeesDepth.i1[0]";
connectAttr "MaterialGingerLeesDepth1.o" "MaterialGingerLeesDepth.i1[1]";
connectAttr "MaterialGingerLeesDepth2.o" "MaterialGingerLeesDepth.i1[2]";
connectAttr "MaterialGingerLeesSection.ocr" "MaterialGingerLeesDepth0.i1";
connectAttr "MaterialGingerLeesStrata.ocr" "MaterialGingerLeesDepth1.i1";
connectAttr "MaterialGingerLeesTurbidity.ocr" "MaterialGingerLeesDepth2.i1";
connectAttr "MaterialGingerLeesCloudMatrix.o" "MaterialGingerLeesCloud.uv";
connectAttr "MaterialGingerLeesCloudMatrix.ofs" "MaterialGingerLeesCloud.fs";
connectAttr "MaterialGingerLeesSuspendedMatrix.o" "MaterialGingerLeesSuspended.uv"
		;
connectAttr "MaterialGingerLeesSuspendedMatrix.ofs" "MaterialGingerLeesSuspended.fs"
		;
connectAttr "MaterialGingerLeesLowerCloud0.o" "MaterialGingerLeesLowerCloud.i1[0]"
		;
connectAttr "MaterialGingerLeesLowerCloud1.o" "MaterialGingerLeesLowerCloud.i1[1]"
		;
connectAttr "MaterialGingerLeesLowerCloud2.o" "MaterialGingerLeesLowerCloud.i1[2]"
		;
connectAttr "MaterialGingerLeesLower.ocr" "MaterialGingerLeesLowerCloud0.i1";
connectAttr "MaterialGingerLeesTurbidity.ocr" "MaterialGingerLeesLowerCloud1.i1"
		;
connectAttr "MaterialGingerLeesStrata.ocr" "MaterialGingerLeesLowerCloud2.i1";
connectAttr "MaterialGingerLeesSediment0.o" "MaterialGingerLeesSediment.i1[0]";
connectAttr "MaterialGingerLeesSediment1.o" "MaterialGingerLeesSediment.i1[1]";
connectAttr "MaterialGingerLeesSediment2.o" "MaterialGingerLeesSediment.i1[2]";
connectAttr "MaterialGingerLeesSediment3.o" "MaterialGingerLeesSediment.i1[3]";
connectAttr "MaterialGingerLeesInclusion.ocr" "MaterialGingerLeesSediment0.i1";
connectAttr "MaterialGingerLeesCloud.ocr" "MaterialGingerLeesSediment1.i1";
connectAttr "MaterialGingerLeesLowerCloud.o1" "MaterialGingerLeesSediment2.i1";
connectAttr "MaterialGingerLeesSuspended.ocr" "MaterialGingerLeesSediment3.i1";
connectAttr "MaterialGingerLeesLowerCloud.o1" "MaterialGingerLeesDregs.i1";
connectAttr "MaterialGingerLeesSediment.o1" "MaterialGingerLeesDregs.i2";
connectAttr "MaterialGingerLeesTransmitted0.o" "MaterialGingerLeesTransmitted.i1[0]"
		;
connectAttr "MaterialGingerLeesTransmitted1.o" "MaterialGingerLeesTransmitted.i1[1]"
		;
connectAttr "MaterialGingerLeesTransmitted2.o" "MaterialGingerLeesTransmitted.i1[2]"
		;
connectAttr "MaterialGingerLeesSolution.o1" "MaterialGingerLeesTransmitted0.i1";
connectAttr "MaterialGingerLeesDregs.o" "MaterialGingerLeesTransmitted1.i1";
connectAttr "MaterialGingerLeesEnclosedRim.ocr" "MaterialGingerLeesTransmitted2.i1"
		;
connectAttr "MaterialGingerLeesPath0.o" "MaterialGingerLeesPath.i1[0]";
connectAttr "MaterialGingerLeesPath1.o" "MaterialGingerLeesPath.i1[1]";
connectAttr "MaterialGingerLeesDepth.o1" "MaterialGingerLeesPath0.i1";
connectAttr "MaterialGingerLeesDregs.o" "MaterialGingerLeesPath1.i1";
connectAttr "MaterialGingerLeesSuspendedBody0.o" "MaterialGingerLeesSuspendedBody.i1[0]"
		;
connectAttr "MaterialGingerLeesSuspendedBody1.o" "MaterialGingerLeesSuspendedBody.i1[1]"
		;
connectAttr "MaterialGingerLeesSuspendedBody2.o" "MaterialGingerLeesSuspendedBody.i1[2]"
		;
connectAttr "MaterialGingerLeesDregs.o" "MaterialGingerLeesSuspendedBody0.i1";
connectAttr "MaterialGingerLeesTurbidity.ocr" "MaterialGingerLeesSuspendedBody1.i1"
		;
connectAttr "MaterialGingerLeesSuspended.ocr" "MaterialGingerLeesSuspendedBody2.i1"
		;
connectAttr "MaterialGingerLeesTransmitted.o1" "MaterialGingerLeesBody.v";
connectAttr "MaterialGingerLeesSuspendedBody.o1" "MaterialGingerLeesFinish.v";
connectAttr "MaterialGingerLeesPath.o1" "MaterialGingerLeesFieldSection.v";
connectAttr "MaterialGingerLeesBody.oc" "MaterialGingerLees.base_color";
connectAttr "MaterialGingerLeesFinish.ocr" "MaterialGingerLees.specular_roughness"
		;
connectAttr "MaterialGingerLeesBody.oc" "MaterialGingerLees.transmission_color";
connectAttr "MaterialGingerLeesCloudiness.oc" "MaterialGingerLees.transmission_scatter"
		;
connectAttr "MaterialGingerLeesFieldSection.ocr" "MaterialGingerLeesCloudiness.v"
		;
connectAttr "MaterialGingerLees.out" "MaterialGingerLeesCasting.ss";
connectAttr "MaterialGingerLeesCouponShape.iog" "MaterialGingerLeesCasting.dsm" 
		-na;
connectAttr "MaterialGingerLeesCasting.msg" "materialInfo2.sg";
connectAttr "polyCube2.out" "polyBevel2.ip";
connectAttr "MaterialGingerLeesCouponShape.wm" "polyBevel2.mp";
connectAttr "MaterialGingerLeesFieldSection.ocr" "MaterialGingerLeesRead.i1x";
connectAttr "MaterialGingerLeesFinish.ocr" "MaterialGingerLeesRead.i1y";
connectAttr "MaterialBarrelLemonadeTransverseFrame.o" "MaterialBarrelLemonadeTransverse.uv"
		;
connectAttr "MaterialBarrelLemonadeTransverseFrame.ofs" "MaterialBarrelLemonadeTransverse.fs"
		;
connectAttr "MaterialBarrelLemonadeUpwardFrame.o" "MaterialBarrelLemonadeUpward.uv"
		;
connectAttr "MaterialBarrelLemonadeUpwardFrame.ofs" "MaterialBarrelLemonadeUpward.fs"
		;
connectAttr "MaterialBarrelLemonadeStrataMatrix.o" "MaterialBarrelLemonadeStrata.uv"
		;
connectAttr "MaterialBarrelLemonadeStrataMatrix.ofs" "MaterialBarrelLemonadeStrata.fs"
		;
connectAttr "MaterialBarrelLemonadeTurbidityMatrix.o" "MaterialBarrelLemonadeTurbidity.uv"
		;
connectAttr "MaterialBarrelLemonadeTurbidityMatrix.ofs" "MaterialBarrelLemonadeTurbidity.fs"
		;
connectAttr "MaterialBarrelLemonadeFineMatrix.o" "MaterialBarrelLemonadeFine.uv"
		;
connectAttr "MaterialBarrelLemonadeFineMatrix.ofs" "MaterialBarrelLemonadeFine.fs"
		;
connectAttr "MaterialBarrelLemonadeInterfacesMatrix.o" "MaterialBarrelLemonadeInterfaces.uv"
		;
connectAttr "MaterialBarrelLemonadeInterfacesMatrix.ofs" "MaterialBarrelLemonadeInterfaces.fs"
		;
connectAttr "MaterialBarrelLemonadeTransverse.ocr" "MaterialBarrelLemonadeSection.v"
		;
connectAttr "MaterialBarrelLemonadeUpward.ocr" "MaterialBarrelLemonadeUpper.v";
connectAttr "MaterialBarrelLemonadeUpward.ocr" "MaterialBarrelLemonadeLower.v";
connectAttr "MaterialBarrelLemonadeInterfaces.ocr" "MaterialBarrelLemonadeEnclosedRim.v"
		;
connectAttr "MaterialBarrelLemonadeInterfaces.ocr" "MaterialBarrelLemonadeInclusion.v"
		;
connectAttr "MaterialBarrelLemonadeSolution0.o" "MaterialBarrelLemonadeSolution.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeSolution1.o" "MaterialBarrelLemonadeSolution.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeSolution2.o" "MaterialBarrelLemonadeSolution.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeSolution3.o" "MaterialBarrelLemonadeSolution.i1[3]"
		;
connectAttr "MaterialBarrelLemonadeStrata.ocr" "MaterialBarrelLemonadeSolution0.i1"
		;
connectAttr "MaterialBarrelLemonadeTurbidity.ocr" "MaterialBarrelLemonadeSolution1.i1"
		;
connectAttr "MaterialBarrelLemonadeSection.ocr" "MaterialBarrelLemonadeSolution2.i1"
		;
connectAttr "MaterialBarrelLemonadeFine.ocr" "MaterialBarrelLemonadeSolution3.i1"
		;
connectAttr "MaterialBarrelLemonadeDepth0.o" "MaterialBarrelLemonadeDepth.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeDepth1.o" "MaterialBarrelLemonadeDepth.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeDepth2.o" "MaterialBarrelLemonadeDepth.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeSection.ocr" "MaterialBarrelLemonadeDepth0.i1"
		;
connectAttr "MaterialBarrelLemonadeStrata.ocr" "MaterialBarrelLemonadeDepth1.i1"
		;
connectAttr "MaterialBarrelLemonadeTurbidity.ocr" "MaterialBarrelLemonadeDepth2.i1"
		;
connectAttr "MaterialBarrelLemonadeCloudMatrix.o" "MaterialBarrelLemonadeCloud.uv"
		;
connectAttr "MaterialBarrelLemonadeCloudMatrix.ofs" "MaterialBarrelLemonadeCloud.fs"
		;
connectAttr "MaterialBarrelLemonadeSuspendedMatrix.o" "MaterialBarrelLemonadeSuspended.uv"
		;
connectAttr "MaterialBarrelLemonadeSuspendedMatrix.ofs" "MaterialBarrelLemonadeSuspended.fs"
		;
connectAttr "MaterialBarrelLemonadeLowerCloud0.o" "MaterialBarrelLemonadeLowerCloud.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeLowerCloud1.o" "MaterialBarrelLemonadeLowerCloud.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeLowerCloud2.o" "MaterialBarrelLemonadeLowerCloud.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeLower.ocr" "MaterialBarrelLemonadeLowerCloud0.i1"
		;
connectAttr "MaterialBarrelLemonadeTurbidity.ocr" "MaterialBarrelLemonadeLowerCloud1.i1"
		;
connectAttr "MaterialBarrelLemonadeStrata.ocr" "MaterialBarrelLemonadeLowerCloud2.i1"
		;
connectAttr "MaterialBarrelLemonadeSediment0.o" "MaterialBarrelLemonadeSediment.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeSediment1.o" "MaterialBarrelLemonadeSediment.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeSediment2.o" "MaterialBarrelLemonadeSediment.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeSediment3.o" "MaterialBarrelLemonadeSediment.i1[3]"
		;
connectAttr "MaterialBarrelLemonadeInclusion.ocr" "MaterialBarrelLemonadeSediment0.i1"
		;
connectAttr "MaterialBarrelLemonadeCloud.ocr" "MaterialBarrelLemonadeSediment1.i1"
		;
connectAttr "MaterialBarrelLemonadeLowerCloud.o1" "MaterialBarrelLemonadeSediment2.i1"
		;
connectAttr "MaterialBarrelLemonadeSuspended.ocr" "MaterialBarrelLemonadeSediment3.i1"
		;
connectAttr "MaterialBarrelLemonadeFloating0.o" "MaterialBarrelLemonadeFloating.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeFloating1.o" "MaterialBarrelLemonadeFloating.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeFloating2.o" "MaterialBarrelLemonadeFloating.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeFloating3.o" "MaterialBarrelLemonadeFloating.i1[3]"
		;
connectAttr "MaterialBarrelLemonadeSediment.o1" "MaterialBarrelLemonadeFloating0.i1"
		;
connectAttr "MaterialBarrelLemonadeInclusion.ocr" "MaterialBarrelLemonadeFloating1.i1"
		;
connectAttr "MaterialBarrelLemonadeUpper.ocr" "MaterialBarrelLemonadeFloating2.i1"
		;
connectAttr "MaterialBarrelLemonadeSuspended.ocr" "MaterialBarrelLemonadeFloating3.i1"
		;
connectAttr "MaterialBarrelLemonadeTransmitted0.o" "MaterialBarrelLemonadeTransmitted.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeTransmitted1.o" "MaterialBarrelLemonadeTransmitted.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeTransmitted2.o" "MaterialBarrelLemonadeTransmitted.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeSolution.o1" "MaterialBarrelLemonadeTransmitted0.i1"
		;
connectAttr "MaterialBarrelLemonadeFloating.o1" "MaterialBarrelLemonadeTransmitted1.i1"
		;
connectAttr "MaterialBarrelLemonadeEnclosedRim.ocr" "MaterialBarrelLemonadeTransmitted2.i1"
		;
connectAttr "MaterialBarrelLemonadePath0.o" "MaterialBarrelLemonadePath.i1[0]";
connectAttr "MaterialBarrelLemonadePath1.o" "MaterialBarrelLemonadePath.i1[1]";
connectAttr "MaterialBarrelLemonadeDepth.o1" "MaterialBarrelLemonadePath0.i1";
connectAttr "MaterialBarrelLemonadeFloating.o1" "MaterialBarrelLemonadePath1.i1"
		;
connectAttr "MaterialBarrelLemonadeSuspendedBody0.o" "MaterialBarrelLemonadeSuspendedBody.i1[0]"
		;
connectAttr "MaterialBarrelLemonadeSuspendedBody1.o" "MaterialBarrelLemonadeSuspendedBody.i1[1]"
		;
connectAttr "MaterialBarrelLemonadeSuspendedBody2.o" "MaterialBarrelLemonadeSuspendedBody.i1[2]"
		;
connectAttr "MaterialBarrelLemonadeFloating.o1" "MaterialBarrelLemonadeSuspendedBody0.i1"
		;
connectAttr "MaterialBarrelLemonadeTurbidity.ocr" "MaterialBarrelLemonadeSuspendedBody1.i1"
		;
connectAttr "MaterialBarrelLemonadeSuspended.ocr" "MaterialBarrelLemonadeSuspendedBody2.i1"
		;
connectAttr "MaterialBarrelLemonadeTransmitted.o1" "MaterialBarrelLemonadeBody.v"
		;
connectAttr "MaterialBarrelLemonadeSuspendedBody.o1" "MaterialBarrelLemonadeFinish.v"
		;
connectAttr "MaterialBarrelLemonadePath.o1" "MaterialBarrelLemonadeFieldSection.v"
		;
connectAttr "MaterialBarrelLemonadeBody.oc" "MaterialBarrelLemonade.base_color";
connectAttr "MaterialBarrelLemonadeFinish.ocr" "MaterialBarrelLemonade.specular_roughness"
		;
connectAttr "MaterialBarrelLemonadeBody.oc" "MaterialBarrelLemonade.transmission_color"
		;
connectAttr "MaterialBarrelLemonadeCloudiness.oc" "MaterialBarrelLemonade.transmission_scatter"
		;
connectAttr "MaterialBarrelLemonadeFieldSection.ocr" "MaterialBarrelLemonadeCloudiness.v"
		;
connectAttr "MaterialBarrelLemonade.out" "MaterialBarrelLemonadeCasting.ss";
connectAttr "MaterialBarrelLemonadeCouponShape.iog" "MaterialBarrelLemonadeCasting.dsm"
		 -na;
connectAttr "MaterialBarrelLemonadeCasting.msg" "materialInfo3.sg";
connectAttr "polyCube3.out" "polyBevel3.ip";
connectAttr "MaterialBarrelLemonadeCouponShape.wm" "polyBevel3.mp";
connectAttr "MaterialBarrelLemonadeFieldSection.ocr" "MaterialBarrelLemonadeRead.i1x"
		;
connectAttr "MaterialBarrelLemonadeFinish.ocr" "MaterialBarrelLemonadeRead.i1y";
connectAttr "MaterialLemonSherbetTransverseFrame.o" "MaterialLemonSherbetTransverse.uv"
		;
connectAttr "MaterialLemonSherbetTransverseFrame.ofs" "MaterialLemonSherbetTransverse.fs"
		;
connectAttr "MaterialLemonSherbetUpwardFrame.o" "MaterialLemonSherbetUpward.uv";
connectAttr "MaterialLemonSherbetUpwardFrame.ofs" "MaterialLemonSherbetUpward.fs"
		;
connectAttr "MaterialLemonSherbetStrataMatrix.o" "MaterialLemonSherbetStrata.uv"
		;
connectAttr "MaterialLemonSherbetStrataMatrix.ofs" "MaterialLemonSherbetStrata.fs"
		;
connectAttr "MaterialLemonSherbetTurbidityMatrix.o" "MaterialLemonSherbetTurbidity.uv"
		;
connectAttr "MaterialLemonSherbetTurbidityMatrix.ofs" "MaterialLemonSherbetTurbidity.fs"
		;
connectAttr "MaterialLemonSherbetFineMatrix.o" "MaterialLemonSherbetFine.uv";
connectAttr "MaterialLemonSherbetFineMatrix.ofs" "MaterialLemonSherbetFine.fs";
connectAttr "MaterialLemonSherbetInterfacesMatrix.o" "MaterialLemonSherbetInterfaces.uv"
		;
connectAttr "MaterialLemonSherbetInterfacesMatrix.ofs" "MaterialLemonSherbetInterfaces.fs"
		;
connectAttr "MaterialLemonSherbetTransverse.ocr" "MaterialLemonSherbetSection.v"
		;
connectAttr "MaterialLemonSherbetUpward.ocr" "MaterialLemonSherbetUpper.v";
connectAttr "MaterialLemonSherbetUpward.ocr" "MaterialLemonSherbetLower.v";
connectAttr "MaterialLemonSherbetInterfaces.ocr" "MaterialLemonSherbetEnclosedRim.v"
		;
connectAttr "MaterialLemonSherbetInterfaces.ocr" "MaterialLemonSherbetInclusion.v"
		;
connectAttr "MaterialLemonSherbetSolution0.o" "MaterialLemonSherbetSolution.i1[0]"
		;
connectAttr "MaterialLemonSherbetSolution1.o" "MaterialLemonSherbetSolution.i1[1]"
		;
connectAttr "MaterialLemonSherbetSolution2.o" "MaterialLemonSherbetSolution.i1[2]"
		;
connectAttr "MaterialLemonSherbetSolution3.o" "MaterialLemonSherbetSolution.i1[3]"
		;
connectAttr "MaterialLemonSherbetStrata.ocr" "MaterialLemonSherbetSolution0.i1";
connectAttr "MaterialLemonSherbetTurbidity.ocr" "MaterialLemonSherbetSolution1.i1"
		;
connectAttr "MaterialLemonSherbetSection.ocr" "MaterialLemonSherbetSolution2.i1"
		;
connectAttr "MaterialLemonSherbetFine.ocr" "MaterialLemonSherbetSolution3.i1";
connectAttr "MaterialLemonSherbetDepth0.o" "MaterialLemonSherbetDepth.i1[0]";
connectAttr "MaterialLemonSherbetDepth1.o" "MaterialLemonSherbetDepth.i1[1]";
connectAttr "MaterialLemonSherbetDepth2.o" "MaterialLemonSherbetDepth.i1[2]";
connectAttr "MaterialLemonSherbetSection.ocr" "MaterialLemonSherbetDepth0.i1";
connectAttr "MaterialLemonSherbetStrata.ocr" "MaterialLemonSherbetDepth1.i1";
connectAttr "MaterialLemonSherbetTurbidity.ocr" "MaterialLemonSherbetDepth2.i1";
connectAttr "MaterialLemonSherbetBubblesMatrix.o" "MaterialLemonSherbetBubbles.uv"
		;
connectAttr "MaterialLemonSherbetBubblesMatrix.ofs" "MaterialLemonSherbetBubbles.fs"
		;
connectAttr "MaterialLemonSherbetBubbles.ocr" "MaterialLemonSherbetLamella.v";
connectAttr "MaterialLemonSherbetCrown0.o" "MaterialLemonSherbetCrown.i1[0]";
connectAttr "MaterialLemonSherbetCrown1.o" "MaterialLemonSherbetCrown.i1[1]";
connectAttr "MaterialLemonSherbetCrown2.o" "MaterialLemonSherbetCrown.i1[2]";
connectAttr "MaterialLemonSherbetCrown3.o" "MaterialLemonSherbetCrown.i1[3]";
connectAttr "MaterialLemonSherbetInclusion.ocr" "MaterialLemonSherbetCrown0.i1";
connectAttr "MaterialLemonSherbetEnclosedRim.ocr" "MaterialLemonSherbetCrown1.i1"
		;
connectAttr "MaterialLemonSherbetLamella.ocr" "MaterialLemonSherbetCrown2.i1";
connectAttr "MaterialLemonSherbetTurbidity.ocr" "MaterialLemonSherbetCrown3.i1";
connectAttr "MaterialLemonSherbetCap0.o" "MaterialLemonSherbetCap.i1[0]";
connectAttr "MaterialLemonSherbetCap1.o" "MaterialLemonSherbetCap.i1[1]";
connectAttr "MaterialLemonSherbetCap2.o" "MaterialLemonSherbetCap.i1[2]";
connectAttr "MaterialLemonSherbetUpper.ocr" "MaterialLemonSherbetCap0.i1";
connectAttr "MaterialLemonSherbetStrata.ocr" "MaterialLemonSherbetCap1.i1";
connectAttr "MaterialLemonSherbetTurbidity.ocr" "MaterialLemonSherbetCap2.i1";
connectAttr "MaterialLemonSherbetCrown.o1" "MaterialLemonSherbetIndividualBubbles.i1"
		;
connectAttr "MaterialLemonSherbetStrata.ocr" "MaterialLemonSherbetIndividualBubbles.i2"
		;
connectAttr "MaterialLemonSherbetGas0.o" "MaterialLemonSherbetGas.i1[0]";
connectAttr "MaterialLemonSherbetGas1.o" "MaterialLemonSherbetGas.i1[1]";
connectAttr "MaterialLemonSherbetGas2.o" "MaterialLemonSherbetGas.i1[2]";
connectAttr "MaterialLemonSherbetSolution.o1" "MaterialLemonSherbetGas0.i1";
connectAttr "MaterialLemonSherbetIndividualBubbles.o" "MaterialLemonSherbetGas1.i1"
		;
connectAttr "MaterialLemonSherbetEnclosedRim.ocr" "MaterialLemonSherbetGas2.i1";
connectAttr "MaterialLemonSherbetInterrupted0.o" "MaterialLemonSherbetInterrupted.i1[0]"
		;
connectAttr "MaterialLemonSherbetInterrupted1.o" "MaterialLemonSherbetInterrupted.i1[1]"
		;
connectAttr "MaterialLemonSherbetInterrupted2.o" "MaterialLemonSherbetInterrupted.i1[2]"
		;
connectAttr "MaterialLemonSherbetDepth.o1" "MaterialLemonSherbetInterrupted0.i1"
		;
connectAttr "MaterialLemonSherbetIndividualBubbles.o" "MaterialLemonSherbetInterrupted1.i1"
		;
connectAttr "MaterialLemonSherbetEnclosedRim.ocr" "MaterialLemonSherbetInterrupted2.i1"
		;
connectAttr "MaterialLemonSherbetBurst0.o" "MaterialLemonSherbetBurst.i1[0]";
connectAttr "MaterialLemonSherbetBurst1.o" "MaterialLemonSherbetBurst.i1[1]";
connectAttr "MaterialLemonSherbetBurst2.o" "MaterialLemonSherbetBurst.i1[2]";
connectAttr "MaterialLemonSherbetBurst3.o" "MaterialLemonSherbetBurst.i1[3]";
connectAttr "MaterialLemonSherbetCap.o1" "MaterialLemonSherbetBurst0.i1";
connectAttr "MaterialLemonSherbetEnclosedRim.ocr" "MaterialLemonSherbetBurst1.i1"
		;
connectAttr "MaterialLemonSherbetBubbles.ocr" "MaterialLemonSherbetBurst2.i1";
connectAttr "MaterialLemonSherbetSolution.o1" "MaterialLemonSherbetBurst3.i1";
connectAttr "MaterialLemonSherbetGas.o1" "MaterialLemonSherbetBody.v";
connectAttr "MaterialLemonSherbetBurst.o1" "MaterialLemonSherbetFinish.v";
connectAttr "MaterialLemonSherbetInterrupted.o1" "MaterialLemonSherbetFieldSection.v"
		;
connectAttr "MaterialLemonSherbetBody.oc" "MaterialLemonSherbet.base_color";
connectAttr "MaterialLemonSherbetFinish.ocr" "MaterialLemonSherbet.specular_roughness"
		;
connectAttr "MaterialLemonSherbetBody.oc" "MaterialLemonSherbet.transmission_color"
		;
connectAttr "MaterialLemonSherbetCloudiness.oc" "MaterialLemonSherbet.transmission_scatter"
		;
connectAttr "MaterialLemonSherbetFieldSection.ocr" "MaterialLemonSherbetCloudiness.v"
		;
connectAttr "MaterialLemonSherbet.out" "MaterialLemonSherbetCasting.ss";
connectAttr "MaterialLemonSherbetCouponShape.iog" "MaterialLemonSherbetCasting.dsm"
		 -na;
connectAttr "MaterialLemonSherbetCasting.msg" "materialInfo4.sg";
connectAttr "polyCube4.out" "polyBevel4.ip";
connectAttr "MaterialLemonSherbetCouponShape.wm" "polyBevel4.mp";
connectAttr "MaterialLemonSherbetFieldSection.ocr" "MaterialLemonSherbetRead.i1x"
		;
connectAttr "MaterialLemonSherbetFinish.ocr" "MaterialLemonSherbetRead.i1y";
connectAttr "MaterialElderCupTransverseFrame.o" "MaterialElderCupTransverse.uv";
connectAttr "MaterialElderCupTransverseFrame.ofs" "MaterialElderCupTransverse.fs"
		;
connectAttr "MaterialElderCupUpwardFrame.o" "MaterialElderCupUpward.uv";
connectAttr "MaterialElderCupUpwardFrame.ofs" "MaterialElderCupUpward.fs";
connectAttr "MaterialElderCupStrataMatrix.o" "MaterialElderCupStrata.uv";
connectAttr "MaterialElderCupStrataMatrix.ofs" "MaterialElderCupStrata.fs";
connectAttr "MaterialElderCupTurbidityMatrix.o" "MaterialElderCupTurbidity.uv";
connectAttr "MaterialElderCupTurbidityMatrix.ofs" "MaterialElderCupTurbidity.fs"
		;
connectAttr "MaterialElderCupFineMatrix.o" "MaterialElderCupFine.uv";
connectAttr "MaterialElderCupFineMatrix.ofs" "MaterialElderCupFine.fs";
connectAttr "MaterialElderCupInterfacesMatrix.o" "MaterialElderCupInterfaces.uv"
		;
connectAttr "MaterialElderCupInterfacesMatrix.ofs" "MaterialElderCupInterfaces.fs"
		;
connectAttr "MaterialElderCupTransverse.ocr" "MaterialElderCupSection.v";
connectAttr "MaterialElderCupUpward.ocr" "MaterialElderCupUpper.v";
connectAttr "MaterialElderCupUpward.ocr" "MaterialElderCupLower.v";
connectAttr "MaterialElderCupInterfaces.ocr" "MaterialElderCupEnclosedRim.v";
connectAttr "MaterialElderCupInterfaces.ocr" "MaterialElderCupInclusion.v";
connectAttr "MaterialElderCupSolution0.o" "MaterialElderCupSolution.i1[0]";
connectAttr "MaterialElderCupSolution1.o" "MaterialElderCupSolution.i1[1]";
connectAttr "MaterialElderCupSolution2.o" "MaterialElderCupSolution.i1[2]";
connectAttr "MaterialElderCupSolution3.o" "MaterialElderCupSolution.i1[3]";
connectAttr "MaterialElderCupStrata.ocr" "MaterialElderCupSolution0.i1";
connectAttr "MaterialElderCupTurbidity.ocr" "MaterialElderCupSolution1.i1";
connectAttr "MaterialElderCupSection.ocr" "MaterialElderCupSolution2.i1";
connectAttr "MaterialElderCupFine.ocr" "MaterialElderCupSolution3.i1";
connectAttr "MaterialElderCupDepth0.o" "MaterialElderCupDepth.i1[0]";
connectAttr "MaterialElderCupDepth1.o" "MaterialElderCupDepth.i1[1]";
connectAttr "MaterialElderCupDepth2.o" "MaterialElderCupDepth.i1[2]";
connectAttr "MaterialElderCupSection.ocr" "MaterialElderCupDepth0.i1";
connectAttr "MaterialElderCupStrata.ocr" "MaterialElderCupDepth1.i1";
connectAttr "MaterialElderCupTurbidity.ocr" "MaterialElderCupDepth2.i1";
connectAttr "MaterialElderCupWispsMatrix.o" "MaterialElderCupWisps.uv";
connectAttr "MaterialElderCupWispsMatrix.ofs" "MaterialElderCupWisps.fs";
connectAttr "MaterialElderCupInfusion0.o" "MaterialElderCupInfusion.i1[0]";
connectAttr "MaterialElderCupInfusion1.o" "MaterialElderCupInfusion.i1[1]";
connectAttr "MaterialElderCupInfusion2.o" "MaterialElderCupInfusion.i1[2]";
connectAttr "MaterialElderCupSolution.o1" "MaterialElderCupInfusion0.i1";
connectAttr "MaterialElderCupWisps.ocr" "MaterialElderCupInfusion1.i1";
connectAttr "MaterialElderCupDepth.o1" "MaterialElderCupInfusion2.i1";
connectAttr "MaterialElderCupPigment0.o" "MaterialElderCupPigment.i1[0]";
connectAttr "MaterialElderCupPigment1.o" "MaterialElderCupPigment.i1[1]";
connectAttr "MaterialElderCupPigment2.o" "MaterialElderCupPigment.i1[2]";
connectAttr "MaterialElderCupTurbidity.ocr" "MaterialElderCupPigment0.i1";
connectAttr "MaterialElderCupInfusion.o1" "MaterialElderCupPigment1.i1";
connectAttr "MaterialElderCupLower.ocr" "MaterialElderCupPigment2.i1";
connectAttr "MaterialElderCupLens0.o" "MaterialElderCupLens.i1[0]";
connectAttr "MaterialElderCupLens1.o" "MaterialElderCupLens.i1[1]";
connectAttr "MaterialElderCupDepth.o1" "MaterialElderCupLens0.i1";
connectAttr "MaterialElderCupWisps.ocr" "MaterialElderCupLens1.i1";
connectAttr "MaterialElderCupBalm0.o" "MaterialElderCupBalm.i1[0]";
connectAttr "MaterialElderCupBalm1.o" "MaterialElderCupBalm.i1[1]";
connectAttr "MaterialElderCupBalm2.o" "MaterialElderCupBalm.i1[2]";
connectAttr "MaterialElderCupBalm3.o" "MaterialElderCupBalm.i1[3]";
connectAttr "MaterialElderCupStrata.ocr" "MaterialElderCupBalm0.i1";
connectAttr "MaterialElderCupWisps.ocr" "MaterialElderCupBalm1.i1";
connectAttr "MaterialElderCupFine.ocr" "MaterialElderCupBalm2.i1";
connectAttr "MaterialElderCupSolution.o1" "MaterialElderCupBalm3.i1";
connectAttr "MaterialElderCupPigment.o1" "MaterialElderCupBody.v";
connectAttr "MaterialElderCupBalm.o1" "MaterialElderCupFinish.v";
connectAttr "MaterialElderCupLens.o1" "MaterialElderCupFieldSection.v";
connectAttr "MaterialElderCupBody.oc" "MaterialElderCup.base_color";
connectAttr "MaterialElderCupFinish.ocr" "MaterialElderCup.specular_roughness";
connectAttr "MaterialElderCupBody.oc" "MaterialElderCup.transmission_color";
connectAttr "MaterialElderCupCloudiness.oc" "MaterialElderCup.transmission_scatter"
		;
connectAttr "MaterialElderCupFieldSection.ocr" "MaterialElderCupCloudiness.v";
connectAttr "MaterialElderCup.out" "MaterialElderCupCasting.ss";
connectAttr "MaterialElderCupCouponShape.iog" "MaterialElderCupCasting.dsm" -na;
connectAttr "MaterialElderCupCasting.msg" "materialInfo5.sg";
connectAttr "polyCube5.out" "polyBevel5.ip";
connectAttr "MaterialElderCupCouponShape.wm" "polyBevel5.mp";
connectAttr "MaterialElderCupFieldSection.ocr" "MaterialElderCupRead.i1x";
connectAttr "MaterialElderCupFinish.ocr" "MaterialElderCupRead.i1y";
connectAttr "MaterialSaloopCupTransverseFrame.o" "MaterialSaloopCupTransverse.uv"
		;
connectAttr "MaterialSaloopCupTransverseFrame.ofs" "MaterialSaloopCupTransverse.fs"
		;
connectAttr "MaterialSaloopCupUpwardFrame.o" "MaterialSaloopCupUpward.uv";
connectAttr "MaterialSaloopCupUpwardFrame.ofs" "MaterialSaloopCupUpward.fs";
connectAttr "MaterialSaloopCupStrataMatrix.o" "MaterialSaloopCupStrata.uv";
connectAttr "MaterialSaloopCupStrataMatrix.ofs" "MaterialSaloopCupStrata.fs";
connectAttr "MaterialSaloopCupTurbidityMatrix.o" "MaterialSaloopCupTurbidity.uv"
		;
connectAttr "MaterialSaloopCupTurbidityMatrix.ofs" "MaterialSaloopCupTurbidity.fs"
		;
connectAttr "MaterialSaloopCupFineMatrix.o" "MaterialSaloopCupFine.uv";
connectAttr "MaterialSaloopCupFineMatrix.ofs" "MaterialSaloopCupFine.fs";
connectAttr "MaterialSaloopCupInterfacesMatrix.o" "MaterialSaloopCupInterfaces.uv"
		;
connectAttr "MaterialSaloopCupInterfacesMatrix.ofs" "MaterialSaloopCupInterfaces.fs"
		;
connectAttr "MaterialSaloopCupTransverse.ocr" "MaterialSaloopCupSection.v";
connectAttr "MaterialSaloopCupUpward.ocr" "MaterialSaloopCupUpper.v";
connectAttr "MaterialSaloopCupUpward.ocr" "MaterialSaloopCupLower.v";
connectAttr "MaterialSaloopCupInterfaces.ocr" "MaterialSaloopCupEnclosedRim.v";
connectAttr "MaterialSaloopCupInterfaces.ocr" "MaterialSaloopCupInclusion.v";
connectAttr "MaterialSaloopCupSolution0.o" "MaterialSaloopCupSolution.i1[0]";
connectAttr "MaterialSaloopCupSolution1.o" "MaterialSaloopCupSolution.i1[1]";
connectAttr "MaterialSaloopCupSolution2.o" "MaterialSaloopCupSolution.i1[2]";
connectAttr "MaterialSaloopCupSolution3.o" "MaterialSaloopCupSolution.i1[3]";
connectAttr "MaterialSaloopCupStrata.ocr" "MaterialSaloopCupSolution0.i1";
connectAttr "MaterialSaloopCupTurbidity.ocr" "MaterialSaloopCupSolution1.i1";
connectAttr "MaterialSaloopCupSection.ocr" "MaterialSaloopCupSolution2.i1";
connectAttr "MaterialSaloopCupFine.ocr" "MaterialSaloopCupSolution3.i1";
connectAttr "MaterialSaloopCupDepth0.o" "MaterialSaloopCupDepth.i1[0]";
connectAttr "MaterialSaloopCupDepth1.o" "MaterialSaloopCupDepth.i1[1]";
connectAttr "MaterialSaloopCupDepth2.o" "MaterialSaloopCupDepth.i1[2]";
connectAttr "MaterialSaloopCupSection.ocr" "MaterialSaloopCupDepth0.i1";
connectAttr "MaterialSaloopCupStrata.ocr" "MaterialSaloopCupDepth1.i1";
connectAttr "MaterialSaloopCupTurbidity.ocr" "MaterialSaloopCupDepth2.i1";
connectAttr "MaterialSaloopCupGlobulesMatrix.o" "MaterialSaloopCupGlobules.uv";
connectAttr "MaterialSaloopCupGlobulesMatrix.ofs" "MaterialSaloopCupGlobules.fs"
		;
connectAttr "MaterialSaloopCupDispersedMatrix.o" "MaterialSaloopCupDispersed.uv"
		;
connectAttr "MaterialSaloopCupDispersedMatrix.ofs" "MaterialSaloopCupDispersed.fs"
		;
connectAttr "MaterialSaloopCupUnmixed0.o" "MaterialSaloopCupUnmixed.i1[0]";
connectAttr "MaterialSaloopCupUnmixed1.o" "MaterialSaloopCupUnmixed.i1[1]";
connectAttr "MaterialSaloopCupUnmixed2.o" "MaterialSaloopCupUnmixed.i1[2]";
connectAttr "MaterialSaloopCupUnmixed3.o" "MaterialSaloopCupUnmixed.i1[3]";
connectAttr "MaterialSaloopCupDispersed.ocr" "MaterialSaloopCupUnmixed0.i1";
connectAttr "MaterialSaloopCupStrata.ocr" "MaterialSaloopCupUnmixed1.i1";
connectAttr "MaterialSaloopCupUpper.ocr" "MaterialSaloopCupUnmixed2.i1";
connectAttr "MaterialSaloopCupEnclosedRim.ocr" "MaterialSaloopCupUnmixed3.i1";
connectAttr "MaterialSaloopCupContinuous0.o" "MaterialSaloopCupContinuous.i1[0]"
		;
connectAttr "MaterialSaloopCupContinuous1.o" "MaterialSaloopCupContinuous.i1[1]"
		;
connectAttr "MaterialSaloopCupContinuous2.o" "MaterialSaloopCupContinuous.i1[2]"
		;
connectAttr "MaterialSaloopCupContinuous3.o" "MaterialSaloopCupContinuous.i1[3]"
		;
connectAttr "MaterialSaloopCupGlobules.ocr" "MaterialSaloopCupContinuous0.i1";
connectAttr "MaterialSaloopCupFine.ocr" "MaterialSaloopCupContinuous1.i1";
connectAttr "MaterialSaloopCupUnmixed.o1" "MaterialSaloopCupContinuous2.i1";
connectAttr "MaterialSaloopCupTurbidity.ocr" "MaterialSaloopCupContinuous3.i1";
connectAttr "MaterialSaloopCupUnmixed.o1" "MaterialSaloopCupCoils.v";
connectAttr "MaterialSaloopCupCoils.ocr" "MaterialSaloopCupMarbling.c1r";
connectAttr "MaterialSaloopCupContinuous.o1" "MaterialSaloopCupMarbling.c2r";
connectAttr "MaterialSaloopCupTurbidity.ocr" "MaterialSaloopCupMarbling.b";
connectAttr "MaterialSaloopCupOilAndWater0.o" "MaterialSaloopCupOilAndWater.i1[0]"
		;
connectAttr "MaterialSaloopCupOilAndWater1.o" "MaterialSaloopCupOilAndWater.i1[1]"
		;
connectAttr "MaterialSaloopCupSolution.o1" "MaterialSaloopCupOilAndWater0.i1";
connectAttr "MaterialSaloopCupMarbling.opr" "MaterialSaloopCupOilAndWater1.i1";
connectAttr "MaterialSaloopCupTurbid0.o" "MaterialSaloopCupTurbid.i1[0]";
connectAttr "MaterialSaloopCupTurbid1.o" "MaterialSaloopCupTurbid.i1[1]";
connectAttr "MaterialSaloopCupTurbid2.o" "MaterialSaloopCupTurbid.i1[2]";
connectAttr "MaterialSaloopCupDepth.o1" "MaterialSaloopCupTurbid0.i1";
connectAttr "MaterialSaloopCupMarbling.opr" "MaterialSaloopCupTurbid1.i1";
connectAttr "MaterialSaloopCupUnmixed.o1" "MaterialSaloopCupTurbid2.i1";
connectAttr "MaterialSaloopCupClarity0.o" "MaterialSaloopCupClarity.i1[0]";
connectAttr "MaterialSaloopCupClarity1.o" "MaterialSaloopCupClarity.i1[1]";
connectAttr "MaterialSaloopCupClarity2.o" "MaterialSaloopCupClarity.i1[2]";
connectAttr "MaterialSaloopCupClarity3.o" "MaterialSaloopCupClarity.i1[3]";
connectAttr "MaterialSaloopCupGlobules.ocr" "MaterialSaloopCupClarity0.i1";
connectAttr "MaterialSaloopCupUnmixed.o1" "MaterialSaloopCupClarity1.i1";
connectAttr "MaterialSaloopCupMarbling.opr" "MaterialSaloopCupClarity2.i1";
connectAttr "MaterialSaloopCupFine.ocr" "MaterialSaloopCupClarity3.i1";
connectAttr "MaterialSaloopCupOilAndWater.o1" "MaterialSaloopCupBody.v";
connectAttr "MaterialSaloopCupClarity.o1" "MaterialSaloopCupFinish.v";
connectAttr "MaterialSaloopCupTurbid.o1" "MaterialSaloopCupFieldSection.v";
connectAttr "MaterialSaloopCupBody.oc" "MaterialSaloopCup.base_color";
connectAttr "MaterialSaloopCupFinish.ocr" "MaterialSaloopCup.specular_roughness"
		;
connectAttr "MaterialSaloopCupBody.oc" "MaterialSaloopCup.transmission_color";
connectAttr "MaterialSaloopCupCloudiness.oc" "MaterialSaloopCup.transmission_scatter"
		;
connectAttr "MaterialSaloopCupFieldSection.ocr" "MaterialSaloopCupCloudiness.v";
connectAttr "MaterialSaloopCup.out" "MaterialSaloopCupCasting.ss";
connectAttr "MaterialSaloopCupCouponShape.iog" "MaterialSaloopCupCasting.dsm" -na
		;
connectAttr "MaterialSaloopCupCasting.msg" "materialInfo6.sg";
connectAttr "polyCube6.out" "polyBevel6.ip";
connectAttr "MaterialSaloopCupCouponShape.wm" "polyBevel6.mp";
connectAttr "MaterialSaloopCupFieldSection.ocr" "MaterialSaloopCupRead.i1x";
connectAttr "MaterialSaloopCupFinish.ocr" "MaterialSaloopCupRead.i1y";
connectAttr "MaterialSodaBottleTransverseFrame.o" "MaterialSodaBottleTransverse.uv"
		;
connectAttr "MaterialSodaBottleTransverseFrame.ofs" "MaterialSodaBottleTransverse.fs"
		;
connectAttr "MaterialSodaBottleUpwardFrame.o" "MaterialSodaBottleUpward.uv";
connectAttr "MaterialSodaBottleUpwardFrame.ofs" "MaterialSodaBottleUpward.fs";
connectAttr "MaterialSodaBottleStrataMatrix.o" "MaterialSodaBottleStrata.uv";
connectAttr "MaterialSodaBottleStrataMatrix.ofs" "MaterialSodaBottleStrata.fs";
connectAttr "MaterialSodaBottleTurbidityMatrix.o" "MaterialSodaBottleTurbidity.uv"
		;
connectAttr "MaterialSodaBottleTurbidityMatrix.ofs" "MaterialSodaBottleTurbidity.fs"
		;
connectAttr "MaterialSodaBottleFineMatrix.o" "MaterialSodaBottleFine.uv";
connectAttr "MaterialSodaBottleFineMatrix.ofs" "MaterialSodaBottleFine.fs";
connectAttr "MaterialSodaBottleInterfacesMatrix.o" "MaterialSodaBottleInterfaces.uv"
		;
connectAttr "MaterialSodaBottleInterfacesMatrix.ofs" "MaterialSodaBottleInterfaces.fs"
		;
connectAttr "MaterialSodaBottleTransverse.ocr" "MaterialSodaBottleSection.v";
connectAttr "MaterialSodaBottleUpward.ocr" "MaterialSodaBottleUpper.v";
connectAttr "MaterialSodaBottleUpward.ocr" "MaterialSodaBottleLower.v";
connectAttr "MaterialSodaBottleInterfaces.ocr" "MaterialSodaBottleEnclosedRim.v"
		;
connectAttr "MaterialSodaBottleInterfaces.ocr" "MaterialSodaBottleInclusion.v";
connectAttr "MaterialSodaBottleSolution0.o" "MaterialSodaBottleSolution.i1[0]";
connectAttr "MaterialSodaBottleSolution1.o" "MaterialSodaBottleSolution.i1[1]";
connectAttr "MaterialSodaBottleSolution2.o" "MaterialSodaBottleSolution.i1[2]";
connectAttr "MaterialSodaBottleSolution3.o" "MaterialSodaBottleSolution.i1[3]";
connectAttr "MaterialSodaBottleStrata.ocr" "MaterialSodaBottleSolution0.i1";
connectAttr "MaterialSodaBottleTurbidity.ocr" "MaterialSodaBottleSolution1.i1";
connectAttr "MaterialSodaBottleSection.ocr" "MaterialSodaBottleSolution2.i1";
connectAttr "MaterialSodaBottleFine.ocr" "MaterialSodaBottleSolution3.i1";
connectAttr "MaterialSodaBottleDepth0.o" "MaterialSodaBottleDepth.i1[0]";
connectAttr "MaterialSodaBottleDepth1.o" "MaterialSodaBottleDepth.i1[1]";
connectAttr "MaterialSodaBottleDepth2.o" "MaterialSodaBottleDepth.i1[2]";
connectAttr "MaterialSodaBottleSection.ocr" "MaterialSodaBottleDepth0.i1";
connectAttr "MaterialSodaBottleStrata.ocr" "MaterialSodaBottleDepth1.i1";
connectAttr "MaterialSodaBottleTurbidity.ocr" "MaterialSodaBottleDepth2.i1";
connectAttr "MaterialSodaBottleBubblesMatrix.o" "MaterialSodaBottleBubbles.uv";
connectAttr "MaterialSodaBottleBubblesMatrix.ofs" "MaterialSodaBottleBubbles.fs"
		;
connectAttr "MaterialSodaBottleBubbles.ocr" "MaterialSodaBottleLamella.v";
connectAttr "MaterialSodaBottleCrown0.o" "MaterialSodaBottleCrown.i1[0]";
connectAttr "MaterialSodaBottleCrown1.o" "MaterialSodaBottleCrown.i1[1]";
connectAttr "MaterialSodaBottleCrown2.o" "MaterialSodaBottleCrown.i1[2]";
connectAttr "MaterialSodaBottleCrown3.o" "MaterialSodaBottleCrown.i1[3]";
connectAttr "MaterialSodaBottleInclusion.ocr" "MaterialSodaBottleCrown0.i1";
connectAttr "MaterialSodaBottleEnclosedRim.ocr" "MaterialSodaBottleCrown1.i1";
connectAttr "MaterialSodaBottleLamella.ocr" "MaterialSodaBottleCrown2.i1";
connectAttr "MaterialSodaBottleTurbidity.ocr" "MaterialSodaBottleCrown3.i1";
connectAttr "MaterialSodaBottleCap0.o" "MaterialSodaBottleCap.i1[0]";
connectAttr "MaterialSodaBottleCap1.o" "MaterialSodaBottleCap.i1[1]";
connectAttr "MaterialSodaBottleCap2.o" "MaterialSodaBottleCap.i1[2]";
connectAttr "MaterialSodaBottleUpper.ocr" "MaterialSodaBottleCap0.i1";
connectAttr "MaterialSodaBottleStrata.ocr" "MaterialSodaBottleCap1.i1";
connectAttr "MaterialSodaBottleTurbidity.ocr" "MaterialSodaBottleCap2.i1";
connectAttr "MaterialSodaBottleCrown.o1" "MaterialSodaBottleIndividualBubbles.i1"
		;
connectAttr "MaterialSodaBottleStrata.ocr" "MaterialSodaBottleIndividualBubbles.i2"
		;
connectAttr "MaterialSodaBottleGas0.o" "MaterialSodaBottleGas.i1[0]";
connectAttr "MaterialSodaBottleGas1.o" "MaterialSodaBottleGas.i1[1]";
connectAttr "MaterialSodaBottleGas2.o" "MaterialSodaBottleGas.i1[2]";
connectAttr "MaterialSodaBottleSolution.o1" "MaterialSodaBottleGas0.i1";
connectAttr "MaterialSodaBottleIndividualBubbles.o" "MaterialSodaBottleGas1.i1";
connectAttr "MaterialSodaBottleEnclosedRim.ocr" "MaterialSodaBottleGas2.i1";
connectAttr "MaterialSodaBottleInterrupted0.o" "MaterialSodaBottleInterrupted.i1[0]"
		;
connectAttr "MaterialSodaBottleInterrupted1.o" "MaterialSodaBottleInterrupted.i1[1]"
		;
connectAttr "MaterialSodaBottleInterrupted2.o" "MaterialSodaBottleInterrupted.i1[2]"
		;
connectAttr "MaterialSodaBottleDepth.o1" "MaterialSodaBottleInterrupted0.i1";
connectAttr "MaterialSodaBottleIndividualBubbles.o" "MaterialSodaBottleInterrupted1.i1"
		;
connectAttr "MaterialSodaBottleEnclosedRim.ocr" "MaterialSodaBottleInterrupted2.i1"
		;
connectAttr "MaterialSodaBottleBurst0.o" "MaterialSodaBottleBurst.i1[0]";
connectAttr "MaterialSodaBottleBurst1.o" "MaterialSodaBottleBurst.i1[1]";
connectAttr "MaterialSodaBottleBurst2.o" "MaterialSodaBottleBurst.i1[2]";
connectAttr "MaterialSodaBottleBurst3.o" "MaterialSodaBottleBurst.i1[3]";
connectAttr "MaterialSodaBottleCap.o1" "MaterialSodaBottleBurst0.i1";
connectAttr "MaterialSodaBottleEnclosedRim.ocr" "MaterialSodaBottleBurst1.i1";
connectAttr "MaterialSodaBottleBubbles.ocr" "MaterialSodaBottleBurst2.i1";
connectAttr "MaterialSodaBottleSolution.o1" "MaterialSodaBottleBurst3.i1";
connectAttr "MaterialSodaBottleGas.o1" "MaterialSodaBottleBody.v";
connectAttr "MaterialSodaBottleBurst.o1" "MaterialSodaBottleFinish.v";
connectAttr "MaterialSodaBottleInterrupted.o1" "MaterialSodaBottleFieldSection.v"
		;
connectAttr "MaterialSodaBottleBody.oc" "MaterialSodaBottle.base_color";
connectAttr "MaterialSodaBottleFinish.ocr" "MaterialSodaBottle.specular_roughness"
		;
connectAttr "MaterialSodaBottleBody.oc" "MaterialSodaBottle.transmission_color";
connectAttr "MaterialSodaBottleCloudiness.oc" "MaterialSodaBottle.transmission_scatter"
		;
connectAttr "MaterialSodaBottleFieldSection.ocr" "MaterialSodaBottleCloudiness.v"
		;
connectAttr "MaterialSodaBottle.out" "MaterialSodaBottleCasting.ss";
connectAttr "MaterialSodaBottleCouponShape.iog" "MaterialSodaBottleCasting.dsm" 
		-na;
connectAttr "MaterialSodaBottleCasting.msg" "materialInfo7.sg";
connectAttr "polyCube7.out" "polyBevel7.ip";
connectAttr "MaterialSodaBottleCouponShape.wm" "polyBevel7.mp";
connectAttr "MaterialSodaBottleFieldSection.ocr" "MaterialSodaBottleRead.i1x";
connectAttr "MaterialSodaBottleFinish.ocr" "MaterialSodaBottleRead.i1y";
connectAttr "MaterialOrgeatTransverseFrame.o" "MaterialOrgeatTransverse.uv";
connectAttr "MaterialOrgeatTransverseFrame.ofs" "MaterialOrgeatTransverse.fs";
connectAttr "MaterialOrgeatUpwardFrame.o" "MaterialOrgeatUpward.uv";
connectAttr "MaterialOrgeatUpwardFrame.ofs" "MaterialOrgeatUpward.fs";
connectAttr "MaterialOrgeatStrataMatrix.o" "MaterialOrgeatStrata.uv";
connectAttr "MaterialOrgeatStrataMatrix.ofs" "MaterialOrgeatStrata.fs";
connectAttr "MaterialOrgeatTurbidityMatrix.o" "MaterialOrgeatTurbidity.uv";
connectAttr "MaterialOrgeatTurbidityMatrix.ofs" "MaterialOrgeatTurbidity.fs";
connectAttr "MaterialOrgeatFineMatrix.o" "MaterialOrgeatFine.uv";
connectAttr "MaterialOrgeatFineMatrix.ofs" "MaterialOrgeatFine.fs";
connectAttr "MaterialOrgeatInterfacesMatrix.o" "MaterialOrgeatInterfaces.uv";
connectAttr "MaterialOrgeatInterfacesMatrix.ofs" "MaterialOrgeatInterfaces.fs";
connectAttr "MaterialOrgeatTransverse.ocr" "MaterialOrgeatSection.v";
connectAttr "MaterialOrgeatUpward.ocr" "MaterialOrgeatUpper.v";
connectAttr "MaterialOrgeatUpward.ocr" "MaterialOrgeatLower.v";
connectAttr "MaterialOrgeatInterfaces.ocr" "MaterialOrgeatEnclosedRim.v";
connectAttr "MaterialOrgeatInterfaces.ocr" "MaterialOrgeatInclusion.v";
connectAttr "MaterialOrgeatSolution0.o" "MaterialOrgeatSolution.i1[0]";
connectAttr "MaterialOrgeatSolution1.o" "MaterialOrgeatSolution.i1[1]";
connectAttr "MaterialOrgeatSolution2.o" "MaterialOrgeatSolution.i1[2]";
connectAttr "MaterialOrgeatSolution3.o" "MaterialOrgeatSolution.i1[3]";
connectAttr "MaterialOrgeatStrata.ocr" "MaterialOrgeatSolution0.i1";
connectAttr "MaterialOrgeatTurbidity.ocr" "MaterialOrgeatSolution1.i1";
connectAttr "MaterialOrgeatSection.ocr" "MaterialOrgeatSolution2.i1";
connectAttr "MaterialOrgeatFine.ocr" "MaterialOrgeatSolution3.i1";
connectAttr "MaterialOrgeatDepth0.o" "MaterialOrgeatDepth.i1[0]";
connectAttr "MaterialOrgeatDepth1.o" "MaterialOrgeatDepth.i1[1]";
connectAttr "MaterialOrgeatDepth2.o" "MaterialOrgeatDepth.i1[2]";
connectAttr "MaterialOrgeatSection.ocr" "MaterialOrgeatDepth0.i1";
connectAttr "MaterialOrgeatStrata.ocr" "MaterialOrgeatDepth1.i1";
connectAttr "MaterialOrgeatTurbidity.ocr" "MaterialOrgeatDepth2.i1";
connectAttr "MaterialOrgeatGlobulesMatrix.o" "MaterialOrgeatGlobules.uv";
connectAttr "MaterialOrgeatGlobulesMatrix.ofs" "MaterialOrgeatGlobules.fs";
connectAttr "MaterialOrgeatDispersedMatrix.o" "MaterialOrgeatDispersed.uv";
connectAttr "MaterialOrgeatDispersedMatrix.ofs" "MaterialOrgeatDispersed.fs";
connectAttr "MaterialOrgeatUnmixed0.o" "MaterialOrgeatUnmixed.i1[0]";
connectAttr "MaterialOrgeatUnmixed1.o" "MaterialOrgeatUnmixed.i1[1]";
connectAttr "MaterialOrgeatUnmixed2.o" "MaterialOrgeatUnmixed.i1[2]";
connectAttr "MaterialOrgeatUnmixed3.o" "MaterialOrgeatUnmixed.i1[3]";
connectAttr "MaterialOrgeatDispersed.ocr" "MaterialOrgeatUnmixed0.i1";
connectAttr "MaterialOrgeatStrata.ocr" "MaterialOrgeatUnmixed1.i1";
connectAttr "MaterialOrgeatUpper.ocr" "MaterialOrgeatUnmixed2.i1";
connectAttr "MaterialOrgeatEnclosedRim.ocr" "MaterialOrgeatUnmixed3.i1";
connectAttr "MaterialOrgeatContinuous0.o" "MaterialOrgeatContinuous.i1[0]";
connectAttr "MaterialOrgeatContinuous1.o" "MaterialOrgeatContinuous.i1[1]";
connectAttr "MaterialOrgeatContinuous2.o" "MaterialOrgeatContinuous.i1[2]";
connectAttr "MaterialOrgeatContinuous3.o" "MaterialOrgeatContinuous.i1[3]";
connectAttr "MaterialOrgeatGlobules.ocr" "MaterialOrgeatContinuous0.i1";
connectAttr "MaterialOrgeatFine.ocr" "MaterialOrgeatContinuous1.i1";
connectAttr "MaterialOrgeatUnmixed.o1" "MaterialOrgeatContinuous2.i1";
connectAttr "MaterialOrgeatTurbidity.ocr" "MaterialOrgeatContinuous3.i1";
connectAttr "MaterialOrgeatOilAndWater0.o" "MaterialOrgeatOilAndWater.i1[0]";
connectAttr "MaterialOrgeatOilAndWater1.o" "MaterialOrgeatOilAndWater.i1[1]";
connectAttr "MaterialOrgeatSolution.o1" "MaterialOrgeatOilAndWater0.i1";
connectAttr "MaterialOrgeatContinuous.o1" "MaterialOrgeatOilAndWater1.i1";
connectAttr "MaterialOrgeatTurbid0.o" "MaterialOrgeatTurbid.i1[0]";
connectAttr "MaterialOrgeatTurbid1.o" "MaterialOrgeatTurbid.i1[1]";
connectAttr "MaterialOrgeatTurbid2.o" "MaterialOrgeatTurbid.i1[2]";
connectAttr "MaterialOrgeatDepth.o1" "MaterialOrgeatTurbid0.i1";
connectAttr "MaterialOrgeatContinuous.o1" "MaterialOrgeatTurbid1.i1";
connectAttr "MaterialOrgeatUnmixed.o1" "MaterialOrgeatTurbid2.i1";
connectAttr "MaterialOrgeatClarity0.o" "MaterialOrgeatClarity.i1[0]";
connectAttr "MaterialOrgeatClarity1.o" "MaterialOrgeatClarity.i1[1]";
connectAttr "MaterialOrgeatClarity2.o" "MaterialOrgeatClarity.i1[2]";
connectAttr "MaterialOrgeatClarity3.o" "MaterialOrgeatClarity.i1[3]";
connectAttr "MaterialOrgeatGlobules.ocr" "MaterialOrgeatClarity0.i1";
connectAttr "MaterialOrgeatUnmixed.o1" "MaterialOrgeatClarity1.i1";
connectAttr "MaterialOrgeatContinuous.o1" "MaterialOrgeatClarity2.i1";
connectAttr "MaterialOrgeatFine.ocr" "MaterialOrgeatClarity3.i1";
connectAttr "MaterialOrgeatOilAndWater.o1" "MaterialOrgeatBody.v";
connectAttr "MaterialOrgeatClarity.o1" "MaterialOrgeatFinish.v";
connectAttr "MaterialOrgeatTurbid.o1" "MaterialOrgeatFieldSection.v";
connectAttr "MaterialOrgeatBody.oc" "MaterialOrgeat.base_color";
connectAttr "MaterialOrgeatFinish.ocr" "MaterialOrgeat.specular_roughness";
connectAttr "MaterialOrgeatBody.oc" "MaterialOrgeat.transmission_color";
connectAttr "MaterialOrgeatCloudiness.oc" "MaterialOrgeat.transmission_scatter";
connectAttr "MaterialOrgeatFieldSection.ocr" "MaterialOrgeatCloudiness.v";
connectAttr "MaterialOrgeat.out" "MaterialOrgeatCasting.ss";
connectAttr "MaterialOrgeatCouponShape.iog" "MaterialOrgeatCasting.dsm" -na;
connectAttr "MaterialOrgeatCasting.msg" "materialInfo8.sg";
connectAttr "polyCube8.out" "polyBevel8.ip";
connectAttr "MaterialOrgeatCouponShape.wm" "polyBevel8.mp";
connectAttr "MaterialOrgeatFieldSection.ocr" "MaterialOrgeatRead.i1x";
connectAttr "MaterialOrgeatFinish.ocr" "MaterialOrgeatRead.i1y";
connectAttr "MaterialDarkPorterTransverseFrame.o" "MaterialDarkPorterTransverse.uv"
		;
connectAttr "MaterialDarkPorterTransverseFrame.ofs" "MaterialDarkPorterTransverse.fs"
		;
connectAttr "MaterialDarkPorterUpwardFrame.o" "MaterialDarkPorterUpward.uv";
connectAttr "MaterialDarkPorterUpwardFrame.ofs" "MaterialDarkPorterUpward.fs";
connectAttr "MaterialDarkPorterStrataMatrix.o" "MaterialDarkPorterStrata.uv";
connectAttr "MaterialDarkPorterStrataMatrix.ofs" "MaterialDarkPorterStrata.fs";
connectAttr "MaterialDarkPorterTurbidityMatrix.o" "MaterialDarkPorterTurbidity.uv"
		;
connectAttr "MaterialDarkPorterTurbidityMatrix.ofs" "MaterialDarkPorterTurbidity.fs"
		;
connectAttr "MaterialDarkPorterFineMatrix.o" "MaterialDarkPorterFine.uv";
connectAttr "MaterialDarkPorterFineMatrix.ofs" "MaterialDarkPorterFine.fs";
connectAttr "MaterialDarkPorterInterfacesMatrix.o" "MaterialDarkPorterInterfaces.uv"
		;
connectAttr "MaterialDarkPorterInterfacesMatrix.ofs" "MaterialDarkPorterInterfaces.fs"
		;
connectAttr "MaterialDarkPorterTransverse.ocr" "MaterialDarkPorterSection.v";
connectAttr "MaterialDarkPorterUpward.ocr" "MaterialDarkPorterUpper.v";
connectAttr "MaterialDarkPorterUpward.ocr" "MaterialDarkPorterLower.v";
connectAttr "MaterialDarkPorterInterfaces.ocr" "MaterialDarkPorterEnclosedRim.v"
		;
connectAttr "MaterialDarkPorterInterfaces.ocr" "MaterialDarkPorterInclusion.v";
connectAttr "MaterialDarkPorterSolution0.o" "MaterialDarkPorterSolution.i1[0]";
connectAttr "MaterialDarkPorterSolution1.o" "MaterialDarkPorterSolution.i1[1]";
connectAttr "MaterialDarkPorterSolution2.o" "MaterialDarkPorterSolution.i1[2]";
connectAttr "MaterialDarkPorterSolution3.o" "MaterialDarkPorterSolution.i1[3]";
connectAttr "MaterialDarkPorterStrata.ocr" "MaterialDarkPorterSolution0.i1";
connectAttr "MaterialDarkPorterTurbidity.ocr" "MaterialDarkPorterSolution1.i1";
connectAttr "MaterialDarkPorterSection.ocr" "MaterialDarkPorterSolution2.i1";
connectAttr "MaterialDarkPorterFine.ocr" "MaterialDarkPorterSolution3.i1";
connectAttr "MaterialDarkPorterDepth0.o" "MaterialDarkPorterDepth.i1[0]";
connectAttr "MaterialDarkPorterDepth1.o" "MaterialDarkPorterDepth.i1[1]";
connectAttr "MaterialDarkPorterDepth2.o" "MaterialDarkPorterDepth.i1[2]";
connectAttr "MaterialDarkPorterSection.ocr" "MaterialDarkPorterDepth0.i1";
connectAttr "MaterialDarkPorterStrata.ocr" "MaterialDarkPorterDepth1.i1";
connectAttr "MaterialDarkPorterTurbidity.ocr" "MaterialDarkPorterDepth2.i1";
connectAttr "MaterialDarkPorterBubblesMatrix.o" "MaterialDarkPorterBubbles.uv";
connectAttr "MaterialDarkPorterBubblesMatrix.ofs" "MaterialDarkPorterBubbles.fs"
		;
connectAttr "MaterialDarkPorterBubbles.ocr" "MaterialDarkPorterLamella.v";
connectAttr "MaterialDarkPorterCrown0.o" "MaterialDarkPorterCrown.i1[0]";
connectAttr "MaterialDarkPorterCrown1.o" "MaterialDarkPorterCrown.i1[1]";
connectAttr "MaterialDarkPorterCrown2.o" "MaterialDarkPorterCrown.i1[2]";
connectAttr "MaterialDarkPorterCrown3.o" "MaterialDarkPorterCrown.i1[3]";
connectAttr "MaterialDarkPorterInclusion.ocr" "MaterialDarkPorterCrown0.i1";
connectAttr "MaterialDarkPorterEnclosedRim.ocr" "MaterialDarkPorterCrown1.i1";
connectAttr "MaterialDarkPorterLamella.ocr" "MaterialDarkPorterCrown2.i1";
connectAttr "MaterialDarkPorterTurbidity.ocr" "MaterialDarkPorterCrown3.i1";
connectAttr "MaterialDarkPorterDrainageMatrix.o" "MaterialDarkPorterDrainage.uv"
		;
connectAttr "MaterialDarkPorterDrainageMatrix.ofs" "MaterialDarkPorterDrainage.fs"
		;
connectAttr "MaterialDarkPorterHeadMassMatrix.o" "MaterialDarkPorterHeadMass.uv"
		;
connectAttr "MaterialDarkPorterHeadMassMatrix.ofs" "MaterialDarkPorterHeadMass.fs"
		;
connectAttr "MaterialDarkPorterTransverse.ocr" "MaterialDarkPorterAtGlass.v";
connectAttr "MaterialDarkPorterWetLine0.o" "MaterialDarkPorterWetLine.i1[0]";
connectAttr "MaterialDarkPorterWetLine1.o" "MaterialDarkPorterWetLine.i1[1]";
connectAttr "MaterialDarkPorterWetLine2.o" "MaterialDarkPorterWetLine.i1[2]";
connectAttr "MaterialDarkPorterWetLine3.o" "MaterialDarkPorterWetLine.i1[3]";
connectAttr "MaterialDarkPorterUpward.ocr" "MaterialDarkPorterWetLine0.i1";
connectAttr "MaterialDarkPorterDrainage.ocr" "MaterialDarkPorterWetLine1.i1";
connectAttr "MaterialDarkPorterStrata.ocr" "MaterialDarkPorterWetLine2.i1";
connectAttr "MaterialDarkPorterAtGlass.ocr" "MaterialDarkPorterWetLine3.i1";
connectAttr "MaterialDarkPorterWetLine.o1" "MaterialDarkPorterCrownLine.v";
connectAttr "MaterialDarkPorterWetLine.o1" "MaterialDarkPorterDrainFront.v";
connectAttr "MaterialDarkPorterHeadMass.ocr" "MaterialDarkPorterIncompleteHead.v"
		;
connectAttr "MaterialDarkPorterCompactness0.o" "MaterialDarkPorterCompactness.i1[0]"
		;
connectAttr "MaterialDarkPorterIncompleteHead.ocr" "MaterialDarkPorterCompactness0.i1"
		;
connectAttr "MaterialDarkPorterCompactness.o1" "MaterialDarkPorterFront.i1";
connectAttr "MaterialDarkPorterCrownLine.ocr" "MaterialDarkPorterFront.i2";
connectAttr "MaterialDarkPorterNewFoamMatrix.o" "MaterialDarkPorterNewFoam.uv";
connectAttr "MaterialDarkPorterNewFoamMatrix.ofs" "MaterialDarkPorterNewFoam.fs"
		;
connectAttr "MaterialDarkPorterOpenFoamMatrix.o" "MaterialDarkPorterOpenFoam.uv"
		;
connectAttr "MaterialDarkPorterOpenFoamMatrix.ofs" "MaterialDarkPorterOpenFoam.fs"
		;
connectAttr "MaterialDarkPorterOpenFoam.ocr" "MaterialDarkPorterWalls.c1r";
connectAttr "MaterialDarkPorterNewFoam.ocr" "MaterialDarkPorterWalls.c2r";
connectAttr "MaterialDarkPorterDrainFront.ocr" "MaterialDarkPorterWalls.b";
connectAttr "MaterialDarkPorterWalls.opr" "MaterialDarkPorterValve.v";
connectAttr "MaterialDarkPorterTailsMatrix.o" "MaterialDarkPorterTails.uv";
connectAttr "MaterialDarkPorterTailsMatrix.ofs" "MaterialDarkPorterTails.fs";
connectAttr "MaterialDarkPorterTails.ocr" "MaterialDarkPorterScatteredStrings.v"
		;
connectAttr "MaterialDarkPorterCrown.o1" "MaterialDarkPorterFreeClusters.i1";
connectAttr "MaterialDarkPorterScatteredStrings.ocr" "MaterialDarkPorterFreeClusters.i2"
		;
connectAttr "MaterialDarkPorterDeepColour0.o" "MaterialDarkPorterDeepColour.i1[0]"
		;
connectAttr "MaterialDarkPorterDeepColour1.o" "MaterialDarkPorterDeepColour.i1[1]"
		;
connectAttr "MaterialDarkPorterDeepColour2.o" "MaterialDarkPorterDeepColour.i1[2]"
		;
connectAttr "MaterialDarkPorterSolution.o1" "MaterialDarkPorterDeepColour0.i1";
connectAttr "MaterialDarkPorterFreeClusters.o" "MaterialDarkPorterDeepColour1.i1"
		;
connectAttr "MaterialDarkPorterFine.ocr" "MaterialDarkPorterDeepColour2.i1";
connectAttr "MaterialDarkPorterDeepColour.o1" "MaterialDarkPorterDyeTransfer.v";
connectAttr "MaterialDarkPorterBubbleLayer0.o" "MaterialDarkPorterBubbleLayer.i1[0]"
		;
connectAttr "MaterialDarkPorterBubbleLayer1.o" "MaterialDarkPorterBubbleLayer.i1[1]"
		;
connectAttr "MaterialDarkPorterBubbleLayer2.o" "MaterialDarkPorterBubbleLayer.i1[2]"
		;
connectAttr "MaterialDarkPorterValve.ocr" "MaterialDarkPorterBubbleLayer0.i1";
connectAttr "MaterialDarkPorterHeadMass.ocr" "MaterialDarkPorterBubbleLayer1.i1"
		;
connectAttr "MaterialDarkPorterCrown.o1" "MaterialDarkPorterBubbleLayer2.i1";
connectAttr "MaterialDarkPorterBubbleLayer.o1" "MaterialDarkPorterHead.c1r";
connectAttr "MaterialDarkPorterDyeTransfer.ocr" "MaterialDarkPorterHead.c2r";
connectAttr "MaterialDarkPorterFront.o" "MaterialDarkPorterHead.b";
connectAttr "MaterialDarkPorterThinVoids0.o" "MaterialDarkPorterThinVoids.i1[0]"
		;
connectAttr "MaterialDarkPorterThinVoids1.o" "MaterialDarkPorterThinVoids.i1[1]"
		;
connectAttr "MaterialDarkPorterThinVoids2.o" "MaterialDarkPorterThinVoids.i1[2]"
		;
connectAttr "MaterialDarkPorterWalls.opr" "MaterialDarkPorterThinVoids0.i1";
connectAttr "MaterialDarkPorterCrown.o1" "MaterialDarkPorterThinVoids1.i1";
connectAttr "MaterialDarkPorterDrainage.ocr" "MaterialDarkPorterThinVoids2.i1";
connectAttr "MaterialDarkPorterDeepPath0.o" "MaterialDarkPorterDeepPath.i1[0]";
connectAttr "MaterialDarkPorterDeepPath1.o" "MaterialDarkPorterDeepPath.i1[1]";
connectAttr "MaterialDarkPorterDepth.o1" "MaterialDarkPorterDeepPath0.i1";
connectAttr "MaterialDarkPorterFreeClusters.o" "MaterialDarkPorterDeepPath1.i1";
connectAttr "MaterialDarkPorterThinVoids.o1" "MaterialDarkPorterVoids.c1r";
connectAttr "MaterialDarkPorterDeepPath.o1" "MaterialDarkPorterVoids.c2r";
connectAttr "MaterialDarkPorterFront.o" "MaterialDarkPorterVoids.b";
connectAttr "MaterialDarkPorterFluidFilm0.o" "MaterialDarkPorterFluidFilm.i1[0]"
		;
connectAttr "MaterialDarkPorterFluidFilm1.o" "MaterialDarkPorterFluidFilm.i1[1]"
		;
connectAttr "MaterialDarkPorterValve.ocr" "MaterialDarkPorterFluidFilm0.i1";
connectAttr "MaterialDarkPorterFine.ocr" "MaterialDarkPorterFluidFilm1.i1";
connectAttr "MaterialDarkPorterBelowHead0.o" "MaterialDarkPorterBelowHead.i1[0]"
		;
connectAttr "MaterialDarkPorterBelowHead1.o" "MaterialDarkPorterBelowHead.i1[1]"
		;
connectAttr "MaterialDarkPorterBelowHead2.o" "MaterialDarkPorterBelowHead.i1[2]"
		;
connectAttr "MaterialDarkPorterBelowHead3.o" "MaterialDarkPorterBelowHead.i1[3]"
		;
connectAttr "MaterialDarkPorterTurbidity.ocr" "MaterialDarkPorterBelowHead0.i1";
connectAttr "MaterialDarkPorterDepth.o1" "MaterialDarkPorterBelowHead1.i1";
connectAttr "MaterialDarkPorterScatteredStrings.ocr" "MaterialDarkPorterBelowHead2.i1"
		;
connectAttr "MaterialDarkPorterSolution.o1" "MaterialDarkPorterBelowHead3.i1";
connectAttr "MaterialDarkPorterFluidFilm.o1" "MaterialDarkPorterBetweenBubbles.c1r"
		;
connectAttr "MaterialDarkPorterBelowHead.o1" "MaterialDarkPorterBetweenBubbles.c2r"
		;
connectAttr "MaterialDarkPorterFront.o" "MaterialDarkPorterBetweenBubbles.b";
connectAttr "MaterialDarkPorterHead.opr" "MaterialDarkPorterBody.v";
connectAttr "MaterialDarkPorterBetweenBubbles.opr" "MaterialDarkPorterFinish.v";
connectAttr "MaterialDarkPorterVoids.opr" "MaterialDarkPorterFieldSection.v";
connectAttr "MaterialDarkPorterBody.oc" "MaterialDarkPorter.base_color";
connectAttr "MaterialDarkPorterFinish.ocr" "MaterialDarkPorter.specular_roughness"
		;
connectAttr "MaterialDarkPorterBody.oc" "MaterialDarkPorter.transmission_color";
connectAttr "MaterialDarkPorterCloudiness.oc" "MaterialDarkPorter.transmission_scatter"
		;
connectAttr "MaterialDarkPorterFieldSection.ocr" "MaterialDarkPorterCloudiness.v"
		;
connectAttr "MaterialDarkPorter.out" "MaterialDarkPorterCasting.ss";
connectAttr "MaterialDarkPorterCouponShape.iog" "MaterialDarkPorterCasting.dsm" 
		-na;
connectAttr "MaterialDarkPorterCasting.msg" "materialInfo9.sg";
connectAttr "polyCube9.out" "polyBevel9.ip";
connectAttr "MaterialDarkPorterCouponShape.wm" "polyBevel9.mp";
connectAttr "MaterialDarkPorterFieldSection.ocr" "MaterialDarkPorterRead.i1x";
connectAttr "MaterialDarkPorterFinish.ocr" "MaterialDarkPorterRead.i1y";
connectAttr "MaterialPaleAleBodyTransverseFrame.o" "MaterialPaleAleBodyTransverse.uv"
		;
connectAttr "MaterialPaleAleBodyTransverseFrame.ofs" "MaterialPaleAleBodyTransverse.fs"
		;
connectAttr "MaterialPaleAleBodyUpwardFrame.o" "MaterialPaleAleBodyUpward.uv";
connectAttr "MaterialPaleAleBodyUpwardFrame.ofs" "MaterialPaleAleBodyUpward.fs";
connectAttr "MaterialPaleAleBodyStrataMatrix.o" "MaterialPaleAleBodyStrata.uv";
connectAttr "MaterialPaleAleBodyStrataMatrix.ofs" "MaterialPaleAleBodyStrata.fs"
		;
connectAttr "MaterialPaleAleBodyTurbidityMatrix.o" "MaterialPaleAleBodyTurbidity.uv"
		;
connectAttr "MaterialPaleAleBodyTurbidityMatrix.ofs" "MaterialPaleAleBodyTurbidity.fs"
		;
connectAttr "MaterialPaleAleBodyFineMatrix.o" "MaterialPaleAleBodyFine.uv";
connectAttr "MaterialPaleAleBodyFineMatrix.ofs" "MaterialPaleAleBodyFine.fs";
connectAttr "MaterialPaleAleBodyInterfacesMatrix.o" "MaterialPaleAleBodyInterfaces.uv"
		;
connectAttr "MaterialPaleAleBodyInterfacesMatrix.ofs" "MaterialPaleAleBodyInterfaces.fs"
		;
connectAttr "MaterialPaleAleBodyTransverse.ocr" "MaterialPaleAleBodySection.v";
connectAttr "MaterialPaleAleBodyUpward.ocr" "MaterialPaleAleBodyUpper.v";
connectAttr "MaterialPaleAleBodyUpward.ocr" "MaterialPaleAleBodyLower.v";
connectAttr "MaterialPaleAleBodyInterfaces.ocr" "MaterialPaleAleBodyEnclosedRim.v"
		;
connectAttr "MaterialPaleAleBodyInterfaces.ocr" "MaterialPaleAleBodyInclusion.v"
		;
connectAttr "MaterialPaleAleBodySolution0.o" "MaterialPaleAleBodySolution.i1[0]"
		;
connectAttr "MaterialPaleAleBodySolution1.o" "MaterialPaleAleBodySolution.i1[1]"
		;
connectAttr "MaterialPaleAleBodySolution2.o" "MaterialPaleAleBodySolution.i1[2]"
		;
connectAttr "MaterialPaleAleBodySolution3.o" "MaterialPaleAleBodySolution.i1[3]"
		;
connectAttr "MaterialPaleAleBodyStrata.ocr" "MaterialPaleAleBodySolution0.i1";
connectAttr "MaterialPaleAleBodyTurbidity.ocr" "MaterialPaleAleBodySolution1.i1"
		;
connectAttr "MaterialPaleAleBodySection.ocr" "MaterialPaleAleBodySolution2.i1";
connectAttr "MaterialPaleAleBodyFine.ocr" "MaterialPaleAleBodySolution3.i1";
connectAttr "MaterialPaleAleBodyDepth0.o" "MaterialPaleAleBodyDepth.i1[0]";
connectAttr "MaterialPaleAleBodyDepth1.o" "MaterialPaleAleBodyDepth.i1[1]";
connectAttr "MaterialPaleAleBodyDepth2.o" "MaterialPaleAleBodyDepth.i1[2]";
connectAttr "MaterialPaleAleBodySection.ocr" "MaterialPaleAleBodyDepth0.i1";
connectAttr "MaterialPaleAleBodyStrata.ocr" "MaterialPaleAleBodyDepth1.i1";
connectAttr "MaterialPaleAleBodyTurbidity.ocr" "MaterialPaleAleBodyDepth2.i1";
connectAttr "MaterialPaleAleBodyBubblesMatrix.o" "MaterialPaleAleBodyBubbles.uv"
		;
connectAttr "MaterialPaleAleBodyBubblesMatrix.ofs" "MaterialPaleAleBodyBubbles.fs"
		;
connectAttr "MaterialPaleAleBodyBubbles.ocr" "MaterialPaleAleBodyLamella.v";
connectAttr "MaterialPaleAleBodyCrown0.o" "MaterialPaleAleBodyCrown.i1[0]";
connectAttr "MaterialPaleAleBodyCrown1.o" "MaterialPaleAleBodyCrown.i1[1]";
connectAttr "MaterialPaleAleBodyCrown2.o" "MaterialPaleAleBodyCrown.i1[2]";
connectAttr "MaterialPaleAleBodyCrown3.o" "MaterialPaleAleBodyCrown.i1[3]";
connectAttr "MaterialPaleAleBodyInclusion.ocr" "MaterialPaleAleBodyCrown0.i1";
connectAttr "MaterialPaleAleBodyEnclosedRim.ocr" "MaterialPaleAleBodyCrown1.i1";
connectAttr "MaterialPaleAleBodyLamella.ocr" "MaterialPaleAleBodyCrown2.i1";
connectAttr "MaterialPaleAleBodyTurbidity.ocr" "MaterialPaleAleBodyCrown3.i1";
connectAttr "MaterialPaleAleBodyCap0.o" "MaterialPaleAleBodyCap.i1[0]";
connectAttr "MaterialPaleAleBodyCap1.o" "MaterialPaleAleBodyCap.i1[1]";
connectAttr "MaterialPaleAleBodyCap2.o" "MaterialPaleAleBodyCap.i1[2]";
connectAttr "MaterialPaleAleBodyUpper.ocr" "MaterialPaleAleBodyCap0.i1";
connectAttr "MaterialPaleAleBodyStrata.ocr" "MaterialPaleAleBodyCap1.i1";
connectAttr "MaterialPaleAleBodyTurbidity.ocr" "MaterialPaleAleBodyCap2.i1";
connectAttr "MaterialPaleAleBodyCrown.o1" "MaterialPaleAleBodyIndividualBubbles.i1"
		;
connectAttr "MaterialPaleAleBodyStrata.ocr" "MaterialPaleAleBodyIndividualBubbles.i2"
		;
connectAttr "MaterialPaleAleBodyGas0.o" "MaterialPaleAleBodyGas.i1[0]";
connectAttr "MaterialPaleAleBodyGas1.o" "MaterialPaleAleBodyGas.i1[1]";
connectAttr "MaterialPaleAleBodyGas2.o" "MaterialPaleAleBodyGas.i1[2]";
connectAttr "MaterialPaleAleBodySolution.o1" "MaterialPaleAleBodyGas0.i1";
connectAttr "MaterialPaleAleBodyIndividualBubbles.o" "MaterialPaleAleBodyGas1.i1"
		;
connectAttr "MaterialPaleAleBodyEnclosedRim.ocr" "MaterialPaleAleBodyGas2.i1";
connectAttr "MaterialPaleAleBodyInterrupted0.o" "MaterialPaleAleBodyInterrupted.i1[0]"
		;
connectAttr "MaterialPaleAleBodyInterrupted1.o" "MaterialPaleAleBodyInterrupted.i1[1]"
		;
connectAttr "MaterialPaleAleBodyInterrupted2.o" "MaterialPaleAleBodyInterrupted.i1[2]"
		;
connectAttr "MaterialPaleAleBodyDepth.o1" "MaterialPaleAleBodyInterrupted0.i1";
connectAttr "MaterialPaleAleBodyIndividualBubbles.o" "MaterialPaleAleBodyInterrupted1.i1"
		;
connectAttr "MaterialPaleAleBodyEnclosedRim.ocr" "MaterialPaleAleBodyInterrupted2.i1"
		;
connectAttr "MaterialPaleAleBodyBurst0.o" "MaterialPaleAleBodyBurst.i1[0]";
connectAttr "MaterialPaleAleBodyBurst1.o" "MaterialPaleAleBodyBurst.i1[1]";
connectAttr "MaterialPaleAleBodyBurst2.o" "MaterialPaleAleBodyBurst.i1[2]";
connectAttr "MaterialPaleAleBodyBurst3.o" "MaterialPaleAleBodyBurst.i1[3]";
connectAttr "MaterialPaleAleBodyCap.o1" "MaterialPaleAleBodyBurst0.i1";
connectAttr "MaterialPaleAleBodyEnclosedRim.ocr" "MaterialPaleAleBodyBurst1.i1";
connectAttr "MaterialPaleAleBodyBubbles.ocr" "MaterialPaleAleBodyBurst2.i1";
connectAttr "MaterialPaleAleBodySolution.o1" "MaterialPaleAleBodyBurst3.i1";
connectAttr "MaterialPaleAleBodyGas.o1" "MaterialPaleAleBodyBody.v";
connectAttr "MaterialPaleAleBodyBurst.o1" "MaterialPaleAleBodyFinish.v";
connectAttr "MaterialPaleAleBodyInterrupted.o1" "MaterialPaleAleBodyFieldSection.v"
		;
connectAttr "MaterialPaleAleBodyBody.oc" "MaterialPaleAleBody.base_color";
connectAttr "MaterialPaleAleBodyFinish.ocr" "MaterialPaleAleBody.specular_roughness"
		;
connectAttr "MaterialPaleAleBodyBody.oc" "MaterialPaleAleBody.transmission_color"
		;
connectAttr "MaterialPaleAleBodyCloudiness.oc" "MaterialPaleAleBody.transmission_scatter"
		;
connectAttr "MaterialPaleAleBodyFieldSection.ocr" "MaterialPaleAleBodyCloudiness.v"
		;
connectAttr "MaterialPaleAleBody.out" "MaterialPaleAleBodyCasting.ss";
connectAttr "MaterialPaleAleBodyCouponShape.iog" "MaterialPaleAleBodyCasting.dsm"
		 -na;
connectAttr "MaterialPaleAleBodyCasting.msg" "materialInfo10.sg";
connectAttr "polyCube10.out" "polyBevel10.ip";
connectAttr "MaterialPaleAleBodyCouponShape.wm" "polyBevel10.mp";
connectAttr "MaterialPaleAleBodyFieldSection.ocr" "MaterialPaleAleBodyRead.i1x";
connectAttr "MaterialPaleAleBodyFinish.ocr" "MaterialPaleAleBodyRead.i1y";
connectAttr "MaterialBrownAleHeelTransverseFrame.o" "MaterialBrownAleHeelTransverse.uv"
		;
connectAttr "MaterialBrownAleHeelTransverseFrame.ofs" "MaterialBrownAleHeelTransverse.fs"
		;
connectAttr "MaterialBrownAleHeelUpwardFrame.o" "MaterialBrownAleHeelUpward.uv";
connectAttr "MaterialBrownAleHeelUpwardFrame.ofs" "MaterialBrownAleHeelUpward.fs"
		;
connectAttr "MaterialBrownAleHeelStrataMatrix.o" "MaterialBrownAleHeelStrata.uv"
		;
connectAttr "MaterialBrownAleHeelStrataMatrix.ofs" "MaterialBrownAleHeelStrata.fs"
		;
connectAttr "MaterialBrownAleHeelTurbidityMatrix.o" "MaterialBrownAleHeelTurbidity.uv"
		;
connectAttr "MaterialBrownAleHeelTurbidityMatrix.ofs" "MaterialBrownAleHeelTurbidity.fs"
		;
connectAttr "MaterialBrownAleHeelFineMatrix.o" "MaterialBrownAleHeelFine.uv";
connectAttr "MaterialBrownAleHeelFineMatrix.ofs" "MaterialBrownAleHeelFine.fs";
connectAttr "MaterialBrownAleHeelInterfacesMatrix.o" "MaterialBrownAleHeelInterfaces.uv"
		;
connectAttr "MaterialBrownAleHeelInterfacesMatrix.ofs" "MaterialBrownAleHeelInterfaces.fs"
		;
connectAttr "MaterialBrownAleHeelTransverse.ocr" "MaterialBrownAleHeelSection.v"
		;
connectAttr "MaterialBrownAleHeelUpward.ocr" "MaterialBrownAleHeelUpper.v";
connectAttr "MaterialBrownAleHeelUpward.ocr" "MaterialBrownAleHeelLower.v";
connectAttr "MaterialBrownAleHeelInterfaces.ocr" "MaterialBrownAleHeelEnclosedRim.v"
		;
connectAttr "MaterialBrownAleHeelInterfaces.ocr" "MaterialBrownAleHeelInclusion.v"
		;
connectAttr "MaterialBrownAleHeelSolution0.o" "MaterialBrownAleHeelSolution.i1[0]"
		;
connectAttr "MaterialBrownAleHeelSolution1.o" "MaterialBrownAleHeelSolution.i1[1]"
		;
connectAttr "MaterialBrownAleHeelSolution2.o" "MaterialBrownAleHeelSolution.i1[2]"
		;
connectAttr "MaterialBrownAleHeelSolution3.o" "MaterialBrownAleHeelSolution.i1[3]"
		;
connectAttr "MaterialBrownAleHeelStrata.ocr" "MaterialBrownAleHeelSolution0.i1";
connectAttr "MaterialBrownAleHeelTurbidity.ocr" "MaterialBrownAleHeelSolution1.i1"
		;
connectAttr "MaterialBrownAleHeelSection.ocr" "MaterialBrownAleHeelSolution2.i1"
		;
connectAttr "MaterialBrownAleHeelFine.ocr" "MaterialBrownAleHeelSolution3.i1";
connectAttr "MaterialBrownAleHeelDepth0.o" "MaterialBrownAleHeelDepth.i1[0]";
connectAttr "MaterialBrownAleHeelDepth1.o" "MaterialBrownAleHeelDepth.i1[1]";
connectAttr "MaterialBrownAleHeelDepth2.o" "MaterialBrownAleHeelDepth.i1[2]";
connectAttr "MaterialBrownAleHeelSection.ocr" "MaterialBrownAleHeelDepth0.i1";
connectAttr "MaterialBrownAleHeelStrata.ocr" "MaterialBrownAleHeelDepth1.i1";
connectAttr "MaterialBrownAleHeelTurbidity.ocr" "MaterialBrownAleHeelDepth2.i1";
connectAttr "MaterialBrownAleHeelCloudMatrix.o" "MaterialBrownAleHeelCloud.uv";
connectAttr "MaterialBrownAleHeelCloudMatrix.ofs" "MaterialBrownAleHeelCloud.fs"
		;
connectAttr "MaterialBrownAleHeelSuspendedMatrix.o" "MaterialBrownAleHeelSuspended.uv"
		;
connectAttr "MaterialBrownAleHeelSuspendedMatrix.ofs" "MaterialBrownAleHeelSuspended.fs"
		;
connectAttr "MaterialBrownAleHeelLowerCloud0.o" "MaterialBrownAleHeelLowerCloud.i1[0]"
		;
connectAttr "MaterialBrownAleHeelLowerCloud1.o" "MaterialBrownAleHeelLowerCloud.i1[1]"
		;
connectAttr "MaterialBrownAleHeelLowerCloud2.o" "MaterialBrownAleHeelLowerCloud.i1[2]"
		;
connectAttr "MaterialBrownAleHeelLower.ocr" "MaterialBrownAleHeelLowerCloud0.i1"
		;
connectAttr "MaterialBrownAleHeelTurbidity.ocr" "MaterialBrownAleHeelLowerCloud1.i1"
		;
connectAttr "MaterialBrownAleHeelStrata.ocr" "MaterialBrownAleHeelLowerCloud2.i1"
		;
connectAttr "MaterialBrownAleHeelSediment0.o" "MaterialBrownAleHeelSediment.i1[0]"
		;
connectAttr "MaterialBrownAleHeelSediment1.o" "MaterialBrownAleHeelSediment.i1[1]"
		;
connectAttr "MaterialBrownAleHeelSediment2.o" "MaterialBrownAleHeelSediment.i1[2]"
		;
connectAttr "MaterialBrownAleHeelSediment3.o" "MaterialBrownAleHeelSediment.i1[3]"
		;
connectAttr "MaterialBrownAleHeelInclusion.ocr" "MaterialBrownAleHeelSediment0.i1"
		;
connectAttr "MaterialBrownAleHeelCloud.ocr" "MaterialBrownAleHeelSediment1.i1";
connectAttr "MaterialBrownAleHeelLowerCloud.o1" "MaterialBrownAleHeelSediment2.i1"
		;
connectAttr "MaterialBrownAleHeelSuspended.ocr" "MaterialBrownAleHeelSediment3.i1"
		;
connectAttr "MaterialBrownAleHeelTransmitted0.o" "MaterialBrownAleHeelTransmitted.i1[0]"
		;
connectAttr "MaterialBrownAleHeelTransmitted1.o" "MaterialBrownAleHeelTransmitted.i1[1]"
		;
connectAttr "MaterialBrownAleHeelTransmitted2.o" "MaterialBrownAleHeelTransmitted.i1[2]"
		;
connectAttr "MaterialBrownAleHeelSolution.o1" "MaterialBrownAleHeelTransmitted0.i1"
		;
connectAttr "MaterialBrownAleHeelSediment.o1" "MaterialBrownAleHeelTransmitted1.i1"
		;
connectAttr "MaterialBrownAleHeelEnclosedRim.ocr" "MaterialBrownAleHeelTransmitted2.i1"
		;
connectAttr "MaterialBrownAleHeelPath0.o" "MaterialBrownAleHeelPath.i1[0]";
connectAttr "MaterialBrownAleHeelPath1.o" "MaterialBrownAleHeelPath.i1[1]";
connectAttr "MaterialBrownAleHeelDepth.o1" "MaterialBrownAleHeelPath0.i1";
connectAttr "MaterialBrownAleHeelSediment.o1" "MaterialBrownAleHeelPath1.i1";
connectAttr "MaterialBrownAleHeelSuspendedBody0.o" "MaterialBrownAleHeelSuspendedBody.i1[0]"
		;
connectAttr "MaterialBrownAleHeelSuspendedBody1.o" "MaterialBrownAleHeelSuspendedBody.i1[1]"
		;
connectAttr "MaterialBrownAleHeelSuspendedBody2.o" "MaterialBrownAleHeelSuspendedBody.i1[2]"
		;
connectAttr "MaterialBrownAleHeelSediment.o1" "MaterialBrownAleHeelSuspendedBody0.i1"
		;
connectAttr "MaterialBrownAleHeelTurbidity.ocr" "MaterialBrownAleHeelSuspendedBody1.i1"
		;
connectAttr "MaterialBrownAleHeelSuspended.ocr" "MaterialBrownAleHeelSuspendedBody2.i1"
		;
connectAttr "MaterialBrownAleHeelTransmitted.o1" "MaterialBrownAleHeelBody.v";
connectAttr "MaterialBrownAleHeelSuspendedBody.o1" "MaterialBrownAleHeelFinish.v"
		;
connectAttr "MaterialBrownAleHeelPath.o1" "MaterialBrownAleHeelFieldSection.v";
connectAttr "MaterialBrownAleHeelBody.oc" "MaterialBrownAleHeel.base_color";
connectAttr "MaterialBrownAleHeelFinish.ocr" "MaterialBrownAleHeel.specular_roughness"
		;
connectAttr "MaterialBrownAleHeelBody.oc" "MaterialBrownAleHeel.transmission_color"
		;
connectAttr "MaterialBrownAleHeelCloudiness.oc" "MaterialBrownAleHeel.transmission_scatter"
		;
connectAttr "MaterialBrownAleHeelFieldSection.ocr" "MaterialBrownAleHeelCloudiness.v"
		;
connectAttr "MaterialBrownAleHeel.out" "MaterialBrownAleHeelCasting.ss";
connectAttr "MaterialBrownAleHeelCouponShape.iog" "MaterialBrownAleHeelCasting.dsm"
		 -na;
connectAttr "MaterialBrownAleHeelCasting.msg" "materialInfo11.sg";
connectAttr "polyCube11.out" "polyBevel11.ip";
connectAttr "MaterialBrownAleHeelCouponShape.wm" "polyBevel11.mp";
connectAttr "MaterialBrownAleHeelFieldSection.ocr" "MaterialBrownAleHeelRead.i1x"
		;
connectAttr "MaterialBrownAleHeelFinish.ocr" "MaterialBrownAleHeelRead.i1y";
connectAttr "MaterialBlackStoutTopTransverseFrame.o" "MaterialBlackStoutTopTransverse.uv"
		;
connectAttr "MaterialBlackStoutTopTransverseFrame.ofs" "MaterialBlackStoutTopTransverse.fs"
		;
connectAttr "MaterialBlackStoutTopUpwardFrame.o" "MaterialBlackStoutTopUpward.uv"
		;
connectAttr "MaterialBlackStoutTopUpwardFrame.ofs" "MaterialBlackStoutTopUpward.fs"
		;
connectAttr "MaterialBlackStoutTopStrataMatrix.o" "MaterialBlackStoutTopStrata.uv"
		;
connectAttr "MaterialBlackStoutTopStrataMatrix.ofs" "MaterialBlackStoutTopStrata.fs"
		;
connectAttr "MaterialBlackStoutTopTurbidityMatrix.o" "MaterialBlackStoutTopTurbidity.uv"
		;
connectAttr "MaterialBlackStoutTopTurbidityMatrix.ofs" "MaterialBlackStoutTopTurbidity.fs"
		;
connectAttr "MaterialBlackStoutTopFineMatrix.o" "MaterialBlackStoutTopFine.uv";
connectAttr "MaterialBlackStoutTopFineMatrix.ofs" "MaterialBlackStoutTopFine.fs"
		;
connectAttr "MaterialBlackStoutTopInterfacesMatrix.o" "MaterialBlackStoutTopInterfaces.uv"
		;
connectAttr "MaterialBlackStoutTopInterfacesMatrix.ofs" "MaterialBlackStoutTopInterfaces.fs"
		;
connectAttr "MaterialBlackStoutTopTransverse.ocr" "MaterialBlackStoutTopSection.v"
		;
connectAttr "MaterialBlackStoutTopUpward.ocr" "MaterialBlackStoutTopUpper.v";
connectAttr "MaterialBlackStoutTopUpward.ocr" "MaterialBlackStoutTopLower.v";
connectAttr "MaterialBlackStoutTopInterfaces.ocr" "MaterialBlackStoutTopEnclosedRim.v"
		;
connectAttr "MaterialBlackStoutTopInterfaces.ocr" "MaterialBlackStoutTopInclusion.v"
		;
connectAttr "MaterialBlackStoutTopSolution0.o" "MaterialBlackStoutTopSolution.i1[0]"
		;
connectAttr "MaterialBlackStoutTopSolution1.o" "MaterialBlackStoutTopSolution.i1[1]"
		;
connectAttr "MaterialBlackStoutTopSolution2.o" "MaterialBlackStoutTopSolution.i1[2]"
		;
connectAttr "MaterialBlackStoutTopSolution3.o" "MaterialBlackStoutTopSolution.i1[3]"
		;
connectAttr "MaterialBlackStoutTopStrata.ocr" "MaterialBlackStoutTopSolution0.i1"
		;
connectAttr "MaterialBlackStoutTopTurbidity.ocr" "MaterialBlackStoutTopSolution1.i1"
		;
connectAttr "MaterialBlackStoutTopSection.ocr" "MaterialBlackStoutTopSolution2.i1"
		;
connectAttr "MaterialBlackStoutTopFine.ocr" "MaterialBlackStoutTopSolution3.i1";
connectAttr "MaterialBlackStoutTopDepth0.o" "MaterialBlackStoutTopDepth.i1[0]";
connectAttr "MaterialBlackStoutTopDepth1.o" "MaterialBlackStoutTopDepth.i1[1]";
connectAttr "MaterialBlackStoutTopDepth2.o" "MaterialBlackStoutTopDepth.i1[2]";
connectAttr "MaterialBlackStoutTopSection.ocr" "MaterialBlackStoutTopDepth0.i1";
connectAttr "MaterialBlackStoutTopStrata.ocr" "MaterialBlackStoutTopDepth1.i1";
connectAttr "MaterialBlackStoutTopTurbidity.ocr" "MaterialBlackStoutTopDepth2.i1"
		;
connectAttr "MaterialBlackStoutTopBubblesMatrix.o" "MaterialBlackStoutTopBubbles.uv"
		;
connectAttr "MaterialBlackStoutTopBubblesMatrix.ofs" "MaterialBlackStoutTopBubbles.fs"
		;
connectAttr "MaterialBlackStoutTopBubbles.ocr" "MaterialBlackStoutTopLamella.v";
connectAttr "MaterialBlackStoutTopCrown0.o" "MaterialBlackStoutTopCrown.i1[0]";
connectAttr "MaterialBlackStoutTopCrown1.o" "MaterialBlackStoutTopCrown.i1[1]";
connectAttr "MaterialBlackStoutTopCrown2.o" "MaterialBlackStoutTopCrown.i1[2]";
connectAttr "MaterialBlackStoutTopCrown3.o" "MaterialBlackStoutTopCrown.i1[3]";
connectAttr "MaterialBlackStoutTopInclusion.ocr" "MaterialBlackStoutTopCrown0.i1"
		;
connectAttr "MaterialBlackStoutTopEnclosedRim.ocr" "MaterialBlackStoutTopCrown1.i1"
		;
connectAttr "MaterialBlackStoutTopLamella.ocr" "MaterialBlackStoutTopCrown2.i1";
connectAttr "MaterialBlackStoutTopTurbidity.ocr" "MaterialBlackStoutTopCrown3.i1"
		;
connectAttr "MaterialBlackStoutTopDrainageMatrix.o" "MaterialBlackStoutTopDrainage.uv"
		;
connectAttr "MaterialBlackStoutTopDrainageMatrix.ofs" "MaterialBlackStoutTopDrainage.fs"
		;
connectAttr "MaterialBlackStoutTopHeadMassMatrix.o" "MaterialBlackStoutTopHeadMass.uv"
		;
connectAttr "MaterialBlackStoutTopHeadMassMatrix.ofs" "MaterialBlackStoutTopHeadMass.fs"
		;
connectAttr "MaterialBlackStoutTopTransverse.ocr" "MaterialBlackStoutTopAtGlass.v"
		;
connectAttr "MaterialBlackStoutTopWetLine0.o" "MaterialBlackStoutTopWetLine.i1[0]"
		;
connectAttr "MaterialBlackStoutTopWetLine1.o" "MaterialBlackStoutTopWetLine.i1[1]"
		;
connectAttr "MaterialBlackStoutTopWetLine2.o" "MaterialBlackStoutTopWetLine.i1[2]"
		;
connectAttr "MaterialBlackStoutTopWetLine3.o" "MaterialBlackStoutTopWetLine.i1[3]"
		;
connectAttr "MaterialBlackStoutTopUpward.ocr" "MaterialBlackStoutTopWetLine0.i1"
		;
connectAttr "MaterialBlackStoutTopDrainage.ocr" "MaterialBlackStoutTopWetLine1.i1"
		;
connectAttr "MaterialBlackStoutTopStrata.ocr" "MaterialBlackStoutTopWetLine2.i1"
		;
connectAttr "MaterialBlackStoutTopAtGlass.ocr" "MaterialBlackStoutTopWetLine3.i1"
		;
connectAttr "MaterialBlackStoutTopWetLine.o1" "MaterialBlackStoutTopCrownLine.v"
		;
connectAttr "MaterialBlackStoutTopWetLine.o1" "MaterialBlackStoutTopDrainFront.v"
		;
connectAttr "MaterialBlackStoutTopHeadMass.ocr" "MaterialBlackStoutTopIncompleteHead.v"
		;
connectAttr "MaterialBlackStoutTopCompactness0.o" "MaterialBlackStoutTopCompactness.i1[0]"
		;
connectAttr "MaterialBlackStoutTopIncompleteHead.ocr" "MaterialBlackStoutTopCompactness0.i1"
		;
connectAttr "MaterialBlackStoutTopCompactness.o1" "MaterialBlackStoutTopFront.i1"
		;
connectAttr "MaterialBlackStoutTopCrownLine.ocr" "MaterialBlackStoutTopFront.i2"
		;
connectAttr "MaterialBlackStoutTopNewFoamMatrix.o" "MaterialBlackStoutTopNewFoam.uv"
		;
connectAttr "MaterialBlackStoutTopNewFoamMatrix.ofs" "MaterialBlackStoutTopNewFoam.fs"
		;
connectAttr "MaterialBlackStoutTopOpenFoamMatrix.o" "MaterialBlackStoutTopOpenFoam.uv"
		;
connectAttr "MaterialBlackStoutTopOpenFoamMatrix.ofs" "MaterialBlackStoutTopOpenFoam.fs"
		;
connectAttr "MaterialBlackStoutTopOpenFoam.ocr" "MaterialBlackStoutTopWalls.c1r"
		;
connectAttr "MaterialBlackStoutTopNewFoam.ocr" "MaterialBlackStoutTopWalls.c2r";
connectAttr "MaterialBlackStoutTopDrainFront.ocr" "MaterialBlackStoutTopWalls.b"
		;
connectAttr "MaterialBlackStoutTopWalls.opr" "MaterialBlackStoutTopValve.v";
connectAttr "MaterialBlackStoutTopTailsMatrix.o" "MaterialBlackStoutTopTails.uv"
		;
connectAttr "MaterialBlackStoutTopTailsMatrix.ofs" "MaterialBlackStoutTopTails.fs"
		;
connectAttr "MaterialBlackStoutTopTails.ocr" "MaterialBlackStoutTopScatteredStrings.v"
		;
connectAttr "MaterialBlackStoutTopCrown.o1" "MaterialBlackStoutTopFreeClusters.i1"
		;
connectAttr "MaterialBlackStoutTopScatteredStrings.ocr" "MaterialBlackStoutTopFreeClusters.i2"
		;
connectAttr "MaterialBlackStoutTopDeepColour0.o" "MaterialBlackStoutTopDeepColour.i1[0]"
		;
connectAttr "MaterialBlackStoutTopDeepColour1.o" "MaterialBlackStoutTopDeepColour.i1[1]"
		;
connectAttr "MaterialBlackStoutTopDeepColour2.o" "MaterialBlackStoutTopDeepColour.i1[2]"
		;
connectAttr "MaterialBlackStoutTopSolution.o1" "MaterialBlackStoutTopDeepColour0.i1"
		;
connectAttr "MaterialBlackStoutTopFreeClusters.o" "MaterialBlackStoutTopDeepColour1.i1"
		;
connectAttr "MaterialBlackStoutTopFine.ocr" "MaterialBlackStoutTopDeepColour2.i1"
		;
connectAttr "MaterialBlackStoutTopDeepColour.o1" "MaterialBlackStoutTopDyeTransfer.v"
		;
connectAttr "MaterialBlackStoutTopBubbleLayer0.o" "MaterialBlackStoutTopBubbleLayer.i1[0]"
		;
connectAttr "MaterialBlackStoutTopBubbleLayer1.o" "MaterialBlackStoutTopBubbleLayer.i1[1]"
		;
connectAttr "MaterialBlackStoutTopBubbleLayer2.o" "MaterialBlackStoutTopBubbleLayer.i1[2]"
		;
connectAttr "MaterialBlackStoutTopValve.ocr" "MaterialBlackStoutTopBubbleLayer0.i1"
		;
connectAttr "MaterialBlackStoutTopHeadMass.ocr" "MaterialBlackStoutTopBubbleLayer1.i1"
		;
connectAttr "MaterialBlackStoutTopCrown.o1" "MaterialBlackStoutTopBubbleLayer2.i1"
		;
connectAttr "MaterialBlackStoutTopBubbleLayer.o1" "MaterialBlackStoutTopHead.c1r"
		;
connectAttr "MaterialBlackStoutTopDyeTransfer.ocr" "MaterialBlackStoutTopHead.c2r"
		;
connectAttr "MaterialBlackStoutTopFront.o" "MaterialBlackStoutTopHead.b";
connectAttr "MaterialBlackStoutTopThinVoids0.o" "MaterialBlackStoutTopThinVoids.i1[0]"
		;
connectAttr "MaterialBlackStoutTopThinVoids1.o" "MaterialBlackStoutTopThinVoids.i1[1]"
		;
connectAttr "MaterialBlackStoutTopThinVoids2.o" "MaterialBlackStoutTopThinVoids.i1[2]"
		;
connectAttr "MaterialBlackStoutTopWalls.opr" "MaterialBlackStoutTopThinVoids0.i1"
		;
connectAttr "MaterialBlackStoutTopCrown.o1" "MaterialBlackStoutTopThinVoids1.i1"
		;
connectAttr "MaterialBlackStoutTopDrainage.ocr" "MaterialBlackStoutTopThinVoids2.i1"
		;
connectAttr "MaterialBlackStoutTopDeepPath0.o" "MaterialBlackStoutTopDeepPath.i1[0]"
		;
connectAttr "MaterialBlackStoutTopDeepPath1.o" "MaterialBlackStoutTopDeepPath.i1[1]"
		;
connectAttr "MaterialBlackStoutTopDepth.o1" "MaterialBlackStoutTopDeepPath0.i1";
connectAttr "MaterialBlackStoutTopFreeClusters.o" "MaterialBlackStoutTopDeepPath1.i1"
		;
connectAttr "MaterialBlackStoutTopThinVoids.o1" "MaterialBlackStoutTopVoids.c1r"
		;
connectAttr "MaterialBlackStoutTopDeepPath.o1" "MaterialBlackStoutTopVoids.c2r";
connectAttr "MaterialBlackStoutTopFront.o" "MaterialBlackStoutTopVoids.b";
connectAttr "MaterialBlackStoutTopFluidFilm0.o" "MaterialBlackStoutTopFluidFilm.i1[0]"
		;
connectAttr "MaterialBlackStoutTopFluidFilm1.o" "MaterialBlackStoutTopFluidFilm.i1[1]"
		;
connectAttr "MaterialBlackStoutTopValve.ocr" "MaterialBlackStoutTopFluidFilm0.i1"
		;
connectAttr "MaterialBlackStoutTopFine.ocr" "MaterialBlackStoutTopFluidFilm1.i1"
		;
connectAttr "MaterialBlackStoutTopBelowHead0.o" "MaterialBlackStoutTopBelowHead.i1[0]"
		;
connectAttr "MaterialBlackStoutTopBelowHead1.o" "MaterialBlackStoutTopBelowHead.i1[1]"
		;
connectAttr "MaterialBlackStoutTopBelowHead2.o" "MaterialBlackStoutTopBelowHead.i1[2]"
		;
connectAttr "MaterialBlackStoutTopBelowHead3.o" "MaterialBlackStoutTopBelowHead.i1[3]"
		;
connectAttr "MaterialBlackStoutTopTurbidity.ocr" "MaterialBlackStoutTopBelowHead0.i1"
		;
connectAttr "MaterialBlackStoutTopDepth.o1" "MaterialBlackStoutTopBelowHead1.i1"
		;
connectAttr "MaterialBlackStoutTopScatteredStrings.ocr" "MaterialBlackStoutTopBelowHead2.i1"
		;
connectAttr "MaterialBlackStoutTopSolution.o1" "MaterialBlackStoutTopBelowHead3.i1"
		;
connectAttr "MaterialBlackStoutTopFluidFilm.o1" "MaterialBlackStoutTopBetweenBubbles.c1r"
		;
connectAttr "MaterialBlackStoutTopBelowHead.o1" "MaterialBlackStoutTopBetweenBubbles.c2r"
		;
connectAttr "MaterialBlackStoutTopFront.o" "MaterialBlackStoutTopBetweenBubbles.b"
		;
connectAttr "MaterialBlackStoutTopHead.opr" "MaterialBlackStoutTopBody.v";
connectAttr "MaterialBlackStoutTopBetweenBubbles.opr" "MaterialBlackStoutTopFinish.v"
		;
connectAttr "MaterialBlackStoutTopVoids.opr" "MaterialBlackStoutTopFieldSection.v"
		;
connectAttr "MaterialBlackStoutTopBody.oc" "MaterialBlackStoutTop.base_color";
connectAttr "MaterialBlackStoutTopFinish.ocr" "MaterialBlackStoutTop.specular_roughness"
		;
connectAttr "MaterialBlackStoutTopBody.oc" "MaterialBlackStoutTop.transmission_color"
		;
connectAttr "MaterialBlackStoutTopCloudiness.oc" "MaterialBlackStoutTop.transmission_scatter"
		;
connectAttr "MaterialBlackStoutTopFieldSection.ocr" "MaterialBlackStoutTopCloudiness.v"
		;
connectAttr "MaterialBlackStoutTop.out" "MaterialBlackStoutTopCasting.ss";
connectAttr "MaterialBlackStoutTopCouponShape.iog" "MaterialBlackStoutTopCasting.dsm"
		 -na;
connectAttr "MaterialBlackStoutTopCasting.msg" "materialInfo12.sg";
connectAttr "polyCube12.out" "polyBevel12.ip";
connectAttr "MaterialBlackStoutTopCouponShape.wm" "polyBevel12.mp";
connectAttr "MaterialBlackStoutTopFieldSection.ocr" "MaterialBlackStoutTopRead.i1x"
		;
connectAttr "MaterialBlackStoutTopFinish.ocr" "MaterialBlackStoutTopRead.i1y";
connectAttr "MaterialPerryTransverseFrame.o" "MaterialPerryTransverse.uv";
connectAttr "MaterialPerryTransverseFrame.ofs" "MaterialPerryTransverse.fs";
connectAttr "MaterialPerryUpwardFrame.o" "MaterialPerryUpward.uv";
connectAttr "MaterialPerryUpwardFrame.ofs" "MaterialPerryUpward.fs";
connectAttr "MaterialPerryStrataMatrix.o" "MaterialPerryStrata.uv";
connectAttr "MaterialPerryStrataMatrix.ofs" "MaterialPerryStrata.fs";
connectAttr "MaterialPerryTurbidityMatrix.o" "MaterialPerryTurbidity.uv";
connectAttr "MaterialPerryTurbidityMatrix.ofs" "MaterialPerryTurbidity.fs";
connectAttr "MaterialPerryFineMatrix.o" "MaterialPerryFine.uv";
connectAttr "MaterialPerryFineMatrix.ofs" "MaterialPerryFine.fs";
connectAttr "MaterialPerryInterfacesMatrix.o" "MaterialPerryInterfaces.uv";
connectAttr "MaterialPerryInterfacesMatrix.ofs" "MaterialPerryInterfaces.fs";
connectAttr "MaterialPerryTransverse.ocr" "MaterialPerrySection.v";
connectAttr "MaterialPerryUpward.ocr" "MaterialPerryUpper.v";
connectAttr "MaterialPerryUpward.ocr" "MaterialPerryLower.v";
connectAttr "MaterialPerryInterfaces.ocr" "MaterialPerryEnclosedRim.v";
connectAttr "MaterialPerryInterfaces.ocr" "MaterialPerryInclusion.v";
connectAttr "MaterialPerrySolution0.o" "MaterialPerrySolution.i1[0]";
connectAttr "MaterialPerrySolution1.o" "MaterialPerrySolution.i1[1]";
connectAttr "MaterialPerrySolution2.o" "MaterialPerrySolution.i1[2]";
connectAttr "MaterialPerrySolution3.o" "MaterialPerrySolution.i1[3]";
connectAttr "MaterialPerryStrata.ocr" "MaterialPerrySolution0.i1";
connectAttr "MaterialPerryTurbidity.ocr" "MaterialPerrySolution1.i1";
connectAttr "MaterialPerrySection.ocr" "MaterialPerrySolution2.i1";
connectAttr "MaterialPerryFine.ocr" "MaterialPerrySolution3.i1";
connectAttr "MaterialPerryDepth0.o" "MaterialPerryDepth.i1[0]";
connectAttr "MaterialPerryDepth1.o" "MaterialPerryDepth.i1[1]";
connectAttr "MaterialPerryDepth2.o" "MaterialPerryDepth.i1[2]";
connectAttr "MaterialPerrySection.ocr" "MaterialPerryDepth0.i1";
connectAttr "MaterialPerryStrata.ocr" "MaterialPerryDepth1.i1";
connectAttr "MaterialPerryTurbidity.ocr" "MaterialPerryDepth2.i1";
connectAttr "MaterialPerryCloudMatrix.o" "MaterialPerryCloud.uv";
connectAttr "MaterialPerryCloudMatrix.ofs" "MaterialPerryCloud.fs";
connectAttr "MaterialPerrySuspendedMatrix.o" "MaterialPerrySuspended.uv";
connectAttr "MaterialPerrySuspendedMatrix.ofs" "MaterialPerrySuspended.fs";
connectAttr "MaterialPerryLowerCloud0.o" "MaterialPerryLowerCloud.i1[0]";
connectAttr "MaterialPerryLowerCloud1.o" "MaterialPerryLowerCloud.i1[1]";
connectAttr "MaterialPerryLowerCloud2.o" "MaterialPerryLowerCloud.i1[2]";
connectAttr "MaterialPerryLower.ocr" "MaterialPerryLowerCloud0.i1";
connectAttr "MaterialPerryTurbidity.ocr" "MaterialPerryLowerCloud1.i1";
connectAttr "MaterialPerryStrata.ocr" "MaterialPerryLowerCloud2.i1";
connectAttr "MaterialPerrySediment0.o" "MaterialPerrySediment.i1[0]";
connectAttr "MaterialPerrySediment1.o" "MaterialPerrySediment.i1[1]";
connectAttr "MaterialPerrySediment2.o" "MaterialPerrySediment.i1[2]";
connectAttr "MaterialPerrySediment3.o" "MaterialPerrySediment.i1[3]";
connectAttr "MaterialPerryInclusion.ocr" "MaterialPerrySediment0.i1";
connectAttr "MaterialPerryCloud.ocr" "MaterialPerrySediment1.i1";
connectAttr "MaterialPerryLowerCloud.o1" "MaterialPerrySediment2.i1";
connectAttr "MaterialPerrySuspended.ocr" "MaterialPerrySediment3.i1";
connectAttr "MaterialPerrySettledFines0.o" "MaterialPerrySettledFines.i1[0]";
connectAttr "MaterialPerrySettledFines1.o" "MaterialPerrySettledFines.i1[1]";
connectAttr "MaterialPerrySettledFines2.o" "MaterialPerrySettledFines.i1[2]";
connectAttr "MaterialPerrySettledFines3.o" "MaterialPerrySettledFines.i1[3]";
connectAttr "MaterialPerrySuspended.ocr" "MaterialPerrySettledFines0.i1";
connectAttr "MaterialPerryLowerCloud.o1" "MaterialPerrySettledFines1.i1";
connectAttr "MaterialPerryCloud.ocr" "MaterialPerrySettledFines2.i1";
connectAttr "MaterialPerryFine.ocr" "MaterialPerrySettledFines3.i1";
connectAttr "MaterialPerryTransmitted0.o" "MaterialPerryTransmitted.i1[0]";
connectAttr "MaterialPerryTransmitted1.o" "MaterialPerryTransmitted.i1[1]";
connectAttr "MaterialPerryTransmitted2.o" "MaterialPerryTransmitted.i1[2]";
connectAttr "MaterialPerrySolution.o1" "MaterialPerryTransmitted0.i1";
connectAttr "MaterialPerrySettledFines.o1" "MaterialPerryTransmitted1.i1";
connectAttr "MaterialPerryEnclosedRim.ocr" "MaterialPerryTransmitted2.i1";
connectAttr "MaterialPerryPath0.o" "MaterialPerryPath.i1[0]";
connectAttr "MaterialPerryPath1.o" "MaterialPerryPath.i1[1]";
connectAttr "MaterialPerryDepth.o1" "MaterialPerryPath0.i1";
connectAttr "MaterialPerrySettledFines.o1" "MaterialPerryPath1.i1";
connectAttr "MaterialPerrySuspendedBody0.o" "MaterialPerrySuspendedBody.i1[0]";
connectAttr "MaterialPerrySuspendedBody1.o" "MaterialPerrySuspendedBody.i1[1]";
connectAttr "MaterialPerrySuspendedBody2.o" "MaterialPerrySuspendedBody.i1[2]";
connectAttr "MaterialPerrySettledFines.o1" "MaterialPerrySuspendedBody0.i1";
connectAttr "MaterialPerryTurbidity.ocr" "MaterialPerrySuspendedBody1.i1";
connectAttr "MaterialPerrySuspended.ocr" "MaterialPerrySuspendedBody2.i1";
connectAttr "MaterialPerryTransmitted.o1" "MaterialPerryBody.v";
connectAttr "MaterialPerrySuspendedBody.o1" "MaterialPerryFinish.v";
connectAttr "MaterialPerryPath.o1" "MaterialPerryFieldSection.v";
connectAttr "MaterialPerryBody.oc" "MaterialPerry.base_color";
connectAttr "MaterialPerryFinish.ocr" "MaterialPerry.specular_roughness";
connectAttr "MaterialPerryBody.oc" "MaterialPerry.transmission_color";
connectAttr "MaterialPerryCloudiness.oc" "MaterialPerry.transmission_scatter";
connectAttr "MaterialPerryFieldSection.ocr" "MaterialPerryCloudiness.v";
connectAttr "MaterialPerry.out" "MaterialPerryCasting.ss";
connectAttr "MaterialPerryCouponShape.iog" "MaterialPerryCasting.dsm" -na;
connectAttr "MaterialPerryCasting.msg" "materialInfo13.sg";
connectAttr "polyCube13.out" "polyBevel13.ip";
connectAttr "MaterialPerryCouponShape.wm" "polyBevel13.mp";
connectAttr "MaterialPerryFieldSection.ocr" "MaterialPerryRead.i1x";
connectAttr "MaterialPerryFinish.ocr" "MaterialPerryRead.i1y";
connectAttr "MaterialCiderTurbidTransverseFrame.o" "MaterialCiderTurbidTransverse.uv"
		;
connectAttr "MaterialCiderTurbidTransverseFrame.ofs" "MaterialCiderTurbidTransverse.fs"
		;
connectAttr "MaterialCiderTurbidUpwardFrame.o" "MaterialCiderTurbidUpward.uv";
connectAttr "MaterialCiderTurbidUpwardFrame.ofs" "MaterialCiderTurbidUpward.fs";
connectAttr "MaterialCiderTurbidStrataMatrix.o" "MaterialCiderTurbidStrata.uv";
connectAttr "MaterialCiderTurbidStrataMatrix.ofs" "MaterialCiderTurbidStrata.fs"
		;
connectAttr "MaterialCiderTurbidTurbidityMatrix.o" "MaterialCiderTurbidTurbidity.uv"
		;
connectAttr "MaterialCiderTurbidTurbidityMatrix.ofs" "MaterialCiderTurbidTurbidity.fs"
		;
connectAttr "MaterialCiderTurbidFineMatrix.o" "MaterialCiderTurbidFine.uv";
connectAttr "MaterialCiderTurbidFineMatrix.ofs" "MaterialCiderTurbidFine.fs";
connectAttr "MaterialCiderTurbidInterfacesMatrix.o" "MaterialCiderTurbidInterfaces.uv"
		;
connectAttr "MaterialCiderTurbidInterfacesMatrix.ofs" "MaterialCiderTurbidInterfaces.fs"
		;
connectAttr "MaterialCiderTurbidTransverse.ocr" "MaterialCiderTurbidSection.v";
connectAttr "MaterialCiderTurbidUpward.ocr" "MaterialCiderTurbidUpper.v";
connectAttr "MaterialCiderTurbidUpward.ocr" "MaterialCiderTurbidLower.v";
connectAttr "MaterialCiderTurbidInterfaces.ocr" "MaterialCiderTurbidEnclosedRim.v"
		;
connectAttr "MaterialCiderTurbidInterfaces.ocr" "MaterialCiderTurbidInclusion.v"
		;
connectAttr "MaterialCiderTurbidSolution0.o" "MaterialCiderTurbidSolution.i1[0]"
		;
connectAttr "MaterialCiderTurbidSolution1.o" "MaterialCiderTurbidSolution.i1[1]"
		;
connectAttr "MaterialCiderTurbidSolution2.o" "MaterialCiderTurbidSolution.i1[2]"
		;
connectAttr "MaterialCiderTurbidSolution3.o" "MaterialCiderTurbidSolution.i1[3]"
		;
connectAttr "MaterialCiderTurbidStrata.ocr" "MaterialCiderTurbidSolution0.i1";
connectAttr "MaterialCiderTurbidTurbidity.ocr" "MaterialCiderTurbidSolution1.i1"
		;
connectAttr "MaterialCiderTurbidSection.ocr" "MaterialCiderTurbidSolution2.i1";
connectAttr "MaterialCiderTurbidFine.ocr" "MaterialCiderTurbidSolution3.i1";
connectAttr "MaterialCiderTurbidDepth0.o" "MaterialCiderTurbidDepth.i1[0]";
connectAttr "MaterialCiderTurbidDepth1.o" "MaterialCiderTurbidDepth.i1[1]";
connectAttr "MaterialCiderTurbidDepth2.o" "MaterialCiderTurbidDepth.i1[2]";
connectAttr "MaterialCiderTurbidSection.ocr" "MaterialCiderTurbidDepth0.i1";
connectAttr "MaterialCiderTurbidStrata.ocr" "MaterialCiderTurbidDepth1.i1";
connectAttr "MaterialCiderTurbidTurbidity.ocr" "MaterialCiderTurbidDepth2.i1";
connectAttr "MaterialCiderTurbidCloudMatrix.o" "MaterialCiderTurbidCloud.uv";
connectAttr "MaterialCiderTurbidCloudMatrix.ofs" "MaterialCiderTurbidCloud.fs";
connectAttr "MaterialCiderTurbidSuspendedMatrix.o" "MaterialCiderTurbidSuspended.uv"
		;
connectAttr "MaterialCiderTurbidSuspendedMatrix.ofs" "MaterialCiderTurbidSuspended.fs"
		;
connectAttr "MaterialCiderTurbidLowerCloud0.o" "MaterialCiderTurbidLowerCloud.i1[0]"
		;
connectAttr "MaterialCiderTurbidLowerCloud1.o" "MaterialCiderTurbidLowerCloud.i1[1]"
		;
connectAttr "MaterialCiderTurbidLowerCloud2.o" "MaterialCiderTurbidLowerCloud.i1[2]"
		;
connectAttr "MaterialCiderTurbidLower.ocr" "MaterialCiderTurbidLowerCloud0.i1";
connectAttr "MaterialCiderTurbidTurbidity.ocr" "MaterialCiderTurbidLowerCloud1.i1"
		;
connectAttr "MaterialCiderTurbidStrata.ocr" "MaterialCiderTurbidLowerCloud2.i1";
connectAttr "MaterialCiderTurbidSediment0.o" "MaterialCiderTurbidSediment.i1[0]"
		;
connectAttr "MaterialCiderTurbidSediment1.o" "MaterialCiderTurbidSediment.i1[1]"
		;
connectAttr "MaterialCiderTurbidSediment2.o" "MaterialCiderTurbidSediment.i1[2]"
		;
connectAttr "MaterialCiderTurbidSediment3.o" "MaterialCiderTurbidSediment.i1[3]"
		;
connectAttr "MaterialCiderTurbidInclusion.ocr" "MaterialCiderTurbidSediment0.i1"
		;
connectAttr "MaterialCiderTurbidCloud.ocr" "MaterialCiderTurbidSediment1.i1";
connectAttr "MaterialCiderTurbidLowerCloud.o1" "MaterialCiderTurbidSediment2.i1"
		;
connectAttr "MaterialCiderTurbidSuspended.ocr" "MaterialCiderTurbidSediment3.i1"
		;
connectAttr "MaterialCiderTurbidFloating0.o" "MaterialCiderTurbidFloating.i1[0]"
		;
connectAttr "MaterialCiderTurbidFloating1.o" "MaterialCiderTurbidFloating.i1[1]"
		;
connectAttr "MaterialCiderTurbidFloating2.o" "MaterialCiderTurbidFloating.i1[2]"
		;
connectAttr "MaterialCiderTurbidFloating3.o" "MaterialCiderTurbidFloating.i1[3]"
		;
connectAttr "MaterialCiderTurbidSediment.o1" "MaterialCiderTurbidFloating0.i1";
connectAttr "MaterialCiderTurbidInclusion.ocr" "MaterialCiderTurbidFloating1.i1"
		;
connectAttr "MaterialCiderTurbidUpper.ocr" "MaterialCiderTurbidFloating2.i1";
connectAttr "MaterialCiderTurbidSuspended.ocr" "MaterialCiderTurbidFloating3.i1"
		;
connectAttr "MaterialCiderTurbidTransmitted0.o" "MaterialCiderTurbidTransmitted.i1[0]"
		;
connectAttr "MaterialCiderTurbidTransmitted1.o" "MaterialCiderTurbidTransmitted.i1[1]"
		;
connectAttr "MaterialCiderTurbidTransmitted2.o" "MaterialCiderTurbidTransmitted.i1[2]"
		;
connectAttr "MaterialCiderTurbidSolution.o1" "MaterialCiderTurbidTransmitted0.i1"
		;
connectAttr "MaterialCiderTurbidFloating.o1" "MaterialCiderTurbidTransmitted1.i1"
		;
connectAttr "MaterialCiderTurbidEnclosedRim.ocr" "MaterialCiderTurbidTransmitted2.i1"
		;
connectAttr "MaterialCiderTurbidPath0.o" "MaterialCiderTurbidPath.i1[0]";
connectAttr "MaterialCiderTurbidPath1.o" "MaterialCiderTurbidPath.i1[1]";
connectAttr "MaterialCiderTurbidDepth.o1" "MaterialCiderTurbidPath0.i1";
connectAttr "MaterialCiderTurbidFloating.o1" "MaterialCiderTurbidPath1.i1";
connectAttr "MaterialCiderTurbidSuspendedBody0.o" "MaterialCiderTurbidSuspendedBody.i1[0]"
		;
connectAttr "MaterialCiderTurbidSuspendedBody1.o" "MaterialCiderTurbidSuspendedBody.i1[1]"
		;
connectAttr "MaterialCiderTurbidSuspendedBody2.o" "MaterialCiderTurbidSuspendedBody.i1[2]"
		;
connectAttr "MaterialCiderTurbidFloating.o1" "MaterialCiderTurbidSuspendedBody0.i1"
		;
connectAttr "MaterialCiderTurbidTurbidity.ocr" "MaterialCiderTurbidSuspendedBody1.i1"
		;
connectAttr "MaterialCiderTurbidSuspended.ocr" "MaterialCiderTurbidSuspendedBody2.i1"
		;
connectAttr "MaterialCiderTurbidTransmitted.o1" "MaterialCiderTurbidBody.v";
connectAttr "MaterialCiderTurbidSuspendedBody.o1" "MaterialCiderTurbidFinish.v";
connectAttr "MaterialCiderTurbidPath.o1" "MaterialCiderTurbidFieldSection.v";
connectAttr "MaterialCiderTurbidBody.oc" "MaterialCiderTurbid.base_color";
connectAttr "MaterialCiderTurbidFinish.ocr" "MaterialCiderTurbid.specular_roughness"
		;
connectAttr "MaterialCiderTurbidBody.oc" "MaterialCiderTurbid.transmission_color"
		;
connectAttr "MaterialCiderTurbidCloudiness.oc" "MaterialCiderTurbid.transmission_scatter"
		;
connectAttr "MaterialCiderTurbidFieldSection.ocr" "MaterialCiderTurbidCloudiness.v"
		;
connectAttr "MaterialCiderTurbid.out" "MaterialCiderTurbidCasting.ss";
connectAttr "MaterialCiderTurbidCouponShape.iog" "MaterialCiderTurbidCasting.dsm"
		 -na;
connectAttr "MaterialCiderTurbidCasting.msg" "materialInfo14.sg";
connectAttr "polyCube14.out" "polyBevel14.ip";
connectAttr "MaterialCiderTurbidCouponShape.wm" "polyBevel14.mp";
connectAttr "MaterialCiderTurbidFieldSection.ocr" "MaterialCiderTurbidRead.i1x";
connectAttr "MaterialCiderTurbidFinish.ocr" "MaterialCiderTurbidRead.i1y";
connectAttr "MaterialTawnyPortTransverseFrame.o" "MaterialTawnyPortTransverse.uv"
		;
connectAttr "MaterialTawnyPortTransverseFrame.ofs" "MaterialTawnyPortTransverse.fs"
		;
connectAttr "MaterialTawnyPortUpwardFrame.o" "MaterialTawnyPortUpward.uv";
connectAttr "MaterialTawnyPortUpwardFrame.ofs" "MaterialTawnyPortUpward.fs";
connectAttr "MaterialTawnyPortStrataMatrix.o" "MaterialTawnyPortStrata.uv";
connectAttr "MaterialTawnyPortStrataMatrix.ofs" "MaterialTawnyPortStrata.fs";
connectAttr "MaterialTawnyPortTurbidityMatrix.o" "MaterialTawnyPortTurbidity.uv"
		;
connectAttr "MaterialTawnyPortTurbidityMatrix.ofs" "MaterialTawnyPortTurbidity.fs"
		;
connectAttr "MaterialTawnyPortFineMatrix.o" "MaterialTawnyPortFine.uv";
connectAttr "MaterialTawnyPortFineMatrix.ofs" "MaterialTawnyPortFine.fs";
connectAttr "MaterialTawnyPortInterfacesMatrix.o" "MaterialTawnyPortInterfaces.uv"
		;
connectAttr "MaterialTawnyPortInterfacesMatrix.ofs" "MaterialTawnyPortInterfaces.fs"
		;
connectAttr "MaterialTawnyPortTransverse.ocr" "MaterialTawnyPortSection.v";
connectAttr "MaterialTawnyPortUpward.ocr" "MaterialTawnyPortUpper.v";
connectAttr "MaterialTawnyPortUpward.ocr" "MaterialTawnyPortLower.v";
connectAttr "MaterialTawnyPortInterfaces.ocr" "MaterialTawnyPortEnclosedRim.v";
connectAttr "MaterialTawnyPortInterfaces.ocr" "MaterialTawnyPortInclusion.v";
connectAttr "MaterialTawnyPortSolution0.o" "MaterialTawnyPortSolution.i1[0]";
connectAttr "MaterialTawnyPortSolution1.o" "MaterialTawnyPortSolution.i1[1]";
connectAttr "MaterialTawnyPortSolution2.o" "MaterialTawnyPortSolution.i1[2]";
connectAttr "MaterialTawnyPortSolution3.o" "MaterialTawnyPortSolution.i1[3]";
connectAttr "MaterialTawnyPortStrata.ocr" "MaterialTawnyPortSolution0.i1";
connectAttr "MaterialTawnyPortTurbidity.ocr" "MaterialTawnyPortSolution1.i1";
connectAttr "MaterialTawnyPortSection.ocr" "MaterialTawnyPortSolution2.i1";
connectAttr "MaterialTawnyPortFine.ocr" "MaterialTawnyPortSolution3.i1";
connectAttr "MaterialTawnyPortDepth0.o" "MaterialTawnyPortDepth.i1[0]";
connectAttr "MaterialTawnyPortDepth1.o" "MaterialTawnyPortDepth.i1[1]";
connectAttr "MaterialTawnyPortDepth2.o" "MaterialTawnyPortDepth.i1[2]";
connectAttr "MaterialTawnyPortSection.ocr" "MaterialTawnyPortDepth0.i1";
connectAttr "MaterialTawnyPortStrata.ocr" "MaterialTawnyPortDepth1.i1";
connectAttr "MaterialTawnyPortTurbidity.ocr" "MaterialTawnyPortDepth2.i1";
connectAttr "MaterialTawnyPortWispsMatrix.o" "MaterialTawnyPortWisps.uv";
connectAttr "MaterialTawnyPortWispsMatrix.ofs" "MaterialTawnyPortWisps.fs";
connectAttr "MaterialTawnyPortInfusion0.o" "MaterialTawnyPortInfusion.i1[0]";
connectAttr "MaterialTawnyPortInfusion1.o" "MaterialTawnyPortInfusion.i1[1]";
connectAttr "MaterialTawnyPortInfusion2.o" "MaterialTawnyPortInfusion.i1[2]";
connectAttr "MaterialTawnyPortSolution.o1" "MaterialTawnyPortInfusion0.i1";
connectAttr "MaterialTawnyPortWisps.ocr" "MaterialTawnyPortInfusion1.i1";
connectAttr "MaterialTawnyPortDepth.o1" "MaterialTawnyPortInfusion2.i1";
connectAttr "MaterialTawnyPortPigment0.o" "MaterialTawnyPortPigment.i1[0]";
connectAttr "MaterialTawnyPortPigment1.o" "MaterialTawnyPortPigment.i1[1]";
connectAttr "MaterialTawnyPortPigment2.o" "MaterialTawnyPortPigment.i1[2]";
connectAttr "MaterialTawnyPortTurbidity.ocr" "MaterialTawnyPortPigment0.i1";
connectAttr "MaterialTawnyPortInfusion.o1" "MaterialTawnyPortPigment1.i1";
connectAttr "MaterialTawnyPortLower.ocr" "MaterialTawnyPortPigment2.i1";
connectAttr "MaterialTawnyPortLens0.o" "MaterialTawnyPortLens.i1[0]";
connectAttr "MaterialTawnyPortLens1.o" "MaterialTawnyPortLens.i1[1]";
connectAttr "MaterialTawnyPortDepth.o1" "MaterialTawnyPortLens0.i1";
connectAttr "MaterialTawnyPortWisps.ocr" "MaterialTawnyPortLens1.i1";
connectAttr "MaterialTawnyPortBalm0.o" "MaterialTawnyPortBalm.i1[0]";
connectAttr "MaterialTawnyPortBalm1.o" "MaterialTawnyPortBalm.i1[1]";
connectAttr "MaterialTawnyPortBalm2.o" "MaterialTawnyPortBalm.i1[2]";
connectAttr "MaterialTawnyPortBalm3.o" "MaterialTawnyPortBalm.i1[3]";
connectAttr "MaterialTawnyPortStrata.ocr" "MaterialTawnyPortBalm0.i1";
connectAttr "MaterialTawnyPortWisps.ocr" "MaterialTawnyPortBalm1.i1";
connectAttr "MaterialTawnyPortFine.ocr" "MaterialTawnyPortBalm2.i1";
connectAttr "MaterialTawnyPortSolution.o1" "MaterialTawnyPortBalm3.i1";
connectAttr "MaterialTawnyPortPigment.o1" "MaterialTawnyPortBody.v";
connectAttr "MaterialTawnyPortBalm.o1" "MaterialTawnyPortFinish.v";
connectAttr "MaterialTawnyPortLens.o1" "MaterialTawnyPortFieldSection.v";
connectAttr "MaterialTawnyPortBody.oc" "MaterialTawnyPort.base_color";
connectAttr "MaterialTawnyPortFinish.ocr" "MaterialTawnyPort.specular_roughness"
		;
connectAttr "MaterialTawnyPortBody.oc" "MaterialTawnyPort.transmission_color";
connectAttr "MaterialTawnyPortCloudiness.oc" "MaterialTawnyPort.transmission_scatter"
		;
connectAttr "MaterialTawnyPortFieldSection.ocr" "MaterialTawnyPortCloudiness.v";
connectAttr "MaterialTawnyPort.out" "MaterialTawnyPortCasting.ss";
connectAttr "MaterialTawnyPortCouponShape.iog" "MaterialTawnyPortCasting.dsm" -na
		;
connectAttr "MaterialTawnyPortCasting.msg" "materialInfo15.sg";
connectAttr "polyCube15.out" "polyBevel15.ip";
connectAttr "MaterialTawnyPortCouponShape.wm" "polyBevel15.mp";
connectAttr "MaterialTawnyPortFieldSection.ocr" "MaterialTawnyPortRead.i1x";
connectAttr "MaterialTawnyPortFinish.ocr" "MaterialTawnyPortRead.i1y";
connectAttr "MaterialSherryDryTransverseFrame.o" "MaterialSherryDryTransverse.uv"
		;
connectAttr "MaterialSherryDryTransverseFrame.ofs" "MaterialSherryDryTransverse.fs"
		;
connectAttr "MaterialSherryDryUpwardFrame.o" "MaterialSherryDryUpward.uv";
connectAttr "MaterialSherryDryUpwardFrame.ofs" "MaterialSherryDryUpward.fs";
connectAttr "MaterialSherryDryStrataMatrix.o" "MaterialSherryDryStrata.uv";
connectAttr "MaterialSherryDryStrataMatrix.ofs" "MaterialSherryDryStrata.fs";
connectAttr "MaterialSherryDryTurbidityMatrix.o" "MaterialSherryDryTurbidity.uv"
		;
connectAttr "MaterialSherryDryTurbidityMatrix.ofs" "MaterialSherryDryTurbidity.fs"
		;
connectAttr "MaterialSherryDryFineMatrix.o" "MaterialSherryDryFine.uv";
connectAttr "MaterialSherryDryFineMatrix.ofs" "MaterialSherryDryFine.fs";
connectAttr "MaterialSherryDryInterfacesMatrix.o" "MaterialSherryDryInterfaces.uv"
		;
connectAttr "MaterialSherryDryInterfacesMatrix.ofs" "MaterialSherryDryInterfaces.fs"
		;
connectAttr "MaterialSherryDryTransverse.ocr" "MaterialSherryDrySection.v";
connectAttr "MaterialSherryDryUpward.ocr" "MaterialSherryDryUpper.v";
connectAttr "MaterialSherryDryUpward.ocr" "MaterialSherryDryLower.v";
connectAttr "MaterialSherryDryInterfaces.ocr" "MaterialSherryDryEnclosedRim.v";
connectAttr "MaterialSherryDryInterfaces.ocr" "MaterialSherryDryInclusion.v";
connectAttr "MaterialSherryDrySolution0.o" "MaterialSherryDrySolution.i1[0]";
connectAttr "MaterialSherryDrySolution1.o" "MaterialSherryDrySolution.i1[1]";
connectAttr "MaterialSherryDrySolution2.o" "MaterialSherryDrySolution.i1[2]";
connectAttr "MaterialSherryDrySolution3.o" "MaterialSherryDrySolution.i1[3]";
connectAttr "MaterialSherryDryStrata.ocr" "MaterialSherryDrySolution0.i1";
connectAttr "MaterialSherryDryTurbidity.ocr" "MaterialSherryDrySolution1.i1";
connectAttr "MaterialSherryDrySection.ocr" "MaterialSherryDrySolution2.i1";
connectAttr "MaterialSherryDryFine.ocr" "MaterialSherryDrySolution3.i1";
connectAttr "MaterialSherryDryDepth0.o" "MaterialSherryDryDepth.i1[0]";
connectAttr "MaterialSherryDryDepth1.o" "MaterialSherryDryDepth.i1[1]";
connectAttr "MaterialSherryDryDepth2.o" "MaterialSherryDryDepth.i1[2]";
connectAttr "MaterialSherryDrySection.ocr" "MaterialSherryDryDepth0.i1";
connectAttr "MaterialSherryDryStrata.ocr" "MaterialSherryDryDepth1.i1";
connectAttr "MaterialSherryDryTurbidity.ocr" "MaterialSherryDryDepth2.i1";
connectAttr "MaterialSherryDryWispsMatrix.o" "MaterialSherryDryWisps.uv";
connectAttr "MaterialSherryDryWispsMatrix.ofs" "MaterialSherryDryWisps.fs";
connectAttr "MaterialSherryDryInfusion0.o" "MaterialSherryDryInfusion.i1[0]";
connectAttr "MaterialSherryDryInfusion1.o" "MaterialSherryDryInfusion.i1[1]";
connectAttr "MaterialSherryDryInfusion2.o" "MaterialSherryDryInfusion.i1[2]";
connectAttr "MaterialSherryDrySolution.o1" "MaterialSherryDryInfusion0.i1";
connectAttr "MaterialSherryDryWisps.ocr" "MaterialSherryDryInfusion1.i1";
connectAttr "MaterialSherryDryDepth.o1" "MaterialSherryDryInfusion2.i1";
connectAttr "MaterialSherryDryLens0.o" "MaterialSherryDryLens.i1[0]";
connectAttr "MaterialSherryDryLens1.o" "MaterialSherryDryLens.i1[1]";
connectAttr "MaterialSherryDryDepth.o1" "MaterialSherryDryLens0.i1";
connectAttr "MaterialSherryDryWisps.ocr" "MaterialSherryDryLens1.i1";
connectAttr "MaterialSherryDryBalm0.o" "MaterialSherryDryBalm.i1[0]";
connectAttr "MaterialSherryDryBalm1.o" "MaterialSherryDryBalm.i1[1]";
connectAttr "MaterialSherryDryBalm2.o" "MaterialSherryDryBalm.i1[2]";
connectAttr "MaterialSherryDryBalm3.o" "MaterialSherryDryBalm.i1[3]";
connectAttr "MaterialSherryDryStrata.ocr" "MaterialSherryDryBalm0.i1";
connectAttr "MaterialSherryDryWisps.ocr" "MaterialSherryDryBalm1.i1";
connectAttr "MaterialSherryDryFine.ocr" "MaterialSherryDryBalm2.i1";
connectAttr "MaterialSherryDrySolution.o1" "MaterialSherryDryBalm3.i1";
connectAttr "MaterialSherryDryInfusion.o1" "MaterialSherryDryBody.v";
connectAttr "MaterialSherryDryBalm.o1" "MaterialSherryDryFinish.v";
connectAttr "MaterialSherryDryLens.o1" "MaterialSherryDryFieldSection.v";
connectAttr "MaterialSherryDryBody.oc" "MaterialSherryDry.base_color";
connectAttr "MaterialSherryDryFinish.ocr" "MaterialSherryDry.specular_roughness"
		;
connectAttr "MaterialSherryDryBody.oc" "MaterialSherryDry.transmission_color";
connectAttr "MaterialSherryDryCloudiness.oc" "MaterialSherryDry.transmission_scatter"
		;
connectAttr "MaterialSherryDryFieldSection.ocr" "MaterialSherryDryCloudiness.v";
connectAttr "MaterialSherryDry.out" "MaterialSherryDryCasting.ss";
connectAttr "MaterialSherryDryCouponShape.iog" "MaterialSherryDryCasting.dsm" -na
		;
connectAttr "MaterialSherryDryCasting.msg" "materialInfo16.sg";
connectAttr "polyCube16.out" "polyBevel16.ip";
connectAttr "MaterialSherryDryCouponShape.wm" "polyBevel16.mp";
connectAttr "MaterialSherryDryFieldSection.ocr" "MaterialSherryDryRead.i1x";
connectAttr "MaterialSherryDryFinish.ocr" "MaterialSherryDryRead.i1y";
connectAttr "MaterialBlackberryWineTransverseFrame.o" "MaterialBlackberryWineTransverse.uv"
		;
connectAttr "MaterialBlackberryWineTransverseFrame.ofs" "MaterialBlackberryWineTransverse.fs"
		;
connectAttr "MaterialBlackberryWineUpwardFrame.o" "MaterialBlackberryWineUpward.uv"
		;
connectAttr "MaterialBlackberryWineUpwardFrame.ofs" "MaterialBlackberryWineUpward.fs"
		;
connectAttr "MaterialBlackberryWineStrataMatrix.o" "MaterialBlackberryWineStrata.uv"
		;
connectAttr "MaterialBlackberryWineStrataMatrix.ofs" "MaterialBlackberryWineStrata.fs"
		;
connectAttr "MaterialBlackberryWineTurbidityMatrix.o" "MaterialBlackberryWineTurbidity.uv"
		;
connectAttr "MaterialBlackberryWineTurbidityMatrix.ofs" "MaterialBlackberryWineTurbidity.fs"
		;
connectAttr "MaterialBlackberryWineFineMatrix.o" "MaterialBlackberryWineFine.uv"
		;
connectAttr "MaterialBlackberryWineFineMatrix.ofs" "MaterialBlackberryWineFine.fs"
		;
connectAttr "MaterialBlackberryWineInterfacesMatrix.o" "MaterialBlackberryWineInterfaces.uv"
		;
connectAttr "MaterialBlackberryWineInterfacesMatrix.ofs" "MaterialBlackberryWineInterfaces.fs"
		;
connectAttr "MaterialBlackberryWineTransverse.ocr" "MaterialBlackberryWineSection.v"
		;
connectAttr "MaterialBlackberryWineUpward.ocr" "MaterialBlackberryWineUpper.v";
connectAttr "MaterialBlackberryWineUpward.ocr" "MaterialBlackberryWineLower.v";
connectAttr "MaterialBlackberryWineInterfaces.ocr" "MaterialBlackberryWineEnclosedRim.v"
		;
connectAttr "MaterialBlackberryWineInterfaces.ocr" "MaterialBlackberryWineInclusion.v"
		;
connectAttr "MaterialBlackberryWineSolution0.o" "MaterialBlackberryWineSolution.i1[0]"
		;
connectAttr "MaterialBlackberryWineSolution1.o" "MaterialBlackberryWineSolution.i1[1]"
		;
connectAttr "MaterialBlackberryWineSolution2.o" "MaterialBlackberryWineSolution.i1[2]"
		;
connectAttr "MaterialBlackberryWineSolution3.o" "MaterialBlackberryWineSolution.i1[3]"
		;
connectAttr "MaterialBlackberryWineStrata.ocr" "MaterialBlackberryWineSolution0.i1"
		;
connectAttr "MaterialBlackberryWineTurbidity.ocr" "MaterialBlackberryWineSolution1.i1"
		;
connectAttr "MaterialBlackberryWineSection.ocr" "MaterialBlackberryWineSolution2.i1"
		;
connectAttr "MaterialBlackberryWineFine.ocr" "MaterialBlackberryWineSolution3.i1"
		;
connectAttr "MaterialBlackberryWineDepth0.o" "MaterialBlackberryWineDepth.i1[0]"
		;
connectAttr "MaterialBlackberryWineDepth1.o" "MaterialBlackberryWineDepth.i1[1]"
		;
connectAttr "MaterialBlackberryWineDepth2.o" "MaterialBlackberryWineDepth.i1[2]"
		;
connectAttr "MaterialBlackberryWineSection.ocr" "MaterialBlackberryWineDepth0.i1"
		;
connectAttr "MaterialBlackberryWineStrata.ocr" "MaterialBlackberryWineDepth1.i1"
		;
connectAttr "MaterialBlackberryWineTurbidity.ocr" "MaterialBlackberryWineDepth2.i1"
		;
connectAttr "MaterialBlackberryWineWispsMatrix.o" "MaterialBlackberryWineWisps.uv"
		;
connectAttr "MaterialBlackberryWineWispsMatrix.ofs" "MaterialBlackberryWineWisps.fs"
		;
connectAttr "MaterialBlackberryWineInfusion0.o" "MaterialBlackberryWineInfusion.i1[0]"
		;
connectAttr "MaterialBlackberryWineInfusion1.o" "MaterialBlackberryWineInfusion.i1[1]"
		;
connectAttr "MaterialBlackberryWineInfusion2.o" "MaterialBlackberryWineInfusion.i1[2]"
		;
connectAttr "MaterialBlackberryWineSolution.o1" "MaterialBlackberryWineInfusion0.i1"
		;
connectAttr "MaterialBlackberryWineWisps.ocr" "MaterialBlackberryWineInfusion1.i1"
		;
connectAttr "MaterialBlackberryWineDepth.o1" "MaterialBlackberryWineInfusion2.i1"
		;
connectAttr "MaterialBlackberryWineSpots0.o" "MaterialBlackberryWineSpots.i1[0]"
		;
connectAttr "MaterialBlackberryWineSpots1.o" "MaterialBlackberryWineSpots.i1[1]"
		;
connectAttr "MaterialBlackberryWineSpots2.o" "MaterialBlackberryWineSpots.i1[2]"
		;
connectAttr "MaterialBlackberryWineInclusion.ocr" "MaterialBlackberryWineSpots0.i1"
		;
connectAttr "MaterialBlackberryWineEnclosedRim.ocr" "MaterialBlackberryWineSpots1.i1"
		;
connectAttr "MaterialBlackberryWineInfusion.o1" "MaterialBlackberryWineSpots2.i1"
		;
connectAttr "MaterialBlackberryWineLens0.o" "MaterialBlackberryWineLens.i1[0]";
connectAttr "MaterialBlackberryWineLens1.o" "MaterialBlackberryWineLens.i1[1]";
connectAttr "MaterialBlackberryWineDepth.o1" "MaterialBlackberryWineLens0.i1";
connectAttr "MaterialBlackberryWineWisps.ocr" "MaterialBlackberryWineLens1.i1";
connectAttr "MaterialBlackberryWineBalm0.o" "MaterialBlackberryWineBalm.i1[0]";
connectAttr "MaterialBlackberryWineBalm1.o" "MaterialBlackberryWineBalm.i1[1]";
connectAttr "MaterialBlackberryWineBalm2.o" "MaterialBlackberryWineBalm.i1[2]";
connectAttr "MaterialBlackberryWineBalm3.o" "MaterialBlackberryWineBalm.i1[3]";
connectAttr "MaterialBlackberryWineStrata.ocr" "MaterialBlackberryWineBalm0.i1";
connectAttr "MaterialBlackberryWineWisps.ocr" "MaterialBlackberryWineBalm1.i1";
connectAttr "MaterialBlackberryWineFine.ocr" "MaterialBlackberryWineBalm2.i1";
connectAttr "MaterialBlackberryWineSolution.o1" "MaterialBlackberryWineBalm3.i1"
		;
connectAttr "MaterialBlackberryWineSpots.o1" "MaterialBlackberryWineBody.v";
connectAttr "MaterialBlackberryWineBalm.o1" "MaterialBlackberryWineFinish.v";
connectAttr "MaterialBlackberryWineLens.o1" "MaterialBlackberryWineFieldSection.v"
		;
connectAttr "MaterialBlackberryWineBody.oc" "MaterialBlackberryWine.base_color";
connectAttr "MaterialBlackberryWineFinish.ocr" "MaterialBlackberryWine.specular_roughness"
		;
connectAttr "MaterialBlackberryWineBody.oc" "MaterialBlackberryWine.transmission_color"
		;
connectAttr "MaterialBlackberryWineCloudiness.oc" "MaterialBlackberryWine.transmission_scatter"
		;
connectAttr "MaterialBlackberryWineFieldSection.ocr" "MaterialBlackberryWineCloudiness.v"
		;
connectAttr "MaterialBlackberryWine.out" "MaterialBlackberryWineCasting.ss";
connectAttr "MaterialBlackberryWineCouponShape.iog" "MaterialBlackberryWineCasting.dsm"
		 -na;
connectAttr "MaterialBlackberryWineCasting.msg" "materialInfo17.sg";
connectAttr "polyCube17.out" "polyBevel17.ip";
connectAttr "MaterialBlackberryWineCouponShape.wm" "polyBevel17.mp";
connectAttr "MaterialBlackberryWineFieldSection.ocr" "MaterialBlackberryWineRead.i1x"
		;
connectAttr "MaterialBlackberryWineFinish.ocr" "MaterialBlackberryWineRead.i1y";
connectAttr "MaterialCurrantCordialTransverseFrame.o" "MaterialCurrantCordialTransverse.uv"
		;
connectAttr "MaterialCurrantCordialTransverseFrame.ofs" "MaterialCurrantCordialTransverse.fs"
		;
connectAttr "MaterialCurrantCordialUpwardFrame.o" "MaterialCurrantCordialUpward.uv"
		;
connectAttr "MaterialCurrantCordialUpwardFrame.ofs" "MaterialCurrantCordialUpward.fs"
		;
connectAttr "MaterialCurrantCordialStrataMatrix.o" "MaterialCurrantCordialStrata.uv"
		;
connectAttr "MaterialCurrantCordialStrataMatrix.ofs" "MaterialCurrantCordialStrata.fs"
		;
connectAttr "MaterialCurrantCordialTurbidityMatrix.o" "MaterialCurrantCordialTurbidity.uv"
		;
connectAttr "MaterialCurrantCordialTurbidityMatrix.ofs" "MaterialCurrantCordialTurbidity.fs"
		;
connectAttr "MaterialCurrantCordialFineMatrix.o" "MaterialCurrantCordialFine.uv"
		;
connectAttr "MaterialCurrantCordialFineMatrix.ofs" "MaterialCurrantCordialFine.fs"
		;
connectAttr "MaterialCurrantCordialInterfacesMatrix.o" "MaterialCurrantCordialInterfaces.uv"
		;
connectAttr "MaterialCurrantCordialInterfacesMatrix.ofs" "MaterialCurrantCordialInterfaces.fs"
		;
connectAttr "MaterialCurrantCordialTransverse.ocr" "MaterialCurrantCordialSection.v"
		;
connectAttr "MaterialCurrantCordialUpward.ocr" "MaterialCurrantCordialUpper.v";
connectAttr "MaterialCurrantCordialUpward.ocr" "MaterialCurrantCordialLower.v";
connectAttr "MaterialCurrantCordialInterfaces.ocr" "MaterialCurrantCordialEnclosedRim.v"
		;
connectAttr "MaterialCurrantCordialInterfaces.ocr" "MaterialCurrantCordialInclusion.v"
		;
connectAttr "MaterialCurrantCordialSolution0.o" "MaterialCurrantCordialSolution.i1[0]"
		;
connectAttr "MaterialCurrantCordialSolution1.o" "MaterialCurrantCordialSolution.i1[1]"
		;
connectAttr "MaterialCurrantCordialSolution2.o" "MaterialCurrantCordialSolution.i1[2]"
		;
connectAttr "MaterialCurrantCordialSolution3.o" "MaterialCurrantCordialSolution.i1[3]"
		;
connectAttr "MaterialCurrantCordialStrata.ocr" "MaterialCurrantCordialSolution0.i1"
		;
connectAttr "MaterialCurrantCordialTurbidity.ocr" "MaterialCurrantCordialSolution1.i1"
		;
connectAttr "MaterialCurrantCordialSection.ocr" "MaterialCurrantCordialSolution2.i1"
		;
connectAttr "MaterialCurrantCordialFine.ocr" "MaterialCurrantCordialSolution3.i1"
		;
connectAttr "MaterialCurrantCordialDepth0.o" "MaterialCurrantCordialDepth.i1[0]"
		;
connectAttr "MaterialCurrantCordialDepth1.o" "MaterialCurrantCordialDepth.i1[1]"
		;
connectAttr "MaterialCurrantCordialDepth2.o" "MaterialCurrantCordialDepth.i1[2]"
		;
connectAttr "MaterialCurrantCordialSection.ocr" "MaterialCurrantCordialDepth0.i1"
		;
connectAttr "MaterialCurrantCordialStrata.ocr" "MaterialCurrantCordialDepth1.i1"
		;
connectAttr "MaterialCurrantCordialTurbidity.ocr" "MaterialCurrantCordialDepth2.i1"
		;
connectAttr "MaterialCurrantCordialStretchMatrix.o" "MaterialCurrantCordialStretch.uv"
		;
connectAttr "MaterialCurrantCordialStretchMatrix.ofs" "MaterialCurrantCordialStretch.fs"
		;
connectAttr "MaterialCurrantCordialTwist0.o" "MaterialCurrantCordialTwist.i1[0]"
		;
connectAttr "MaterialCurrantCordialTwist1.o" "MaterialCurrantCordialTwist.i1[1]"
		;
connectAttr "MaterialCurrantCordialTwist2.o" "MaterialCurrantCordialTwist.i1[2]"
		;
connectAttr "MaterialCurrantCordialTwist3.o" "MaterialCurrantCordialTwist.i1[3]"
		;
connectAttr "MaterialCurrantCordialTransverse.ocr" "MaterialCurrantCordialTwist0.i1"
		;
connectAttr "MaterialCurrantCordialTurbidity.ocr" "MaterialCurrantCordialTwist1.i1"
		;
connectAttr "MaterialCurrantCordialStrata.ocr" "MaterialCurrantCordialTwist2.i1"
		;
connectAttr "MaterialCurrantCordialUpward.ocr" "MaterialCurrantCordialTwist3.i1"
		;
connectAttr "MaterialCurrantCordialTwist.o1" "MaterialCurrantCordialStrings.v";
connectAttr "MaterialCurrantCordialRopes0.o" "MaterialCurrantCordialRopes.i1[0]"
		;
connectAttr "MaterialCurrantCordialRopes1.o" "MaterialCurrantCordialRopes.i1[1]"
		;
connectAttr "MaterialCurrantCordialRopes2.o" "MaterialCurrantCordialRopes.i1[2]"
		;
connectAttr "MaterialCurrantCordialStretch.ocr" "MaterialCurrantCordialRopes0.i1"
		;
connectAttr "MaterialCurrantCordialStrings.ocr" "MaterialCurrantCordialRopes1.i1"
		;
connectAttr "MaterialCurrantCordialStrata.ocr" "MaterialCurrantCordialRopes2.i1"
		;
connectAttr "MaterialCurrantCordialThick0.o" "MaterialCurrantCordialThick.i1[0]"
		;
connectAttr "MaterialCurrantCordialThick1.o" "MaterialCurrantCordialThick.i1[1]"
		;
connectAttr "MaterialCurrantCordialThick2.o" "MaterialCurrantCordialThick.i1[2]"
		;
connectAttr "MaterialCurrantCordialStrings.ocr" "MaterialCurrantCordialThick0.i1"
		;
connectAttr "MaterialCurrantCordialRopes.o1" "MaterialCurrantCordialThick1.i1";
connectAttr "MaterialCurrantCordialTurbidity.ocr" "MaterialCurrantCordialThick2.i1"
		;
connectAttr "MaterialCurrantCordialAbsorption0.o" "MaterialCurrantCordialAbsorption.i1[0]"
		;
connectAttr "MaterialCurrantCordialAbsorption1.o" "MaterialCurrantCordialAbsorption.i1[1]"
		;
connectAttr "MaterialCurrantCordialSolution.o1" "MaterialCurrantCordialAbsorption0.i1"
		;
connectAttr "MaterialCurrantCordialThick.o1" "MaterialCurrantCordialAbsorption1.i1"
		;
connectAttr "MaterialCurrantCordialTravel0.o" "MaterialCurrantCordialTravel.i1[0]"
		;
connectAttr "MaterialCurrantCordialTravel1.o" "MaterialCurrantCordialTravel.i1[1]"
		;
connectAttr "MaterialCurrantCordialTravel2.o" "MaterialCurrantCordialTravel.i1[2]"
		;
connectAttr "MaterialCurrantCordialDepth.o1" "MaterialCurrantCordialTravel0.i1";
connectAttr "MaterialCurrantCordialThick.o1" "MaterialCurrantCordialTravel1.i1";
connectAttr "MaterialCurrantCordialEnclosedRim.ocr" "MaterialCurrantCordialTravel2.i1"
		;
connectAttr "MaterialCurrantCordialPores0.o" "MaterialCurrantCordialPores.i1[0]"
		;
connectAttr "MaterialCurrantCordialPores1.o" "MaterialCurrantCordialPores.i1[1]"
		;
connectAttr "MaterialCurrantCordialPores2.o" "MaterialCurrantCordialPores.i1[2]"
		;
connectAttr "MaterialCurrantCordialPores3.o" "MaterialCurrantCordialPores.i1[3]"
		;
connectAttr "MaterialCurrantCordialThick.o1" "MaterialCurrantCordialPores0.i1";
connectAttr "MaterialCurrantCordialFine.ocr" "MaterialCurrantCordialPores1.i1";
connectAttr "MaterialCurrantCordialTurbidity.ocr" "MaterialCurrantCordialPores2.i1"
		;
connectAttr "MaterialCurrantCordialEnclosedRim.ocr" "MaterialCurrantCordialPores3.i1"
		;
connectAttr "MaterialCurrantCordialAbsorption.o1" "MaterialCurrantCordialBody.v"
		;
connectAttr "MaterialCurrantCordialPores.o1" "MaterialCurrantCordialFinish.v";
connectAttr "MaterialCurrantCordialTravel.o1" "MaterialCurrantCordialFieldSection.v"
		;
connectAttr "MaterialCurrantCordialBody.oc" "MaterialCurrantCordial.base_color";
connectAttr "MaterialCurrantCordialFinish.ocr" "MaterialCurrantCordial.specular_roughness"
		;
connectAttr "MaterialCurrantCordialBody.oc" "MaterialCurrantCordial.transmission_color"
		;
connectAttr "MaterialCurrantCordialCloudiness.oc" "MaterialCurrantCordial.transmission_scatter"
		;
connectAttr "MaterialCurrantCordialFieldSection.ocr" "MaterialCurrantCordialCloudiness.v"
		;
connectAttr "MaterialCurrantCordial.out" "MaterialCurrantCordialCasting.ss";
connectAttr "MaterialCurrantCordialCouponShape.iog" "MaterialCurrantCordialCasting.dsm"
		 -na;
connectAttr "MaterialCurrantCordialCasting.msg" "materialInfo18.sg";
connectAttr "polyCube18.out" "polyBevel18.ip";
connectAttr "MaterialCurrantCordialCouponShape.wm" "polyBevel18.mp";
connectAttr "MaterialCurrantCordialFieldSection.ocr" "MaterialCurrantCordialRead.i1x"
		;
connectAttr "MaterialCurrantCordialFinish.ocr" "MaterialCurrantCordialRead.i1y";
connectAttr "MaterialBrandyGoldTransverseFrame.o" "MaterialBrandyGoldTransverse.uv"
		;
connectAttr "MaterialBrandyGoldTransverseFrame.ofs" "MaterialBrandyGoldTransverse.fs"
		;
connectAttr "MaterialBrandyGoldUpwardFrame.o" "MaterialBrandyGoldUpward.uv";
connectAttr "MaterialBrandyGoldUpwardFrame.ofs" "MaterialBrandyGoldUpward.fs";
connectAttr "MaterialBrandyGoldStrataMatrix.o" "MaterialBrandyGoldStrata.uv";
connectAttr "MaterialBrandyGoldStrataMatrix.ofs" "MaterialBrandyGoldStrata.fs";
connectAttr "MaterialBrandyGoldTurbidityMatrix.o" "MaterialBrandyGoldTurbidity.uv"
		;
connectAttr "MaterialBrandyGoldTurbidityMatrix.ofs" "MaterialBrandyGoldTurbidity.fs"
		;
connectAttr "MaterialBrandyGoldFineMatrix.o" "MaterialBrandyGoldFine.uv";
connectAttr "MaterialBrandyGoldFineMatrix.ofs" "MaterialBrandyGoldFine.fs";
connectAttr "MaterialBrandyGoldInterfacesMatrix.o" "MaterialBrandyGoldInterfaces.uv"
		;
connectAttr "MaterialBrandyGoldInterfacesMatrix.ofs" "MaterialBrandyGoldInterfaces.fs"
		;
connectAttr "MaterialBrandyGoldTransverse.ocr" "MaterialBrandyGoldSection.v";
connectAttr "MaterialBrandyGoldUpward.ocr" "MaterialBrandyGoldUpper.v";
connectAttr "MaterialBrandyGoldUpward.ocr" "MaterialBrandyGoldLower.v";
connectAttr "MaterialBrandyGoldInterfaces.ocr" "MaterialBrandyGoldEnclosedRim.v"
		;
connectAttr "MaterialBrandyGoldInterfaces.ocr" "MaterialBrandyGoldInclusion.v";
connectAttr "MaterialBrandyGoldSolution0.o" "MaterialBrandyGoldSolution.i1[0]";
connectAttr "MaterialBrandyGoldSolution1.o" "MaterialBrandyGoldSolution.i1[1]";
connectAttr "MaterialBrandyGoldSolution2.o" "MaterialBrandyGoldSolution.i1[2]";
connectAttr "MaterialBrandyGoldSolution3.o" "MaterialBrandyGoldSolution.i1[3]";
connectAttr "MaterialBrandyGoldStrata.ocr" "MaterialBrandyGoldSolution0.i1";
connectAttr "MaterialBrandyGoldTurbidity.ocr" "MaterialBrandyGoldSolution1.i1";
connectAttr "MaterialBrandyGoldSection.ocr" "MaterialBrandyGoldSolution2.i1";
connectAttr "MaterialBrandyGoldFine.ocr" "MaterialBrandyGoldSolution3.i1";
connectAttr "MaterialBrandyGoldDepth0.o" "MaterialBrandyGoldDepth.i1[0]";
connectAttr "MaterialBrandyGoldDepth1.o" "MaterialBrandyGoldDepth.i1[1]";
connectAttr "MaterialBrandyGoldDepth2.o" "MaterialBrandyGoldDepth.i1[2]";
connectAttr "MaterialBrandyGoldSection.ocr" "MaterialBrandyGoldDepth0.i1";
connectAttr "MaterialBrandyGoldStrata.ocr" "MaterialBrandyGoldDepth1.i1";
connectAttr "MaterialBrandyGoldTurbidity.ocr" "MaterialBrandyGoldDepth2.i1";
connectAttr "MaterialBrandyGoldWispsMatrix.o" "MaterialBrandyGoldWisps.uv";
connectAttr "MaterialBrandyGoldWispsMatrix.ofs" "MaterialBrandyGoldWisps.fs";
connectAttr "MaterialBrandyGoldInfusion0.o" "MaterialBrandyGoldInfusion.i1[0]";
connectAttr "MaterialBrandyGoldInfusion1.o" "MaterialBrandyGoldInfusion.i1[1]";
connectAttr "MaterialBrandyGoldInfusion2.o" "MaterialBrandyGoldInfusion.i1[2]";
connectAttr "MaterialBrandyGoldSolution.o1" "MaterialBrandyGoldInfusion0.i1";
connectAttr "MaterialBrandyGoldWisps.ocr" "MaterialBrandyGoldInfusion1.i1";
connectAttr "MaterialBrandyGoldDepth.o1" "MaterialBrandyGoldInfusion2.i1";
connectAttr "MaterialBrandyGoldLens0.o" "MaterialBrandyGoldLens.i1[0]";
connectAttr "MaterialBrandyGoldLens1.o" "MaterialBrandyGoldLens.i1[1]";
connectAttr "MaterialBrandyGoldDepth.o1" "MaterialBrandyGoldLens0.i1";
connectAttr "MaterialBrandyGoldWisps.ocr" "MaterialBrandyGoldLens1.i1";
connectAttr "MaterialBrandyGoldBalm0.o" "MaterialBrandyGoldBalm.i1[0]";
connectAttr "MaterialBrandyGoldBalm1.o" "MaterialBrandyGoldBalm.i1[1]";
connectAttr "MaterialBrandyGoldBalm2.o" "MaterialBrandyGoldBalm.i1[2]";
connectAttr "MaterialBrandyGoldBalm3.o" "MaterialBrandyGoldBalm.i1[3]";
connectAttr "MaterialBrandyGoldStrata.ocr" "MaterialBrandyGoldBalm0.i1";
connectAttr "MaterialBrandyGoldWisps.ocr" "MaterialBrandyGoldBalm1.i1";
connectAttr "MaterialBrandyGoldFine.ocr" "MaterialBrandyGoldBalm2.i1";
connectAttr "MaterialBrandyGoldSolution.o1" "MaterialBrandyGoldBalm3.i1";
connectAttr "MaterialBrandyGoldInfusion.o1" "MaterialBrandyGoldBody.v";
connectAttr "MaterialBrandyGoldBalm.o1" "MaterialBrandyGoldFinish.v";
connectAttr "MaterialBrandyGoldLens.o1" "MaterialBrandyGoldFieldSection.v";
connectAttr "MaterialBrandyGoldBody.oc" "MaterialBrandyGold.base_color";
connectAttr "MaterialBrandyGoldFinish.ocr" "MaterialBrandyGold.specular_roughness"
		;
connectAttr "MaterialBrandyGoldBody.oc" "MaterialBrandyGold.transmission_color";
connectAttr "MaterialBrandyGoldCloudiness.oc" "MaterialBrandyGold.transmission_scatter"
		;
connectAttr "MaterialBrandyGoldFieldSection.ocr" "MaterialBrandyGoldCloudiness.v"
		;
connectAttr "MaterialBrandyGold.out" "MaterialBrandyGoldCasting.ss";
connectAttr "MaterialBrandyGoldCouponShape.iog" "MaterialBrandyGoldCasting.dsm" 
		-na;
connectAttr "MaterialBrandyGoldCasting.msg" "materialInfo19.sg";
connectAttr "polyCube19.out" "polyBevel19.ip";
connectAttr "MaterialBrandyGoldCouponShape.wm" "polyBevel19.mp";
connectAttr "MaterialBrandyGoldFieldSection.ocr" "MaterialBrandyGoldRead.i1x";
connectAttr "MaterialBrandyGoldFinish.ocr" "MaterialBrandyGoldRead.i1y";
connectAttr "MaterialJuniperSpiritTransverseFrame.o" "MaterialJuniperSpiritTransverse.uv"
		;
connectAttr "MaterialJuniperSpiritTransverseFrame.ofs" "MaterialJuniperSpiritTransverse.fs"
		;
connectAttr "MaterialJuniperSpiritUpwardFrame.o" "MaterialJuniperSpiritUpward.uv"
		;
connectAttr "MaterialJuniperSpiritUpwardFrame.ofs" "MaterialJuniperSpiritUpward.fs"
		;
connectAttr "MaterialJuniperSpiritStrataMatrix.o" "MaterialJuniperSpiritStrata.uv"
		;
connectAttr "MaterialJuniperSpiritStrataMatrix.ofs" "MaterialJuniperSpiritStrata.fs"
		;
connectAttr "MaterialJuniperSpiritTurbidityMatrix.o" "MaterialJuniperSpiritTurbidity.uv"
		;
connectAttr "MaterialJuniperSpiritTurbidityMatrix.ofs" "MaterialJuniperSpiritTurbidity.fs"
		;
connectAttr "MaterialJuniperSpiritFineMatrix.o" "MaterialJuniperSpiritFine.uv";
connectAttr "MaterialJuniperSpiritFineMatrix.ofs" "MaterialJuniperSpiritFine.fs"
		;
connectAttr "MaterialJuniperSpiritInterfacesMatrix.o" "MaterialJuniperSpiritInterfaces.uv"
		;
connectAttr "MaterialJuniperSpiritInterfacesMatrix.ofs" "MaterialJuniperSpiritInterfaces.fs"
		;
connectAttr "MaterialJuniperSpiritTransverse.ocr" "MaterialJuniperSpiritSection.v"
		;
connectAttr "MaterialJuniperSpiritUpward.ocr" "MaterialJuniperSpiritUpper.v";
connectAttr "MaterialJuniperSpiritUpward.ocr" "MaterialJuniperSpiritLower.v";
connectAttr "MaterialJuniperSpiritInterfaces.ocr" "MaterialJuniperSpiritEnclosedRim.v"
		;
connectAttr "MaterialJuniperSpiritInterfaces.ocr" "MaterialJuniperSpiritInclusion.v"
		;
connectAttr "MaterialJuniperSpiritSolution0.o" "MaterialJuniperSpiritSolution.i1[0]"
		;
connectAttr "MaterialJuniperSpiritSolution1.o" "MaterialJuniperSpiritSolution.i1[1]"
		;
connectAttr "MaterialJuniperSpiritSolution2.o" "MaterialJuniperSpiritSolution.i1[2]"
		;
connectAttr "MaterialJuniperSpiritSolution3.o" "MaterialJuniperSpiritSolution.i1[3]"
		;
connectAttr "MaterialJuniperSpiritStrata.ocr" "MaterialJuniperSpiritSolution0.i1"
		;
connectAttr "MaterialJuniperSpiritTurbidity.ocr" "MaterialJuniperSpiritSolution1.i1"
		;
connectAttr "MaterialJuniperSpiritSection.ocr" "MaterialJuniperSpiritSolution2.i1"
		;
connectAttr "MaterialJuniperSpiritFine.ocr" "MaterialJuniperSpiritSolution3.i1";
connectAttr "MaterialJuniperSpiritDepth0.o" "MaterialJuniperSpiritDepth.i1[0]";
connectAttr "MaterialJuniperSpiritDepth1.o" "MaterialJuniperSpiritDepth.i1[1]";
connectAttr "MaterialJuniperSpiritDepth2.o" "MaterialJuniperSpiritDepth.i1[2]";
connectAttr "MaterialJuniperSpiritSection.ocr" "MaterialJuniperSpiritDepth0.i1";
connectAttr "MaterialJuniperSpiritStrata.ocr" "MaterialJuniperSpiritDepth1.i1";
connectAttr "MaterialJuniperSpiritTurbidity.ocr" "MaterialJuniperSpiritDepth2.i1"
		;
connectAttr "MaterialJuniperSpiritWispsMatrix.o" "MaterialJuniperSpiritWisps.uv"
		;
connectAttr "MaterialJuniperSpiritWispsMatrix.ofs" "MaterialJuniperSpiritWisps.fs"
		;
connectAttr "MaterialJuniperSpiritInfusion0.o" "MaterialJuniperSpiritInfusion.i1[0]"
		;
connectAttr "MaterialJuniperSpiritInfusion1.o" "MaterialJuniperSpiritInfusion.i1[1]"
		;
connectAttr "MaterialJuniperSpiritInfusion2.o" "MaterialJuniperSpiritInfusion.i1[2]"
		;
connectAttr "MaterialJuniperSpiritSolution.o1" "MaterialJuniperSpiritInfusion0.i1"
		;
connectAttr "MaterialJuniperSpiritWisps.ocr" "MaterialJuniperSpiritInfusion1.i1"
		;
connectAttr "MaterialJuniperSpiritDepth.o1" "MaterialJuniperSpiritInfusion2.i1";
connectAttr "MaterialJuniperSpiritLens0.o" "MaterialJuniperSpiritLens.i1[0]";
connectAttr "MaterialJuniperSpiritLens1.o" "MaterialJuniperSpiritLens.i1[1]";
connectAttr "MaterialJuniperSpiritDepth.o1" "MaterialJuniperSpiritLens0.i1";
connectAttr "MaterialJuniperSpiritWisps.ocr" "MaterialJuniperSpiritLens1.i1";
connectAttr "MaterialJuniperSpiritBalm0.o" "MaterialJuniperSpiritBalm.i1[0]";
connectAttr "MaterialJuniperSpiritBalm1.o" "MaterialJuniperSpiritBalm.i1[1]";
connectAttr "MaterialJuniperSpiritBalm2.o" "MaterialJuniperSpiritBalm.i1[2]";
connectAttr "MaterialJuniperSpiritBalm3.o" "MaterialJuniperSpiritBalm.i1[3]";
connectAttr "MaterialJuniperSpiritStrata.ocr" "MaterialJuniperSpiritBalm0.i1";
connectAttr "MaterialJuniperSpiritWisps.ocr" "MaterialJuniperSpiritBalm1.i1";
connectAttr "MaterialJuniperSpiritFine.ocr" "MaterialJuniperSpiritBalm2.i1";
connectAttr "MaterialJuniperSpiritSolution.o1" "MaterialJuniperSpiritBalm3.i1";
connectAttr "MaterialJuniperSpiritInfusion.o1" "MaterialJuniperSpiritBody.v";
connectAttr "MaterialJuniperSpiritBalm.o1" "MaterialJuniperSpiritFinish.v";
connectAttr "MaterialJuniperSpiritLens.o1" "MaterialJuniperSpiritFieldSection.v"
		;
connectAttr "MaterialJuniperSpiritBody.oc" "MaterialJuniperSpirit.base_color";
connectAttr "MaterialJuniperSpiritFinish.ocr" "MaterialJuniperSpirit.specular_roughness"
		;
connectAttr "MaterialJuniperSpiritBody.oc" "MaterialJuniperSpirit.transmission_color"
		;
connectAttr "MaterialJuniperSpiritCloudiness.oc" "MaterialJuniperSpirit.transmission_scatter"
		;
connectAttr "MaterialJuniperSpiritFieldSection.ocr" "MaterialJuniperSpiritCloudiness.v"
		;
connectAttr "MaterialJuniperSpirit.out" "MaterialJuniperSpiritCasting.ss";
connectAttr "MaterialJuniperSpiritCouponShape.iog" "MaterialJuniperSpiritCasting.dsm"
		 -na;
connectAttr "MaterialJuniperSpiritCasting.msg" "materialInfo20.sg";
connectAttr "polyCube20.out" "polyBevel20.ip";
connectAttr "MaterialJuniperSpiritCouponShape.wm" "polyBevel20.mp";
connectAttr "MaterialJuniperSpiritFieldSection.ocr" "MaterialJuniperSpiritRead.i1x"
		;
connectAttr "MaterialJuniperSpiritFinish.ocr" "MaterialJuniperSpiritRead.i1y";
connectAttr "MaterialSloeSpiritTransverseFrame.o" "MaterialSloeSpiritTransverse.uv"
		;
connectAttr "MaterialSloeSpiritTransverseFrame.ofs" "MaterialSloeSpiritTransverse.fs"
		;
connectAttr "MaterialSloeSpiritUpwardFrame.o" "MaterialSloeSpiritUpward.uv";
connectAttr "MaterialSloeSpiritUpwardFrame.ofs" "MaterialSloeSpiritUpward.fs";
connectAttr "MaterialSloeSpiritStrataMatrix.o" "MaterialSloeSpiritStrata.uv";
connectAttr "MaterialSloeSpiritStrataMatrix.ofs" "MaterialSloeSpiritStrata.fs";
connectAttr "MaterialSloeSpiritTurbidityMatrix.o" "MaterialSloeSpiritTurbidity.uv"
		;
connectAttr "MaterialSloeSpiritTurbidityMatrix.ofs" "MaterialSloeSpiritTurbidity.fs"
		;
connectAttr "MaterialSloeSpiritFineMatrix.o" "MaterialSloeSpiritFine.uv";
connectAttr "MaterialSloeSpiritFineMatrix.ofs" "MaterialSloeSpiritFine.fs";
connectAttr "MaterialSloeSpiritInterfacesMatrix.o" "MaterialSloeSpiritInterfaces.uv"
		;
connectAttr "MaterialSloeSpiritInterfacesMatrix.ofs" "MaterialSloeSpiritInterfaces.fs"
		;
connectAttr "MaterialSloeSpiritTransverse.ocr" "MaterialSloeSpiritSection.v";
connectAttr "MaterialSloeSpiritUpward.ocr" "MaterialSloeSpiritUpper.v";
connectAttr "MaterialSloeSpiritUpward.ocr" "MaterialSloeSpiritLower.v";
connectAttr "MaterialSloeSpiritInterfaces.ocr" "MaterialSloeSpiritEnclosedRim.v"
		;
connectAttr "MaterialSloeSpiritInterfaces.ocr" "MaterialSloeSpiritInclusion.v";
connectAttr "MaterialSloeSpiritSolution0.o" "MaterialSloeSpiritSolution.i1[0]";
connectAttr "MaterialSloeSpiritSolution1.o" "MaterialSloeSpiritSolution.i1[1]";
connectAttr "MaterialSloeSpiritSolution2.o" "MaterialSloeSpiritSolution.i1[2]";
connectAttr "MaterialSloeSpiritSolution3.o" "MaterialSloeSpiritSolution.i1[3]";
connectAttr "MaterialSloeSpiritStrata.ocr" "MaterialSloeSpiritSolution0.i1";
connectAttr "MaterialSloeSpiritTurbidity.ocr" "MaterialSloeSpiritSolution1.i1";
connectAttr "MaterialSloeSpiritSection.ocr" "MaterialSloeSpiritSolution2.i1";
connectAttr "MaterialSloeSpiritFine.ocr" "MaterialSloeSpiritSolution3.i1";
connectAttr "MaterialSloeSpiritDepth0.o" "MaterialSloeSpiritDepth.i1[0]";
connectAttr "MaterialSloeSpiritDepth1.o" "MaterialSloeSpiritDepth.i1[1]";
connectAttr "MaterialSloeSpiritDepth2.o" "MaterialSloeSpiritDepth.i1[2]";
connectAttr "MaterialSloeSpiritSection.ocr" "MaterialSloeSpiritDepth0.i1";
connectAttr "MaterialSloeSpiritStrata.ocr" "MaterialSloeSpiritDepth1.i1";
connectAttr "MaterialSloeSpiritTurbidity.ocr" "MaterialSloeSpiritDepth2.i1";
connectAttr "MaterialSloeSpiritCloudMatrix.o" "MaterialSloeSpiritCloud.uv";
connectAttr "MaterialSloeSpiritCloudMatrix.ofs" "MaterialSloeSpiritCloud.fs";
connectAttr "MaterialSloeSpiritSuspendedMatrix.o" "MaterialSloeSpiritSuspended.uv"
		;
connectAttr "MaterialSloeSpiritSuspendedMatrix.ofs" "MaterialSloeSpiritSuspended.fs"
		;
connectAttr "MaterialSloeSpiritLowerCloud0.o" "MaterialSloeSpiritLowerCloud.i1[0]"
		;
connectAttr "MaterialSloeSpiritLowerCloud1.o" "MaterialSloeSpiritLowerCloud.i1[1]"
		;
connectAttr "MaterialSloeSpiritLowerCloud2.o" "MaterialSloeSpiritLowerCloud.i1[2]"
		;
connectAttr "MaterialSloeSpiritLower.ocr" "MaterialSloeSpiritLowerCloud0.i1";
connectAttr "MaterialSloeSpiritTurbidity.ocr" "MaterialSloeSpiritLowerCloud1.i1"
		;
connectAttr "MaterialSloeSpiritStrata.ocr" "MaterialSloeSpiritLowerCloud2.i1";
connectAttr "MaterialSloeSpiritSediment0.o" "MaterialSloeSpiritSediment.i1[0]";
connectAttr "MaterialSloeSpiritSediment1.o" "MaterialSloeSpiritSediment.i1[1]";
connectAttr "MaterialSloeSpiritSediment2.o" "MaterialSloeSpiritSediment.i1[2]";
connectAttr "MaterialSloeSpiritSediment3.o" "MaterialSloeSpiritSediment.i1[3]";
connectAttr "MaterialSloeSpiritInclusion.ocr" "MaterialSloeSpiritSediment0.i1";
connectAttr "MaterialSloeSpiritCloud.ocr" "MaterialSloeSpiritSediment1.i1";
connectAttr "MaterialSloeSpiritLowerCloud.o1" "MaterialSloeSpiritSediment2.i1";
connectAttr "MaterialSloeSpiritSuspended.ocr" "MaterialSloeSpiritSediment3.i1";
connectAttr "MaterialSloeSpiritLowerCloud.o1" "MaterialSloeSpiritDregs.i1";
connectAttr "MaterialSloeSpiritSediment.o1" "MaterialSloeSpiritDregs.i2";
connectAttr "MaterialSloeSpiritTransmitted0.o" "MaterialSloeSpiritTransmitted.i1[0]"
		;
connectAttr "MaterialSloeSpiritTransmitted1.o" "MaterialSloeSpiritTransmitted.i1[1]"
		;
connectAttr "MaterialSloeSpiritTransmitted2.o" "MaterialSloeSpiritTransmitted.i1[2]"
		;
connectAttr "MaterialSloeSpiritSolution.o1" "MaterialSloeSpiritTransmitted0.i1";
connectAttr "MaterialSloeSpiritDregs.o" "MaterialSloeSpiritTransmitted1.i1";
connectAttr "MaterialSloeSpiritEnclosedRim.ocr" "MaterialSloeSpiritTransmitted2.i1"
		;
connectAttr "MaterialSloeSpiritPath0.o" "MaterialSloeSpiritPath.i1[0]";
connectAttr "MaterialSloeSpiritPath1.o" "MaterialSloeSpiritPath.i1[1]";
connectAttr "MaterialSloeSpiritDepth.o1" "MaterialSloeSpiritPath0.i1";
connectAttr "MaterialSloeSpiritDregs.o" "MaterialSloeSpiritPath1.i1";
connectAttr "MaterialSloeSpiritSuspendedBody0.o" "MaterialSloeSpiritSuspendedBody.i1[0]"
		;
connectAttr "MaterialSloeSpiritSuspendedBody1.o" "MaterialSloeSpiritSuspendedBody.i1[1]"
		;
connectAttr "MaterialSloeSpiritSuspendedBody2.o" "MaterialSloeSpiritSuspendedBody.i1[2]"
		;
connectAttr "MaterialSloeSpiritDregs.o" "MaterialSloeSpiritSuspendedBody0.i1";
connectAttr "MaterialSloeSpiritTurbidity.ocr" "MaterialSloeSpiritSuspendedBody1.i1"
		;
connectAttr "MaterialSloeSpiritSuspended.ocr" "MaterialSloeSpiritSuspendedBody2.i1"
		;
connectAttr "MaterialSloeSpiritTransmitted.o1" "MaterialSloeSpiritBody.v";
connectAttr "MaterialSloeSpiritSuspendedBody.o1" "MaterialSloeSpiritFinish.v";
connectAttr "MaterialSloeSpiritPath.o1" "MaterialSloeSpiritFieldSection.v";
connectAttr "MaterialSloeSpiritBody.oc" "MaterialSloeSpirit.base_color";
connectAttr "MaterialSloeSpiritFinish.ocr" "MaterialSloeSpirit.specular_roughness"
		;
connectAttr "MaterialSloeSpiritBody.oc" "MaterialSloeSpirit.transmission_color";
connectAttr "MaterialSloeSpiritCloudiness.oc" "MaterialSloeSpirit.transmission_scatter"
		;
connectAttr "MaterialSloeSpiritFieldSection.ocr" "MaterialSloeSpiritCloudiness.v"
		;
connectAttr "MaterialSloeSpirit.out" "MaterialSloeSpiritCasting.ss";
connectAttr "MaterialSloeSpiritCouponShape.iog" "MaterialSloeSpiritCasting.dsm" 
		-na;
connectAttr "MaterialSloeSpiritCasting.msg" "materialInfo21.sg";
connectAttr "polyCube21.out" "polyBevel21.ip";
connectAttr "MaterialSloeSpiritCouponShape.wm" "polyBevel21.mp";
connectAttr "MaterialSloeSpiritFieldSection.ocr" "MaterialSloeSpiritRead.i1x";
connectAttr "MaterialSloeSpiritFinish.ocr" "MaterialSloeSpiritRead.i1y";
connectAttr "MaterialCloudedWhiskyTransverseFrame.o" "MaterialCloudedWhiskyTransverse.uv"
		;
connectAttr "MaterialCloudedWhiskyTransverseFrame.ofs" "MaterialCloudedWhiskyTransverse.fs"
		;
connectAttr "MaterialCloudedWhiskyUpwardFrame.o" "MaterialCloudedWhiskyUpward.uv"
		;
connectAttr "MaterialCloudedWhiskyUpwardFrame.ofs" "MaterialCloudedWhiskyUpward.fs"
		;
connectAttr "MaterialCloudedWhiskyStrataMatrix.o" "MaterialCloudedWhiskyStrata.uv"
		;
connectAttr "MaterialCloudedWhiskyStrataMatrix.ofs" "MaterialCloudedWhiskyStrata.fs"
		;
connectAttr "MaterialCloudedWhiskyTurbidityMatrix.o" "MaterialCloudedWhiskyTurbidity.uv"
		;
connectAttr "MaterialCloudedWhiskyTurbidityMatrix.ofs" "MaterialCloudedWhiskyTurbidity.fs"
		;
connectAttr "MaterialCloudedWhiskyFineMatrix.o" "MaterialCloudedWhiskyFine.uv";
connectAttr "MaterialCloudedWhiskyFineMatrix.ofs" "MaterialCloudedWhiskyFine.fs"
		;
connectAttr "MaterialCloudedWhiskyInterfacesMatrix.o" "MaterialCloudedWhiskyInterfaces.uv"
		;
connectAttr "MaterialCloudedWhiskyInterfacesMatrix.ofs" "MaterialCloudedWhiskyInterfaces.fs"
		;
connectAttr "MaterialCloudedWhiskyTransverse.ocr" "MaterialCloudedWhiskySection.v"
		;
connectAttr "MaterialCloudedWhiskyUpward.ocr" "MaterialCloudedWhiskyUpper.v";
connectAttr "MaterialCloudedWhiskyUpward.ocr" "MaterialCloudedWhiskyLower.v";
connectAttr "MaterialCloudedWhiskyInterfaces.ocr" "MaterialCloudedWhiskyEnclosedRim.v"
		;
connectAttr "MaterialCloudedWhiskyInterfaces.ocr" "MaterialCloudedWhiskyInclusion.v"
		;
connectAttr "MaterialCloudedWhiskySolution0.o" "MaterialCloudedWhiskySolution.i1[0]"
		;
connectAttr "MaterialCloudedWhiskySolution1.o" "MaterialCloudedWhiskySolution.i1[1]"
		;
connectAttr "MaterialCloudedWhiskySolution2.o" "MaterialCloudedWhiskySolution.i1[2]"
		;
connectAttr "MaterialCloudedWhiskySolution3.o" "MaterialCloudedWhiskySolution.i1[3]"
		;
connectAttr "MaterialCloudedWhiskyStrata.ocr" "MaterialCloudedWhiskySolution0.i1"
		;
connectAttr "MaterialCloudedWhiskyTurbidity.ocr" "MaterialCloudedWhiskySolution1.i1"
		;
connectAttr "MaterialCloudedWhiskySection.ocr" "MaterialCloudedWhiskySolution2.i1"
		;
connectAttr "MaterialCloudedWhiskyFine.ocr" "MaterialCloudedWhiskySolution3.i1";
connectAttr "MaterialCloudedWhiskyDepth0.o" "MaterialCloudedWhiskyDepth.i1[0]";
connectAttr "MaterialCloudedWhiskyDepth1.o" "MaterialCloudedWhiskyDepth.i1[1]";
connectAttr "MaterialCloudedWhiskyDepth2.o" "MaterialCloudedWhiskyDepth.i1[2]";
connectAttr "MaterialCloudedWhiskySection.ocr" "MaterialCloudedWhiskyDepth0.i1";
connectAttr "MaterialCloudedWhiskyStrata.ocr" "MaterialCloudedWhiskyDepth1.i1";
connectAttr "MaterialCloudedWhiskyTurbidity.ocr" "MaterialCloudedWhiskyDepth2.i1"
		;
connectAttr "MaterialCloudedWhiskyGlobulesMatrix.o" "MaterialCloudedWhiskyGlobules.uv"
		;
connectAttr "MaterialCloudedWhiskyGlobulesMatrix.ofs" "MaterialCloudedWhiskyGlobules.fs"
		;
connectAttr "MaterialCloudedWhiskyDispersedMatrix.o" "MaterialCloudedWhiskyDispersed.uv"
		;
connectAttr "MaterialCloudedWhiskyDispersedMatrix.ofs" "MaterialCloudedWhiskyDispersed.fs"
		;
connectAttr "MaterialCloudedWhiskyUnmixed0.o" "MaterialCloudedWhiskyUnmixed.i1[0]"
		;
connectAttr "MaterialCloudedWhiskyUnmixed1.o" "MaterialCloudedWhiskyUnmixed.i1[1]"
		;
connectAttr "MaterialCloudedWhiskyUnmixed2.o" "MaterialCloudedWhiskyUnmixed.i1[2]"
		;
connectAttr "MaterialCloudedWhiskyUnmixed3.o" "MaterialCloudedWhiskyUnmixed.i1[3]"
		;
connectAttr "MaterialCloudedWhiskyDispersed.ocr" "MaterialCloudedWhiskyUnmixed0.i1"
		;
connectAttr "MaterialCloudedWhiskyStrata.ocr" "MaterialCloudedWhiskyUnmixed1.i1"
		;
connectAttr "MaterialCloudedWhiskyUpper.ocr" "MaterialCloudedWhiskyUnmixed2.i1";
connectAttr "MaterialCloudedWhiskyEnclosedRim.ocr" "MaterialCloudedWhiskyUnmixed3.i1"
		;
connectAttr "MaterialCloudedWhiskyContinuous0.o" "MaterialCloudedWhiskyContinuous.i1[0]"
		;
connectAttr "MaterialCloudedWhiskyContinuous1.o" "MaterialCloudedWhiskyContinuous.i1[1]"
		;
connectAttr "MaterialCloudedWhiskyContinuous2.o" "MaterialCloudedWhiskyContinuous.i1[2]"
		;
connectAttr "MaterialCloudedWhiskyContinuous3.o" "MaterialCloudedWhiskyContinuous.i1[3]"
		;
connectAttr "MaterialCloudedWhiskyGlobules.ocr" "MaterialCloudedWhiskyContinuous0.i1"
		;
connectAttr "MaterialCloudedWhiskyFine.ocr" "MaterialCloudedWhiskyContinuous1.i1"
		;
connectAttr "MaterialCloudedWhiskyUnmixed.o1" "MaterialCloudedWhiskyContinuous2.i1"
		;
connectAttr "MaterialCloudedWhiskyTurbidity.ocr" "MaterialCloudedWhiskyContinuous3.i1"
		;
connectAttr "MaterialCloudedWhiskyUnmixed.o1" "MaterialCloudedWhiskyCoils.v";
connectAttr "MaterialCloudedWhiskyCoils.ocr" "MaterialCloudedWhiskyMarbling.c1r"
		;
connectAttr "MaterialCloudedWhiskyContinuous.o1" "MaterialCloudedWhiskyMarbling.c2r"
		;
connectAttr "MaterialCloudedWhiskyTurbidity.ocr" "MaterialCloudedWhiskyMarbling.b"
		;
connectAttr "MaterialCloudedWhiskyOilAndWater0.o" "MaterialCloudedWhiskyOilAndWater.i1[0]"
		;
connectAttr "MaterialCloudedWhiskyOilAndWater1.o" "MaterialCloudedWhiskyOilAndWater.i1[1]"
		;
connectAttr "MaterialCloudedWhiskySolution.o1" "MaterialCloudedWhiskyOilAndWater0.i1"
		;
connectAttr "MaterialCloudedWhiskyMarbling.opr" "MaterialCloudedWhiskyOilAndWater1.i1"
		;
connectAttr "MaterialCloudedWhiskyTurbid0.o" "MaterialCloudedWhiskyTurbid.i1[0]"
		;
connectAttr "MaterialCloudedWhiskyTurbid1.o" "MaterialCloudedWhiskyTurbid.i1[1]"
		;
connectAttr "MaterialCloudedWhiskyTurbid2.o" "MaterialCloudedWhiskyTurbid.i1[2]"
		;
connectAttr "MaterialCloudedWhiskyDepth.o1" "MaterialCloudedWhiskyTurbid0.i1";
connectAttr "MaterialCloudedWhiskyMarbling.opr" "MaterialCloudedWhiskyTurbid1.i1"
		;
connectAttr "MaterialCloudedWhiskyUnmixed.o1" "MaterialCloudedWhiskyTurbid2.i1";
connectAttr "MaterialCloudedWhiskyClarity0.o" "MaterialCloudedWhiskyClarity.i1[0]"
		;
connectAttr "MaterialCloudedWhiskyClarity1.o" "MaterialCloudedWhiskyClarity.i1[1]"
		;
connectAttr "MaterialCloudedWhiskyClarity2.o" "MaterialCloudedWhiskyClarity.i1[2]"
		;
connectAttr "MaterialCloudedWhiskyClarity3.o" "MaterialCloudedWhiskyClarity.i1[3]"
		;
connectAttr "MaterialCloudedWhiskyGlobules.ocr" "MaterialCloudedWhiskyClarity0.i1"
		;
connectAttr "MaterialCloudedWhiskyUnmixed.o1" "MaterialCloudedWhiskyClarity1.i1"
		;
connectAttr "MaterialCloudedWhiskyMarbling.opr" "MaterialCloudedWhiskyClarity2.i1"
		;
connectAttr "MaterialCloudedWhiskyFine.ocr" "MaterialCloudedWhiskyClarity3.i1";
connectAttr "MaterialCloudedWhiskyOilAndWater.o1" "MaterialCloudedWhiskyBody.v";
connectAttr "MaterialCloudedWhiskyClarity.o1" "MaterialCloudedWhiskyFinish.v";
connectAttr "MaterialCloudedWhiskyTurbid.o1" "MaterialCloudedWhiskyFieldSection.v"
		;
connectAttr "MaterialCloudedWhiskyBody.oc" "MaterialCloudedWhisky.base_color";
connectAttr "MaterialCloudedWhiskyFinish.ocr" "MaterialCloudedWhisky.specular_roughness"
		;
connectAttr "MaterialCloudedWhiskyBody.oc" "MaterialCloudedWhisky.transmission_color"
		;
connectAttr "MaterialCloudedWhiskyCloudiness.oc" "MaterialCloudedWhisky.transmission_scatter"
		;
connectAttr "MaterialCloudedWhiskyFieldSection.ocr" "MaterialCloudedWhiskyCloudiness.v"
		;
connectAttr "MaterialCloudedWhisky.out" "MaterialCloudedWhiskyCasting.ss";
connectAttr "MaterialCloudedWhiskyCouponShape.iog" "MaterialCloudedWhiskyCasting.dsm"
		 -na;
connectAttr "MaterialCloudedWhiskyCasting.msg" "materialInfo22.sg";
connectAttr "polyCube22.out" "polyBevel22.ip";
connectAttr "MaterialCloudedWhiskyCouponShape.wm" "polyBevel22.mp";
connectAttr "MaterialCloudedWhiskyFieldSection.ocr" "MaterialCloudedWhiskyRead.i1x"
		;
connectAttr "MaterialCloudedWhiskyFinish.ocr" "MaterialCloudedWhiskyRead.i1y";
connectAttr "MaterialMeadClearTransverseFrame.o" "MaterialMeadClearTransverse.uv"
		;
connectAttr "MaterialMeadClearTransverseFrame.ofs" "MaterialMeadClearTransverse.fs"
		;
connectAttr "MaterialMeadClearUpwardFrame.o" "MaterialMeadClearUpward.uv";
connectAttr "MaterialMeadClearUpwardFrame.ofs" "MaterialMeadClearUpward.fs";
connectAttr "MaterialMeadClearStrataMatrix.o" "MaterialMeadClearStrata.uv";
connectAttr "MaterialMeadClearStrataMatrix.ofs" "MaterialMeadClearStrata.fs";
connectAttr "MaterialMeadClearTurbidityMatrix.o" "MaterialMeadClearTurbidity.uv"
		;
connectAttr "MaterialMeadClearTurbidityMatrix.ofs" "MaterialMeadClearTurbidity.fs"
		;
connectAttr "MaterialMeadClearFineMatrix.o" "MaterialMeadClearFine.uv";
connectAttr "MaterialMeadClearFineMatrix.ofs" "MaterialMeadClearFine.fs";
connectAttr "MaterialMeadClearInterfacesMatrix.o" "MaterialMeadClearInterfaces.uv"
		;
connectAttr "MaterialMeadClearInterfacesMatrix.ofs" "MaterialMeadClearInterfaces.fs"
		;
connectAttr "MaterialMeadClearTransverse.ocr" "MaterialMeadClearSection.v";
connectAttr "MaterialMeadClearUpward.ocr" "MaterialMeadClearUpper.v";
connectAttr "MaterialMeadClearUpward.ocr" "MaterialMeadClearLower.v";
connectAttr "MaterialMeadClearInterfaces.ocr" "MaterialMeadClearEnclosedRim.v";
connectAttr "MaterialMeadClearInterfaces.ocr" "MaterialMeadClearInclusion.v";
connectAttr "MaterialMeadClearSolution0.o" "MaterialMeadClearSolution.i1[0]";
connectAttr "MaterialMeadClearSolution1.o" "MaterialMeadClearSolution.i1[1]";
connectAttr "MaterialMeadClearSolution2.o" "MaterialMeadClearSolution.i1[2]";
connectAttr "MaterialMeadClearSolution3.o" "MaterialMeadClearSolution.i1[3]";
connectAttr "MaterialMeadClearStrata.ocr" "MaterialMeadClearSolution0.i1";
connectAttr "MaterialMeadClearTurbidity.ocr" "MaterialMeadClearSolution1.i1";
connectAttr "MaterialMeadClearSection.ocr" "MaterialMeadClearSolution2.i1";
connectAttr "MaterialMeadClearFine.ocr" "MaterialMeadClearSolution3.i1";
connectAttr "MaterialMeadClearDepth0.o" "MaterialMeadClearDepth.i1[0]";
connectAttr "MaterialMeadClearDepth1.o" "MaterialMeadClearDepth.i1[1]";
connectAttr "MaterialMeadClearDepth2.o" "MaterialMeadClearDepth.i1[2]";
connectAttr "MaterialMeadClearSection.ocr" "MaterialMeadClearDepth0.i1";
connectAttr "MaterialMeadClearStrata.ocr" "MaterialMeadClearDepth1.i1";
connectAttr "MaterialMeadClearTurbidity.ocr" "MaterialMeadClearDepth2.i1";
connectAttr "MaterialMeadClearStretchMatrix.o" "MaterialMeadClearStretch.uv";
connectAttr "MaterialMeadClearStretchMatrix.ofs" "MaterialMeadClearStretch.fs";
connectAttr "MaterialMeadClearTwist0.o" "MaterialMeadClearTwist.i1[0]";
connectAttr "MaterialMeadClearTwist1.o" "MaterialMeadClearTwist.i1[1]";
connectAttr "MaterialMeadClearTwist2.o" "MaterialMeadClearTwist.i1[2]";
connectAttr "MaterialMeadClearTwist3.o" "MaterialMeadClearTwist.i1[3]";
connectAttr "MaterialMeadClearTransverse.ocr" "MaterialMeadClearTwist0.i1";
connectAttr "MaterialMeadClearTurbidity.ocr" "MaterialMeadClearTwist1.i1";
connectAttr "MaterialMeadClearStrata.ocr" "MaterialMeadClearTwist2.i1";
connectAttr "MaterialMeadClearUpward.ocr" "MaterialMeadClearTwist3.i1";
connectAttr "MaterialMeadClearTwist.o1" "MaterialMeadClearStrings.v";
connectAttr "MaterialMeadClearRopes0.o" "MaterialMeadClearRopes.i1[0]";
connectAttr "MaterialMeadClearRopes1.o" "MaterialMeadClearRopes.i1[1]";
connectAttr "MaterialMeadClearRopes2.o" "MaterialMeadClearRopes.i1[2]";
connectAttr "MaterialMeadClearStretch.ocr" "MaterialMeadClearRopes0.i1";
connectAttr "MaterialMeadClearStrings.ocr" "MaterialMeadClearRopes1.i1";
connectAttr "MaterialMeadClearStrata.ocr" "MaterialMeadClearRopes2.i1";
connectAttr "MaterialMeadClearSlow0.o" "MaterialMeadClearSlow.i1[0]";
connectAttr "MaterialMeadClearSlow1.o" "MaterialMeadClearSlow.i1[1]";
connectAttr "MaterialMeadClearSlow2.o" "MaterialMeadClearSlow.i1[2]";
connectAttr "MaterialMeadClearSlow3.o" "MaterialMeadClearSlow.i1[3]";
connectAttr "MaterialMeadClearRopes.o1" "MaterialMeadClearSlow0.i1";
connectAttr "MaterialMeadClearInclusion.ocr" "MaterialMeadClearSlow1.i1";
connectAttr "MaterialMeadClearTurbidity.ocr" "MaterialMeadClearSlow2.i1";
connectAttr "MaterialMeadClearStrata.ocr" "MaterialMeadClearSlow3.i1";
connectAttr "MaterialMeadClearAbsorption0.o" "MaterialMeadClearAbsorption.i1[0]"
		;
connectAttr "MaterialMeadClearAbsorption1.o" "MaterialMeadClearAbsorption.i1[1]"
		;
connectAttr "MaterialMeadClearSolution.o1" "MaterialMeadClearAbsorption0.i1";
connectAttr "MaterialMeadClearSlow.o1" "MaterialMeadClearAbsorption1.i1";
connectAttr "MaterialMeadClearTravel0.o" "MaterialMeadClearTravel.i1[0]";
connectAttr "MaterialMeadClearTravel1.o" "MaterialMeadClearTravel.i1[1]";
connectAttr "MaterialMeadClearTravel2.o" "MaterialMeadClearTravel.i1[2]";
connectAttr "MaterialMeadClearDepth.o1" "MaterialMeadClearTravel0.i1";
connectAttr "MaterialMeadClearSlow.o1" "MaterialMeadClearTravel1.i1";
connectAttr "MaterialMeadClearEnclosedRim.ocr" "MaterialMeadClearTravel2.i1";
connectAttr "MaterialMeadClearPores0.o" "MaterialMeadClearPores.i1[0]";
connectAttr "MaterialMeadClearPores1.o" "MaterialMeadClearPores.i1[1]";
connectAttr "MaterialMeadClearPores2.o" "MaterialMeadClearPores.i1[2]";
connectAttr "MaterialMeadClearPores3.o" "MaterialMeadClearPores.i1[3]";
connectAttr "MaterialMeadClearSlow.o1" "MaterialMeadClearPores0.i1";
connectAttr "MaterialMeadClearFine.ocr" "MaterialMeadClearPores1.i1";
connectAttr "MaterialMeadClearTurbidity.ocr" "MaterialMeadClearPores2.i1";
connectAttr "MaterialMeadClearEnclosedRim.ocr" "MaterialMeadClearPores3.i1";
connectAttr "MaterialMeadClearAbsorption.o1" "MaterialMeadClearBody.v";
connectAttr "MaterialMeadClearPores.o1" "MaterialMeadClearFinish.v";
connectAttr "MaterialMeadClearTravel.o1" "MaterialMeadClearFieldSection.v";
connectAttr "MaterialMeadClearBody.oc" "MaterialMeadClear.base_color";
connectAttr "MaterialMeadClearFinish.ocr" "MaterialMeadClear.specular_roughness"
		;
connectAttr "MaterialMeadClearBody.oc" "MaterialMeadClear.transmission_color";
connectAttr "MaterialMeadClearCloudiness.oc" "MaterialMeadClear.transmission_scatter"
		;
connectAttr "MaterialMeadClearFieldSection.ocr" "MaterialMeadClearCloudiness.v";
connectAttr "MaterialMeadClear.out" "MaterialMeadClearCasting.ss";
connectAttr "MaterialMeadClearCouponShape.iog" "MaterialMeadClearCasting.dsm" -na
		;
connectAttr "MaterialMeadClearCasting.msg" "materialInfo23.sg";
connectAttr "polyCube23.out" "polyBevel23.ip";
connectAttr "MaterialMeadClearCouponShape.wm" "polyBevel23.mp";
connectAttr "MaterialMeadClearFieldSection.ocr" "MaterialMeadClearRead.i1x";
connectAttr "MaterialMeadClearFinish.ocr" "MaterialMeadClearRead.i1y";
connectAttr "MaterialPearBarleyWaterTransverseFrame.o" "MaterialPearBarleyWaterTransverse.uv"
		;
connectAttr "MaterialPearBarleyWaterTransverseFrame.ofs" "MaterialPearBarleyWaterTransverse.fs"
		;
connectAttr "MaterialPearBarleyWaterUpwardFrame.o" "MaterialPearBarleyWaterUpward.uv"
		;
connectAttr "MaterialPearBarleyWaterUpwardFrame.ofs" "MaterialPearBarleyWaterUpward.fs"
		;
connectAttr "MaterialPearBarleyWaterStrataMatrix.o" "MaterialPearBarleyWaterStrata.uv"
		;
connectAttr "MaterialPearBarleyWaterStrataMatrix.ofs" "MaterialPearBarleyWaterStrata.fs"
		;
connectAttr "MaterialPearBarleyWaterTurbidityMatrix.o" "MaterialPearBarleyWaterTurbidity.uv"
		;
connectAttr "MaterialPearBarleyWaterTurbidityMatrix.ofs" "MaterialPearBarleyWaterTurbidity.fs"
		;
connectAttr "MaterialPearBarleyWaterFineMatrix.o" "MaterialPearBarleyWaterFine.uv"
		;
connectAttr "MaterialPearBarleyWaterFineMatrix.ofs" "MaterialPearBarleyWaterFine.fs"
		;
connectAttr "MaterialPearBarleyWaterInterfacesMatrix.o" "MaterialPearBarleyWaterInterfaces.uv"
		;
connectAttr "MaterialPearBarleyWaterInterfacesMatrix.ofs" "MaterialPearBarleyWaterInterfaces.fs"
		;
connectAttr "MaterialPearBarleyWaterTransverse.ocr" "MaterialPearBarleyWaterSection.v"
		;
connectAttr "MaterialPearBarleyWaterUpward.ocr" "MaterialPearBarleyWaterUpper.v"
		;
connectAttr "MaterialPearBarleyWaterUpward.ocr" "MaterialPearBarleyWaterLower.v"
		;
connectAttr "MaterialPearBarleyWaterInterfaces.ocr" "MaterialPearBarleyWaterEnclosedRim.v"
		;
connectAttr "MaterialPearBarleyWaterInterfaces.ocr" "MaterialPearBarleyWaterInclusion.v"
		;
connectAttr "MaterialPearBarleyWaterSolution0.o" "MaterialPearBarleyWaterSolution.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterSolution1.o" "MaterialPearBarleyWaterSolution.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterSolution2.o" "MaterialPearBarleyWaterSolution.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterSolution3.o" "MaterialPearBarleyWaterSolution.i1[3]"
		;
connectAttr "MaterialPearBarleyWaterStrata.ocr" "MaterialPearBarleyWaterSolution0.i1"
		;
connectAttr "MaterialPearBarleyWaterTurbidity.ocr" "MaterialPearBarleyWaterSolution1.i1"
		;
connectAttr "MaterialPearBarleyWaterSection.ocr" "MaterialPearBarleyWaterSolution2.i1"
		;
connectAttr "MaterialPearBarleyWaterFine.ocr" "MaterialPearBarleyWaterSolution3.i1"
		;
connectAttr "MaterialPearBarleyWaterDepth0.o" "MaterialPearBarleyWaterDepth.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterDepth1.o" "MaterialPearBarleyWaterDepth.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterDepth2.o" "MaterialPearBarleyWaterDepth.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterSection.ocr" "MaterialPearBarleyWaterDepth0.i1"
		;
connectAttr "MaterialPearBarleyWaterStrata.ocr" "MaterialPearBarleyWaterDepth1.i1"
		;
connectAttr "MaterialPearBarleyWaterTurbidity.ocr" "MaterialPearBarleyWaterDepth2.i1"
		;
connectAttr "MaterialPearBarleyWaterCloudMatrix.o" "MaterialPearBarleyWaterCloud.uv"
		;
connectAttr "MaterialPearBarleyWaterCloudMatrix.ofs" "MaterialPearBarleyWaterCloud.fs"
		;
connectAttr "MaterialPearBarleyWaterSuspendedMatrix.o" "MaterialPearBarleyWaterSuspended.uv"
		;
connectAttr "MaterialPearBarleyWaterSuspendedMatrix.ofs" "MaterialPearBarleyWaterSuspended.fs"
		;
connectAttr "MaterialPearBarleyWaterLowerCloud0.o" "MaterialPearBarleyWaterLowerCloud.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterLowerCloud1.o" "MaterialPearBarleyWaterLowerCloud.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterLowerCloud2.o" "MaterialPearBarleyWaterLowerCloud.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterLower.ocr" "MaterialPearBarleyWaterLowerCloud0.i1"
		;
connectAttr "MaterialPearBarleyWaterTurbidity.ocr" "MaterialPearBarleyWaterLowerCloud1.i1"
		;
connectAttr "MaterialPearBarleyWaterStrata.ocr" "MaterialPearBarleyWaterLowerCloud2.i1"
		;
connectAttr "MaterialPearBarleyWaterSediment0.o" "MaterialPearBarleyWaterSediment.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterSediment1.o" "MaterialPearBarleyWaterSediment.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterSediment2.o" "MaterialPearBarleyWaterSediment.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterSediment3.o" "MaterialPearBarleyWaterSediment.i1[3]"
		;
connectAttr "MaterialPearBarleyWaterInclusion.ocr" "MaterialPearBarleyWaterSediment0.i1"
		;
connectAttr "MaterialPearBarleyWaterCloud.ocr" "MaterialPearBarleyWaterSediment1.i1"
		;
connectAttr "MaterialPearBarleyWaterLowerCloud.o1" "MaterialPearBarleyWaterSediment2.i1"
		;
connectAttr "MaterialPearBarleyWaterSuspended.ocr" "MaterialPearBarleyWaterSediment3.i1"
		;
connectAttr "MaterialPearBarleyWaterRafts0.o" "MaterialPearBarleyWaterRafts.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterRafts1.o" "MaterialPearBarleyWaterRafts.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterRafts2.o" "MaterialPearBarleyWaterRafts.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterRafts3.o" "MaterialPearBarleyWaterRafts.i1[3]"
		;
connectAttr "MaterialPearBarleyWaterSediment.o1" "MaterialPearBarleyWaterRafts0.i1"
		;
connectAttr "MaterialPearBarleyWaterInclusion.ocr" "MaterialPearBarleyWaterRafts1.i1"
		;
connectAttr "MaterialPearBarleyWaterEnclosedRim.ocr" "MaterialPearBarleyWaterRafts2.i1"
		;
connectAttr "MaterialPearBarleyWaterStrata.ocr" "MaterialPearBarleyWaterRafts3.i1"
		;
connectAttr "MaterialPearBarleyWaterTransmitted0.o" "MaterialPearBarleyWaterTransmitted.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterTransmitted1.o" "MaterialPearBarleyWaterTransmitted.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterTransmitted2.o" "MaterialPearBarleyWaterTransmitted.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterSolution.o1" "MaterialPearBarleyWaterTransmitted0.i1"
		;
connectAttr "MaterialPearBarleyWaterRafts.o1" "MaterialPearBarleyWaterTransmitted1.i1"
		;
connectAttr "MaterialPearBarleyWaterEnclosedRim.ocr" "MaterialPearBarleyWaterTransmitted2.i1"
		;
connectAttr "MaterialPearBarleyWaterPath0.o" "MaterialPearBarleyWaterPath.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterPath1.o" "MaterialPearBarleyWaterPath.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterDepth.o1" "MaterialPearBarleyWaterPath0.i1";
connectAttr "MaterialPearBarleyWaterRafts.o1" "MaterialPearBarleyWaterPath1.i1";
connectAttr "MaterialPearBarleyWaterSuspendedBody0.o" "MaterialPearBarleyWaterSuspendedBody.i1[0]"
		;
connectAttr "MaterialPearBarleyWaterSuspendedBody1.o" "MaterialPearBarleyWaterSuspendedBody.i1[1]"
		;
connectAttr "MaterialPearBarleyWaterSuspendedBody2.o" "MaterialPearBarleyWaterSuspendedBody.i1[2]"
		;
connectAttr "MaterialPearBarleyWaterRafts.o1" "MaterialPearBarleyWaterSuspendedBody0.i1"
		;
connectAttr "MaterialPearBarleyWaterTurbidity.ocr" "MaterialPearBarleyWaterSuspendedBody1.i1"
		;
connectAttr "MaterialPearBarleyWaterSuspended.ocr" "MaterialPearBarleyWaterSuspendedBody2.i1"
		;
connectAttr "MaterialPearBarleyWaterTransmitted.o1" "MaterialPearBarleyWaterBody.v"
		;
connectAttr "MaterialPearBarleyWaterSuspendedBody.o1" "MaterialPearBarleyWaterFinish.v"
		;
connectAttr "MaterialPearBarleyWaterPath.o1" "MaterialPearBarleyWaterFieldSection.v"
		;
connectAttr "MaterialPearBarleyWaterBody.oc" "MaterialPearBarleyWater.base_color"
		;
connectAttr "MaterialPearBarleyWaterFinish.ocr" "MaterialPearBarleyWater.specular_roughness"
		;
connectAttr "MaterialPearBarleyWaterBody.oc" "MaterialPearBarleyWater.transmission_color"
		;
connectAttr "MaterialPearBarleyWaterCloudiness.oc" "MaterialPearBarleyWater.transmission_scatter"
		;
connectAttr "MaterialPearBarleyWaterFieldSection.ocr" "MaterialPearBarleyWaterCloudiness.v"
		;
connectAttr "MaterialPearBarleyWater.out" "MaterialPearBarleyWaterCasting.ss";
connectAttr "MaterialPearBarleyWaterCouponShape.iog" "MaterialPearBarleyWaterCasting.dsm"
		 -na;
connectAttr "MaterialPearBarleyWaterCasting.msg" "materialInfo24.sg";
connectAttr "polyCube24.out" "polyBevel24.ip";
connectAttr "MaterialPearBarleyWaterCouponShape.wm" "polyBevel24.mp";
connectAttr "MaterialPearBarleyWaterFieldSection.ocr" "MaterialPearBarleyWaterRead.i1x"
		;
connectAttr "MaterialPearBarleyWaterFinish.ocr" "MaterialPearBarleyWaterRead.i1y"
		;
connectAttr "MaterialGingerFrothCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialGingerLeesCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBarrelLemonadeCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialLemonSherbetCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialElderCupCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSaloopCupCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSodaBottleCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialOrgeatCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialDarkPorterCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPaleAleBodyCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBrownAleHeelCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBlackStoutTopCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPerryCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCiderTurbidCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialTawnyPortCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSherryDryCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBlackberryWineCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCurrantCordialCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBrandyGoldCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialJuniperSpiritCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSloeSpiritCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCloudedWhiskyCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialMeadClearCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPearBarleyWaterCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialGingerFroth.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialGingerLees.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBarrelLemonade.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialLemonSherbet.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialElderCup.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSaloopCup.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSodaBottle.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialOrgeat.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialDarkPorter.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPaleAleBody.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBrownAleHeel.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBlackStoutTop.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPerry.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCiderTurbid.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialTawnyPort.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSherryDry.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBlackberryWine.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCurrantCordial.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBrandyGold.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialJuniperSpirit.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSloeSpirit.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCloudedWhisky.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialMeadClear.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPearBarleyWater.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialGingerFrothTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothUpwardFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothCrown0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothCrown1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothCrown2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothCrown3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothDrainageMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothHeadMassMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothWetLine.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothWetLine0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothWetLine1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothWetLine2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothWetLine3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothCompactness.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothCompactness0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothFront.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothNewFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothOpenFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothWalls.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothTailsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothFreeClusters.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothDeepColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothDeepColour0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothDeepColour1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothDeepColour2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothBubbleLayer.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerFrothBubbleLayer0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothBubbleLayer1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothBubbleLayer2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothHead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothThinVoids.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothThinVoids0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothThinVoids1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothThinVoids2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothDeepPath.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothDeepPath0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothDeepPath1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothVoids.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerFrothFluidFilm.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothFluidFilm0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothFluidFilm1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBelowHead.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBelowHead0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBelowHead1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBelowHead2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBelowHead3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerFrothBetweenBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerFrothRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesStrataMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerLeesTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesCloudMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesLowerCloud.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesLowerCloud0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesLowerCloud1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesLowerCloud2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSediment.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesSediment0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSediment1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSediment2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesSediment3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesDregs.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesTransmitted.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGingerLeesTransmitted0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerLeesTransmitted1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerLeesTransmitted2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGingerLeesPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesPath0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesPath1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGingerLeesSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGingerLeesRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBarrelLemonadeTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSolution.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBarrelLemonadeSolution0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSolution1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSolution2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSolution3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeDepth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadeDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadeDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadeDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadeCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeLowerCloud.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeLowerCloud0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeLowerCloud1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeLowerCloud2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSediment.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBarrelLemonadeSediment0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSediment1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSediment2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSediment3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeFloating.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBarrelLemonadeFloating0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeFloating1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeFloating2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeFloating3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeTransmitted.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeTransmitted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeTransmitted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeTransmitted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadePath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBarrelLemonadePath0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadePath1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBarrelLemonadeSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBarrelLemonadeRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetFineMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLemonSherbetInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLemonSherbetSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLemonSherbetSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLemonSherbetSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLemonSherbetSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLemonSherbetDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCrown0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCrown1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCrown2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCrown3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetCap2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetIndividualBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetGas0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetGas1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetGas2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetInterrupted.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetInterrupted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetInterrupted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetInterrupted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLemonSherbetBurst.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetBurst0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetBurst1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetBurst2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetBurst3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLemonSherbetRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialElderCupUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialElderCupStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialElderCupTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialElderCupFineMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialElderCupSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupSolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupSolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupSolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupSolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupWispsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialElderCupInfusion.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupInfusion0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupInfusion1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupInfusion2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupPigment.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupPigment0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupPigment1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupPigment2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupLens0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupLens1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupBalm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupBalm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupBalm2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupBalm3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialElderCupRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSaloopCupUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSaloopCupFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSaloopCupSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupSolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupSolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupSolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupSolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupGlobulesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSaloopCupDispersedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSaloopCupUnmixed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupUnmixed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupUnmixed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupUnmixed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupUnmixed3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupContinuous.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupContinuous0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupContinuous1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupContinuous2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupContinuous3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupMarbling.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupOilAndWater.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupOilAndWater0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupOilAndWater1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSaloopCupTurbid.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupTurbid0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupTurbid1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupTurbid2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupClarity.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupClarity0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupClarity1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupClarity2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupClarity3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSaloopCupRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSodaBottleUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleStrataMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSodaBottleTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSodaBottleFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSodaBottleSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSodaBottleCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCrown0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCrown1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCrown2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCrown3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleCap2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleIndividualBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSodaBottleGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleGas0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleGas1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleGas2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleInterrupted.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSodaBottleInterrupted0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSodaBottleInterrupted1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSodaBottleInterrupted2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSodaBottleBurst.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleBurst0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleBurst1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleBurst2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleBurst3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSodaBottleRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTransverseFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialOrgeatUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTurbidityMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialOrgeatFineMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatInterfacesMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialOrgeatSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatSolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatSolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatSolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatSolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatGlobulesMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialOrgeatDispersedMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialOrgeatUnmixed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatUnmixed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatUnmixed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatUnmixed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatUnmixed3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatContinuous.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatContinuous0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatContinuous1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatContinuous2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatContinuous3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatOilAndWater.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatOilAndWater0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatOilAndWater1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTurbid.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTurbid0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTurbid1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatTurbid2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatClarity.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatClarity0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatClarity1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatClarity2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatClarity3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialOrgeatRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterStrataMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterCrown0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterCrown1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterCrown2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterCrown3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterDrainageMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterHeadMassMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterWetLine.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterWetLine0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterWetLine1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterWetLine2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterWetLine3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterCompactness.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterCompactness0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterFront.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterNewFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterOpenFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterWalls.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterTailsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterFreeClusters.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterDeepColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDeepColour0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDeepColour1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDeepColour2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBubbleLayer.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBubbleLayer0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterBubbleLayer1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterBubbleLayer2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDarkPorterHead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterThinVoids.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterThinVoids0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterThinVoids1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterThinVoids2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDeepPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterDeepPath0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterDeepPath1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterVoids.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDarkPorterFluidFilm.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterFluidFilm0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterFluidFilm1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBelowHead.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBelowHead0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBelowHead1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBelowHead2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBelowHead3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDarkPorterBetweenBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDarkPorterRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyUpwardFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPaleAleBodyStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodyInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodySolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodySolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodySolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodySolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodySolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleAleBodyDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCrown0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCrown1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCrown2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCrown3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyCap2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyIndividualBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyGas.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyGas0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyGas1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyGas2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyInterrupted.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPaleAleBodyInterrupted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyInterrupted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyInterrupted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleAleBodyBurst.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyBurst0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyBurst1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyBurst2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyBurst3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleAleBodyRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelFineMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBrownAleHeelInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelLowerCloud.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBrownAleHeelLowerCloud0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelLowerCloud1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelLowerCloud2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSediment.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSediment0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSediment1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSediment2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelSediment3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrownAleHeelTransmitted.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelTransmitted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelTransmitted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelTransmitted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelPath0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelPath1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrownAleHeelSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrownAleHeelRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopSolution0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopSolution1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopSolution2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopSolution3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopBubblesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopCrown.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopCrown0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopCrown1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopCrown2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopCrown3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopDrainageMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopHeadMassMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopWetLine.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopWetLine0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopWetLine1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopWetLine2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopWetLine3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopCompactness.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopCompactness0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopFront.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopNewFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopOpenFoamMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopWalls.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopTailsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopFreeClusters.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopDeepColour.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopDeepColour0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopDeepColour1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopDeepColour2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBubbleLayer.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBubbleLayer0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBubbleLayer1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBubbleLayer2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopHead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopThinVoids.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopThinVoids0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopThinVoids1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopThinVoids2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopDeepPath.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackStoutTopDeepPath0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopDeepPath1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopVoids.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackStoutTopFluidFilm.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopFluidFilm0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopFluidFilm1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBelowHead.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackStoutTopBelowHead0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBelowHead1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBelowHead2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBelowHead3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopBetweenBubbles.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackStoutTopRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTransverseFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerryUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTurbidityMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerryFineMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryInterfacesMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerrySolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryCloudMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySuspendedMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerryLowerCloud.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryLowerCloud0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryLowerCloud1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryLowerCloud2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySediment.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySediment0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySediment1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySediment2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySediment3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySettledFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySettledFines0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySettledFines1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySettledFines2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySettledFines3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTransmitted.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTransmitted0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTransmitted1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryTransmitted2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryPath0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerryPath1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySuspendedBody.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPerrySuspendedBody0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerrySuspendedBody1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerrySuspendedBody2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPerryRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidUpwardFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidCloudMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidLowerCloud.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidLowerCloud0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidLowerCloud1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidLowerCloud2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidSediment.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSediment0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSediment1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSediment2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidSediment3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidFloating.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidFloating0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidFloating1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidFloating2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidFloating3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCiderTurbidTransmitted.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCiderTurbidTransmitted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidTransmitted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidTransmitted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidPath0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidPath1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCiderTurbidSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCiderTurbidRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialTawnyPortUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialTawnyPortStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialTawnyPortTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialTawnyPortFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialTawnyPortInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialTawnyPortSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortSolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortSolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortSolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortSolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortWispsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialTawnyPortInfusion.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortInfusion0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortInfusion1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortInfusion2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortPigment.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortPigment0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortPigment1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortPigment2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortLens0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortLens1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortBalm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortBalm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortBalm2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortBalm3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialTawnyPortRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSherryDryUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSherryDryStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSherryDryTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSherryDryFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSherryDryInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSherryDrySolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDrySolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDrySolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDrySolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDrySolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryWispsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSherryDryInfusion.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryInfusion0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryInfusion1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryInfusion2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryLens0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryLens1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryBalm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryBalm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryBalm2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryBalm3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSherryDryRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackberryWineTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineSolution.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackberryWineSolution0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineSolution1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineSolution2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineSolution3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineDepth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineWispsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineInfusion.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBlackberryWineInfusion0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineInfusion1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineInfusion2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBlackberryWineSpots.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineSpots0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineSpots1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineSpots2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackberryWineLens0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineLens1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBlackberryWineBalm0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineBalm1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineBalm2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineBalm3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBlackberryWineRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCurrantCordialTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialSolution.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCurrantCordialSolution0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialSolution1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialSolution2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialSolution3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialDepth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialStretchMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialTwist.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTwist0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTwist1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTwist2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTwist3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialRopes.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialRopes0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialRopes1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialRopes2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialThick.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialThick0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialThick1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialThick2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialAbsorption.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialAbsorption0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialAbsorption1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCurrantCordialTravel.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTravel0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTravel1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialTravel2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialPores.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialPores0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialPores1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialPores2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialPores3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCurrantCordialRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrandyGoldUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldStrataMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBrandyGoldTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrandyGoldFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBrandyGoldSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldWispsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldInfusion.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldInfusion0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldInfusion1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldInfusion2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBrandyGoldLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldLens0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldLens1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldBalm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldBalm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldBalm2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldBalm3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBrandyGoldRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritSolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJuniperSpiritSolution0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritSolution1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritSolution2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritSolution3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJuniperSpiritDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJuniperSpiritDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJuniperSpiritWispsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJuniperSpiritInfusion.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJuniperSpiritInfusion0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritInfusion1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritInfusion2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJuniperSpiritLens.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritLens0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritLens1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritBalm.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritBalm0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritBalm1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritBalm2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritBalm3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJuniperSpiritRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritStrataMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSloeSpiritTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritSolution0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSolution1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSolution2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSolution3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritCloudMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritLowerCloud.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritLowerCloud0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritLowerCloud1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritLowerCloud2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSediment.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritSediment0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSediment1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSediment2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritSediment3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritDregs.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritTransmitted.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSloeSpiritTransmitted0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSloeSpiritTransmitted1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSloeSpiritTransmitted2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSloeSpiritPath.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritPath0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritPath1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSloeSpiritSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSloeSpiritRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCloudedWhiskyTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskySolution.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskySolution0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCloudedWhiskySolution1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCloudedWhiskySolution2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCloudedWhiskySolution3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCloudedWhiskyDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCloudedWhiskyDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyGlobulesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyDispersedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyUnmixed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyUnmixed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyUnmixed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyUnmixed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyUnmixed3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyContinuous.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyContinuous0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyContinuous1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyContinuous2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyContinuous3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyMarbling.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyOilAndWater.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyOilAndWater0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyOilAndWater1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCloudedWhiskyTurbid.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyTurbid0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyTurbid1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyTurbid2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyClarity.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyClarity0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyClarity1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyClarity2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyClarity3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCloudedWhiskyRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMeadClearUpwardFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearStrataMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMeadClearFineMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMeadClearSolution.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSolution0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSolution1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSolution2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSolution3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearDepth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearDepth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearDepth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearDepth2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearStretchMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialMeadClearTwist.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTwist0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTwist1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTwist2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTwist3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearRopes.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearRopes0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearRopes1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearRopes2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSlow.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSlow0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSlow1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSlow2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearSlow3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearAbsorption.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearAbsorption0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearAbsorption1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMeadClearTravel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTravel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTravel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearTravel2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearPores.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearPores0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearPores1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearPores2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearPores3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMeadClearRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPearBarleyWaterTransverseFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterUpwardFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterStrataMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterTurbidityMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterFineMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterInterfacesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSolution.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSolution0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSolution1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSolution2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSolution3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterDepth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterDepth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterDepth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterDepth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSuspendedMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterLowerCloud.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterLowerCloud0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterLowerCloud1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterLowerCloud2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSediment.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSediment0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSediment1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSediment2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSediment3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterRafts.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterRafts0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterRafts1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterRafts2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterRafts3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterTransmitted.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterTransmitted0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterTransmitted1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterTransmitted2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterPath.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterPath0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterPath1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPearBarleyWaterSuspendedBody.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSuspendedBody0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSuspendedBody1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterSuspendedBody2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPearBarleyWaterRead.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "MaterialGingerFrothTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothDrainage.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothHeadMass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothAtGlass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothCrownLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothDrainFront.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothIncompleteHead.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialGingerFrothNewFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothOpenFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothValve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothTails.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothScatteredStrings.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialGingerFrothDyeTransfer.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerFrothCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesSuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGingerLeesCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeTransverse.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBarrelLemonadeUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeInterfaces.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBarrelLemonadeSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBarrelLemonadeInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeSuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBarrelLemonadeFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBarrelLemonadeCloudiness.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialLemonSherbetTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLemonSherbetFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialLemonSherbetCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialElderCupCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupGlobules.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupDispersed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupCoils.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSaloopCupCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSodaBottleCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatGlobules.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatDispersed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialOrgeatCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterDrainage.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterHeadMass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterAtGlass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterCrownLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterDrainFront.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterIncompleteHead.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialDarkPorterNewFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterOpenFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterValve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterTails.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterScatteredStrings.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialDarkPorterDyeTransfer.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDarkPorterCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodySection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleAleBodyCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelSuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrownAleHeelFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBrownAleHeelCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackStoutTopInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopBubbles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopLamella.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopDrainage.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopHeadMass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopAtGlass.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopCrownLine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopDrainFront.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopIncompleteHead.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialBlackStoutTopNewFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopOpenFoam.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopValve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopTails.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopScatteredStrings.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "MaterialBlackStoutTopDyeTransfer.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackStoutTopBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackStoutTopFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackStoutTopCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerrySection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerrySuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPerryCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidSuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCiderTurbidCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialTawnyPortCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDrySection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSherryDryCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineTransverse.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackberryWineUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineInterfaces.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackberryWineSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackberryWineInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBlackberryWineFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBlackberryWineCloudiness.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCurrantCordialTransverse.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCurrantCordialUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialInterfaces.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCurrantCordialSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCurrantCordialInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialStretch.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialStrings.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCurrantCordialFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCurrantCordialCloudiness.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBrandyGoldTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBrandyGoldCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialJuniperSpiritInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritWisps.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJuniperSpiritFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialJuniperSpiritCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritSuspended.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSloeSpiritCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskySection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCloudedWhiskyInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyGlobules.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyDispersed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyCoils.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCloudedWhiskyFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCloudedWhiskyCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearTransverse.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearTurbidity.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearInterfaces.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearEnclosedRim.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearInclusion.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearStretch.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearStrings.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMeadClearCloudiness.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterTransverse.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterUpward.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterStrata.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterTurbidity.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterFine.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterInterfaces.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterUpper.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterLower.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterEnclosedRim.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterInclusion.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterSuspended.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPearBarleyWaterBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPearBarleyWaterFieldSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialPearBarleyWaterCloudiness.msg" ":defaultTextureList1.tx" -na
		;
// End of Cellar.ma
