/*
 * Licensed under the GNU General Public License version 2 with exceptions. See
 * LICENSE file in the project root for full license information
 */

 /** \file
 * \brief
 * Header file for Application types.
 *
 * Part of the application, host declarations of application types mapped against
 * ServiceData Objects and ProcessData Objects.
 */

#ifndef __utypes_h__
#define __utypes_h__

#include <cc.h>

typedef struct
{
   uint8_t  di;         /* bit0..3 = DI0..DI3  (PI3 / PI2 / PI9 / PI10)   */
   uint32_t adc0;       /* low 16 bits = ADC0 raw, reserved, currently 0   */
} _Rbuffer;

typedef struct
{
   uint8_t outputs;     /* bit0 = LED (PB2, active low)                    */
                        /* bit1..4 = DO0..DO3 (PG0 / PG1 / PG9 / PG10)     */
} _Wbuffer;

typedef struct
{
   uint32_t reset_counter;
} _Cbuffer;

extern _Rbuffer Rb;
extern _Wbuffer Wb;
extern _Cbuffer Cb;

#endif
