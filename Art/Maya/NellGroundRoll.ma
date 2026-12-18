//Maya ASCII 2027ff03 scene
//Name: NellGroundRoll.ma
//Last modified: Thu, Dec 17, 2026 08:13:38 PM
//Codeset: UTF-8
requires maya "2027ff03";
currentUnit -l centimeter -a degree -t ntscf;
upAxis -ax "z";
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "BA27C471-4944-B10F-C167-BE9B0FC3FBA5";
createNode transform -n "travel";
	rename -uid "86F124BB-D945-8B1A-8C01-C49BEF886965";
createNode transform -n "collect" -p "travel";
	rename -uid "7A249D45-D542-B7B0-8366-138306BB81A2";
createNode transform -n "wheel" -p "collect";
	rename -uid "257A24E1-1F41-4BDD-EFD7-F793E1152823";
	setAttr ".rp" -type "double3" 0 0 86 ;
createNode joint -n "hipCentre" -p "wheel";
	rename -uid "8628E9CD-484D-1554-27C1-B8B78E0C8619";
	setAttr ".t" -type "double3" 0 0 86 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "waist" -p "hipCentre";
	rename -uid "E67F0BCE-BF49-156C-51CD-5C90FA01B37A";
	setAttr ".t" -type "double3" 0 0 13 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "lumbar" -p "waist";
	rename -uid "3239B5B8-C940-328A-9ACE-B294713DD349";
	setAttr ".t" -type "double3" 0 0 11 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "ribs" -p "lumbar";
	rename -uid "0BA5C01C-8E45-FDD6-BEC9-71966F851AFD";
	setAttr ".t" -type "double3" 0 0 12 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "neck" -p "ribs";
	rename -uid "DC649AC9-7741-5426-2060-49A5898C9787";
	setAttr ".t" -type "double3" 0 0 13 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "head" -p "neck";
	rename -uid "AFD07CEB-1746-D798-7671-43B9E91891CF";
	setAttr ".t" -type "double3" 0.2 0 8.3000000000000114 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "headTail" -p "head";
	rename -uid "9ADFC521-1145-B894-C5F2-B89F22324832";
	setAttr ".t" -type "double3" -0.2 0 14.699999999999989 ;
	setAttr ".ssc" no;
	setAttr ".radi" 0.66;
createNode joint -n "leftClavicle" -p "ribs";
	rename -uid "7DE7A2B5-AD46-50B0-8E0F-1A9D6D8A0621";
	setAttr ".t" -type "double3" 4 -1.4 14 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftShoulder" -p "leftClavicle";
	rename -uid "AD6C97C5-B945-AAD2-1214-ACAFBE34F6C4";
	setAttr ".t" -type "double3" -5 -14.35 -0.40000000000000568 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftElbow" -p "leftShoulder";
	rename -uid "56F26699-194F-E240-EA47-8C95309732D6";
	setAttr ".t" -type "double3" -2.88 -6.1649999999999991 -27.899999999999991 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftWrist" -p "leftElbow";
	rename -uid "38BE911E-7549-3F9F-DF87-A79AA65D9D03";
	setAttr ".t" -type "double3" 11.895 -4.7579999999999991 -19.031999999999996 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftHandTail" -p "leftWrist";
	rename -uid "767E83A9-AD40-C097-95FD-8C92CCF81459";
	setAttr ".t" -type "double3" 3.3999999999999986 0 -10 ;
	setAttr ".ssc" no;
	setAttr ".radi" 0.66;
createNode joint -n "rightClavicle" -p "ribs";
	rename -uid "6407CDF2-1141-F02B-C161-BAB262A2B864";
	setAttr ".t" -type "double3" 4 1.4 14 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightShoulder" -p "rightClavicle";
	rename -uid "D2531220-DA44-9381-69B8-8192175C9957";
	setAttr ".t" -type "double3" -5 14.35 -0.40000000000000568 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightElbow" -p "rightShoulder";
	rename -uid "3BE4BE59-7B46-888B-4408-92A261B2893D";
	setAttr ".t" -type "double3" -2.88 6.1649999999999991 -27.899999999999991 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightWrist" -p "rightElbow";
	rename -uid "45683C2C-4047-6908-9A4E-CD9BE95862A3";
	setAttr ".t" -type "double3" 11.895 4.7579999999999991 -19.031999999999996 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightHandTail" -p "rightWrist";
	rename -uid "625FD118-E74C-A290-ED9D-20877AF6DB75";
	setAttr ".t" -type "double3" 3.3999999999999986 0 -10 ;
	setAttr ".ssc" no;
	setAttr ".radi" 0.66;
createNode joint -n "leftHip" -p "hipCentre";
	rename -uid "54BD7317-4D48-BD25-9901-699E7C832BFF";
	setAttr ".t" -type "double3" 0 -8.8 0 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftKnee" -p "leftHip";
	rename -uid "7640DB51-9046-A016-104C-3B85155F7061";
	setAttr ".t" -type "double3" 1.2 0 -36.7 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftAnkle" -p "leftKnee";
	rename -uid "AF7619EE-7F43-4CF1-A6F9-35A4A9441079";
	setAttr ".t" -type "double3" -2 0 -39.3 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "leftBootTail" -p "leftAnkle";
	rename -uid "BA056F77-1C4F-DBA6-F919-969106E4A2EC";
	setAttr ".t" -type "double3" 13.8 0 -7 ;
	setAttr ".ssc" no;
	setAttr ".radi" 0.66;
