// draws a sprite's normal map into the normal buffer. The map holds normals for the sprite as drawn unturned
// (R = x right, G = y up, B = towards the camera); turning or mirroring the sprite turns its surface with it, so the
// normals are turned and mirrored the same way here. The sprite's turn and mirroring come in the vertex color, which
// the engine sets for this pass only: R, G = cos and sin of the turn (clockwise on screen) mapped to 0..1, B = 0.25 when
// mirrored on x plus 0.5 when mirrored on y, A = the sprite's alpha, so a fading sprite fades its normals.
#if __VERSION__ >= 300
uniform sampler2D u_texture;

in vec4 sf_v_color;
in vec2 sf_v_texCoord;

layout(location = 0) out vec4 sf_fragColor;

vec4 turnedNormal(vec4 texel, vec4 transform)
{
   vec2 rotation = transform.rg * 2.0 - 1.0;
   float flags = floor(transform.b * 4.0 + 0.5);
   vec2 mirror = vec2(mod(flags, 2.0) > 0.5 ? -1.0 : 1.0, flags >= 2.0 ? -1.0 : 1.0);
   vec3 n = (texel.rgb * 2.0 - 1.0) * vec3(mirror, 1.0);
   // a clockwise turn on screen is a counter-clockwise one in the map's y-up space
   vec2 turned = vec2(n.x * rotation.x + n.y * rotation.y, -n.x * rotation.y + n.y * rotation.x);
   return vec4(vec3(turned, n.z) * 0.5 + 0.5, texel.a * transform.a);
}

void main()
{
   sf_fragColor = turnedNormal(texture(u_texture, sf_v_texCoord), sf_v_color);
}
#else
uniform sampler2D u_texture;

vec4 turnedNormal(vec4 texel, vec4 transform)
{
   vec2 rotation = transform.rg * 2.0 - 1.0;
   float flags = floor(transform.b * 4.0 + 0.5);
   vec2 mirror = vec2(mod(flags, 2.0) > 0.5 ? -1.0 : 1.0, flags >= 2.0 ? -1.0 : 1.0);
   vec3 n = (texel.rgb * 2.0 - 1.0) * vec3(mirror, 1.0);
   vec2 turned = vec2(n.x * rotation.x + n.y * rotation.y, -n.x * rotation.y + n.y * rotation.x);
   return vec4(vec3(turned, n.z) * 0.5 + 0.5, texel.a * transform.a);
}

void main()
{
   gl_FragColor = turnedNormal(texture2D(u_texture, gl_TexCoord[0].xy), gl_Color);
}
#endif
