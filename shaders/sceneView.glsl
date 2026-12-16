// SceneView::Mode. Positions and normals are in camera space.
uniform int sceneView;
uniform bool texturesOff;
const int WIRE=1, FLAT_FACES=2, SMOOTH_FACES=3, POINTS=4, NORMALS=5;

vec4 inspectSurface(vec3 eyePos,vec3 vertexNormal) {
    float depth=max(0.,-eyePos.z);
    vec3 background=vec3(.007,.013,.022);
    if(sceneView==WIRE || sceneView==POINTS) {
        vec3 ink=sceneView==WIRE ? vec3(.19,.89,.82) : vec3(1.,.57,.14);
        return vec4(mix(background,ink,1./(1.+.014*depth*depth)),1.);
    }

    // Derivatives produce one plane normal per rasterized triangle.
    // The smooth pass keeps authored hard edges and interpolates elsewhere.
    vec3 face=cross(dFdx(eyePos),dFdy(eyePos));
    vec3 n=gl_FrontFacing ? vertexNormal : -vertexNormal;
    if(sceneView==FLAT_FACES || dot(n,n)<1.e-12) n=face;
    n=dot(n,n)>1.e-20 ? normalize(n) : vec3(0.,0.,1.);
    if(sceneView==NORMALS) return vec4(.5+.5*n,1.);

    vec3 light=normalize(vec3(-.48,.76,.58));
    float diffuse=max(dot(n,light),0.);
    float highlight=pow(max(dot(n,normalize(light+vec3(0.,0.,1.))),0.),28.);
    vec3 clay=vec3(.58,.68,.77)*(.16+.76*diffuse)+.26*highlight;
    return vec4(mix(background,clay,1./(1.+.019*depth)),1.);
}
