#pragma once

#include "stdafx.hpp"

#include "shared-utils.hpp"
#include "units/trax/unit-tp.hpp"
#include "units/trax/unit-rt-core.hpp"
#include "trax-kernel/include.hpp"
#include "trax-kernel/intersect.hpp"
#include "units/unit-texture.hpp"
#include "regconvert.hpp"

namespace Arches
{

	namespace ISA
	{
		namespace RISCV
		{
			namespace TRaX
			{
				// see the opcode map for details
				const inline InstructionInfo isa_custom0_000_imm[8] =
					{
						InstructionInfo(0x0, "fchthrd", InstrType::CUSTOM0, Encoding::U, RegFile::INT, MEM_REQ_DECL {
		MemoryRequest req;
		req.type = MemoryRequest::Type::LOAD;
		req.size = sizeof(uint32_t);
		req.dst.push(DstReg(instr.rd, RegType::UINT32).u9, 9);
		req.vaddr = 0x0ull;
		return req; }),

						// box-intersection instruction
						InstructionInfo(0x1, "boxisect", InstrType::CUSTOM1, Encoding::U, RegFile::FLOAT, EXEC_DECL {
		Register32 * fr = unit->float_regs->registers;

		rtm::Ray ray;
		rtm::vec3 inv_d;
		ray.o.x = fr[0].f32;
		ray.o.y = fr[1].f32;
		ray.o.z = fr[2].f32;
		ray.t_min = fr[3].f32;
		inv_d.x = fr[4].f32;
		inv_d.y = fr[5].f32;
		inv_d.z = fr[6].f32;
		ray.t_max = fr[7].f32;

		rtm::AABB aabb;
		aabb.min.x = fr[8].f32;
		aabb.min.y = fr[9].f32;
		aabb.min.z = fr[10].f32;
		aabb.max.x = fr[11].f32;
		aabb.max.y = fr[12].f32;
		aabb.max.z = fr[13].f32;

		unit->float_regs->registers[instr.u.rd].f32 = rtm::intersect(aabb, ray, inv_d); }),

						// triangle-intersection instruction
						InstructionInfo(0x2, "triisect", InstrType::CUSTOM2, Encoding::U, RegFile::FLOAT, EXEC_DECL {
		Register32 * fr = unit->float_regs->registers;

		rtm::Ray ray;
		ray.o.x = fr[0].f32;
		ray.o.y = fr[1].f32;
		ray.o.z = fr[2].f32;
		ray.t_min = fr[3].f32;
		ray.d.x = fr[4].f32;
		ray.d.y = fr[5].f32;
		ray.d.z = fr[6].f32;
		ray.t_max = fr[7].f32;

		rtm::Triangle tri;
		tri.vrts[0].x = fr[8].f32;
		tri.vrts[0].y = fr[9].f32;
		tri.vrts[0].z = fr[10].f32;
		tri.vrts[1].x = fr[11].f32;
		tri.vrts[1].y = fr[12].f32;
		tri.vrts[1].z = fr[13].f32;
		tri.vrts[2].x = fr[14].f32;
		tri.vrts[2].y = fr[15].f32;
		tri.vrts[2].z = fr[16].f32;

		rtm::Hit hit;
		hit.t = fr[17].f32;
		hit.bc[0] = fr[18].f32;
		hit.bc[1] = fr[19].f32;
		hit.id = fr[20].u32;

		rtm::intersect(tri, ray, hit);

		fr[17].f32 = hit.t;
		fr[18].f32 = hit.bc[0];
		fr[19].f32 = hit.bc[1];
		fr[20].u32 = hit.id; }),
				};

