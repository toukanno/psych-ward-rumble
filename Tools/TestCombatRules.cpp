#include "../Source/Ward/CombatRules.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main()
{
    using namespace WardCombat;
    assert(std::abs(FirstContact(-100,0,0,200,0,0,10)-.45)<1e-8);
    assert(FirstContact(-100,20,0,200,0,0,10)==2);
    assert(FirstContact(-100,0,0,-200,0,0,10)==2);
    assert(FirstContact(0,0,0,0,0,0,10)==0);
    assert(FirstContact(20,0,0,0,0,0,10)==2);
    assert(std::abs(FirstContact(-100,10,0,200,0,0,10)-.5)<1e-8);
    assert(FirstContact(-100,0,0,30,0,0,10)==2);
    assert(FirstContact(-50,0,0,200,0,0,10)<FirstContact(-100,0,0,200,0,0,10));
    for(int hidden=0;hidden<2;++hidden)for(int wait=0;wait<2;++wait)
        for(int safe=0;safe<2;++safe)for(int dash=0;dash<2;++dash)
            assert(Vulnerable(hidden,float(wait),float(safe),float(dash))==!(hidden||wait||safe||dash));
    assert(TargetCost(600,true,false,false,0,true)<TargetCost(100,false,false,false,0,true));
    assert(TargetCost(600,true,false,false,0,true)<TargetCost(100,true,true,false,0,true));
    assert(TargetCost(200,true,false,false,0,true)<TargetCost(100,true,false,false,1,true));
    assert(TargetCost(100,true,false,false,1,false)==TargetCost(100,true,false,false,0,false));
    assert(SpawnCost(500,250)>SpawnCost(600,0));
    for(int sign:{-1,1}){
        assert(LoungeBlocked(sign*440,0,0));
        assert(!LoungeBlocked(sign*200,0,29));
        assert(!LoungeBlocked(sign*440,200,29));
        assert(LoungeBlocked(sign*320,0,29));
    }
    std::cout<<"Combat rules: contact ordering, immunity, targeting, spawn, arena passed\n";
}
