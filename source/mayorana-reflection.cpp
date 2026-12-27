// MAYORANA
#define MAYORANA_DISABLE_LOGS
#include "mayorana.h"

// Reflection files
#include "reflection.h"

/* Usage: mayorana-reflection -o <output.h> [-t <types.h> engine|game] [-s <sizes.config> <sizes.h>] [-c <callbacks.cpp>]
 *                            [-a <functions.h> <names.h>] [-u <types.h> <table.cpp>] [-p <project> <mark.h> <module.cpp>]
 *                            <header1.h> [header2.h ...]
 *
 * Parses the headers for MY_STRUCT / MY_ENUM / MY_PROPERTY / MY_FUNCTION and writes the generated metadata (meta_type enum,
 * member and type definitions, all_type_definitions table) to the output file.
 * A MY_FUNCTION() is a box of the blueprints: a reflected struct with its parameters, a bridge that calls it and its row in
 * k_blueprint_functions_reflected (the engine's) or k_game_functions, whose code is apart: k_game_function_code. With
 * REFLECTION_ONLY_FUNCTIONS defined, whoever includes the output gets only what the functions need to be called (their structs, the events'
 * bodies, the bridges): the tests, that compile the game's code but have the engine's reflection.
 * Its pointers are put by whoever calls it: engine_shared_data_t, actor_t, a component, the state of a game mode (MY_STRUCT(GameMode=...)) and the
 * game's, MY_STRUCT(GameState). An event may be of a component, a Data Asset or a game mode (Component=Unit) and have its own code before the blueprints'
 * (Implementation: somebody writes <name>_Implementation).
 * Title="Say a dialog" is how people read a function in the editor: the files and the code only know its name.
 * With -t, the types the structs declare (MY_STRUCT(Component=Health), MY_STRUCT(DataAsset=Dialog)): their enum and names in types.h, and
 * their rows at the end of the output; engine or game says whose (their names and numbers). Without it, declaring a type is an error.
 * With -s, the file of sizes ("sizes { UNIT_CARDS_MAX 8 }"): a #define per size in sizes.h, and every MY_PROPERTY(ConfigSize) array has to
 * name one of them.
 * With -c, the functions the engine calls by themselves: MY_STRUCT(Component=Trap, Callbacks=(Begin, Update)) gives the prototypes of
 * TrapOnBegin and TrapOnUpdate, which somebody writes, and their row; MY_STRUCT(GameMode=Battle, Callbacks=(...)), the same with
 * BattleModeOnBegin, and the game's modes. Without it, asking for one is an error.
 * With -a, the functions marked MY_GAME_API(): their list, ENGINE_API(return type, name, (parameters)), and their names in the game.
 * With -p, of a game: what every one writes the same, with the project's name. PROJECTPHOENIX_API in mark.h; in module.cpp, what it says to the engine when
 * it is loaded (GameApiInfo, GameModuleData, GameImportText) and GameModuleRegister, that its GameInit calls. Only with the tables it has. Of several game
 * modes, one is MY_STRUCT(GameMode=Explore, Default): the one of a level that says none.
 * With -u, the enum marked MY_ENUM(Subsystems): their types and their table.
 * Diagnostics go to stderr. Returns non zero on any error, so a build script can stop. */

internal_f void
print_usage()
{
	fprintf(stderr, "Usage: mayorana-reflection -o <output.h> [-t <types.h> engine|game] [-s <sizes.config> <sizes.h>] [-c <callbacks.cpp>] "
	        "[-a <functions.h> <names.h>] [-u <types.h> <table.cpp>] [-p <project> <mark.h> <module.cpp>] <header1.h> [header2.h ...]\n");
}

/** The generators print to stdout: from here on, to this file. */
internal_f bool
print_to_file(char *path)
{
	if(!freopen(path, "w", stdout))
	{
		fprintf(stderr, "ERROR: could not open %s for writing\n", path);
		return false;
	}
	return true;
}

