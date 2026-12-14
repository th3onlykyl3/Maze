// finalProject.c
// Tom Kelliher, 11/28/22
//
// This program demonstrates viewer movement.  It uses two viewports with
// entirely different views: an overhead view using an orthographic projection
// and an immersed view using perspective projection.
//
// This program models a 20x20 room with two internal dividing walls.


#define ESC 27

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <GL/glut.h>
// The IRIS RGB "library." gltx.c must be added to the project if used.
#include "gltx.h"

#define WORLD_MIN -50.0f
#define WORLD_MAX  50.0f
#define WORLD_SIZE 100.0f
#define WALL_HEIGHT 8.0f
#define EYE_Z       3.0f
#define PLAYER_RADIUS 1.1f
#define MAX_COLLIDERS 128

typedef struct {
    float minX, maxX, minY, maxY;
    float height;
    int isObstacle;
} AABB;

typedef struct {
    float x, y, z, radius;
    float vx, vy;
    float rotAngle;
    float axisX, axisY;
    float color[3];
} RollingSphere;

// This 1 X 1 X 1 cube is used to render the walls, by appropriate scaling.
// It is centered at the origin in X and Y, with its base sitting on the
// Z = 0 plane.
GLfloat cube[][3] =
{ {-0.5, -0.5, 0.0}, { 0.5, -0.5, 0.0},
  { 0.5,  0.5, 0.0}, {-0.5,  0.5, 0.0},
  {-0.5, -0.5, 1.0}, { 0.5, -0.5, 1.0},
  { 0.5,  0.5, 1.0}, {-0.5,  0.5, 1.0}
};

// Various colors.
GLfloat red[]     = {0.80f, 0.15f, 0.15f};
GLfloat green[]   = {0.15f, 0.75f, 0.25f};
GLfloat blue[]    = {0.20f, 0.40f, 0.85f};
GLfloat magenta[] = {0.55f, 0.25f, 0.55f};
GLfloat white[]   = {0.82f, 0.82f, 0.82f};
GLfloat black[]   = {0.05f, 0.05f, 0.05f};
GLfloat yellow[]  = {0.95f, 0.85f, 0.20f};
GLfloat brown[]   = {0.62f, 0.38f, 0.16f};
GLfloat orange[]  = {0.95f, 0.50f, 0.10f};
GLfloat cyan[]    = {0.15f, 0.75f, 0.90f};
GLfloat zombieGreen[] = {0.25f, 0.85f, 0.30f};

// This 1 X 1 square, centered at the origin in X and Y and within the
// Z = 0 plane is used to render the viewer's position, the floor, and the
// ceiling using appropriate scaling.
GLfloat square[][3] =
{ {-0.5, -0.5, 0.0}, { 0.5, -0.5, 0.0},
  { 0.5,  0.5, 0.0}, {-0.5,  0.5, 0.0}
};

// Window IDs and initial dimensions.
int mainWindow = 0;
int overheadWindow = 0;
int width = 800;
int height = 600;
int overheadSize = 340;

// Constants necessary for rotating the viewer.
const float PI = 3.14159265f;
const float ROTATE = 6.2831853f / 16.0f; // 1/16th of a complete revolution (22.5 deg)
const float MOVE_SPEED = 14.0f;

// Viewer state.
GLfloat viewerTheta = 1.5707963f;            // Initially looking along +Y
GLfloat viewerPosition[] = {-35.0f, -35.0f, EYE_Z};

// Colliders (walls + obstacles)
AABB colliders[MAX_COLLIDERS];
int numColliders = 0;

// Two rolling spheres
RollingSphere spheres[2];

// Zombie state (slowly follows viewer, passes through walls)
float zombieX = 35.0f;
float zombieY = 35.0f;
float zombieRadius = 1.3f;
float zombieSpeed = 4.2f;

// Game & input state
int gameOver = 0;
int keysDown[256] = {0};
int prevTimeMs = 0;

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void addColliderBox(float cx, float cy, float sx, float sy, float h, int isObstacle) {
    if (numColliders >= MAX_COLLIDERS) return;
    AABB b;
    b.minX = cx - sx * 0.5f;
    b.maxX = cx + sx * 0.5f;
    b.minY = cy - sy * 0.5f;
    b.maxY = cy + sy * 0.5f;
    b.height = h;
    b.isObstacle = isObstacle;
    colliders[numColliders++] = b;
}

