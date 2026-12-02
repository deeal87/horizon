// HORIZON – Islands of Tomorrow
#include "Character/HorizonInputSet.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	UInputAction* MakeAction(UObject* Outer, FName Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}

	template <typename TModifier>
	TModifier* AddModifier(UInputMappingContext* Ctx, FEnhancedActionKeyMapping& Mapping)
	{
		TModifier* Mod = NewObject<TModifier>(Ctx);
		Mapping.Modifiers.Add(Mod);
		return Mod;
	}

	void MapNegated(UInputMappingContext* Ctx, UInputAction* Action, FKey Key)
	{
		AddModifier<UInputModifierNegate>(Ctx, Ctx->MapKey(Action, Key));
	}

	/** Maps a key to the Y axis of a 2D action (W/S style). */
	void MapToY(UInputMappingContext* Ctx, UInputAction* Action, FKey Key, bool bNegate)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(Action, Key);
		AddModifier<UInputModifierSwizzleAxis>(Ctx, M)->Order = EInputAxisSwizzle::YXZ;
		if (bNegate)
		{
			AddModifier<UInputModifierNegate>(Ctx, M);
		}
	}
}

UHorizonInputSet* UHorizonInputSet::CreateDefault(UObject* Outer)
{
	UHorizonInputSet* S = NewObject<UHorizonInputSet>(Outer);
	S->Context = NewObject<UInputMappingContext>(S, TEXT("IMC_Horizon_Default"));
	UInputMappingContext* C = S->Context;

	S->Move = MakeAction(S, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	MapToY(C, S->Move, EKeys::W, false);
	MapToY(C, S->Move, EKeys::S, true);
	C->MapKey(S->Move, EKeys::D);
	MapNegated(C, S->Move, EKeys::A);
	C->MapKey(S->Move, EKeys::Gamepad_Left2D);

	S->Look = MakeAction(S, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	C->MapKey(S->Look, EKeys::Mouse2D);
	FEnhancedActionKeyMapping& Stick = C->MapKey(S->Look, EKeys::Gamepad_Right2D);
	AddModifier<UInputModifierScalar>(C, Stick)->Scalar = FVector(3.f, 2.f, 1.f); // stick → deg/frame feel

	auto MapButton = [C](UInputAction* A, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			C->MapKey(A, K);
		}
	};

	S->Jump = MakeAction(S, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	MapButton(S->Jump, {EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom});

	S->Sprint = MakeAction(S, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	MapButton(S->Sprint, {EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick});

	S->Interact = MakeAction(S, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	MapButton(S->Interact, {EKeys::E, EKeys::Gamepad_FaceButton_Left});

	S->ToggleBuild = MakeAction(S, TEXT("IA_ToggleBuild"), EInputActionValueType::Boolean);
	MapButton(S->ToggleBuild, {EKeys::B, EKeys::Gamepad_DPad_Up});

	S->BuildConfirm = MakeAction(S, TEXT("IA_BuildConfirm"), EInputActionValueType::Boolean);
	MapButton(S->BuildConfirm, {EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger});

	S->BuildCancel = MakeAction(S, TEXT("IA_BuildCancel"), EInputActionValueType::Boolean);
	MapButton(S->BuildCancel, {EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right});

	S->BuildRotate = MakeAction(S, TEXT("IA_BuildRotate"), EInputActionValueType::Axis1D);
	MapButton(S->BuildRotate, {EKeys::R, EKeys::Gamepad_RightShoulder});
	MapNegated(C, S->BuildRotate, EKeys::Q);
	MapNegated(C, S->BuildRotate, EKeys::Gamepad_LeftShoulder);

	S->BuildCycle = MakeAction(S, TEXT("IA_BuildCycle"), EInputActionValueType::Axis1D);
	MapButton(S->BuildCycle, {EKeys::MouseWheelAxis, EKeys::Gamepad_DPad_Right});
	MapNegated(C, S->BuildCycle, EKeys::Gamepad_DPad_Left);

	S->BuildGrid = MakeAction(S, TEXT("IA_BuildGrid"), EInputActionValueType::Boolean);
	MapButton(S->BuildGrid, {EKeys::G, EKeys::Gamepad_DPad_Down});

	S->BuildDemolish = MakeAction(S, TEXT("IA_BuildDemolish"), EInputActionValueType::Boolean);
	MapButton(S->BuildDemolish, {EKeys::X, EKeys::Gamepad_FaceButton_Top});

	S->BuildRelocate = MakeAction(S, TEXT("IA_BuildRelocate"), EInputActionValueType::Boolean);
	MapButton(S->BuildRelocate, {EKeys::F, EKeys::Gamepad_LeftTrigger});

	S->Pause = MakeAction(S, TEXT("IA_Pause"), EInputActionValueType::Boolean);
	MapButton(S->Pause, {EKeys::Escape, EKeys::Gamepad_Special_Right});

	S->Emote = MakeAction(S, TEXT("IA_Emote"), EInputActionValueType::Boolean);
	MapButton(S->Emote, {EKeys::V, EKeys::Gamepad_RightThumbstick});

	S->Crafting = MakeAction(S, TEXT("IA_Crafting"), EInputActionValueType::Boolean);
	MapButton(S->Crafting, {EKeys::C, EKeys::Gamepad_Special_Left});

	return S;
}