createNode joint -n "rightHip" -p "hipCentre";
	rename -uid "0FBAF59D-1C47-9F76-7CC2-FFBCD7B5E62F";
	setAttr ".t" -type "double3" 0 8.8 0 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightKnee" -p "rightHip";
	rename -uid "0B786EC4-9844-41BB-792E-D89D42FFDB41";
	setAttr ".t" -type "double3" 1.2 0 -36.7 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightAnkle" -p "rightKnee";
	rename -uid "B0C34A52-8240-58B6-D542-1F86D36864E2";
	setAttr ".t" -type "double3" -2 0 -39.3 ;
	setAttr ".ssc" no;
	setAttr ".radi" 1.15;
createNode joint -n "rightBootTail" -p "rightAnkle";
	rename -uid "A3C64196-1542-5A01-27DE-6090AD439BB9";
	setAttr ".t" -type "double3" 13.8 0 -7 ;
	setAttr ".ssc" no;
	setAttr ".radi" 0.66;
createNode transform -n "NellGroundRoll";
	rename -uid "7FB6A0D7-C244-E713-2DDB-63AF8D4B5AE5";
	addAttr -ci true -k true -sn "kneePlane" -ln "kneePlane" -at "double";
	addAttr -ci true -k true -sn "gather" -ln "gather" -at "double";
	addAttr -ci true -k true -sn "recover" -ln "recover" -at "double";
	addAttr -ci true -k true -sn "reach" -ln "reach" -at "double";
	addAttr -ci true -k true -sn "lead" -ln "lead" -at "double";
	addAttr -ci true -k true -sn "trail" -ln "trail" -at "double";
	addAttr -ci true -k true -sn "reopen" -ln "reopen" -at "double";
	addAttr -ci true -k true -sn "lift" -ln "lift" -at "double";
	addAttr -ci true -k true -sn "firstTouch" -ln "firstTouch" -at "double";
	addAttr -ci true -k true -sn "stop" -ln "stop" -at "double";
	addAttr -ci true -k true -sn "bed" -ln "bed" -at "double";
	addAttr -ci true -k true -sn "leadLeg" -ln "leadLeg" -at "double";
	addAttr -ci true -k true -sn "trailLeg" -ln "trailLeg" -at "double";
	addAttr -ci true -k true -sn "inTransit" -ln "inTransit" -at "double";
	addAttr -ci true -k true -sn "forwardPalm" -ln "forwardPalm" -at "double";
	addAttr -ci true -k true -sn "reversePalm" -ln "reversePalm" -at "double";
	addAttr -ci true -k true -sn "closeKnee" -ln "closeKnee" -at "double";
	addAttr -ci true -k true -sn "heel" -ln "heel" -at "double";
	addAttr -ci true -k true -sn "arrive" -ln "arrive" -at "double";
	addAttr -ci true -k true -sn "openHip" -ln "openHip" -at "double";
	addAttr -ci true -k true -sn "catchHip" -ln "catchHip" -at "double";
	addAttr -ci true -k true -sn "bank" -ln "bank" -at "double";
	addAttr -ci true -k true -sn "armGuide" -ln "armGuide" -at "double";
	addAttr -ci true -k true -sn "yieldArm" -ln "yieldArm" -at "double";
	addAttr -ci true -k true -sn "spine0" -ln "spine0" -at "double";
	addAttr -ci true -k true -sn "spine1" -ln "spine1" -at "double";
	addAttr -ci true -k true -sn "spine2" -ln "spine2" -at "double";
	addAttr -ci true -k true -sn "spine3" -ln "spine3" -at "double";
	addAttr -ci true -k true -sn "fold" -ln "fold" -at "double";
	addAttr -ci true -sn "clipEndFrame" -ln "clipEndFrame" -dv 109 -at "long";
	setAttr -k on ".kneePlane";
	setAttr -k on ".gather";
	setAttr -k on ".recover";
	setAttr -k on ".reach";
	setAttr -k on ".lead";
	setAttr -k on ".trail";
	setAttr -k on ".reopen";
	setAttr -k on ".lift";
	setAttr -k on ".firstTouch";
	setAttr -k on ".stop";
	setAttr -k on ".bed";
	setAttr -k on ".leadLeg";
	setAttr -k on ".trailLeg";
	setAttr -k on ".inTransit";
	setAttr -k on ".forwardPalm";
	setAttr -k on ".reversePalm";
	setAttr -k on ".closeKnee";
	setAttr -k on ".heel";
	setAttr -k on ".arrive";
	setAttr -k on ".openHip";
	setAttr -k on ".catchHip";
	setAttr -k on ".bank";
	setAttr -k on ".armGuide";
	setAttr -k on ".yieldArm";
	setAttr -k on ".spine0";
	setAttr -k on ".spine1";
	setAttr -k on ".spine2";
	setAttr -k on ".spine3";
	setAttr -k on ".fold";
	setAttr -l on ".clipEndFrame";
