/**
 * SNIPPET ONLY — paste into CubeMX-generated Core/Src/main.c
 * inside the marked USER CODE sections (do not replace whole main.c).
 *
 * After "Generate Code" in STM32CubeMX / STM32CubeIDE:
 */

#if 0 /* ---------- copy from here into main.c ---------- */

/* USER CODE BEGIN Includes */
#include "embedml_app.h"
/* USER CODE END Includes */

/* USER CODE BEGIN 2 */
  EmbedML_Init();
/* USER CODE END 2 */

/* USER CODE BEGIN WHILE */
  uint32_t last_poll = 0;
  while (1)
  {
    uint32_t now = HAL_GetTick();
    if ((now - last_poll) >= 10U) {
      last_poll = now;
      EmbedML_Poll();
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */

#endif
