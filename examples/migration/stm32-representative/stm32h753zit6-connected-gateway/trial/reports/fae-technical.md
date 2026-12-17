# Migration Technical Report — STM32H753ZIT6_Connected_Gateway

- Assessment ID: `07772700bd7ca2867d0f`
- Overall: `BLOCKED`
- API-name recognition (not semantic coverage): 100.0%
- Effort band: `XL` (HIGH confidence)
- Board HIL: `NOT_RUN`

## Target shortlist

| Target | Device | Score | Status | Open gaps |
|---|---|---:|---|---|
| ak | dsPIC33AK128MC105 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target; Selected evaluation hardware is a family/package surrogate |
| ck | dsPIC33CK256MP508 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target |
| gc | PIC32CM5112GC00064 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target; Selected evaluation hardware is a family/package surrogate |
| jh | PIC32CM2532JH01048 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target; Selected evaluation hardware is a family/package surrogate |
| mc | PIC32CM1216MC00048 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target |
| q35 | PIC18F56Q35 | 0 | BLOCKED_STATIC | Detected unsupported API scope must be resolved; No proven Migration Accelerator DMA executor for this target |

## Risks

- **CRITICAL — Blocked by the current accelerator scope**: Confirm scope extension or redesign before starting a PoC.
- **HIGH — Requires a proven target DMA backend**: Select a target and prove a real DMA executor; do not emulate DMA with polling.
- **MEDIUM — Top-ranked target currently uses surrogate evaluation hardware**: Treat board results as exploratory until exact-device HIL is available.

## Boundaries

- board_hil: `NOT_RUN`
- functional_safety: `NOT_ASSESSED`
- performance_equivalence: `NOT_ASSESSED_REQUIRES_FAE`
- pricing_availability: `NOT_ASSESSED`
- security: `NOT_ASSESSED`
