#ifndef TSSI_H
#define TSSI_H
#define TSSI_FAULT_BMS (1U << 0)
#define TSSI_FAULT_IMD (1U << 1)

void TSSI_Init(void);
void TSSI_Poll(void);

#endif
