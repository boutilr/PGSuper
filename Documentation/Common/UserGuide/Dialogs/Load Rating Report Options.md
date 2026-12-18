Load Rating Report Options {#ug_dialogs_loadrating_report_options}
==============================================
Select a girder line or a single girder, and a list of chapters to be included in the report.

You can also select to report values at 1/10th points and controlling locations along spans, or at all analyzed locations. Note that reports with all locations are significantly longer than 1/10th point reports.

> Note that the controlling rating factors shown in the report are based on the selected girders only, and not for the entire bridge structure.

## Shear verification tables

The report identifies the force-effects method selected in Load Rating Criteria: concurrent force effects or independent extreme-effect combinations. The following tables are provided for eligible iterated shear ratings, including earlier MBE editions when concurrent effects are selected.

Each rating category has one factored-load table and one final-parameter table. Each reported location has two rows: vertical shear and longitudinal reinforcement. The governing vehicle is selected independently for each component across the vehicles in that rating category. The existing location selection is retained, including critical shear sections, governing locations and locations with RF below 1.0.

Each load factor is shown beside the corresponding factored load effects. Each load cell lists signed moment M followed by signed shear V, in the units in the column heading. No unfactored effects, axial loads, factor-set references or totals are printed. Creep, shrinkage, relaxation and secondary prestress columns appear when they contribute to a displayed case. Pedestrian loading, when present, has its own factor and factored effects.

The LL+IM column is factored live load at RF = 1 and already includes applicable lane load, impact and distribution. The RF column is adjacent to the corresponding RF-scaled live-load effects; included pedestrian effects are added in that scaled column. Permanent effects are already factored and remain fixed. Sum the permanent effects and the RF-scaled live-load effects to independently calculate the final moment and shear demand.

The final table supplies each component's RF, available factored resistance, beta, theta, effective shear depth, applicable shear and moment resistance factors, stirrup shear contribution and vertical prestress contribution. The available resistance is a force and includes applicable condition, system and resistance factors. The longitudinal Vs is limited to Vu / phi V. These values are evaluated at each component's own RF, rather than the existing longitudinal check at RF = 1.

A short solution status distinguishes convergence, permanent-load failure, screening at an existing governing RF, out-of-range parameters, inapplicability and search limits. Detailed solver evaluation counts, RF brackets, tolerances, computed demand and reserve are omitted from these verification tables. No RF-scaled live load or final parameters are shown when no finite RF was found. A search limit does not establish unlimited capacity.
