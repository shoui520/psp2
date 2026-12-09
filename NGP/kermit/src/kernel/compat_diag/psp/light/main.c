/*
 * ePSP MIPS 3D Dolphin lighting test (light.prx) - main loop, lighting & controls
 * Reconstructed from SceCompatDiagTest embedded ePSP DATA.PSP (module "light" v1.1).
 */

#define _MAIN_C_
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <psptypes.h>
#include <kernel.h>
#include <displaysvc.h>
#include <ctrlsvc.h>
#include <libgu.h>
#include <libgum.h>
#include "main.h"

SCE_MODULE_INFO(light, 0, 1, 1);

enum {
	GROUND_X_NUM        =    10,
	GROUND_Z_NUM        =    10,

	DIRECTION_VECTOR    =    0,
	POINT_VECTOR        =    1,
	SPOT_D_VECTOR       =    2,
	SPOT_P_VECTOR       =    3,

	DOLPHIN_NUM         =    4,

	HCNT_PER_V          =    286,
	                                 /* H count per V */

	DRAW_SPLINE         =    0,
	DRAW_POLYGON        =    1,

	COLOR_DARK          =    0,
	COLOR_BRIGHT        =    1,

	TURNING_OFF         =    0,
	TURNING_ON          =    1,

	LIGHT_COLOR_WHITE   =    0,
	LIGHT_COLOR_RGB     =    1
};

/* Light color information  */
typedef struct {
	const unsigned int ambient;
	const unsigned int diffuse;
	const unsigned int specular;
} LIGHT_COLOR;

/* Light information (common)  */
typedef struct {
	const int id;
	const char name[20];
	const int light;
	                    /* Light */
	int flag;
	                    /* Enabled/disabled  */
	LIGHT_COLOR color[2];
} LIGHT_INFO;

/* Directional light source  */
typedef struct {
	LIGHT_INFO linfo;
	float angle;
	                    /* Direction angle  */
} LIGHT_DIRECTION_INFO;

/* Point light source  */
typedef struct {
	LIGHT_INFO linfo;
	float angle;
	                    /* Position angle (angle from origin in xz plane)  */
	float height;
	                    /* Height */
} LIGHT_POINT_INFO;

/* Spot light */
typedef struct {
	LIGHT_INFO linfo;
	float angle;
	                    /* Position angle (angle from origin in xz plane)  */
	float direction;
	                    /* Direction  */
} LIGHT_SPOT_INFO;

/* Directional light source  */
static LIGHT_DIRECTION_INFO s_direction_info = {
	{
		LIGHT_ID_DIRECTION, "Direction", SCEGU_LIGHT0, LIGHT_ON,
		{
			{0x00404040, 0x00ffffff, 0x00808080},
			{0x00400000, 0x00ff8080, 0x00800000},
		},
	},
	0.0f,
};

/* Point light source  */
static LIGHT_POINT_INFO s_point_info = {
	{
		LIGHT_ID_POINT, "Point", SCEGU_LIGHT1, LIGHT_ON,
		{
			{0x00404040, 0x00ffffff, 0x00808080},
			{0x00004000, 0x0080ff80, 0x00008000},
		},
	},
	90.0f, 20.0f,
};

/* Spot light  */
static LIGHT_SPOT_INFO s_spot_info = {
	{
		LIGHT_ID_SPOT, "Spot", SCEGU_LIGHT2, LIGHT_ON,
		{
			{0x00404040, 0x00ffffff, 0x00808080},
			{0x00000040, 0x008080ff, 0x00000080},
		},
	},
	270.0f, 330.0f,
};

static LIGHT_INFO *s_lights[LIGHT_MAX] = {
	&s_direction_info.linfo,
	&s_point_info.linfo,
	&s_spot_info.linfo,
};

/* Display list */
static char s_disp_list[0x10000] __attribute__((aligned(64)));
static ScePspFMatrix4 s_matrix_stack[4 + 4 + 8 + 0];

/* Ground coordinate data  */
static ScePspFVector3 s_ground[GROUND_X_NUM * GROUND_Z_NUM];

/* Rotation angle and translation distance of all objects  */
static float s_all_rot_x = 0.0f;
static float s_all_rot_y = 0.0f;
static float s_all_trans_z = -55.0f;
/* Rotation angle  */
static float s_obj_rot_y = 0.0f;
/* Flag representing whether or not to rotate light  */
static int s_turn_flag = TURNING_ON;
/* Light color  */
static int s_light_color = LIGHT_COLOR_WHITE;
/* Information about whether or not to display each light  */
static int s_now_ctrl = LIGHT_ID_DIRECTION;
static int s_spline_polygon = DRAW_SPLINE;

