#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelModel.h"
#include "Components/DynamicMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

using namespace UE::Geometry;

namespace
{
	const float GAOBrightness[4] = { 0.50f, 0.68f, 0.84f, 1.0f };

	FORCEINLINE FColor ShadeColor(const FColor& C, uint8 AO, uint8 Emissive)
	{
		const float B = GAOBrightness[AO & 3];
		return FColor((uint8)(C.R * B), (uint8)(C.G * B), (uint8)(C.B * B), Emissive);
	}

	FORCEINLINE uint8 VertexAO(bool bSide1, bool bSide2, bool bCorner)
	{
		if (bSide1 && bSide2)
		{
			return 0;
		}
		return (uint8)(3 - ((int32)bSide1 + (int32)bSide2 + (int32)bCorner));
	}
}

void VoxelMesher::BuildMesh(const FVoxelGrid& Grid, const FIntVector& Min, const FIntVector& Max,
	const FVoxPaletteLUT& LUT, const FVector3f& PivotVox, FVoxMeshData& Out)
{
	Out.Reset();
	const FIntVector Size = Max - Min;
	if (Size.X <= 0 || Size.Y <= 0 || Size.Z <= 0)
	{
		return;
	}

	TArray<uint16> Mask;

	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const int32 U = (Axis + 1) % 3;
		const int32 V = (Axis + 2) % 3;
		const int32 NU = Size[U];
		const int32 NV = Size[V];
		const int32 ND = Size[Axis];
		Mask.SetNumUninitialized(NU * NV);

		FIntVector StepU = FIntVector::ZeroValue;
		FIntVector StepV = FIntVector::ZeroValue;
		FIntVector StepD = FIntVector::ZeroValue;
		StepU[U] = 1;
		StepV[V] = 1;
		StepD[Axis] = 1;

		for (int32 Dir = -1; Dir <= 1; Dir += 2)
		{
			FVector3f Normal = FVector3f::ZeroVector;
			Normal[Axis] = (float)Dir;

			for (int32 D = 0; D < ND; ++D)
			{
				// Build the face mask for this slice.
				bool bAny = false;
				for (int32 Vi = 0; Vi < NV; ++Vi)
				{
					for (int32 Ui = 0; Ui < NU; ++Ui)
					{
						FIntVector C;
						C[Axis] = Min[Axis] + D;
						C[U] = Min[U] + Ui;
						C[V] = Min[V] + Vi;

						uint16 Key = 0;
						const uint8 Cell = Grid.Cells[Grid.Index(C.X, C.Y, C.Z)];
						if (Cell != 0)
						{
							const FIntVector P = C + StepD * Dir;
							if (!Grid.Solid(P.X, P.Y, P.Z))
							{
								// Occupancy of the 8 neighbours in the layer in front of the face.
								const bool bUm = Grid.Solid(P.X - StepU.X, P.Y - StepU.Y, P.Z - StepU.Z);
								const bool bUp = Grid.Solid(P.X + StepU.X, P.Y + StepU.Y, P.Z + StepU.Z);
								const bool bVm = Grid.Solid(P.X - StepV.X, P.Y - StepV.Y, P.Z - StepV.Z);
								const bool bVp = Grid.Solid(P.X + StepV.X, P.Y + StepV.Y, P.Z + StepV.Z);
								uint8 AOBits = 0xFF;
								if (bUm || bUp || bVm || bVp ||
									Grid.Solid(P.X - StepU.X - StepV.X, P.Y - StepU.Y - StepV.Y, P.Z - StepU.Z - StepV.Z) ||
									Grid.Solid(P.X + StepU.X - StepV.X, P.Y + StepU.Y - StepV.Y, P.Z + StepU.Z - StepV.Z) ||
									Grid.Solid(P.X + StepU.X + StepV.X, P.Y + StepU.Y + StepV.Y, P.Z + StepU.Z + StepV.Z) ||
									Grid.Solid(P.X - StepU.X + StepV.X, P.Y - StepU.Y + StepV.Y, P.Z - StepU.Z + StepV.Z))
								{
									const bool bMM = Grid.Solid(P.X - StepU.X - StepV.X, P.Y - StepU.Y - StepV.Y, P.Z - StepU.Z - StepV.Z);
									const bool bPM = Grid.Solid(P.X + StepU.X - StepV.X, P.Y + StepU.Y - StepV.Y, P.Z + StepU.Z - StepV.Z);
									const bool bPP = Grid.Solid(P.X + StepU.X + StepV.X, P.Y + StepU.Y + StepV.Y, P.Z + StepU.Z + StepV.Z);
									const bool bMP = Grid.Solid(P.X - StepU.X + StepV.X, P.Y - StepU.Y + StepV.Y, P.Z - StepU.Z + StepV.Z);
									const uint8 A00 = VertexAO(bUm, bVm, bMM);
									const uint8 A10 = VertexAO(bUp, bVm, bPM);
									const uint8 A11 = VertexAO(bUp, bVp, bPP);
									const uint8 A01 = VertexAO(bUm, bVp, bMP);
									AOBits = (uint8)(A00 | (A10 << 2) | (A11 << 4) | (A01 << 6));
								}
								Key = (uint16)(Cell | (AOBits << 8));
							}
						}
						Mask[Ui + Vi * NU] = Key;
						bAny |= (Key != 0);
					}
				}
				if (!bAny)
				{
					continue;
				}

				const float Plane = (float)(Min[Axis] + D + (Dir > 0 ? 1 : 0));

				// Greedy merge.
				for (int32 Vi = 0; Vi < NV; ++Vi)
				{
					for (int32 Ui = 0; Ui < NU;)
					{
						const uint16 Key = Mask[Ui + Vi * NU];
						if (Key == 0)
						{
							++Ui;
							continue;
						}

						int32 W = 1;
						int32 H = 1;
						const uint8 AOBits = (uint8)(Key >> 8);
						if (AOBits == 0xFF)
						{
							while (Ui + W < NU && Mask[Ui + W + Vi * NU] == Key)
							{
								++W;
							}
							bool bStop = false;
							while (Vi + H < NV && !bStop)
							{
								for (int32 K = 0; K < W; ++K)
								{
									if (Mask[Ui + K + (Vi + H) * NU] != Key)
									{
										bStop = true;
										break;
									}
								}
								if (!bStop)
								{
									++H;
								}
							}
						}
						for (int32 Hy = 0; Hy < H; ++Hy)
						{
							for (int32 Wx = 0; Wx < W; ++Wx)
							{
								Mask[Ui + Wx + (Vi + Hy) * NU] = 0;
							}
						}

						// Emit the quad.
						const uint8 Cell = (uint8)(Key & 0xFF);
						const FColor Base = LUT.Color[Cell];
						const uint8 Emissive = LUT.Emissive[Cell];
						const FVector2f RM = LUT.RoughMetal[Cell];
						const uint8 A00 = AOBits & 3;
						const uint8 A10 = (AOBits >> 2) & 3;
						const uint8 A11 = (AOBits >> 4) & 3;
						const uint8 A01 = (AOBits >> 6) & 3;

						const float U0 = (float)(Min[U] + Ui);
						const float V0 = (float)(Min[V] + Vi);
						const float U1 = U0 + (float)W;
						const float V1 = V0 + (float)H;

						FVector3f P00, P10, P11, P01;
						P00[Axis] = Plane; P00[U] = U0; P00[V] = V0;
						P10[Axis] = Plane; P10[U] = U1; P10[V] = V0;
						P11[Axis] = Plane; P11[U] = U1; P11[V] = V1;
						P01[Axis] = Plane; P01[U] = U0; P01[V] = V1;

						const int32 Base0 = Out.Positions.Num();
						Out.Positions.Add((P00 - PivotVox) * Vox::Size);
						Out.Positions.Add((P10 - PivotVox) * Vox::Size);
						Out.Positions.Add((P11 - PivotVox) * Vox::Size);
						Out.Positions.Add((P01 - PivotVox) * Vox::Size);
						Out.Normals.Add(Normal);
						Out.Normals.Add(Normal);
						Out.Normals.Add(Normal);
						Out.Normals.Add(Normal);
						Out.Colors.Add(ShadeColor(Base, A00, Emissive));
						Out.Colors.Add(ShadeColor(Base, A10, Emissive));
						Out.Colors.Add(ShadeColor(Base, A11, Emissive));
						Out.Colors.Add(ShadeColor(Base, A01, Emissive));
						Out.UVs.Add(RM);
						Out.UVs.Add(RM);
						Out.UVs.Add(RM);
						Out.UVs.Add(RM);

						// Choose the diagonal that joins the brighter pair so AO interpolates symmetrically.
						const bool bDiag0011 = (A00 + A11) >= (A10 + A01);
						// Corner order 00,10,11,01 runs with the right-hand rule about +Axis.
						// Unreal front faces need the opposite sense, so reverse for +Axis faces.
						const bool bReverse = (Dir > 0);
						auto AddTri = [&Out, Base0, bReverse](int32 A, int32 B, int32 C)
						{
							Out.Indices.Add(Base0 + A);
							if (bReverse)
							{
								Out.Indices.Add(Base0 + C);
								Out.Indices.Add(Base0 + B);
							}
							else
							{
								Out.Indices.Add(Base0 + B);
								Out.Indices.Add(Base0 + C);
							}
						};
						if (bDiag0011)
						{
							AddTri(0, 1, 2);
							AddTri(0, 2, 3);
						}
						else
						{
							AddTri(0, 1, 3);
							AddTri(1, 2, 3);
						}

						Ui += W;
					}
				}
			}
		}
	}
}

