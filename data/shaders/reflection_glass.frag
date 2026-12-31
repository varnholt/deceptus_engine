#if __VERSION__ >= 300
in vec2 sf_v_texCoord;
in vec4 sf_v_color;

layout(location = 0) out vec4 sf_fragColor;

#define SCREEN_POSITION sf_v_texCoord
#define TINT sf_v_color
#define FRAG_COLOR sf_fragColor
#define TEXTURE texture
#else
#define SCREEN_POSITION gl_TexCoord[0].xy
#define TINT gl_Color
#define FRAG_COLOR gl_FragColor
#define TEXTURE texture2D
#endif

uniform sampler2D u_texture;     // the lit picture
uniform sampler2D u_characters;  // the characters alone, in the same place as in the picture
uniform vec2 u_view_size_px;     // size of the screen in art pixels
uniform vec2 u_offset;           // how far the reflection is shifted, in texture coordinates
uniform float u_mirror;          // 1 for a mirror behind the characters, 0 for a pane in front of them
uniform float u_sheen;           // strength of the streaks of light

void main()
{
   vec2 position = SCREEN_POSITION;
   vec2 pixel = floor(position * u_view_size_px);
   vec2 source = position - u_offset;

   // what is outside the screen cannot be mirrored
   if (source.x < 0.0 || source.x > 1.0 || source.y < 0.0 || source.y > 1.0)
   {
      discard;
   }

   // a mirror has a faint surface of its own, and the characters stand out on it
   float reflected = mix(1.0, TEXTURE(u_characters, source).a, u_mirror);
   vec3 color = mix(vec3(0.16, 0.20, 0.30), TEXTURE(u_texture, source).rgb * TINT.rgb, reflected);

   float uncovered = 1.0 - u_mirror * TEXTURE(u_characters, position).a;
   float alpha = TINT.a * max(reflected, 0.45) * uncovered;

   // broad diagonal streaks, as light on glass
   float diagonal = pixel.x + pixel.y;
   float streak = step(mod(diagonal, 96.0), 14.0) + step(mod(diagonal + 70.0, 96.0), 4.0);
   float sheen = u_sheen * streak * uncovered;
   FRAG_COLOR = vec4(mix(color, vec3(0.75, 0.85, 1.0), sheen), max(alpha, sheen));
}
