#ifndef _APP_CALCUL_DISPUTEDAREASGENERATIONOP_H_
#define _APP_CALCUL_DISPUTEDAREASGENERATIONOP_H_

//EPG
#include <epg/log/EpgLogger.h>
#include <epg/log/ShapeLogger.h>


//SOCLE
#include <ign/feature/sql/FeatureStorePostgis.h>
#include <ign/geometry/graph/GeometryGraph.h>


namespace app{
namespace calcul{

	/// @brief 
	class DisputedAreasGenerationOp {

	public:

		typedef ign::geometry::graph::GeometryGraph< ign::geometry::graph::PunctualVertexProperties, ign::geometry::graph::LinearEdgeProperties>  GraphType;
		typedef typename GraphType::oriented_edge_descriptor  oriented_edge_descriptor;
		typedef typename GraphType::edge_descriptor           edge_descriptor;
		typedef typename GraphType::edge_iterator             edge_iterator;
		typedef typename GraphType::vertex_descriptor         vertex_descriptor;
		typedef typename GraphType::face_iterator             face_iterator;
		typedef typename GraphType::face_descriptor           face_descriptor;

	public:

		/// @brief 
		/// @param borderCode Code pays double
		/// @param verbose Mode verbeux
		static void Compute( 
			std::string borderCode, 
			bool verbose
		);

	private:
		//--
		ign::feature::sql::FeatureStorePostgis*            _fsArea;
		//--
		ign::feature::sql::FeatureStorePostgis*            _fsBoundary;
		//--
		epg::log::EpgLogger*                               _logger;
		//--
		epg::log::ShapeLogger*                             _shapeLogger;
		//--
		std::string                                        _borderCode;
        //--
		std::vector<std::string>                           _vCountry;
		//--
		bool                                               _verbose;

	private:

		//--
		DisputedAreasGenerationOp( std::string borderCode, bool verbose );

		//--
		~DisputedAreasGenerationOp();

		//--
		void _init();

		//--
		void _compute() const;

		//--
		void _loadGraph(
			GraphType & graph, 
			std::map<std::string, std::string> & mBoundCountry,
        	ign::feature::FeatureFilter const& filterBoundary
		) const;

		//--
		std::list<DisputedAreasGenerationOp::GraphType::oriented_edge_descriptor> _getExteriorRingEdges(
			GraphType const& graph, 
			face_descriptor fd
		) const;
    };

}
}

#endif
