// These angles are differential. The component carries the shoulder or
// thigh, then every weighted strip follows the elbow, knee or hem.
if(!Dead && !Statue)
{
    if(!E && !S.Yard && Part.Key==TEXT("head"))
    {
        LocalBend=FRotator(-R.Hair*.58f,-R.Swerve*.35f,.29f*R.Swerve+1.2f*FMath::Sin(Time*2.51f)).Quaternion();
        LocalTip=FRotator(-R.Hair*.51f+.6f*FMath::Sin(Time*3.4f),-.35f*R.Swerve,
            .27f*R.Swerve+2.3f*FMath::Sin(Time*2.51f-.76f)).Quaternion();
    }
    else if((E || !S.Yard) && Part.Key==TEXT("skirt"))
    {
        // Yard Nell uses the solved belt, actual legs and cloth dynamics.
        const float Weight=E && E->Kind==EKind::Vale?.38f:1.f;
        const float FabricBeat=E?Beat:float(R.StrideDrive.Size())*FMath::Sin(S.Gait-.48f);
        LocalBend=FRotator(-.39f*R.Hem*Weight,-.50f*R.Swerve,.61f*FabricBeat*Weight).Quaternion();
        LocalTip=FRotator(-.56f*R.Hem*Weight,-.35f*R.Swerve,(1.3f*FabricBeat+.14f*R.Swerve)*Weight).Quaternion();
    }
    else if(E && Part.Key.StartsWith(TEXT("arm")))
    {
        const float Stage=FMath::Clamp(T,0.f,1.f);
        const float Fold=S.Yard?CueLift-.43f*CuePose:Wind?FMath::SmoothStep(0.f,.74f,Stage):
            Swing?1-1.58f*FMath::SmoothStep(0.f,.49f,Stage):
            E->State==EAct::Recover?-.58f*(1-FMath::SmoothStep(0.f,.85f,Stage)):0;
        const float Draw=FMath::Sin(Time*1.72f+j);
        const bool Master=E->Kind==EKind::Vesper;
        const float Load=E->Kind==EKind::Vale?21:Master?12:E->Kind==EKind::Paper?30:19;
        const float Bend=Load*Fold+(Master?4:2)*Draw+F*Beat*11+Walk*7+(Guard && F>0?15:0);
        LocalBend=FRotator(Bend,F*Bend*.38f,-F*Bend*.13f).Quaternion();
        LocalTip=FRotator(-Bend*.56f+(Master?11:3)*FMath::Sin(Time*2.44f+F),-F*Bend*.18f,7*F*Fold).Quaternion();
    }
    else if(E && Part.Key.StartsWith(TEXT("leg")))
    {
        const float Fold=Walk*FMath::Max(0.f,F*FMath::Cos(R.Gait));
        LocalBend=FRotator(-Fold*23-(E->State==EAct::Stun?7.f:1.f),0,0).Quaternion();
        LocalTip=FRotator(Fold*12+F*Beat*13,0,0).Quaternion();
    }
}
else LocalBend=LocalTip=FQuat::Identity;
