// Five tapered chains with knuckle, middle and distal sections. Both
// endpoints are fitted to the wrist of the actual uniform and portrait.
static void MakeDigits(FWardSurface& Mesh,FContender::FArmSurface& Limb,
                       V Palm,double Scale,double Size,double SampleU,int Side)
{
    const int Rings=14,Edges=10;
    const double In=Side?1.:-1.;
    Limb.FirstDigit=Mesh.Vertices.Num();
    for(int Digit=0;Digit<5;++Digit){
        const bool Thumb=Digit==4;
        constexpr double X[]={-18.4,-6.4,6.6,19.2,17.};
        constexpr double Span[]={39.,48.,52.,47.,41.};
        constexpr double Radius[]={5.6,6.3,6.55,6.35,7.6};
        const double Length=Span[Digit];
        V Center[2];
        Center[0]=Center[1]=Palm+V(X[Digit],Thumb?In*4.:0.,Thumb?32.:7.)*(Scale*Size);
        for(int J=0;J<=Rings;++J){
            const double T=double(J)/Rings;
            V Axis[2];
            for(int Pose=0;Pose<2;++Pose){
                const double Fold=FMath::SmoothStep(.32,.48,T)+.65*FMath::SmoothStep(.64,.79,T);
                const double Angle=Thumb?.25+.21*Fold+Pose*.39:
                    .08+.095*Fold+Pose*(.47+.68*Fold);
                const double Sideways=Thumb?.76-.29*Fold-Pose*.62:.006*X[Digit]*(1.-.75*Pose);
                Axis[Pose]=V(Sideways,In*FMath::Sin(Angle),-FMath::Cos(Angle)).GetSafeNormal();
                if(J)Center[Pose]+=Axis[Pose]*(Scale*Size*Length/Rings);
            }
            const double Knuckle=1.+.08*FMath::Cos((T-.4)*17.);
            const double R0=Radius[Digit]*Knuckle*(1.-.24*T)*
                FMath::Sqrt(FMath::Max(.005,1.-FMath::Square(FMath::Max(0.,(T-.856)/.144))));
            const int Row=Mesh.Vertices.Num();
            for(int I=0;I<Edges;++I){
                const double A=2.*PI*I/Edges;
                const V Out=V(FMath::Cos(A),FMath::Sin(A)*.94,0);
                for(int Pose=0;Pose<2;++Pose){
                    const auto Orient=FQuat::FindBetweenNormals(V(0,0,-1),Axis[Pose]);
                    const V Radial=Orient.RotateVector(Out);
                    const V Normal=(Radial+Axis[Pose]*FMath::SmoothStep(.84,1.,T)*2.).GetSafeNormal();
                    const V Point=Center[Pose]+Radial*(Scale*Size*R0);
                    if(!Pose){
                        Mesh.Vertices.Add(Point);
                        Mesh.Normals.Add(Normal);
                        Mesh.UV.Add({(SampleU+Out.Y*5.+(Digit-2)*.58)/1254.,(637.+T*19.)/1254.});
                    }else{
                        Limb.Folded.Add(Point);
                        Limb.FoldNormals.Add(Normal);
                    }
                }
                if(J){
                    const int A0=Row+I,A1=Row+(I+1)%Edges;
                    Mesh.Indices.Append({A0-Edges,A1-Edges,A0,A0,A1-Edges,A1});
                }
            }
            if(J==Rings)for(int I=1;I<Edges-1;++I)Mesh.Indices.Append({Row,Row+I+1,Row+I});
        }
        Limb.Tips.Add(Mesh.Vertices.Num()-Edges);
    }
}
