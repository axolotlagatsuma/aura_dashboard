class SystemDashboard {
    constructor() {
        this.canvas = document.getElementById('shader-canvas');
        this.gl = null;
        this.shaderProgram = null;
        this.currentShader = 'waves';
        this.stats = {};
        this.lastUpdate = 0;
        this.updateInterval = 2000;
        this.isTableView = false;

        this.init();
    }

    init() {
        this.setupCanvas();
        this.initWebGL();
        this.setupEventListeners();
        this.fetchStats();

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

    initWebGL() {
        try {
            this.gl = this.canvas.getContext('webgl') || this.canvas.getContext('experimental-webgl');
            if (!this.gl) {
                throw new Error('WebGL not supported');
            }
            console.log('WebGL initialized successfully');
            this.loadShader('waves');
        } catch (error) {
            console.error('WebGL initialization failed:', error);
            this.showWebGLError();
        }
    }

    showWebGLError() {
        const visualization = document.getElementById('visualization');
        visualization.innerHTML = `
            <div style="color: white; padding: 20px; text-align: center;">
                <h3>WebGL Not Available</h3>
                <p>Your browser doesn't support WebGL, which is required for the shader visualizations.</p>
                <p>Try using a modern browser like Chrome, Firefox, or Edge.</p>
            </div>
        `;
    }

    async loadShader(name) {
        if (!this.gl) return;

        this.currentShader = name;

        try {
            const [vertSrc, fragSrc] = await Promise.all([
                this.loadFile(`/shaders/${name}.vert`),
                this.loadFile(`/shaders/${name}.frag`)
            ]);

            this.initShaders(vertSrc, fragSrc);
        } catch (error) {
            console.error('Failed to load shader:', error);
            if (name !== 'waves') {
                await this.loadShader('waves');
                document.getElementById('shader-select').value = 'waves';
            }
        }
    }

    // ... rest of the class remains the same
}