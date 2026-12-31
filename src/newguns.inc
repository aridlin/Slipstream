// Each attachment uses the same keyed receiver as its inventory miniature.
if (kind == ArcCaster) {
    length=.414f;
    for(float side : {-1.f,1.f}) {
        Frame bus=gun.shifted(.064f*side,.026f,.0f);
        loft<10>(bus,{{.117f,.029f,.034f,black},{.164f,.042f,.044f,rubber},
            {.242f,.03f,.032f,web},{.31f,.021f,.023f,tape},{.392f,.014f,.016f,rust},
            {.414f,.009f,.01f,light},{.415f,0,0,black}});
        for(int i=0;i<6;++i) {
            float a=.19f+.028f*i, r=.051f-.004f*i;
            loft<12>(bus,{{a,r*.63f,r*.63f,black},{a+.004f,r,r,cloth},
                {a+.012f,r,r,shotFX>.04f?light:flare},{a+.016f,r*.65f,r*.65f,black}});
        }
        rib(bus.shifted(side*.024f,.023f,0),.006f,.009f,.114f,.218f,tape);
    }
    rib(gun,.012f,.02f,.15f,.28f,light);
} else if (kind == Harpoon) {
    length=.584f;
    Frame winch{gun.at(0,-.045f,.177f),gun.z,gun.y,-gun.x};
    loft<20>(winch,{{-.095f,0,0,black},{-.094f,.069f,.069f,rubber},{-.08f,.082f,.082f,tape},
        {-.069f,.081f,.081f,web},{-.065f,.052f,.052f,black},{.065f,.052f,.052f,rubber},
        {.069f,.081f,.081f,rust},{.08f,.082f,.082f,tape},{.094f,.069f,.069f,web},{.095f,0,0,black}});
    for(int k=-5;k<=5;++k){
        float z=k*.011f;
        loft<16>(winch,{{z-.006f,.058f,.058f,black},{z,.063f,.063f,stripe},{z+.006f,.058f,.058f,web}});
    }
    for(float side : {-1.f,1.f}) {
        rib(gun.shifted(side*.034f,.046f,0),.011f,.023f,.126f,.436f,web);
        rib(gun.shifted(side*.034f,.068f,0),.008f,.004f,.17f,.406f,tape);
    }
    Frame spear=gun.shifted(0,.048f,-.175f*ease(shotFX/.16f));
    loft<8>(spear,{{.12f,.018f,.018f,web},{.477f,.016f,.016f,tape},{.505f,.041f,.045f,black},
        {.514f,.039f,.044f,flare},{.584f,0,0,stripe}});
    for(float side : {-1.f,1.f})
        quad(spear.at(0,0,.573f),spear.at(0,side*.075f,.454f),spear.at(0,side*.019f,.506f),spear.at(0,0,.51f),tape);
} else if(kind==Flak) {
    length=.346f;
    Frame bell=gun.shifted(0,0,-.036f*ease(shotFX/.16f));
    loft<18>(bell,{{.092f,.046f,.054f,black},{.146f,.081f,.089f,web},{.161f,.089f,.096f,flare},
        {.204f,.089f,.096f,rubber},{.224f,.069f,.076f,cloth},{.304f,.103f,.11f,rust},
        {.311f,.111f,.118f,tape},{.343f,.115f,.122f,black},{.346f,.093f,.1f,web},
        {.209f,.037f,.041f,black},{.208f,0,0,black}});
    for(int k=0;k<12;++k) {
        float a=k*tau/12;
        rib(bell.shifted(.086f*cosf(a),.093f*sinf(a),0),.011f,.01f,.174f,.3f,k%3?web:stripe);
    }
        } else
