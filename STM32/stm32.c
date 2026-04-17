/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <string.h>
#include <stdio.h>
/* Private handles -----------------------------------------------------------*/
UART_HandleTypeDef huart6;
I2C_HandleTypeDef hi2c1; // Table 1
I2C_HandleTypeDef hi2c2; // Table 2
/* Communication Variables ---------------------------------------------------*/
volatile uint8_t rx_temp;
volatile uint8_t order_buffer[5] = {0, 0, 0, 0, 0};
volatile uint8_t sync_state = 0;
volatile uint8_t byte_idx = 0;
volatile uint8_t new_order_received = 0;
/* Persistence Structures ----------------------------------------------------*/
typedef struct {
   uint8_t coffee;
   uint8_t tea;
   uint8_t biscuit;
   uint16_t total;
} TableData;
TableData table1_data = {0, 0, 0, 0};
TableData table2_data = {0, 0, 0, 0};
/* LCD Config ----------------------------------------------------------------*/
#define LCD_ADDR 0x4E
/* Function Prototypes -------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART6_UART_Init(void);
static void MX_I2C1_Init(void);
static void MX_I2C2_Init(void);
void lcd_init(I2C_HandleTypeDef *hi2c);
void lcd_send_cmd(I2C_HandleTypeDef *hi2c, char cmd);
void lcd_send_data(I2C_HandleTypeDef *hi2c, char data);
void lcd_send_string(I2C_HandleTypeDef *hi2c, char *str);
void lcd_clear(I2C_HandleTypeDef *hi2c);
void show_initial_message(I2C_HandleTypeDef *hi2c);
void display_kitchen_freeze(I2C_HandleTypeDef *hi2c, TableData *data, uint8_t id);
/* Main Program --------------------------------------------------------------*/
int main(void) {
   HAL_Init();
   SystemClock_Config();
   MX_GPIO_Init();
   MX_USART6_UART_Init();
   MX_I2C1_Init();
   MX_I2C2_Init();
   lcd_init(&hi2c1);
   lcd_init(&hi2c2);
   show_initial_message(&hi2c1);
   show_initial_message(&hi2c2);
   // Start UART Interrupt
   HAL_UART_Receive_IT(&huart6, (uint8_t*)&rx_temp, 1);
   char lcd_line2[17];
   I2C_HandleTypeDef *active_lcd = NULL;
   TableData *active_storage = NULL;
   while (1) {
       if (new_order_received) {
           uint8_t table_id = order_buffer[0];
           uint8_t kitchen_signal = order_buffer[4];
           /* --- 1. KITCHEN SIGNAL HANDLING --- */
           // Signal 1 & 2: Order Sent status
           if (kitchen_signal == 1) {
               display_kitchen_freeze(&hi2c1, &table1_data, 1);
           }
           else if (kitchen_signal == 2) {
               display_kitchen_freeze(&hi2c2, &table2_data, 2);
           }
           // Signal 3 & 4: Order Processing
           else if (kitchen_signal == 3) {
               lcd_clear(&hi2c1);
               lcd_send_string(&hi2c1, "ORDER PROCESSING");
               lcd_send_cmd(&hi2c1, 0xC0);
               sprintf(lcd_line2, "tb1 c%d t%d b%d %d", table1_data.coffee, table1_data.tea, table1_data.biscuit, table1_data.total);
               lcd_send_string(&hi2c1, lcd_line2);
           }
           else if (kitchen_signal == 4) {
               lcd_clear(&hi2c2);
               lcd_send_string(&hi2c2, "ORDER PROCESSING");
               lcd_send_cmd(&hi2c2, 0xC0);
               sprintf(lcd_line2, "tb2 c%d t%d b%d %d", table2_data.coffee, table2_data.tea, table2_data.biscuit, table2_data.total);
               lcd_send_string(&hi2c2, lcd_line2);
           }
           // Signal 5: Order Done (LCD 1) -> Wait 5s -> Ready
           else if (kitchen_signal == 5) {
               lcd_clear(&hi2c1);
               lcd_send_string(&hi2c1, "ORDER DONE");
               lcd_send_cmd(&hi2c1, 0xC0);
               sprintf(lcd_line2, "tb1 c%d t%d b%d %d", table1_data.coffee, table1_data.tea, table1_data.biscuit, table1_data.total);
               lcd_send_string(&hi2c1, lcd_line2);
               HAL_Delay(5000);
               show_initial_message(&hi2c1);
           }
           // Signal 6: Order Done (LCD 2) -> Wait 5s -> Ready
           else if (kitchen_signal == 6) {
               lcd_clear(&hi2c2);
               lcd_send_string(&hi2c2, "ORDER DONE");
               lcd_send_cmd(&hi2c2, 0xC0);
               sprintf(lcd_line2, "tb2 c%d t%d b%d %d", table2_data.coffee, table2_data.tea, table2_data.biscuit, table2_data.total);
               lcd_send_string(&hi2c2, lcd_line2);
               HAL_Delay(5000);
               show_initial_message(&hi2c2);
           }
           /* --- 2. NORMAL OPERATION (DISPENSING) --- */
           else if (table_id == 1 || table_id == 2) {
               if (table_id == 1) {
                   active_lcd = &hi2c1;
                   active_storage = &table1_data;
               } else {
                   active_lcd = &hi2c2;
                   active_storage = &table2_data;
               }
               active_storage->coffee  = order_buffer[1];
               active_storage->tea     = order_buffer[2];
               active_storage->biscuit = order_buffer[3];
               active_storage->total = (active_storage->coffee * 20) +
                                       (active_storage->tea * 15) +
                                       (active_storage->biscuit * 5);
               lcd_clear(active_lcd);
               lcd_send_string(active_lcd, "NEW ORDER:");
               lcd_send_cmd(active_lcd, 0xC0);
               sprintf(lcd_line2, "TABLE NO: %d", table_id);
               lcd_send_string(active_lcd, lcd_line2);
               HAL_Delay(2000);
               if (active_storage->coffee > 0) {
                   lcd_clear(active_lcd);
                   lcd_send_string(active_lcd, "Dispensing...");
                   lcd_send_cmd(active_lcd, 0xC0);
                   sprintf(lcd_line2, "Coffee Qty: %d", active_storage->coffee);
                   lcd_send_string(active_lcd, lcd_line2);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
                   HAL_Delay(2000);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
               }
               if (active_storage->tea > 0) {
                   lcd_clear(active_lcd);
                   lcd_send_string(active_lcd, "Dispensing...");
                   lcd_send_cmd(active_lcd, 0xC0);
                   sprintf(lcd_line2, "Tea Qty: %d", active_storage->tea);
                   lcd_send_string(active_lcd, lcd_line2);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
                   HAL_Delay(2000);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
               }
               if (active_storage->biscuit > 0) {
                   lcd_clear(active_lcd);
                   lcd_send_string(active_lcd, "Dispensing...");
                   lcd_send_cmd(active_lcd, 0xC0);
                   sprintf(lcd_line2, "Biscuit Qty: %d", active_storage->biscuit);
                   lcd_send_string(active_lcd, lcd_line2);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
                   HAL_Delay(2000);
                   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
               }
               lcd_clear(active_lcd);
               lcd_send_string(active_lcd, "ORDER COMPLETED");
               lcd_send_cmd(active_lcd, 0xC0);
               sprintf(lcd_line2, "Total: Rs. %d", active_storage->total);
               lcd_send_string(active_lcd, lcd_line2);
               HAL_Delay(3000);
               lcd_clear(active_lcd);
               lcd_send_string(active_lcd, "TB C T B  Rs");
               lcd_send_cmd(active_lcd, 0xC0);
               sprintf(lcd_line2, "%d  %d %d %d  %d", table_id, active_storage->coffee,
                       active_storage->tea, active_storage->biscuit, active_storage->total);
               lcd_send_string(active_lcd, lcd_line2);
           }
           new_order_received = 0;
       }
       HAL_Delay(50);
   }
}
void display_kitchen_freeze(I2C_HandleTypeDef *hi2c, TableData *data, uint8_t id) {
   char summary[17];
   lcd_clear(hi2c);
   lcd_send_string(hi2c, "ORDER SENT");
   lcd_send_cmd(hi2c, 0xC0);
   sprintf(summary, "tb%d c%d t%d b%d %d", id, data->coffee, data->tea, data->biscuit, data->total);
   lcd_send_string(hi2c, summary);
}
/* --- LCD Drivers --- */
void lcd_send_cmd(I2C_HandleTypeDef *hi2c, char cmd) {
   char data_u, data_l;
   uint8_t data_t[4];
   data_u = (cmd & 0xf0);
   data_l = ((cmd << 4) & 0xf0);
   data_t[0] = data_u | 0x0C; data_t[1] = data_u | 0x08;
   data_t[2] = data_l | 0x0C; data_t[3] = data_l | 0x08;
   HAL_I2C_Master_Transmit(hi2c, LCD_ADDR, (uint8_t *)data_t, 4, 100);
}
void lcd_send_data(I2C_HandleTypeDef *hi2c, char data) {
   char data_u, data_l;
   uint8_t data_t[4];
   data_u = (data & 0xf0);
   data_l = ((data << 4) & 0xf0);
   data_t[0] = data_u | 0x0D; data_t[1] = data_u | 0x09;
   data_t[2] = data_l | 0x0D; data_t[3] = data_l | 0x09;
   HAL_I2C_Master_Transmit(hi2c, LCD_ADDR, (uint8_t *)data_t, 4, 100);
}
void lcd_init(I2C_HandleTypeDef *hi2c) {
   HAL_Delay(50);
   lcd_send_cmd(hi2c, 0x30); HAL_Delay(5);
   lcd_send_cmd(hi2c, 0x30); HAL_Delay(1);
   lcd_send_cmd(hi2c, 0x30); HAL_Delay(10);
   lcd_send_cmd(hi2c, 0x20); HAL_Delay(10);
   lcd_send_cmd(hi2c, 0x28); HAL_Delay(1);
   lcd_send_cmd(hi2c, 0x08); HAL_Delay(1);
   lcd_send_cmd(hi2c, 0x01); HAL_Delay(1);
   lcd_send_cmd(hi2c, 0x0C);
}
void lcd_send_string(I2C_HandleTypeDef *hi2c, char *str) {
   while (*str) lcd_send_data(hi2c, *str++);
}
void lcd_clear(I2C_HandleTypeDef *hi2c) {
   lcd_send_cmd(hi2c, 0x01);
   HAL_Delay(2);
}
void show_initial_message(I2C_HandleTypeDef *hi2c) {
   lcd_clear(hi2c);
   lcd_send_string(hi2c, "System Ready");
   lcd_send_cmd(hi2c, 0xC0);
   lcd_send_string(hi2c, "Waiting Order..");
}
/* --- Peripheral Initializations --- */
static void MX_I2C1_Init(void) {
   hi2c1.Instance = I2C1;
   hi2c1.Init.ClockSpeed = 100000;
   hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
   hi2c1.Init.OwnAddress1 = 0;
   hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
   HAL_I2C_Init(&hi2c1);
}
static void MX_I2C2_Init(void) {
   hi2c2.Instance = I2C2;
   hi2c2.Init.ClockSpeed = 100000;
   hi2c2.Init.DutyCycle = I2C_DUTYCYCLE_2;
   hi2c2.Init.OwnAddress1 = 0;
   hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
   HAL_I2C_Init(&hi2c2);
}
static void MX_USART6_UART_Init(void) {
   huart6.Instance = USART6;
   huart6.Init.BaudRate = 115200;
   huart6.Init.WordLength = UART_WORDLENGTH_8B;
   huart6.Init.StopBits = UART_STOPBITS_1;
   huart6.Init.Parity = UART_PARITY_NONE;
   huart6.Init.Mode = UART_MODE_TX_RX;
   HAL_UART_Init(&huart6);
}
static void MX_GPIO_Init(void) {
   GPIO_InitTypeDef GPIO_InitStruct = {0};
   __HAL_RCC_GPIOB_CLK_ENABLE();
   __HAL_RCC_GPIOF_CLK_ENABLE();
   GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_7 | GPIO_PIN_14;
   GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
   GPIO_InitStruct.Pull = GPIO_NOPULL;
   GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
   HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
   GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9;
   GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
   GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
   HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
   GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1;
   GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
   GPIO_InitStruct.Alternate = GPIO_AF4_I2C2;
   HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);
}
void SystemClock_Config(void) {
   RCC_OscInitTypeDef RCC_OscInitStruct = {0};
   RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
   RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
   RCC_OscInitStruct.HSIState = RCC_HSI_ON;
   RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
   RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
   HAL_RCC_OscConfig(&RCC_OscInitStruct);
   RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
   RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
   HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0);
}
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
   if (huart->Instance == USART6) {
       if (sync_state == 0) {
           if (rx_temp == 255) { sync_state = 1; byte_idx = 0; }
       } else {
           order_buffer[byte_idx++] = rx_temp;
           if (byte_idx >= 5) { sync_state = 0; new_order_received = 1; }
       }
       HAL_UART_Receive_IT(&huart6, (uint8_t*)&rx_temp, 1);
   }
}