/* Rotate around x axis  */
static void vec_rotate_X(ScePspFVector3 *xyz, float rad)
{
	float y, z;
	y = xyz->y * cosf(rad) - xyz->z * sinf(rad);
	z = xyz->y * sinf(rad) + xyz->z * cosf(rad);
	xyz->y = y;
	xyz->z = z;
}

/* Rotate around y axis  */
static void vec_rotate_Y(ScePspFVector3 *xyz, float rad)
{
	float x, z;
	x =  xyz->x * cosf(rad) + xyz->z * sinf(rad);
	z = -xyz->x * sinf(rad) + xyz->z * cosf(rad);
	xyz->x = x;
	xyz->z = z;
}

/* Shine light */
static inline void show_light_process(void)
{
	/* Calculate viewpoint movement performed by draw_frame() (specify light source coordinates in World coordinates)  */
	/* Directional light source  */
	{
		/* Initial value of directional light source direction vector  */
		ScePspFVector3 dir = {0.0f, 0.0f, 1.0f};
		/* Viewpoint rotational movement 2 + directional light source angular rotation  */
		vec_rotate_Y(&dir, SCEGU_RAD(s_all_rot_x + s_direction_info.angle));
		/* Viewpoint rotational movement 1  */
		vec_rotate_X(&dir, SCEGU_RAD(s_all_rot_y));
		sceGuLight(LIGHT_ID_DIRECTION, SCEGU_LIGHT_DIRECTION,
			SCEGU_DIFFUSE_AND_SPECULAR, &dir);
	}

	/* Point light source  */
	{
		/* Point light source position initial value  */
		ScePspFVector3 pos = {0.0f, s_point_info.height, 10.0f};
		/* Viewpoint rotational movement 2 + point light source position rotation around Y axis  */
		vec_rotate_Y(&pos, SCEGU_RAD(s_all_rot_x + s_point_info.angle));
		/* Viewpoint parallel movement 2  */
		pos.y += -15.0f;
		/* Viewpoint rotational movement 1  */
		vec_rotate_X(&pos, SCEGU_RAD(s_all_rot_y));
		/* Viewpoint parallel movement 1  */
		pos.z += s_all_trans_z;
		sceGuLight(LIGHT_ID_POINT, SCEGU_LIGHT_POINT,
			SCEGU_DIFFUSE_AND_SPECULAR, &pos);
	}

	/* Spot light  */
	{
		{
			/* Spot light position initial value  */
			ScePspFVector3 pos = {0.0f, 25.0f, 20.0f};
			/* Viewpoint rotational movement 2  */
			vec_rotate_Y(&pos, SCEGU_RAD(s_all_rot_x + s_spot_info.angle));
			/* Viewpoint parallel movement 2  */
			pos.y += -15.0f;
			/* Viewpoint rotational movement 1  */
			vec_rotate_X(&pos, SCEGU_RAD(s_all_rot_y));
			/* Viewpoint parallel movement 1  */
			pos.z += s_all_trans_z;
			sceGuLight(LIGHT_ID_SPOT, SCEGU_LIGHT_SPOT,
				SCEGU_DIFFUSE_AND_SPECULAR, &pos);
		}
		{
			/* Spot light direction vector initial value  */
			ScePspFVector3 dir = {0.0f, 0.0f, 1.0f};
			/* Spot light direction rotation  */
			vec_rotate_X(&dir, SCEGU_RAD(s_spot_info.direction));
			/* Viewpoint rotational movement 2  */
			vec_rotate_Y(&dir, SCEGU_RAD(s_all_rot_x + s_spot_info.angle));
			/* Viewpoint rotational movement 1  */
			vec_rotate_X(&dir, SCEGU_RAD(s_all_rot_y));
			sceGuLightSpot(LIGHT_ID_SPOT, 20.0f, cosf(SCEGU_RAD(60.0f)), &dir);
		}
	}
}