void VoxelMesher::ToDynamicMesh(const FVoxMeshData& In, FDynamicMesh3& Out)
{
	Out = FDynamicMesh3();
	Out.EnableAttributes();
	FDynamicMeshAttributeSet* Attr = Out.Attributes();
	Attr->EnablePrimaryColors();
	FDynamicMeshNormalOverlay* Normals = Attr->PrimaryNormals();
	FDynamicMeshColorOverlay* Colors = Attr->PrimaryColors();
	FDynamicMeshUVOverlay* UVs = Attr->PrimaryUV();

	const int32 NumVerts = In.Positions.Num();
	for (int32 i = 0; i < NumVerts; ++i)
	{
		Out.AppendVertex(FVector3d(In.Positions[i]));
		Normals->AppendElement(In.Normals[i]);
		const FColor& C = In.Colors[i];
		Colors->AppendElement(FVector4f(C.R / 255.0f, C.G / 255.0f, C.B / 255.0f, C.A / 255.0f));
		UVs->AppendElement(In.UVs[i]);
	}

	const int32 NumTris = In.Indices.Num() / 3;
	for (int32 t = 0; t < NumTris; ++t)
	{
		const FIndex3i Tri(In.Indices[t * 3], In.Indices[t * 3 + 1], In.Indices[t * 3 + 2]);
		const int32 Tid = Out.AppendTriangle(Tri.A, Tri.B, Tri.C);
		if (Tid >= 0)
		{
			Normals->SetTriangle(Tid, Tri);
			Colors->SetTriangle(Tid, Tri);
			UVs->SetTriangle(Tid, Tri);
		}
	}
}

