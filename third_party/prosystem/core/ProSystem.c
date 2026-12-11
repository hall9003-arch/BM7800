/* ----------------------------------------------------------------------------
 *   ___  ___  ___  ___       ___  ____  ___  _  _
 *  /__/ /__/ /  / /__  /__/ /__    /   /_   / |/ /
 * /    / \  /__/ ___/ ___/ ___/   /   /__  /    /  emulator
 *
 * ----------------------------------------------------------------------------
 * Copyright 2003,2004 Greg Stanton
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 * ----------------------------------------------------------------------------
 * ProSystem.c (fixed BIOS save-state bounds & added XM save-state support)
 * ----------------------------------------------------------------------------
 */
#include "ProSystem.h"
#include <string.h>
#include "Equates.h"
#include "Bios.h"
#include "Cartridge.h"
#include "Maria.h"
#include "Memory.h"
#include "Region.h"
#include "Riot.h"
#include "Sally.h"
#include "Tia.h"
#include "Pokey.h"
#include "BupChip.h"
#define PRO_SYSTEM_STATE_HEADER "PRO-SYSTEM STATE"

static uint32_t prosystem_cycles = 0;
uint16_t prosystem_frequency     = 60;
uint16_t prosystem_scanlines     = 262;

void prosystem_Reset(void)
{
   if(!cartridge_IsLoaded())
      return;

   sally_Reset();
   region_Reset();
   tia_Clear();
   tia_Reset();
   pokey_Clear();
   pokey_Reset();
   memory_Reset();
   maria_Clear();
   maria_Reset();
   riot_Reset();

   if(bios_enabled)
      bios_Store();
   else
      cartridge_Store();

   prosystem_cycles = sally_ExecuteRES();
}

void prosystem_ExecuteFrame(const uint8_t* input)
{
   uint32_t scanlinesPerBupchipTick;
   uint32_t bupchipTickScanlines = 0;
   uint32_t currentBupchipTick   = 0;

   riot_SetInput(input);
   scanlinesPerBupchipTick = (prosystem_scanlines - 1) / 4;

   for(maria_scanline = 1; maria_scanline <= prosystem_scanlines; maria_scanline++)
   {
      uint32_t cycles;
      if(maria_scanline == maria_displayArea.top)
         memory_ram[MSTAT] = 0;
      if(maria_scanline == maria_displayArea.bottom)
         memory_ram[MSTAT] = 128;

      prosystem_cycles %= 456;
      while(prosystem_cycles < 28)
      {
         cycles = sally_ExecuteInstruction();
         prosystem_cycles += (cycles << 2);

         if(riot_timing)
            riot_UpdateTimer(cycles);

         if(memory_ram[WSYNC] && !(cartridge_flags & CARTRIDGE_WSYNC_MASK))
         {
            prosystem_cycles  = 456;
            memory_ram[WSYNC] = false;
            break;
         }
      }

      cycles = maria_RenderScanline();
      if(cartridge_flags & CARTRIDGE_CYCLE_STEALING_MASK)
         prosystem_cycles += cycles;

      while(prosystem_cycles < 456)
      {
         cycles = sally_ExecuteInstruction();
         prosystem_cycles += (cycles << 2);
         if(riot_timing)
            riot_UpdateTimer(cycles);

         if(memory_ram[WSYNC] && !(cartridge_flags & CARTRIDGE_WSYNC_MASK))
         {
            prosystem_cycles = 456;
            memory_ram[WSYNC] = false;
            break;
         }
      }
      tia_Process(2);
      if(cartridge_pokey_address)
         pokey_Process(2);

      if(cartridge_bupchip)
      {
         bupchipTickScanlines++;
         if(bupchipTickScanlines == scanlinesPerBupchipTick)
         {
            bupchipTickScanlines = 0;
            bupchip_Process(currentBupchipTick);
            currentBupchipTick++;
         }
      }
   }
}