/* Draw light source object  */
static inline void show_light_object(void)
{
	static const ScePspFVector3 scale = {2.000000f, 2.000000f, 2.000000f};
	sceGuDisable(SCEGU_LIGHTING);
	/* Directional light source  */
	{
		static const unsigned int diffuse[2] = {0xff808080, 0xff0000ff};
		static const unsigned int ambient[2] = {0xff808080, 0xff00cfff};
		const ScePspFVector3 *vec = NULL;
		int no = s_lights[LIGHT_ID_DIRECTION]->flag;
		/* Directional light source object position  */
		static const ScePspFVector3 trans = {0.0f, 30.0f, 0.0f};
		sceGumPushMatrix();
		/* Directional light source angle rotation  */
		sceGumRotateY(SCEGU_RAD(s_direction_info.angle));
		sceGumTranslate(&trans);
		/* Draw model  */
		if (s_now_ctrl == LIGHT_ID_DIRECTION) {
			vec = &scale;
		}
		drawDirection(diffuse[no], ambient[no], vec);
		sceGumPopMatrix();
	}
	/* Point light source  */
	{
		static const unsigned int diffuse[2] = {0xff808080,0xffbbffff};
		static const unsigned int ambient[2] = {0xff808080,0xff7affff};
		const ScePspFVector3 *vec = NULL;
		int no = s_lights[LIGHT_ID_POINT]->flag;
		/* Point light source position initial value  */
		const ScePspFVector3 pos = {0.0f, s_point_info.height, 10.0f};
		sceGumPushMatrix();
		/* Point light source position rotation around Y axis  */
		sceGumRotateY(SCEGU_RAD(s_point_info.angle));
		sceGumTranslate(&pos);
		/* Draw model  */
		if (s_now_ctrl == LIGHT_ID_POINT) {
			vec = &scale;
		}
		drawPoint(diffuse[no], ambient[no], vec);
		sceGumPopMatrix();
	}
	/* Spot light  */
	{
		static const unsigned int diffuse[2] = {0xff808080, 0xffbbffff};
		static const unsigned int ambient[2] = {0xff808080, 0xffc6fbff};
		const ScePspFVector3 *vec = NULL;
		int no = s_lights[LIGHT_ID_SPOT]->flag;
		/* Spot light position initial value  */
		static const ScePspFVector3 pos = {0.0f, 25.0f, 20.0f};
		sceGumPushMatrix();
		/* Spot light position and direction rotation around Y axis  */
		sceGumRotateY(SCEGU_RAD(s_spot_info.angle));
		/* Spot light position translation  */
		sceGumTranslate(&pos);
		/* Spot light direction rotation  */
		sceGumRotateX(SCEGU_RAD(s_spot_info.direction));
		/* Draw model  */
		if (s_now_ctrl == LIGHT_ID_SPOT) {
			vec = &scale;
		}
		drawSpot(diffuse[no], ambient[no], vec);
		sceGumPopMatrix();
	}
	sceGuEnable(SCEGU_LIGHTING);
}

static inline void set_light_color(void)
{
	int i;
	for (i = 0; i < LIGHT_MAX; i++) {
		const LIGHT_COLOR *pcolor = &s_lights[i]->color[s_light_color];
		sceGuLightColor(i, SCEGU_AMBIENT, pcolor->ambient);
		sceGuLightColor(i, SCEGU_DIFFUSE, pcolor->diffuse);
		sceGuLightColor(i, SCEGU_SPECULAR, pcolor->specular);
	}
}

static inline void set_light_on_off(LIGHT_INFO *plight)
{
	switch (plight->flag) {
	case LIGHT_ON:
		sceGuEnable(plight->light);
		break;
	case LIGHT_OFF:
		sceGuDisable(plight->light);
		break;
	}
}

/* Draw each object  */
static inline void draw_objects(void)
{
	/* Draw dolphin */
	{
		static const ScePspFVector3 dolphin_info[DOLPHIN_NUM] = {
			{-15.0f, 20.0f,  15.0f},
			{-15.0f, 10.0f, -15.0f},
			{ 15.0f, 20.0f, -15.0f},
			{ 15.0f, 10.0f,  15.0f},
		};
		int i;
		for (i = 0; i < DOLPHIN_NUM; i++) {
			sceGumPushMatrix();
			sceGumTranslate(&dolphin_info[i]);
			sceGumRotateY(SCEGU_RAD(405.0f - 90.0f * i));
			switch (s_spline_polygon) {
			case DRAW_POLYGON:
				drawDolphinP();
				break;
			case DRAW_SPLINE:
				drawDolphinS();
				break;
			}
			sceGumPopMatrix();
		}
	}

	/* Draw oyster shell  */
	{
		static const ScePspFVector3 shell_info = {0.0f, 15.0f, 0.0f};
		sceGumPushMatrix();
		sceGumTranslate(&shell_info);
			switch (s_spline_polygon) {
			case DRAW_POLYGON:
				drawShellP();
				break;
			case DRAW_SPLINE:
				drawShellS();
				break;
			}
		sceGumPopMatrix();
	}
}

