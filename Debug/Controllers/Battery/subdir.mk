################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Controllers/Battery/jk_bms_485.c \
../Controllers/Battery/jkbms.c 

OBJS += \
./Controllers/Battery/jk_bms_485.o \
./Controllers/Battery/jkbms.o 

C_DEPS += \
./Controllers/Battery/jk_bms_485.d \
./Controllers/Battery/jkbms.d 


# Each subdirectory must supply rules for building sources it contributes
Controllers/Battery/%.o Controllers/Battery/%.su Controllers/Battery/%.cyclo: ../Controllers/Battery/%.c Controllers/Battery/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m7 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F746xx -c -I../Core/Inc -I../Controllers -I../Drivers/STM32F7xx_HAL_Driver/Inc -I../Drivers/STM32F7xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F7xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Controllers-2f-Battery

clean-Controllers-2f-Battery:
	-$(RM) ./Controllers/Battery/jk_bms_485.cyclo ./Controllers/Battery/jk_bms_485.d ./Controllers/Battery/jk_bms_485.o ./Controllers/Battery/jk_bms_485.su ./Controllers/Battery/jkbms.cyclo ./Controllers/Battery/jkbms.d ./Controllers/Battery/jkbms.o ./Controllers/Battery/jkbms.su

.PHONY: clean-Controllers-2f-Battery

