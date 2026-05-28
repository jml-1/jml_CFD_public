#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

// OpenFOAM 风格的 LDU 稀疏矩阵系数存储。
//
// 对有限体积法而言，每个单元对应一个方程：
//   diag[cell] * x[cell]
// + sum(upper/lower face coeff * x[neighbour])
// = source[cell]
//
// 这里的 LduMatrix 只保存矩阵系数和右端项，不直接保存 owner/neighbour 寻址。
// owner/neighbour 寻址仍由 Mesh::face_owner 和 Mesh::face_neighbour 提供。
class LduMatrix
{
public:
	LduMatrix() = default;

	LduMatrix(std::size_t num_cells, std::size_t num_internal_faces)
	{
		resize(num_cells, num_internal_faces);
	}

	// 根据单元数和内部面数分配矩阵系数。
	// diag/source 的长度等于单元数；upper/lower 的长度等于内部面数。
	void resize(std::size_t num_cells, std::size_t num_internal_faces)
	{
		diag.assign(num_cells, 0.0);
		source.assign(num_cells, 0.0);
		upper.assign(num_internal_faces, 0.0);
		lower.assign(num_internal_faces, 0.0);
	}

	// 清空所有矩阵数据，释放逻辑上的尺寸信息。
	void clear()
	{
		diag.clear();
		upper.clear();
		lower.clear();
		source.clear();
	}

	// 保持当前尺寸不变，将所有系数归零。
	void setZero()
	{
		std::fill(diag.begin(), diag.end(), 0.0);
		std::fill(upper.begin(), upper.end(), 0.0);
		std::fill(lower.begin(), lower.end(), 0.0);
		std::fill(source.begin(), source.end(), 0.0);
	}

	// 单元数量，也就是方程数量。
	std::size_t cellCount() const
	{
		return diag.size();
	}

	// 内部面数量，也就是 upper/lower 非对角系数数量。
	std::size_t internalFaceCount() const
	{
		return upper.size();
	}

	// 检查 LDU 四个数组之间的尺寸关系是否自洽。
	bool hasConsistentSize() const
	{
		return diag.size() == source.size()
			&& upper.size() == lower.size();
	}

	bool empty() const
	{
		return diag.empty()
			&& upper.empty()
			&& lower.empty()
			&& source.empty();
	}

	std::vector<double> diag;   // 主对角系数，按 cell 编号存储。
	std::vector<double> upper;  // 内部面 owner -> neighbour 方向的非对角系数。
	std::vector<double> lower;  // 内部面 neighbour -> owner 方向的非对角系数。
	std::vector<double> source; // 右端项 b，按 cell 编号存储。
};