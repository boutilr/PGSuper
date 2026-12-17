Load Rating Report Options {#ug_dialogs_loadrating_report_options}
==============================================
Select a girder line or a single girder, and a list of chapters to be included in the report.

You can also select to report values at 1/10th points and controlling locations along spans, or at all analyzed locations. Note that reports with all locations are significantly longer than 1/10th point reports.

> Note that the controlling rating factors shown in the report are based on the selected girders only, and not for the entire bridge structure.

## Fourth Edition shear solution verification

The Load Rating Details chapter retains the existing load-factor and concurrent-force tables and adds final checks for vertical shear and longitudinal reinforcement. The tables follow the same location selection as the load details, including critical shear sections and locations with RF below 1.0.

Each final check uses its own controlling vehicle, analysis case, section face and component RF. Resistance, demand and reserve are factored forces; reserve is resistance minus demand. The report also gives beta, theta, the tension side, resistance modifiers and factors, effective shear depth, and the stirrup and prestress shear contributions used in the check. The longitudinal stirrup contribution is limited to Vu / phi. These final values are distinct from the existing longitudinal reinforcement check at RF = 1.

The solution-verification table gives the solver evaluation count, termination reason and, when a crossing was bracketed, the passing lower RF, failing upper RF, bracket width and RF tolerance. Bracket values use additional precision so the convergence tolerance remains visible. A converged bracket satisfies width <= 1e-7(1 + lower RF); at a force reversal the force reserve need not approach zero.

Permanent-load failure, reaching the iteration limit, and finding no failing sample through RF = 1e6 are reported separately from convergence. No failing sample does not establish unlimited capacity. Stopping at an existing governing RF is screening rather than a converged limit for that loading case. Missing final states, out-of-range shear parameters and inapplicable checks do not display invented demand or resistance values.

Intermediate RF trials are not included in the report. The final tables provide the inputs and numerical termination evidence needed to check the governing solutions without printing the full iteration history.
