// Sew raised details directly onto the front panel. Use the same UVs
// and positions as the base triangles, including the individual's scale.
static void DressFront(AActor* Owner,USceneComponent* Parent,FContender& Actor,
                       const FWardSurface& Panel,int Stride,double Scale)
{
    FWardSurface Trim;
    const int Rows=Panel.Vertices.Num()/Stride;
    auto Sew=[&](double A,double B,double Start,double End,double Half,double Height,int Steps,int Across){
        const int Base=Trim.Vertices.Num();
        for(int J=0;J<=Steps;++J){
            const double T=double(J)/Steps;
            const double Y=FMath::Lerp(Start,End,T);
            const double U=FMath::Lerp(A,B,T);
            const double VCoord=(Y+.5)/1254.;
            int Row=0;
            while(Row<Rows-2&&Panel.UV[(Row+1)*Stride].Y<VCoord)++Row;
            const int Top=Row*Stride;
            const double D=(VCoord-Panel.UV[Top].Y)/(Panel.UV[Top+Stride].Y-Panel.UV[Top].Y);
            for(int I=0;I<=Across;++I){
                const double X=1.-2.*I/Across;
                const double Sample=(U+Half*X)/1254.;
                auto At=[&](int First){
                    int K=First;
                    while(K<First+Stride-2&&Panel.UV[K+1].X>Sample)++K;
                    const double F=FMath::Clamp((Sample-Panel.UV[K].X)/(Panel.UV[K+1].X-Panel.UV[K].X),0.,1.);
                    return FMath::Lerp(Panel.Vertices[K],Panel.Vertices[K+1],F);
                };
                const bool Round=End-Start<=24.;
                const double Edge=Round?1.-FMath::SmoothStep(.08,1.,X*X+FMath::Square(2.*T-1.)):FMath::SmoothStep(0.,.27,1.-FMath::Abs(X))
                    *FMath::SmoothStep(0.,.12,FMath::Min(T,1.-T));
                const double Raise=(Round?.06:.35)+Height*Edge*(1.-.14*X*X);
                Trim.Vertices.Add(FMath::Lerp(At(Top),At(Top+Stride),D)+V(Raise*Scale,0,0));
                Trim.UV.Add({Sample,VCoord});
                const float Shade=Round?1.f:.94f+.06f*Edge;
                Trim.Tint.Add(FLinearColor(Shade,Shade,Shade,1.f));
                if(J&&I){
                    const int P=Trim.Vertices.Num()-1,W=Across+1;
                    Trim.Indices.Append({P-W-1,P-W,P-1,P-1,P-W,P});
                }
            }
        }
        const int Width=Across+1;
        for(int J=0;J<=Steps;++J)for(int I=0;I<=Across;++I){
            const int P=Base+J*Width+I;
            V Down=Trim.Vertices[J==Steps?P:P+Width]-Trim.Vertices[J==0?P:P-Width];
            V Right=Trim.Vertices[I==Across?P:P+1]-Trim.Vertices[I==0?P:P-1];
            Trim.Normals.Add(V::CrossProduct(Down,Right).GetSafeNormal());
        }
        ++Actor.TrimPieces;
    };
    if(Actor.Job==0){
        Sew(293,345,233,288,5,3,15,6);
        Sew(394,350,233,288,5,3,15,6);
        for(double Y:{299.,370.,442.,512.,585.})Sew(350,350,Y-6,Y+6,6,2.6,8,8);
    }else if(Actor.Job==1){
        Sew(306,347,224,270,6,3,12,6);
        Sew(383,349,224,270,6,3,12,6);
        Sew(391,394,287,317,6,3,9,6);
        Sew(396,397,317,371,22,4,14,12);
    }else{
        Sew(326,326,241,525,17,4,60,12);
        Sew(400,400,357,419,16,5,16,10);
        Sew(421,421,296,320,11,5,10,10);
        Sew(252,242,228,270,4,2.8,14,6);
        Sew(400,415,228,295,4,2.8,19,6);
        for(double Y:{406.,487.,575.})Sew(286,286,Y-6,Y+6,6,2.5,8,8);
    }
    Actor.Trim=Trim.Finish(Owner,Parent,Actor.Job,Actor.SkinDetail,Scale);
}
