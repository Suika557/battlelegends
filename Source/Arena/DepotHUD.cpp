#include "Yard.h"
#include "DepotRange.h"
#include "Engine/Engine.h"
#include "DepotCharacter.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void AYardHUD::DrawHitMarker(const ADepotCharacter& Player, float AimX, float AimY)
{
	const FDepotHitMarker& Marker = Player.HitMarker;
	constexpr float ReferenceHeight = 1080.f;
	constexpr float InnerRadius = 25.f;
	constexpr float Length = 18.f;
	constexpr float Travel = 5.f;
	constexpr float Separation = 4.5f;
	constexpr float ContractEnd = .35f;
	constexpr float FadeStart = .5f;
	constexpr float HitWidth = 1.4f;
	constexpr float KillWidth = 2.f;
	constexpr float OutlineWidth = .8f;

	const float Scale = Canvas->SizeY / ReferenceHeight;
	const float Phase = 1.f - Marker.Remaining / FDepotHitMarker::Duration;
	const float Alpha = 1.f - FMath::SmoothStep(FadeStart, 1.f, Phase);
	const float Radius = InnerRadius + Travel * (1.f - FMath::SmoothStep(0.f, ContractEnd, Phase));
	const float Width = FMath::Max(1.f, (Marker.bKill ? KillWidth : HitWidth) * Scale);
	const FLinearColor Color = Marker.bKill ? FLinearColor(1.f, .58f, .035f, Alpha) : FLinearColor(1.f, 1.f, 1.f, Alpha);
	const FVector2D Center(AimX, AimY);

	// Keep each pair centered on its diagonal and leave the sight picture open.
	for(int32 Horizontal : {-1, 1})
	{
		for(int32 Vertical : {-1, 1})
		{
			const FVector2D Direction = FVector2D(Horizontal, Vertical).GetSafeNormal();
			const FVector2D Normal(-Direction.Y, Direction.X);
			const int32 Count = Marker.bHeadshot ? 2 : 1;
			for(int32 Index = 0; Index < Count; ++Index)
			{
				const float Shift = (Index - (Count - 1) * .5f) * Separation;
				const FVector2D Start = Center + (Direction * Radius + Normal * Shift) * Scale;
				const FVector2D End = Start + Direction * (Length * Scale);
				DrawLine(Start.X, Start.Y, End.X, End.Y, FLinearColor(0.f, 0.f, 0.f, .48f * Alpha), Width + OutlineWidth * Scale);
				DrawLine(Start.X, Start.Y, End.X, End.Y, Color, Width);
			}
		}
	}
}

void AYardHUD::DrawFatalLine(const FString& Text, float CenterY, float Scale, FLinearColor Color)
{
	DrawCenteredText(Text, Canvas->SizeX * .5f, CenterY, Scale, Color);
}

void AYardHUD::DrawCenteredText(const FString& Text, float CenterX, float CenterY, float Scale, FLinearColor Color)
{
	float Width, Height;
	GetTextSize(Text, Width, Height, nullptr, Scale);
	DrawText(Text, Color, CenterX - Width * .5f, CenterY - Height * .5f, nullptr, Scale);
}

void AYardHUD::DrawRangeText(const FString& Text, float CenterX, float CenterY, float Size, FLinearColor Color)
{
	auto Font = GEngine->GetLargeFont();
	float Width, Height;
	GetTextSize(Text, Width, Height, Font);
	const float Scale = Size / FMath::Max(1.f, Height);
	DrawText(Text, Color, CenterX - Width * Scale * .5f, CenterY - Height * Scale * .5f, Font, Scale);
}

void AYardHUD::DrawRangePanel(float CenterX, float CenterY, float Width, float Height, FLinearColor Edge)
{
	const float S = FMath::Min(Canvas->SizeX / 1440.f, Canvas->SizeY / 810.f);
	const FLinearColor Ink(.006f, .016f, .03f, .92f);
	DrawRect(Ink, CenterX - Width / 2, CenterY - Height / 2, Width, Height);
	DrawRect(Edge, CenterX - Width / 2, CenterY - Height / 2, Width, 2 * S);
}

