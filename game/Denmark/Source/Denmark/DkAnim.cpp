#include "DkAnim.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

struct FStep { UAnimSequence* A = nullptr; float Speed = 130, Len = 1, Lead = 0; int32 Bone = -1; FVector Drift = FVector::ZeroVector; }; // ground speed the clip was made for, and when the left foot is furthest forward
static UAnimSequence* Clip(const TCHAR* N) { return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/People/A_%s.A_%s"), N, N)); }
static const FStep& Step(bool bRun)
{
	static FStep S[2]; FStep& R = S[bRun]; if (R.A && R.A->IsValidLowLevel()) return R; R.A = Clip(bRun ? TEXT("run") : TEXT("walk")); if (!R.A) return R; R.A->AddToRoot(); R.Len = R.A->GetPlayLength(); R.Speed = bRun ? 380 : 130; const FReferenceSkeleton& K = R.A->GetSkeleton()->GetReferenceSkeleton(); int32 F = -1; for (int32 i = 0; i < K.GetNum(); i++) { const FString n = K.GetBoneName(i).ToString(); if (n.Contains(TEXT("Foot")) && (n.Contains(TEXT("_L_")) || n.Contains(TEXT(" L ")) || n.Contains(TEXT("-L-")))) { F = i; break; } } if (F < 0) return R;
	{ // some clips carry the body forward and jump back at the end: find the bone that does it, so the travel can be taken out
		for (int32 b = F; b >= 0; b = K.GetParentIndex(b)) { FTransform a, z; R.A->GetBoneTransform(a, FSkeletonPoseBoneIndex(b), FAnimExtractContext(0.), false); R.A->GetBoneTransform(z, FSkeletonPoseBoneIndex(b), FAnimExtractContext(double(R.Len) * .999), false); const FVector d = z.GetLocation() - a.GetLocation(); if (d.Size() > 20) { R.Bone = b; R.Drift = d / (R.Len * .999f); } }
		UE_LOG(LogTemp, Display, TEXT("DK clip %s travels %s cm/s in bone %d"), *R.A->GetName(), *R.Drift.ToString(), R.Bone);
	}
	constexpr int32 n = 60; FVector P[n]; double low = 1e9, far = -1e9; for (int32 i = 0; i < n; i++) { const double t = R.Len * i / n; FTransform X = FTransform::Identity; for (int32 b = F; b >= 0; b = K.GetParentIndex(b)) { FTransform L; R.A->GetBoneTransform(L, FSkeletonPoseBoneIndex(b), FAnimExtractContext(t), false); if (b == R.Bone) L.AddToTranslation(-R.Drift * t); X = X * L; } P[i] = X.GetLocation(); low = FMath::Min(low, P[i].Z); if (P[i].Y > far) { far = P[i].Y; R.Lead = float(t); } }
	double sum = 0; int32 c = 0; for (int32 i = 0; i < n; i++) { const FVector& a = P[i], & b = P[(i + 1) % n]; const double v = (a.Y - b.Y) / (R.Len / n); if (a.Z < low + 4 && b.Z < low + 4 && v > 0) { sum += v; c++; } } if (c > 4) R.Speed = FMath::Clamp(float(sum / c), 60.f, 700.f); UE_LOG(LogTemp, Display, TEXT("DK %s: bone %s, %.2f s, made for %.0f cm/s, left foot forward at %.2f s"), bRun ? TEXT("run") : TEXT("walk"), *K.GetBoneName(F).ToString(), R.Len, R.Speed, R.Lead); return R;
}
void FDkAnimProxy::PreUpdate(UAnimInstance* I, float Dt) { FAnimInstanceProxy::PreUpdate(I, Dt); Tr = CastChecked<UDkAnim>(I)->Tr; Belly = CastChecked<UDkAnim>(I)->Belly; const UDkAnim* a = CastChecked<UDkAnim>(I); Sit = a->Sit; Knee = a->Knee; Lift = a->Lift; Twist = a->Twist; Swim = a->Swim; Stroke = a->Stroke; Tool = a->Tool; Strike = a->Strike; Ratio = a->Ratio; if (Own.Num() != a->Own.Num()) Own = a->Own; }
void UDkAnim::OwnBones(const USkeletalMeshComponent* M) { const FReferenceSkeleton& K = M->GetSkeletalMeshAsset()->GetRefSkeleton(); Own.Reset(); for (const FTransform& X : K.GetRefBonePose()) Own.Add(X.GetLocation()); const FReferenceSkeleton& S = M->GetSkeletalMeshAsset()->GetSkeleton()->GetReferenceSkeleton(); auto Hip = [](const FReferenceSkeleton& Q) { double z = 0; for (int32 i = 0; i < Q.GetNum(); i++) if (Q.GetBoneName(i).ToString().EndsWith(TEXT("Pelvis"))) { FTransform X = FTransform::Identity; for (int32 b = i; b >= 0; b = Q.GetParentIndex(b)) X = X * Q.GetRefBonePose()[b]; z = X.GetLocation().Z; } return z; }; const double a = Hip(K), b = Hip(S); if (a > 1 && b > 1) Ratio = float(a / b); UE_LOG(LogTemp, Display, TEXT("DK anim: own bones, hips %.0f of %.0f cm"), a, b); }
/** Extra girth per bone, across the bone. Joints stay where they are, so the walk is unchanged. */
static FVector Girth(const FString& N, float k)
{
	auto S = [&](float g) { return FVector(1, 1 + g * k, 1 + g * k); }; if (N.EndsWith(TEXT("Pelvis"))) return FVector(1 + .12f * k); if (N.EndsWith(TEXT("Spine"))) return S(.24f); if (N.EndsWith(TEXT("Spine1"))) return S(.23f); if (N.EndsWith(TEXT("Spine2"))) return S(.12f); if (N.EndsWith(TEXT("Neck"))) return S(.10f); if (N.EndsWith(TEXT("Thigh"))) return S(.13f); if (N.EndsWith(TEXT("Calf"))) return S(.07f); if (N.EndsWith(TEXT("UpperArm"))) return S(.13f); if (N.EndsWith(TEXT("Forearm"))) return S(.07f); if (N.EndsWith(TEXT("Head"))) return FVector(1 + .025f * k); return FVector(1);
}
bool FDkAnimProxy::Evaluate(FPoseContext& O)
{
	float sum = 0; for (const FDkTrack& t : Tr) if (t.A && t.W > .002f)
	{
		FPoseContext Q(O); FAnimationPoseData q(Q); t.A->GetAnimationPose(q, FAnimExtractContext(double(t.T), false, {}, true)); if (t.Bone >= 0) { const FCompactPoseBoneIndex c = Q.Pose.GetBoneContainer().GetCompactPoseIndexFromSkeletonIndex(t.Bone); if (c.IsValid()) Q.Pose[c].AddToTranslation(-t.Drift * t.T); } if (sum <= 0) { O.Pose = Q.Pose; O.Curve = Q.Curve; sum = t.W; continue; }
		FPoseContext R(O); FAnimationPoseData o(O), r(R); FAnimationRuntime::BlendTwoPosesTogether(o, q, sum / (sum + t.W), r); O.Pose = R.Pose; O.Curve = R.Curve; sum += t.W;
	}
	if (sum <= 0) O.ResetToRefPose();
	if (Own.Num()) for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex()) { const int32 i = O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt(); FTransform& X = O.Pose[b]; const bool top = !O.Pose.GetParentBoneIndex(b).IsValid() || !O.Pose.GetParentBoneIndex(O.Pose.GetParentBoneIndex(b)).IsValid(); if (top) X.SetTranslation(X.GetTranslation() * Ratio); else if (Own.IsValidIndex(i)) X.SetTranslation(Own[i]); }
	if (Sit > 0) for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex()) { const FString n = O.Pose.GetBoneContainer().GetReferenceSkeleton().GetBoneName(O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt()).ToString(); const float g = n.EndsWith(TEXT("Thigh")) ? -82.f - Lift : n.EndsWith(TEXT("Calf")) ? Knee : 0; if (g != 0) { FTransform& X = O.Pose[b]; X.SetRotation(X.GetRotation() * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(g * Sit))); } }
	if (Swim > 0)
	{ // arms go round, legs kick: turned about the line from side to side, in the space of the whole body
		TArray<FTransform, TInlineAllocator<128>> G; G.SetNum(O.Pose.GetNumBones()); for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex p = O.Pose.GetParentBoneIndex(b); const FTransform U = p.IsValid() ? G[p.GetInt()] : FTransform::Identity; G[b.GetInt()] = O.Pose[b] * U; const FString n = O.Pose.GetBoneContainer().GetReferenceSkeleton().GetBoneName(O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt()).ToString(); int32 e = n.Len(); for (const TCHAR* w : { TEXT("UpperArm"), TEXT("Thigh"), TEXT("Calf") }) if (n.EndsWith(w)) e -= FCString::Strlen(w); while (e > 0 && !FChar::IsAlnum(n[e - 1])) e--; const bool L = e > 0 && FChar::ToUpper(n[e - 1]) == 'L'; /* whatever stands between the side and the limb */ const float ph = Stroke * UE_TWO_PI + (L ? 0 : UE_PI); float g = 0; if (n.EndsWith(TEXT("UpperArm"))) g = -FMath::RadiansToDegrees(ph); else if (n.EndsWith(TEXT("Thigh"))) g = 17 * FMath::Sin(ph * 3) - 4; else if (n.EndsWith(TEXT("Calf"))) g = 12 + 12 * FMath::Sin(ph * 3 - 1); else if (n.EndsWith(TEXT("Head"))) g = -35; if (g == 0) continue;
			FQuat q = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(g * Swim)) * G[b.GetInt()].GetRotation(); O.Pose[b].SetRotation((U.GetRotation().Inverse() * q).GetNormalized()); G[b.GetInt()] = O.Pose[b] * U;
		}
	}
	if (Tool > .01f)
	{ // both arms in front, lifted and brought down with a blow; the back bends a little with it
		TArray<FTransform, TInlineAllocator<128>> G; G.SetNum(O.Pose.GetNumBones()); const float hit = FMath::Sin(Strike * UE_PI * 2); constexpr float InL = 1; for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex p = O.Pose.GetParentBoneIndex(b); const FTransform U = p.IsValid() ? G[p.GetInt()] : FTransform::Identity; G[b.GetInt()] = O.Pose[b] * U; const FString n = O.Pose.GetBoneContainer().GetReferenceSkeleton().GetBoneName(O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt()).ToString(); const bool up = n.EndsWith(TEXT("UpperArm")), fore = n.EndsWith(TEXT("Forearm")); const float g = up || fore ? 0 : n.EndsWith(TEXT("Spine1")) ? 8 + 9 * hit : 0; if (g == 0 && !up && !fore) continue; int32 e = n.Len() - (up ? 8 : fore ? 7 : 0); while (e > 0 && !FChar::IsAlnum(n[e - 1])) e--; const bool L = e > 0 && FChar::ToUpper(n[e - 1]) == 'L';
			const float lift = up ? (L ? 38 - 24 * hit : -8 - 12 * hit) : fore ? (L ? 10 - 10 * hit : 62 + 10 * hit) : g, in = up ? (L ? 16 : 6) : fore ? (L ? 20 : 30) : 0; FQuat q = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians((L ? InL : -InL) * in * Tool)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(lift * Tool)) * G[b.GetInt()].GetRotation(); O.Pose[b].SetRotation((U.GetRotation().Inverse() * q).GetNormalized()); G[b.GetInt()] = O.Pose[b] * U;
		}
	}
	if (FMath::Abs(Twist) > .5f) for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex()) { const FString n = O.Pose.GetBoneContainer().GetReferenceSkeleton().GetBoneName(O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt()).ToString(); if (n.EndsWith(TEXT("Spine1")) || n.EndsWith(TEXT("Spine2")) || n.EndsWith(TEXT("Neck"))) { FTransform& X = O.Pose[b]; X.SetRotation(X.GetRotation() * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Twist / 3))); } }
	if (Belly > 0) { const FReferenceSkeleton& K = O.Pose.GetBoneContainer().GetReferenceSkeleton(); TArray<FVector, TInlineAllocator<128>> G; G.SetNum(O.Pose.GetNumBones()); static bool told = false; FString all; for (const FCompactPoseBoneIndex b : O.Pose.ForEachBoneIndex()) { const FString n = K.GetBoneName(O.Pose.GetBoneContainer().MakeMeshPoseIndex(b).GetInt()).ToString(); if (!told) all += n + TEXT(" "); const FCompactPoseBoneIndex p = O.Pose.GetParentBoneIndex(b); const FVector P = p.IsValid() ? G[p.GetInt()] : FVector(1); G[b.GetInt()] = Girth(n, Belly); FTransform& X = O.Pose[b]; X.SetScale3D(X.GetScale3D() * G[b.GetInt()] / P); X.SetTranslation(X.GetTranslation() / P); } if (!told) { told = true; UE_LOG(LogTemp, Display, TEXT("DK bones: %s"), *all.Left(900)); } }
	return true;
}
UDkAnim* UDkAnim::On(USkeletalMeshComponent* M) { if (!M || !M->GetSkeletalMeshAsset()) return nullptr; if (!Cast<UDkAnim>(M->GetAnimInstance())) M->SetAnimInstanceClass(UDkAnim::StaticClass()); return Cast<UDkAnim>(M->GetAnimInstance()); }
FDkTrack& UDkAnim::Track(const TCHAR* N) { UAnimSequence* A = Clip(N); for (FDkTrack& t : Tr) if (t.A == A) return t; if (A) Held.Add(A); FDkTrack t; t.A = A; t.T = A ? FMath::FRandRange(0.f, A->GetPlayLength()) : 0; return Tr[Tr.Add(t)]; }
void UDkAnim::Fade(TFunctionRef<float(const FDkTrack&)> Want, float Dt) { bool first = true; for (const FDkTrack& t : Tr) if (t.W > 0) first = false; for (FDkTrack& t : Tr) { const float w = Want(t); t.W = first ? w : FMath::FInterpTo(t.W, w, Dt, 9); if (t.W < .002f) t.W = 0; } }
void UDkAnim::Play(const TCHAR* N, float Dt, float Rate) { FDkTrack& t = Track(N); UAnimSequence* A = t.A; if (A) t.T = FMath::Fmod(t.T + Dt * Rate, A->GetPlayLength()); V = 0; Fade([&](const FDkTrack& q) { return q.A == A ? 1.f : 0.f; }, Dt); }
void UDkAnim::Gait(float Speed, float Dt, bool bBack)
{
	Speed /= Ratio; 	V = FMath::FInterpTo(V, Speed, Dt, 12); const FStep& W = Step(false), & R = Step(true); if (!W.A || !R.A) return; Track(TEXT("idle")); Track(TEXT("walk")); Track(TEXT("run")); const float go = FMath::SmoothStep(8.f, 90.f, V), run = FMath::SmoothStep(W.Speed * 1.45f, FMath::Max(W.Speed * 1.6f, R.Speed * .85f), V);
	const float lw = W.Speed * W.Len, lr = R.Speed * R.Len, stride = FMath::Lerp(lw * FMath::Clamp(FMath::Pow(V / W.Speed, .4f), .75f, 1.25f), lr * FMath::Clamp(FMath::Pow(V / R.Speed, .5f), .8f, 1.3f), run); Phase = FMath::Frac(Phase + (bBack ? -1 : 1) * Dt * V / FMath::Max(40.f, stride)); // both clips stay at the same point of the step
	for (FDkTrack& t : Tr) { if (t.A == W.A) { t.T = FMath::Fmod(Phase * W.Len + W.Lead, W.Len); t.Bone = W.Bone; t.Drift = W.Drift; } else if (t.A == R.A) { t.T = FMath::Fmod(Phase * R.Len + R.Lead, R.Len); t.Bone = R.Bone; t.Drift = R.Drift; } else if (t.A) t.T = FMath::Fmod(t.T + Dt, t.A->GetPlayLength()); } const UAnimSequence* Idle = Clip(TEXT("idle")); Fade([&](const FDkTrack& q) { return q.A == Idle ? 1 - go : q.A == W.A ? go * (1 - run) : q.A == R.A ? go * run : 0.f; }, Dt);
}
