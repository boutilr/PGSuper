General {#ug_library_dialogs_load_rating_criteria_general}
==============================================
Load Rating Criteria library entries define custom Load Rating Criteria. Load Rating Criteria is based on the criteria defined in the AASHTO Manual for Bridge Evaluation. 

Item | Description
----|--------
Entry Name | Each Load Rating Criteria entry must have a unique name. The name may contain any characters and can be up to 32 characters in length.
Description | Provide a description for this Load Rating Criteria.
Rating Criteria Basis | Select the version of the AASHTO Manual for Bridge Evaluation that you would like to use along with the options defined in this entry. Checking the box causes the most recent edition of AASHTO's The Manual for Bridge Evaluation that is supported by the software to be used. When new editions of the manual are implemented, the rating criteria basis will automatically update to that edition.

The Description field can include the \%MBE\% symbol. When writing the load rating criteria description into reports the \%MBE\% symbol is replaced with the name of the currently selected Manual for Bridge Evaluation. For example, if the Description field contained "%MBE% is the basis of analysis" the resulting text would be "The Manual for Bridge Evaluation, Third Edition 2018 is the basis of analysis". Using the substitution symbol is an easy way to keep the description field current when updating the load rating basis.

## Shear rating force effects

Choose **Extreme-effect combinations (previous approach)** or **Concurrent force effects** in the General tab. This choice is available for all supported MBE editions. Concurrent cases retain M, V and N from the same vehicle placement; extreme-effect cases combine independently obtained minimum and maximum effects. Four M/V combinations are evaluated on each section face when axial force is zero; nonzero axial extrema are also retained.

Released criteria load with extreme effects selected. Newly created criteria default to concurrent effects. Changing the edition does not change this choice. For eligible girder sections, concurrent effects also enable the iterated vertical shear and longitudinal-reinforcement ratings with earlier editions. MBE Fourth Edition retains both checks with either force-effects choice. Existing non-MCFT, UHPC and support/anchorage checks remain applicable.

Hosted XBRate inherits this setting from PGSuper/PGSplice. Its fixed shear parameters remain unchanged; the setting controls force combinations for the longitudinal tie check. Standalone XBRate has no criteria library and retains its existing edition-based behavior. The Load Rating Details Report identifies the selected force-effects method.

## Optional Fourth Edition allowances

Select these office-policy choices in the General tab of the Load Rating Criteria entry. They apply only when Fourth Edition is selected and the section meets the provision's applicability conditions.

Item | Description
----|--------
Use zero strain in uncracked sections | Authorize the MBE 6A.5.8 uncracked-section MCFT allowance for girder ratings.
Neglect size effect for qualifying prestressed sections | Authorize the MBE 6A.5.8 prestress size-effect allowance for qualifying girder sections.
Recalculate K using reduced rating demand | Authorize the MBE C6A.5.6 reduced-demand minimum-reinforcement calculation for applicable flexural ratings. Hosted XBRate uses this same criteria choice.

These choices are saved with the criteria entry and listed in its report. New criteria and older entries without these settings default to not allowing them.

The allowances originate in the MBE. WSDOT BDM Chapter 13, Sections 13.2.3 and 13.2.4, require MCFT shear ratings and longitudinal-reinforcement checks, but do not explicitly direct use of these three optional allowances. Their inclusion as criteria settings supports office policy; it does not establish WSDOT adoption. See [WSDOT BDM Chapter 13](https://wsdot.wa.gov/publications/manuals/fulltext/M23-50/Chapter13.pdf).
