class SystemDashboard {
    constructor() {
        this.canvas = document.getElementById('shader-canvas');
        this.gl = this.canvas.getContext('webgl');
        this.shaderProgram = null;
        this.currentShader = 'waves';
        this.stats = {};
        this.lastUpdate = 0;
        this.updateInterval = 2000; // Update every 2 seconds
        this.isTableView = false;

        this.init();
    }

    init() {
        this.setupCanvas();
        this.loadShader('waves').then(() => {
            this.animate();
        }).catch(error => {
            console.error('Failed to load shader:', error);
        });
        this.setupEventListeners();
        this.fetchStats();

        // Set up periodic stats updates
        setInterval(() => this.fetchStats(), this.updateInterval);
    }

    setupCanvas() {
        this.resizeCanvas();
        window.addEventListener('resize', () => this.resizeCanvas());
    }

    resizeCanvas() {
        const container = document.getElementById('visualization');
        this.canvas.width = container.clientWidth;
        this.canvas.height = container.clientHeight;

        if (this.gl) {
            this.gl.viewport(0, 0, this.canvas.width, this.canvas.height);
        }
    }

    async loadShader(name) {
        this.currentShader = name;

        try {
            // Try to load both vertex and fragment shaders
            const [vertSrc, fragSrc] = await Promise.all([
                this.loadFile(`/shaders/${name}.vert`),
                this.loadFile(`/shaders/${name}.frag`)
            ]);

            this.initShaders(vertSrc, fragSrc);
        } catch (error) {
            console.error('Failed to load shader:', error);
            // If we can't load the selected shader, fall back to waves
            if (name !== 'waves') {
                await this.loadShader('waves');
                // Update the dropdown to reflect the change
                document.getElementById('shader-select').value = 'waves';
            } else {
                // Even waves failed, create a basic shader
                this.createFallbackShader();
            }
        }
    }

    createFallbackShader() {
        const vertSrc = `
            attribute vec2 position;
            void main() {
                gl_Position = vec4(position, 0.0, 1.0);
            }
        `;

        const fragSrc = `
            precision highp float;
            uniform vec2 resolution;
            uniform float cpu_usage;
            
            void main() {
                vec2 uv = gl_FragCoord.xy / resolution.xy;
                vec3 color = vec3(0.2, 0.3, 0.8) * (0.5 + 0.5 * cpu_usage);
                gl_FragColor = vec4(color, 1.0);
            }
        `;

        this.initShaders(vertSrc, fragSrc);
    }

    async loadFile(url) {
        const response = await fetch(url);
        if (!response.ok) throw new Error(`Failed to load ${url}`);
        return await response.text();
    }

    initShaders(vertSrc, fragSrc) {
        const gl = this.gl;

        if (!gl) {
            console.error('WebGL not supported');
            return;
        }

        // Create vertex shader
        const vertexShader = gl.createShader(gl.VERTEX_SHADER);
        gl.shaderSource(vertexShader, vertSrc);
        gl.compileShader(vertexShader);

        if (!gl.getShaderParameter(vertexShader, gl.COMPILE_STATUS)) {
            console.error('Vertex shader compilation error:', gl.getShaderInfoLog(vertexShader));
            return;
        }

        // Create fragment shader
        const fragmentShader = gl.createShader(gl.FRAGMENT_SHADER);
        gl.shaderSource(fragmentShader, fragSrc);
        gl.compileShader(fragmentShader);

        if (!gl.getShaderParameter(fragmentShader, gl.COMPILE_STATUS)) {
            console.error('Fragment shader compilation error:', gl.getShaderInfoLog(fragmentShader));
            return;
        }

        // Create shader program
        this.shaderProgram = gl.createProgram();
        gl.attachShader(this.shaderProgram, vertexShader);
        gl.attachShader(this.shaderProgram, fragmentShader);
        gl.linkProgram(this.shaderProgram);

        if (!gl.getProgramParameter(this.shaderProgram, gl.LINK_STATUS)) {
            console.error('Shader program linking error:', gl.getProgramInfoLog(this.shaderProgram));
            return;
        }

        // Set up vertex buffer
        const vertices = new Float32Array([
            -1, -1, 1, -1, -1, 1,
            -1, 1, 1, -1, 1, 1
        ]);

        const vertexBuffer = gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER, vertexBuffer);
        gl.bufferData(gl.ARRAY_BUFFER, vertices, gl.STATIC_DRAW);