createNode animCurveTL -n "travel_translateX";
	rename -uid "18148ABF-E94B-0B33-72C3-2C94DC753507";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 15 ".ktv[0:14]"  1 0 3 0.21 6 1.69 9 5.05 12 10.43 14 15.3
		 16.5 23.06 28 61.07 47 123.87 65.5 185.02 69 196.14 73 204.9 77 209.24 81.5 210 109 210;
	setAttr -s 15 ".kit[0:14]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3 3;
	setAttr -s 15 ".kot[0:14]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3 3;
createNode animCurveTL -n "collect_translateZ";
	rename -uid "688B69D7-BB4A-FDD9-4701-50A6E3442067";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 28 ".ktv[0:27]"  1 -1.18 4 -1.8 8 -10 11 -25.4 13 -31.6 14 -31.4
		 17 -24.9 22 -16.3 24 -15.8 26 -17.7 31 -35.7 33 -36.2 37 -37.8 41 -44.2 45 -52.9
		 50 -65.4 53 -67.7 55 -67.2 60 -60.7 65 -52.4 69 -50.1 73 -46.1 78 -39.7 85 -26.2
		 90 -14.6 97 -3.1 103 -1 109 -1.18;
	setAttr -s 28 ".kit[0:27]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 28 ".kot[0:27]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTA -n "wheel_rotateY";
	rename -uid "53732AF9-2A4A-77FA-20AC-7D8340CCD90D";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 18 ".ktv[0:17]"  1 0 12 0 15 2.8 18 14.4 22 31 25 48.000000000000007
		 31 85.5 34 114.00000000000001 38 154 42 192.00000000000003 47 238 52 276 57 305 62 329
		 67 347 72 357 76.25 360 109 360;
	setAttr -s 18 ".kit[0:17]"  3 3 18 18 18 18 18 18 
		18 18 18 18 18 18 18 18 3 3;
	setAttr -s 18 ".kot[0:17]"  3 3 18 18 18 18 18 18 
		18 18 18 18 18 18 18 18 3 3;
createNode animCurveTA -n "wheel_rotateX";
	rename -uid "60273D85-3643-FE53-BE43-8C97E699F34B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 13 ".ktv[0:12]"  1 0 14 -0.3 22 -2 28 -10 32 -18 39 -31 44 -49
		 49 -55 55 -39 61 -18 69 -2.8 75 0 109 0;
	setAttr -s 13 ".kit[0:12]"  3 18 18 18 18 18 18 18 
		18 18 18 3 3;
	setAttr -s 13 ".kot[0:12]"  3 18 18 18 18 18 18 18 
		18 18 18 3 3;
createNode animCurveTA -n "hipCentre_rotateX";
	rename -uid "FA3D08E6-D545-0E28-1A48-F7AA29AE21D0";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 9 2.2 16 3.9 25 3.6 38 0 46 -2.4 59 -3.4
		 72 -2.1 87 0 109 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		3 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		3 3;
createNode animCurveTA -n "hipCentre_rotateZ";
	rename -uid "3535FC43-CB4F-CB35-8464-D7B79C2144EC";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 9 -2.7 15 -5.1 26 -9.9 36 -12.000000000000002
		 49 -12.000000000000002 60 -9.1 70 -6.5 86 -4.8 100 -0.65 109 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 3 3 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 3 3 18 18 
		18 18 3;
createNode animCurveTA -n "hipCentre_rotateY";
	rename -uid "66748A2B-354A-AD99-1F07-27BB1BB11EB0";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 12 -1.4 35 -3.0000000000000004 56 -3.0000000000000004
		 71 -1.7 100 0 109 0;
	setAttr -s 7 ".kit[1:6]"  18 3 3 18 3 3;
	setAttr -s 7 ".kot[1:6]"  18 3 3 18 3 3;
createNode animCurveTA -n "waist_rotateY";
	rename -uid "1A9B0608-F84A-745C-B941-469732D6D0C3";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 6 3.5 13 9.2000000000000011 19 10.3
		 30 15.1 36 17.1 51 17.8 62 14.1 71 10.9 85 8.7 99 1.9 109 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTA -n "waist_rotateX";
	rename -uid "E5B38C54-884B-A283-949B-BE8FD492C449";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 14 -3.5 23 -4.2 33 -8.2 38 -8.7 50 -4.2
		 62 -2.5 83 -1.7 109 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTA -n "lumbar_rotateY";
	rename -uid "F369363E-DF4A-4C18-88DC-1981CBB86223";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 6 3.6 14 10.1 19 10.3 31 16.8 37 18.400000000000002
		 53 18.5 61 15.300000000000002 70 10.5 84 8.4 100 1.2 109 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTA -n "lumbar_rotateX";
	rename -uid "5366BDEE-E743-7E7E-A61E-07860DA72201";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 16 -2.7 26 -4.3 33 -9 38 -9.6 53 -3.5
		 71 -1.9 100 0 109 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 3 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 3 
		3;
