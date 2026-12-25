/* SPDX-License-Identifier: MIT - A turning cube in OpenGL ES 2. Drag to turn it; it turns by itself otherwise. */
#include <GLES2/gl2.h>
#include <math.h>
#include <stdio.h>
#include <synkit/gfx.h>
#include <synkit/synkit.h>

static const char *vertex_code =
    "attribute vec3 at; attribute vec3 tint; uniform mat4 view; varying vec3 colour;\n"
    "void main() { colour = tint; gl_Position = view * vec4(at, 1.0); }\n";
static const char *fragment_code =
    "precision mediump float;\n"
    "varying vec3 colour;\n"
    "void main() { gl_FragColor = vec4(colour, 1.0); }\n";

static GLuint shader(GLenum type, const char *code) {
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &code, 0);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char text[500] = ""; glGetShaderInfoLog(s, sizeof text, 0, text); printf("shader: %s\n", text); }
    return s;
}

int main(void) {
    int width, height;
    synkit_car_start("cube");
    if (synkit_gfx_open(&width, &height)) return 1;
    printf("screen %dx%d\n", width, height);

    GLuint program = glCreateProgram();
    glAttachShader(program, shader(GL_VERTEX_SHADER, vertex_code));
    glAttachShader(program, shader(GL_FRAGMENT_SHADER, fragment_code));
    glBindAttribLocation(program, 0, "at");
    glBindAttribLocation(program, 1, "tint");
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) { printf("the shaders do not link\n"); return 1; }
    glUseProgram(program);
    GLint view = glGetUniformLocation(program, "view");

    /* six faces, two triangles each: position and colour */
    static float v[36][6];
    static const float colours[6][3] = {{.9f,.3f,.25f},{.95f,.6f,.2f},{.95f,.85f,.3f},{.3f,.75f,.45f},{.25f,.55f,.9f},{.6f,.4f,.85f}};
    static const int corner[6][2] = {{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
    for (int f = 0; f < 6; f++)
        for (int i = 0; i < 6; i++) {
            float *p = v[f * 6 + i], side = f % 2 ? 1 : -1;
            int axis = f / 2;
            p[axis] = side; p[(axis + 1) % 3] = corner[i][0] * side; p[(axis + 2) % 3] = corner[i][1];
            for (int c = 0; c < 3; c++) p[3 + c] = colours[f][c];
        }
    GLuint buffer;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void *)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void *)12);
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, width, height);
    glClearColor(.06f, .09f, .13f, 1);

    float a = .6f, b = .5f;
    int held = 0, x = 0, y = 0;
    for (;;) {
        synkit_touch t;
        while (synkit_gfx_touch(&t)) {
            if (t.type == SYNKIT_TOUCH_DOWN) printf("touch %d,%d\n", t.x, t.y);
            if (t.type == SYNKIT_TOUCH_MOVE && held) { a += (t.x - x) * .01f; b += (t.y - y) * .01f; }
            held = t.type != SYNKIT_TOUCH_UP;
            x = t.x; y = t.y;
        }
        if (!held) a += .012f;

        /* turn round y, then x; move 6 away; perspective */
        float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), zoom = 2.2f, near = 1, far = 20;
        float p = -(far + near) / (far - near), q = -2 * far * near / (far - near);
        float r[3][3] = {{ca, 0, sa}, {sb * sa, cb, -sb * ca}, {-cb * sa, sb, cb * ca}};
        float m[16];
        for (int c = 0; c < 3; c++) {
            m[c * 4] = r[0][c] * zoom * height / width; m[c * 4 + 1] = r[1][c] * zoom;
            m[c * 4 + 2] = r[2][c] * p; m[c * 4 + 3] = -r[2][c];
        }
        m[12] = m[13] = 0; m[14] = -6 * p + q; m[15] = 6;
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(view, 1, GL_FALSE, m);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        synkit_gfx_swap();
    }
}
