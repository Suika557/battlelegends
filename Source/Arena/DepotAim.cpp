#include "DepotAim.h"

// The transient part shares position and velocity across shots. Only the settled part can be recentered.
void FDepotAimMotion::Fire(const FDepotAimTuning& Settings, double Pitch, double YawLimit, double Interval, bool bADS, bool bAutomatic)
{
	const double Noise = Settings.YawNoise * .01;
	const double Path = Settings.Pattern[PatternIndex];
	PatternIndex = (PatternIndex + 1) % Settings.Pattern.Num();
	const double Yaw = YawLimit * FMath::Lerp(Path, FMath::FRandRange(-1., 1.), Noise);
	const FVector2D Kick(Yaw, Pitch);
	const FVector2D Bounce(Yaw * Settings.SpringX * .01, Pitch * Settings.SpringY * .01);

	// Normalize the impulse to the first peak of a damped oscillator, including critical damping.
	const double Z = Settings.SpringDamping;
	const double K = FMath::Sqrt(FMath::Abs(1. - Z * Z));
	double Peak = 1.;
	if (Z < 1.)
	{
		Peak = FMath::Acos(Z) / K;
	}
	else if (Z > 1.)
	{
		Peak = FMath::Loge(Z + K) / K;
	}

	Velocity += Bounce * (Settings.SpringRate * FMath::Exp(Z * Peak));

	// Only random sway follows the automatic burst count. Every round retains its recoil and spring.
	AutomaticShots = bAutomatic ? (AutomaticShots + 1) % AutomaticShotsPerSway : 0;
	FVector2D Weight = FVector2D::ZeroVector;
	if (AutomaticShots == 0)
	{
		Weight = FVector2D(FMath::FRandRange(-1., 1.), FMath::FRandRange(-1., 1.));
	}

	Pulses.Add(FPulse{Weight, Kick - Bounce, 0., Peak / Settings.SpringRate, bADS, bAutomatic, !bTransferring});
	Delay = Interval + Settings.ExtraDelay * .001;
}

void FDepotAimMotion::AdvanceSpring(const FDepotAimTuning& Settings, double Dt)
{
	// Exact solution over this frame. The two real roots avoid overflow after a long frame.
	const double Rate = Settings.SpringRate;
	const double Drag = Rate * Settings.SpringDamping;
	const double W = Rate * FMath::Sqrt(FMath::Abs(1. - Settings.SpringDamping * Settings.SpringDamping));
	double C = FMath::Exp(-Drag * Dt);
	double B = C * Dt;
	if (Settings.SpringDamping < 1.)
	{
		B = C * FMath::Sin(W * Dt) / W;
		C *= FMath::Cos(W * Dt);
	}
	else if (Settings.SpringDamping > 1.)
	{
		const double Slow = FMath::Exp((-Drag + W) * Dt);
		const double Fast = FMath::Exp((-Drag - W) * Dt);
		C = (Slow + Fast) * .5;
		B = (Slow - Fast) / (2. * W);
	}
	const FVector2D Old = Spring;
	Spring = Old * (C + Drag * B) + Velocity * B;
	Velocity = Velocity * (C - Drag * B) - Old * (Rate * Rate * B);
}

double FDepotAimMotion::ConsumeInput(double Input, double& InOutRemaining, double& InOutSpring, double& InOutVelocity) const
{
	// Keep the full look input on the camera. Only remove the matching amount from future recovery.
	if (Input * InOutRemaining < 0.)
	{
		const double Used = FMath::Clamp(Input, -FMath::Abs(InOutRemaining), FMath::Abs(InOutRemaining));
		InOutRemaining += Used;
		Input -= Used;
	}
	if (Input * InOutSpring < 0.)
	{
		const double Used = FMath::Clamp(Input, -FMath::Abs(InOutSpring), FMath::Abs(InOutSpring));
		if (InOutSpring * InOutVelocity < 0.)
		{
			InOutVelocity *= 1. + Used / InOutSpring;
		}
		InOutSpring += Used;
		Input -= Used;
	}
	return Input;
}