createNode animCurveTA -n "ribs_rotateY";
	rename -uid "BB946786-CA4E-4C97-418E-8E89AE517655";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 7 3.6 13 9.5 20 10.4 30 17.8 37 20.6
		 52 19.7 61 13.4 70 8 82 7.1 97 2.3000000000000003 109 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTA -n "ribs_rotateX";
	rename -uid "C200E9B6-F141-C757-FC6C-6087BC3648AB";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 15 -2.8 26 -4.6000000000000005 32 -9.7
		 38 -10.1 54 -3.8 73 -1.2 109 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTA -n "ribs_rotateZ";
	rename -uid "E6C5B051-2E49-10B0-9144-868ABABA6729";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 13 -2.8 20 -3.8 36 -8 50 -8.6 62 -5.4
		 83 -3.2 109 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTA -n "neck_rotateX";
	rename -uid "DA122B74-094E-773F-5C35-D59023B293FC";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 20 0 32 -7.8 35 -8.2 44 -2.6 50 0 109 0;
	setAttr -s 7 ".kit[2:6]"  18 18 18 3 3;
	setAttr -s 7 ".kot[2:6]"  18 18 18 3 3;
createNode animCurveTA -n "neck_rotateY";
	rename -uid "55963915-B844-F098-6F89-25A7A6748F1C";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 10 5.9 18 7.3000000000000007 30 15.1
		 36 17 51 17 62 12.000000000000002 77 9.4 92 4.5 109 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 3 3 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 3 3 18 18 
		18 3;
createNode animCurveTA -n "neck_rotateZ";
	rename -uid "F7D54F72-2B45-81D7-53ED-198CC31E590E";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 15 5.8 21 7.1 35 14 52 14 68 7.8 82 6.1
		 99 0.4 109 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 3 3 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 3 3 18 18 18 
		3;
createNode animCurveTA -n "head_rotateX";
	rename -uid "3D66902F-884E-2EC3-6A93-02B779CB80E7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 15 5.3000000000000007 20 5.8 32 0.2
		 37 0 49 11.7 56 10.600000000000001 70 6.2 89 4 109 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTA -n "head_rotateY";
	rename -uid "E09C9E62-BB49-3552-AD7C-47AF30BCB5F5";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 14 7.1 22 9.4 35 18 53 17.7 62 10.2
		 70 0.1 75 -0.8 84 1.5000000000000002 91 1.7 109 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTA -n "head_rotateZ";
	rename -uid "527D5361-AD42-FFB0-7B59-BC8A6EBA0BC0";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 15 8.8 21 9.3 34 18.5 49 19 59 14.600000000000001
		 71 10.600000000000001 83 8.9 99 0.6 109 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTA -n "leftShoulder_rotateX";
	rename -uid "8E2D1258-9741-939C-E9A2-B3A229CD2DB0";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 -13 7 -11.300000000000002 14 -7.2 23 -2.3000000000000003
		 27 -2 55 -2 69 -7.3000000000000007 82 -13 109 -13;
	setAttr -s 9 ".kit[1:8]"  18 18 18 3 3 18 3 3;
	setAttr -s 9 ".kot[1:8]"  18 18 18 3 3 18 3 3;
createNode animCurveTA -n "leftShoulder_rotateY";
	rename -uid "6ADB898D-BA45-C78B-5579-E18870224A63";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 -19 5 -20 10 -34 15 -74 19 -94 25 -100
		 28 -100 31 -84 35 -49 37 -41 55 -41 70 -29.000000000000004 81 -19 109 -19;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 3 3 18 
		18 3 3 18 3 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 3 3 18 
		18 3 3 18 3 3;
createNode animCurveTA -n "leftShoulder_rotateZ";
	rename -uid "C06F018C-D743-4654-2A98-C9AA835CAD5F";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 -8 7 -7 15 4.1 23 15.5 27 16 55 16 69 3.0000000000000004
		 81 -8 109 -8;
	setAttr -s 9 ".kit[1:8]"  18 18 18 3 3 18 3 3;
	setAttr -s 9 ".kot[1:8]"  18 18 18 3 3 18 3 3;
createNode animCurveTA -n "leftElbow_rotateY";
	rename -uid "65F67E6D-9D46-DA87-118A-B8BC34A2FEC5";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 13 ".ktv[0:12]"  1 -32 6 -33 12 -20 17 -3.0000000000000004
		 20 -2 25 -14 28 -14 32 -47 37 -87 56 -87 68 -61 81 -32 109 -32;
	setAttr -s 13 ".kit[1:12]"  18 18 18 18 3 3 18 3 
		3 18 3 3;
	setAttr -s 13 ".kot[1:12]"  18 18 18 18 3 3 18 3 
		3 18 3 3;
createNode animCurveTA -n "leftElbow_rotateZ";
	rename -uid "BD8B3211-D044-9E4B-D74D-EA9356BA9640";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 7 0.9 16 7.4000000000000012 25 13 56 13
		 70 5.5 80 0 109 0;
	setAttr -s 8 ".kit[1:7]"  18 18 3 3 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 18 3 3 18 3 3;
