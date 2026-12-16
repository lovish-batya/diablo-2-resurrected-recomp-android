#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

int dm_cam_mode(void);
void dm_cam_set_mode(int);
int dm_cam_on(void);
int dm_cam_sensor_mode(void);
void dm_cam_publish(const float *, const float *, const float *, const float *, float, float);
void dm_cam_remap_stick(int32_t *, int32_t *, int32_t *, int32_t *);
int dm_cam_label_matrix(const float *, float *);

int main(void) {
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float out[16] = {0};
    int32_t lx = 321, ly = -123, rx = 456, ry = -789;
    assert(setenv("DM_CAM_SENSOR", "1", 1) == 0);
    assert(setenv("DM_CAM_STYLE", "0", 1) == 0);
    for (int i = -1; i <= 3; ++i) {
        assert(setenv("DM_CAM", i == 2 ? "2" : "1", 1) == 0);
        dm_cam_set_mode(i);
        dm_cam_publish(matrix, matrix, matrix, matrix, 0, 0);
        assert(dm_cam_mode() == 0 && dm_cam_on() == 0 && dm_cam_sensor_mode() == 0);
        assert(!dm_cam_label_matrix(matrix, out));
        dm_cam_remap_stick(&lx, &ly, &rx, &ry);
        assert(lx == 321 && ly == -123 && rx == 456 && ry == -789);
    }
    puts("PASS camera always uses original view");
    return 0;
}
