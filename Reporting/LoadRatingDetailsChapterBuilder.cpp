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

#include "StdAfx.h"
#include <iomanip>
#include <sstream>
#include <LRFD/MBEManager.h>
#include <Reporting\LoadRatingDetailsChapterBuilder.h>
#include <Reporting\LoadRatingReportSpecificationBuilder.h>

#include <IFace/Tools.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Artifact.h>
#include <IFace\Bridge.h>
#include <IFace\RatingSpecification.h>
#include <IFace\DistributionFactors.h>
#include <IFace\DocumentType.h>

#include <PgsExt\RatingArtifact.h>
#include <PgsExt\CapacityToDemand.h>
#include <PsgLib\Helpers.h>


inline pgsTypes::LimitState GetLimitState(pgsTypes::LoadRatingType ratingType) { return (ratingType == pgsTypes::lrPermit_Special ? pgsTypes::FatigueI : pgsTypes::StrengthI); }


CLoadRatingDetailsChapterBuilder::CLoadRatingDetailsChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CLoadRatingDetailsChapterBuilder::GetName() const
{
   return TEXT("Load Rating Details");
}

rptChapter* CLoadRatingDetailsChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   auto pGirderRptSpec = std::dynamic_pointer_cast<const CBrokerReportSpecification>(pRptSpec);
   auto pBroker = pGirderRptSpec->GetBroker();

   auto pLrGirderRptSpec = std::dynamic_pointer_cast<const CLoadRatingReportSpecificationBase>(pRptSpec);
   if (!pLrGirderRptSpec)
   {
      ATLASSERT(0);
      return nullptr;
   }
   
   m_bReportAtAllPoi = pLrGirderRptSpec->ReportAtAllPointsOfInterest();
   std::vector<CGirderKey> girderKeys = pLrGirderRptSpec->GetGirderKeys();

   m_bIsSingleGirderLine = girderKeys.size() == 1 && girderKeys.front().groupIndex == ALL_GROUPS;

   rptChapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

   if (WBFL::LRFD::MBEManager::Edition::FourthEdition2026 <= WBFL::LRFD::MBEManager::GetEdition())
   {
      GET_IFACE2(pBroker, IRatingSpecification, ratingSpec);
      rptParagraph* options = new rptParagraph;
      *pChapter << options;
      *options << _T("MBE Fourth Edition project allowances: ")
         << _T("zero strain in uncracked sections = ") << (ratingSpec->UseUncrackedMCFTAllowance() ? _T("enabled") : _T("disabled"))
         << _T("; neglect prestress size effect = ") << (ratingSpec->NeglectPrestressSizeEffect() ? _T("enabled") : _T("disabled"))
         << _T("; reduced-demand K iteration = ") << (ratingSpec->UseReducedDemandK() ? _T("enabled") : _T("disabled")) << rptNewLine
         << _T("MCFT allowances apply only to eligible equation-method sections at the evaluated load. K iteration applies only to eligible ratings below 1.0.");
   }

   GET_IFACE2(pBroker,IDocumentType,pDocType);
   bool bSplicedGirder = pDocType->IsPGSpliceDocument();

   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrDesign_Inventory, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrDesign_Operating, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrLegal_Routine, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrLegal_Special, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrLegal_Emergency, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrPermit_Routine, bSplicedGirder);
   ReportRatingDetails(pChapter, pBroker, girderKeys, pgsTypes::lrPermit_Special, bSplicedGirder);

   return pChapter;
}

void CLoadRatingDetailsChapterBuilder::ReportRatingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<CGirderKey>& girderKeys,pgsTypes::LoadRatingType ratingType,bool bSplicedGirder) const
{
   GET_IFACE2(pBroker,IRatingSpecification,pRatingSpec);

   if ( !pRatingSpec->IsRatingEnabled(ratingType) )
   {
      return;
   }

   GET_IFACE2(pBroker,IProductLoads,pProductLoads);
   GET_IFACE2(pBroker,IBridge,pBridge);

   pgsTypes::LiveLoadType llType = ::GetLiveLoadType(ratingType);

   bool bNegMoments = pBridge->ProcessNegativeMoments(ALL_SPANS);

   CString strLiveLoadType = ::GetLiveLoadTypeName(ratingType);
   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;
   pPara->SetName(strLiveLoadType);
   *pPara << pPara->GetName() << rptNewLine;

   std::_tstring strName = pProductLoads->GetLiveLoadName(llType,0);
   if ( strName == NO_LIVE_LOAD_DEFINED )
   {
      pPara = new rptParagraph;
      *pChapter << pPara;
      *pPara << strName << rptNewLine;
      return;
   }

   GET_IFACE2(pBroker,IArtifact,pArtifact);

   VehicleIndexType nVehicles = pProductLoads->GetVehicleCount(llType);
   VehicleIndexType firstVehicleIdx = 0;
   VehicleIndexType lastVehicleIdx  = (ratingType == pgsTypes::lrDesign_Inventory || ratingType == pgsTypes::lrDesign_Operating ? 0 : nVehicles-1);
   for (VehicleIndexType vehicleIdx = firstVehicleIdx; vehicleIdx <= lastVehicleIdx; vehicleIdx++)
   {
      // build a list of artifacts to be reported
      std::vector<const pgsRatingArtifact*> RatingArtifacts;
      for (const auto& girderKey : girderKeys)
      {
         const pgsRatingArtifact* pRatingArtifact = pArtifact->GetRatingArtifact(girderKey, ratingType,
            (ratingType == pgsTypes::lrDesign_Inventory || ratingType == pgsTypes::lrDesign_Operating) ? INVALID_INDEX : vehicleIdx);

         if (pRatingArtifact)
         {
            RatingArtifacts.push_back(pRatingArtifact);
         }
      }

      if (!RatingArtifacts.empty())
      {
         std::_tstring strVehicleName = pProductLoads->GetLiveLoadName(llType, (ratingType == pgsTypes::lrDesign_Inventory || ratingType == pgsTypes::lrDesign_Operating) ? INVALID_INDEX : vehicleIdx);

         pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
         *pChapter << pPara;
         *pPara << strVehicleName << rptNewLine;

         MomentRatingDetails(pChapter, pBroker, true, RatingArtifacts, bSplicedGirder);

         if (bNegMoments)
         {
            MomentRatingDetails(pChapter, pBroker, false, RatingArtifacts, bSplicedGirder);
         }

         if (pRatingSpec->RateForShear(ratingType))
         {
            ShearRatingDetails(pChapter, pBroker, RatingArtifacts, bSplicedGirder);
         }

         if (pRatingSpec->RateForStress(ratingType))
         {
            StressRatingDetails(pChapter, pBroker, RatingArtifacts, bSplicedGirder);
         }

         if (pRatingSpec->CheckYieldStress(ratingType))
         {
            ReinforcementYieldingDetails(pChapter, pBroker, true, RatingArtifacts, bSplicedGirder);

            if (bNegMoments)
            {
               ReinforcementYieldingDetails(pChapter, pBroker, false, RatingArtifacts, bSplicedGirder);
            }
         }

         bool bLoadPost(false);
         for (auto pArtifact : RatingArtifacts)
         {
            if (pArtifact->IsLoadPostingRequired())
            {
               bLoadPost = true;
               break;
            }
         }

         if (bLoadPost)
         {
            LoadPostingDetails(pChapter, pBroker, RatingArtifacts, girderKeys);
         }
      }
   }
}

