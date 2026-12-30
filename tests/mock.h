/* A device for the tests: a clock and buttons the test sets, one save in memory, nothing goes online. After game.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t m_ms = 1000, m_btn, m_len;
static int m_sent;        /* how often something was sent online */
static int m_harsh, m_alive;   /* the last winter sent */
static int64_t m_clock = 1797500000;
static uint8_t m_save[4096];

uint32_t plat_buttons(void) { return m_btn; }
uint32_t plat_millis(void) { return m_ms; }
int64_t plat_unix_time(void) { return m_clock; }
int32_t plat_utc_offset(void) { return 7200; }
void plat_present(const uint8_t *fb) { (void)fb; }
void plat_save(const void *data, uint32_t len) { if (len > sizeof m_save) abort(); memcpy(m_save, data, len); m_len = len; }
/* like the web and the Game & Watch: a save that doesn't fit gives 0 */
uint32_t plat_load(void *data, uint32_t max) { if (m_len > max) return 0; memcpy(data, m_save, m_len); return m_len; }
int plat_save_trusted(void) { return 1; }
static int m_tone;        /* the last tone's pitch */
void plat_tone(uint16_t f, uint16_t ms) { m_tone = f; (void)ms; }
void plat_voice(int ch, uint16_t f, uint16_t ms, uint8_t vol) { (void)ch; (void)f; (void)ms; (void)vol; }
void plat_send_record(int fish, const char *name, int cm, uint32_t g) { m_sent++; (void)fish; (void)name; (void)cm; (void)g; }
int plat_world_record(int fish, char *name, int *cm, uint32_t *g) { (void)fish; (void)name; (void)cm; (void)g; return 0; }
void plat_send_winter(uint32_t id, const char *name, int mode, int harsh, int32_t minutes, int alive, int32_t dies) { m_sent++; m_harsh = harsh; m_alive = alive; (void)id; (void)name; (void)mode; (void)minutes; (void)dies; }
int plat_online(void) { return 1; }
int plat_top_winter(int list, int i, char *name, int32_t *minutes, int *mode, int *flags) { (void)list; (void)i; (void)name; (void)minutes; (void)mode; (void)flags; return 0; }
void plat_send_bear(uint32_t id, const char *name, int mode, int32_t minutes) { m_sent++; (void)id; (void)name; (void)mode; (void)minutes; }
static int m_catch_g;     /* the last fish sent for the week's list */
void plat_send_catch(int fish, const char *name, int cm, uint32_t g) { m_sent++; m_catch_g = (int)g; (void)fish; (void)name; (void)cm; }
static int m_respect;
void plat_send_respect(const char *name, int n) { m_sent++; m_respect = n; (void)name; }
void plat_send_were(uint32_t id, const char *name, int mode, int32_t minutes) { m_sent++; (void)id; (void)name; (void)mode; (void)minutes; }
int plat_top_info(int list, int i, int32_t v[5]) { (void)list; (void)i; (void)v; return 0; }
int plat_backup_code(char *code) { memcpy(code, "ABCDEF", 7); return 1; }
void plat_restore(const char *code) { (void)code; }
int plat_restore_status(void) { return 0; }

/* A test save from tests/saves/ into the device. */
static int m_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    m_len = (uint32_t)fread(m_save, 1, sizeof m_save, f);
    fclose(f);
    return 1;
}