size_t prosystem_SaveSize(bool fast_saves)
{
   size_t size = 16 + 1 + 4 + 32 + 8 + 16384;
   if (fast_saves)
   {
      if (bios_enabled)
         size += 8 + bios_size;
      size += TIA_BUFFER_SIZE + 2 * (6 + 3 * 8) + 1;
      size += 8 + 4 * 4 + 1 + 5 * 8 + 4 * 16 + 8 + 2 * 8 + 8 + 3;
   }
   if (cartridge_type == CARTRIDGE_TYPE_SUPERCART_RAM)
      size += 16384;
   else if (cartridge_type == CARTRIDGE_TYPE_SOUPER)
      size += 5 + sizeof(memory_souper_ram) + 3;
   if (cartridge_xm)
      size += 1 + sizeof(memory_xm_ram);
   return size;
}

bool prosystem_Save(char *buffer, bool fast_saves)
{
   uint32_t size = 0;
   uint32_t index;

   for(index = 0; index < 16; index++)
      buffer[size + index] = PRO_SYSTEM_STATE_HEADER[index];
   size += 16;

   buffer[size++] = 1;
   for(index = 0; index < 4; index++)
      buffer[size + index] = 0;
   size += 4;

   for(index = 0; index < 32; index++)
      buffer[size + index] = cartridge_digest[index];
   size += 32;

   buffer[size++] = sally_a;
   buffer[size++] = sally_x;
   buffer[size++] = sally_y;
   buffer[size++] = sally_p;
   buffer[size++] = sally_s;
   buffer[size++] = sally_pc.b.l;
   buffer[size++] = sally_pc.b.h;
   buffer[size++] = cartridge_bank;

   for(index = 0; index < 16384; index++)
      buffer[size + index] = memory_ram[index];
   size += 16384;

   if (fast_saves)
   {
      if (bios_enabled)
      {
         uint32_t bios_base = MEMORY_SIZE - bios_size;
         save_uint32_to_buffer(buffer, &size, bios_size);
         for(index = 0; index < bios_size; index++)
            buffer[size + index] = memory_ram[bios_base + index];
         size += bios_size;
      }

      for(index = 0; index < TIA_BUFFER_SIZE; index++)
         buffer[size + index] = tia_buffer[index];
      size += TIA_BUFFER_SIZE;

      for(index = 0; index < 2; index++)
      {
         buffer[size++] = tia_volume[index];
         buffer[size++] = tia_counterMax[index];
         buffer[size++] = tia_counter[index];
         buffer[size++] = tia_audc[index];
         buffer[size++] = tia_audf[index];
         buffer[size++] = tia_audv[index];

         save_uint32_to_buffer(buffer, &size, tia_poly4Cntr[index]);
         save_uint32_to_buffer(buffer, &size, tia_poly5Cntr[index]);
         save_uint32_to_buffer(buffer, &size, tia_poly9Cntr[index]);
      }
      buffer[size++] = tia_soundCntr;

      save_uint32_to_buffer(buffer, &size, pokey_soundCntr);

      for(index = 0; index < 4; index++)
      {
         buffer[size++] = pokey_audf[index];
         buffer[size++] = pokey_audc[index];
         buffer[size++] = pokey_output[index];
         buffer[size++] = pokey_outVol[index];
      }
      buffer[size++] = pokey_audctl;

      save_uint32_to_buffer(buffer, &size, pokey_poly17Size);
      save_uint32_to_buffer(buffer, &size, pokey_polyAdjust);
      save_uint32_to_buffer(buffer, &size, pokey_poly04Cntr);
      save_uint32_to_buffer(buffer, &size, pokey_poly05Cntr);
      save_uint32_to_buffer(buffer, &size, pokey_poly17Cntr);

      for(index = 0; index < 4; index++)
      {
         save_uint32_to_buffer(buffer, &size, pokey_divideMax[index]);
         save_uint32_to_buffer(buffer, &size, pokey_divideCount[index]);
      }

      save_uint32_to_buffer(buffer, &size, pokey_sampleMax);

      for(index = 0; index < 2; index++)
      {
         save_uint32_to_buffer(buffer, &size, pokey_sampleCount[index]);
      }

      save_uint32_to_buffer(buffer, &size, pokey_baseMultiplier);

      buffer[size++] = pokey_skctl;
      buffer[size++] = pokey_filterSample[0];
      buffer[size++] = pokey_filterSample[1];
   }

   if(cartridge_type == CARTRIDGE_TYPE_SUPERCART_RAM)
   {
      for(index = 0; index < 16384; index++)
         buffer[size + index] = memory_ram[16384 + index];
      size += 16384;
   }
   else if(cartridge_type == CARTRIDGE_TYPE_SOUPER)
   {
      buffer[size++] = cartridge_souper_chr_bank[0];
      buffer[size++] = cartridge_souper_chr_bank[1];
      buffer[size++] = cartridge_souper_mode;
      buffer[size++] = cartridge_souper_ram_page_bank[0];
      buffer[size++] = cartridge_souper_ram_page_bank[1];
      for(index = 0; index < sizeof(memory_souper_ram); index++)
         buffer[size + index] = memory_souper_ram[index];
      size += sizeof(memory_souper_ram);
      buffer[size++] = bupchip_flags;
      buffer[size++] = bupchip_volume;
      buffer[size++] = bupchip_current_song;
   }

   if(cartridge_xm)
   {
      buffer[size++] = cartridge_xm_ctrl;
      memcpy(buffer + size, memory_xm_ram, sizeof(memory_xm_ram));
      size += sizeof(memory_xm_ram);
   }

   return true;
}