void CLoadRatingDetailsChapterBuilder::MomentRatingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,bool bPositiveMoment,const std::vector<const pgsRatingArtifact*>& RatingArtifacts,bool bSplicedGirder) const
{
   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;

   if (bPositiveMoment)
   {
      *pPara << _T("Rating for Positive Moment") << rptNewLine;
   }
   else
   {
      *pPara << _T("Rating for Negative Moment") << rptNewLine;
   }

   if (bSplicedGirder)
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("MomentRatingEquationPT.png")) << rptNewLine;
   }
   else
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("MomentRatingEquation.png")) << rptNewLine;
   }

   if (WBFL::LRFD::BDSManager::Edition::SixthEdition2012 <= WBFL::LRFD::BDSManager::GetEdition())
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("MomentRating_K_Equation_2012.png")) << rptNewLine;
   }
   else
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("MomentRating_K_Equation.png")) << rptNewLine;
   }

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
   GET_IFACE2(pBroker,ILiveLoadDistributionFactors,pDistFact);

   INIT_UV_PROTOTYPE( rptPointOfInterest, location, pDisplayUnits->GetSpanLengthUnit(),   false );
   location.IncludeSpanAndGirder(true);

   INIT_UV_PROTOTYPE( rptMomentUnitValue, moment,   pDisplayUnits->GetMomentUnit(),       false );

   INIT_SCALAR_PROTOTYPE(rptRcScalar, scalar, pDisplayUnits->GetScalarFormat());

   ColumnIndexType nColumns = 14;
   if ( bSplicedGirder )
   {
      nColumns += 8;
   }

   rptRcTable* table;
   ColumnIndexType col = 0;
   RowIndexType row = 0;
   rptCapacityToDemand rating_factor;
   bool bFirst = true;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      // Use entire table if a girderline. or break into separate tables
      if (bFirst || !m_bIsSingleGirderLine)
      {
         col = 0;
         table = rptStyleManager::CreateDefaultTable(nColumns);

         table->SetColumnStyle(0, rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
         table->SetStripeRowColumnStyle(0, rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

         *pPara << table << rptNewLine;

         pPara = new rptParagraph(rptStyleManager::GetFootnoteStyle());
         *pChapter << pPara;
         *pPara << LIVELOAD_PER_GIRDER << rptNewLine;

         (*table)(0, col++) << COLHDR(RPT_LFT_SUPPORT_LOCATION, rptLengthUnitTag, pDisplayUnits->GetSpanLengthUnit());
         (*table)(0, col++) << Sub2(symbol(phi), _T("c"));
         (*table)(0, col++) << Sub2(symbol(phi), _T("s"));
         (*table)(0, col++) << Sub2(symbol(phi), _T("n"));
         (*table)(0, col++) << _T("K");
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("n")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DC"));
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("DC")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DW"));
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("DW")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         if (bSplicedGirder)
         {
            (*table)(0, col++) << Sub2(symbol(gamma), _T("CR"));
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("CR")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("SR"));
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("SR")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("RE"));
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("RE")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("PS"));
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("PS")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         }
         (*table)(0, col++) << Sub2(symbol(gamma), _T("LL"));
         (*table)(0, col++) << _T("gM");
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("LL+IM")) << _T(" (*)"), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << _T("RF");

         row = table->GetNumberOfHeaderRows();
      }

      const pgsMomentRatingArtifact* pControllingRating;
      pRatingArtifact->GetMomentRatingFactorEx(bPositiveMoment, &pControllingRating);
      pgsPointOfInterest controllingPoi = pControllingRating->GetPointOfInterest();

      const pgsRatingArtifact::MomentRatings& artifacts = pRatingArtifact->GetMomentRatings(bPositiveMoment);

      pgsRatingArtifact::MomentRatings::const_iterator iter(artifacts.begin());
      pgsRatingArtifact::MomentRatings::const_iterator end(artifacts.end());
      for (; iter != end; iter++)
      {
         col = 0;
         const pgsPointOfInterest& poi = iter->first;
         const pgsMomentRatingArtifact& artifact = iter->second;
         Float64 RF = artifact.GetRatingFactor();
         if (1.0 <= RF && !ReportAtThisPoi(poi, controllingPoi))
         {
            continue;
         }


         Float64 pM, nM, V;
         pgsTypes::LoadRatingType ratingType = artifact.GetLoadRatingType();
         pgsTypes::LimitState limit_state = GetLimitState(ratingType);
         pDistFact->GetDistributionFactors(poi, limit_state, &pM, &nM, &V);

         (*table)(row, col++) << location.SetValue(POI_SPAN, poi);
         (*table)(row, col++) << scalar.SetValue(artifact.GetConditionFactor());
         (*table)(row, col++) << scalar.SetValue(artifact.GetSystemFactor());
         (*table)(row, col++) << scalar.SetValue(artifact.GetCapacityReductionFactor());
         (*table)(row, col++) << scalar.SetValue(artifact.GetMinimumReinforcementFactor());
         (*table)(row, col++) << moment.SetValue(artifact.GetNominalMomentCapacity());
         (*table)(row, col++) << scalar.SetValue(artifact.GetDeadLoadFactor());
         (*table)(row, col++) << moment.SetValue(artifact.GetDeadLoadMoment());
         (*table)(row, col++) << scalar.SetValue(artifact.GetWearingSurfaceFactor());
         (*table)(row, col++) << moment.SetValue(artifact.GetWearingSurfaceMoment());
         if (bSplicedGirder)
         {
            (*table)(row, col++) << scalar.SetValue(artifact.GetCreepFactor());
            (*table)(row, col++) << moment.SetValue(artifact.GetCreepMoment());
            (*table)(row, col++) << scalar.SetValue(artifact.GetShrinkageFactor());
            (*table)(row, col++) << moment.SetValue(artifact.GetShrinkageMoment());
            (*table)(row, col++) << scalar.SetValue(artifact.GetRelaxationFactor());
            (*table)(row, col++) << moment.SetValue(artifact.GetRelaxationMoment());
            (*table)(row, col++) << scalar.SetValue(artifact.GetSecondaryEffectsFactor());
            (*table)(row, col++) << moment.SetValue(artifact.GetSecondaryEffectsMoment());
         }
         (*table)(row, col++) << scalar.SetValue(artifact.GetLiveLoadFactor());
         (*table)(row, col++) << scalar.SetValue(bPositiveMoment ? pM : nM);
         (*table)(row, col++) << moment.SetValue(artifact.GetLiveLoadMoment());

         if (RF < 1)
         {
            (*table)(row, col++) << RF_FAIL(rating_factor, RF);
         }
         else
         {
            (*table)(row, col++) << RF_PASS(rating_factor, RF);
         }

         row++;
      }

      bFirst = false;
   }
}