static void initMazeAndObjects(void) {
    numColliders = 0;

    // Outer 100 x 100 boundary walls [-50, 50]
    addColliderBox(0.0f,  50.0f, 102.0f, 2.0f, WALL_HEIGHT, 0); // North
    addColliderBox(0.0f, -50.0f, 102.0f, 2.0f, WALL_HEIGHT, 0); // South
    addColliderBox(-50.0f, 0.0f, 2.0f, 102.0f, WALL_HEIGHT, 0); // West
    addColliderBox( 50.0f, 0.0f, 2.0f, 102.0f, WALL_HEIGHT, 0); // East

    // Internal dividing walls creating multiple rooms with doorways
    // Horizontal divider at Y = 0 with gaps at X in [-32, -22] and [22, 32]
    addColliderBox(-41.0f, 0.0f, 18.0f, 2.0f, WALL_HEIGHT, 0);
    addColliderBox(  0.0f, 0.0f, 44.0f, 2.0f, WALL_HEIGHT, 0);
    addColliderBox( 41.0f, 0.0f, 18.0f, 2.0f, WALL_HEIGHT, 0);

    // Vertical divider at X = 0 with gaps at Y in [-28, -18] and [18, 28]
    addColliderBox(0.0f, -39.0f, 2.0f, 22.0f, WALL_HEIGHT, 0);
    addColliderBox(0.0f,   0.0f, 2.0f, 36.0f, WALL_HEIGHT, 0);
    addColliderBox(0.0f,  39.0f, 2.0f, 22.0f, WALL_HEIGHT, 0);

    // Extension 2: Obstacles inside each of the 4 rooms
    // SW room [-50..0, -50..0]
    addColliderBox(-38.0f, -18.0f, 4.0f, 4.0f, 3.5f, 1);
    addColliderBox(-18.0f, -35.0f, 5.0f, 3.5f, 3.0f, 1);
    // NW room [-50..0, 0..50]
    addColliderBox(-36.0f,  22.0f, 4.5f, 4.5f, 3.5f, 1);
    addColliderBox(-18.0f,  34.0f, 4.0f, 4.0f, 3.0f, 1);
    // SE room [0..50, -50..0]
    addColliderBox( 20.0f, -20.0f, 4.5f, 4.5f, 3.5f, 1);
    addColliderBox( 36.0f, -36.0f, 4.0f, 4.0f, 3.0f, 1);
    // NE room [0..50, 0..50]
    addColliderBox( 20.0f,  22.0f, 4.0f, 4.5f, 3.5f, 1);
    addColliderBox( 36.0f,  34.0f, 4.5f, 4.0f, 3.0f, 1);

    // Two rolling spheres around the maze
    spheres[0].x = -25.0f;
    spheres[0].y = -25.0f;
    spheres[0].z = 2.0f;
    spheres[0].radius = 2.0f;
    spheres[0].vx = 7.5f;
    spheres[0].vy = 5.0f;
    spheres[0].rotAngle = 0.0f;
    spheres[0].axisX = 0.0f;
    spheres[0].axisY = 1.0f;
    spheres[0].color[0] = orange[0]; spheres[0].color[1] = orange[1]; spheres[0].color[2] = orange[2];

    spheres[1].x = 25.0f;
    spheres[1].y = 25.0f;
    spheres[1].z = 2.2f;
    spheres[1].radius = 2.2f;
    spheres[1].vx = -6.5f;
    spheres[1].vy = 7.0f;
    spheres[1].rotAngle = 0.0f;
    spheres[1].axisX = 1.0f;
    spheres[1].axisY = 0.0f;
    spheres[1].color[0] = cyan[0]; spheres[1].color[1] = cyan[1]; spheres[1].color[2] = cyan[2];

    // Reset viewer and zombie
    viewerPosition[0] = -35.0f;
    viewerPosition[1] = -35.0f;
    viewerPosition[2] = EYE_Z;
    viewerTheta = PI * 0.5f;

    zombieX = 35.0f;
    zombieY = 35.0f;
    gameOver = 0;
}