				/**
				 * A small array of instructions for 4-bit float operations using funct7
				 *
				 * R-type encodings:
				 * |--funct7--|--rs2--|--rs1--|--funct3--|--rdest--|--opcode--|
				 * 31       25|24   20|19   15|14      12|11      7|6         0
				 *
				 * using custom0 means that the full opcode is 0001011, but the bottom two
				 * bits get chopped off by the shift in "Instruction::get_info()" in riscv.cpp
				 *
				 * fp4.mul:
				 * 		0x4,    %1,    %2,	     0x1,        %0,       0x0b
				 * fp4.add:
				 * 		0x5,    %1,    %2,	     0x1,        %0,       0x0b
				 * fp4.dot.f32:
				 * 		0x6,    %1,    %2,	     0x1,        %0,       0x0b
				 *
				 *
				 *
				 * .insn r opcode, funct3, funct7, rd, rs1, rs2
				 *
				 *
				 *
				 * NOTES:
				 * - Why not use fixed-point math instead? 4 bits for floating point is kinda ridiculous anyway
				 * - If you normalize the ray direction then you can maybe store it in a different representation that can
				 * save even more data
				 * - Functionally, 8 or 16 bits may make more sense accuracy-wise but 4 bits is funny so I'll keep rolling with it for now
				 * - Sponza's coordinates all lie between +- 16 in coordinates
				 * - Changing to FP16 according to another student increased the number of cycles; hardware waits on number of fetches
				 * rather than the number of bytes
				 * 		- Look into "Shared Prefix" - many blocks will share the same sign and exponent bits, and only the manitssa changes
				 * 		- It seems to save quite a bit of memory and throughput
				 * - Reyes is willing to share her implementation
				 * 		- Explore 16 bit floats packed into a single 32-bit register, with the shared prefix being sent ahead of time
				 * 			and stored separately in its own register, where everything can then be re-joined together
				 * 		- Lilliana Reyes said that she only tried the packing of 16 bit floats into 32 bit registers on its own; not combining
				 * 			it with shared prefix
				 * 			- With shared prefix, it may be possible to pack even maybe around three values into a single register fetch
				 * 				while the sign and exponent bits sits separately
				 * 			- And, being a smaller value bit-wise means that more prefixes can also be packed at a time, meaning even
				 * 				the prefixes could be packed potentially for even more fetch savings(?)
				 */