static inline void draw_frame(void)
{
	/* For change of viewpoint  */
	static const ScePspFVector3 view_trans_y = {0.0f, -15.0f, 0.0f};
	const ScePspFVector3 view_trans_z = {0.0f, 0.0f, s_all_trans_z};
	int i;

	/* Start processing  */
	sceGuStart(SCEGU_IMMEDIATE, s_disp_list, sizeof(s_disp_list));
	sceGuClear(SCEGU_CLEAR_ALL);

	set_light_color();
	/* Enable light */
	for (i = 0; i < LIGHT_MAX; i++) {
		set_light_on_off(s_lights[i]);
	}

	/* Shine light */
	show_light_process();

	/* Draw in world coordinate system  */
	sceGumMatrixMode(SCEGU_MATRIX_WORLD);

	/* Move viewpoint  */
	sceGumLoadIdentity();
	sceGumTranslate(&view_trans_z);
	                                           /* Viewpoint parallel movement 1  */
	sceGumRotateX(SCEGU_RAD(s_all_rot_y));
	                                          /* Viewpoint rotational movement 1  */
	sceGumTranslate(&view_trans_y);
	                                           /* Viewpoint parallel movement 2  */
	sceGumRotateY(SCEGU_RAD(s_all_rot_x));
	                                          /* Viewpoint rotational movement 2  */

	/* Draw light source object  */
	show_light_object();

	/* Rotate subsequent drawing objects around Y axis */
	sceGumRotateY(SCEGU_RAD(s_obj_rot_y));
	/* Display dolphin and oyster shell  */
	draw_objects();

	/* Display ground  */
	sceGuColor(0x004080ff);
	sceGumDrawSpline(SCEGU_VERTEX_FLOAT, GROUND_X_NUM, GROUND_Z_NUM,
		SCEGU_OPEN_OPEN, SCEGU_OPEN_OPEN, NULL, s_ground);

	/* End processing  */
	sceGuFinish();
	sceGuSync(SCEGU_SYNC_FINISH, SCEGU_SYNC_WAIT);

	/* Rotation processing  */
	if (s_turn_flag == TURNING_ON) {
		s_obj_rot_y += 0.2f;
		if (s_obj_rot_y > 360.0f) {
			s_obj_rot_y -= 360.0f;
		}
	}
}

static inline void init_light(void)
{
	sceGuLightMode(SCEGU_SEPARATE_SPECULAR_COLOR);
	/* Point light source  */
	sceGuLightAtt(LIGHT_ID_POINT, 0.5f, 0.0f, 0.0f);
	                                                    /* Attenuation factor  */
	/* Spot light  */
	sceGuLightAtt(LIGHT_ID_SPOT, 0.5f, 0.0f, 0.0f);
	                                                    /* Attenuation factor  */
}

static inline void init_ground(void)
{
	int x, z;
	/* Create ground  */
	for (z = 0; z < GROUND_Z_NUM; z++) {
		for (x = 0; x < GROUND_X_NUM; x++) {
			ScePspFVector3 *p = &s_ground[z * GROUND_X_NUM + x];
			/* Coordinates  */
			p->x = ((float)x - (GROUND_X_NUM - 1) / 2.0f) * 5.0f;
			p->y = ((float)rand() / (float)RAND_MAX) * 5.0f;
			p->z = ((float)z - (GROUND_Z_NUM - 1) / 2.0f) * 5.0f;
		}
	}
	sceKernelDcacheWritebackRange(s_ground, sizeof(s_ground));
}