createNode animCurveTA -n "leftWrist_rotateX";
	rename -uid "D9515272-1546-3E1D-60F5-338A7DA99795";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 -13 17 -11 26 -13 35 -14 51 -13 109 -13;
	setAttr -s 6 ".kit[0:5]"  3 18 18 18 3 3;
	setAttr -s 6 ".kot[0:5]"  3 18 18 18 3 3;
createNode animCurveTA -n "leftWrist_rotateY";
	rename -uid "FBB5510E-1942-5764-7C6A-7CACFCB1346E";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 6.0000000000000009 13 7 24 5.6 29 6.0000000000000009
		 52 6.0000000000000009 109 6.0000000000000009;
	setAttr -s 6 ".kit[1:5]"  18 18 3 3 3;
	setAttr -s 6 ".kot[1:5]"  18 18 3 3 3;
createNode animCurveTA -n "rightShoulder_rotateX";
	rename -uid "6EA636E4-AD4E-0788-562F-08B26AC16A7B";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 14 8 13.9 15 8.5 21 5 60 5 75 9.4 90 14
		 109 14;
	setAttr -s 8 ".kit[1:7]"  18 18 3 3 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 18 3 3 18 3 3;
createNode animCurveTA -n "rightShoulder_rotateY";
	rename -uid "0C3234DA-1D49-0C16-67E3-028B2F32C638";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 -18 8 -18.3 15 -30.4 21 -37 59 -37 70 -32.1
		 82 -21.4 90 -18 109 -18;
	setAttr -s 9 ".kit[1:8]"  18 18 3 3 18 18 3 3;
	setAttr -s 9 ".kot[1:8]"  18 18 3 3 18 18 3 3;
createNode animCurveTA -n "rightShoulder_rotateZ";
	rename -uid "51863757-674D-01EC-36B1-9D830B367266";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 8 8 8.2 16 17.8 21 21 59 21 74 14.900000000000002
		 90 8 109 8;
	setAttr -s 8 ".kit[1:7]"  18 18 3 3 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 18 3 3 18 3 3;
createNode animCurveTA -n "rightElbow_rotateY";
	rename -uid "4D8EF16A-584A-0172-C14A-D69505B8AF45";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 -50 8 -50.300000000000004 15 -61.900000000000006
		 21 -68 59 -68 74 -59.7 90 -50 109 -50;
	setAttr -s 8 ".kit[1:7]"  18 18 3 3 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 18 3 3 18 3 3;
createNode animCurveTA -n "rightElbow_rotateZ";
	rename -uid "B018D9AE-1644-D453-441F-4F8C4EE4A167";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 8 0.15 15 7.1 21 11 60 11 77 4.6000000000000005
		 90 0 109 0;
	setAttr -s 8 ".kit[1:7]"  18 18 3 3 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 18 3 3 18 3 3;
createNode animCurveTA -n "rightWrist_rotateX";
	rename -uid "3ADE8F9F-2841-DB64-BCBF-A89BB7A857DB";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 13 13 13 25 12.8 45 13.4 69 13 109 13;
	setAttr -s 6 ".kit[2:5]"  18 18 3 3;
	setAttr -s 6 ".kot[2:5]"  18 18 3 3;
createNode animCurveTA -n "rightWrist_rotateY";
	rename -uid "E42BEF68-CE4C-5876-E8F9-BC8B3D5BFCC8";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 5 ".ktv[0:4]"  1 23 18 22.7 29 22.900000000000002 37 23
		 109 23;
	setAttr -s 5 ".kit[1:4]"  18 18 3 3;
	setAttr -s 5 ".kot[1:4]"  18 18 3 3;
createNode animCurveTA -n "leftHip_rotateX";
	rename -uid "025432AE-2F4B-FCC4-910D-D2A6595C012D";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 -4 14 -5.5 27 -7 51 -7 67 -4.6000000000000005
		 89 -4.9 109 -4;
	setAttr -s 7 ".kit[1:6]"  18 3 3 18 18 3;
	setAttr -s 7 ".kot[1:6]"  18 3 3 18 18 3;
createNode animCurveTA -n "leftHip_rotateZ";
	rename -uid "049145FD-484A-F5AA-6957-DDB9813CCEE3";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 -6.0000000000000009 13 -11 27 -13 49 -13
		 65 -9.1 78 -12.000000000000002 100 -6.0000000000000009 109 -6.0000000000000009;
	setAttr -s 8 ".kit[1:7]"  18 3 3 18 18 3 3;
	setAttr -s 8 ".kot[1:7]"  18 3 3 18 18 3 3;
createNode animCurveTA -n "leftHip_rotateY";
	rename -uid "9EC16C2E-9C43-DE2E-AE9C-C5A6F616269C";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 -10 7 -26 13 -74 17 -65 24 -83 33 -112.5
		 41 -118.00000000000001 48 -117.4 58 -107 66 -86 75 -69 89 -46 102 -14.999999999999998
		 109 -10;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
