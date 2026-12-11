/* ----------------------------------------------------------------------------
 *   ___  ___  ___  ___       ___  ____  ___  _  _
 *  /__/ /__/ /  / /__  /__/ /__    /   /_   / |/ /
 * /    / \  /__/ ___/ ___/ ___/   /   /__  /    /  emulator
 *
 * ----------------------------------------------------------------------------
 * Copyright 2005 Greg Stanton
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
 * Memory.c (enhanced for BM7800: Bankset MARIA ROM, XM 128KB banked RAM,
 *           POKEY RANDOM register)
 * ----------------------------------------------------------------------------
 */
#include <stdlib.h>
#include <string.h>
#include "Memory.h"
#include "Equates.h"
#include "Bios.h"
#include "Cartridge.h"
#include "Pokey.h"
#include "Tia.h"
#include "Riot.h"

uint8_t memory_ram[MEMORY_SIZE] = {0};
uint8_t memory_rom[MEMORY_SIZE] = {0};
uint8_t memory_maria_rom[MEMORY_SIZE] = {0};
uint8_t memory_souper_ram[MEMORY_SOUPER_EXRAM_SIZE] = {0};
uint8_t memory_xm_ram[MEMORY_XM_RAM_SIZE] = {0};

static uint32_t pokey_rng_state = 0x13579BDFu;

static uint8_t memory_PokeyRandom(void)
{
   pokey_rng_state ^= pokey_rng_state << 13;
   pokey_rng_state ^= pokey_rng_state >> 17;
   pokey_rng_state ^= pokey_rng_state << 5;
   return (uint8_t)(pokey_rng_state & 0xFF);
}

void memory_Reset(void)
{
   uint32_t index;
   for(index = 0; index < MEMORY_SIZE; index++)
   {
      memory_ram[index] = 0;
      memory_rom[index] = 1;
      memory_maria_rom[index] = 0;
   }
   for(index = 0; index < 16384; index++)
      memory_rom[index] = 0;
   memset(memory_xm_ram, 0, sizeof(memory_xm_ram));
   cartridge_xm_ctrl = 0;
}

uint16_t memory_souper_GetRamAddress(uint16_t address)
{
   uint8_t page = (address - 0x4000) >> 12;
   if((cartridge_souper_mode & CARTRIDGE_SOUPER_MODE_EXS) != 0)
   {
      if(address >= 0x6000 && address < 0x7000)
         page = cartridge_souper_ram_page_bank[0];
      else if(address >= 0x7000 && address < 0x8000)
         page = cartridge_souper_ram_page_bank[1];
   }
   return (address & 0x0fff) | ((uint16_t)page << 12);
}

uint8_t memory_Read(uint16_t address)
{
   switch ( address )
   {
      case INTIM:
      case INTIM | 0x2:
         memory_ram[INTFLG] &= 0x7f;
         return memory_ram[INTIM];
      case INTFLG:
      case INTFLG | 0x2:
         memory_ram[INTFLG] &= 0x7f;
         return memory_ram[INTFLG];
      default:
         if(cartridge_pokey_address && address == (uint16_t)(cartridge_pokey_address + 0x0A))
            return memory_PokeyRandom();
         if(cartridge_xm && (cartridge_xm_ctrl & 0x08) && address >= 0x4000 && address < 0x8000)
         {
            uint32_t xm_offset = ((uint32_t)(cartridge_xm_ctrl & 0x07) << 14) | (address - 0x4000);
            return memory_xm_ram[xm_offset];
         }
         if(cartridge_type == CARTRIDGE_TYPE_SOUPER && address >= 0x4000 && address < 0x8000)
            return memory_souper_ram[memory_souper_GetRamAddress(address)];
         break;
   }

   return memory_ram[address];
}

