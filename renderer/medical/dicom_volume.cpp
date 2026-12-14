#include "medical/dicom_volume.h"

std::size_t VoxelOffset(const glm::ivec3& dimensions, const glm::ivec3& index)
{
    // 1차원 위치 : x(열)가 가장 빨리, 그다음 y(행), 마지막 z(슬라이스)
    const auto nx = static_cast<std::size_t>(dimensions.x);
    const auto ny = static_cast<std::size_t>(dimensions.y);
    return static_cast<std::size_t>(index.x) + static_cast<std::size_t>(index.y) * nx +
           static_cast<std::size_t>(index.z) * nx * ny;
}

bool IsInsideVolume(const glm::ivec3& dimensions, const glm::ivec3& index)
{
    return index.x >= 0 && index.y >= 0 && index.z >= 0 && index.x < dimensions.x && index.y < dimensions.y &&
           index.z < dimensions.z;
}

std::optional<std::int16_t> GetVoxel(const DicomVolume& volume, const glm::ivec3& index)
{
    if (!IsInsideVolume(volume.Geometry.Dimensions, index))
        return std::nullopt;
    const std::size_t offset = VoxelOffset(volume.Geometry.Dimensions, index);
    if (offset >= volume.Voxels.size())
        return std::nullopt;
    return volume.Voxels[offset];
}
