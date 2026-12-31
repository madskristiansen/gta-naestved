#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "DkAnim.generated.h"

struct FDkTrack { class UAnimSequence* A = nullptr; float T = 0, W = 0; int32 Bone = -1; FVector Drift = FVector::ZeroVector; /* travel per second baked into the clip, in the space of that bone's parent */ };
/** Mixes the running movements into one pose. */
struct FDkAnimProxy : public FAnimInstanceProxy
{
	FDkAnimProxy() {} FDkAnimProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {} virtual void PreUpdate(UAnimInstance* I, float Dt) override; virtual bool Evaluate(FPoseContext& O) override; TArray<FDkTrack> Tr; float Belly = 0, Sit = 0, Knee = 74, Lift = 0, Ratio = 1, Twist = 0, Swim = 0, Stroke = 0, Tool = 0, Strike = 0; TArray<FVector> Own;
};
/** Movements of a person: standing, walking and running flow into each other, and the feet keep pace with the ground. */
UCLASS(Transient) class UDkAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	/** For walking about: speed in cm/s. */ void Gait(float Speed, float Dt, bool bBack = false); /** Degrees the chest is turned against the hips. */ float Twist = 0; /** Front crawl: how much, and where in the stroke (0-1). */ float Swim = 0, Stroke = 0; /** Something held in both hands: how much, and the blow with it (1 at its start, then down to 0). */ float Tool = 0, Strike = 0; /** Any other movement, looped, faded in. */ void Play(const TCHAR* N, float Dt, float Rate = 1); static UDkAnim* On(class USkeletalMeshComponent* M); TArray<FDkTrack> Tr; float Slide = 0, Sit = 0, Knee = 74 /* how far the legs hang down when sitting */, Lift = 0 /* and how far the knees come up, as in a low car */, Ratio = 1; TArray<FVector> Own; /** Keeps this body's own bone lengths, for somebody much smaller than the people the movements were made with. */ void OwnBones(const class USkeletalMeshComponent* M); float Belly = 0; /* 0 slim, 1 well fed */
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FDkAnimProxy(this); }
private:
	UPROPERTY() TArray<TObjectPtr<class UAnimSequence>> Held; float Phase = 0, V = 0; FDkTrack& Track(const TCHAR* N); void Fade(TFunctionRef<float(const FDkTrack&)> Want, float Dt);
};