// Extension 3: Circle-vs-AABB collision with sliding response
static void resolveCircleCollisions(float *x, float *y, float radius) {
    int i;
    *x = clampf(*x, WORLD_MIN + radius + 1.1f, WORLD_MAX - radius - 1.1f);
    *y = clampf(*y, WORLD_MIN + radius + 1.1f, WORLD_MAX - radius - 1.1f);

    for (i = 0; i < numColliders; ++i) {
        AABB b = colliders[i];
        float cx = clampf(*x, b.minX, b.maxX);
        float cy = clampf(*y, b.minY, b.maxY);
        float dx = *x - cx;
        float dy = *y - cy;
        float d2 = dx * dx + dy * dy;

        if (d2 < radius * radius) {
            float d = sqrtf(d2);
            if (d > 1e-5f) {
                float overlap = radius - d;
                *x += (dx / d) * overlap;
                *y += (dy / d) * overlap;
            } else {
                float penL = fabsf(*x - b.minX);
                float penR = fabsf(b.maxX - *x);
                float penB = fabsf(*y - b.minY);
                float penT = fabsf(b.maxY - *y);
                float minPen = penL;
                if (penR < minPen) minPen = penR;
                if (penB < minPen) minPen = penB;
                if (penT < minPen) minPen = penT;

                if (minPen == penL) *x = b.minX - radius;
                else if (minPen == penR) *x = b.maxX + radius;
                else if (minPen == penB) *y = b.minY - radius;
                else *y = b.maxY + radius;
            }
        }
    }
}

// Extension 6: Configure fixed light (GL_LIGHT0) and moving light (GL_LIGHT1)
static void setupLighting(void) {
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    // Fixed world overhead light
    glEnable(GL_LIGHT0);
    GLfloat l0Amb[] = {0.22f, 0.22f, 0.25f, 1.0f};
    GLfloat l0Dif[] = {0.75f, 0.75f, 0.72f, 1.0f};
    GLfloat l0Pos[] = {0.0f, 0.0f, 35.0f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, l0Amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, l0Dif);
    glLightfv(GL_LIGHT0, GL_POSITION, l0Pos);

    // Moving lantern/light carried with the viewer
    glEnable(GL_LIGHT1);
    GLfloat l1Amb[] = {0.10f, 0.10f, 0.10f, 1.0f};
    GLfloat l1Dif[] = {1.0f, 0.90f, 0.65f, 1.0f};
    GLfloat l1Pos[] = {
        viewerPosition[0] + cosf(viewerTheta) * 1.5f,
        viewerPosition[1] + sinf(viewerTheta) * 1.5f,
        viewerPosition[2] + 1.2f,
        1.0f
    };
    glLightfv(GL_LIGHT1, GL_AMBIENT, l1Amb);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, l1Dif);
    glLightfv(GL_LIGHT1, GL_POSITION, l1Pos);
    glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.015f);
    glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.002f);
}

//
// polygon renders a polygon:
//    polygon: name of the vertex list.
//    a, b, c, d: indices of the vertex list vertices to be rendered.
//    color: the color vector.
//
void polygon(GLfloat polygon[][3], int a, int b, int c, int d,
             GLfloat *color)
{
   glPushAttrib(GL_ALL_ATTRIB_BITS);
   glBegin(GL_POLYGON);
      glColor3fv(color);
      glVertex3fv(polygon[a]);
      glVertex3fv(polygon[b]);
      glVertex3fv(polygon[c]);
      glVertex3fv(polygon[d]);
   glEnd();
   glPopAttrib();
}

//
// colorCube renders a cube.
//
void colorCube(GLfloat cube[][3], GLfloat *color)
{
   polygon(cube,0,3,2,1,color);
   polygon(cube,2,3,7,6,color);
   polygon(cube,0,4,7,3,color);
   polygon(cube,1,2,6,5,color);
   polygon(cube,4,5,6,7,color);
   polygon(cube,0,1,5,4,color);
}

//
// room renders the 100 x 100 floor, maze walls, and room obstacles.
//
void room(void)
{
    int i;

    // Render 100 x 100 floor.
    glPushMatrix();
    glScalef(WORLD_SIZE, WORLD_SIZE, 1.0f);
    polygon(square, 0, 1, 2, 3, white);
    glPopMatrix();

    // Render walls and room obstacles from collider list.
    for (i = 0; i < numColliders; ++i) {
        AABB b = colliders[i];
        float cx = 0.5f * (b.minX + b.maxX);
        float cy = 0.5f * (b.minY + b.maxY);
        float sx = b.maxX - b.minX;
        float sy = b.maxY - b.minY;
        GLfloat *col = b.isObstacle ? brown : blue;

        glPushMatrix();
        glTranslatef(cx, cy, 0.0f);
        glScalef(sx, sy, b.height);
        colorCube(cube, col);
        glPopMatrix();
    }
}

