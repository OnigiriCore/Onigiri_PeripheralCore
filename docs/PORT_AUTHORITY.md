# Port authority matrix

| Label | Exact target | Authority state | Current result |
|---|---|---|---|
| Q35 | PIC18F56Q35 | public compiler + DFP authority | static gate closed |
| CK | dsPIC33CK256MP508 | public compiler + DFP authority | static gate closed |
| AK | dsPIC33AK1024MPS614 | exact part confirmed; public DFP does not currently expose this 1024/614 variant | authority blocked; no substitute target accepted |
| JH01 | unresolved | exact part number required | blocked before implementation |
| MC00 | unresolved | exact part number required | blocked before implementation |
| GC00 | unresolved | exact part number required | blocked before implementation |

The project ports by exact device part number, not by family label. A nearby public device may be used only for exploratory research; it cannot close a target gate or silently stand in for the designated part.