void FDepotAimMotion::TrackInput(const FDepotAimTuning& Settings, double Dt, FVector2D Look)
{
	Time += Dt;
	Look.X = ConsumeInput(Look.X, Remaining.X, Spring.X, Velocity.X);
	Look.Y = ConsumeInput(Look.Y, Remaining.Y, Spring.Y, Velocity.Y);
	if (!Look.IsNearlyZero())
	{
		Samples.Add(FSample{Look, Time});
	}
	FVector2D Travel = FVector2D::ZeroVector;
	for (int32 I = Samples.Num() - 1; I >= 0; --I)
	{
		if (Time - Samples[I].Time >= Settings.WindowMs * .001)
		{
			Samples.RemoveAtSwap(I, 1, EAllowShrinking::No);
		}
		else
		{
			Travel += Samples[I].Input;
		}
	}

	const double Degrees = Travel.Size();
	if (Degrees >= Settings.OuterDeg && !bTransferring)
	{
		bTransferring = true;
		Remaining = FVector2D::ZeroVector;
		for (FPulse& Pulse : Pulses)
		{
			Pulse.bRecoverable = false;
		}
	}
	else if (Degrees <= Settings.InnerDeg && bTransferring)
	{
		// A zero residual makes the current view the new reference, even with the trigger held.
		bTransferring = false;
		Samples.Reset();
	}
	const double Width = Settings.OuterDeg - Settings.InnerDeg;
	const double Weight = bTransferring ? 0. : FMath::Clamp((Settings.OuterDeg - Degrees) / Width, 0., 1.);
	if (Weight < ReturnWeight)
	{
		// Apply only the newly crossed fraction, never the same reduction every frame.
		Remaining *= Weight / ReturnWeight;
	}
	ReturnWeight = Weight;
}

FVector2D FDepotAimMotion::UpdateSway(const FDepotAimTuning& Settings, double Dt, double Zoom, double BreathScale, double DisorderWeight)
{
	FVector2D Delta = FVector2D::ZeroVector;
	FVector2D Hip = FVector2D::ZeroVector;
	FVector2D Ads = FVector2D::ZeroVector;
	bool bAutomaticSway = false;
	const double Peak = Settings.PeakMs * .001;
	for (int32 I = Pulses.Num() - 1; I >= 0; --I)
	{
		FPulse& Pulse = Pulses[I];
		const double Before = Pulse.Age;
		Pulse.Age += Dt;
		if (Before < Pulse.RiseTime)
		{
			const double Rise = FMath::SmoothStep(0., Pulse.RiseTime, Pulse.Age) - FMath::SmoothStep(0., Pulse.RiseTime, Before);
			const FVector2D Step = Pulse.Permanent * Rise;
			Delta += Step;
			if (Pulse.bRecoverable)
			{
				Remaining += FVector2D(Step.X * Settings.ReturnX, Step.Y * Settings.ReturnY) * (.01 * ReturnWeight);
			}
		}

		const double End = Peak + (Pulse.bADS ? Settings.AdsRecover : Settings.HipRecover) * .001;
		const double Strength = Pulse.Age < Peak ? FMath::SmoothStep(0., Peak, Pulse.Age) : 1. - FMath::SmoothStep(Peak, End, Pulse.Age);
		(Pulse.bADS ? Ads : Hip) += Pulse.Weight * Strength;
		bAutomaticSway |= Pulse.bAutomatic;
		if (Pulse.Age >= FMath::Max(End, Pulse.RiseTime))
		{
			Pulses.RemoveAtSwap(I, 1, EAllowShrinking::No);
		}
	}

	// Cap the combined movement during ADS transitions. Both channels share the same weights.
	const double LimitX = FMath::Lerp(Settings.HipLimitX, Settings.AdsLimitX, Zoom);
	const double LimitY = FMath::Lerp(Settings.HipLimitY, Settings.AdsLimitY, Zoom);
	const FVector2D FireAngle(Hip.X * Settings.HipX + Ads.X * Settings.AdsX, Hip.Y * Settings.HipY + Ads.Y * Settings.AdsY);
	Angle = FVector2D(FMath::Clamp(FireAngle.X, -LimitX, LimitX), FMath::Clamp(FireAngle.Y, -LimitY, LimitY));
	const double CmX = FMath::Max(Settings.HipCmX, Settings.AdsCmX);
	const double CmY = FMath::Max(Settings.HipCmY, Settings.AdsCmY);
	OriginCm.X = FMath::Clamp(Hip.X * Settings.HipCmX + Ads.X * Settings.AdsCmX, -CmX, CmX);
	OriginCm.Y = FMath::Clamp(Hip.Y * Settings.HipCmY + Ads.Y * Settings.AdsCmY, -CmY, CmY);

	FVector2D CameraAngle = bAutomaticSway ? Angle : FVector2D::ZeroVector;
	if (Zoom > 0.)
	{
		const double Rate = Settings.BreathRate * FMath::Lerp(1., DisorderedBreathRateScale, DisorderWeight);
		Phase = FMath::Fmod(Phase + Dt * Rate, 200. * UE_DOUBLE_PI);
		const FVector2D Breath = FVector2D(FMath::Sin(Phase * .63 + 1.3), FMath::Sin(Phase)) * (Zoom * BreathScale);
		const FVector2D BreathAngle(Breath.X * Settings.BreathX, Breath.Y * Settings.BreathY);
		Angle += BreathAngle;
		CameraAngle += BreathAngle * (Settings.BreathCamera * .01);
		OriginCm += FVector2D(Breath.X * Settings.BreathCmX, Breath.Y * Settings.BreathCmY);
	}
	CameraSway = FRotator(CameraAngle.Y, CameraAngle.X, 0.).Quaternion();
	return Delta;
}

