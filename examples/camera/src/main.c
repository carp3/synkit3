/* SPDX-License-Identifier: MIT
 * The rear view camera inside your own app, at any time, not only in reverse: flipping round in 3D like a card. Drag
 * to turn it by hand; tap for the next view: flipping, small picture, full screen;
 * the cross at the top right ends the app. Frames are green while live pictures arrive and
 * red when they do not; the bar in the small view is the speed. In reverse it is always the flat full-screen picture, and
 * the app stays in front of Ford's screen only as long as that is live (see synkit_gfx_stay_in_reverse). */
#include <GLES2/gl2.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <synkit/camera.h>
#include <synkit/gfx.h>
#include <synkit/synkit.h>

static const char *vertex_code =
    "attribute vec2 corner; uniform vec4 box; varying vec2 at;\n"      /* box: left, top, width, height; the screen is 0..1 */
    "void main() { at = corner; vec2 p = box.xy + corner * box.zw; gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0); }\n";
/* One texture pixel (r g b a) holds two picture pixels (U, left Y, V, right Y). BT.601 to RGB. */
static const char *picture_code =
    "precision highp float;\n"
    "varying vec2 at; uniform sampler2D picture;\n"
    "void main() {\n"
    "  vec4 t = texture2D(picture, at);\n"
    "  float y = 1.164 * ((fract(at.x * 360.0) < 0.5 ? t.g : t.a) - 0.0627), u = t.r - 0.502, v = t.b - 0.502;\n"
    "  gl_FragColor = vec4(y + 1.596 * v, y - 0.392 * u - 0.813 * v, y + 2.017 * u, 1.0);\n"
    "}\n";
static const char *colour_code = "precision mediump float;\nvarying vec2 at; uniform vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";

/* The card: the picture on both sides of a flat panel in 3D, with a frame. */
static const char *card_vertex_code =
    "attribute vec2 corner; attribute vec3 place; attribute float bright; uniform mat4 view; varying vec2 at; varying vec2 on; varying float light;\n"
    "void main() { on = corner; at = corner; light = bright; gl_Position = view * vec4(place, 1.0); }\n";
static const char *card_code =
    "precision highp float;\n"
    "varying vec2 at; varying vec2 on; varying float light; uniform sampler2D picture; uniform float live;\n"
    "void main() {\n"
    "  vec4 t = texture2D(picture, at);\n"
    "  float y = 1.164 * ((fract(at.x * 360.0) < 0.5 ? t.g : t.a) - 0.0627), u = t.r - 0.502, v = t.b - 0.502;\n"
    "  vec3 c = live > 0.5 ? vec3(y + 1.596 * v, y - 0.392 * u - 0.813 * v, y + 2.017 * u) : vec3(0.05);\n"
    "  vec2 edge = min(on, 1.0 - on);\n"
    "  if (edge.x < 0.012 || edge.y < 0.02) c = live > 0.5 ? vec3(0.2, 0.75, 0.3) : vec3(0.85, 0.25, 0.3);\n"
    "  gl_FragColor = vec4(c * light, 1.0);\n"
    "}\n";

static GLuint make_program(const char *vertex, const char *fragment) {
    const char *code[2] = {vertex, fragment};
    GLuint p = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        GLint ok = 0;
        glShaderSource(s, 1, &code[i], 0); glCompileShader(s); glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char text[500] = ""; glGetShaderInfoLog(s, sizeof text, 0, text); printf("shader: %s\n", text); }
        glAttachShader(p, s);
    }
    glBindAttribLocation(p, 0, "corner"); glBindAttribLocation(p, 1, "place"); glBindAttribLocation(p, 2, "bright");
    glLinkProgram(p);
    return p;
}
static GLuint plain, video;
static void box(GLuint program, float x, float y, float w, float h) {
    glUniform4f(glGetUniformLocation(program, "box"), x / 800, y / 480, w / 800, h / 480);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void fill(float x, float y, float w, float h, float r, float g, float b) {
    glUseProgram(plain); glUniform4f(glGetUniformLocation(plain, "colour"), r, g, b, 1); box(plain, x, y, w, h);
}

/* The exit button, at the top right in every view: a dark square with a cross; lighter while pressed. */
enum { EXIT_X = 728, EXIT_Y = 12, EXIT_SIZE = 60 };
static int on_exit_button(int x, int y) { return x >= EXIT_X - 12 && y < EXIT_Y + EXIT_SIZE + 12; }    /* easier to hit than it looks */
static void draw_exit_button(const float *corners, int pressed) {
    static const float cross[2][8] = {{.28f,.34f, .34f,.28f, .66f,.72f, .72f,.66f}, {.66f,.28f, .72f,.34f, .28f,.66f, .34f,.72f}};
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, corners);
    fill(EXIT_X, EXIT_Y, EXIT_SIZE, EXIT_SIZE, pressed ? .35f : .12f, pressed ? .42f : .16f, pressed ? .5f : .22f);
    for (int i = 0; i < 2; i++) {
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, cross[i]);
        fill(EXIT_X, EXIT_Y, EXIT_SIZE, EXIT_SIZE, 1, 1, 1);
    }
}

