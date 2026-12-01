///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

// SpecBearingsPage.cpp : implementation file
//

#include "stdafx.h"
#include "PsgLib\PsgLib.h"
#include "SpecBearingsPage.h"
#include "SpecMainSheet.h"
#include <EAF\EAFDocument.h>
#include <EAF\EAFApp.h>
#include <MfcTools\CustomDDX.h>
#include <EngTools\BearingDesignCriteria.h>


/////////////////////////////////////////////////////////////////////////////
// CSpecBearingsPage property page

IMPLEMENT_DYNCREATE(CSpecBearingsPage, CPropertyPage)

CSpecBearingsPage::CSpecBearingsPage() : CPropertyPage(CSpecBearingsPage::IDD)
{
	//{{AFX_DATA_INIT(CSpecBearingsPage)
		// NOTE: the ClassWizard will add member initialization here
	//}}AFX_DATA_INIT
}

CSpecBearingsPage::~CSpecBearingsPage()
{
}

void CSpecBearingsPage::DoDataExchange(CDataExchange* pDX)
{
	CPropertyPage::DoDataExchange(pDX);
	//{{AFX_DATA_MAP(CSpecBridgeSitePage)
	//}}AFX_DATA_MAP

   CSpecMainSheet* pDad = (CSpecMainSheet*)GetParent();
   // dad is a friend of the entry. use him to transfer data.
   pDad->ExchangeBearingsData(pDX);
}


BEGIN_MESSAGE_MAP(CSpecBearingsPage, CPropertyPage)
	//{{AFX_MSG_MAP(CSpecBearingsPage)
		// NOTE: the ClassWizard will add message map macros here
	//}}AFX_MSG_MAP
	ON_BN_CLICKED(ID_HELP,OnHelp)
   ON_BN_CLICKED(IDC_BEARING_METHOD_A, OnBearingMethodChanged)
   ON_BN_CLICKED(IDC_BEARING_METHOD_B, OnBearingMethodChanged)
   ON_BN_CLICKED(IDC_ABSOLUTE_STRAIN_SUM, OnAbsoluteStrainSumChanged)
   ON_BN_CLICKED(IDC_USE_SPECIFIED_BEARING_G, OnBearingMethodChanged)
   ON_EN_CHANGE(IDC_SPECIFIED_BEARING_G, UpdateShearModulusPreview)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CSpecBearingsPage message handlers

void CSpecBearingsPage::OnHelp()
{
   EAFHelp( EAFGetDocument()->GetDocumentationSetName(), IDH_PROJECT_CRITERIA_BEARINGS );
}

BOOL CSpecBearingsPage::OnInitDialog()
{
   CPropertyPage::OnInitDialog();
   m_shearModulusControlsReady = true;
   OnBearingMethodChanged();

   return TRUE;  // return TRUE unless you set the focus to a control
   // EXCEPTION: OCX Property Pages should return FALSE
}

void CSpecBearingsPage::OnBearingMethodChanged()
{
   const auto* sheet = static_cast<const CSpecMainSheet*>(GetParent());
   const bool canEdit = sheet->m_bAllowEditing;
   const bool methodB = IsDlgButtonChecked(IDC_BEARING_METHOD_B) == BST_CHECKED;
   const bool useSpecifiedG = methodB && IsDlgButtonChecked(IDC_USE_SPECIFIED_BEARING_G) == BST_CHECKED;

   GetDlgItem(IDC_ABSOLUTE_STRAIN_SUM)->EnableWindow(methodB);
   GetDlgItem(IDC_USE_SPECIFIED_BEARING_G)->EnableWindow(methodB && canEdit);
   GetDlgItem(IDC_SPECIFIED_BEARING_G)->EnableWindow(useSpecifiedG);
   SendDlgItemMessage(IDC_SPECIFIED_BEARING_G, EM_SETREADONLY, !canEdit);
   SendDlgItemMessage(IDC_SHEAR_MOD_MIN_LIMIT, EM_SETREADONLY, methodB || !canEdit);
   SendDlgItemMessage(IDC_SHEAR_MOD_MAX_LIMIT, EM_SETREADONLY, methodB || !canEdit);

   GetDlgItem(IDC_LEGACY_BEARING_G)->ShowWindow(methodB && !useSpecifiedG ? SW_SHOW : SW_HIDE);
   GetDlgItem(IDC_SHEAR_MOD_MIN_LIMIT)->ShowWindow(useSpecifiedG ? SW_HIDE : SW_SHOW);
   GetDlgItem(IDC_SHEAR_MOD_MAX_LIMIT)->ShowWindow(useSpecifiedG ? SW_HIDE : SW_SHOW);
   GetDlgItem(IDC_DERIVED_BEARING_G_MIN)->ShowWindow(useSpecifiedG ? SW_SHOW : SW_HIDE);
   GetDlgItem(IDC_DERIVED_BEARING_G_MAX)->ShowWindow(useSpecifiedG ? SW_SHOW : SW_HIDE);
   UpdateShearModulusPreview();
}

void CSpecBearingsPage::UpdateShearModulusPreview()
{
   if (!m_shearModulusControlsReady ||
       IsDlgButtonChecked(IDC_BEARING_METHOD_B) != BST_CHECKED ||
       IsDlgButtonChecked(IDC_USE_SPECIFIED_BEARING_G) != BST_CHECKED)
   {
      return;
   }

   const auto& units = EAFGetApp()->GetDisplayUnits()->ModE;
   CString text;
   GetDlgItemText(IDC_SPECIFIED_BEARING_G, text);
   text.Trim();
   TCHAR* end = nullptr;
   const Float64 displayedG = _tcstod(text.GetString(), &end);
   const Float64 specifiedG = WBFL::Units::ConvertToSysUnits(displayedG, units.UnitOfMeasure);

   WBFL::EngTools::BearingProjectCriteria criteria;
   criteria.SpecifiedElastomerShearModulus = specifiedG;
   Float64 minimum = Float64_Inf;
   Float64 maximum = Float64_Inf;
   if (!text.IsEmpty() && *end == 0 && criteria.IsSpecifiedElastomerShearModulusValid(specifiedG))
   {
      minimum = criteria.GetDesignMinimumElastomerShearModulus();
      maximum = criteria.GetDesignMaximumElastomerShearModulus();
   }

   CDataExchange display(this, FALSE);
   DDX_UnitValue(&display, IDC_DERIVED_BEARING_G_MIN, minimum, units);
   DDX_UnitValue(&display, IDC_DERIVED_BEARING_G_MAX, maximum, units);
}

void CSpecBearingsPage::OnAbsoluteStrainSumChanged()
{
   if (IsDlgButtonChecked(IDC_ABSOLUTE_STRAIN_SUM) == BST_UNCHECKED)
   {
      ::AfxMessageBox(_T("Using signed strain contributions can produce artificially low combined strains when opposite-sign dead- and live-load rotations cancel after applying the 1.75 cyclic amplification factor. ")
         _T("AASHTO LRFD Commentary C14.7.5.3.3 advises using the sum of absolute values when the directions of the loading components in the critical combination are unclear. ")
         _T("Verify that the signed combination represents the governing case."), MB_OK | MB_ICONWARNING);
   }
}

BOOL CSpecBearingsPage::OnSetActive()
{
   return CPropertyPage::OnSetActive();
}
