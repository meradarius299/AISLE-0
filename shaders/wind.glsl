uniform vec2 wind;
// Large branches sway together. The smaller ripples affect only the crown.
vec3 sway(vec3 world,float height,int kind) {
    float t=wind.x;
    float canopy=kind==1?smoothstep(.66,3.8,height):.32*smoothstep(.035,.65,height);
    float gust=sin(1.59*t-.49*world.x-.28*world.z)+.49*sin(2.4*t-.39*world.z);
    float flutter=sin(5.3*t+dot(world,vec3(3.9,3.1,-2.53)));
    return wind.y*canopy*vec3(.065+.11*gust+.022*flutter,.017*flutter,.054*gust-.024*flutter);
}