createNode animCurveTA -n "leftKnee_rotateY";
	rename -uid "986E200F-DF42-6780-3ECE-05B9DECE60AE";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 14.999999999999998 9 54 13 102 17 78 22 89
		 32 132 40 141 50 139 61 126 66 115 73 104 87 81 99 31 109 14.999999999999998;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
createNode animCurveTA -n "leftAnkle_rotateY";
	rename -uid "FE607B5B-5C46-31F1-8BCA-1BA83D2772E7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 -5 8 -25 13 -27 19 -8 32 13 43 14 52 13
		 59 -8 65 -27 77 -35 95 -16 109 -5;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTA -n "rightHip_rotateX";
	rename -uid "6F5A33C0-5E47-79C6-702A-1A8BBB2065F4";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 4 14 6.0000000000000009 30 7 57 7 72 3.5
		 89 5 109 4;
	setAttr -s 7 ".kit[1:6]"  18 3 3 18 18 3;
	setAttr -s 7 ".kot[1:6]"  18 3 3 18 18 3;
createNode animCurveTA -n "rightHip_rotateZ";
	rename -uid "27DC03C6-A44B-142B-738A-44B8E7079EAD";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 6.0000000000000009 14 10 33 13 54 13 72 12.000000000000002
		 97 7.2 109 6.0000000000000009;
	setAttr -s 7 ".kit[1:6]"  18 3 3 18 18 3;
	setAttr -s 7 ".kot[1:6]"  18 3 3 18 18 3;
createNode animCurveTA -n "rightHip_rotateY";
	rename -uid "82D32D08-E448-4221-29E6-4295A46BD5BA";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 -10 7 -18 13 -54 18 -20 22 -8 26 -21 35 -83
		 41 -101.5 55 -99 63 -83 73 -63 85 -59.999999999999993 99 -20 109 -10;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
createNode animCurveTA -n "rightKnee_rotateY";
	rename -uid "9CE9932C-D74D-2DED-8F8F-F69229BA9755";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 14.999999999999998 8 51 13 99 18 63 22 29.000000000000004
		 28 66 36 132 44 137 57 134 66 127.00000000000001 74 113 86 92 100 28 109 14.999999999999998;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
createNode animCurveTA -n "rightAnkle_rotateY";
	rename -uid "49D7A7A7-4D44-A684-ACE1-8D9103DD72FE";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 -5 11 -12.000000000000002 15 14.999999999999998
		 20 31 27 23 37 4 56 4 64 -1 71 -24.000000000000004 80 -39 97 -16 109 -5;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 3 3 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 3 3 18 
		18 18 18 3;
createNode animCurveTU -n "NellGroundRoll_kneePlane";
	rename -uid "3AFE2786-2848-7E71-EA16-C2B58C0B1B9D";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 31 0 49 1 65 1 81 0 109 0;
createNode animCurveTU -n "NellGroundRoll_gather";
	rename -uid "B96158AD-D44F-8138-5C95-1AA4725C88F1";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 5 ".ktv[0:4]"  1 0 13.75 1 40.85 1 61.15 0 109 0;
createNode animCurveTU -n "NellGroundRoll_recover";
	rename -uid "C11E59A4-614F-624C-7713-19B5758D3A3D";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 46.25 0 56.75 1 66.55 1 105.35 0 109 0;
createNode animCurveTU -n "NellGroundRoll_reach";
	rename -uid "42E531B8-EC4D-E486-56C1-BA931BB20CA3";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 3.7 0 19.36 1 47.33 1 75.3 0 109 0;
createNode animCurveTU -n "NellGroundRoll_lead";
	rename -uid "B764F1DC-9743-A556-DFD2-E691C439F5C3";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 10.4 0 65.15 1 109 1;
createNode animCurveTU -n "NellGroundRoll_trail";
	rename -uid "EF6288BC-644A-AE13-3380-13BF3EA189DF";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 16.45 0 72.93 1 109 1;
createNode animCurveTU -n "NellGroundRoll_reopen";
	rename -uid "64500CB3-C64C-2586-87E2-BD931A58BA89";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 58.13 0 71.2 1 75.95 1 101.44 0 109 0;
createNode animCurveTU -n "NellGroundRoll_lift";
	rename -uid "FF7DC3C5-EB4D-8D59-FA00-4CBA92A9147E";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 13.2 0 22.17 1 23.14 1 35.13 0 109 0;
createNode animCurveTU -n "NellGroundRoll_firstTouch";
	rename -uid "983639BC-3449-6FDE-EEEB-19805D44DED2";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 16.45 0 30.05 1 109 1;
createNode animCurveTU -n "NellGroundRoll_stop";
	rename -uid "AC1CF126-3148-E820-D384-4485A1CEE06E";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 65.15 0 81.46 1 109 1;
createNode animCurveTU -n "NellGroundRoll_bed";
	rename -uid "DBA8296D-E945-5EBB-80B9-F4AF98D37611";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 24.87 0 35.99 1 48.95 1 70.34 0 109 0;
createNode animCurveTU -n "NellGroundRoll_leadLeg";
	rename -uid "FFBC3322-B345-CE8E-5DA4-3F8D3A039133";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 15.26 0 33.94 1 46.9 1 61.7 0 109 0;