void memory_Write(uint16_t address, uint8_t data)
{
   /* Expansion Module (XM) banked RAM at $4000-$7FFF when enabled via $0470 bit 3. */
   if(cartridge_xm && (cartridge_xm_ctrl & 0x08) && address >= 0x4000 && address < 0x8000)
   {
      uint32_t xm_offset = ((uint32_t)(cartridge_xm_ctrl & 0x07) << 14) | (address - 0x4000);
      memory_xm_ram[xm_offset] = data;
      return;
   }

   if(!memory_rom[address])
   {
      switch(address)
      {
         case WSYNC:
            if(!(cartridge_flags & 128))
               memory_ram[WSYNC] = true;
            break;
         case INPTCTRL:
            if(data == 22 && cartridge_IsLoaded())
               cartridge_Store();
            else if(data == 2 && bios_enabled)
               bios_Store();
            break;
         case INPT0:
         case INPT1:
         case INPT2:
         case INPT3:
         case INPT4:
         case INPT5:
            break;
         case AUDC0:
            tia_SetRegister(AUDC0, data);
            break;
         case AUDC1:
            tia_SetRegister(AUDC1, data);
            break;
         case AUDF0:
            tia_SetRegister(AUDF0, data);
            break;
         case AUDF1:
            tia_SetRegister(AUDF1, data);
            break;
         case AUDV0:
            tia_SetRegister(AUDV0, data);
            break;
         case AUDV1:
            tia_SetRegister(AUDV1, data);
            break;
         case SWCHA:
            riot_SetDRA(data);
            break;
         case SWCHB:
            riot_SetDRB(data);
            break;
         case TIM1T:
         case TIM1T | 0x8:
            riot_SetTimer(TIM1T, data);
            break;
         case TIM8T:
         case TIM8T | 0x8:
            riot_SetTimer(TIM8T, data);
            break;
         case TIM64T:
         case TIM64T | 0x8:
            riot_SetTimer(TIM64T, data);
            break;
         case T1024T:
         case T1024T | 0x8:
            riot_SetTimer(T1024T, data);
            break;
         default:
            /* XM control register at $0470 (XCTRL):
             * bits 0-2: 16KB RAM bank (0..7)
             * bit  3:   enable XM RAM at $4000-$7FFF
             * bit  4:   enable XM POKEY at $0450 */
            if(cartridge_xm && address == 0x0470)
            {
               cartridge_xm_ctrl = data;
               if (data & 0x10)
                  cartridge_pokey_address = 0x0450;
               break;
            }
            if(cartridge_type == CARTRIDGE_TYPE_SOUPER && address >= 0x4000 && address < 0x8000)
            {
               memory_souper_ram[memory_souper_GetRamAddress(address)] = data;
               break;
            }
            /* Route writes to POKEY mapped below $4000 ($0440, $0450, $0800). */
            if(cartridge_pokey_address && cartridge_pokey_address < 0x4000 &&
               address >= cartridge_pokey_address &&
               address < (uint16_t)(cartridge_pokey_address + 10))
            {
               pokey_SetRegister((uint16_t)(POKEY_AUDF1 + (address - cartridge_pokey_address)), data);
               break;
            }
            memory_ram[address] = data;
            if(address >= 8256 && address <= 8447)
               memory_ram[address - 8192] = data;
            else if(address >= 8512 && address <= 8702)
               memory_ram[address - 8192] = data;
            else if(address >= 64 && address <= 255)
               memory_ram[address + 8192] = data;
            else if(address >= 320 && address <= 511)
               memory_ram[address + 8192] = data;
            break;
      }
   }
   else
      cartridge_Write(address, data);
}

void memory_WriteROM(uint16_t address, uint16_t size, const uint8_t* data)
{
   uint32_t index;

   if(((uint32_t)address + size) <= MEMORY_SIZE && data != NULL)
   {
      for(index = 0; index < size; index++)
      {
         memory_ram[address + index] = data[index];
         memory_rom[address + index] = 1;
      }
   }
}

void memory_WriteMariaROM(uint16_t address, uint16_t size, const uint8_t* data)
{
   if(((uint32_t)address + size) <= MEMORY_SIZE && data != NULL)
      memcpy(memory_maria_rom + address, data, size);
}

void memory_ClearROM(uint16_t address, uint16_t size)
{
   uint32_t index;

   if(((uint32_t)address + size) <= MEMORY_SIZE)
   {
      for(index = 0; index < size; index++)
      {
         memory_ram[address + index] = 0;
         memory_rom[address + index] = 0;
      }
   }
}
