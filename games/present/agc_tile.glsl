uint agcTile(uint x,uint y)
{
    uint block=(y/128u)*30u+x/128u;
    return (block<<14) ^ (x&3u) ^ ((y&7u)<<2) ^ ((x&28u)<<3) ^
           ((y&120u)<<3) ^ ((x&32u)<<4) ^ ((x&64u)<<2) ^
           ((y&8u)<<7) ^ ((x&80u)<<7) ^ ((y&64u)<<6);
}