/* Initialize all  */
static inline void init_all(void)
{
	/* Initialize drawing system  */
	sceGuInit();
	sceGuStart(SCEGU_IMMEDIATE, (void*)s_disp_list, sizeof(s_disp_list));
	sceGuDrawBuffer(SCEGU_PF8888, SCEGU_VRAM_BP32_0, SCEGU_VRAM_WIDTH);
	sceGuDispBuffer(SCEGU_SCR_WIDTH, SCEGU_SCR_HEIGHT,
					SCEGU_VRAM_BP32_1, SCEGU_VRAM_WIDTH);
	sceGuDepthBuffer(SCEGU_VRAM_BP32_2, SCEGU_VRAM_WIDTH);
	sceGuOffset(SCEGU_SCR_OFFSETX, SCEGU_SCR_OFFSETY);
	sceGuViewport(2048, 2048, SCEGU_SCR_WIDTH, SCEGU_SCR_HEIGHT);
	sceGuDepthRange(50000, 10000);

	sceGuScissor(0, 0, SCEGU_SCR_WIDTH, SCEGU_SCR_HEIGHT);
	sceGuDepthFunc(SCEGU_GEQUAL);
	sceGuShadeModel(SCEGU_SMOOTH);

	sceGuEnable(SCEGU_SCISSOR_TEST);
	sceGuEnable(SCEGU_DEPTH_TEST);
	sceGuEnable(SCEGU_NORMAL_REVERSE_PATCH);

	sceGuAmbient(0x00404040);
	sceGuSpecular(10.0f);
	sceGuClearColor(0x00ff0000);
	sceGuClearDepth(0);
	sceGuClearStencil(0);
	sceGuTexFilter(SCEGU_LINEAR, SCEGU_LINEAR);

	sceGumSetMatrixStack(s_matrix_stack, 4, 4, 8, 0);

	/* Projection matrix  */
	sceGumMatrixMode(SCEGU_MATRIX_PROJECTION);
	sceGumLoadIdentity();
	sceGumPerspective(SCEGU_RAD(45.0f), SCEGU_SCR_ASPECT, 1.0f, 100.0f);

	/* View matrix  */
	sceGumMatrixMode(SCEGU_MATRIX_VIEW);
	sceGumLoadIdentity();

	/* World matrix  */
	sceGumMatrixMode(SCEGU_MATRIX_WORLD);
	sceGumLoadIdentity();

	/* Initialize light  */
	init_light();

	/* Drawing end processing  */
	sceGuFinish();
	sceGuSync(SCEGU_SYNC_FINISH, SCEGU_SYNC_WAIT);
	sceGuDisplay(SCEGU_DISPLAY_ON);

	/* Create ground data  */
	init_ground();
}

static void inc_angle(float *angle)
{
	*angle += 2.0f;
	if (*angle > 360.0f) {
		*angle -= 360.0f;
	}
}

static void dec_angle(float *angle)
{
	*angle -= 2.0f;
	if (*angle < 0) {
		*angle += 360.0f;
	}
}

/* Pad processing when directional light source is selected  */
static inline void pad_direction(unsigned int padd)
{
	if (padd & SCE_CTRL_LEFT) {
		inc_angle(&s_direction_info.angle);
	}
	if (padd & SCE_CTRL_RIGHT) {
		dec_angle(&s_direction_info.angle);
	}
}

/* Pad processing when point light source is selected  */
static inline void pad_point(unsigned int padd)
{
	if (padd & SCE_CTRL_LEFT) {
		inc_angle(&s_point_info.angle);
	}
	if (padd & SCE_CTRL_RIGHT) {
		dec_angle(&s_point_info.angle);
	}

	if (padd & SCE_CTRL_UP) {
		if (s_point_info.height < 35.0f) {
			s_point_info.height += 0.5f;
		}
	}
	if (padd & SCE_CTRL_DOWN) {
		if (s_point_info.height > 10.0f) {
			s_point_info.height -= 0.5f;
		}
	}
}

/* Pad processing when spot light is selected  */
static inline void pad_spot(unsigned int padd)
{
	if (padd & SCE_CTRL_LEFT) {
		inc_angle(&s_spot_info.angle);
	}
	if (padd & SCE_CTRL_RIGHT) {
		dec_angle(&s_spot_info.angle);
	}

	if (padd & SCE_CTRL_UP) {
	    inc_angle(&s_spot_info.direction);
	}
	if (padd & SCE_CTRL_DOWN) {
		dec_angle(&s_spot_info.direction);
	}
}

