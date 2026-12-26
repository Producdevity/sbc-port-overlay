/* SPDX-License-Identifier: MIT */
#ifndef SPO_MALI_H
#define SPO_MALI_H
#include <stdint.h>
typedef struct spo_mali spo_mali;
extern const char *spo_mali_device;
spo_mali *spo_mali_open(const char *device);
/* active: GPU_ACTIVE cycles since the previous dump. stamp_ns: kernel timestamp. */
int spo_mali_dump(spo_mali *, uint64_t *active, uint64_t *stamp_ns);
void spo_mali_close(spo_mali *);
int spo_gpu_load_percent(uint64_t active, double clock_mhz, uint64_t elapsed_ns, double *out);
uint32_t spo_mali_jm_active(const uint8_t *block);
/* True for GPUs whose dumps put the job manager block first. */
int spo_mali_gpu_supported(uint32_t gpu_id);
/* kbase drivers 11.`minor` that do not know the reader's version request log a kernel warning
   with a stack trace. */
int spo_mali_reader_features(uint32_t minor);
#endif
