#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

// ==========================================
// UI/UX THEME & STATE CONFIGURATION
// ==========================================
struct Color {
    float r, g, b, a;
};

struct Theme {
    const char* name;
    Color bg;
    Color cardBg;
    Color cardBorder;
    Color accent;
    Color textPrimary;
    Color textSecondary;
};

Theme themes[] = {
    {
        "CYBER CYAN",
        {0.06f, 0.08f, 0.11f, 1.0f}, // Deep Slate BG
        {0.10f, 0.13f, 0.18f, 1.0f}, // Card BG
        {0.18f, 0.24f, 0.32f, 1.0f}, // Border
        {0.00f, 0.85f, 0.95f, 1.0f}, // Cyan Accent
        {0.95f, 0.97f, 1.00f, 1.0f}, // Primary Text
        {0.55f, 0.65f, 0.75f, 1.0f}  // Secondary Text
    },
    {
        "EMERALD OPS",
        {0.05f, 0.09f, 0.08f, 1.0f},
        {0.09f, 0.15f, 0.13f, 1.0f},
        {0.16f, 0.28f, 0.24f, 1.0f},
        {0.10f, 0.92f, 0.55f, 1.0f},
        {0.94f, 0.99f, 0.96f, 1.0f},
        {0.52f, 0.70f, 0.62f, 1.0f}
    },
    {
        "SOLAR AMBER",
        {0.10f, 0.07f, 0.06f, 1.0f},
        {0.16f, 0.12f, 0.10f, 1.0f},
        {0.28f, 0.20f, 0.16f, 1.0f},
        {1.00f, 0.62f, 0.15f, 1.0f},
        {1.00f, 0.96f, 0.92f, 1.0f},
        {0.72f, 0.60f, 0.52f, 1.0f}
    }
};

int currentThemeIdx = 0;
int winWidth = 1100;
int winHeight = 700;

// Interactive UI States
struct ToggleSwitch {
    const char* label;
    const char* sublabel;
    float x, y, w, h;
    bool state;
    float animProgress; // 0.0 (off) to 1.0 (on)
    bool hovered;
};

std::vector<ToggleSwitch> toggles = {
    {"NEURAL ENGINE", "Hardware tensor acceleration", 65, 430, 52, 26, true, 1.0f, false},
    {"ACTIVE COOLING", "Dynamic liquid loop PWM", 65, 355, 52, 26, true, 1.0f, false},
    {"PACKET SHIELD", "Deep-frame firewall inspection", 65, 280, 52, 26, false, 0.0f, false},
    {"OVERCLOCK LOCK", "Voltage stability governor", 65, 205, 52, 26, false, 0.0f, false}
};

// Slider State (Power / Frequency Target)
float sliderX = 65.0f;
float sliderY = 110.0f;
float sliderW = 290.0f;
float sliderH = 8.0f;
float sliderValue = 0.68f; // 0.0 to 1.0
bool isDraggingSlider = false;
bool isSliderHovered = false;

// Animated Gauge & Graph Telemetry
float displayedLoad = 0.0f;
float targetLoad = 68.0f;
float simTime = 0.0f;
const int GRAPH_POINTS = 90;
std::vector<float> telemetryHistory(GRAPH_POINTS, 0.5f);

// Theme Button Hitboxes
struct Button {
    int themeIndex;
    float x, y, w, h;
    bool hovered;
};
std::vector<Button> themeButtons;

// ==========================================
// UTILITY & PROCEDURAL GEOMETRY HELPERS
// ==========================================
float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

void setColor(const Color& c, float alphaOverride = -1.0f) {
    glColor4f(c.r, c.g, c.b, alphaOverride >= 0.0f ? alphaOverride : c.a);
}

void drawText(float x, float y, const char* text, void* font = GLUT_BITMAP_HELVETICA_12) {
    glRasterPos2f(x, y);
    for (const char* c = text; *c != '\0'; c++) {
        glutBitmapCharacter(font, *c);
    }
}