bool prosystem_Load(const char *buffer, bool fast_saves)
{
   uint32_t index;
   char digest[33] = {0};
   uint32_t offset = 0;

   for(index = 0; index < 16; index++)
   {
      if(buffer[offset + index] != PRO_SYSTEM_STATE_HEADER[index])
         return false;
   }
   offset += 16;
   offset += 1;
   offset += 4;

   for(index = 0; index < 32; index++)
      digest[index] = buffer[offset + index];
   offset += 32;

   if(strcmp(cartridge_digest, digest) != 0)
      return false;

   sally_a      = (uint8_t)buffer[offset++];
   sally_x      = (uint8_t)buffer[offset++];
   sally_y      = (uint8_t)buffer[offset++];
   sally_p      = (uint8_t)buffer[offset++];
   sally_s      = (uint8_t)buffer[offset++];
   sally_pc.b.l = (uint8_t)buffer[offset++];
   sally_pc.b.h = (uint8_t)buffer[offset++];

   cartridge_StoreBank((uint8_t)buffer[offset++]);

   for(index = 0; index < 16384; index++)
      memory_ram[index] = (uint8_t)buffer[offset + index];
   offset += 16384;

   if (fast_saves)
   {
      if (bios_enabled)
      {
         uint32_t saved_bios_size = read_uint32_from_buffer(buffer, &offset);
         if (saved_bios_size <= MEMORY_SIZE)
         {
            uint32_t bios_base = MEMORY_SIZE - saved_bios_size;
            bios_size = (uint16_t)saved_bios_size;
            for(index = 0; index < saved_bios_size; index++)
               memory_ram[bios_base + index] = (uint8_t)buffer[offset + index];
         }
         offset += saved_bios_size;
      }

      for(index = 0; index < TIA_BUFFER_SIZE; index++)
         tia_buffer[index] = (uint8_t)buffer[offset + index];
      offset += TIA_BUFFER_SIZE;

      for(index = 0; index < 2; index++)
      {
         tia_volume[index]     = (uint8_t)buffer[offset++];
         tia_counterMax[index] = (uint8_t)buffer[offset++];
         tia_counter[index]    = (uint8_t)buffer[offset++];
         tia_audc[index]       = (uint8_t)buffer[offset++];
         tia_audf[index]       = (uint8_t)buffer[offset++];
         tia_audv[index]       = (uint8_t)buffer[offset++];
         tia_poly4Cntr[index]  = read_uint32_from_buffer(buffer, &offset);
         tia_poly5Cntr[index]  = read_uint32_from_buffer(buffer, &offset);
         tia_poly9Cntr[index]  = read_uint32_from_buffer(buffer, &offset);
      }
      tia_soundCntr = (uint8_t)buffer[offset++];

      pokey_soundCntr = read_uint32_from_buffer(buffer, &offset);

      for(index = 0; index < 4; index++)
      {
         pokey_audf[index]   = (uint8_t)buffer[offset++];
         pokey_audc[index]   = (uint8_t)buffer[offset++];
         pokey_output[index] = (uint8_t)buffer[offset++];
         pokey_outVol[index] = (uint8_t)buffer[offset++];
      }
      pokey_audctl = (uint8_t)buffer[offset++];

      pokey_poly17Size = read_uint32_from_buffer(buffer, &offset);
      pokey_polyAdjust = read_uint32_from_buffer(buffer, &offset);
      pokey_poly04Cntr = read_uint32_from_buffer(buffer, &offset);
      pokey_poly05Cntr = read_uint32_from_buffer(buffer, &offset);
      pokey_poly17Cntr = read_uint32_from_buffer(buffer, &offset);

      for(index = 0; index < 4; index++)
      {
         pokey_divideMax[index]   = read_uint32_from_buffer(buffer, &offset);
         pokey_divideCount[index] = read_uint32_from_buffer(buffer, &offset);
      }

      pokey_sampleMax = read_uint32_from_buffer(buffer, &offset);

      for(index = 0; index < 2; index++)
      {
         pokey_sampleCount[index] = read_uint32_from_buffer(buffer, &offset);
      }

      pokey_baseMultiplier = read_uint32_from_buffer(buffer, &offset);

      pokey_skctl           = (uint8_t)buffer[offset++];
      pokey_filterSample[0] = (uint8_t)buffer[offset++];
      pokey_filterSample[1] = (uint8_t)buffer[offset++];
   }

   if(cartridge_type == CARTRIDGE_TYPE_SUPERCART_RAM)
   {
      for(index = 0; index < 16384; index++)
         memory_ram[16384 + index] = (uint8_t)buffer[offset + index];
      offset += 16384;
   }
   else if(cartridge_type == CARTRIDGE_TYPE_SOUPER)
   {
      cartridge_souper_chr_bank[0]      = (uint8_t)buffer[offset++];
      cartridge_souper_chr_bank[1]      = (uint8_t)buffer[offset++];
      cartridge_souper_mode             = (uint8_t)buffer[offset++];
      cartridge_souper_ram_page_bank[0] = (uint8_t)buffer[offset++];
      cartridge_souper_ram_page_bank[1] = (uint8_t)buffer[offset++];
      for(index = 0; index < sizeof(memory_souper_ram); index++)
         memory_souper_ram[index] = (uint8_t)buffer[offset++];
      bupchip_flags        = (uint8_t)buffer[offset++];
      bupchip_volume       = (uint8_t)buffer[offset++];
      bupchip_current_song = (uint8_t)buffer[offset++];
      bupchip_StateLoaded();
   }

   if(cartridge_xm)
   {
      cartridge_xm_ctrl = (uint8_t)buffer[offset++];
      memcpy(memory_xm_ram, buffer + offset, sizeof(memory_xm_ram));
      offset += sizeof(memory_xm_ram);
   }

   return true;
}