/* two sides, two triangles each: corner in the picture (2), place in space (3), brightness (1) */
static float sides[12][6];
static void make_card(void) {
    static const float corner[6][2] = {{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
    for (int f = 0; f < 2; f++)
        for (int i = 0; i < 6; i++) {
            float *p = sides[f * 6 + i], x = corner[i][0], y = corner[i][1];
            p[0] = x; p[1] = y;                                              /* y = 0 is the top of the picture */
            p[2] = (2 * x - 1) * (f ? -2.3f : 2.3f);                         /* the back is not mirrored: it reads normally too */
            p[3] = (1 - 2 * y) * 1.53f; p[4] = f ? -.01f : .01f;
            p[5] = f ? .8f : 1;
        }
}
/* turn round y by a, then round x by b; 6 away; perspective */
static void draw_card(GLuint program, float a, float b, int live, float shape) {
    float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), zoom = 2.4f, near = 1, far = 20;
    float p = -(far + near) / (far - near), q = -2 * far * near / (far - near), m[16];
    float r[3][3] = {{ca, 0, sa}, {sb * sa, cb, -sb * ca}, {-cb * sa, sb, cb * ca}};
    for (int c = 0; c < 3; c++) {
        m[c * 4] = r[0][c] * zoom / shape; m[c * 4 + 1] = r[1][c] * zoom; m[c * 4 + 2] = r[2][c] * p; m[c * 4 + 3] = -r[2][c];
    }
    m[12] = m[13] = 0; m[14] = -6 * p + q; m[15] = 6;
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "view"), 1, GL_FALSE, m);
    glUniform1f(glGetUniformLocation(program, "live"), live);
    glEnable(GL_DEPTH_TEST); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 24, sides[0]);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, sides[0] + 2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 24, sides[0] + 5);
    glDrawArrays(GL_TRIANGLES, 0, 12);
    glDisable(GL_DEPTH_TEST); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
}

enum { FLIPPING, SMALL, FULL, VIEWS };
int main(void) {
    static unsigned char picture[SYNKIT_CAMERA_BYTES];
    int width, height, view = FLIPPING, held = 0, leaving = 0, moved = 0, x = 0, y = 0, was_live = -1, was_reverse = -1, pictures = 0;
    float a = 0, b = 0;
    synkit_car_start("camera");
    if (synkit_gfx_open(&width, &height)) return 1;
    int asked = 0;
    synkit_camera_open();
    synkit_gfx_stay_in_reverse(1);

    plain = make_program(vertex_code, colour_code); video = make_program(vertex_code, picture_code);
    GLuint card = make_program(card_vertex_code, card_code);
    make_card();
    static const float corners[] = {0, 0, 1, 0, 0, 1, 1, 1};
    glEnableVertexAttribArray(0);
    GLuint texture; glGenTextures(1, &texture); glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SYNKIT_CAMERA_WIDTH / 2, SYNKIT_CAMERA_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glViewport(0, 0, width, height);
    glClearColor(.06f, .09f, .13f, 1);

    for (;;) {
        synkit_touch t;
        while (synkit_gfx_touch(&t)) {
            if (t.type == SYNKIT_TOUCH_DOWN && on_exit_button(t.x, t.y)) leaving = 1;
            else if (leaving) {
                if (t.type == SYNKIT_TOUCH_UP) {
                    leaving = 0;
                    /* the same as `synkit stop`: synkit_gfx_swap hides the window and ends the app, and the camera is switched off */
                    if (on_exit_button(t.x, t.y)) { printf("exit button\n"); raise(SIGTERM); }
                }
            }
            else if (t.type == SYNKIT_TOUCH_DOWN) { held = 1; moved = 0; }
            else {
                moved += abs(t.x - x) + abs(t.y - y);
                if (moved > 15) { a += (t.x - x) * .01f; b += (t.y - y) * .01f; }
                if (t.type == SYNKIT_TOUCH_UP) { held = 0; if (moved <= 15) view = (view + 1) % VIEWS; }
            }
            x = t.x; y = t.y;
        }
        if (!held) a -= .02f;                                                /* the right edge comes closer, the left one goes back */
        if (synkit_camera_frame(picture) == 1) {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SYNKIT_CAMERA_WIDTH / 2, SYNKIT_CAMERA_HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, picture);
            pictures++;
        }
        synkit_car car; synkit_car_get(&car);
        if (!asked && car.connected && synkit_camera_start() == 0) asked = 1;    /* switch the camera on; off again at the end by itself */
        int live = synkit_camera_live(), full = view == FULL || car.reverse == 1;      /* in reverse always the large picture */
        if (live != was_live || car.reverse != was_reverse) printf("%s, reverse %d, %d pictures so far\n", live ? "live" : "no picture", car.reverse, pictures);
        was_live = live; was_reverse = car.reverse;

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (!full && view == FLIPPING) {
            draw_card(card, a, b, live, (float)width / height);
            draw_exit_button(corners, leaving);
            synkit_gfx_swap();
            continue;
        }
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, corners);
        if (!full) {
            fill(134, 24, 532, 356, live ? .2f : .85f, live ? .75f : .25f, .3f);
            fill(140, 30, 520, 344, 0, 0, 0);
            fill(140, 410, 520, 30, .15f, .2f, .26f);
            if (car.speed > 0) fill(140, 410, car.speed < 130 ? car.speed * 4 : 520, 30, .16f, .55f, .88f);
        }
        if (live) {                                                          /* never show an old picture as if it were live */
            glUseProgram(video);
            if (full) box(video, 0, 0, 800, 480); else box(video, 140, 30, 520, 344);
        }
        draw_exit_button(corners, leaving);
        synkit_gfx_swap();
    }
}
