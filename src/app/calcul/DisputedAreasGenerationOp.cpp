//APP
#include <app/calcul/DisputedAreasGenerationOp.h>
#include <app/params/ThemeParameters.h>

//BOOST
#include <boost/progress.hpp>

//EPG
#include <epg/Context.h>
#include <epg/params/EpgParameters.h>
#include <epg/sql/tools/numFeatures.h>
#include <epg/tools/TimeTools.h>
#include <epg/tools/StringTools.h>
#include <epg/tools/FilterTools.h>
#include <ign/geometry/graph/tools/SnapRoundPlanarizer.h>
#include <ome2/feature/sql/NotDestroyedTools.h>



namespace app{
namespace calcul{

	///
	///
	///
    void DisputedAreasGenerationOp::Compute(
        std::string borderCode, 
        bool verbose
    ) {
        DisputedAreasGenerationOp op(borderCode, verbose);
        op._compute();
    }

    ///
	///
	///
    DisputedAreasGenerationOp::DisputedAreasGenerationOp( std::string borderCode, bool verbose ):
        _borderCode( borderCode ),
        _verbose( verbose )
    {
        _init();
    }

    ///
	///
	///
    DisputedAreasGenerationOp::~DisputedAreasGenerationOp()
    {
        _shapeLogger->closeShape("graph_edges");
    }

    ///
	///
	///
    void DisputedAreasGenerationOp::_init() 
    {
        //--
        _logger = epg::log::EpgLoggerS::getInstance();

        //--
        epg::Context* context = epg::ContextS::getInstance();

        //--
        _shapeLogger = epg::log::ShapeLoggerS::getInstance();
        _shapeLogger->setDataDirectory(context->getLogDirectory());
        _shapeLogger->addShape("graph_edges", epg::log::ShapeLogger::LINESTRING);

        // epg parameters
        epg::params::EpgParameters const& epgParams = context->getEpgParameters();
        std::string const idName = epgParams.getValue( ID ).toString();
        std::string const geomName = epgParams.getValue( GEOM ).toString();
        std::string const areaTableName = epgParams.getValue(AREA_TABLE).toString();
        std::string const boundaryTableName = epgParams.getValue(TARGET_BOUNDARY_TABLE).toString();

        //--
	    epg::tools::StringTools::Split(_borderCode, "#", _vCountry);
        
        //--
        _fsArea = context->getDataBaseManager().getFeatureStore(areaTableName, idName, geomName);

        //--
        _fsBoundary = context->getDataBaseManager().getFeatureStore(boundaryTableName, idName, geomName);
    };

    ///
	///
	///
    void DisputedAreasGenerationOp::_compute() const
    {
        //--
        epg::Context* context = epg::ContextS::getInstance();

        //epg params
        epg::params::EpgParameters const& epgParams = context->getEpgParameters();
        std::string const countryCodeName = epgParams.getValue( COUNTRY_CODE ).toString();

        // app parameters
        params::ThemeParameters* themeParameters = params::ThemeParametersS::getInstance();
        std::string const boundaryStatusTypeName = themeParameters->getValue( BOUNDARY_STATUS_TYPE ).toString();
        std::string const inDisputeValue = themeParameters->getValue( STATUS_TYPE_INDISPUTE ).toString();

        //suppression des surfaces existantes
        std::string query = "DELETE FROM " + _fsArea->getTableName() + " WHERE " + countryCodeName + " = '"+_borderCode+"'";
		context->getDataBaseManager().getConnection()->update(query);

        //construction du graph
        ign::feature::FeatureFilter filterBoundary(countryCodeName + "='" + _vCountry.front() + "' OR " + countryCodeName + "='" + _vCountry.back() + "'");
        epg::tools::FilterTools::addAndConditions(filterBoundary, boundaryStatusTypeName + " = '" + inDisputeValue + "'");

        GraphType graph;
        std::map<std::string, std::string> mBoundCountry;
        _loadGraph(graph, mBoundCountry, filterBoundary);

        //suppression des arcs adjacents à 2 surfaces
        std::list<edge_descriptor> lEdges2remove;
        edge_iterator eit, eend;
        for( graph.edges( eit, eend ) ; eit != eend ; ++eit )
        {
            std::pair< bool, face_descriptor > foundRFace = graph.rightFace(*eit);
            if (!foundRFace.first) continue;
            std::pair< bool, face_descriptor > foundLFace = graph.leftFace(*eit);
            if (!foundLFace.first) continue;
            lEdges2remove.push_back(*eit);
        }
        for( std::list<edge_descriptor>::const_iterator lit = lEdges2remove.begin() ; lit != lEdges2remove.end() ; ++lit )
            graph.removeEdge(*lit);
    
        graph.createFaces();

        //--
        face_iterator fit, fend;
        for( graph.faces( fit, fend ) ; fit != fend ; ++fit )
        {
            std::list<oriented_edge_descriptor> lEdges = _getExteriorRingEdges(graph, *fit);
            std::set<std::string> sCountry;
            bool aborded = false;
            for( std::list<oriented_edge_descriptor>::const_iterator eit = lEdges.begin() ; eit != lEdges.end() ; ++eit ) {
                std::vector< std::string > vEdgeIds = graph.origins(eit->descriptor);
                if( vEdgeIds.size() > 1 ) {
                    _logger->log(epg::log::ERROR, "Overlapping boundaries : "+epg::tools::StringTools::Join(vEdgeIds, ","));
                    aborded = true;
                    break;
                }
                sCountry.insert(mBoundCountry[vEdgeIds.front()]);
            }
            if( aborded )
                continue;

            if( sCountry.size() == 2 ) {
                ign::feature::Feature featArea = _fsArea->newFeature();
                featArea.setAttribute(countryCodeName, ign::data::String(_borderCode));
                featArea.setGeometry(graph.getGeometry(*fit).toMulti());

                _fsArea->createFeature(featArea);
            }
        }
    };

