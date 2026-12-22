// ST 2084 full-range RGB, BT.2020 primaries. One graph unit = 80 cd/m2.
const float m1=2610.0/16384.0, m2=2523.0/32.0;
const float c1=3424.0/4096.0, c2=2413.0/128.0, c3=2392.0/128.0;
vec3 decodePQ(uint word)
{
    vec3 code=vec3(uvec3(word>>20,word>>10,word)&1023u)/1023.0;
    vec3 p=pow(code,vec3(1.0/m2));
    return 125.0*pow(max(p-c1,vec3(0))/(c2-c3*p),vec3(1.0/m1));
}
uint encodePQ(vec3 linear80)
{
    vec3 p=pow(clamp(linear80/125.0,0.0,1.0),vec3(m1));
    uvec3 code=uvec3(round(1023.0*pow((c1+c2*p)/(1.0+c3*p),vec3(m2))));
    return 0xc0000000u|(code.r<<20)|(code.g<<10)|code.b;
}