void AYardHUD::DrawHUD()
{
	Super::DrawHUD();
	if(!Canvas)
	{
		return;
	}
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(Mode && Mode->IsBalanceFatal())
	{
		const float W = Canvas->SizeX, H = Canvas->SizeY;
		DrawRect(FLinearColor(.012f, .03f, .055f, .97f), 0, 0, W, H);
		DrawFatalLine(TEXT("武器配置错误"), H * .42f, 2.4f, FLinearColor(1, .2f, .06f));
		DrawFatalLine(TEXT("默认武器配置无法读取，战斗已停止"), H * .55f, 1.3f, FLinearColor::White);
		DrawFatalLine(TEXT("请检查 Studio 默认配置后重新启动"), H * .63f, 1.1f, FLinearColor(.6f, .8f, 1));
		return;
	}
	if(Mode && Mode->IsMatchEntryBlocked())
	{
		const float W = Canvas->SizeX, H = Canvas->SizeY;
		DrawRect(FLinearColor(.012f, .03f, .055f, .97f), 0, 0, W, H);
		DrawFatalLine(TEXT("未装备主武器"), H * .42f, 2.4f, FLinearColor(1, .2f, .06f));
		DrawFatalLine(TEXT("主武器槽 1 与槽 2 均为空，无法进入正式对局"), H * .55f, 1.3f, FLinearColor::White);
		DrawFatalLine(TEXT("请在玩家工作台装备枪械后重新开始"), H * .63f, 1.1f, FLinearColor(.6f, .8f, 1));
		return;
	}
	auto A = Cast<ADepotCharacter>(GetOwningPawn());
	auto Match = GetWorld()->GetGameState<ADepotMatch>();
	if(!GEngine || !A || !Match || !A->Loadout)
	{
		return;
	}
	auto Stats = A->GetPlayerState<ADepotScore>();
	if(!Stats)
	{
		return;
	}
	int32 Points[] = {Match->Blue, Match->Red};
	int32 Goal = Match->Goal;
	float X = Canvas->SizeX * .5f, Y = Canvas->SizeY * .5f;
	FLinearColor Blue(.09f, .64f, 1), Dark(.012f, .03f, .055f, .92f), Red(1, .2f, .06f), White = FLinearColor::White;
	const bool Scope = A->WeaponComp->Stats.IsScoped() && A->SightBlend() > .91f;
	// Use the actual camera projection, including scope zoom and aspect ratio.
	float AimX = X;
	float AimY = Y;
	constexpr double ProjectionDistance = 100.;
	FVector Eye = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	FVector Ray = FVector::ForwardVector;
	if(A->HasWeapon() && PlayerOwner)
	{
		PlayerOwner->GetPlayerViewPoint(Eye, View);
		Ray = (View.Quaternion() * A->GetSightRotation()).GetForwardVector();
		const FVector Screen = Canvas->Project(Eye + Ray * ProjectionDistance);
		AimX = Screen.X;
		AimY = Screen.Y;
	}
	if (Scope)
	{
		const FLinearColor Ink(.002f, .003f, .005f, .95f);
		// Vignette the periphery of the full-camera zoom, leaving the physical
		// eyepiece and centre sight picture clear. Scale with the current aspect.
		TArray<FCanvasUVTri> Rim;
		constexpr int Segments = 96;
		Rim.Reserve(Segments * 2);
		const FVector2D Centre(AimX, AimY);
		const float Fade = FMath::SmoothStep(.91f, .99f, A->SightBlend());
		const FLinearColor Inner(0, 0, 0, .48f * Fade), Outer(0, 0, 0, .98f * Fade);
		FVector2D Last(1, 0);
		for(int I = 1; I <= Segments; I++)
		{
			const float Angle = 2 * PI * I / Segments;
			const FVector2D Next(FMath::Cos(Angle), FMath::Sin(Angle));
			FCanvasUVTri T;
			T.V0_Pos = Centre + Last * (X * .466);
			T.V0_Color = Inner;
			T.V1_Pos = Centre + Last * (X + Y);
			T.V1_Color = Outer;
			T.V2_Pos = Centre + Next * (X + Y);
			T.V2_Color = Outer;
			Rim.Add(T);
			T.V1_Pos = Centre + Next * (X * .466);
			T.V1_Color = Inner;
			Swap(T.V0_Pos, T.V1_Pos);
			Rim.Add(T);
			Last = Next;
		}
		Canvas->K2_DrawTriangle(nullptr, MoveTemp(Rim));
		const float R = X * .409f / (1.f + 5.65f * FMath::Tan(FMath::DegreesToRadians(47.f)) / (5.6f * A->ScopePower));
		for(int Sign : {-1, 1})
		{
			DrawLine(AimX + Sign * 6, AimY, AimX + Sign * R, AimY, Ink, 1);
			DrawLine(AimX, AimY + Sign * 6, AimX, AimY + Sign * R, Ink, 1);
			DrawLine(AimX + Sign * R * .56f, AimY, AimX + Sign * R, AimY, Ink, 4);
			for(int I = 1; I <= 6; I++)
			{
				const float D = Sign * R * .078f * I, T = (I % 2 ? .015f : .029f) * R;
				DrawLine(AimX + D, AimY - T, AimX + D, AimY + T, Ink, 1);
				DrawLine(AimX - T, AimY + D, AimX + T, AimY + D, Ink, 1);
			}
		}
		DrawLine(AimX, AimY + R * .56f, AimX, AimY + R, Ink, 4);
		DrawCenteredText(FString::Printf(TEXT("%dX"), A->ScopePower), AimX + R * .47f, AimY + R * .5f, 1.24f, Ink);
	}
	if(auto Range = GetWorld()->GetAuthGameMode<ADepotRange>())
	{
		DrawRange(*Range, *A);
	}
	else
	{
		DrawRect(Dark, X - 176, 15, 352, 62);
		for(int I = 0; I < 2; I++)
		{
			float Mid = X + (I ? 120 : -120);
			DrawCenteredText(FString::FromInt(Points[I]), Mid, 44, 2.4f, I ? Red : Blue);
			DrawRect(I ? Red : Blue, Mid - 50, 73, 100.f * Points[I] / Goal, 4);
		}
		DrawCenteredText(TEXT("DEPOT"), X, 33, 1.2f, White);
		DrawCenteredText(FString::Printf(TEXT("FIRST TO %d"), Goal), X, 56, 1, White);
	}
	DrawRect(Dark, 22, 2 * Y - 84, 240, 60);
	DrawCenteredText(FString::Printf(TEXT("HP %03d    K %d   D %d"), A->HP, Stats->Kills, Stats->Deaths), 142, 2 * Y - 61, 1.24f, White);
	DrawRect(A->Hurt > 0 ? Red : Blue, 38, 2 * Y - 42, 200.f * A->HP / A->MaxHealth, 7);
	if(A->HasWeapon())
	{
		DrawRect(Dark, 2 * X - 202, 2 * Y - 84, 180, 60);
		DrawCenteredText(FString::Printf(TEXT("%02d / %d"), A->Ammo, A->Reserve), 2 * X - 112, 2 * Y - 55, 2, White);
		if(A->ReloadPhase != EDepotReloadPhase::None)
		{
			DrawCenteredText(TEXT("RELOAD"), 2 * X - 112, 2 * Y - 77, .8f, FLinearColor::Yellow);
		}
		if(A->Aim || A->bBreathExhausted || A->bHoldingBreath)
		{
			const FLinearColor Color = A->bBreathExhausted ? Red : A->bHoldingBreath ? FLinearColor(.3f, 1, .55f) : FLinearColor(.75f, .9f, 1);
			DrawRect(Dark, 2 * X - 202, 2 * Y - 104, 180, 10);
			DrawRect(Color, 2 * X - 200, 2 * Y - 102, 176.f * A->BreathAlpha(), 6);
			DrawCenteredText(A->bBreathExhausted ? TEXT("屏息耗尽") : A->bHoldingBreath ? TEXT("屏息") : TEXT("呼吸恢复"), 2 * X - 112, 2 * Y - 114,
							 .8f, Color);
		}
	}
	if(A->HasWeapon() && !A->IsHolstered() && A->HP > 0)
	{
		if(Scope || (A->WeaponComp->Stats.HasOptic() && !A->WeaponComp->Stats.IsScoped() && A->SightBlend() > .82f))
		{
			float Radius = FMath::Max(1.05f, Canvas->SizeX * .0011f);
			DrawRect(FLinearColor(1, .015f, .001f, .28f), AimX - Radius - 1, AimY - Radius - 1, Radius * 2 + 2, Radius * 2 + 2);
			DrawRect(FLinearColor(1, .03f, .008f), AimX - Radius, AimY - Radius, Radius * 2, Radius * 2);
		}
		else if(PlayerOwner && !A->Aim && A->SightBlend() <= 0.f)
		{
			constexpr float LineLength = 8.f;
			constexpr float LineWidth = 2.f;
			const float Spread = A->GetHipSpreadRadians();
			const double Along = FMath::Cos(Spread);
			const double Across = FMath::Sin(Spread);
			const FQuat Camera = View.Quaternion();

			// Intersect the cone with the horizontal and vertical planes through the current sight ray.
			for(const FVector2D& Axis : {FVector2D(1., 0.), FVector2D(0., 1.)})
			{
				const FVector WorldAxis = Camera.RotateVector(FVector(0., Axis.X, -Axis.Y));
				const FVector Tangent = FVector::VectorPlaneProject(WorldAxis, Ray).GetSafeNormal();
				for(int32 Sign : {-1, 1})
				{
					const FVector Edge = Ray * Along + Tangent * (Sign * Across);
					if(FVector::DotProduct(Edge, Camera.GetForwardVector()) <= UE_SMALL_NUMBER)
					{
						continue;
					}

					const FVector Point = Canvas->Project(Eye + Edge * ProjectionDistance);
					const FVector2D Start(Point.X, Point.Y);
					const FVector2D End = Start + Axis * (Sign * LineLength);
					DrawLine(Start.X, Start.Y, End.X, End.Y, White, LineWidth);
				}
			}
		}
	}
	if(A->HP > 0 && A->HitMarker.Remaining > 0.f)
	{
		DrawHitMarker(*A, AimX, AimY);
	}
	if(A->Frag > 0)
	{
		DrawCenteredText(TEXT("+1   ELIMINATION"), X, Y + 65, 1.3f, Blue);
	}
	if(A->Shield > 0)
	{
		DrawCenteredText(TEXT("SPAWN PROTECTION"), X, 2 * Y - 60, 1, Blue);
	}
	if(A->Hurt > 0)
	{
		DrawRect(Red, 0, 0, 8, Y * 2);
		DrawRect(Red, X * 2 - 8, 0, 8, Y * 2);
	}
	bool End = Points[0] >= Goal || Points[1] >= Goal;
	if(End || !A->HP)
	{
		DrawRect(Dark, X - 230, Y - 64, 460, 128);
		bool Win = Points[Stats->Team == 1 ? 1 : 0] >= Goal;
		DrawCenteredText(End ? (Win ? TEXT("VICTORY") : TEXT("DEFEAT")) : TEXT("ELIMINATED"), X, Y - 20, 2.5f, Win ? Blue : Red);
		DrawCenteredText(End ? FString(TEXT("ENTER   /   NEW MATCH")) : FString::Printf(TEXT("RESPAWN   %.1f"), A->Wait), X, Y + 28, 1.35f, White);
	}
	if(Mode && !Mode->BalanceNotice.IsEmpty() && GetWorld()->GetTimeSeconds() < Mode->BalanceNoticeUntil)
	{
		float Width, Height;
		GetTextSize(Mode->BalanceNotice, Width, Height, nullptr, 1.15f);
		DrawRect(Dark, X - Width * .5f - 18, Y * .36f - Height * .5f - 10, Width + 36, Height + 20);
		DrawCenteredText(Mode->BalanceNotice, X, Y * .36f, 1.15f, FLinearColor::Yellow);
	}
}

