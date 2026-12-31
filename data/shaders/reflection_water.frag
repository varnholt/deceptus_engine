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
uniform float u_time;
uniform float u_wave_px;         // how far waves push a row sideways, in art pixels
uniform float u_axis;            // the mirror line in texture coordinates
uniform float u_squash;          // how much the reflection is flattened
uniform float u_fade;            // the distance from the mirror line at which nothing is left, 0 for no fade
uniform vec4 u_ripples[48];      // position in art pixels, age in seconds, strength
uniform int u_ripple_count;

// adds up how far the rings push this pixel (xy) and how much light they catch (z)
vec3 ripple(vec2 pixel)
{
   vec3 result = vec3(0.0);
   for (int i = 0; i < 48; i++)
   {
      if (i >= u_ripple_count)
      {
         break;
      }

      // seen from the side, so the rings are flat
      vec2 offset = (pixel - floor(u_ripples[i].xy)) * vec2(1.0, 3.0);
      float distance_px = length(offset);
      float age = u_ripples[i].z;
      float strength = u_ripples[i].w;
      float radius = 2.0 + age * 32.0 * sqrt(strength);
      float ring = clamp(1.0 - abs(distance_px - radius) / 3.0, 0.0, 1.0);
      float power = ring * strength * clamp(1.0 - age / 0.7, 0.0, 1.0);
      result += vec3(offset / max(distance_px, 1.0) * power, (distance_px > radius) ? 0.0 : power);
   }
   return result;
}

void main()
{
   vec2 position = SCREEN_POSITION;
   vec2 pixel = floor(position * u_view_size_px);
   vec3 rings = ripple(pixel);

   // whole rows move by whole art pixels, so the reflection stays pixel art
   float wave = sin(pixel.y * 0.9 + u_time * 2.0) + 0.5 * sin(pixel.y * 0.37 - u_time * 1.3);
   vec2 shift_px = vec2(floor(wave * u_wave_px + 0.5), 0.0) + floor(rings.xy * vec2(4.0, 3.0) + 0.5);
   vec2 source = vec2(position.x, u_axis - (position.y - u_axis) * u_squash) + shift_px / u_view_size_px;

   // what is outside the screen cannot be mirrored
   if (source.x < 0.0 || source.x > 1.0 || source.y < 0.0 || source.y > 1.0)
   {
      discard;
   }

   // the characters stand in front of the water
   float uncovered = 1.0 - TEXTURE(u_characters, position).a;
   float alpha = TINT.a * uncovered;
   if (u_fade > 0.0)
   {
      alpha *= clamp(1.0 - abs(position.y - u_axis) / u_fade, 0.0, 1.0);
   }

   vec3 color = TEXTURE(u_texture, source).rgb * TINT.rgb;
   float glint = floor(clamp(rings.z, 0.0, 1.0) * 3.0 + 0.5) / 3.0 * 0.35 * uncovered;
   FRAG_COLOR = vec4(mix(color, vec3(0.75, 0.85, 1.0), glint), max(alpha, glint));
}
