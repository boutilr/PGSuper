Temporary Conditions {#ug_dialogs_girder_details_temporary_conditions}
==============================================
Define temporary conditions for the girder.

Temporary Support Locations
-----------------------------
Define where the girder is supported during temporary condition.

Item | Description
-----|-------------
Release | Enter the distance measured along the precast element from each end to its assumed support at prestress release. A numeric entry applies the same distance at both ends. Use **END** for supports at the physical ends or **BRG** for supports at the bearing centerlines associated with the two ends of the element.
Lifting | Enter the distance from the ends of the girder to where it is assumed to be supported during lifting from the casting bed.
Storage | Enter the distance from the ends of the girder to where it is assumed to be supported during storage. Use the keyword BRG if the girder is supported at its permanent bearing locations during storage.

For a continuous segment over a hammerhead pier, **BRG** uses the bearing references associated with the segment ends. To model symmetric release supports near the interior pier, enter their common offset measured from the segment ends.

> NOTE: Creep induced camber occurs during storage. The location of the storage supports will influence the amount of creep that occurs.

Shipping
----------
Define shipping parameters.

Item | Description
-----|---------------
Trailing Overhang | Enter the overhang at the trailing end of the girder
Leading Overhang | Enter the overhang at the leading end of the girder