FVector2D FDepotAimMotion::Advance(const FDepotAimTuning& Settings, double Dt, FVector2D Look, double Zoom, double BreathScale, bool bFiring,
								double DisorderWeight)
{
	if (!bFiring)
	{
		AutomaticShots = 0;
	}

	TrackInput(Settings, Dt, Look);
	const FVector2D Previous = Spring;
	AdvanceSpring(Settings, Dt);
	FVector2D Delta = Spring - Previous;
	Delta += UpdateSway(Settings, Dt, Zoom, BreathScale, DisorderWeight);

	const double RecoverTime = FMath::Max(0., Dt - Delay);
	Delay = FMath::Max(0., Delay - Dt);
	if (!bFiring && !bTransferring && RecoverTime > 0.)
	{
		const FVector2D Before = Remaining;
		Remaining *= FMath::Pow(.5, RecoverTime * 1000. / Settings.HalfLife);
		if (Remaining.IsNearlyZero(.0001))
		{
			Remaining = FVector2D::ZeroVector;
			PatternIndex = 0;
		}
		Delta += Remaining - Before;
	}
	return Delta;
}

void FDepotAimMotion::LimitPitch(double Clipped)
{
	if (Clipped * Remaining.Y > 0.)
	{
		const double Used = FMath::Clamp(Clipped, -FMath::Abs(Remaining.Y), FMath::Abs(Remaining.Y));
		Remaining.Y -= Used;
		Clipped -= Used;
	}
	if (Clipped * Spring.Y > 0.)
	{
		Spring.Y -= FMath::Clamp(Clipped, -FMath::Abs(Spring.Y), FMath::Abs(Spring.Y));
	}
}

FQuat FDepotAimMotion::SightRotation(double Scale) const
{
	// Camera children inherit camera sway. Apply only the remaining sight motion locally.
	const FQuat Local = CameraSway.Inverse() * FRotator(Angle.Y, Angle.X, 0.).Quaternion();
	return Scale == 1. ? Local : FQuat::Slerp(FQuat::Identity, Local, Scale);
}