void VoxelMesher::BuildBoxes(const FVoxelGrid& Grid, const FIntVector& Min, const FIntVector& Max,
	bool bFillEnclosed, int32 MaxBoxes, TArray<FVoxBox>& Out)
{
	Out.Reset();
	const FIntVector Size = Max - Min;
	if (Size.X <= 0 || Size.Y <= 0 || Size.Z <= 0)
	{
		return;
	}

	// Local occupancy for the region: 0 empty, 1 solid, 2 outside air, 3 consumed.
	const int32 NX = Size.X, NY = Size.Y, NZ = Size.Z;
	TArray<uint8> Occ;
	Occ.SetNumUninitialized(NX * NY * NZ);
	auto LIdx = [NX, NY](int32 X, int32 Y, int32 Z) { return X + NX * (Y + NY * Z); };

	for (int32 Z = 0; Z < NZ; ++Z)
	{
		for (int32 Y = 0; Y < NY; ++Y)
		{
			const int32 Row = Grid.Index(Min.X, Min.Y + Y, Min.Z + Z);
			for (int32 X = 0; X < NX; ++X)
			{
				Occ[LIdx(X, Y, Z)] = Grid.Cells[Row + X] != 0 ? 1 : 0;
			}
		}
	}

	if (bFillEnclosed)
	{
		TArray<int32> Stack;
		Stack.Reserve(1024);
		auto Seed = [&](int32 X, int32 Y, int32 Z)
		{
			const int32 I = LIdx(X, Y, Z);
			if (Occ[I] == 0)
			{
				Occ[I] = 2;
				Stack.Add(I);
			}
		};
		for (int32 Z = 0; Z < NZ; ++Z)
		{
			for (int32 Y = 0; Y < NY; ++Y)
			{
				Seed(0, Y, Z);
				Seed(NX - 1, Y, Z);
			}
		}
		for (int32 Z = 0; Z < NZ; ++Z)
		{
			for (int32 X = 0; X < NX; ++X)
			{
				Seed(X, 0, Z);
				Seed(X, NY - 1, Z);
			}
		}
		for (int32 Y = 0; Y < NY; ++Y)
		{
			for (int32 X = 0; X < NX; ++X)
			{
				Seed(X, Y, 0);
				Seed(X, Y, NZ - 1);
			}
		}
		while (Stack.Num() > 0)
		{
			const int32 I = Stack.Pop(EAllowShrinking::No);
			const int32 Z = I / (NX * NY);
			const int32 R = I - Z * NX * NY;
			const int32 Y = R / NX;
			const int32 X = R - Y * NX;
			if (X > 0) { Seed(X - 1, Y, Z); }
			if (X < NX - 1) { Seed(X + 1, Y, Z); }
			if (Y > 0) { Seed(X, Y - 1, Z); }
			if (Y < NY - 1) { Seed(X, Y + 1, Z); }
			if (Z > 0) { Seed(X, Y, Z - 1); }
			if (Z < NZ - 1) { Seed(X, Y, Z + 1); }
		}
		for (uint8& O : Occ)
		{
			O = (O == 2) ? 0 : 1;
		}
	}

	for (int32 Z = 0; Z < NZ; ++Z)
	{
		for (int32 Y = 0; Y < NY; ++Y)
		{
			for (int32 X = 0; X < NX; ++X)
			{
				if (Occ[LIdx(X, Y, Z)] != 1)
				{
					continue;
				}
				int32 X1 = X + 1;
				while (X1 < NX && Occ[LIdx(X1, Y, Z)] == 1)
				{
					++X1;
				}
				int32 Y1 = Y + 1;
				for (; Y1 < NY; ++Y1)
				{
					bool bRow = true;
					for (int32 Xi = X; Xi < X1; ++Xi)
					{
						if (Occ[LIdx(Xi, Y1, Z)] != 1)
						{
							bRow = false;
							break;
						}
					}
					if (!bRow)
					{
						break;
					}
				}
				int32 Z1 = Z + 1;
				for (; Z1 < NZ; ++Z1)
				{
					bool bSlab = true;
					for (int32 Yi = Y; Yi < Y1 && bSlab; ++Yi)
					{
						for (int32 Xi = X; Xi < X1; ++Xi)
						{
							if (Occ[LIdx(Xi, Yi, Z1)] != 1)
							{
								bSlab = false;
								break;
							}
						}
					}
					if (!bSlab)
					{
						break;
					}
				}
				for (int32 Zi = Z; Zi < Z1; ++Zi)
				{
					for (int32 Yi = Y; Yi < Y1; ++Yi)
					{
						for (int32 Xi = X; Xi < X1; ++Xi)
						{
							Occ[LIdx(Xi, Yi, Zi)] = 3;
						}
					}
				}
				Out.Emplace(FIntVector(Min.X + X, Min.Y + Y, Min.Z + Z), FIntVector(Min.X + X1, Min.Y + Y1, Min.Z + Z1));
			}
		}
	}

	if (MaxBoxes > 0 && Out.Num() > MaxBoxes)
	{
		Out.Sort([](const FVoxBox& A, const FVoxBox& B) { return A.Volume() > B.Volume(); });
		Out.SetNum(MaxBoxes);
	}
}

