// Linear Rec.709 to BT.2020, 80 cd/m2 per FP16 unit.
vec3 scene68(vec3 rgb) {
    vec3 wide=mat3(.627404,.069097,.016392,
                   .329283,.919540,.088013,
                   .043313,.011363,.895595)*max(rgb,vec3(0));
    return min(wide*(203.0/80.0),vec3(1000.0/80.0));
}
