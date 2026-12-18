Vehicular Live Load {#ug_library_dialogs_vehicular_live_load}
==============================================
Vehicular Live Load library entries define specialized vehicles for live load analysis. These vehicles can be used for design and load ratings.

Item | Description
----|-----
Entry Name | Each entry must have a unique name. The name may contain any characters and can be up to 32 characters in length. The name can be changed by selecting this entry in the Library Editor window and selecting *Edit > Rename Entry*
Usage | Select how this live load is to be used for analysis. Options are: <ol><li>Use for all actions at all locations</li><li>Use only for negative moments between points of contraflexure and interior pier reactions</li><li>Use only for negative moments and interior pier reactions</li><li>Use only for negative moments and shear between points of contraflexure and interior pier reactions</li></ol>
Load Type | Select the type of live load model. <table><tr><th></th><th>Description</th></tr><tr><td>Truck Only</td><td>This loading consists only of a truck</td></tr><tr><td>Lane Load Only</td><td>This loading consists only of a lane load</td></tr><tr><td>Sum of Lane Load and Truck</td><td>The response of the lane load and truck are added together</td></tr><tr><td>Envelope of Lane Load and Truck</td><td> The response of the lane load and truck are enveloped</td></tr></table>
Lane Load | Input the magnitude of the lane load and the span length for which it will be applied. If any span length, measured as the pier-to-pier distance, exceeds the threshold value, the lane load will be applied. A span length of zero will cause the lane load to always be applied.
Truck Configuration | Describe the truck configuration. Trucks are defined as a series of axle weights and spacing. Use the [Add] and [Delete] buttons to define the axles. Spacing is measured as the distance between axles. A single axle spacing can be optional designated as a variable spacing. For a variable spacing, input the axle spacing as min-max (e.g. 14-30). 
Neglect axles that do not contributed to the maximum load effect under consideration | When this box is checked, axles not contributing to the maximum load effect under consideration are neglected. This is typically done with notional loads such as HL-93 and NRL.



For permit ratings, mark a vehicle as notional by checking the axle-omission box. MBE 6A.4.5.4.1 requires omission of beneficial axle contributions for notional permit vehicles. Actual permit vehicles may include all axles. This setting is stored per vehicle library entry; it does not establish that the chosen vehicle envelopes every truck in a permit class.


## Negative-moment and shear usage

Select **Use only for negative moments and shear between points of contraflexure and interior pier reactions** for a separate truck/lane entry intended for these effects. The complete configured vehicle loading is applicable to negative moment and both shear extrema within the contraflexure region, and to maximum interior pier reactions. It does not apply to positive moment, axial force, deflections or exterior pier reactions. At a contraflexure boundary, only the section face inside the region is applicable.

The region uses LBAM's uniform-load contraflexure response, also used for the model's design distribution-factor boundaries. It does not use independent live-load extrema to move those boundaries. This is the software's boundary convention; the manual's intended reference loading remains a specification clarification item.

The original three Usage choices retain their existing behavior. This fourth choice is saved with the library entry, shown in live-load details and included in library conflict comparisons. Existing entries retain their Usage selection. This choice controls where results are applicable; it does not change lane-load placement, magnitude, impact, the span-length threshold, or the selected MBE edition.

Explicit moment/shear contraflexure entries retain their configured truck/lane combination instead of being overwritten by MBE4 automatic accompanying-traffic loading. For Fourth Edition escorted special-permit truck entries that exclude other traffic, the accompanying lane load is still removed. Configure and activate those entries as applicable. This option does not automatically update WSDOT templates or define an agency policy. Interior reaction changes can affect the loads passed to hosted XBRate; standalone XBRate loads remain directly entered.
