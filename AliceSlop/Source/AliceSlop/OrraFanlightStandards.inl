// West arcade processional drops. The scene's canopy component is reserved
// for hanging fabric in both levels. Pins stay fixed at the lintel. Wind
// moves the lower hem in the same world field as the skirt and groom.
if(OrraFanlight::Wind()>0 || PallMesh->GetNumSections()==0)
{
    FGeo Drops;
    for(int Wing:{-1,1})
    {
        const FVector Out(-Wing,0,0);
        for(double Bay:{-1214.,-729.,243.,1214.})
        {
            const FVector Pin(670+Wing*1710,Bay,630);
            const FVector Air=S.Breeze(Pin-FVector(0,0,158));
            const double Gust=(Air|Out)*.055;
            auto Point=[&](double U,double V)
            {
                const double Pleat=FMath::Cos(U*6*UE_DOUBLE_PI+.7*V*V);
                const double Fold=V*V*Gust*FMath::Sin(Time*1.94+U-3.7*V+Bay*.01);
                const double Fringe=FMath::Max(0.,(V-.76)/.24);
                const double Height=312*V+Fringe*(11.-34.*FMath::Abs(U));
                return Pin+Out*(11.+5.3*Pleat+Fold)+FVector(0,77*U+V*V*Air.Y*.062,-Height);
            };
            for(int Row=0;Row<38;++Row)for(int Col=0;Col<24;++Col)
            {
                const double U=Col/24.-.5, V=Row/38.;
                const double DU=1./24., DV=1./38.;
                const double R=FMath::Abs(U+DU*.5);
                const bool Trim=Col==1 || Col==22 || Row==36 || Row==3 ||
                    (Row>7 && Row<25 && FMath::Abs(R+.95*FMath::Abs(V-.414)-.194)<.024);
                const FLinearColor Dye=Trim?FLinearColor(.38,.187,.052,0):
                    (Bay>0?FLinearColor(.032,.096,.097,0):FLinearColor(.17,.020,.035,0));
                Drops.Face(Point(U,V),Point(U,V+DV),Point(U+DU,V+DV),Point(U+DU,V),Dye);
            }
        }
    }
    if(PallMesh->GetNumSections()==0)Drops.Apply(PallMesh);
    else PallMesh->UpdateMeshSection(0,Drops.P,Drops.N,{},Drops.C,{});
}
