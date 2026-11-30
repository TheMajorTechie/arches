#include "stdafx.hpp"

namespace Arches
{
	namespace ISA
	{
		namespace RISCV
		{
			namespace TRaX
			{
                inline uint8_t f32tof4(float input) {
                    uint32_t f32_bits;
                    std::memcpy(&f32_bits, &input, sizeof(uint32_t));   //copy input locally

                    uint8_t sign = (f32_bits >> 28) & 0x8u;             //shift the input bits until the sign is in bit 3 and mask out everything else
                    uint32_t everything_else = f32_bits & 0x7fffffffu;


                    //we're going to have to split by midpoints from 0 to 6.0 because 1 mantissa means steps of 0.5 at smallest
                    /**
                     * E2M1 values  Midpoint        hex value of midpoint as FP32   >> 22
                     * 0.0
                     * 0.5  +0.5    Midpoint 0.25   0x3E80 0000                     0xFA
                     * 1.0  +0.5    Midpoint 0.75   0x3F40 0000  +0.50              0xFD
                     * 1.5  +0.5    Midpoint 1.25   0x3FA0 0000  +0.50              0xFE
                     * 2.0  +0.5    Midpoint 1.75   0x3FE0 0000  +0.50              0xFF
                     * 3.0  +1.0    Midpoint 2.50   0x4020 0000  +0.75              0x100
                     * 4.0  +1.0    Midpoint 3.50   0x4060 0000  +1.00              0x101
                     * 6.0  +2.0    Midpoint 5.00   0x40A0 0000  +2.00              0x102
                     */
                    
                    //grab the top 1 bit of the mantissa and the 8 exponent bits
                    //this is a slightly weird 9-bit value as a result
                    uint32_t top22 = everything_else >> 22;
                    uint8_t magnitude = 0;

                    if(top22 < 0x0FAu) magnitude = 0x0u;
                    else if(top22 > 0x102u) magnitude = 0x7u;
                    else {
                        switch(top22) {
                            //[0.25, 0.375]: midpoint 0.25; round to 0 if on 0.25, up to 0.5 otherwise
                            case 0x0FAu:    magnitude = (everything_else == 0x3e800000u) ? 0x0u : 0x1u; break;
                            //[0.375, 0.5]: round up to 0.5
                            case 0x0FBu:    magnitude = 0x1u;   break;
                            //[0.5, 0.75]: round down to 0.5
                            case 0x0FCu:    magnitude = 0x1u;   break;
                            //[0.75, 1.0]: round up to 1.0
                            case 0x0FDu:    magnitude = 0x2u;   break;
                            //[1.0, 1.5]: midpoint 1.25; round to 1 if on 1.25, round up to 1.5 otherwise
                            case 0x0FEu:    magnitude = (everything_else <= 0x3FA00000) ? 0x2u : 0x3u;  break;
                            //[1.5, 2.0]: midpoint 1.75;
                            case 0x0FFu:    magnitude = (everything_else < 0x3FE00000) ? 0x3u : 0x4u;  break;
                            //[2.0, 3.0]: midpoint 2.5;
                            case 0x100u:    magnitude = (everything_else <= 0x40200000) ? 0x4u : 0x5u;  break;
                            //[3.0, 4.0]: midpoint 3.5;
                            case 0x101u:    magnitude = (everything_else < 0x40600000) ? 0x5u : 0x6u;  break;
                            //[4.0, 6.0]: midpoint 5;
                            case 0x102u:    magnitude = (everything_else <= 0x40A00000) ? 0x6u : 0x7u;  break;
                        }
                    }

                    return sign | magnitude;
                }

                /**
                 * Literally just a lookup table lol
                 */
                inline float f4tof32(uint8_t nibble) {
                    static constexpr float lookup[16] = {
                        0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f,
                        -0.0f, -0.5f, -1.0f, -1.5f, -2.0f, -3.0f, -4.0f, -6.0f
                    };
                    return lookup[nibble & 0x0Fu];
                }

                /**
                 * Converts uint32 to bf16 packed into uint32
                 */
                inline uint16_t f32tobf16(uint16_t upper_16, uint16_t cut_mantissa) {
                    //inf/-inf and nan/-nan handling
                    if(((upper_16 & 0x7F80) >> 7) == 0xFF) {			//bitmask against 0x7F80 to strip sign bit and then shift over by 7 to place in lower 8 bits
                        if(((upper_16 & 0x7F) >= 1) || cut_mantissa >= 1) {	//check if any mantissa/significand bits are nonzero
                            upper_16 |= 0x007F;									//if any significand bits were nonzero then pack the new thing with 1s for NaN
                        } 
                        else {
                            upper_16 &= 0xFF80;									//otherwise pack with 0s for +/- inf
                        }
                    }
                    else {
                        if(cut_mantissa >= 0x8000) {                            //check rounding; increment if > half of the cut, do nothing otherwise (round down)
                            upper_16 += 1;
                        }
                    }
                    return upper_16;
                }
            }
        }
    }
}