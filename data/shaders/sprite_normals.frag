// draws a sprite's normal map into the normal buffer. The map holds normals for the sprite as drawn unturned
// (R = x right, G = y up, B = towards the camera); turning or mirroring the sprite turns its surface with it, so the
// normals are turned and mirrored the same way here. The sprite's alpha is kept, so a fading sprite fades its normals.
#if __VERSION__ >= 300
uniform sampler2D u_texture;
uniform vec2 u_mirror;     // -1 on an axis the sprite is mirrored on, else 1
uniform vec2 u_rotation;   // cos and sin of the sprite's turn, clockwise on screen

in vec4 sf_v_color;
in vec2 sf_v_texCoord;

layout(location = 0) out vec4 sf_fragColor;

void main()
{
   vec4 texel = texture(u_texture, sf_v_texCoord);
   vec3 n = (texel.rgb * 2.0 - 1.0) * vec3(u_mirror, 1.0);
   // a clockwise turn on screen is a counter-clockwise one in the map's y-up space
   vec2 turned = vec2(n.x * u_rotation.x + n.y * u_rotation.y, -n.x * u_rotation.y + n.y * u_rotation.x);
   sf_fragColor = vec4(vec3(turned, n.z) * 0.5 + 0.5, texel.a * sf_v_color.a);
}
#else
uniform sampler2D u_texture;
uniform vec2 u_mirror;
uniform vec2 u_rotation;

void main()
{
   vec4 texel = texture2D(u_texture, gl_TexCoord[0].xy);
   vec3 n = (texel.rgb * 2.0 - 1.0) * vec3(u_mirror, 1.0);
   vec2 turned = vec2(n.x * u_rotation.x + n.y * u_rotation.y, -n.x * u_rotation.y + n.y * u_rotation.x);
   gl_FragColor = vec4(vec3(turned, n.z) * 0.5 + 0.5, texel.a * gl_Color.a);
}
#endif
