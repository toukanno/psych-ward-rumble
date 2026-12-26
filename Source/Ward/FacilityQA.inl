// Isolated, original blockout rooms: never installed in the match or its collision map.
// All dimensions are cm. The preview is intentionally not a finished playable map.
void AWardHUD::DrawFacilityQA()
{
    constexpr int Scenes=8, Views=2, FramesPerCase=30;
    static int Frame=0;
    static AActor *Scene=nullptr;
    const int Case=Frame/FramesPerCase, Within=Frame%FramesPerCase;
    if(Case>=Scenes*Views)
    {
        FFileHelper::SaveStringToFile(TEXT("16\n"),*(FPaths::ProjectSavedDir()/TEXT("FacilityQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    const int Id=Case/Views, View=Case%Views;
    const V Origin(5000,0,0);
    Test=true; CaptureOff=true;
    auto Camera=Cam->GetCameraComponent();
    if(Within==0 && View==0)
    {
        if(Scene) Scene->Destroy();
        Scene=Root();
        Scene->SetActorLocation(Origin);
        const bool Outdoors=Id==5||Id==6;
        auto B=[&](V P,V Size,int C,int Shape=0,float Glow=0.f)
        {
            return Part(Scene,P,Size,C,Shape,Glow);
        };
        auto Light=[&](V P,int Color,float Power,float Radius)
        {
            auto L=NewObject<UPointLightComponent>(Scene);
            L->SetupAttachment(Scene->GetRootComponent());
            L->SetRelativeLocation(P);
            L->SetLightColor(Pig(Color));
            L->SetIntensity(Power);
            L->SetAttenuationRadius(Radius);
            L->SetSourceRadius(24);
            L->SetCastShadows(true);
            L->RegisterComponent();
        };
        auto Sign=[&](V P,const TCHAR *Text)
        {
            auto T=NewObject<UTextRenderComponent>(Scene);
            T->SetupAttachment(Scene->GetRootComponent());
            T->SetRelativeLocation(P);
            T->SetRelativeRotation(R(0,180,0));
            T->SetHorizontalAlignment(EHTA_Center);
            T->SetText(FText::FromString(Text));
            T->SetTextRenderColor(Pig(0x29454d).ToFColorSRGB());
            T->SetWorldSize(12);
            T->RegisterComponent();
        };
        const int Wall=0xe2e0d6, Trim=0x829b98, Wood=0xc5a584, Dark=0x33434a;
        B(V(0,0,-6),V(900,750,12),Outdoors?0x525b59:0xa5b1a8);
        if(!Outdoors)
        {
            B(V(335,0,150),V(14,550,300),Wall);
            B(V(0,275,150),V(670,14,300),Wall);
            B(V(0,-275,150),V(670,14,300),Wall);
            B(V(324,0,50),V(6,540,100),Trim);
            for(int Y:{-266,266}) B(V(0,Y,9),V(660,6,18),Dark);
            for(int Y:{-145,145})
            {
                B(V(0,Y,293),V(100,22,7),Snow,0,.85f);
                Light(V(0,Y,255),0xfff0dc,3600,700);
            }
        }
        auto Table=[&](V P,double W,double D,double H)
        {
            B(P+V(0,0,H),V(W,D,5),Wood);
            for(int X:{-1,1}) for(int Y:{-1,1})
                B(P+V(X*(W/2-8),Y*(D/2-8),H*.5),V(5,5,H),Steel);
        };
        auto Chair=[&](V P)
        {
            B(P+V(0,0,43),V(45,44,5),Trim);
            B(P+V(20,0,67),V(5,44,49),Trim);
            for(int X:{-16,16})for(int Y:{-16,16})
                B(P+V(X,Y,20),V(4,4,40),Steel);
        };
        if(Id==0 || Id==7)
        {
            Sign(V(326,0,248),TEXT("CONSULTATION"));
            Table(V(45,65,0),142,72,76);
            Chair(V(148,65,0)); Chair(V(-55,65,0));
            B(V(16,68,85),V(44,31,4),Snow);
            B(V(101,65,99),V(5,44,29),Dark);
            B(V(230,-145,54),V(172,73,16),Steel);
            B(V(230,-145,66),V(172,74,9),Snow);
            B(V(288,-145,76),V(43,55,13),Snow,1);
            for(int X:{163,297})for(int Y:{-174,-116})B(V(X,Y,24),V(5,5,48),Steel);
            B(V(276,190,88),V(83,82,176),Wood);
            for(int Z:{47,130})B(V(231,190,Z),V(4,22,5),Steel);
        }
        else if(Id==1)
        {
            Sign(V(326,0,248),TEXT("DINING"));
            for(int Y:{-133,133})
            {
                Table(V(55,Y,0),142,92,75);
                for(int X:{-48,158})for(int Offset:{-27,27})Chair(V(X,Y+Offset,0));
                for(int X:{25,85})B(V(X,Y,79),V(25,25,2),Snow,2);
            }
            B(V(278,0,48),V(85,410,96),Trim);
            B(V(278,0,97),V(90,416,6),Snow);
        }
        else if(Id==2)
        {
            Sign(V(326,0,248),TEXT("WASHROOM"));
            B(V(272,132,42),V(92,170,84),Trim);
            B(V(272,132,86),V(98,176,8),Snow);
            for(int Y:{85,179})
            {
                // Recess suggested by concentric basin rim and dark interior; not a boolean model.
                B(V(252,Y,90),V(52,57,8),0xcbd5d4,1);
                B(V(250,Y,94),V(39,43,3),0x91aaa9,1);
                B(V(285,Y,100),V(5,5,26),Steel,2);
                B(V(280,Y,112),V(15,5,5),Steel);
                B(V(325,Y,164),V(4,69,80),0x9eafb2);
            }
            B(V(250,-165,117),V(10,152,234),Wall); // separate privacy panel
            B(V(286,-90,66),V(36,47,68),Snow);
            B(V(256,-90,42),V(61,49,19),Snow,1);
            B(V(248,-90,50),V(40,34,6),0xa8bdbc,1);
            B(V(255,-90,18),V(30,31,37),Snow,2);
        }
        else if(Id==3)
        {
            Sign(V(326,0,264),TEXT("STAIRS"));
            constexpr int Steps=12;
            for(int I=0;I<Steps;++I)
            {
                double H=(I+1)*17.;
                B(V(-124+I*27,0,H*.5),V(28,140,H),Wall);
                B(V(-136+I*27,0,H+1),V(3,140,2),Dark);
                if(I%3==0||I==Steps-1)
                    for(int Y:{-76,76})B(V(-124+I*27,Y,H+45),V(4,4,90),Steel);
                // Connected rail segments; their ends overlap slightly to avoid visible seams.
                for(int Y:{-76,76})Part(Scene,V(-124+I*27,Y,H+90),V(34,5,5),Steel,0,0,nullptr,R(32,0,0));
            }
        }
        else if(Id==4)
        {
            Sign(V(326,0,270),TEXT("LIFT  03"));
            B(V(318,0,116),V(16,202,232),Steel);
            for(int Y:{-49,49})B(V(306,Y,115),V(5,96,224),0x919f9f);
            B(V(302,0,115),V(2,2,222),Dark);
            for(int Y:{-106,106})B(V(295,Y,117),V(16,13,234),Steel);
            B(V(292,144,119),V(10,18,42),Dark);
            B(V(285,144,128),V(3,8,8),Snow,2,.6f);
            B(V(285,144,111),V(3,8,8),0xa7b4b4,2);
            B(V(303,0,249),V(7,70,20),Dark);
            B(V(298,0,249),V(3,17,8),0xf9ba66,0,.9f);
        }
        else
        {
            const bool Night=Id==6;
            B(V(208,0,200),V(180,640,400),0xd4d1c5);
            B(V(102,0,65),V(5,124,130),Dark);
            for(int Z:{155,285})for(int Y:{-240,-120,0,120,240})
            {
                B(V(114,Y,Z),V(7,81,85),0x3e545e);
                B(V(108,Y,Z),V(3,70,73),Night?0xcaa96d:0x719eb7,0,Night?.4f:0.f);
                B(V(105,Y,Z),V(3,3,73),Dark);
                B(V(105,Y,Z),V(3,70,3),Dark);
            }
            B(V(78,0,140),V(65,170,9),Dark);
            B(V(-90,0,1),V(395,133,2),0xbcb8ad);
            for(int Y:{-210,210})
            {
                B(V(-220,Y,95),V(6,6,190),Steel,2);
                B(V(-220,Y,188),V(24,24,12),Snow,0,Night?.9f:0.f);
                if(Night)Light(V(-220,Y,173),0xffd297,1500,360);
                B(V(-76,Y,34),V(70,69,68),0x71866c,1);
            }
            Light(V(-190,-190,370),Night?0x829ad0:0xffebc7,Night?2000:7800,1000);
            Light(V(-170,220,310),Night?0x8ea3d4:0xd8efff,Night?1200:4200,900);
        }
        auto &Post=Camera->PostProcessSettings;
        // Dedicated QA-only depth-of-field comparison; not enabled in normal play.
        Post.bOverride_DepthOfFieldFocalDistance=true;
        Post.DepthOfFieldFocalDistance=0.f;
        Post.bOverride_DepthOfFieldFstop=Id==7;
        Post.DepthOfFieldFstop=2.8f;
    }
    const bool Outdoor=Id==5||Id==6;
    V Eye=Outdoor?(View?V(-505,-235,227):V(-510,35,180)):
                      (View?V(-290,-180,190):V(-300,40,155));
    V Target=Outdoor?V(118,0,185):V(140,0,100);
    if(Id==7)
        Camera->PostProcessSettings.DepthOfFieldFocalDistance=float(V::Dist(Eye,V(45,65,80)));
    Camera->SetFieldOfView(Outdoor?75.f:72.f);
    Cam->SetActorLocationAndRotation(Origin+Eye,(Target-Eye).Rotation());
    if(Within==FramesPerCase-4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Facility_M%d_V%d.png"),Id,View),false,false);
    ++Frame;
}
