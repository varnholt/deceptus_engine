// dstar's waterfall, flat greens under pale foam, drawn on the pixel grid of the level's artwork.
// the pattern only ever falls. nothing is moved sideways, so no pixel is bent or cut in half.

#if __VERSION__ >= 300
in vec2 sf_v_texCoord;
layout(location = 0) out vec4 sf_fragColor;
#define TEXTURE_COORDINATE sf_v_texCoord
#define FRAGMENT_COLOR sf_fragColor
#else
#define TEXTURE_COORDINATE gl_TexCoord[0].xy
#define FRAGMENT_COLOR gl_FragColor
#endif

uniform vec2 u_resolution;  // size of the waterfall in level pixels
uniform float u_time;
uniform float u_uv_height;  // texture coordinate at the top of the waterfall

// fall
const float start_speed = 110.0;  // 20 .. 400 pixels per second at the top
const float gravity = 160.0;      // 1 .. 800 how much the water speeds up and stretches on its way down
const float front_speed = 1.4;    // 1 .. 2 how much faster the front one of the two sheets falls

// pattern
const float pattern_width = 1.6;    // 1 .. 8 pixels
const float pattern_length = 15.0;  // 4 .. 60 pixels
const float light_amount = 0.50;    // 0 .. 1 share of the lighter greens
const float fleck_amount = 0.25;    // 0 .. 1 foam flecks in the middle of the water

// foam at the top
const float cap_height = 3.0;    // 0 .. 30 rows that are always foam
const float drip_length = 5.0;   // 1 .. 40 how far the foam drips down from there
const float corner_size = 2.0;   // 0 .. 6 pixels the upper corners are rounded by

// upper border
const float top_unevenness = 2.0;   // 0 .. 6 pixels the border dips at most, 0 makes it straight
const float top_notch_width = 1.5;  // 1 .. 8 pixels
const float top_speed = 6.0;        // 0 .. 20 how quickly the border changes

// foam at the sides
const float rim_width = 0.8;    // 0.2 .. 5 pixels
const float side_depth = 2.0;   // 0 .. 6 pixels the outline steps in at most
const float side_step = 12.0;   // 4 .. 40 rows between two steps of the outline

const float opacity = 1.0;  // 0 .. 1

const vec3 water_color_top = vec3(0.100, 0.400, 0.300);
const vec3 water_color_bottom = vec3(0.055, 0.290, 0.220);
const vec3 light_color_step = vec3(0.045, 0.045, 0.045);
const vec3 foam_color = vec3(0.680, 0.860, 0.680);

const float repetition = 256.0;  // the pattern repeats after that many cells, which keeps long sessions precise

float random(vec2 cell)
{
   return fract(sin(dot(mod(cell, repetition), vec2(127.1, 311.7))) * 43758.5453);
}

float smoothNoise(vec2 position)
{
   vec2 cell = floor(position);
   vec2 weight = smoothstep(0.0, 1.0, fract(position));
   float upper = mix(random(cell), random(cell + vec2(1.0, 0.0)), weight.x);
   float lower = mix(random(cell + vec2(0.0, 1.0)), random(cell + vec2(1.0, 1.0)), weight.x);
   return mix(upper, lower, weight.y);
}

// seconds the water needs from the top down to a row
float fallDuration(float row)
{
   return (sqrt((start_speed * start_speed) + (2.0 * gravity * row)) - start_speed) / gravity;
}

// whole pixels the outline has stepped in; seed tells the sides apart
float sideInset(float travel, float row, float seed)
{
   float reach = smoothstep(cap_height, cap_height + 12.0, row);
   float inset = random(vec2(floor(travel / side_step), seed)) * reach * side_depth;
   float corner = max(0.0, corner_size - row);
   return max(floor(inset + 0.5), corner);
}

// whole pixels the upper border dips in a column
float topDip(float column)
{
   float dip = smoothNoise(vec2(column / top_notch_width, u_time * top_speed));
   return floor(smoothstep(0.25, 0.85, dip) * (top_unevenness + 0.5));
}

void main()
{
   // column and row in level pixels, counted from the top left
   vec2 position = vec2(TEXTURE_COORDINATE.x, 1.0 - (TEXTURE_COORDINATE.y / u_uv_height));
   vec2 pixel = floor(position * u_resolution);

   // the rows of the two falling sheets that pass this pixel right now
   float fall_time = u_time - fallDuration(pixel.y);
   float travel = floor(fall_time * start_speed);
   float front_travel = floor(fall_time * start_speed * front_speed);

   float distance_left = pixel.x - sideInset(travel, pixel.y, 3.0);
   float distance_right = (u_resolution.x - 1.0 - pixel.x) - sideInset(travel, pixel.y, 71.0);
   float side_distance = min(distance_left, distance_right);
   if ((side_distance < 0.0) || (pixel.y < topDip(pixel.x)))
   {
      FRAGMENT_COLOR = vec4(0.0);
      return;
   }

   vec2 pattern_size = vec2(pattern_width, pattern_length);
   float back = smoothNoise(vec2(pixel.x, -travel) / pattern_size);
   float front = smoothNoise((vec2(pixel.x, -front_travel) / pattern_size) + vec2(37.0, 0.5));
   float noise = mix(back, front, 0.5);

   // flat colors: two lighter greens on top of the base
   vec3 color = mix(water_color_top, water_color_bottom, (pixel.y + 0.5) / u_resolution.y);
   color += light_color_step * step(1.0 - light_amount, noise + 0.13);
   color += light_color_step * step(1.0 - light_amount, noise - 0.07);

   // foam gathers at the top and at the sides, and the pattern decides how far it reaches
   float below_cap = max(0.0, pixel.y - cap_height);
   float gathered = exp(-below_cap / drip_length) + exp(-side_distance / rim_width);
   float is_foam = step(1.0 - fleck_amount, noise + (0.75 * gathered));
   float is_solid = max(step(pixel.y, cap_height - 1.0), step(side_distance, 0.5));
   color = mix(color, foam_color, max(is_foam, is_solid));

   FRAGMENT_COLOR = vec4(color, opacity);
}
