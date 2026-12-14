#pragma once

#include "CoreMinimal.h"
#include "SCOrdinaryMove.generated.h"

UENUM(BlueprintType, meta = (ToolTip = "探索角色使用的基础移动动作。"))
enum class ESCOrdinaryMove : uint8
{
	Walk UMETA(ToolTip = "角色以步行方式移动。"),
	Jump UMETA(ToolTip = "角色执行跳跃动作。"),
	Run UMETA(ToolTip = "角色以奔跑方式移动。"),
	Crouch UMETA(ToolTip = "角色采用蹲伏姿态。"),
};
