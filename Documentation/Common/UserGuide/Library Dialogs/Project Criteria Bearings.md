Bearings {#ug_library_dialogs_project_criteria_bearings}
==============================================
Define project criteria related to bearings

Tapered Sole Plates [LRFD 14.8.2]
---------------
Check this option of the requirements for tapered sole plates are to be evaluated. If the inclination of the underside of the girder exceeds the specified threshold a warning will be added to the the specification check.

Enter the inclination of the underside of the girder to the horizontal threshold, in radians.

Reactions and Rotations
----------------------------------
Include dynamic load allowance (IM) [LRFD 14.4.1]. Check this option to include impact in the reactions and rotations reported for Bearing Design Parameters.

Elastomer Shear Modulus
----------------------------------

For Method B, select **Use specified G (Method B)** and enter the shear modulus specified for the elastomer at 73 F. The program checks the specified value against the LRFD 14.7.5.2 limits of 0.080 to 0.175 ksi and calculates the design range using a 15 percent tolerance and a lower acceptance limit of 0.080 ksi.

Existing criteria that contain only a stored range continue to use that range. The Method B report identifies the specified modulus check as unevaluated until a specified value is entered. For Method A, enter the minimum and maximum design values directly.

Files saved with a specified modulus include the calculated range for earlier versions. If an earlier version saves the file, reopening it uses that range as stored minimum and maximum values.

Combined Shear Strain [Method B]
----------------------------------

Uncheck the option to use signed contributions, including signed rotations. Opposing contributions can cancel; verify that the selected combination is appropriate for the project. The 1.75 amplification factor applies to cyclic strain contributions with either option.

Turning off absolute summation displays a warning dialog referencing AASHTO LRFD Commentary C14.7.5.3.3. The Status Center also displays a warning while Method B bearing checks use signed contributions, because opposing rotations can produce artificially low combined strains.
