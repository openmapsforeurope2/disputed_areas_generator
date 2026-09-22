
//APP
#include <app/params/ThemeParameters.h>

//SOCLE
#include <ign/Exception.h>


namespace app{
namespace params{


	///
	///
	///
	ThemeParameters::ThemeParameters()
	{
		_initParameter( DB_CONF_FILE, "DB_CONF_FILE" );
		_initParameter( WORKING_SCHEMA, "WORKING_SCHEMA" );
		_initParameter( AREA_TABLE_BASE, "AREA_TABLE_BASE" );
		_initParameter( BOUNDARY_STATUS_TYPE, "BOUNDARY_STATUS_TYPE" );
		_initParameter( STATUS_TYPE_INDISPUTE, "STATUS_TYPE_INDISPUTE" );
	}

	///
	///
	///
	ThemeParameters::~ThemeParameters()
	{
	}

	///
	///
	///
	std::string ThemeParameters::getClassName()const
	{
		return "app::params::ThemeParameters";
	}


}
}