void CLoadRatingDetailsChapterBuilder::ShearRatingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<const pgsRatingArtifact*>& RatingArtifacts,bool bSplicedGirder) const
{
   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;

   *pPara << _T("Rating for Shear") << rptNewLine;

   if (bSplicedGirder)
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("ShearRatingEquationPT.png")) << rptNewLine;
   }
   else
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("ShearRatingEquation.png")) << rptNewLine;
   }

   ColumnIndexType nColumns = 13;
   if ( bSplicedGirder )
   {
      nColumns += 8;
   }

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
   GET_IFACE2(pBroker,ILiveLoadDistributionFactors,pDistFact);

   INIT_UV_PROTOTYPE( rptPointOfInterest, location, pDisplayUnits->GetSpanLengthUnit(),   false );
   location.IncludeSpanAndGirder(true);
   INIT_UV_PROTOTYPE( rptForceUnitValue,  shear,    pDisplayUnits->GetShearUnit(),        false );
   INIT_SCALAR_PROTOTYPE(rptRcScalar, scalar, pDisplayUnits->GetScalarFormat());

   rptCapacityToDemand rating_factor;
   ColumnIndexType col = 0;
   RowIndexType row = 0;
   rptRcTable* table;
   bool bFirst = true;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      // Use entire table if a girderline. or break into separate tables
      if (bFirst || !m_bIsSingleGirderLine)
      {
         col = 0;
         table = rptStyleManager::CreateDefaultTable(nColumns);

         table->SetColumnStyle(0, rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
         table->SetStripeRowColumnStyle(0, rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

         *pPara << table << rptNewLine;
         pPara = new rptParagraph(rptStyleManager::GetFootnoteStyle());
         *pChapter << pPara;
         *pPara << LIVELOAD_PER_GIRDER << rptNewLine;

         (*table)(0, col++) << COLHDR(RPT_LFT_SUPPORT_LOCATION, rptLengthUnitTag, pDisplayUnits->GetSpanLengthUnit());
         (*table)(0, col++) << Sub2(symbol(phi), _T("c"));
         (*table)(0, col++) << Sub2(symbol(phi), _T("s"));
         (*table)(0, col++) << Sub2(symbol(phi), _T("n"));
         (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("n")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DC"));
         (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("DC")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DW"));
         (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("DW")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         if (bSplicedGirder)
         {
            (*table)(0, col++) << Sub2(symbol(gamma), _T("CR"));
            (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("CR")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("SH"));
            (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("SH")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("RE"));
            (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("RE")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("PS"));
            (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("PS")), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         }
         (*table)(0, col++) << Sub2(symbol(gamma), _T("LL"));
         (*table)(0, col++) << _T("gV");
         (*table)(0, col++) << COLHDR(Sub2(_T("V"), _T("LL+IM")) << _T(" (*)"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*table)(0, col++) << _T("RF");

         row = table->GetNumberOfHeaderRows();
      }

      const pgsShearRatingArtifact* pControllingRating;
      pRatingArtifact->GetShearRatingFactorEx(&pControllingRating);
      pgsPointOfInterest controllingPoi = pControllingRating->GetPointOfInterest();

      const pgsRatingArtifact::ShearRatings& artifacts = pRatingArtifact->GetShearRatings();

      pgsRatingArtifact::ShearRatings::const_iterator iter(artifacts.begin());
      pgsRatingArtifact::ShearRatings::const_iterator end(artifacts.end());
      for (; iter != end; iter++)
      {
         col = 0;
         const pgsPointOfInterest& poi = iter->first;
         const pgsShearRatingArtifact& artifact = iter->second;
         Float64 RF = artifact.GetRatingFactor();
         if (!poi.HasAttribute(POI_CRITSECTSHEAR1) && !poi.HasAttribute(POI_CRITSECTSHEAR2) && 1.0 <= RF && !ReportAtThisPoi(poi, controllingPoi))
         {
            continue;
         }


         Float64 gpM, gnM, gV;
         pgsTypes::LoadRatingType ratingType = artifact.GetLoadRatingType();
         pgsTypes::LimitState limit_state = GetLimitState(ratingType);
         pDistFact->GetDistributionFactors(poi, limit_state, &gpM, &gnM, &gV);

         (*table)(row, col++) << location.SetValue(POI_SPAN, poi);
         (*table)(row, col++) << scalar.SetValue(artifact.GetConditionFactor());
         (*table)(row, col++) << scalar.SetValue(artifact.GetSystemFactor());
         (*table)(row, col++) << scalar.SetValue(artifact.GetCapacityReductionFactor());
         (*table)(row, col++) << shear.SetValue(artifact.GetNominalShearCapacity());
         (*table)(row, col++) << scalar.SetValue(artifact.GetDeadLoadFactor());
         (*table)(row, col++) << shear.SetValue(artifact.GetDeadLoadShear());
         (*table)(row, col++) << scalar.SetValue(artifact.GetWearingSurfaceFactor());
         (*table)(row, col++) << shear.SetValue(artifact.GetWearingSurfaceShear());
         if (bSplicedGirder)
         {
            (*table)(row, col++) << scalar.SetValue(artifact.GetCreepFactor());
            (*table)(row, col++) << shear.SetValue(artifact.GetCreepShear());
            (*table)(row, col++) << scalar.SetValue(artifact.GetShrinkageFactor());
            (*table)(row, col++) << shear.SetValue(artifact.GetShrinkageShear());
            (*table)(row, col++) << scalar.SetValue(artifact.GetRelaxationFactor());
            (*table)(row, col++) << shear.SetValue(artifact.GetRelaxationShear());
            (*table)(row, col++) << scalar.SetValue(artifact.GetSecondaryEffectsFactor());
            (*table)(row, col++) << shear.SetValue(artifact.GetSecondaryEffectsShear());
         }
         (*table)(row, col++) << scalar.SetValue(artifact.GetLiveLoadFactor());
         (*table)(row, col++) << scalar.SetValue(gV);
         (*table)(row, col++) << shear.SetValue(artifact.GetLiveLoadShear());

         if (RF < 1)
         {
            (*table)(row, col++) << RF_FAIL(rating_factor, RF);
         }
         else
         {
            (*table)(row, col++) << RF_PASS(rating_factor, RF);
         }

         row++;
      }

      bFirst = false;
   }
   bool hasIteratedRatings = false;
   for (const auto* rating : RatingArtifacts)
      for (const auto& entry : rating->GetShearRatings())
         hasIteratedRatings = hasIteratedRatings || entry.second.HasIteratedRatingFactors();
   if (hasIteratedRatings)
   {
      rptParagraph* explanation = new rptParagraph;
      *pChapter << explanation;
      *explanation << _T("MBE 4 shear ratings use concurrent forces. Resistance is evaluated at scaled truck loads. ")
         << _T("The RF in the shear table is the smaller of the vertical and longitudinal reinforcement ratings below.") << rptNewLine;
      rptRcTable* detail = rptStyleManager::CreateDefaultTable(7, _T("MBE 4 shear rating components"));
      *explanation << detail;
      (*detail)(0,0) << _T("Location");
      (*detail)(0,1) << _T("Limit state");
      (*detail)(0,2) << _T("Vertical vehicle");
      (*detail)(0,3) << _T("Longitudinal vehicle");
      (*detail)(0,4) << _T("Vertical RF");
      (*detail)(0,5) << _T("Longitudinal RF");
      (*detail)(0,6) << _T("Controlling RF");
      RowIndexType r = detail->GetNumberOfHeaderRows();
      for (auto rating : RatingArtifacts)
         for (const auto& entry : rating->GetShearRatings())
         {
            const auto& artifact = entry.second;
            if (!artifact.HasIteratedRatingFactors()) continue;
            (*detail)(r,0) << location.SetValue(POI_SPAN, entry.first);
            (*detail)(r,1) << GetLimitStateString(GetStrengthLimitStateType(artifact.GetLoadRatingType()));
            (*detail)(r,2) << artifact.GetVerticalVehicleName();
            (*detail)(r,3) << artifact.GetLongitudinalVehicleName();
            (*detail)(r,4) << rating_factor.SetValue(artifact.GetVerticalRatingFactor());
            (*detail)(r,5) << rating_factor.SetValue(artifact.GetLongitudinalRatingFactor());
            (*detail)(r,6) << rating_factor.SetValue(artifact.GetRatingFactor());
            ++r;
         }

      INIT_UV_PROTOTYPE(rptMomentUnitValue, concurrentMoment, pDisplayUnits->GetMomentUnit(), false);
      using ForceEffects = pgsShearRatingArtifact::RatingForceEffects;
      using LoadDetails = pgsShearRatingArtifact::RatingLoadDetails;
      struct LoadDetailRow
      {
         const pgsPointOfInterest* Poi;
         const pgsShearRatingArtifact* Artifact;
      };
      std::vector<LoadDetailRow> loadRows;
      bool hasTimeStep = false;
      for (const auto* rating : RatingArtifacts)
      {
         const pgsShearRatingArtifact* controlling = nullptr;
         rating->GetShearRatingFactorEx(&controlling);
         if (!controlling) continue;
         for (const auto& entry : rating->GetShearRatings())
         {
            const auto& artifact = entry.second;
            const auto& poi = entry.first;
            if (!artifact.HasIteratedRatingFactors()) continue;
            if (!poi.HasAttribute(POI_CRITSECTSHEAR1) && !poi.HasAttribute(POI_CRITSECTSHEAR2) &&
                1.0 <= artifact.GetRatingFactor() && !ReportAtThisPoi(poi, controlling->GetPointOfInterest())) continue;
            if (!artifact.GetVerticalLoadDetails().Available && !artifact.GetLongitudinalLoadDetails().Available) continue;
            loadRows.push_back({ &poi, &artifact });
            hasTimeStep = hasTimeStep || artifact.GetVerticalLoadDetails().TimeStep ||
               artifact.GetLongitudinalLoadDetails().TimeStep;
         }
      }
      if (!loadRows.empty())
      {
         rptParagraph* body = new rptParagraph;
         *pChapter << body;
         *body << _T("Load-component forces below are signed, unfactored effects per girder. Vehicle LL+IM includes ")
            << _T("the applicable lane load, dynamic allowance and distribution factors. PL denotes independently ")
            << _T("loaded pedestrians. CR, SH, RE and PS denote creep, shrinkage, relaxation and secondary prestress. ")
            << _T("Apply each listed load factor once. Permanent effects remain fixed; the RF multiplier additionally ")
            << _T("scales vehicle and included pedestrian effects. Factored totals are shown at RF = 1 and the solved ")
            << _T("component RF. Components with no failing sample through the search limit show RF = 1 totals only. Resistance checks apply their own ")
            << _T("sign and magnitude rules.") << rptNewLine;

         rptRcTable* factorTable = rptStyleManager::CreateDefaultTable(hasTimeStep ? 9 : 5,
            _T("MBE 4 shear rating load factors"));
         *body << factorTable << rptNewLine;
         (*factorTable)(0,0) << _T("Factor set");
         (*factorTable)(0,1) << _T("Limit state");
         const LPCTSTR factorNames[] = { _T("DC"), _T("DW"), _T("CR"), _T("SH"), _T("RE"), _T("PS") };
         const int permanentCount = hasTimeStep ? 6 : 2;
         for (int c = 0; c < permanentCount; ++c)
            (*factorTable)(0,c + 2) << Sub2(symbol(gamma), factorNames[c]);
         (*factorTable)(0,permanentCount + 2) << Sub2(symbol(gamma), _T("LL / PL"));
         struct FactorSet
         {
            pgsTypes::LimitState LimitState;
            bool TimeStep;
            std::array<Float64, 6> Factors;
            Float64 LiveLoadFactor;
         };
         std::vector<FactorSet> factorSets;
         auto getFactorSet = [&](pgsTypes::LoadRatingType ratingType, const LoadDetails& loads) {
            auto limitState = GetStrengthLimitStateType(ratingType);
            for (size_t i = 0; i < factorSets.size(); ++i)
            {
               const auto& set = factorSets[i];
               if (set.LimitState == limitState && set.TimeStep == loads.TimeStep &&
                   set.Factors == loads.Factors && set.LiveLoadFactor == loads.LiveLoadFactor)
                  return i + 1;
            }
            const size_t id = factorSets.size() + 1;
            factorSets.push_back({ limitState, loads.TimeStep, loads.Factors, loads.LiveLoadFactor });
            const RowIndexType row = factorTable->GetNumberOfHeaderRows() + factorSets.size() - 1;
            (*factorTable)(row,0) << id;
            (*factorTable)(row,1) << GetLimitStateString(limitState);
            for (int c = 0; c < permanentCount; ++c)
            {
               if (c < 2 || loads.TimeStep) (*factorTable)(row,c + 2) << scalar.SetValue(loads.Factors[c]);
               else (*factorTable)(row,c + 2) << _T("--");
            }
            (*factorTable)(row,permanentCount + 2) << scalar.SetValue(loads.LiveLoadFactor);
            return id;
         };

         for (bool longitudinal : { false, true })
         {
            rptRcTable* loadsTable = nullptr;
            RowIndexType row = 0;
            for (const auto& entry : loadRows)
            {
               const auto& artifact = *entry.Artifact;
               const auto& loads = longitudinal ? artifact.GetLongitudinalLoadDetails() : artifact.GetVerticalLoadDetails();
               if (!loads.Available) continue;
               if (!loadsTable)
               {
                  loadsTable = rptStyleManager::CreateDefaultTable(9, longitudinal ?
                     _T("MBE 4 longitudinal reinforcement load details") : _T("MBE 4 vertical shear load details"));
                  *body << loadsTable << rptNewLine;
                  (*loadsTable)(0,0) << _T("Location");
                  (*loadsTable)(0,1) << _T("Vehicle");
                  (*loadsTable)(0,2) << _T("Analysis / face");
                  (*loadsTable)(0,3) << _T("Factor set");
                  (*loadsTable)(0,4) << _T("Load component / factored total");
                  (*loadsTable)(0,5) << _T("Live-load RF multiplier");
                  (*loadsTable)(0,6) << COLHDR(_T("M"), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
                  (*loadsTable)(0,7) << COLHDR(_T("V"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
                  (*loadsTable)(0,8) << COLHDR(_T("N"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
                  row = loadsTable->GetNumberOfHeaderRows();
               }
               (*loadsTable)(row,0) << location.SetValue(POI_SPAN, *entry.Poi);
               (*loadsTable)(row,1) << (longitudinal ? artifact.GetLongitudinalVehicleName() : artifact.GetVerticalVehicleName());
               (*loadsTable)(row,2) << (loads.Continuous ? _T("Continuous") : _T("Simple"))
                  << rptNewLine << (loads.RightFace ? _T("Right face") : _T("Left face"));
               (*loadsTable)(row,3) << getFactorSet(artifact.GetLoadRatingType(), loads);
               auto addEffects = [&](LPCTSTR name, const ForceEffects& f, bool scaled, Float64 multiplier = 1.0) {
                  (*loadsTable)(row,4) << name;
                  if (scaled) (*loadsTable)(row,5) << rating_factor.SetValue(multiplier);
                  else (*loadsTable)(row,5) << _T("--");
                  (*loadsTable)(row,6) << concurrentMoment.SetValue(f.Moment);
                  (*loadsTable)(row,7) << shear.SetValue(f.Shear);
                  (*loadsTable)(row,8) << shear.SetValue(f.Axial);
                  ++row;
               };
               ForceEffects permanent;
               for (int c = 0; c < (loads.TimeStep ? 6 : 2); ++c)
               {
                  addEffects(factorNames[c], loads.Permanent[c], false);
                  permanent.Moment += loads.Factors[c] * loads.Permanent[c].Moment;
                  permanent.Shear += loads.Factors[c] * loads.Permanent[c].Shear;
                  permanent.Axial += loads.Factors[c] * loads.Permanent[c].Axial;
               }
               addEffects(_T("Vehicle LL+IM"), loads.Vehicle, false);
               if (loads.IncludePedestrian) addEffects(_T("PL"), loads.Pedestrian, false);
               addEffects(_T("Factored permanent total"), permanent, false);
               auto addTotals = [&](Float64 multiplier) {
                  ForceEffects live;
                  live.Moment = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Moment + loads.Pedestrian.Moment);
                  live.Shear = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Shear + loads.Pedestrian.Shear);
                  live.Axial = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Axial + loads.Pedestrian.Axial);
                  addEffects(_T("Factored live-load total"), live, true, multiplier);
                  const ForceEffects total{ permanent.Moment + live.Moment, permanent.Shear + live.Shear,
                     permanent.Axial + live.Axial };
                  addEffects(_T("Factored permanent + live total"), total, true, multiplier);
               };
               addTotals(1.0);
               const Float64 rf = longitudinal ? artifact.GetLongitudinalRatingFactor() : artifact.GetVerticalRatingFactor();
               if (rf != DBL_MAX && rf != 1.0) addTotals(rf);
            }
         }

         *body << _T("Final checks below use each component's own RF and governing vehicle, analysis and face ")
            << _T("identified in the load tables. Resistance and demand are factored forces; reserve is resistance ")
            << _T("minus demand. The resistance modifier is max(0.85, condition factor times shear system factor). ")
            << _T("Phi V, M and N are the shear, moment and axial resistance factors used in the check. ")
            << _T("Vs for the longitudinal check is limited to Vu / Phi V. ")
            << _T("A converged solution retains the passing side of a passing/failing RF bracket; its force reserve ")
            << _T("need not be zero at a force reversal. A governing-bound stop is screening, not convergence. ")
            << _T("No failing sample through RF = 1e6 does not prove unlimited capacity. ")
            << _T("Individual trials are omitted from this report.") << rptNewLine;

         rptRcTable* finalTable = rptStyleManager::CreateDefaultTable(8, _T("MBE 4 final shear rating checks"));
         rptRcTable* parameterTable = rptStyleManager::CreateDefaultTable(9, _T("MBE 4 final shear resistance parameters"));
         rptRcTable* solverTable = rptStyleManager::CreateDefaultTable(8, _T("MBE 4 shear RF solution verification"));
         *body << finalTable << rptNewLine << parameterTable << rptNewLine << solverTable << rptNewLine;
         (*finalTable)(0,0) << _T("Location");
         (*finalTable)(0,1) << _T("Check / tension side");
         (*finalTable)(0,2) << _T("RF");
         (*finalTable)(0,3) << COLHDR(_T("Resistance"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*finalTable)(0,4) << COLHDR(_T("Demand"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*finalTable)(0,5) << COLHDR(_T("Reserve"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*finalTable)(0,6) << symbol(beta);
         (*finalTable)(0,7) << COLHDR(symbol(theta), rptAngleUnitTag, pDisplayUnits->GetAngleUnit());
         const LPCTSTR parameterNames[] = { _T("Location"), _T("Check"), _T("Resistance modifier"),
            _T("Phi V"), _T("Phi M"), _T("Phi N") };
         for (int c = 0; c < 6; ++c) (*parameterTable)(0,c) << parameterNames[c];
         (*parameterTable)(0,6) << COLHDR(_T("dv"), rptLengthUnitTag, pDisplayUnits->GetSpanLengthUnit());
         (*parameterTable)(0,7) << COLHDR(_T("Vs"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*parameterTable)(0,8) << COLHDR(_T("Vp"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         const LPCTSTR solverNames[] = { _T("Location"), _T("Check"), _T("Termination"), _T("Evaluations"),
            _T("Lower RF (passing)"), _T("Upper RF (failing)"), _T("Bracket width"), _T("RF tolerance") };
         for (int c = 0; c < 8; ++c) (*solverTable)(0,c) << solverNames[c];
         INIT_UV_PROTOTYPE(rptAngleUnitValue, finalAngle, pDisplayUnits->GetAngleUnit(), false);
         INIT_UV_PROTOTYPE(rptLengthUnitValue, finalLength, pDisplayUnits->GetSpanLengthUnit(), false);
         auto precise = [](Float64 value) {
            std::_tostringstream out;
            out << std::scientific << std::setprecision(10) << value;
            return out.str();
         };
         using Termination = WBFL::LRFD::RatingSolver::Termination;
         auto terminationName = [](Termination status) -> LPCTSTR {
            switch (status)
            {
            case Termination::Converged: return _T("Converged (RF tolerance)");
            case Termination::PermanentLoadFailure: return _T("Permanent loads fail");
            case Termination::GoverningBound: return _T("Governing-bound screening");
            case Termination::SearchLimit: return _T("No failing sample through RF = 1e6");
            case Termination::IterationLimit: return _T("Iteration limit reached");
            default: return _T("Not evaluated");
            }
         };
         RowIndexType solutionRow = finalTable->GetNumberOfHeaderRows();
         for (const auto& entry : loadRows)
         {
            const auto& artifact = *entry.Artifact;
            for (bool longitudinal : { false, true })
            {
               const auto& solution = longitudinal ? artifact.GetLongitudinalSolution() : artifact.GetVerticalSolution();
               if (!solution.Available) continue;
               const auto& solved = solution.Solver;
               LPCTSTR check = longitudinal ? _T("Longitudinal") : _T("Vertical");
               (*finalTable)(solutionRow,0) << location.SetValue(POI_SPAN, *entry.Poi);
               (*parameterTable)(solutionRow,0) << location.SetValue(POI_SPAN, *entry.Poi);
               (*solverTable)(solutionRow,0) << location.SetValue(POI_SPAN, *entry.Poi);
               (*finalTable)(solutionRow,1) << check;
               (*parameterTable)(solutionRow,1) << check;
               (*solverTable)(solutionRow,1) << check;
               (*finalTable)(solutionRow,2) << rating_factor.SetValue(solved.RatingFactor);
               const bool hasFinalState = solved.RatingFactor != DBL_MAX && solution.Valid;
               if (hasFinalState)
               {
                  (*finalTable)(solutionRow,1) << rptNewLine << (solution.TensionBottom ? _T("Bottom") : _T("Top"));
                  if (solution.Applicable)
                  {
                     (*finalTable)(solutionRow,3) << shear.SetValue(solution.Resistance);
                     (*finalTable)(solutionRow,4) << shear.SetValue(solution.Demand);
                     (*finalTable)(solutionRow,5) << shear.SetValue(solution.Reserve);
                  }
                  else for (int c = 3; c < 6; ++c) (*finalTable)(solutionRow,c) << _T("N/A");
                  (*finalTable)(solutionRow,6) << scalar.SetValue(solution.Beta);
                  (*finalTable)(solutionRow,7) << finalAngle.SetValue(solution.Theta);
                  (*parameterTable)(solutionRow,2) << scalar.SetValue(solution.Modifier);
                  (*parameterTable)(solutionRow,3) << scalar.SetValue(solution.PhiV);
                  if (longitudinal)
                  {
                     (*parameterTable)(solutionRow,4) << scalar.SetValue(solution.PhiM);
                     (*parameterTable)(solutionRow,5) << scalar.SetValue(solution.PhiN);
                  }
                  else for (int c = 4; c < 6; ++c) (*parameterTable)(solutionRow,c) << _T("--");
                  (*parameterTable)(solutionRow,6) << finalLength.SetValue(solution.Dv);
                  (*parameterTable)(solutionRow,7) << shear.SetValue(solution.Vs);
                  (*parameterTable)(solutionRow,8) << shear.SetValue(solution.Vp);
               }
               else
               {
                  for (int c = 3; c < 8; ++c) (*finalTable)(solutionRow,c) << _T("--");
                  for (int c = 2; c < 9; ++c) (*parameterTable)(solutionRow,c) << _T("--");
               }
               if (solved.RatingFactor != DBL_MAX && !solution.Valid)
                  (*solverTable)(solutionRow,2) << _T("Shear parameters out of range at returned RF");
               else if (!solution.Applicable)
                  (*solverTable)(solutionRow,2) << _T("Longitudinal check not applicable");
               else (*solverTable)(solutionRow,2) << terminationName(solved.Status);
               (*solverTable)(solutionRow,3) << solved.Evaluations;
               if (solved.HasBracket)
               {
                  (*solverTable)(solutionRow,4) << precise(solved.Lower);
                  (*solverTable)(solutionRow,5) << precise(solved.Upper);
                  (*solverTable)(solutionRow,6) << precise(solved.Upper - solved.Lower);
                  (*solverTable)(solutionRow,7) << precise(solved.Tolerance);
               }
               else for (int c = 4; c < 8; ++c) (*solverTable)(solutionRow,c) << _T("--");
               ++solutionRow;
            }
         }
      }
   }
}

void CLoadRatingDetailsChapterBuilder::StressRatingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<const pgsRatingArtifact*>& RatingArtifacts,bool bSplicedGirder) const
{
   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;

   *pPara << _T("Rating for Stress") << rptNewLine;

   if (bSplicedGirder)
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("StressRatingEquationPT.png")) << rptNewLine;
   }
   else
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("StressRatingEquation.png")) << rptNewLine;
   }

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
   GET_IFACE2(pBroker,ILiveLoadDistributionFactors,pDistFact);

   INIT_UV_PROTOTYPE( rptPointOfInterest, location, pDisplayUnits->GetSpanLengthUnit(),   false );
   location.IncludeSpanAndGirder(true);
   INIT_UV_PROTOTYPE( rptStressUnitValue,  stress,    pDisplayUnits->GetStressUnit(),        false );
   INIT_SCALAR_PROTOTYPE(rptRcScalar, scalar, pDisplayUnits->GetScalarFormat());

   ColumnIndexType nColumns = 13;
   if (bSplicedGirder)
   {
      nColumns += 9;
   }

   rptCapacityToDemand rating_factor;
   ColumnIndexType col = 0;
   RowIndexType row = 0;
   rptRcTable* table;
   bool bFirst = true;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      // Use entire table if a girderline. or break into separate tables
      if (bFirst || !m_bIsSingleGirderLine)
      {
         col = 0;
         table = rptStyleManager::CreateDefaultTable(nColumns);

         table->SetColumnStyle(0, rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
         table->SetStripeRowColumnStyle(0, rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

         table->SetColumnStyle(1, rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
         table->SetStripeRowColumnStyle(1, rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

         *pPara << table << rptNewLine;
         pPara = new rptParagraph(rptStyleManager::GetFootnoteStyle());
         *pChapter << pPara;
         *pPara << LIVELOAD_PER_GIRDER << rptNewLine;

         (*table)(0, col++) << COLHDR(RPT_LFT_SUPPORT_LOCATION, rptLengthUnitTag, pDisplayUnits->GetSpanLengthUnit());
         (*table)(0, col++) << _T("Location");
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("limit")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("ps")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         if (bSplicedGirder)
         {
            (*table)(0, col++) << COLHDR(RPT_STRESS(_T("pt")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         }
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("R")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DC"));
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("DC")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << Sub2(symbol(gamma), _T("DW"));
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("DW")), rptStressUnitTag, pDisplayUnits->GetStressUnit());

         if (bSplicedGirder)
         {
            (*table)(0, col++) << Sub2(symbol(gamma), _T("CR"));
            (*table)(0, col++) << COLHDR(RPT_STRESS(_T("CR")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("SH"));
            (*table)(0, col++) << COLHDR(RPT_STRESS(_T("SH")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("RE"));
            (*table)(0, col++) << COLHDR(RPT_STRESS(_T("RE")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
            (*table)(0, col++) << Sub2(symbol(gamma), _T("PS"));
            (*table)(0, col++) << COLHDR(RPT_STRESS(_T("PS")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         }

         (*table)(0, col++) << Sub2(symbol(gamma), _T("LL"));
         (*table)(0, col++) << _T("gM");
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("LL+IM")) << _T(" (*)"), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << _T("RF");

         row = table->GetNumberOfHeaderRows();
      }

      const pgsStressRatingArtifact* pControllingRating;
      pRatingArtifact->GetStressRatingFactorEx(&pControllingRating);
      pgsPointOfInterest controllingPoi = pControllingRating->GetPointOfInterest();

      const pgsRatingArtifact::StressRatings& artifacts = pRatingArtifact->GetStressRatings();

      LPCTSTR stressLocation[] = { _T("Bottom Girder"),_T("Top Girder"),_T("Bottom Deck"),_T("Top Deck") };

      pgsRatingArtifact::StressRatings::const_iterator iter(artifacts.begin());
      pgsRatingArtifact::StressRatings::const_iterator end(artifacts.end());
      for (; iter != end; iter++)
      {
         col = 0;
         const pgsPointOfInterest& poi = iter->first;
         const pgsStressRatingArtifact& artifact = iter->second;
         Float64 RF = artifact.GetRatingFactor();

         if (1.0 <= RF && !ReportAtThisPoi(poi, controllingPoi))
         {
            continue;
         }

         Float64 pM, nM, V;
         pgsTypes::LoadRatingType ratingType = artifact.GetLoadRatingType();
         pgsTypes::LimitState limit_state = GetLimitState(ratingType);
         pDistFact->GetDistributionFactors(poi, limit_state, &pM, &nM, &V);

         (*table)(row, col++) << location.SetValue(POI_SPAN, poi);
         (*table)(row, col++) << stressLocation[artifact.GetStressLocation()];
         (*table)(row, col++) << stress.SetValue(artifact.GetAllowableStress());
         (*table)(row, col++) << stress.SetValue(artifact.GetPrestressStress());
         if (bSplicedGirder)
         {
            (*table)(row, col++) << stress.SetValue(artifact.GetPostTensionStress());
         }
         (*table)(row, col++) << stress.SetValue(artifact.GetResistance());
         (*table)(row, col++) << scalar.SetValue(artifact.GetDeadLoadFactor());
         (*table)(row, col++) << stress.SetValue(artifact.GetDeadLoadStress());
         (*table)(row, col++) << scalar.SetValue(artifact.GetWearingSurfaceFactor());
         (*table)(row, col++) << stress.SetValue(artifact.GetWearingSurfaceStress());
         if (bSplicedGirder)
         {
            (*table)(row, col++) << scalar.SetValue(artifact.GetCreepFactor());
            (*table)(row, col++) << stress.SetValue(artifact.GetCreepStress());
            (*table)(row, col++) << scalar.SetValue(artifact.GetShrinkageFactor());
            (*table)(row, col++) << stress.SetValue(artifact.GetShrinkageStress());
            (*table)(row, col++) << scalar.SetValue(artifact.GetRelaxationFactor());
            (*table)(row, col++) << stress.SetValue(artifact.GetRelaxationStress());
            (*table)(row, col++) << scalar.SetValue(artifact.GetSecondaryEffectsFactor());
            (*table)(row, col++) << stress.SetValue(artifact.GetSecondaryEffectsStress());
         }
         (*table)(row, col++) << scalar.SetValue(artifact.GetLiveLoadFactor());
         (*table)(row, col++) << scalar.SetValue(pM);
         (*table)(row, col++) << stress.SetValue(artifact.GetLiveLoadStress());

         if (RF < 1)
         {
            (*table)(row, col++) << RF_FAIL(rating_factor, RF);
         }
         else
         {
            (*table)(row, col++) << RF_PASS(rating_factor, RF);
         }

         row++;
      }

      bFirst = false;
   }
}

void CLoadRatingDetailsChapterBuilder::ReinforcementYieldingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,bool bPositiveMoment,const std::vector<const pgsRatingArtifact*>& RatingArtifacts,bool bSplicedGirder) const
{
   bool isData = false;
   bool computeRatingFactor = false;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      const pgsRatingArtifact::YieldStressRatios& artifacts = pRatingArtifact->GetYieldStressRatios(bPositiveMoment);
      if (artifacts.size() != 0)
      {
         isData = true;
         computeRatingFactor = artifacts[0].second.IsComputingRatingFactor();
         break;
      }
   }

   if (!isData)
   {
      return; // nothing to report
   }

   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;

   if (bPositiveMoment)
   {
      *pPara << _T("Check Reinforcement Yielding for Positive Moment") << rptNewLine;
   }
   else
   {
      *pPara << _T("Check Reinforcement Yielding for Negative Moment") << rptNewLine;
   }

   if (bSplicedGirder)
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("ReinforcementYieldingEquationPT.png")) << rptNewLine;
   }
   else
   {
      *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("ReinforcementYieldingEquation.png")) << rptNewLine;
   }
   *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("ReinforcementYieldingParameters.png")) << rptNewLine;

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   INIT_UV_PROTOTYPE( rptPointOfInterest,  location, pDisplayUnits->GetSpanLengthUnit(),      false );
   location.IncludeSpanAndGirder(true);
   INIT_UV_PROTOTYPE( rptLengthUnitValue,  dim,      pDisplayUnits->GetComponentDimUnit(),    false );
   INIT_UV_PROTOTYPE( rptStressUnitValue,  stress,   pDisplayUnits->GetStressUnit(),          false );
   INIT_UV_PROTOTYPE( rptMomentUnitValue,  moment,   pDisplayUnits->GetMomentUnit(),          false );
   INIT_UV_PROTOTYPE( rptLength4UnitValue, mom_i,    pDisplayUnits->GetMomentOfInertiaUnit(), false );
   INIT_UV_PROTOTYPE( rptStressUnitValue,  mod_e,    pDisplayUnits->GetModEUnit(),            false );
   INIT_SCALAR_PROTOTYPE(rptRcScalar, scalar, pDisplayUnits->GetScalarFormat());

   ColumnIndexType nColumns = 18 + (computeRatingFactor ? 1 : 0);
   if ( bSplicedGirder )
   {
      nColumns += 4;
   }

   rptCapacityToDemand rating_factor;
   ColumnIndexType col = 0;
   RowIndexType row = 0;
   rptRcTable* table;
   bool bFirst = true;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      const pgsRatingArtifact::YieldStressRatios& artifacts = pRatingArtifact->GetYieldStressRatios(bPositiveMoment);
      if (artifacts.size() == 0)
      {
         break;
      }

      // Use entire table if a girderline. or break into separate tables
      if (bFirst || !m_bIsSingleGirderLine)
      {
         table = rptStyleManager::CreateDefaultTable(nColumns);

         table->SetColumnStyle(0, rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
         table->SetStripeRowColumnStyle(0, rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

         //*pPara << table << rptNewLine; // don't add table here... see below

         col = 0;

         (*table)(0, col++) << COLHDR(RPT_LFT_SUPPORT_LOCATION, rptLengthUnitTag, pDisplayUnits->GetSpanLengthUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("DC")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("DW")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         if (bSplicedGirder)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("CR")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("SH")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("RE")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("PS")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         }
         (*table)(0, col++) << _T("gM");
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("LL+IM")) << _T("( *)"), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("cr")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("M"), _T("bcr")), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("d"), _T("s")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         (*table)(0, col++) << COLHDR(_T("c"), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("cr")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("pe")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("bcr")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("E"), _T("s")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(Sub2(_T("E"), _T("g")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("s")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << COLHDR(RPT_STRESS(_T("r")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
         (*table)(0, col++) << _T("Stress") << rptNewLine << _T("Ratio") << rptNewLine << RPT_STRESS(_T("r")) << _T("/") << RPT_STRESS(_T("s"));
         if (computeRatingFactor)
         {
            (*table)(0, col++) << _T("Service I") << rptNewLine << _T("RF");
         }
         (*table)(0, col++) << _T("Reinf.") << rptNewLine << _T("Type");

         pPara = new rptParagraph;
         *pChapter << pPara;

         *pPara << Sub2(symbol(gamma), _T("DC")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetDeadLoadFactor()) << rptNewLine;
         *pPara << Sub2(symbol(gamma), _T("DW")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetWearingSurfaceFactor()) << rptNewLine;
         if (bSplicedGirder)
         {
            *pPara << Sub2(symbol(gamma), _T("CR")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetCreepFactor()) << rptNewLine;
            *pPara << Sub2(symbol(gamma), _T("SH")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetShrinkageFactor()) << rptNewLine;
            *pPara << Sub2(symbol(gamma), _T("RE")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetRelaxationFactor()) << rptNewLine;
            *pPara << Sub2(symbol(gamma), _T("PS")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetSecondaryEffectsFactor()) << rptNewLine;
         }
         *pPara << Sub2(symbol(gamma), _T("LL")) << _T(" = ") << scalar.SetValue(artifacts[0].second.GetLiveLoadFactor()) << rptNewLine;

         // Add table here
         *pPara << table << rptNewLine;
         pPara = new rptParagraph(rptStyleManager::GetFootnoteStyle());
         *pChapter << pPara;
         *pPara << LIVELOAD_PER_GIRDER << rptNewLine;
         if (computeRatingFactor)
         {
            *pPara << _T("MBE 6A.5.4.2.2b, Example A9.7.4.2.2: RF scales live load only, with permanent loads and stress at cracking fixed. Stresses and stress ratio are shown at RF = 1 for the reinforcement controlling the RF.") << rptNewLine;
         }

         row = table->GetNumberOfHeaderRows();
      }

      const pgsYieldStressRatioArtifact* pControllingRating;
      pRatingArtifact->GetYieldStressRatioEx(bPositiveMoment, &pControllingRating);
      pgsPointOfInterest controllingPoi = pControllingRating->GetPointOfInterest();

      pgsRatingArtifact::YieldStressRatios::const_iterator iter(artifacts.begin());
      pgsRatingArtifact::YieldStressRatios::const_iterator end(artifacts.end());
      for (; iter != end; iter++)
      {
         col = 0;
         const pgsPointOfInterest& poi = iter->first;
         const pgsYieldStressRatioArtifact& artifact = iter->second;

         Float64 rebarSR = artifact.GetRebarStressRatio();
         Float64 strandSR = artifact.GetStrandStressRatio();
         Float64 segmentTendonSR = artifact.GetSegmentTendonStressRatio();
         Float64 girderTendonSR = artifact.GetGirderTendonStressRatio();

         Float64 rebarRF = artifact.GetRebarRatingFactor();
         Float64 strandRF = artifact.GetStrandRatingFactor();
         Float64 segmentTendonRF = artifact.GetSegmentTendonRatingFactor();
         Float64 girderTendonRF = artifact.GetGirderTendonRatingFactor();
         Float64 RF = Min(rebarRF, strandRF, segmentTendonRF, girderTendonRF);
         IndexType srIdx = MinIndex(rebarRF, strandRF, segmentTendonRF, girderTendonRF);
         Float64 ratios[] = { rebarSR, strandSR, segmentTendonSR, girderTendonSR };
         Float64 SR = ratios[srIdx];

         if (1.0 <= RF && !ReportAtThisPoi(poi, controllingPoi))
         {
            continue;
         }

         Float64 d;
         Float64 E;
         Float64 f;
         Float64 fy;
         Float64 fs;
         Float64 fcr;
         Float64 fLimit;
         if (srIdx == 0)
         {
            artifact.GetRebar(&d, &f, &fy, &E);
            fcr = artifact.GetRebarCrackingStressIncrement();
            fs = artifact.GetRebarStress();
            fLimit = artifact.GetRebarAllowableStress();
         }
         else if (srIdx == 1)
         {
            artifact.GetStrand(&d, &f, &fy, &E);
            fcr = artifact.GetStrandCrackingStressIncrement();
            fs = artifact.GetStrandStress();
            fLimit = artifact.GetStrandAllowableStress();
         }
         else if (srIdx == 2)
         {
            artifact.GetSegmentTendon(&d, &f, &fy, &E);
            fcr = artifact.GetSegmentTendonCrackingStressIncrement();
            fs = artifact.GetSegmentTendonStress();
            fLimit = artifact.GetSegmentTendonStressLimitStress();
         }
         else
         {
            artifact.GetGirderTendon(&d, &f, &fy, &E);
            fcr = artifact.GetGirderTendonCrackingStressIncrement();
            fs = artifact.GetGirderTendonStress();
            fLimit = artifact.GetGirderTendonStressLimitStress();
         }


         (*table)(row, col++) << location.SetValue(POI_SPAN, poi);
         (*table)(row, col++) << moment.SetValue(artifact.GetDeadLoadMoment());
         (*table)(row, col++) << moment.SetValue(artifact.GetWearingSurfaceMoment());
         if (bSplicedGirder)
         {
            (*table)(row, col++) << moment.SetValue(artifact.GetCreepMoment());
            (*table)(row, col++) << moment.SetValue(artifact.GetShrinkageMoment());
            (*table)(row, col++) << moment.SetValue(artifact.GetRelaxationMoment());
            (*table)(row, col++) << moment.SetValue(artifact.GetSecondaryEffectsMoment());
         }
         (*table)(row, col++) << scalar.SetValue(artifact.GetLiveLoadDistributionFactor());
         (*table)(row, col++) << moment.SetValue(artifact.GetLiveLoadMoment());
         (*table)(row, col++) << moment.SetValue(artifact.GetCrackingMoment());
         (*table)(row, col++) << moment.SetValue(artifact.GetExcessMoment());
         (*table)(row, col++) << dim.SetValue(d);
         (*table)(row, col++) << dim.SetValue(artifact.GetCrackDepth());
         (*table)(row, col++) << mom_i.SetValue(artifact.GetIcr());
         (*table)(row, col++) << stress.SetValue(f);
         (*table)(row, col++) << stress.SetValue(fcr);
         (*table)(row, col++) << mod_e.SetValue(E);
         (*table)(row, col++) << mod_e.SetValue(artifact.GetEg());
         (*table)(row, col++) << stress.SetValue(fs);
         (*table)(row, col++) << stress.SetValue(fLimit);


         if (SR < 1)
         {
            (*table)(row, col++) << RF_FAIL(rating_factor, SR);
         }
         else
         {
            (*table)(row, col++) << RF_PASS(rating_factor, SR);
         }

         if (computeRatingFactor)
         {
            if (RF < 1.0)
            {
               (*table)(row, col++) << RF_FAIL(rating_factor, RF);
            }
            else
            {
               (*table)(row, col++) << RF_PASS(rating_factor, RF);
            }
         }

         if (srIdx == 0)
         {
            (*table)(row, col++) << _T("Rebar");
         }
         else if (srIdx == 1)
         {
            (*table)(row, col++) << _T("Strand");
         }
         else if (srIdx == 2)
         {
            (*table)(row, col++) << _T("Segment Tendon");
         }
         else
         {
            (*table)(row, col++) << _T("Girder Tendon");
         }

         row++;
      }

      bFirst = false;
   }
}

void CLoadRatingDetailsChapterBuilder::LoadPostingDetails(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<const pgsRatingArtifact*>& RatingArtifacts,const std::vector<CGirderKey>& girderKeys) const
{
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   rptParagraph* pPara = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pPara;

   *pPara << _T("Load Posting Analysis Details [MBE 6A.8]") << rptNewLine;

   *pPara << rptRcImage(std::_tstring(rptStyleManager::GetImagePath()) + _T("SafePostingLoad.png")) << rptNewLine;

   INIT_UV_PROTOTYPE( rptForceUnitValue, tonnage, pDisplayUnits->GetTonnageUnit(), false );
   rptCapacityToDemand rating_factor;

   rptRcTable* table = rptStyleManager::CreateDefaultTable(6,_T(""));
   
   table->SetColumnStyle(0,rptStyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
   table->SetStripeRowColumnStyle(0,rptStyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

   *pPara << table << rptNewLine;

   ColumnIndexType col = 0;
   RowIndexType row = 0;

   (*table)(row,col++) << _T("Location");
   (*table)(row,col++) << _T("Truck");
   (*table)(row,col++) << COLHDR(_T("Weight"), rptForceUnitTag, pDisplayUnits->GetTonnageUnit() );
   (*table)(row,col++) << _T("RF");
   (*table)(row,col++) << COLHDR(_T("Safe") << rptNewLine << _T("Load") << rptNewLine << _T("Capacity"), rptForceUnitTag, pDisplayUnits->GetTonnageUnit() );
   (*table)(row,col++) << COLHDR(_T("Safe") << rptNewLine << _T("Posting") << rptNewLine << _T("Load"), rptForceUnitTag, pDisplayUnits->GetTonnageUnit() );

   row++;

   Uint32 idx = 0;
   for (auto pRatingArtifact : RatingArtifacts)
   {
      col = 0;

      (*table)(row, col++) << pgsGirderLabel::GetGirderLabel(girderKeys[idx++], true); // Force "Span" regardless of document type so we match other tables in LR report

      Float64 posting_load, W, RF;
      std::_tstring strName;
      pRatingArtifact->GetSafePostingLoad(&posting_load, &W, &RF, &strName);
      (*table)(row, col++) << strName;
      (*table)(row, col++) << tonnage.SetValue(W);

      if (RF < 1)
      {
         (*table)(row, col++) << RF_FAIL(rating_factor, RF);
      }
      else
      {
         (*table)(row, col++) << RF_PASS(rating_factor, RF);
      }

      (*table)(row, col++) << tonnage.SetValue(::FloorOff(W*RF, 0.01));
      if (RF < 1)
      {
         (*table)(row, col++) << tonnage.SetValue(posting_load);
      }
      else
      {
         (*table)(row, col++) << _T("-");
      }

      row++;
   }
}

bool CLoadRatingDetailsChapterBuilder::ReportAtThisPoi(const pgsPointOfInterest& poi,const pgsPointOfInterest& controllingPoi) const
{
   if (m_bReportAtAllPoi ||
        poi == controllingPoi ||
        poi.IsTenthPoint(POI_SPAN) || 
        poi.HasAttribute(POI_CLOSURE) || 
        poi.HasAttribute(POI_CANTILEVER)
      )
   {
      return true;
   }
   else
   {
      return false;
   }
}

