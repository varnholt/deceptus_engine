
#if __VERSION__ >= 300

uniform vec2 u_resolution;
uniform float u_time;
uniform float u_uv_height;

in vec2 sf_v_texCoord;
layout(location = 0) out vec4 sf_fragColor;

#else

uniform vec2 u_resolution;
uniform float u_time;
uniform float u_uv_height;

#endif

// ------------------------------------------------------------
// WATERFALL PARAMETERS
// ------------------------------------------------------------

const vec2 sprite_resolution = vec2(65.0, 400.0);

const float noise_zoom = 0.18;
const vec2 noise_stretch = vec2(1.0, 0.1);

// Pixelation
const float pixel_size_multiplier = 2.0;

// Side distortion
const float side_wobble_strength = 0.1;
const float side_wobble_frequency = 8.0;
const float side_wobble_speed = 10.5;

// Rounded top
const float top_rounding_width = 0.12;
const float top_rounding_height = 0.035;

// Top water highlight
const float top_highlight_height = 0.035;
const float top_highlight_strength = 0.85;
const vec3 top_highlight_color = vec3(0.92, 0.98, 0.92);

// Green water palette
const vec3 water_color_top = vec3(0.10, 0.40, 0.30);
const vec3 water_color_bottom = vec3(0.055, 0.29, 0.22);
const vec3 foam_color = vec3(0.68, 0.86, 0.68);

// Noise thresholds
const float lighter_water_color_threshold_1 = 0.37;
const float lighter_water_color_threshold_2 = 0.57;
const float foam_color_threshold = 0.60;

// Animation
const float waterfall_speed = 440.0;
const float waterfall_noise_blend_speed = 12.0;

// Opacity
const float opacity_strength = 0.90;

const float opacity_edge_up = 3.0;
const float opacity_edge_down = 0.0;
const float opacity_edge_left = 6.0;
const float opacity_edge_right = 6.0;

// Foam edges
const float edge_foam_up = 12.0;
const float edge_foam_down = 10.0;
const float edge_foam_left = 5.0;
const float edge_foam_right = 5.0;


// ------------------------------------------------------------
// PROCEDURAL NOISE
// ------------------------------------------------------------

float hash(vec2 p)
{
    return fract(
        sin(dot(p, vec2(127.1, 311.7)))
        * 43758.5453123
    );
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);

    vec2 u = f * f * (3.0 - 2.0 * f);

    return mix(
        mix(
            hash(i + vec2(0.0, 0.0)),
            hash(i + vec2(1.0, 0.0)),
            u.x
        ),
        mix(
            hash(i + vec2(0.0, 1.0)),
            hash(i + vec2(1.0, 1.0)),
            u.x
        ),
        u.y
    );
}

float sampleNoiseTexture(vec2 uv)
{
    vec2 p = uv * 128.0;

    float n =
    valueNoise(p) * 0.65 +
    valueNoise(p * 2.03) * 0.35;

    return n;
}

float get_moving_noise_layer(
    vec2 uv,
    vec2 noise_scale,
    vec2 move_dir,
    vec2 random_noise_offset
)
{
    vec2 speed = vec2(
        waterfall_noise_blend_speed,
        waterfall_speed
    ) * noise_scale;

    return sampleNoiseTexture(
        uv +
        move_dir * u_time * speed +
        random_noise_offset
    );
}


// ------------------------------------------------------------
// WATERFALL COLOR
// ------------------------------------------------------------

vec3 color_noise(float noise, vec2 uv)
{
    vec3 waterfall_color = mix(
        water_color_top,
        water_color_bottom,
        uv.y
    );

    if (noise > lighter_water_color_threshold_1)
    {
        waterfall_color += vec3(0.045);
    }

    if (noise > lighter_water_color_threshold_2)
    {
        waterfall_color += vec3(0.045);
    }

    if (noise > foam_color_threshold)
    {
        waterfall_color = foam_color;
    }

    return waterfall_color;
}


// ------------------------------------------------------------
// MAIN SHADER
// ------------------------------------------------------------