// Draws a smooth rounded rectangle using triangle fan + corner arcs
void drawRoundedRect(float x, float y, float w, float h, float radius, bool filled = true) {
    const int segments = 12;
    const float PI = 3.14159265f;
    float r = std::min(radius, std::min(w, h) / 2.0f);

    if (filled) {
        glBegin(GL_POLYGON);
    } else {
        glLineWidth(1.5f);
        glBegin(GL_LINE_LOOP);
    }

    // Bottom-right
    for (int i = 0; i <= segments; i++) {
        float theta = -PI / 2.0f + (PI / 2.0f) * (float(i) / segments);
        glVertex2f(x + w - r + cosf(theta) * r, y + r + sinf(theta) * r);
    }
    // Top-right
    for (int i = 0; i <= segments; i++) {
        float theta = 0.0f + (PI / 2.0f) * (float(i) / segments);
        glVertex2f(x + w - r + cosf(theta) * r, y + h - r + sinf(theta) * r);
    }
    // Top-left
    for (int i = 0; i <= segments; i++) {
        float theta = PI / 2.0f + (PI / 2.0f) * (float(i) / segments);
        glVertex2f(x + r + cosf(theta) * r, y + h - r + sinf(theta) * r);
    }
    // Bottom-left
    for (int i = 0; i <= segments; i++) {
        float theta = PI + (PI / 2.0f) * (float(i) / segments);
        glVertex2f(x + r + cosf(theta) * r, y + r + sinf(theta) * r);
    }
    glEnd();
}

void drawCircle(float cx, float cy, float r, int segments = 32) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= segments; i++) {
        float theta = 2.0f * 3.14159265f * float(i) / float(segments);
        glVertex2f(cx + cosf(theta) * r, cy + sinf(theta) * r);
    }
    glEnd();
}

// Draws a thick radial arc for the performance gauge
void drawArc(float cx, float cy, float innerR, float outerR, float startDeg, float endDeg, int segments = 60) {
    const float DEG2RAD = 3.14159265f / 180.0f;
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= segments; i++) {
        float t = float(i) / float(segments);
        float angle = (startDeg + (endDeg - startDeg) * t) * DEG2RAD;
        float ca = cosf(angle);
        float sa = sinf(angle);
        glVertex2f(cx + ca * innerR, cy + sa * innerR);
        glVertex2f(cx + ca * outerR, cy + sa * outerR);
    }
    glEnd();
}

// ==========================================
// UI COMPONENT RENDERERS
// ==========================================
void renderHeader() {
    Theme& t = themes[currentThemeIdx];

    // Top bar container
    setColor(t.cardBg);
    drawRoundedRect(30, winHeight - 85, winWidth - 60, 55, 12, true);
    setColor(t.cardBorder);
    drawRoundedRect(30, winHeight - 85, winWidth - 60, 55, 12, false);

    // Status Indicator Dot (Pulsing)
    float pulse = 0.6f + 0.4f * sinf(simTime * 4.0f);
    setColor(t.accent, pulse);
    drawCircle(58, winHeight - 57, 6.0f);

    // Title
    setColor(t.textPrimary);
    drawText(76, winHeight - 53, "AETHER-OS // TELEMETRY & CONTROL HUD", GLUT_BITMAP_HELVETICA_18);
    setColor(t.textSecondary);
    drawText(76, winHeight - 70, "REAL-TIME SUBSYSTEM DIAGNOSTICS  |  INTERACTIVE UX PROTOTYPE", GLUT_BITMAP_HELVETICA_10);

    // Theme Switcher Pills
    for (auto& btn : themeButtons) {
        Theme& btnTheme = themes[btn.themeIndex];
        if (btn.themeIndex == currentThemeIdx) {
            setColor(t.accent, 0.22f);
            drawRoundedRect(btn.x, btn.y, btn.w, btn.h, 8, true);
            setColor(t.accent);
            drawRoundedRect(btn.x, btn.y, btn.w, btn.h, 8, false);
        } else {
            setColor(t.bg, btn.hovered ? 0.9f : 0.5f);
            drawRoundedRect(btn.x, btn.y, btn.w, btn.h, 8, true);
            setColor(t.cardBorder);
            drawRoundedRect(btn.x, btn.y, btn.w, btn.h, 8, false);
        }

        // Color swatch dot
        setColor(btnTheme.accent);
        drawCircle(btn.x + 14, btn.y + btn.h / 2.0f, 4.5f);

        setColor(btn.themeIndex == currentThemeIdx ? t.textPrimary : t.textSecondary);
        drawText(btn.x + 25, btn.y + 10, btnTheme.name, GLUT_BITMAP_HELVETICA_10);
    }
}