void prosystem_Close(bool persistent_data)
{
   bupchip_Release();
   cartridge_Release(persistent_data);
   maria_Reset();
   maria_Clear();
   memory_Reset();
   tia_Reset();
   tia_Clear();
}

uint32_t read_uint32_from_buffer(const char* buffer, uint32_t* offset)
{
   uint32_t index = *offset;
   *offset += 8;
   return ((uint32_t)(uint8_t)buffer[index]     & 0xF) << 28 |
          ((uint32_t)(uint8_t)buffer[index + 1] & 0xF) << 24 |
          ((uint32_t)(uint8_t)buffer[index + 2] & 0xF) << 20 |
          ((uint32_t)(uint8_t)buffer[index + 3] & 0xF) << 16 |
          ((uint32_t)(uint8_t)buffer[index + 4] & 0xF) << 12 |
          ((uint32_t)(uint8_t)buffer[index + 5] & 0xF) << 8  |
          ((uint32_t)(uint8_t)buffer[index + 6] & 0xF) << 4  |
          ((uint32_t)(uint8_t)buffer[index + 7] & 0xF);
}

void save_uint32_to_buffer(char* buffer, uint32_t* size, uint32_t data)
{
   int i;
   uint8_t shiftby = 32;
   uint32_t index = *size;
   *size += 8;
   for (i = 0; i < 8; i++)
      buffer[index++] = (char)((data >> (shiftby -= 4)) & 0xF);
}
