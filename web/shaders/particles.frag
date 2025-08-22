precision highp float;

uniform vec2 resolution;
uniform float time;
uniform float cpu_usage;
uniform float memory_usage;
uniform float disk_usage;

// Random function
float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
    vec2 uv = gl_FragCoord.xy / resolution.xy;

    // Create particles based on CPU usage
    float particleCount = 50.0 + cpu_usage * 100.0;
    vec3 color = vec3(0.0);

    for (float i = 0.0; i < 10.0; i++) {
        if (i >= particleCount) break;

        // Create unique position for each particle
        vec2 pos = vec2(
            rand(vec2(i, 0.0)) + sin(time * (0.5 + cpu_usage) + i) * 0.1,
            rand(vec2(0.0, i)) + cos(time * (0.8 + memory_usage) + i) * 0.1
        );

        // Calculate distance to particle
        float dist = distance(uv, pos);

        // Add glow effect
        float intensity = 0.02 / dist;
        vec3 particleColor = mix(vec3(0.2, 0.5, 1.0), vec3(1.0, 0.2, 0.2), memory_usage);

        color += particleColor * intensity;
    }

    // Add background based on disk usage
    color += vec3(0.1) * disk_usage;

    gl_FragColor = vec4(color, 1.0);
}