void AYardHUD::DrawRange(ADepotRange& Range, ADepotCharacter& Player)
{
	const float W = Canvas->SizeX, H = Canvas->SizeY, S = FMath::Min(W / 1440.f, H / 810.f);
	const FLinearColor Paper(.95f, .98f, 1), Ink(.006f, .016f, .03f, .92f), Mint(.22f, 1, .7f);
	const FLinearColor Team[] = {FLinearColor(.08f, .65f, 1), FLinearColor(1, .27f, .1f)};
	const auto& Gun = Player.WeaponComp->Stats;
	DrawRangePanel(226 * S, 55 * S, 404 * S, 66 * S, Mint);
	if(Player.HasWeapon())
	{
		DrawRangeText(FString::Printf(TEXT("[1 / 2]   %s"), *Gun.Name.Left(12)), 226 * S, 41 * S, 20 * S, Paper);
		DrawRangeText(FString::Printf(TEXT("%d 发每分    伤害 %d    备弹 %d    开镜 %d ms"), FMath::RoundToInt32(60. / Gun.Interval), Gun.Damage,
									  Gun.Reserve, FMath::RoundToInt32(1000. * Gun.AdsTime)),
					  226 * S, 69 * S, 18 * S, Mint);
	}
	else
	{
		DrawRangeText(TEXT("空手"), 226 * S, 41 * S, 20 * S, Paper);
		DrawRangeText(TEXT("未装备主武器    可移动、冲刺、跳跃、蹲伏"), 226 * S, 69 * S, 18 * S, Mint);
	}
	DrawRangePanel(W - 179 * S, 55 * S, 310 * S, 66 * S, Range.IsSafe(Player) ? Mint : Team[1]);
	DrawRangeText(FString::Printf(TEXT("友军  %d      /      敌军  %d"), Range.Alive(0), Range.Alive(1)), W - 179 * S, 41 * S, 22 * S, Paper);
	DrawRangeText(Range.IsSafe(Player) ? TEXT("安全区    越过黄线可受伤") : TEXT("交战区    返回黄线后方进入安全区"), W - 179 * S, 69 * S, 18 * S,
				  Range.IsSafe(Player) ? Mint : Team[1]);
	if(!Player.HP)
	{
		return;
	}
	if(Range.HitUntil > GetWorld()->GetTimeSeconds())
	{
		DrawRangePanel(226 * S, 114 * S, 404 * S, 36 * S, Mint);
		DrawRangeText(Range.HitSummary, 226 * S, 114 * S, 18 * S, Paper);
	}
	if(Range.FeedbackUntil > GetWorld()->GetTimeSeconds() && !Range.Inspected.IsValid())
	{
		DrawRangePanel(W * .5f, 58 * S, 270 * S, 40 * S, Mint);
		DrawRangeText(Range.Feedback, W * .5f, 58 * S, 21 * S, Paper);
	}
	if(auto Target = Range.Inspected.Get(); Target && Target->HP)
	{
		DrawRangePanel(W * .5f, 58 * S, 314 * S, 34 * S, Team[Target->Team()]);
		DrawRangeText(FString::Printf(TEXT("%s    HP %d / %d    %.1f m"), Target->Team() ? TEXT("敌军") : TEXT("友军"), Target->HP, Target->MaxHealth,
									  Range.InspectedMeters),
					  W * .5f, 58 * S, 20 * S, Paper);
	}
}
