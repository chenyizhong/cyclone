/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 Keypad_Config 按键解码 按键配置 for 各別儀表機種
 * @author Scott Lin
 * @date 2024-10-11 
 * @version for SFT4.1
 * @property ：核心组件 按键解码 按键配置
—————————————————————————————————————————————————————————————————————————————————*/
/** @brief 组件 *.h 头文件 放置区 */ 
#include "Keypad_Decoder.h"

/** @brief 以下區域為 Keypad_Decode_Table_xxxx.xlsx 表格 配置後產出的 代碼 黏貼區 */

//单颗红外IC 解码Table				
const uint16_t Keypad_Decoder_Source_RMT_1[][2] = 				
{	                             
	// 从上到下，从做到右                       			
	{  0xAA84	, KF_ATM1	   		},
	{  0xAA83	, KF_ATM2	   		},
	{  0xAA82	, KF_ATM3	   		},
	{  0xAA81	, KF_ATM4	   		},
	{  0xAA85	, KF_ATM5	   		},
	{  0xAA86	, KF_ATM6	   		},
	{  0xAA87	, KF_ATM7	   		},
	{  0xAA88	, KF_ATM8	   		},

	{  0x00	, KF_NA	            	},
};			           			           	           		           		

//两颗红外IC 解码Table	
const uint16_t Keypad_Decoder_Source_RMT_2[][2] = 				
{	                                                    			

	{  0xAA0A	, KF_Number_1	   	},
	{  0xAA09	, KF_Number_2	   	},
	{  0xAA08	, KF_Number_3	   	},

	{  0xAA0E	, KF_Number_4	   	},
	{  0xAA0D	, KF_Number_5	   	},
	{  0xAA0C	, KF_Number_6	   	},

	{  0xAA13	, KF_Number_7	   	},
	{  0xAA12	, KF_Number_8	   	},
	{  0xAA11	, KF_Number_9	   	},

	{  0xAA19	, KF_RESERVE2	    },	    // 尚不确定功能: 右边 Key 左下 "-"       	
	{  0xAA18	, KF_Number_0	   	},
	{  0xAA17	, KF_ENTER	   	    },

	{  0xAA07	, KF_FAST	   	    },
	{  0xAA0B	, KF_SLOW	   	    },

	{  0x0000	, KF_NA	    		},	           	
			           	
};			           			           	
	
const uint16_t Keypad_Decoder_Source_RMT_3[][2] = 				
{	                                                    						          	
	{  0xAA11	, KF_UP	  	        },	    // 升降+         	
	{  0xAA16	, KF_DOWN	  	    },	    // 升降-         	
	
    {  0xAA0C	, KF_TV_POWER	  	},	    // TV电源开关         	
	{  0xAA08	, KF_MUTE	  	    },	    // 喇叭静音        	
	{  0xAA05	, KF_VOLUME_UP	  	},	    // 音量+        	
	{  0xAA03	, KF_VOLUME_DOWN	},	    // 音量- 

	{  0xAA0B	, KF_RESERVE1	    },	    // 尚不确定功能: 左边 Key 右上       	
	{  0xAA07	, KF_CHANNEL_LAST	},	    // 上个频道   PS: 不确定  KF_BACK ?  	
	{  0xAA04	, KF_CHANNEL_UP	  	},	    // 频道+        	
	{  0xAA10	, KF_CHANNEL_DOWN	},	    // 频道- 
	
	{  0x00		, KF_NA	    	},
		          	
};	

const uint16_t Keypad_Decoder_Source_RMT_4[][2] = 				
{	                                                    						        
	// 扶手快捷 - 暂不管
	{  0x0000	, KF_QI_UP	   	    	},
	{  0x0000	, KF_QI_DOWN	   	    },
	{  0x0000	, KF_QS_FAST	   	    },
	{  0x0000	, KF_QS_SLOW	   	    },

	{  0x00		, KF_NA	    		},
		          	
};	

/* 按键来源#5 SubBoard-TINY MCUS    Key Code解码Table*/				
const uint16_t Keypad_Decoder_Source_SubBoard[][2] = 				
{	                  
	{  0x000D	, KF_ACCESSIBILITY	    },
	{  0x000C	, KF_PAUSE	          	},
	{  0x0002	, KF_START	          	},
	{  0x0001	, KF_STOP	          	},

	{  0x00	, KF_NA	            	},
};		


/* 组合键 虚拟按键 选择    Key Code 解码Table*/								                                                  						
const uint8_t Keypad_Decoder_Combination_Cyclone[][KD_COMBIN_INFO_ARRAY_SIZE] = 							                                                  						
{//	  输入#1	    	   输入#2	  	   输入#3	 	输入#4	 	输入#5	 	输入#6	 	输入#7	 	输入#8	   	Hold Sec		输出 Key Code		
	{ KF_NA	      	, KF_NA	    	, KF_NA	   	, KF_NA		, KF_NA		, KF_NA		, KF_NA		, KF_NA		, 0	        	, KF_NA	         	},
};
		

/** @brief 以上區域為 Keypad_Decode_Table_xxxx.xlsx 表格 配置後產出的 代碼 黏貼區 */



/** @brief 按键解码 Config 配置文件，Keypad_Decoder_Config_t Key_Decoder_Config 變量名稱不能修改 **/
/** @brief 根據儀表硬件設計 的按鍵通道  來配置上述的 Excel產出代碼 ，沒有用到的按鍵通道 輸入NULL*/
Keypad_Decoder_Config_t Keypad_Decoder_Config_Setting[KEY_CHN_MAX] = 
{   
    {
        .Decoder_Table_ptr = Keypad_Decoder_Source_RMT_1,
    },
    {
        .Decoder_Table_ptr = Keypad_Decoder_Source_RMT_2,
    },
	{
        .Decoder_Table_ptr = Keypad_Decoder_Source_RMT_3,
    },
	{
        .Decoder_Table_ptr = Keypad_Decoder_Source_RMT_4,
    },
    {
        .Decoder_Table_ptr = Keypad_Decoder_Source_SubBoard,
    },
	{
        .Decoder_Table_ptr = NULL,
    },
	{
        .Decoder_Table_ptr = NULL,
    },
	{
        .Decoder_Table_ptr = NULL,
    },
    {
        .Decoder_Table_ptr = NULL,
    }
};

/** @brief 按键来源 Key Code解码 Table 指針取得函數，函數名稱不能修改	*/			
Keypad_Decoder_Config_t * Keypad_Decoder_Table_Config_Ptr_Get(void) 
{
	return Keypad_Decoder_Config_Setting;
}         	  

		           	           	          			                   			                   	
/* 组合键 虚拟按键 选择    Key Code 解码Table*/		
const void * Keypad_Decoder_Table_Combination_Ptr_Get(void)
{
	return Keypad_Decoder_Combination_Cyclone;
} 
		
		             		           		          		       		           		                	