// Extension 2: Draw two rolling spheres
static void drawRollingSpheres(void) {
    int i;
    for (i = 0; i < 2; ++i) {
        RollingSphere s = spheres[i];
        glPushMatrix();
        glTranslatef(s.x, s.y, s.z);
        glRotatef(s.rotAngle, s.axisX, s.axisY, 0.0f);
        glColor3fv(s.color);
        glutSolidSphere(s.radius, 20, 20);
        glPopMatrix();
    }
}

// Extension 5: Draw zombie
static void drawZombie(void) {
    glPushMatrix();
    glTranslatef(zombieX, zombieY, 0.0f);

    // Body
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 2.2f);
    glScalef(1.4f, 1.0f, 2.4f);
    colorCube(cube, zombieGreen);
    glPopMatrix();

    // Head
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 5.1f);
    glColor3fv(green);
    glutSolidSphere(0.75, 16, 16);
    glPopMatrix();

    glPopMatrix();
}

static void drawBitmapString(float x, float y, const char *str) {
    glRasterPos2f(x, y);
    while (*str) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *str);
        ++str;
    }
}

// Main Immersed View display callback
void display(void)
{
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);
    if (h <= 0) h = 1;

    glViewport(0, 0, w, h);
    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    setupLighting();

    // Immersed perspective projection
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(85.0, (double)w / (double)h, 0.1, 220.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(viewerPosition[0], viewerPosition[1], viewerPosition[2],
              viewerPosition[0] + cosf(viewerTheta),
              viewerPosition[1] + sinf(viewerTheta),
              viewerPosition[2],
              0.0, 0.0, 1.0);

    room();
    drawRollingSpheres();
    drawZombie();

    // Render ceiling in immersed view
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, WALL_HEIGHT);
    glScalef(WORLD_SIZE, WORLD_SIZE, 1.0f);
    polygon(square, 0, 1, 2, 3, magenta);
    glPopMatrix();

    if (gameOver) {
        glDisable(GL_LIGHTING);
        glDisable(GL_DEPTH_TEST);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(0.0, (double)w, 0.0, (double)h);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        glColor3f(1.0f, 0.15f, 0.15f);
        drawBitmapString(w * 0.5f - 140.0f, h * 0.5f + 12.0f, "GAME OVER - Zombie caught you!");
        glColor3f(1.0f, 1.0f, 1.0f);
        drawBitmapString(w * 0.5f - 95.0f, h * 0.5f - 16.0f, "Press 'R' to play again.");
    }

    glutSwapBuffers();
}

// Second Window: Overhead View + Look Direction Indicator (Extensions 1 & 4)
void displayOverhead(void)
{
    int i, k;
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);
    if (h <= 0) h = 1;

    glViewport(0, 0, w, h);
    glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-55.0, 55.0, -55.0, 55.0, -10.0, 10.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Floor
    glColor3f(0.20f, 0.22f, 0.26f);
    glBegin(GL_QUADS);
        glVertex2f(WORLD_MIN, WORLD_MIN);
        glVertex2f(WORLD_MAX, WORLD_MIN);
        glVertex2f(WORLD_MAX, WORLD_MAX);
        glVertex2f(WORLD_MIN, WORLD_MAX);
    glEnd();

    // Walls & room obstacles
    for (i = 0; i < numColliders; ++i) {
        AABB b = colliders[i];
        if (b.isObstacle) glColor3fv(brown);
        else glColor3fv(blue);

        glBegin(GL_QUADS);
            glVertex2f(b.minX, b.minY);
            glVertex2f(b.maxX, b.minY);
            glVertex2f(b.maxX, b.maxY);
            glVertex2f(b.minX, b.maxY);
        glEnd();
    }

    // Two rolling spheres
    for (i = 0; i < 2; ++i) {
        glColor3fv(spheres[i].color);
        glBegin(GL_TRIANGLE_FAN);
            glVertex2f(spheres[i].x, spheres[i].y);
            for (k = 0; k <= 18; ++k) {
                float a = 6.2831853f * (float)k / 18.0f;
                glVertex2f(spheres[i].x + cosf(a) * spheres[i].radius,
                          spheres[i].y + sinf(a) * spheres[i].radius);
            }
        glEnd();
    }

    // Zombie marker
    glColor3fv(zombieGreen);
    glBegin(GL_TRIANGLE_FAN);
        glVertex2f(zombieX, zombieY);
        for (k = 0; k <= 16; ++k) {
            float a = 6.2831853f * (float)k / 16.0f;
            glVertex2f(zombieX + cosf(a) * (zombieRadius + 0.6f),
                      zombieY + sinf(a) * (zombieRadius + 0.6f));
        }
    glEnd();

    // Viewer look-direction wedge and pointer (Extension 4)
    float vx = viewerPosition[0];
    float vy = viewerPosition[1];
    float dx = cosf(viewerTheta);
    float dy = sinf(viewerTheta);
    float lx = cosf(viewerTheta - 0.35f);
    float ly = sinf(viewerTheta - 0.35f);
    float rx = cosf(viewerTheta + 0.35f);
    float ry = sinf(viewerTheta + 0.35f);

    glColor3fv(yellow);
    glBegin(GL_TRIANGLES);
        glVertex2f(vx, vy);
        glVertex2f(vx + lx * 10.0f, vy + ly * 10.0f);
        glVertex2f(vx + rx * 10.0f, vy + ry * 10.0f);
    glEnd();

    glLineWidth(3.0f);
    glColor3fv(red);
    glBegin(GL_LINES);
        glVertex2f(vx, vy);
        glVertex2f(vx + dx * 12.0f, vy + dy * 12.0f);
    glEnd();
    glLineWidth(1.0f);

    glPointSize(8.0f);
    glColor3fv(white);
    glBegin(GL_POINTS);
        glVertex2f(vx, vy);
    glEnd();

    glutSwapBuffers();
}