void renderControlPanel() {
    Theme& t = themes[currentThemeIdx];

    // Left Card Container
    float cardX = 30, cardY = 30, cardW = 360, cardH = winHeight - 135;
    setColor(t.cardBg);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, true);
    setColor(t.cardBorder);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, false);

    // Section Header
    setColor(t.accent);
    drawText(cardX + 25, cardY + cardH - 35, "01 // SUBSYSTEM CONTROLS", GLUT_BITMAP_HELVETICA_12);
    setColor(t.textSecondary);
    drawText(cardX + 25, cardY + cardH - 53, "Click switches to toggle hardware states", GLUT_BITMAP_HELVETICA_10);

    // Render Toggle Switches
    for (auto& sw : toggles) {
        // Subtle row highlight on hover
        if (sw.hovered) {
            setColor(t.accent, 0.06f);
            drawRoundedRect(cardX + 15, sw.y - 14, cardW - 30, 54, 10, true);
        }

        // Labels
        setColor(t.textPrimary);
        drawText(sw.x, sw.y + 14, sw.label, GLUT_BITMAP_HELVETICA_12);
        setColor(t.textSecondary);
        drawText(sw.x, sw.y - 2, sw.sublabel, GLUT_BITMAP_HELVETICA_10);

        // Switch Track
        float trackX = cardX + cardW - 80;
        float trackY = sw.y;
        Color trackColor = {
            lerp(t.bg.r, t.accent.r, sw.animProgress),
            lerp(t.bg.g, t.accent.g, sw.animProgress),
            lerp(t.bg.b, t.accent.b, sw.animProgress),
            1.0f
        };
        setColor(trackColor);
        drawRoundedRect(trackX, trackY, sw.w, sw.h, sw.h / 2.0f, true);

        setColor(sw.hovered ? t.accent : t.cardBorder);
        drawRoundedRect(trackX, trackY, sw.w, sw.h, sw.h / 2.0f, false);

        // Animated Knob
        float knobRadius = (sw.h - 8.0f) / 2.0f;
        float knobMinX = trackX + knobRadius + 4.0f;
        float knobMaxX = trackX + sw.w - knobRadius - 4.0f;
        float knobX = lerp(knobMinX, knobMaxX, sw.animProgress);
        float knobY = trackY + sw.h / 2.0f;

        setColor(t.textPrimary);
        drawCircle(knobX, knobY, knobRadius);
    }

    // Divider Line
    setColor(t.cardBorder);
    glBegin(GL_LINES);
    glVertex2f(cardX + 25, 168);
    glVertex2f(cardX + cardW - 25, 168);
    glEnd();

    // Power / Frequency Slider
    setColor(t.textPrimary);
    drawText(sliderX, sliderY + 30, "CORE POWER ENVELOPE", GLUT_BITMAP_HELVETICA_12);

    char valBuf[32];
    int pct = int(sliderValue * 100.0f + 0.5f);
    std::snprintf(valBuf, sizeof(valBuf), "%d%%  (%.2f GHz)", pct, 1.8f + sliderValue * 3.4f);
    setColor(t.accent);
    drawText(sliderX + 185, sliderY + 30, valBuf, GLUT_BITMAP_HELVETICA_12);

    // Track Background
    setColor(t.bg);
    drawRoundedRect(sliderX, sliderY, sliderW, sliderH, 4, true);

    // Active Filled Track
    setColor(t.accent);
    drawRoundedRect(sliderX, sliderY, sliderW * sliderValue, sliderH, 4, true);

    // Slider Thumb (expands slightly when hovered or dragged)
    float thumbX = sliderX + sliderW * sliderValue;
    float thumbY = sliderY + sliderH / 2.0f;
    float thumbR = (isDraggingSlider || isSliderHovered) ? 10.5f : 8.5f;

    if (isDraggingSlider || isSliderHovered) {
        setColor(t.accent, 0.28f);
        drawCircle(thumbX, thumbY, thumbR + 5.0f);
    }
    setColor(t.textPrimary);
    drawCircle(thumbX, thumbY, thumbR);
    setColor(t.accent);
    drawCircle(thumbX, thumbY, thumbR - 3.5f);
}

