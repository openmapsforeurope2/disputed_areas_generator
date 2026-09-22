
//BOOST
#include <boost/program_options.hpp>

//EPG
#include <epg/Context.h>
#include <epg/log/EpgLogger.h>
#include <epg/log/ShapeLogger.h>
#include <epg/tools/TimeTools.h>
#include <epg/params/tools/loadParameters.h>

//OME2
#include <ome2/utils/setTableName.h>

//APP
#include <app/params/ThemeParameters.h>
#include <app/calcul/DisputedAreasGenerationOp.h>

namespace po = boost::program_options;

int main(int argc, char *argv[])
{
    epg::Context* context = epg::ContextS::getInstance();
    std::string     logDirectory = "";
    std::string     epgParametersFile = "";
    std::string     themeParametersFile = "";
    std::string     dbName = "";
    std::string     suffix = "";
    bool            verbose = true;

    po::options_description desc("Allowed options");
    desc.add_options()
        ("help", "produce help message")
        ("c", po::value< std::string >(&epgParametersFile)     , "conf file" )
        ("d", po::value< std::string >(&dbName)                , "data base name" )
        ("s", po::value< std::string >(&suffix)                , "working table suffix" )
    ;

    //main log
    std::string     logFileName = "log.txt";
    std::ofstream   logFile( logFileName.c_str() ) ;

    logFile << "[START] " << epg::tools::TimeTools::getTime() << std::endl;

    int returnValue = 0;
    try{
        po::parsed_options parsed = po::command_line_parser(argc, argv)
                                    .options(desc)
                                    .allow_unregistered()
                                    .run();

        po::variables_map vm;
        po::store( parsed, vm );
        po::notify( vm );

        if ( vm.count( "help" ) ) {
            std::cout << desc << std::endl;
            return 1;
        }

        // Récupérer les arguments libres (non reconnus)
        std::vector<std::string> countries = po::collect_unrecognized(parsed.options, po::include_positional);

        if ( countries.size() != 2 ) {
            std::string mError = "spécifier au moins deux et seulement deux pays en argument";
            IGN_THROW_EXCEPTION(mError);
        }
        if( countries.front() > countries.back() )
            std::swap(countries.front(), countries.back());
        std::string borderCode = countries.front()+"#"+countries.back();

        //parametres EPG
		context->loadEpgParameters( epgParametersFile );

        //Initialisation du log de prod
        logDirectory = context->getConfigParameters().getValue( LOG_DIRECTORY ).toString();

        //test si le dossier de log existe sinon le creer
        boost::filesystem::path logDir(logDirectory);
        if (!boost::filesystem::is_directory(logDir))
        {
            if (!boost::filesystem::create_directory(logDir))
            {
                std::string mError = "the directory " + logDirectory + " cannot be created";
                IGN_THROW_EXCEPTION(mError);
            }
        }
        
        //repertoire de travail
        context->setLogDirectory( logDirectory );

        //theme parameters
        themeParametersFile = context->getConfigParameters().getValue( THEME_PARAMETER_FILE ).toString();
		app::params::ThemeParameters* themeParameters = app::params::ThemeParametersS::getInstance();
        epg::params::tools::loadParams( *themeParameters, themeParametersFile );

        //info de connection db
        context->loadEpgParameters( themeParameters->getValue(DB_CONF_FILE).toString() );
        if( dbName != "" )
            context->getConfigParameters().setParameter(DATABASE, ign::data::String(dbName));

        //epg logger
        epg::log::EpgLogger* logger = epg::log::EpgLoggerS::getInstance();
        // logger->setProdOfstream( logDirectory+"/disputed_areas_generator.log" );
        logger->setDevOfstream( logDirectory+"/disputed_areas_generator.log" );
        
        //table de travail
        if ( !suffix.empty() ) {
            std::string tableBaseName = themeParameters->getValue(AREA_TABLE_BASE).toString();
            std::string tableName = tableBaseName + "_" + suffix;
            context->getEpgParameters().setParameter(AREA_TABLE, ign::data::String(tableName));
        }

        //set BDD search path
        context->getDataBaseManager().setSearchPath(themeParameters->getValue(WORKING_SCHEMA).toString());
        ome2::utils::setTableName<epg::params::EpgParametersS>(TARGET_BOUNDARY_TABLE);

        logger->log(epg::log::INFO, "[ START AU MATCHING PROCESS ] " + epg::tools::TimeTools::getTime());

        //lancement du traitement
		app::calcul::DisputedAreasGenerationOp::Compute(borderCode, verbose);

		logger->log(epg::log::INFO, "[ END AU MATCHING PROCESS ] " + epg::tools::TimeTools::getTime());
    }
    catch( ign::Exception &e )
    {
        std::cerr<< e.diagnostic() << std::endl;
        epg::log::EpgLoggerS::getInstance()->log( epg::log::ERROR, std::string(e.diagnostic()));
        logFile << e.diagnostic() << std::endl;
        returnValue = 1;
    }
    catch( std::exception &e )
    {
        std::cerr << e.what() << std::endl;
        epg::log::EpgLoggerS::getInstance()->log( epg::log::ERROR, std::string(e.what()));
        logFile << e.what() << std::endl;
        returnValue = 1;
    }

    logFile << "[END] " << epg::tools::TimeTools::getTime() << std::endl;

    epg::ContextS::kill();
    epg::log::EpgLoggerS::kill();
    epg::log::ShapeLoggerS::kill();
    epg::params::EpgParametersS::kill();
    app::params::ThemeParametersS::kill();
    
    logFile.close();

    return returnValue ;
}