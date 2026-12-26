GuestTextureLayout OriginalLayout(xenos::DataDimension dimension,
                                         u32 base_pitch_texels_div_32, u32 width_texels,
                                         u32 height_texels, u32 depth_or_array_size, bool is_tiled,
                                         xenos::TextureFormat format, bool has_packed_levels,
                                         bool has_base, u32 max_level) {
  GuestTextureLayout layout;

  if (dimension == xenos::DataDimension::k1D) {
    REX_ASSERT(!is_tiled);
    // GetPackedMipOffset may pack along Y when width > height.
    REX_ASSERT(!has_packed_levels);
    height_texels = 1;
  }
  u32 depth = dimension == xenos::DataDimension::k3D ? depth_or_array_size : 1;
  switch (dimension) {
    case xenos::DataDimension::k2DOrStacked:
      layout.array_size = depth_or_array_size;
      break;
    case xenos::DataDimension::kCube:
      layout.array_size = 6;
      break;
    default:
      layout.array_size = 1;
  }

  // The extent math assumes at least 1 row, so an empty texture returns here.
  if (!width_texels || !height_texels || !depth || !layout.array_size) {
    layout = {};
    return layout;
  }

  u32 max_level_for_dimensions =
      rex::log2_floor(std::max(std::max(width_texels, height_texels), depth));
  REX_ASSERT(max_level <= max_level_for_dimensions);
  max_level = std::min(max_level, max_level_for_dimensions);
  layout.max_level = max_level;

  layout.packed_level =
      has_packed_levels ? GetPackedMipLevel(width_texels, height_texels) : UINT32_MAX;

  if (!has_base) {
    layout.base = {};
  }
  if (layout.packed_level != 0) {
    layout.mips[0] = {};
  }
  u32 max_stored_level = std::min(max_level, layout.packed_level);
  {
    u32 mips_end = max_stored_level + 1;
    REX_ASSERT(mips_end <= rex::CountOf(layout.mips));
    u32 mips_unused_count = static_cast<u32>(rex::CountOf(layout.mips)) - mips_end;
    if (mips_unused_count) {
      std::memset(&layout.mips[mips_end], 0, sizeof(layout.mips[0]) * mips_unused_count);
      std::memset(&layout.mip_offsets_bytes[mips_end], 0,
                  sizeof(layout.mip_offsets_bytes[0]) * mips_unused_count);
    }
  }
  layout.mips_total_extent_bytes = 0;

  const FormatInfo* format_info = FormatInfo::Get(format);
  u32 bytes_per_block = format_info->GetBytesPerBlock();

  // With the packed tail at level 0, iteration 0 is the base tail and iteration 1 the mip tail.
  u32 loop_level_last;
  if (layout.packed_level == 0) {
    loop_level_last = static_cast<u32>(max_level != 0);
  } else {
    loop_level_last = max_stored_level;
  }
  u32 mip_offset_bytes = 0;
  for (u32 loop_level = has_base ? 0 : 1; loop_level <= loop_level_last; ++loop_level) {
    bool is_base = loop_level == 0;
    u32 level = (layout.packed_level == 0) ? 0 : loop_level;
    GuestTextureLayout::Level& level_layout = is_base ? layout.base : layout.mips[level];

    // Mip strides use power of 2 sizes aligned to 32x32x4 blocks, linear rows align to 256 bytes.
    u32 row_pitch_texels_unaligned;
    u32 z_layer_stride_texel_rows_unaligned;
    if (is_base) {
      row_pitch_texels_unaligned = base_pitch_texels_div_32 << 5;
      z_layer_stride_texel_rows_unaligned = height_texels;
    } else {
      row_pitch_texels_unaligned =
          std::max(rex::next_pow2(width_texels) >> level, static_cast<u32>(1));
      z_layer_stride_texel_rows_unaligned =
          std::max(rex::next_pow2(height_texels) >> level, static_cast<u32>(1));
    }
    u32 row_pitch_blocks_tile_aligned =
        rex::RoundUpPow2(rex::RoundUpPow2(row_pitch_texels_unaligned, format_info->block_width) /
                             format_info->block_width,
                         xenos::kTextureTileWidthHeight);
    level_layout.row_pitch_bytes = row_pitch_blocks_tile_aligned * bytes_per_block;
    if (!is_tiled && !is_base) {
      level_layout.row_pitch_bytes =
          rex::RoundUpPow2(level_layout.row_pitch_bytes, xenos::kTextureLinearRowAlignmentBytes);
    }
    level_layout.z_layer_stride_block_rows =
        dimension != xenos::DataDimension::k1D
            ? rex::RoundUpPow2(
                  rex::RoundUpPow2(z_layer_stride_texel_rows_unaligned, format_info->block_height) /
                      format_info->block_height,
                  xenos::kTextureTileWidthHeight)
            : 1;
    level_layout.array_layer_stride_bytes =
        level_layout.row_pitch_bytes * level_layout.z_layer_stride_block_rows;
    u32 z_stride_bytes = level_layout.array_layer_stride_bytes;
    if (dimension == xenos::DataDimension::k3D) {
      // Full Auto's captured 128x128x8 packed BC1/DXN volumes store the mip chain
      // with each non-base level's depth aligned to the volume tile depth.
      // Retain the SDK's original layout for all other texture families.
      const bool full_auto_packed_volume_mip = !is_base && is_tiled && has_packed_levels &&
          width_texels == 128 && height_texels == 128 && depth_or_array_size == 8 &&
          (format == xenos::TextureFormat::k_DXT1 || format == xenos::TextureFormat::k_DXN);
      const u32 stride_depth = full_auto_packed_volume_mip
          ? std::max(depth_or_array_size >> level, static_cast<u32>(1)) : depth_or_array_size;
      level_layout.array_layer_stride_bytes *=
          rex::RoundUpPow2(stride_depth, xenos::kTextureTileDepth);
    }
    level_layout.array_layer_stride_bytes = rex::RoundUpPow2(
        level_layout.array_layer_stride_bytes, xenos::kTextureSubresourceAlignmentBytes);

    // The referenced memory may be smaller or larger than the stride.
    if (level == layout.packed_level) {
      // Only the rows the needed mips reach count, not the whole 32 row tail.
      level_layout.x_extent_blocks = 0;
      level_layout.y_extent_blocks = 0;
      level_layout.z_extent = 0;
      u32 packed_sublevel_last = is_base ? 0 : max_level;
      for (u32 packed_sublevel = layout.packed_level; packed_sublevel <= packed_sublevel_last;
           ++packed_sublevel) {
        u32 packed_sublevel_x_blocks;
        u32 packed_sublevel_y_blocks;
        u32 packed_sublevel_z;
        GetPackedMipOffset(width_texels, height_texels, depth, format, packed_sublevel,
                           packed_sublevel_x_blocks, packed_sublevel_y_blocks, packed_sublevel_z);
        level_layout.x_extent_blocks = std::max(
            level_layout.x_extent_blocks,
            packed_sublevel_x_blocks +
                rex::RoundUpPow2(std::max(width_texels >> packed_sublevel, static_cast<u32>(1)),
                                 format_info->block_width) /
                    format_info->block_width);
        level_layout.y_extent_blocks = std::max(
            level_layout.y_extent_blocks,
            packed_sublevel_y_blocks +
                rex::RoundUpPow2(std::max(height_texels >> packed_sublevel, static_cast<u32>(1)),
                                 format_info->block_height) /
                    format_info->block_height);
        level_layout.z_extent =
            std::max(level_layout.z_extent,
                     packed_sublevel_z + std::max(depth >> packed_sublevel, static_cast<u32>(1)));
      }
    } else {
      level_layout.x_extent_blocks =
          rex::RoundUpPow2(std::max(width_texels >> level, static_cast<u32>(1)),
                           format_info->block_width) /
          format_info->block_width;
      level_layout.y_extent_blocks =
          rex::RoundUpPow2(std::max(height_texels >> level, static_cast<u32>(1)),
                           format_info->block_height) /
          format_info->block_height;
      level_layout.z_extent = std::max(depth >> level, static_cast<u32>(1));
    }
    if (is_tiled) {
      u32 bytes_per_block_log2 = rex::log2_floor(bytes_per_block);
      if (dimension == xenos::DataDimension::k3D) {
        level_layout.array_layer_data_extent_bytes = GetTiledAddressUpperBound3D(
            level_layout.x_extent_blocks, level_layout.y_extent_blocks, level_layout.z_extent,
            row_pitch_blocks_tile_aligned, level_layout.y_extent_blocks, bytes_per_block_log2);
      } else {
        level_layout.array_layer_data_extent_bytes =
            GetTiledAddressUpperBound2D(level_layout.x_extent_blocks, level_layout.y_extent_blocks,
                                        row_pitch_blocks_tile_aligned, bytes_per_block_log2);
      }
    } else {
      level_layout.array_layer_data_extent_bytes =
          z_stride_bytes * (level_layout.z_extent - 1) +
          level_layout.row_pitch_bytes * (level_layout.y_extent_blocks - 1) +
          bytes_per_block * level_layout.x_extent_blocks;
    }
    level_layout.level_data_extent_bytes =
        level_layout.array_layer_stride_bytes * (layout.array_size - 1) +
        level_layout.array_layer_data_extent_bytes;

    if (!is_base) {
      layout.mip_offsets_bytes[level] = mip_offset_bytes;
      layout.mips_total_extent_bytes = std::max(
          layout.mips_total_extent_bytes, mip_offset_bytes + level_layout.level_data_extent_bytes);
      mip_offset_bytes += level_layout.array_layer_stride_bytes * layout.array_size;
    }
  }

  return layout;
}