        const positionAttribute = gl.getAttribLocation(this.shaderProgram, 'position');
        gl.enableVertexAttribArray(positionAttribute);
        gl.vertexAttribPointer(positionAttribute, 2, gl.FLOAT, false, 0, 0);
    }

    animate() {
        requestAnimationFrame(() => this.animate());

        if (!this.shaderProgram || !this.gl) return;

        const gl = this.gl;
        const time = performance.now() * 0.001; // Convert to seconds

        gl.useProgram(this.shaderProgram);

        // Set up uniforms
        const resolutionUniform = gl.getUniformLocation(this.shaderProgram, 'resolution');
        if (resolutionUniform) {
            gl.uniform2f(resolutionUniform, this.canvas.width, this.canvas.height);
        }

        const timeUniform = gl.getUniformLocation(this.shaderProgram, 'time');
        if (timeUniform) {
            gl.uniform1f(timeUniform, time);
        }

        // Pass system stats as uniforms
        if (this.stats.cpu_usage !== undefined) {
            const cpuUniform = gl.getUniformLocation(this.shaderProgram, 'cpu_usage');
            if (cpuUniform) {
                gl.uniform1f(cpuUniform, this.stats.cpu_usage / 100);
            }
        }

        if (this.stats.memory_usage !== undefined) {
            const memoryUniform = gl.getUniformLocation(this.shaderProgram, 'memory_usage');
            if (memoryUniform) {
                gl.uniform1f(memoryUniform, this.stats.memory_usage / 100);
            }
        }

        if (this.stats.disk_usage !== undefined) {
            const diskUniform = gl.getUniformLocation(this.shaderProgram, 'disk_usage');
            if (diskUniform) {
                gl.uniform1f(diskUniform, this.stats.disk_usage / 100);
            }
        }

        // Draw the fullscreen quad
        gl.drawArrays(gl.TRIANGLES, 0, 6);
    }

    async fetchStats() {
        try {
            const response = await fetch('/api/stats');
            if (!response.ok) throw new Error('Network response was not ok');

            this.stats = await response.json();
            this.updateUI();
        } catch (error) {
            console.error('Error fetching system stats:', error);
            // Update UI with error state
            document.getElementById('uptime').textContent = 'Error';
            document.getElementById('cpu').textContent = 'Error';
            document.getElementById('memory').textContent = 'Error';
            document.getElementById('disk').textContent = 'Error';
            document.getElementById('kernel').textContent = 'Error';
            document.getElementById('packages').textContent = 'Error';

            const servicesList = document.getElementById('services-list');
            servicesList.innerHTML = '<li>Failed to load services</li>';
        }
    }

    updateUI() {
        // Update info panel
        document.getElementById('uptime').textContent = this.formatUptime(this.stats.uptime);
        document.getElementById('cpu').textContent = `${this.stats.cpu_usage?.toFixed(1) || '--'}%`;
        document.getElementById('memory').textContent = `${this.stats.memory_usage?.toFixed(1) || '--'}%`;
        document.getElementById('disk').textContent = `${this.stats.disk_usage?.toFixed(1) || '--'}%`;
        document.getElementById('kernel').textContent = this.stats.kernel || '--';
        document.getElementById('packages').textContent = this.stats.packages || '--';

        // Update services list
        const servicesList = document.getElementById('services-list');
        servicesList.innerHTML = '';

        if (this.stats.services && Array.isArray(this.stats.services)) {
            this.stats.services.forEach(service => {
                const li = document.createElement('li');
                li.textContent = service;
                servicesList.appendChild(li);
            });

            if (this.stats.services.length === 0) {
                servicesList.innerHTML = '<li>No services found</li>';
            }
        } else {
            servicesList.innerHTML = '<li>Failed to load services</li>';
        }
    }

    formatUptime(seconds) {
        if (!seconds) return '--';

        const days = Math.floor(seconds / 86400);
        const hours = Math.floor((seconds % 86400) / 3600);
        const mins = Math.floor((seconds % 3600) / 60);

        if (days > 0) return `${days}d ${hours}h ${mins}m`;
        if (hours > 0) return `${hours}h ${mins}m`;
        return `${mins}m`;
    }

    setupEventListeners() {
        // Shader selection
        document.getElementById('shader-select').addEventListener('change', (e) => {
            this.loadShader(e.target.value);
        });

        // View toggle
        document.getElementById('toggle-view').addEventListener('click', () => {
            this.isTableView = !this.isTableView;
            document.body.classList.toggle('table-view', this.isTableView);
        });
    }
}

// Initialize the dashboard when the page loads
window.addEventListener('load', () => {
    new SystemDashboard();
});