createNode animCurveTU -n "NellGroundRoll_trailLeg";
	rename -uid "85DA42ED-674D-F7A6-B523-4FB1089E7EBF";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 23.46 0 36.86 1 50.68 1 68.61 0 109 0;
createNode animCurveTU -n "NellGroundRoll_inTransit";
	rename -uid "D5A3A901-5F44-15EF-6741-42A0D487FA43";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 3 ".ktv[0:2]"  1 0 21.95 1 109 1;
createNode animCurveTU -n "NellGroundRoll_forwardPalm";
	rename -uid "F9F7E44B-5243-4F20-358D-B3997D199930";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 6.62 0 18.82 1 28 1 36.64 0 109 0;
createNode animCurveTU -n "NellGroundRoll_reversePalm";
	rename -uid "8465B48C-D043-73E1-7D1B-A488C70ED2A2";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 36.42 0 50.79 1 60.4 1 75.3 0 109 0;
createNode animCurveTU -n "NellGroundRoll_closeKnee";
	rename -uid "1B701BEA-3D4E-ADA7-B922-339170F8EFFE";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 20.01 0 33.29 1 56.3 1 74.76 0 109 0;
createNode animCurveTU -n "NellGroundRoll_heel";
	rename -uid "D3EA7DE5-014A-CA8E-58C5-88B7899FD5CA";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 16.45 0 28.76 1 109 1;
createNode animCurveTU -n "NellGroundRoll_arrive";
	rename -uid "5CA2F50E-C94B-19D8-DD95-68A38314A1F7";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 56.08 0 66.88 1 75.41 1 89.13 0 109 0;
createNode animCurveTU -n "NellGroundRoll_openHip";
	rename -uid "B2CF4DB4-654C-C6BA-6556-EBA85862A505";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 18.82 0 24.76 1 27.78 1 34.37 0 109 0;
createNode animCurveTU -n "NellGroundRoll_catchHip";
	rename -uid "D8386E42-DE46-E266-D6FA-7A861BB7C037";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 57.48 0 70.55 1 109 1;
createNode animCurveTU -n "NellGroundRoll_bank";
	rename -uid "FBC0C389-1543-B0B2-492B-A1A575FA495C";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 19.36 0 32.43 1 37.18 1 49.92 0 109 0;
createNode animCurveTU -n "NellGroundRoll_armGuide";
	rename -uid "809B0841-5D4D-0475-2698-1E986E460AC2";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 6 ".ktv[0:5]"  1 0 24.76 0 30.7 1 37.83 1 46.36 0 109 0;
createNode animCurveTU -n "NellGroundRoll_yieldArm";
	rename -uid "2A0353CA-E54A-B6BB-7A56-A2A29B5D5F22";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 29.73 0 41.5 1 109 1;
createNode animCurveTU -n "NellGroundRoll_spine0";
	rename -uid "93956E2E-3645-BF66-A067-C0A4C7E23D85";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 2.94 0 18.17 0.465 109 0.465;
createNode animCurveTU -n "NellGroundRoll_spine1";
	rename -uid "5C452C2C-6044-B4C1-6F29-EFAC7825B663";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 20.44 0 35.67 0.535 109 0.535;
createNode animCurveTU -n "NellGroundRoll_spine2";
	rename -uid "596BB22E-684B-EF10-4477-C997A5CDC0CE";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 54.03 0 71.31 -0.44 109 -0.44;
createNode animCurveTU -n "NellGroundRoll_spine3";
	rename -uid "312AEC1B-2647-2B2F-3A63-E9807AF07606";
	setAttr ".tan" 3;
	setAttr ".wgt" no;
	setAttr -s 4 ".ktv[0:3]"  1 0 73.47 0 105.33 -0.56 109 -0.56;
