/* @file lwippools.h
 *
 *  @brief This file contains custom LwIP memory pool definitions
 *
 *  Copyright 2020 NXP
 *  All rights reserved.
 *
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef __LWIPPOOLS_H__
#define __LWIPPOOLS_H__

#ifdef MEMP_USE_CUSTOM_POOLS
/*
 * L-100 BSP: the SDK example moves the PBUF/TCP_PCB pools to a ".wlan_data" section, which the
 * RAM linker script does not know (orphan section outside the data copy range). The pools are
 * plain uninitialized storage, so they stay in .bss here (m_data has room).
 */

#endif /* MEMP_USE_CUSTOM_POOLS */

#endif /* __LWIPPOOLS_H__ */
