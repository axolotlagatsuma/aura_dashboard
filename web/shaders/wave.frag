precision highp float;

uniform vec2 resolution;
uniform float time;
uniform float cpu_usage;
uniform float memory_usage;
uniform float disk_usage;

void main() {
    vec2 uv = gl_FragCoord.xy / resolution.xy;

    // Create wave effect based on CPU usage
    float waveIntensity = 0.05 + cpu_usage * 0.1;
    float waveSpeed = 1.0 + cpu_usage * 2.0;

    float wave = sin(uv.x * 10.0 + time * waveSpeed) * waveIntensity;
    wave += sin(uv.x * 15.0 + time * waveSpeed * 1.5) * waveIntensity * 0.5;

    // Color based on memory usage (blue to red)
    vec3 color = mix(vec3(0.0, 0.3, 0.6), vec3(0.8, 0.0, 0.1), memory_usage);

    // Add wave effect
    color += wave * 0.5;

    // Add pulsing circle based on disk usage
    vec2 center = vec2(0.5);
    float dist = distance(uv, center);
    float pulse = 0.02 * sin(time * 2.0) * disk_usage;
    float circle = smoothstep(0.2 + pulse, 0.2, dist);

    color = mix(color, vec3(1.0), circle * 0.3);

    gl_FragColor = vec4(color, 1.0);
}