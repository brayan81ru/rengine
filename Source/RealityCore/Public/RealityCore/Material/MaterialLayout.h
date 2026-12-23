#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::core
{

struct MaterialShaderDesc;

// Where each value of a material is in its block, the bytes that the shader reads from a ByteAddressBuffer:
//
//   0                 kHeaderSize bytes, the same for every shader: renderer::MaterialBlockHeader
//   kHeaderSize       parameters, in the order of the description: 4 bytes for each component
//   then              textures, in the order of the description: 4 bytes each, renderer::MaterialTextureReference
//   up to GetSize     zeros
//
// There is no padding between values: a raw buffer only asks for an alignment of 4, also for vectors. The order of the
// description decides everything, so nobody writes an offset by hand: the renderer fills blocks with this class, and
// MaterialParameterCode writes with it the HLSL that reads them.
//
// Ownership: copies nothing of the description but its offsets. Threads: immutable.
class MaterialLayout
{
public:
    static constexpr std::uint32_t kHeaderSize = 16;
    // Of the size and the address of every block. A material is identified in the GPU by its address over this.
    static constexpr std::uint32_t kBlockAlignment = 16;

    // desc: valid, see MaterialShaderRegistry::IsValid.
    explicit MaterialLayout(const MaterialShaderDesc& desc);

    // In bytes, from the start of the block. index: in m_parameters or m_textures of the description (asserted).
    std::uint32_t GetParameterOffset(std::size_t index) const noexcept;
    std::uint32_t GetTextureOffset(std::size_t index) const noexcept;

    std::uint32_t GetSize() const noexcept { return m_size; } // A multiple of kBlockAlignment.

private:
    std::vector<std::uint32_t> m_parameterOffsets;
    std::uint32_t m_firstTextureOffset = kHeaderSize;
    std::uint32_t m_textureCount = 0;
    std::uint32_t m_size = kHeaderSize;
};

} // namespace reality::core
