#pragma once

#include "CoreMinimal.h"

class FJsonObject;

struct FDepotAimTuning
{
	double BreathX = 0;
	double BreathY = 0;
	double HipX = 0;
	double HipY = 0;
	double AdsX = 0;
	double AdsY = 0;
	double HipRecover = 0;
	double AdsRecover = 0;
	double BreathSeconds = 0;
	double SpringX = 0;
	double SpringY = 0;
	double SpringRate = 0;
	double SpringDamping = 0;
	double ReturnX = 0;
	double ReturnY = 0;
	double HalfLife = 0;
	double ExtraDelay = 0;
	double YawNoise = 0;
	double BreathCmX = 0;
	double BreathCmY = 0;
	double HipCmX = 0;
	double HipCmY = 0;
	double AdsCmX = 0;
	double AdsCmY = 0;
	double HipLimitX = 0;
	double HipLimitY = 0;
	double AdsLimitX = 0;
	double AdsLimitY = 0;
	double PeakMs = 0;
	double BreathRate = 0;
	double HeldScale = 0;
	double ExhaustedScale = 0;
	double BreathCamera = 0;
	double WindowMs = 0;
	double InnerDeg = 0;
	double OuterDeg = 0;
	double FrameScale = 0;
	TArray<double> Pattern;
};

struct FDepotAimCatalog
{
public:
	bool Read(const FJsonObject& Schema, const FJsonObject& Root, double MinMod, double MaxMod);
	FDepotAimTuning Resolve(const FString& Id, const TSet<FName>& Installed, double LegacyBreath) const;

private:
	struct FRule
	{
		double FDepotAimTuning::*Member = nullptr;
		double Min = 0;
		double Max = 0;
		FString Kind;
	};
	bool ReadProfile(const FJsonObject& Object, FDepotAimTuning& InOutTuning) const;
	bool ReadPattern(const FJsonObject& Object, const TCHAR* Key, TArray<double>& OutPattern) const;

private:
	FDepotAimTuning Defaults;
	TMap<FString, FRule> Rules;
	TMap<FString, FDepotAimTuning> Profiles;
	TMap<FName, TMap<FString, double>> Modifiers;
	TSet<FString> BreathOverrides;
};

struct FDepotAimMotion
{
public:
	void Fire(const FDepotAimTuning& Settings, double Pitch, double YawLimit, double Interval, bool bADS, bool bAutomatic);
	FVector2D Advance(const FDepotAimTuning& Settings, double Dt, FVector2D Look, double Zoom, double BreathScale, bool bFiring,
					  double DisorderWeight = 0.);
	void LimitPitch(double Clipped);
	FQuat SightRotation(double Scale = 1.) const;

public:
	FVector2D Angle = FVector2D::ZeroVector;
	FQuat CameraSway = FQuat::Identity;
	FVector2D OriginCm = FVector2D::ZeroVector;

private:
	struct FPulse
	{
		FVector2D Weight;
		FVector2D Permanent;
		double Age;
		double RiseTime;
		bool bADS;
		bool bAutomatic;
		bool bRecoverable;
	};
	struct FSample
	{
		FVector2D Input;
		double Time;
	};
	FVector2D UpdateSway(const FDepotAimTuning& Settings, double Dt, double Zoom, double BreathScale, double DisorderWeight);
	void TrackInput(const FDepotAimTuning& Settings, double Dt, FVector2D Look);
	void AdvanceSpring(const FDepotAimTuning& Settings, double Dt);
	double ConsumeInput(double Input, double& InOutRemaining, double& InOutSpring, double& InOutVelocity) const;

private:
	TArray<FPulse> Pulses;
	TArray<FSample> Samples;
	FVector2D Spring = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;
	FVector2D Remaining = FVector2D::ZeroVector;
	double Phase = 0;
	double Time = 0;
	double Delay = 0;
	double ReturnWeight = 1;
	static constexpr double DisorderedBreathRateScale = 2.;
	static constexpr int32 AutomaticShotsPerSway = 3;
	int32 AutomaticShots = 0;
	int32 PatternIndex = 0;
	bool bTransferring = false;
};