void main()
{
    #if __VERSION__ >= 300
    vec2 uv = sf_v_texCoord;
    #else
    vec2 uv = gl_TexCoord[0].xy;
    #endif

    // Correct vertical UV orientation
    uv.y = 1.0 - uv.y;

    // Normalize vertical UV range
    float height = max(u_uv_height, 0.0001);
    uv.y /= height;

    // --------------------------------------------------------
    // SIDE EDGE DISTORTION
    // --------------------------------------------------------

    float wobble_left = (
        valueNoise(vec2(
            uv.y * side_wobble_frequency -
            u_time * side_wobble_speed,
            1.5
        )) - 0.5
    ) * 2.0;

    float wobble_right = (
        valueNoise(vec2(
            uv.y * side_wobble_frequency -
            u_time * side_wobble_speed,
            8.3
        )) - 0.5
    ) * 2.0;

    float left_influence =
    1.0 - smoothstep(0.0, 0.5, uv.x);

    float right_influence =
    smoothstep(0.5, 1.0, uv.x);

    uv.x += (
        wobble_left * left_influence +
        wobble_right * right_influence
    ) * side_wobble_strength;

    // --------------------------------------------------------
    // PIXELATION
    // --------------------------------------------------------

    vec2 pixel_resolution =
    sprite_resolution / pixel_size_multiplier;

    vec2 pixel_uv =
    floor(uv * pixel_resolution) / pixel_resolution;

    // Outside waterfall bounds
    if (
        pixel_uv.x < 0.0 ||
        pixel_uv.x > 1.0 ||
        pixel_uv.y < 0.0 ||
        pixel_uv.y > 1.0
    )
    {
        #if __VERSION__ >= 300
        sf_fragColor = vec4(0.0);
        #else
        gl_FragColor = vec4(0.0);
        #endif
        return;
    }

    // --------------------------------------------------------
    // ROUNDED TOP EDGE
    // --------------------------------------------------------

    float top_distance = 1.0 - pixel_uv.y;

    float top_rounding = 1.0 - smoothstep(
        0.0,
        top_rounding_height,
        top_distance
    );

    float top_left = smoothstep(
        0.0,
        top_rounding_width,
        pixel_uv.x
    );

    float top_right = smoothstep(
        0.0,
        top_rounding_width,
        1.0 - pixel_uv.x
    );

    float rounded_top_mask = mix(
        1.0,
        min(top_left, top_right),
                                 top_rounding
    );

    // --------------------------------------------------------
    // ANIMATED NOISE
    // --------------------------------------------------------

    vec2 virtual_tex_size = vec2(128.0);

    vec2 noise_scale =
    (noise_zoom * noise_stretch) /
    virtual_tex_size;

    vec2 scaled_uv =
    pixel_uv * sprite_resolution * noise_scale;

    float noise = (
        get_moving_noise_layer(
            scaled_uv,
            noise_scale,
            vec2(0.0, -1.0),
                               vec2(46.2, -32.1)
        ) +

        get_moving_noise_layer(
            scaled_uv,
            noise_scale,
            vec2(1.0, -1.0),
                               vec2(23.7, 41.2)
        ) +

        get_moving_noise_layer(
            scaled_uv,
            noise_scale,
            vec2(-1.0, -1.0),
                               vec2(-81.3, 12.9)
        )
    ) / 3.0;

    // --------------------------------------------------------
    // OPACITY EDGES
    // --------------------------------------------------------

    float o_up = pow(
        1.0 - pixel_uv.y,
        sprite_resolution.y / opacity_edge_up
    );

    float o_down = 0.0;

    if (opacity_edge_down > 0.0)
    {
        o_down = pow(
            pixel_uv.y,
            sprite_resolution.y / opacity_edge_down
        );
    }

    float o_left = pow(
        1.0 - pixel_uv.x,
        sprite_resolution.x / opacity_edge_left
    );

    float o_right = pow(
        pixel_uv.x,
        sprite_resolution.x / opacity_edge_right
    );

    float opacity_edges =
    o_up + o_down + o_left + o_right;

    float noise_copy = noise + opacity_edges;

    float waterfall_opacity =
    (noise_copy > opacity_strength ? 0.0 : 1.0)
    * rounded_top_mask;

    // --------------------------------------------------------
    // FOAM EDGES
    // --------------------------------------------------------

    float f_up = pow(
        1.0 - pixel_uv.y,
        sprite_resolution.y / edge_foam_up
    );

    float f_down = pow(
        pixel_uv.y,
        sprite_resolution.y / edge_foam_down
    );

    float f_left = pow(
        1.0 - pixel_uv.x,
        sprite_resolution.x / edge_foam_left
    );

    float f_right = pow(
        pixel_uv.x,
        sprite_resolution.x / edge_foam_right
    );

    float foam_edges =
    f_up + f_down + f_left + f_right;

    noise += foam_edges;

    // --------------------------------------------------------
    // WATERFALL COLOR
    // --------------------------------------------------------

    vec3 waterfall_color = color_noise(
        noise,
        pixel_uv
    );

    // --------------------------------------------------------
    // TOP WATER HIGHLIGHT
    // --------------------------------------------------------

    float highlight_fade = 1.0 - smoothstep(
        0.0,
        top_highlight_height,
        1.0 - pixel_uv.y
    );

    // Break up the highlight slightly with animated noise
    float highlight_variation = smoothstep(
        0.30,
        0.70,
        noise
    );

    float highlight = highlight_fade *
    (0.75 + 0.25 * highlight_variation);

    highlight *= top_highlight_strength;
    highlight *= rounded_top_mask;

    waterfall_color = mix(
        waterfall_color,
        top_highlight_color,
        highlight
    );

    // --------------------------------------------------------
    // FINAL TRANSPARENT OUTPUT
    // --------------------------------------------------------

    vec4 final_color = vec4(
        waterfall_color,
        waterfall_opacity
    );

    #if __VERSION__ >= 300
    sf_fragColor = final_color;
    #else
    gl_FragColor = final_color;
    #endif
}
