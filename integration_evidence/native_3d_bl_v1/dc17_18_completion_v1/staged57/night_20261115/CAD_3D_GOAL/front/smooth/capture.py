"""Generate compatible wall input probes for a private paired and offline build."""
from pathlib import Path
assert __debug__
path=Path(__file__).with_name('wall.inc')

def attach(unit,restore):
    anchor=('    auto constant=all_h0_samples;' if restore else
            '    const auto frame = bl::BuildBLWallFrame(wall, specs, samples, samples ? &altitudes : nullptr);')
    assert unit.count(anchor)==1
    begin=('    {' if restore else '    if (!workers.rank) {')
    file='frame_input' if restore else '"frame-" + event + ".bin"'
    code=begin+'\n      const bool restore_frame='+('true' if restore else 'false')+';\n'
    code+='      const std::string frame_path='+file+';\n'+path.read_text()+'    }\n'
    return unit.replace(anchor,code+anchor)