    ///
    ///
    ///
    void DisputedAreasGenerationOp::_loadGraph(
        GraphType & graph,
        std::map<std::string, std::string> & mBoundCountry,
        ign::feature::FeatureFilter const& filterBoundary
    ) const {
        //--
        epg::Context* context = epg::ContextS::getInstance();

        //epg params
        epg::params::EpgParameters const& epgParams = context->getEpgParameters();
        std::string const countryCodeName = epgParams.getValue( COUNTRY_CODE ).toString();

        ign::geometry::graph::tools::SnapRoundPlanarizer< GraphType >  planarizer(graph, 100);

        ign::feature::FeatureIteratorPtr itBound = ome2::feature::sql::NotDestroyedTools::GetFeatures( *_fsBoundary, filterBoundary);

        while (itBound->hasNext())
        {
            ign::feature::Feature fBound = itBound->next();
            ign::geometry::LineString const& boundGeom = fBound.getGeometry().asLineString();
            std::string const& boundCountry = fBound.getAttribute(countryCodeName).toString();
            std::string boundId = fBound.getId();

            planarizer.addEdge(boundGeom, boundId);
            mBoundCountry.insert(std::make_pair(boundId, boundCountry));

            // ign::feature::Feature feat;
            // feat.setGeometry(boundGeom);
            _shapeLogger->writeFeature("graph_edges", fBound);
        }

        planarizer.planarize();
        graph.createFaces();
    }

    ///
    ///
    ///
    std::list<DisputedAreasGenerationOp::GraphType::oriented_edge_descriptor> DisputedAreasGenerationOp::_getExteriorRingEdges(
        GraphType const& graph, 
        face_descriptor fd
    ) const {
        std::list<oriented_edge_descriptor> maxRing;
        double maxArea = 0;

        std::list< oriented_edge_descriptor > lEdges;

        oriented_edge_descriptor startEdge = graph.incidentEdge(fd);
        oriented_edge_descriptor nextEd = startEdge;

        do 
        {
            //arc degenere
            if ( graph[ nextEd.descriptor ].leftFace == graph[ nextEd.descriptor ].rightFace )
            {
                nextEd = ign::geometry::graph::detail::nextEdge( nextEd, graph );
                continue;
            }

            //on ajoute l arc
            lEdges.push_back( nextEd );

            //on cherche dans la pile si la cible de cet arc a deja ete ajoute
            //si oui, on depile en extrayant la boucle trouvee
            vertex_descriptor vTarget = graph.target( nextEd );
            if( graph.degree( vTarget ) < 3 && vTarget != graph.source( startEdge ) ) //optimisation
            {
                nextEd = ign::geometry::graph::detail::nextEdge( nextEd, graph );
                continue;
            }
            typename std::list< oriented_edge_descriptor >::iterator eit, eit_begin;
            for( eit = lEdges.begin() ; eit != lEdges.end() ; ++eit )
            {
                if( graph.source( *eit ) == vTarget ) 
                {
                    eit_begin = eit;
                    break;
                }
            }
            //on a pas boucle, on passe a l arc suivant
            if( eit == lEdges.end() ) 
            {
                nextEd = ign::geometry::graph::detail::nextEdge( nextEd, graph );
                continue;
            }

            //on a boucle, on recupere la geometrie du cycle
            ign::geometry::LineString ls;
            ls.addPoint( graph[ graph.source( *eit ) ].point );
            for( ; eit != lEdges.end() ; ++eit )
            {
                std::vector< ign::geometry::Point > const& vPoints = graph[ eit->descriptor ].intermediatePoints;
                if( eit->direction == ign::graph::DIRECT )
                {	
                    std::vector< ign::geometry::Point >::const_iterator it = vPoints.begin();
                    for( ; it != vPoints.end() ; ++it )
                        ls.addPoint( *it );
                }
                else{
                    std::vector< ign::geometry::Point >::const_reverse_iterator it = vPoints.rbegin();
                    for( ; it != vPoints.rend() ; ++it )
                        ls.addPoint( *it );
                }

                ls.addPoint( graph[ graph.target( *eit ) ].point );
            }

            double area = ign::geometry::algorithm::AreaOp::ComputeAlgebraicArea2d( ls );
            if ( area < maxArea ) //contour ext
            {
                maxArea = area;
                maxRing = lEdges;
            }
            
            //on depile
            lEdges = std::list<oriented_edge_descriptor>(lEdges.begin(), eit_begin);
    
            nextEd = ign::geometry::graph::detail::nextEdge( nextEd, graph );
        } while ( nextEd != startEdge );
        return maxRing;
    }


}
}