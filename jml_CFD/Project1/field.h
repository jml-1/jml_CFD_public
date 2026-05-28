#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "mesh.h"

// 单个边界 patch 上的场变量边界条件。
// 模板参数 T 表示场值类型：double 对应标量场，MeshVector3 对应矢量场。
template<typename T>
struct BoundaryField
{
	std::string patchName;     // patch 名称，应与 polyMesh/boundary 中的 patch 名称和顺序一致。
	std::string type;          // 边界条件类型，例如 fixedValue、zeroGradient、noSlip。
	std::string valueType = "none"; // value 的写法类型，当前主要支持 uniform。

	bool hasValue = false;     // zeroGradient 等边界条件可以没有显式 value。
	bool isUniform = true;     // 当前阶段只支持 uniform；后续可扩展 nonuniform List。

	T value{};                 // uniform 边界值。
	std::vector<T> values;     // 预留给 nonuniform 边界值，每个边界面一个值。
};

// 有限体积单元中心场，对应 OpenFOAM 的 volScalarField / volVectorField。
// internalField 按单元编号存储；boundaryField 按网格 patch 顺序存储。
template<typename T>
class VolField
{
public:
	std::string name;          // 场名称，例如 p、U、k、epsilon。
	std::string fieldClass;    // OpenFOAM 文件头中的 class，例如 volScalarField。
	std::string dimensions;    // 量纲字符串，例如 [0 1 -1 0 0 0 0]。

	bool internalFieldIsUniform = true;
	T uniformInternalValue{};  // uniform internalField 的原始值，便于日志和后续写出。
	std::vector<T> internalField; // 展开后的单元中心值，长度应等于 mesh.num_elements。

	std::vector<BoundaryField<T>> boundaryField; // 每个边界 patch 的边界条件数据。

	std::size_t size() const
	{
		return internalField.size();
	}
};

// 常用场类型别名：压力 p 用标量场，速度 U 用矢量场。
using VolScalarField = VolField<double>;
using VolVectorField = VolField<MeshVector3>;