void renderRadialGaugeCard() {
    Theme& t = themes[currentThemeIdx];

    float cardX = 410, cardY = 330, cardW = winWidth - 440, cardH = winHeight - 435;
    setColor(t.cardBg);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, true);
    setColor(t.cardBorder);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, false);

    setColor(t.accent);
    drawText(cardX + 25, cardY + cardH - 35, "02 // COMPUTE LOAD & THERMAL EFFICIENCY", GLUT_BITMAP_HELVETICA_12);

    // Radial Gauge Center
    float cx = cardX + 150;
    float cy = cardY + cardH / 2.0f - 15;
    float outerR = 88.0f;
    float innerR = 70.0f;

    // Gauge Background Arc (225 deg to -45 deg = 270 deg sweep)
    setColor(t.bg);
    drawArc(cx, cy, innerR, outerR, 225.0f, -45.0f, 60);

    // Active Value Arc
    float sweep = 270.0f * (displayedLoad / 100.0f);
    setColor(t.accent);
    drawArc(cx, cy, innerR, outerR, 225.0f, 225.0f - sweep, 60);

    // Center Readout
    char loadBuf[16];
    std::snprintf(loadBuf, sizeof(loadBuf), "%d%%", int(displayedLoad + 0.5f));
    setColor(t.textPrimary);
    drawText(cx - 18, cy + 4, loadBuf, GLUT_BITMAP_HELVETICA_18);
    setColor(t.textSecondary);
    drawText(cx - 28, cy - 16, "UTILIZATION", GLUT_BITMAP_HELVETICA_10);

    // Right-side Metric Readout Cards inside the Gauge Panel
    float metricX = cardX + 310;
    float metricW = cardW - 340;

    struct Metric {
        const char* title;
        char value[32];
        float barRatio;
    };

    Metric metrics[3];
    metrics[0].title = "PACKAGE TEMPERATURE";
    float temp = 36.0f + (displayedLoad * 0.48f) - (toggles[1].animProgress * 9.0f);
    std::snprintf(metrics[0].value, 32, "%.1f C", temp);
    metrics[0].barRatio = std::min(1.0f, temp / 100.0f);

    metrics[1].title = "MEMORY BANDWIDTH";
    float mem = 120.0f + displayedLoad * 4.2f + (toggles[0].animProgress * 85.0f);
    std::snprintf(metrics[1].value, 32, "%.0f GB/s", mem);
    metrics[1].barRatio = std::min(1.0f, mem / 650.0f);

    metrics[2].title = "LATENCY JITTER";
    float lat = 4.2f - (toggles[2].animProgress * 1.1f) + (displayedLoad * 0.02f);
    std::snprintf(metrics[2].value, 32, "%.2f ms", std::max(0.4f, lat));
    metrics[2].barRatio = std::min(1.0f, lat / 8.0f);

    for (int i = 0; i < 3; i++) {
        float my = cardY + cardH - 85 - i * 62;
        setColor(t.textSecondary);
        drawText(metricX, my + 16, metrics[i].title, GLUT_BITMAP_HELVETICA_10);
        setColor(t.textPrimary);
        drawText(metricX + metricW - 65, my + 16, metrics[i].value, GLUT_BITMAP_HELVETICA_12);

        // Mini progress bar
        setColor(t.bg);
        drawRoundedRect(metricX, my, metricW, 6, 3, true);
        setColor(t.accent);
        drawRoundedRect(metricX, my, metricW * metrics[i].barRatio, 6, 3, true);
    }
}