void VoxelMesher::SetupVisual(UDynamicMeshComponent* Comp, const FVoxelModel& Model, const FColor* Tint, UMaterialInterface* Material)
{
	if (!Comp)
	{
		return;
	}
	FVoxPaletteLUT LUT;
	Model.BuildLUT(LUT, Tint);
	FVoxMeshData Data;
	const FVector3f Centre(Model.Grid.Dim.X * 0.5f, Model.Grid.Dim.Y * 0.5f, Model.Grid.Dim.Z * 0.5f);
	BuildMesh(Model.Grid, FIntVector::ZeroValue, Model.Grid.Dim, LUT, Centre, Data);
	FDynamicMesh3 Mesh;
	ToDynamicMesh(Data, Mesh);

	Comp->bDeferCollisionUpdates = true;
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	Comp->SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
	Comp->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
	Comp->SetEnableRaytracing(false);
	Comp->SetMesh(MoveTemp(Mesh));
	if (Material)
	{
		Comp->SetMaterial(0, Material);
	}
}

int32 VoxelMesher::LabelComponents(const FVoxelGrid& Grid, TArray<int32>& OutLabels, TArray<int32>& OutSizes)
{
	const int32 N = Grid.Num();
	OutLabels.Reset();
	OutLabels.SetNumZeroed(N);
	OutSizes.Reset();

	const int32 NX = Grid.Dim.X, NY = Grid.Dim.Y, NZ = Grid.Dim.Z;
	const int32 StepY = NX;
	const int32 StepZ = NX * NY;
	TArray<int32> Stack;
	Stack.Reserve(1024);

	int32 NumLabels = 0;
	for (int32 Start = 0; Start < N; ++Start)
	{
		if (Grid.Cells[Start] == 0 || OutLabels[Start] != 0)
		{
			continue;
		}
		const int32 Label = ++NumLabels;
		int32 Count = 0;
		OutLabels[Start] = Label;
		Stack.Add(Start);
		while (Stack.Num() > 0)
		{
			const int32 I = Stack.Pop(EAllowShrinking::No);
			++Count;
			const int32 Z = I / StepZ;
			const int32 R = I - Z * StepZ;
			const int32 Y = R / NX;
			const int32 X = R - Y * NX;
			auto Visit = [&](int32 J)
			{
				if (Grid.Cells[J] != 0 && OutLabels[J] == 0)
				{
					OutLabels[J] = Label;
					Stack.Add(J);
				}
			};
			if (X > 0) { Visit(I - 1); }
			if (X < NX - 1) { Visit(I + 1); }
			if (Y > 0) { Visit(I - StepY); }
			if (Y < NY - 1) { Visit(I + StepY); }
			if (Z > 0) { Visit(I - StepZ); }
			if (Z < NZ - 1) { Visit(I + StepZ); }
		}
		OutSizes.Add(Count);
	}
	return NumLabels;
}