				/**
				 * 4 bit: 1 sign 2 exp 1 mant
				 * bfloat16: 1 sign 8 exp 7 mant
				 * 32 bit: 1 sign 8 exp 23 mant
				 * 32b float -> bf16: truncate 23 bit mantissa into 7 bits
				 */
				const inline InstructionInfo isa_custom0_001_funct7[17] =
					{
						//=====================Packing/unpacking================================================
						InstructionInfo(0x0, "fp4.pack.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{
							/**
							 * shift the existing contents of 'rdest' left by 8, converts contents of rs1 and rs2 into
							 * fp4 format, and then packs them into bits [7:0] of rdest
							 */
							Register32 * fr = unit->float_regs->registers;

							uint32_t dest_reg = fr[instr.r.rd].u32 << 8;

							//convert contents of rs1 and rs2
							uint8_t converted_RS1 = static_cast<uint32_t>(f32tof4(fr[instr.r.rs1].f32)) << 4;
							uint8_t converted_RS2 = static_cast<uint32_t>(f32tof4(fr[instr.r.rs2].f32));

							//combine it all together
							fr[instr.r.rd].u32 = dest_reg | converted_RS1 | converted_RS2;
						}),
						InstructionInfo(0x1, "fp4.unpack.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{
							/**
							 * read the lowest 4 bits of rs1, upconvert to 32-bit float and store in array starting from rdest
							 */
							Register32 * fr = unit->float_regs->registers;
							_assert(instr.r.rd + 1 < 32);

							uint32_t packed_values = fr[instr.r.rs1].u32;
							for(int i = 0; i < 8; i++) {
								fr[instr.r.rd + i].u32 = f4tof32(packed_values >> (i * 4));
							}
						}),
						InstructionInfo(0x2, "bf16.pack.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{
							/**
							 * take RS1 and RS2 and pack them as BF16s into rdest
							 * 
							 * truncate all but the upper 7 mantissa bits. inspect the mantissa portion that was dropped
							 * and determine if rounding up/down is needed and also handle conversion for NaN/Inf
							 */
							Register32 * fr = unit->float_regs->registers;
							uint16_t cut_mantissa_rs1 = fr[instr.r.rs1].u16;	//use the uint16 datatype to literally just chop off the lower 16 bits lol
							uint16_t cut_mantissa_rs2 = fr[instr.r.rs2].u16;

							uint16_t rs1_upper = fr[instr.r.rs1].u32 >> 16;		//do the same for the upper vals
							uint16_t rs2_upper = fr[instr.r.rs2].u32 >> 16;

							uint32_t float1 = static_cast<uint32_t>(f32tobf16(rs1_upper, cut_mantissa_rs1)) << 16;
							uint16_t float2 = f32tobf16(rs2_upper, cut_mantissa_rs2);
							
							//combine it all together and dump it into the RD register
							fr[instr.r.rd].u32 = float1 | float2;
						}),
						InstructionInfo(0x3, "bf16.unpack.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{
							/**
							 * more or less just stuff the two BF16s back into an output reg from RS1
							 */

							Register32 * fr = unit->float_regs->registers;
							_assert(instr.r.rd + 1 < 32);
							uint32_t packed_values = fr[instr.r.rs1].u32;

							fr[instr.r.rd].u32 = packed_values & 0xFFFF0000;
							fr[instr.r.rd + 1].u32 = packed_values << 16;
						}),
						//================================FP4=====================================================
						InstructionInfo(0x4, "fp4.mul", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{

						}),
						InstructionInfo(0x5, "fp4.add", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{

						}),
						InstructionInfo(0x6, "fp4.dot.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{

						}),
						
						//================================BF16=======================================================
						//bf16 multiply
						InstructionInfo(0x7, "bf16.mul", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{
							

						}),
						//bf16 add
						InstructionInfo(0x8, "bf16.add", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL{

						}),
						//bf16 dot (regular)
						InstructionInfo(0x9,"bf16.dot", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 dot with f32
						InstructionInfo(0x10,"bf16.dot.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						
						//==================================BF16 Shared Prefix=======================================
						//bf16 store prefix
						InstructionInfo(0x11,"bf16.strpfx", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 restore prefix
						InstructionInfo(0x12,"bf16.rstpfx", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 multiply using shared prefix
						InstructionInfo(0x13,"bf16.mulpfx", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 add using shared prefix
						InstructionInfo(0x14,"bf16.addpfx", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 dot using shared prefix
						InstructionInfo(0x15,"bf16.dotpfx", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						}),
						//bf16 dot using shared prefix with f32
						InstructionInfo(0x16,"bf16.dotpfx.f32", InstrType::CUSTOM4, Encoding::R, RegFile::FLOAT, EXEC_DECL {

						})
						};

				// implementation of "traceray" instruction
				const inline InstructionInfo isa_custom0_funct3[8] =
					{
						InstructionInfo(0x0, META_DECL { return isa_custom0_000_imm[instr.u.imm_31_12 >> 3]; }),
						InstructionInfo(0x1, META_DECL { return isa_custom0_001_funct7[instr.r.funct7]; }), // r-type instruction to allow use of rs1 and rs2 register fields
						InstructionInfo(0x2, IMPL_NONE),
						InstructionInfo(0x3, IMPL_NONE),
						InstructionInfo(0x4, IMPL_NONE),
						InstructionInfo(0x5, "traceray", InstrType::CUSTOM7, Encoding::I, RegFile::FLOAT, MEM_REQ_DECL {
		MemoryRequest mem_req;
		mem_req.type = MemoryRequest::Type::STORE;
		mem_req.size = sizeof(rtm::Ray);
		mem_req.dst.push(DstReg(instr.rd, RegType::FLOAT32).u9, 9);
		mem_req.vaddr = 0xdeadbeefull;

		Register32* fr = unit->float_regs->registers;
		for(uint i = 0; i < sizeof(rtm::Ray) / sizeof(float); ++i)
			((float*)mem_req.data)[i] = fr[instr.i.rs1 + i].f32;

		return mem_req; }),

						// 2D sampling instruction
						InstructionInfo(0x6, "sample2d", InstrType::CUSTOM3, Encoding::I, RegFile::FLOAT, MEM_REQ_DECL {
		Register32* fr = unit->float_regs->registers;

		MemoryRequest mem_req;
		mem_req.type = MemoryRequest::Type::STORE;
		mem_req.size = 8;
		mem_req.dst.push(DstReg(instr.rd, RegType::FLOAT32).u9, 9);
		mem_req.vaddr = fr[instr.i.rs1].u32;

		((float*)mem_req.data)[0] = fr[instr.i.rs1 + 1].f32;
		((float*)mem_req.data)[1] = fr[instr.i.rs1 + 2].f32;

		//fr[instr.i.rd + 0].f32 = fr[instr.i.rs1 + 1].f32;
		//fr[instr.i.rd + 1].f32 = fr[instr.i.rs1 + 2].f32;
		//fr[instr.i.rd + 2].f32 = 0.5f;
		//fr[instr.i.rd + 3].f32 = 1.0f;

		return mem_req; }),
				};

				const inline InstructionInfo custom0 = {CUSTOM_OPCODE0, META_DECL{return isa_custom0_funct3[instr.i.funct3];
			}
		};

	}
}
}
}