createNode plusMinusAverage -n "spinalCompression";
	rename -uid "B2E128DE-DB43-32E1-5874-52B7240554C1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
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
	setAttr -s 2 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 6 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderingList1;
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
connectAttr "travel_translateX.o" "travel.tx";
connectAttr "collect_translateZ.o" "collect.tz";
connectAttr "wheel_rotateY.o" "wheel.ry";
connectAttr "wheel_rotateX.o" "wheel.rx";
connectAttr "hipCentre_rotateX.o" "hipCentre.rx";
connectAttr "hipCentre_rotateZ.o" "hipCentre.rz";
connectAttr "hipCentre_rotateY.o" "hipCentre.ry";
connectAttr "waist_rotateY.o" "waist.ry";
connectAttr "waist_rotateX.o" "waist.rx";
connectAttr "lumbar_rotateY.o" "lumbar.ry";
connectAttr "lumbar_rotateX.o" "lumbar.rx";
connectAttr "ribs_rotateY.o" "ribs.ry";
connectAttr "ribs_rotateX.o" "ribs.rx";
connectAttr "ribs_rotateZ.o" "ribs.rz";
connectAttr "neck_rotateX.o" "neck.rx";
connectAttr "neck_rotateY.o" "neck.ry";
connectAttr "neck_rotateZ.o" "neck.rz";
connectAttr "head_rotateX.o" "head.rx";
connectAttr "head_rotateY.o" "head.ry";
connectAttr "head_rotateZ.o" "head.rz";
connectAttr "leftShoulder_rotateX.o" "leftShoulder.rx";
connectAttr "leftShoulder_rotateY.o" "leftShoulder.ry";
connectAttr "leftShoulder_rotateZ.o" "leftShoulder.rz";
connectAttr "leftElbow_rotateY.o" "leftElbow.ry";
connectAttr "leftElbow_rotateZ.o" "leftElbow.rz";
connectAttr "leftWrist_rotateX.o" "leftWrist.rx";
connectAttr "leftWrist_rotateY.o" "leftWrist.ry";
connectAttr "rightShoulder_rotateX.o" "rightShoulder.rx";
connectAttr "rightShoulder_rotateY.o" "rightShoulder.ry";
connectAttr "rightShoulder_rotateZ.o" "rightShoulder.rz";
connectAttr "rightElbow_rotateY.o" "rightElbow.ry";
connectAttr "rightElbow_rotateZ.o" "rightElbow.rz";
connectAttr "rightWrist_rotateX.o" "rightWrist.rx";
connectAttr "rightWrist_rotateY.o" "rightWrist.ry";
connectAttr "leftHip_rotateX.o" "leftHip.rx";
connectAttr "leftHip_rotateZ.o" "leftHip.rz";
connectAttr "leftHip_rotateY.o" "leftHip.ry";
connectAttr "leftKnee_rotateY.o" "leftKnee.ry";
connectAttr "leftAnkle_rotateY.o" "leftAnkle.ry";
connectAttr "rightHip_rotateX.o" "rightHip.rx";
connectAttr "rightHip_rotateZ.o" "rightHip.rz";
connectAttr "rightHip_rotateY.o" "rightHip.ry";
connectAttr "rightKnee_rotateY.o" "rightKnee.ry";
connectAttr "rightAnkle_rotateY.o" "rightAnkle.ry";
connectAttr "NellGroundRoll_kneePlane.o" "NellGroundRoll.kneePlane";
connectAttr "NellGroundRoll_gather.o" "NellGroundRoll.gather";
connectAttr "NellGroundRoll_recover.o" "NellGroundRoll.recover";
connectAttr "NellGroundRoll_reach.o" "NellGroundRoll.reach";
connectAttr "NellGroundRoll_lead.o" "NellGroundRoll.lead";
connectAttr "NellGroundRoll_trail.o" "NellGroundRoll.trail";
connectAttr "NellGroundRoll_reopen.o" "NellGroundRoll.reopen";
connectAttr "NellGroundRoll_lift.o" "NellGroundRoll.lift";
connectAttr "NellGroundRoll_firstTouch.o" "NellGroundRoll.firstTouch";
connectAttr "NellGroundRoll_stop.o" "NellGroundRoll.stop";
connectAttr "NellGroundRoll_bed.o" "NellGroundRoll.bed";
connectAttr "NellGroundRoll_leadLeg.o" "NellGroundRoll.leadLeg";
connectAttr "NellGroundRoll_trailLeg.o" "NellGroundRoll.trailLeg";
connectAttr "NellGroundRoll_inTransit.o" "NellGroundRoll.inTransit";
connectAttr "NellGroundRoll_forwardPalm.o" "NellGroundRoll.forwardPalm";
connectAttr "NellGroundRoll_reversePalm.o" "NellGroundRoll.reversePalm";
connectAttr "NellGroundRoll_closeKnee.o" "NellGroundRoll.closeKnee";
connectAttr "NellGroundRoll_heel.o" "NellGroundRoll.heel";
connectAttr "NellGroundRoll_arrive.o" "NellGroundRoll.arrive";
connectAttr "NellGroundRoll_openHip.o" "NellGroundRoll.openHip";
connectAttr "NellGroundRoll_catchHip.o" "NellGroundRoll.catchHip";
connectAttr "NellGroundRoll_bank.o" "NellGroundRoll.bank";
connectAttr "NellGroundRoll_armGuide.o" "NellGroundRoll.armGuide";
connectAttr "NellGroundRoll_yieldArm.o" "NellGroundRoll.yieldArm";
connectAttr "NellGroundRoll_spine0.o" "NellGroundRoll.spine0";
connectAttr "NellGroundRoll_spine1.o" "NellGroundRoll.spine1";
connectAttr "NellGroundRoll_spine2.o" "NellGroundRoll.spine2";
connectAttr "NellGroundRoll_spine3.o" "NellGroundRoll.spine3";
connectAttr "spinalCompression.o1" "NellGroundRoll.fold";
connectAttr "NellGroundRoll.spine0" "spinalCompression.i1[0]";
connectAttr "NellGroundRoll.spine1" "spinalCompression.i1[1]";
connectAttr "NellGroundRoll.spine2" "spinalCompression.i1[2]";
connectAttr "NellGroundRoll.spine3" "spinalCompression.i1[3]";
// End of NellGroundRoll.ma
