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
            (*detail)(r,1) << GetLimitStateString(GetLimitState(artifact.GetLoadRatingType()));
            (*detail)(r,2) << artifact.GetVerticalVehicleName();
            (*detail)(r,3) << artifact.GetLongitudinalVehicleName();
            (*detail)(r,4) << rating_factor.SetValue(artifact.GetVerticalRatingFactor());
            (*detail)(r,5) << rating_factor.SetValue(artifact.GetLongitudinalRatingFactor());
            (*detail)(r,6) << rating_factor.SetValue(artifact.GetRatingFactor());
            ++r;
         }

      INIT_UV_PROTOTYPE(rptMomentUnitValue, concurrentMoment, pDisplayUnits->GetMomentUnit(), false);
      using ForceEffects = pgsShearRatingArtifact::RatingForceEffects;
      auto writeLoadDetails = [&](const pgsPointOfInterest& poi, LPCTSTR component,
         const std::_tstring& vehicle, pgsTypes::LoadRatingType ratingType, Float64 rf,
         const pgsShearRatingArtifact::RatingLoadDetails& loads) {
         if (!loads.Available) return;
         rptParagraph* title = new rptParagraph(rptStyleManager::GetHeadingStyle());
         *pChapter << title;
         *title << _T("MBE 4 ") << component << _T(" load details - ") << location.SetValue(POI_SPAN, poi) << rptNewLine;
         rptParagraph* body = new rptParagraph;
         *pChapter << body;
         *body << _T("Rating vehicle: ") << vehicle
            << _T("; limit state: ") << GetLimitStateString(GetLimitState(ratingType))
            << _T("; analysis: ") << (loads.Continuous ? _T("continuous span") : _T("simple span"))
            << _T("; section face: ") << (loads.RightFace ? _T("right") : _T("left")) << _T("; solved RF: ");
         if (rf == DBL_MAX) *body << _T("unbounded");
         else *body << rating_factor.SetValue(rf);
         *body << rptNewLine
            << _T("Component forces below are signed, unfactored effects per girder. Vehicle LL+IM includes ")
            << _T("the applicable lane load, dynamic allowance and distribution factors. Pedestrian effects, ")
            << _T("when included, follow the independent loading policy. Apply each listed load factor once.") << rptNewLine;

         rptRcTable* components = rptStyleManager::CreateDefaultTable(5, _T("Load components and factors"));
         *body << components << rptNewLine;
         (*components)(0,0) << _T("Load component");
         (*components)(0,1) << _T("Load factor");
         (*components)(0,2) << COLHDR(_T("M"), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*components)(0,3) << COLHDR(_T("V"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*components)(0,4) << COLHDR(_T("N"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         RowIndexType cr = components->GetNumberOfHeaderRows();
         auto writeEffects = [&](rptRcTable* target, RowIndexType row, ColumnIndexType col, const ForceEffects& f) {
            (*target)(row,col) << concurrentMoment.SetValue(f.Moment);
            (*target)(row,col + 1) << shear.SetValue(f.Shear);
            (*target)(row,col + 2) << shear.SetValue(f.Axial);
         };
         auto addComponent = [&](LPCTSTR name, Float64 factor, const ForceEffects& f) {
            (*components)(cr,0) << name;
            (*components)(cr,1) << scalar.SetValue(factor);
            writeEffects(components, cr++, 2, f);
         };
         const LPCTSTR names[] = { _T("DC"), _T("DW"), _T("CR - creep"), _T("SH - shrinkage"),
            _T("RE - relaxation"), _T("PS - secondary prestress") };
         ForceEffects permanent;
         for (int c = 0; c < (loads.TimeStep ? 6 : 2); ++c)
         {
            addComponent(names[c], loads.Factors[c], loads.Permanent[c]);
            permanent.Moment += loads.Factors[c] * loads.Permanent[c].Moment;
            permanent.Shear += loads.Factors[c] * loads.Permanent[c].Shear;
            permanent.Axial += loads.Factors[c] * loads.Permanent[c].Axial;
         }
         addComponent(_T("Vehicle LL+IM (including applicable lane load)"), loads.LiveLoadFactor, loads.Vehicle);
         if (loads.IncludePedestrian) addComponent(_T("PL - pedestrian"), loads.LiveLoadFactor, loads.Pedestrian);

         rptRcTable* totals = rptStyleManager::CreateDefaultTable(5, _T("Factored concurrent forces"));
         *body << _T("Permanent effects remain fixed. The RF multiplier applies to the combined vehicle ")
            << _T("and included pedestrian effects, in addition to the live-load factor above. ")
            << _T("These totals retain force signs; the resistance checks apply their own sign and magnitude rules.") << rptNewLine << totals;
         (*totals)(0,0) << _T("Factored effects");
         (*totals)(0,1) << _T("Live-load RF multiplier");
         (*totals)(0,2) << COLHDR(_T("M"), rptMomentUnitTag, pDisplayUnits->GetMomentUnit());
         (*totals)(0,3) << COLHDR(_T("V"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         (*totals)(0,4) << COLHDR(_T("N"), rptForceUnitTag, pDisplayUnits->GetShearUnit());
         RowIndexType tr = totals->GetNumberOfHeaderRows();
         (*totals)(tr,0) << _T("Permanent total");
         (*totals)(tr,1) << _T("--");
         writeEffects(totals, tr++, 2, permanent);
         auto addTotals = [&](Float64 multiplier) {
            ForceEffects live;
            live.Moment = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Moment + loads.Pedestrian.Moment);
            live.Shear = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Shear + loads.Pedestrian.Shear);
            live.Axial = multiplier * loads.LiveLoadFactor * (loads.Vehicle.Axial + loads.Pedestrian.Axial);
            (*totals)(tr,0) << _T("Live-load total");
            (*totals)(tr,1) << rating_factor.SetValue(multiplier);
            writeEffects(totals, tr++, 2, live);
            const ForceEffects total{ permanent.Moment + live.Moment, permanent.Shear + live.Shear,
               permanent.Axial + live.Axial };
            (*totals)(tr,0) << _T("Permanent + live total");
            (*totals)(tr,1) << rating_factor.SetValue(multiplier);
            writeEffects(totals, tr++, 2, total);
         };
         addTotals(1.0);
         if (rf != DBL_MAX && rf != 1.0) addTotals(rf);
         if (rf == DBL_MAX)
            *body << rptNewLine << _T("No finite limiting RF was found; only RF = 1 force totals are shown.");
      };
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
            writeLoadDetails(poi, _T("vertical shear"), artifact.GetVerticalVehicleName(),
               artifact.GetLoadRatingType(), artifact.GetVerticalRatingFactor(), artifact.GetVerticalLoadDetails());
            writeLoadDetails(poi, _T("longitudinal reinforcement"), artifact.GetLongitudinalVehicleName(),
               artifact.GetLoadRatingType(), artifact.GetLongitudinalRatingFactor(), artifact.GetLongitudinalLoadDetails());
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
