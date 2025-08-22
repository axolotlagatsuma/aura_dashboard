precision highp float;

uniform vec2 resolution;
uniform float time;
uniform float cpu_usage;
uniform float memory_usage;

void main() {
    vec2 uv = (2.0 * gl_FragCoord.xy - resolution.xy) / min(resolution.y, resolution.x);

    // Plasma effect
    float v = 0.0;
    v += sin((uv.x + time * (0.5 + cpu_usage)) * 10.0);
    v += sin((uv.y + time * (0.5 + cpu_usage)) * 10.0);
    v += sin((uv.x + uv.y + time * (0.5 + cpu_usage)) * 10.0) * 0.5;
    v += sin(sqrt(uv.x * uv.x + uv.y * uv.y + 0.5) * 10.0);

    v = v * 0.5;

    // Color based on memory usage
    vec3 color = vec3(
        sin(v * 3.1416 * memory_usage * 2.0),
        cos(v * 3.1416 * (1.0 - memory_usage) * 2.0),
        sin(v * 3.1416 * 0.5 + memory_usage)
    );

    gl_FragColor = vec4(color * 0.5 + 0.5, 1.0);
}