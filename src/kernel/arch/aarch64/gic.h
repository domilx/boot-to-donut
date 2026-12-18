#pragma once

void Gic_InitializeDistributor();
void Gic_InitializeCpu();
void Gic_SendWakeToOthers();
void Gic_AcknowledgeAll();