int main(int arg_num, char** args)
{
	mayorana_init();
	
	char *output_path = 0;
	char *types_path = 0;
	char *sizes_path = 0;
	char *sizes_output_path = 0;
	char *callbacks_path = 0;
	char *api_path = 0;
	char *api_names_path = 0;
	char *subsystem_types_path = 0;
	char *subsystem_table_path = 0;
	char *project = 0;
	char *module_header_path = 0;
	char *module_path = 0;
	u32 declared_side = DeclaredSide_None;
	u32 first_input = 0;
	for(int idx = 1;
		idx < arg_num;
		++idx)
	{
		if((strcmp(args[idx], "-o") == 0) && (idx + 1 < arg_num))
		{
			output_path = args[idx + 1];
			++idx;
		}
		else if((strcmp(args[idx], "-t") == 0) && (idx + 2 < arg_num))
		{
			// The header of types and whose they are.
			types_path = args[idx + 1];
			declared_side = (strcmp(args[idx + 2], "engine") == 0) ? DeclaredSide_Engine :
			                (strcmp(args[idx + 2], "game") == 0) ? DeclaredSide_Game : DeclaredSide_None;
			if(declared_side == DeclaredSide_None)
			{
				print_usage();
				return 1;
			}
			idx += 2;
		}
		else if((strcmp(args[idx], "-s") == 0) && (idx + 2 < arg_num))
		{
			// The file of sizes and the header it becomes.
			sizes_path = args[idx + 1];
			sizes_output_path = args[idx + 2];
			idx += 2;
		}
		else if((strcmp(args[idx], "-c") == 0) && (idx + 1 < arg_num))
		{
			callbacks_path = args[idx + 1];
			++idx;
		}
		else if((strcmp(args[idx], "-a") == 0) && (idx + 2 < arg_num))
		{
			api_path = args[idx + 1];
			api_names_path = args[idx + 2];
			idx += 2;
		}
		else if((strcmp(args[idx], "-u") == 0) && (idx + 2 < arg_num))
		{
			subsystem_types_path = args[idx + 1];
			subsystem_table_path = args[idx + 2];
			idx += 2;
		}
		else if((strcmp(args[idx], "-p") == 0) && (idx + 3 < arg_num))
		{
			project = args[idx + 1];
			module_header_path = args[idx + 2];
			module_path = args[idx + 3];
			idx += 3;
		}
		else
		{
			first_input = idx;
			break;
		}
	}
	
	if(!output_path || (first_input == 0) || (project && ((declared_side != DeclaredSide_Game) || !callbacks_path)))
	{
		print_usage();
		return 1;
	}
	
	// Generates internal data for reflected types, in the order the headers are given.
	for(int idx = first_input;
		idx < arg_num;
		++idx)
	{
		// read_file_and_add_null_at_end does not report a missing file, check it here.
		FILE *input = fopen(args[idx], "rb");
		if(!input)
		{
			fprintf(stderr, "ERROR: could not open %s\n", args[idx]);
			return 1;
		}
		fclose(input);
		
		if(gather_metadata_for_reflected(args[idx]) != 0)
		{
			fprintf(stderr, "ERROR: could not read %s\n", args[idx]);
			return 1;
		}
	}
	
	check_declared_types(declared_side);
	check_member_types();
	check_member_assets();
	check_functions(declared_side);
	check_callbacks(declared_side, callbacks_path != 0);
	if(project)
	{
		check_module(project);
	}
	if(subsystem_types_path && !g_subsystems_node)
	{
		fprintf(stderr, "ERROR: no enum is marked MY_ENUM(Subsystems)\n");
		g_reflection_error_count++;
	}
	if(sizes_path)
	{
		read_config_sizes(sizes_path);
	}
	check_config_sizes(sizes_path != 0, sizes_path);
	if(g_reflection_error_count > 0)
	{
		fprintf(stderr, "ERROR: %u reflection errors, nothing generated\n", g_reflection_error_count);
		return 1;
	}
	
	if(!print_to_file(output_path))
	{
		return 1;
	}
	
	printf("/* GENERATED by mayorana-reflection. Do not edit: it is rebuilt on every build. */\n");
	
	// Once the data is gathered, we generate it here in the correct order.
	printf("\n#ifndef REFLECTION_ONLY_FUNCTIONS\n");
	generate_meta_enum_for_reflected();
	generate_basic_types_definition();
	printf("\n#endif // REFLECTION_ONLY_FUNCTIONS\n\n");
	generate_function_structs(); // before generate_member_definition_for_reflected, which turns the members round
	printf("\n#ifndef REFLECTION_ONLY_FUNCTIONS\n");
	generate_member_definition_for_reflected(declared_side);
	generate_type_definition_for_reflected();
	generate_type_definition_table();
	if(types_path)
	{
		generate_declared_types_table(declared_side);
	}
	printf("\n#endif // REFLECTION_ONLY_FUNCTIONS\n");
	generate_function_events(declared_side);
	generate_function_bridges(declared_side);
	printf("\n#ifndef REFLECTION_ONLY_FUNCTIONS\n");
	generate_functions_table(declared_side);
	printf("\n#endif // REFLECTION_ONLY_FUNCTIONS\n");
	// Then each of the others, in its own file.
	if(types_path)
	{
		if(!print_to_file(types_path))
		{
			return 1;
		}
		generate_declared_types_header(declared_side);
	}
	if(sizes_path)
	{
		if(!print_to_file(sizes_output_path))
		{
			return 1;
		}
		generate_config_sizes_header(sizes_path);
	}
	if(callbacks_path)
	{
		if(!print_to_file(callbacks_path))
		{
			return 1;
		}
		generate_callbacks(declared_side);
	}
	if(api_path)
	{
		if(!print_to_file(api_path))
		{
			return 1;
		}
		generate_api_functions();
		if(!print_to_file(api_names_path))
		{
			return 1;
		}
		generate_api_names();
	}
	if(project)
	{
		if(!print_to_file(module_header_path))
		{
			return 1;
		}
		generate_module_header(project);
		if(!print_to_file(module_path))
		{
			return 1;
		}
		generate_module(project);
	}
	if(subsystem_types_path)
	{
		if(!print_to_file(subsystem_types_path))
		{
			return 1;
		}
		generate_subsystems(false);
		if(!print_to_file(subsystem_table_path))
		{
			return 1;
		}
		generate_subsystems(true);
	}
	
	fclose(stdout);
	return 0;
}
