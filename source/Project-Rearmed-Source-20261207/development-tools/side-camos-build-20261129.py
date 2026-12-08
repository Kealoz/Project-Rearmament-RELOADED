from pathlib import Path
s=Path('work/native-grip-build-20261129.py').read_text().replace("projects/rearmed-grip-poses-20261129","projects/rearmed-side-camos-20261129")
s=s.replace("'grip_pose_test']","'grip_pose_test','side_paint_test','side_paint_runtime_test']")
s=s.replace('int pack_side_init(const void*a','int pack_side_preview_paint(uint64_t h,void*r){(void)h;(void)r;return 0;}\nint pack_side_init(const void*a')
exec(compile(s,'build-side-paint','exec'))
