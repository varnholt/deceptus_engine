#version 120

uniform sampler2D u_texture;    // the lit picture, sampled at the mirrored position
uniform sampler2D u_player;     // the player alone, in the same place as in the picture
uniform vec2 u_pixel;           // one art pixel in texture coordinates
uniform vec2 u_target_size_px;
uniform float u_time;
uniform float u_wave_px;        // how far waves push a row sideways, in art pixels
uniform float u_axis;           // the mirror line in texture coordinates
uniform float u_fade;           // the distance from the mirror line at which nothing is left, 0 for no fade
uniform float u_player_only;    // 1 when only the player is mirrored, as in a mirror behind the player
uniform float u_in_front;       // 1 when the surface covers the player
uniform float u_sheen;
uniform vec4 u_ripples[48];     // position in art pixels, age in seconds, strength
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
      float radius = 2.0 + age * 32.0 * sqrt(u_ripples[i].w);
      float ring = clamp(1.0 - abs(distance_px - radius) / 3.0, 0.0, 1.0);
      float power = ring * u_ripples[i].w * clamp(1.0 - age / 0.7, 0.0, 1.0);
      result += vec3(offset / max(distance_px, 1.0) * power, (distance_px > radius) ? 0.0 : power);
   }
   return result;
}

void main()
{
   vec2 position = vec2(gl_FragCoord.x, u_target_size_px.y - gl_FragCoord.y) / u_target_size_px;
   vec2 pixel = floor(position / u_pixel);

   // whole rows move by whole art pixels, so the reflection stays pixel art
   float wave = sin(pixel.y * 0.9 + u_time * 2.0) + 0.5 * sin(pixel.y * 0.37 - u_time * 1.3);
   vec2 source = gl_TexCoord[0].xy + vec2(floor(wave * u_wave_px + 0.5) * u_pixel.x, 0.0);
   vec3 rings = ripple(pixel);
   source += floor(rings.xy * vec2(4.0, 3.0) + 0.5) * u_pixel;

   // what is outside the screen cannot be mirrored
   if (source.x < 0.0 || source.x > 1.0 || source.y < 0.0 || source.y > 1.0)
   {
      discard;
   }

   float alpha = gl_Color.a;

   // a mirror behind the player has a faint surface of its own, and the player stands out on it
   float mirrored_player = texture2D(u_player, source).a;
   alpha *= mix(1.0, max(mirrored_player, 0.45), u_player_only);
   alpha *= 1.0 - (1.0 - u_in_front) * texture2D(u_player, position).a;
   if (u_fade > 0.0)
   {
      alpha *= clamp(1.0 - abs(position.y - u_axis) / u_fade, 0.0, 1.0);
   }

   vec3 color = texture2D(u_texture, source).rgb * gl_Color.rgb;
   color = mix(color, vec3(0.16, 0.20, 0.30), u_player_only * (1.0 - mirrored_player));

   // broad diagonal streaks, as light on glass
   float streak = step(mod(pixel.x + pixel.y, 96.0), 14.0) + step(mod(pixel.x + pixel.y + 70.0, 96.0), 4.0);
   float sheen = u_sheen * streak * (1.0 - (1.0 - u_in_front) * texture2D(u_player, position).a);
   float glint = floor(clamp(rings.z, 0.0, 1.0) * 3.0 + 0.5) / 3.0 * 0.35 * (1.0 - texture2D(u_player, position).a);
   sheen = max(sheen, glint);
   gl_FragColor = vec4(mix(color, vec3(0.75, 0.85, 1.0), sheen), max(alpha, sheen));
}