/* Pad processing  */
static int pad_read(void)
{
	static unsigned int opadd;
	unsigned int        padd;
	SceCtrlData         buf;

	sceCtrlReadBufferPositive(&buf, 1);
	padd = buf.Buttons;

	switch (s_now_ctrl) {
	case LIGHT_ID_DIRECTION:
		pad_direction(padd);
		break;
	case LIGHT_ID_POINT:
		pad_point(padd);
		break;
	case LIGHT_ID_SPOT:
		pad_spot(padd);
		break;
	}

	if (padd != opadd) {
		if (padd & SCE_CTRL_TRIANGLE) {
			s_now_ctrl = (s_now_ctrl + 1) % LIGHT_MAX;
		}
		if (padd & SCE_CTRL_CROSS) {
			switch (s_spline_polygon) {
			case DRAW_POLYGON:
				s_spline_polygon = DRAW_SPLINE;
				break;
			case DRAW_SPLINE:
				s_spline_polygon = DRAW_POLYGON;
				break;
			}
		}
		if (padd & SCE_CTRL_CIRCLE) {
			int *flag = &s_lights[s_now_ctrl]->flag;
			switch (*flag) {
			case LIGHT_OFF:
				*flag = LIGHT_ON;
				break;
			case LIGHT_ON:
				*flag = LIGHT_OFF;
				break;
			}
		}
		if (padd & SCE_CTRL_SQUARE) {
			switch (s_light_color) {
			case LIGHT_COLOR_WHITE:
				s_light_color = LIGHT_COLOR_RGB;
				break;
			case LIGHT_COLOR_RGB:
				s_light_color = LIGHT_COLOR_WHITE;
				break;
			}
		}
		if (padd & SCE_CTRL_START) {
			switch (s_turn_flag) {
			case TURNING_OFF:
				s_turn_flag = TURNING_ON;
				break;
			case TURNING_ON:
				s_turn_flag = TURNING_OFF;
				break;
			}
		}
		if (padd & SCE_CTRL_SELECT) {
			return 0;
		}
	}
	if (padd & SCE_CTRL_R) {
		if (s_all_trans_z < -2.5f) {
			s_all_trans_z += 0.5f;
		}
	}
	if (padd & SCE_CTRL_L) {
		if (s_all_trans_z > -65.0f) {
			s_all_trans_z -= 0.5f;
		}
	}

	/* Analog pad  */
	{
		float dx = (float)(buf.Lx - 128) / 128.0f;
		float dy = (float)(buf.Ly - 128) / 128.0f;
		if (dx > -0.75f && dx < 0.75f) {
			dx = 0.0f;
		}
		if (dy > -0.75f && dy < 0.75f) {
			dy = 0.0f;
		}
		if (dy < 0) {
			inc_angle(&s_all_rot_y);
		}
		if (dy > 0) {
			dec_angle(&s_all_rot_y);
		}
		if (dx < 0) {
			inc_angle(&s_all_rot_x);
		}
		if (dx > 0) {
			dec_angle(&s_all_rot_x);
		}
	}
	opadd = padd;
	return 1;
}

/* Display character information  */
static inline void print_current_info(int hcnt)
{
	char msg[255];
	/* Display light information  */
	{
		static const char *const onoff[2] = {"off", "on"};
		static const unsigned int color[2] = {0xff404040, 0xffffffff};
		int i;
		for (i = 0; i < LIGHT_MAX; i++) {
			LIGHT_INFO *plight = s_lights[i];
			int col;
			if (s_now_ctrl == plight->id) {
				col = COLOR_BRIGHT;
			} else {
				col = COLOR_DARK;
			}
			snprintf(msg, sizeof(msg), "%s [%s]", plight->name, onoff[plight->flag]);
			sceGuDebugPrint(10, plight->id * 10 + 10, color[col], msg);
		}
	}

	/* Display model object type  */
	{
		static const char *const pors[2] = {"Spline Model", "Polygon Model"};
		sceGuDebugPrint(10, 50, 0xffffffff, pors[s_spline_polygon]);
	}

	/* Display H count  */
	snprintf(msg, sizeof(msg), "HCNT = %d\n", hcnt);
	sceGuDebugPrint(10, 60, 0xffffffff, msg);
}

int main(void)
{
	int prev_vcnt, cur_vcnt = 0;
	int hcnt, vcnt;

	/* Set controller mode  */
	sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITALANALOG);
	/* Initialize all  */
	init_all();

	while (1) {
		/* Get pad information  */
		if (pad_read() == 0) break;
		/* Screen display  */
		draw_frame();
		/* Calculate H count  */
		hcnt = sceDisplayGetCurrentHcount();
		prev_vcnt = cur_vcnt;
		cur_vcnt = sceDisplayGetVcount();
		/* Wait until start of next VBLANK  */
		sceDisplayWaitVblankStart();
		/* Calculate V count  */
		vcnt = cur_vcnt - prev_vcnt;
		/* Display current information  */
		print_current_info((vcnt - 1) * HCNT_PER_V + hcnt);
		sceGuSwapBuffers();
	}
	sceGuTerm();

	return 0;
}
