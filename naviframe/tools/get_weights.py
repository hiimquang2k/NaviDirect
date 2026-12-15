"""Copy NaviFrame's two weight blocks out of AMD's frame generation DLL.

NaviFrame runs the neural network of AMD FidelityFX frame generation 4.0.1. Its weights are not stored in
this repository: they are two byte ranges of AMD's amd_fidelityfx_framegeneration_dx12.dll, the copy that
ships in AMD FidelityFX SDK v2.3.0 (Kits/FidelityFX/signedbin), which AMD licenses under MIT.

Usage: python get_weights.py <path to AMD's amd_fidelityfx_framegeneration_dx12.dll>
Writes weights/bflow.local and weights/abranch.local next to this folder's parent.
"""
import hashlib,sys
from pathlib import Path
AMD='02297beedd285e822d3a64f314cf00faf378dcec0edc47ff0c4dd71b3a8c2f18'
BLOCKS={'bflow.local':(2819952,10354496,'446ec739aaa2edcb4c1e80c3bb5db24158393b5e1ac633a736116c748176b029'),'abranch.local':(2865520,45568,'4e225d42294abb332b9a2fc5f3f4beea61f8dbca8e7ad9351ac72c8cb9395960')}
def main():
    if len(sys.argv)!=2:sys.exit(__doc__)
    dll=Path(sys.argv[1]).read_bytes()
    if hashlib.sha256(dll).hexdigest()!=AMD:sys.exit('Not the expected AMD DLL (SHA-256 '+AMD+').')
    out=Path(__file__).resolve().parent.parent/'weights';out.mkdir(exist_ok=True)
    for name,(start,size,want) in BLOCKS.items():
        block=dll[start:start+size]
        assert hashlib.sha256(block).hexdigest()==want,name
        (out/name).write_bytes(block);print('wrote',out/name)
if __name__=='__main__':main()