void renderWaveformCard() {
    Theme& t = themes[currentThemeIdx];

    float cardX = 410, cardY = 30, cardW = winWidth - 440, cardH = 280;
    setColor(t.cardBg);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, true);
    setColor(t.cardBorder);
    drawRoundedRect(cardX, cardY, cardW, cardH, 14, false);

    setColor(t.accent);
    drawText(cardX + 25, cardY + cardH - 35, "03 // LIVE THROUGHPUT OSCILLOSCOPE", GLUT_BITMAP_HELVETICA_12);
    setColor(t.textSecondary);
    drawText(cardX + 25, cardY + cardH - 52, "60Hz rolling telemetry buffer modulated by active controls", GLUT_BITMAP_HELVETICA_10);

    // Graph Plot Area
    float gx = cardX + 30;
    float gy = cardY + 30;
    float gw = cardW - 60;
    float gh = cardH - 105;

    // Subtle Grid Lines
    setColor(t.cardBorder, 0.45f);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = 0; i <= 4; i++) {
        float yLine = gy + (gh / 4.0f) * i;
        glVertex2f(gx, yLine);
        glVertex2f(gx + gw, yLine);
    }
    glEnd();

    // Translucent Area Fill Under Curve
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i < GRAPH_POINTS; i++) {
        float xPos = gx + (gw / float(GRAPH_POINTS - 1)) * i;
        float yPos = gy + telemetryHistory[i] * gh;
        setColor(t.accent, 0.22f);
        glVertex2f(xPos, yPos);
        setColor(t.accent, 0.01f);
        glVertex2f(xPos, gy);
    }
    glEnd();

    // Crisp Waveform Line
    setColor(t.accent, 1.0f);
    glLineWidth(2.2f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i < GRAPH_POINTS; i++) {
        float xPos = gx + (gw / float(GRAPH_POINTS - 1)) * i;
        float yPos = gy + telemetryHistory[i] * gh;
        glVertex2f(xPos, yPos);
    }
    glEnd();

    // Live Leading Edge Dot
    float lastX = gx + gw;
    float lastY = gy + telemetryHistory.back() * gh;
    setColor(t.accent, 0.35f);
    drawCircle(lastX, lastY, 8.0f);
    setColor(t.textPrimary);
    drawCircle(lastX, lastY, 4.0f);
}