static void updateWorld(float dt) {
    int i, c;
    if (gameOver) return;

    float fwdX = cosf(viewerTheta);
    float fwdY = sinf(viewerTheta);
    float rightX = sinf(viewerTheta);
    float rightY = -cosf(viewerTheta);

    float moveFwd = 0.0f;
    float moveRight = 0.0f;
    if (keysDown['w'] || keysDown['W']) moveFwd += 1.0f;
    if (keysDown['s'] || keysDown['S']) moveFwd -= 1.0f;
    if (keysDown['d'] || keysDown['D']) moveRight += 1.0f;
    if (keysDown['a'] || keysDown['A']) moveRight -= 1.0f;

    viewerPosition[0] += (fwdX * moveFwd + rightX * moveRight) * MOVE_SPEED * dt;
    viewerPosition[1] += (fwdY * moveFwd + rightY * moveRight) * MOVE_SPEED * dt;
    resolveCircleCollisions(&viewerPosition[0], &viewerPosition[1], PLAYER_RADIUS);

    // Update rolling spheres
    for (i = 0; i < 2; ++i) {
        RollingSphere *s = &spheres[i];
        float oldX = s->x;
        float oldY = s->y;

        s->x += s->vx * dt;
        s->y += s->vy * dt;

        if (s->x - s->radius < WORLD_MIN + 1.0f) {
            s->x = WORLD_MIN + 1.0f + s->radius;
            s->vx = fabsf(s->vx);
        } else if (s->x + s->radius > WORLD_MAX - 1.0f) {
            s->x = WORLD_MAX - 1.0f - s->radius;
            s->vx = -fabsf(s->vx);
        }

        if (s->y - s->radius < WORLD_MIN + 1.0f) {
            s->y = WORLD_MIN + 1.0f + s->radius;
            s->vy = fabsf(s->vy);
        } else if (s->y + s->radius > WORLD_MAX - 1.0f) {
            s->y = WORLD_MAX - 1.0f - s->radius;
            s->vy = -fabsf(s->vy);
        }

        for (c = 0; c < numColliders; ++c) {
            AABB b = colliders[c];
            float cx = clampf(s->x, b.minX, b.maxX);
            float cy = clampf(s->y, b.minY, b.maxY);
            float dx = s->x - cx;
            float dy = s->y - cy;
            float d2 = dx * dx + dy * dy;
            if (d2 < s->radius * s->radius) {
                float d = sqrtf(d2);
                if (d > 1e-5f) {
                    float nx = dx / d;
                    float ny = dy / d;
                    s->x += nx * (s->radius - d);
                    s->y += ny * (s->radius - d);
                    float vn = s->vx * nx + s->vy * ny;
                    if (vn < 0.0f) {
                        s->vx -= 2.0f * vn * nx;
                        s->vy -= 2.0f * vn * ny;
                    }
                }
            }
        }

        float dist = hypotf(s->x - oldX, s->y - oldY);
        if (dist > 1e-5f) {
            float ang = atan2f(s->y - oldY, s->x - oldX);
            s->axisX = -sinf(ang);
            s->axisY = cosf(ang);
            s->rotAngle += (dist / s->radius) * (180.0f / PI);
            if (s->rotAngle > 360.0f) s->rotAngle -= 360.0f;
        }
    }

    // Extension 5: Zombie slowly follows viewer and passes through walls
    float zx = viewerPosition[0] - zombieX;
    float zy = viewerPosition[1] - zombieY;
    float zDist = hypotf(zx, zy);
    if (zDist > 1e-4f) {
        zombieX += (zx / zDist) * zombieSpeed * dt;
        zombieY += (zy / zDist) * zombieSpeed * dt;
    }

    if (zDist < (PLAYER_RADIUS + zombieRadius)) {
        gameOver = 1;
    }
}

