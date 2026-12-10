#include "flash.h"

////FLASH write function: 5 x u16 data
void FLASH_W(u32 add,u16 dat,u16 dat2,u16 dat3,u16 dat4,u16 dat5)
{
	 FLASH_Unlock();  //unlock FLASH program/erase operations
     FLASH_ClearFlag(FLASH_FLAG_BSY|FLASH_FLAG_EOP|FLASH_FLAG_PGERR|FLASH_FLAG_WRPRTERR);//clear flag bits
     FLASH_ErasePage(add);     //erase the page at specified address
     FLASH_ProgramHalfWord(add,dat);   //write dat   at addr+0
	 FLASH_ProgramHalfWord(add+2,dat2);//write dat2  at addr+2
	 FLASH_ProgramHalfWord(add+4,dat3);//write dat3  at addr+4
	 FLASH_ProgramHalfWord(add+6,dat4);//write dat4  at addr+6
	 FLASH_ProgramHalfWord(add+8,dat5);//write dat5  at addr+8
     FLASH_ClearFlag(FLASH_FLAG_BSY|FLASH_FLAG_EOP|FLASH_FLAG_PGERR|FLASH_FLAG_WRPRTERR);//clear flag bits
     FLASH_Lock();    //lock FLASH program/erase operations
}

//FLASH read function
u16 FLASH_R(u32 add)
{
	u16 a;
    a = *(u16*)(add);//read from the specified FLASH address
	return a;
}