// ==========================================
// GLUT CALLBACKS & INTERACTION LOGIC
// ==========================================
void display() {
    Theme& t = themes[currentThemeIdx];
    glClearColor(t.bg.r, t.bg.g, t.bg.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    renderHeader();
    renderControlPanel();
    renderRadialGaugeCard();
    renderWaveformCard();

    glutSwapBuffers();
}

void updateTimer(int value) {
    simTime += 0.016f;

    // 1. Smoothly animate toggle switches
    for (auto& sw : toggles) {
        float target = sw.state ? 1.0f : 0.0f;
        sw.animProgress = lerp(sw.animProgress, target, 0.18f);
    }

    // 2. Calculate target load from slider + active toggles
    float activeBonus = 0.0f;
    if (toggles[0].state) activeBonus += 12.0f;
    if (toggles[3].state) activeBonus += 8.0f;
    targetLoad = std::min(100.0f, sliderValue * 80.0f + activeBonus);
    displayedLoad = lerp(displayedLoad, targetLoad, 0.10f);

    // 3. Push new procedural telemetry sample every 3 frames
    static int frameCounter = 0;
    if (++frameCounter % 3 == 0) {
        float base = displayedLoad / 100.0f;
        float wave = 0.08f * sinf(simTime * 5.0f) + 0.04f * cosf(simTime * 11.3f);
        float sample = std::max(0.05f, std::min(0.95f, base * 0.85f + wave));
        telemetryHistory.erase(telemetryHistory.begin());
        telemetryHistory.push_back(sample);
    }

    glutPostRedisplay();
    glutTimerFunc(16, updateTimer, 0); // ~60 FPS
}

void layoutThemeButtons() {
    themeButtons.clear();
    float btnW = 115.0f;
    float btnH = 28.0f;
    float startX = winWidth - 50.0f - (3 * (btnW + 10.0f));
    float y = winHeight - 71.0f;
    for (int i = 0; i < 3; i++) {
        themeButtons.push_back({i, startX + i * (btnW + 10.0f), y, btnW, btnH, false});
    }
}

void reshape(int w, int h) {
    winWidth = std::max(900, w);
    winHeight = std::max(600, h);
    glViewport(0, 0, winWidth, winHeight);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, winWidth, 0, winHeight);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    layoutThemeButtons();
}

void updateSliderFromMouse(int x) {
    float norm = (float(x) - sliderX) / sliderW;
    sliderValue = std::max(0.0f, std::min(1.0f, norm));
}

void mouseClick(int button, int state, int x, int y) {
    int glY = winHeight - y; // Invert Y for OpenGL coordinates

    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        // Check Theme Buttons
        for (auto& btn : themeButtons) {
            if (x >= btn.x && x <= btn.x + btn.w && glY >= btn.y && glY <= btn.y + btn.h) {
                currentThemeIdx = btn.themeIndex;
                return;
            }
        }

        // Check Toggle Switches (entire row is clickable for good UX)
        for (auto& sw : toggles) {
            if (x >= 45 && x <= 375 && glY >= sw.y - 14 && glY <= sw.y + 40) {
                sw.state = !sw.state;
                return;
            }
        }

        // Check Slider Hitbox
        if (x >= sliderX - 15 && x <= sliderX + sliderW + 15 &&
            glY >= sliderY - 15 && glY <= sliderY + sliderH + 15) {
            isDraggingSlider = true;
            updateSliderFromMouse(x);
        }
    } else if (button == GLUT_LEFT_BUTTON && state == GLUT_UP) {
        isDraggingSlider = false;
    }
}

void mouseMotion(int x, int y) {
    if (isDraggingSlider) {
        updateSliderFromMouse(x);
    }
}

void passiveMotion(int x, int y) {
    int glY = winHeight - y;

    for (auto& btn : themeButtons) {
        btn.hovered = (x >= btn.x && x <= btn.x + btn.w && glY >= btn.y && glY <= btn.y + btn.h);
    }

    for (auto& sw : toggles) {
        sw.hovered = (x >= 45 && x <= 375 && glY >= sw.y - 14 && glY <= sw.y + 40);
    }

    isSliderHovered = (x >= sliderX - 15 && x <= sliderX + sliderW + 15 &&
                       glY >= sliderY - 15 && glY <= sliderY + sliderH + 15);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_MULTISAMPLE);
    glutInitWindowSize(winWidth, winHeight);
    glutCreateWindow("AetherOS - OpenGL UI/UX Telemetry Dashboard");

    layoutThemeButtons();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouseClick);
    glutMotionFunc(mouseMotion);
    glutPassiveMotionFunc(passiveMotion);
    glutTimerFunc(16, updateTimer, 0);

    glutMainLoop();
    return 0;
}