static void tick(int value) {
    (void)value;
    int now = glutGet(GLUT_ELAPSED_TIME);
    if (prevTimeMs == 0) prevTimeMs = now;
    float dt = (float)(now - prevTimeMs) / 1000.0f;
    prevTimeMs = now;
    if (dt > 0.05f) dt = 0.05f;

    updateWorld(dt);

    glutSetWindow(mainWindow);
    glutPostRedisplay();
    glutSetWindow(overheadWindow);
    glutPostRedisplay();

    glutTimerFunc(16, tick, 0);
}

void reshape(int w, int h)
{
    width = w;
    height = h;
    glutPostRedisplay();
}

// Extension 4: Left/Right arrows rotate by 1/16th of a turn
void special(int key, int x, int y)
{
    (void)x; (void)y;
    if (gameOver) return;

    switch (key)
    {
    case GLUT_KEY_LEFT:
        viewerTheta += ROTATE;
        break;

    case GLUT_KEY_RIGHT:
        viewerTheta -= ROTATE;
        break;

    case GLUT_KEY_UP:
        viewerPosition[0] += cosf(viewerTheta) * 1.5f;
        viewerPosition[1] += sinf(viewerTheta) * 1.5f;
        resolveCircleCollisions(&viewerPosition[0], &viewerPosition[1], PLAYER_RADIUS);
        break;

    case GLUT_KEY_DOWN:
        viewerPosition[0] -= cosf(viewerTheta) * 1.5f;
        viewerPosition[1] -= sinf(viewerTheta) * 1.5f;
        resolveCircleCollisions(&viewerPosition[0], &viewerPosition[1], PLAYER_RADIUS);
        break;

    default:
        return;
    }

    while (viewerTheta >= 2.0f * PI) viewerTheta -= 2.0f * PI;
    while (viewerTheta < 0.0f) viewerTheta += 2.0f * PI;

    glutSetWindow(mainWindow);
    glutPostRedisplay();
    glutSetWindow(overheadWindow);
    glutPostRedisplay();
}

void keyboard(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    keysDown[key] = 1;

    switch (key)
    {
    case ESC:
        exit(0);
        break;

    case 'r':
    case 'R':
        initMazeAndObjects();
        break;

    default:
        break;
    }
}

void keyboardUp(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    keysDown[key] = 0;
}

int main(int argc, char *argv[])
{
   setvbuf(stdout, (char *)NULL, _IONBF, 0);
   setvbuf(stderr, (char *)NULL, _IONBF, 0);
   glutInit(&argc, argv);

   // Main Immersed View Window
   glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
   glutInitWindowSize(width, height);
   glutInitWindowPosition(50, 50);
   mainWindow = glutCreateWindow(" Final Project");
   glutReshapeFunc(reshape);
   glutDisplayFunc(display);
   glutSpecialFunc(special);
   glutKeyboardFunc(keyboard);
   glutKeyboardUpFunc(keyboardUp);

   // Second Window for Overhead View (Extension 1)
   glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
   glutInitWindowSize(overheadSize, overheadSize);
   glutInitWindowPosition(870, 50);
   overheadWindow = glutCreateWindow("Overhead View");
   glutDisplayFunc(displayOverhead);
   glutSpecialFunc(special);
   glutKeyboardFunc(keyboard);
   glutKeyboardUpFunc(keyboardUp);

   initMazeAndObjects();
   prevTimeMs = glutGet(GLUT_ELAPSED_TIME);
   glutTimerFunc(16, tick, 0);

   glutMainLoop();

   return 0;
}
