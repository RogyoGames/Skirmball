// Study-specific upright aisles. Both doors retain the sport court's world transform.
constexpr FLockerPlan aisle(float side) {
    return {6,13,6, {{1.55f,-1},{1.55f,0},{2.5f,.5f},{2.8f,1},{2.8f,5},{2.8f,11.8f},{2.4f,12.4f},
        {-2.4f,12.4f},{-2.8f,11.8f},{-2.8f,5},{-2.8f,1},{-2.5f,.5f},{-1.55f,0},{-1.55f,-1}},
        {{side*1.6f,2.2f},{side*1.6f,4.9f},{side*1.6f,7.6f},{side*1.6f,10.3f}},4};
}
constexpr FLockerPlan LockerPlans[]={aisle(-1),aisle(1),aisle(-1),aisle(1)};
