/* date = January 8th 2026 7:19 pm */

#include "reflection_includes.h"
#include <cstring>

//////////////////////
/*
 * This is a reflection system that is created for my personal use, so I can inspect any struct or class fields and use them as
 * generated metadata for different pruposes.
*/
//////////////////////

//////////////
// Basic types the the reflection system supports
// IMPORTANT: This has to be equal to the primitive_meta_type enum @see: reflection_includes.h, since the fields has to match, we need to know about this primitives at this libs compile time
// to generically know how to print "mayorana.h" primitives and data structures.
//
char* basic_meta_types [] = 
{
	"u8", 
	"u16", 
	"u32", 
	"u64", 
	"s8", 
	"s16", 
	"s32", 
	"s64", 
	"f32", 
	"f64", 
	"bool",	
};

struct meta_node;

/* Where something is written, for the errors: "source/game/battle/battle_units.h:12: ERROR: ...". */
struct source_place
{
	char *file; // 0 = nowhere (what the tool makes itself)
	u32 line;   // from 1
};

struct member_node
{
	source_place place;
	char* type;
	char* name;
	u32 name_len;
	u32 flags;
	char* array_size; // a fixed array (cards[UNIT_CARDS_MAX]): what is between its brackets; 0 if it is not one
	bool b_config_size; // MY_PROPERTY(ConfigSize): array_size is a name of the file of sizes (-s), which the tool defines
	char *asset_name; // the class of asset it can only be: MY_PROPERTY(Asset=Sound), or Assets= of its function; 0 = any (print_asset_type)
	
	member_node *next;
};

/* What MY_STRUCT(Component=Health) / MY_STRUCT(DataAsset=Dialog) declares: a type of the engine or of a game, numbered and named in the
 * header of types (-t) and its row in the reflection. */
enum enum_declared_kind
{
	DeclaredKind_None,
	DeclaredKind_Component, // data in an actor
	DeclaredKind_DataAsset, // data in its own file
	DeclaredKind_GameMode,  // the state of a game mode (a game's only): not reflected, its members are nobody's business
	DeclaredKind_GameState, // MY_STRUCT(GameState), the state of the whole game: one, without a name, and not reflected either
};

/* Whose types the header of types (-t) writes: their names and numbers. */
enum enum_declared_side
{
	DeclaredSide_None,   // no -t: a declared type is an error
	DeclaredSide_Engine, // its components: ComponentType_<Name> from 1, component_<Name>_t, k_component_types_reflected
	DeclaredSide_Game,   // its types: GameType_<Name> from GAME_TYPE_FIRST, game_component_<Name>_t / asset_<Name>_t, k_game_types
};

/// linked list to generate the ClassMeta_enum
struct meta_node
{
	source_place place; // of its name
	char* name;
	member_node *member;
	u32 declared_kind;   // enum_declared_kind
	char *declared_name; // its word in the files ("Health"); 0 if it declares nothing
	char *import_extension; // Import=(txt, dialogs): made from the .txt of data/dialogs/; 0 = from no text
	char *import_folder;
	
	meta_node* next;
	meta_node* prev;
	
	// Used to determine if this is  a class, struct or enum.
	u32 flags;
	
	// Special for Enums
	char* size_string;
	u32 size_string_len;
};


struct callbacks_node;

/* Who gives a pointer that a function asks for: its struct says it. */
enum enum_given_kind
{
	GivenKind_Unknown,    // nobody: an error
	GivenKind_Call,       // blueprint_call_t: a Latent's only
	GivenKind_SharedData, // engine_shared_data_t
	GivenKind_Actor,      // actor_t: the one its box is about
	GivenKind_Component,  // MY_STRUCT(Component=...): that actor's
	GivenKind_DataAsset,  // MY_STRUCT(DataAsset=...): in an event of its class, whoever says it; in the rest, the one picked in its box, read
	GivenKind_GameMode,   // MY_STRUCT(GameMode=...): the state of that mode, while it is the one in use
	GivenKind_GameState,  // MY_STRUCT(GameState)
	GivenKind_Memory,     // blueprint_memory_t: what the blueprint keeps for whoever runs it (the engine's functions only: a game does not have the type)
	GivenKind_Widget,     // widget_t: the one whose blueprint it is (the engine's functions only, too)
};

struct given_node
{
	char *type;
	char *name;
	u32 kind; // enum_given_kind, set when everything is parsed (check_functions)

	given_node *next;
};

/* One of MY_FUNCTION(Assets=(dialog=Dialog)): this parameter can only be an asset of this class. */
struct function_asset_node
{
	char *parameter;
	char *class_name;

	function_asset_node *next;
};

/* One of MY_FUNCTION(Required=(amount)): this parameter at zero is a mistake (MemberFlag_IsRequired). */
struct function_required_node
{
	char *parameter;

	function_required_node *next;
};

/* A function marked MY_FUNCTION(): a box of the blueprints. Its parameters are a reflected struct like any other, function_<name>_t, that
 * the tool writes (its meta_node goes in the list with the rest). */
struct function_node
{
	source_place place;     // of its MY_FUNCTION
	char *name;
	char *help;             // the comment above it, in one line; "" = none
	given_node *given;      // its pointers, in order: whoever calls it puts them (parse_function_parameters, check_functions)
	u32 of_kind;            // MY_FUNCTION(Event, Component=Unit), (Event, DataAsset=Quest), (Event, GameMode=Battle): enum_declared_kind, None = any actor's
	char *of_name;          // that name; 0 = of any game mode: (Event, GameMode)
	meta_node *of_class;    // that struct; for the rest, its component (the pointer to one). Found when everything is parsed
	callbacks_node *game_mode; // the mode whose state it asks for; 0 = none
	bool b_actor;           // it asks for its actor
	bool b_widget;          // it asks for its widget. An event: only that widget's blueprint hears it
	bool b_implementation;  // MY_FUNCTION(Event, Implementation): somebody writes <name>_Implementation, called before the blueprints
	meta_node *parameters;  // its struct; 0 = it has none
	bool b_question;        // it returns b32
	char *result_type;      // it returns this, for the parameters of others; 0 = void, b32, or an event
	bool b_latent;          // MY_FUNCTION(Latent)
	bool b_pure;            // MY_FUNCTION(Pure): it only looks and calculates: a value, asked for when it is needed. Without it, one that gives something does something too
	bool b_event;           // MY_FUNCTION(Event): the tool writes its body
	function_asset_node *assets; // MY_FUNCTION(Assets=(dialog=Dialog))
	function_required_node *required; // MY_FUNCTION(Required=(amount))
	char *title;            // MY_FUNCTION(Title="Say a dialog"): how people read it; 0 = its name
	char *category;         // MY_FUNCTION(Category=Credits): the group it is found in; 0 = its class
	u32 loaded_count;       // its pointers to Data Assets: they are the first members of its struct, a soft_asset_t each. Of an event, 1 if its
	                        // Data Asset has Inputs: the object it is about, an object_handle_t

	function_node *next;
};

function_node *first_function_node = 0;
function_node *last_function_node = 0;

/* What a MY_STRUCT( ... ) or a MY_ENUM( ... ) says between its parentheses. */
#define CALLBACKS_MAX 8
#define IMPORT_WORDS  2
struct reflection_params
{
	source_place place;
	u32 flags;           // type_flag
	u32 declared_kind;   // enum_declared_kind
	char *declared_name; // its word in the files
	char *callbacks[CALLBACKS_MAX]; // Callbacks=(Begin, Update): the ones it asks for
	u32 callback_count;
	char *import_words[IMPORT_WORDS]; // Import=(txt, dialogs): the extension of the texts and their folder
	u32 import_word_count;            // 0 = it is made from no text
	bool b_subsystems;   // MY_ENUM(Subsystems): each value is a subsystem of the engine
	char *given;         // Given=Config: the one the engine starts by itself
	bool b_default;      // MY_STRUCT(GameMode=Explore, Default): the mode of a level that says none
};

/* A struct whose functions the engine calls by themselves (-c), and every game mode. */
struct callbacks_node
{
	source_place place;
	char *struct_name;
	u32 declared_kind;
	char *declared_name;
	char *callbacks[CALLBACKS_MAX];
	u32 callback_count;
	bool b_default; // a game mode: the one of a level that says none

	callbacks_node *next;
};

callbacks_node *first_callbacks_node = 0;
callbacks_node *last_callbacks_node = 0;

char *g_game_state_struct = 0; // the one marked MY_STRUCT(GameState), 0 = none
source_place g_game_state_place = {};

/* A function marked MY_GAME_API(): the game may call it. */
struct api_function_node
{
	char *return_type;
	char *name;
	char *parameters; // with its parentheses, in one line

	api_function_node *next;
};

api_function_node *first_api_function_node = 0; // sorted by name: the list does not depend on the order of the files

struct meta_node;
meta_node *g_subsystems_node = 0; // the enum marked MY_ENUM(Subsystems)
char *g_subsystem_given = 0;      // its Given=

// Errors found while parsing. The tool returns a non zero exit code if any, so the build stops.
u32 g_reflection_error_count = 0;

meta_node* current_meta_node; // this is the node that we will use to create the enum for all the MetaTypes later on when finished parsing.
u32 meta_idx_counter = 0;

/////////////

struct flag_name
{
	u32 flag;
	char *name;
};

global const flag_name MemberFlagNames[] =
{
	{ MemberFlag_IsPointer, "MemberFlag_IsPointer" },
	{ MemberFlag_IsEnum, "MemberFlag_IsEnum" },
	{ MemberFlag_IsEnumField, "MemberFlag_IsEnumField" },
	{ MemberFlag_IsArray, "MemberFlag_IsArray" },
	{ MemberFlag_IsRequired, "MemberFlag_IsRequired" },
	{ MemberFlag_IsInput, "MemberFlag_IsInput" },
};

global flag_name TypeFlagNames[] = 
{
	
	{TypeFlag_IsEnum, "TypeFlag_IsEnum"},
	{TypeFlag_IsStruct, "TypeFlag_IsStruct"},
	{TypeFlag_IsClass, "TypeFlag_IsClass"},
};


enum enum_token_type
{
	Token_Unknown,
	
	Token_OpenParen,
	Token_Coma,
	Token_Point,
	Token_Colon,
	Token_CloseParen,
	Token_Semicolon,
	Token_Asterisk,
	Token_OpenBracket,
	Token_CloseBracket,
	Token_OpenBraces,
	Token_CloseBraces,
	Token_Equals,
	
	Token_String,
	Token_Identifier,
	
	Token_EndOfStream,
};


struct token
{
	enum_token_type type;
	u32 text_len;
	char *text;
};

struct tokenizer
{
	char *at;
	char *begin; // of the file
	char *file;  // its path, as the tool was given it
};

/** Where the last token that was read is. */
internal_f source_place
tokenizer_place(tokenizer *_tokenizer)
{
	source_place place = { _tokenizer->file, 1 };
	for(char *at = _tokenizer->begin;
		at < _tokenizer->at;
		++at)
	{
		place.line += ((at[0] == '\n') && (at + 1 < _tokenizer->at)) ? 1 : 0;
	}
	return place;
}

/** An error, to stderr: where, and what. The tool generates nothing and the build stops (g_reflection_error_count). */
internal_f void
report_error(source_place place, char *format, ...)
{
	if(place.file)
	{
		fprintf(stderr, "%s:%u: ", place.file, place.line);
	}
	fprintf(stderr, "ERROR: ");
	va_list arguments;
	va_start(arguments, format);
	vfprintf(stderr, format, arguments);
	va_end(arguments);
	fprintf(stderr, "\n");
	g_reflection_error_count++;
}

inline bool 
is_white_space(char c)
{
	bool result = ((c == ' ') ||
				   (c == '\t') ||
				   (c == '\n') ||
				   (c == '\r'));
	
	return result;
}

// In this case the match has the \0 operator at the end, but not the _token->text data, since it is a buffer with a lenght based on a bigger text buffer.
global_f bool
token_equals(token _token, char *match)
{	
	char* at = match;
	for(u32 idx = 0;
		idx < _token.text_len;
		++idx, ++at)
	{
		if((*at == 0) ||
		   (_token.text[idx] != *at))
		{
			return false;
		}
	}
	
	bool result = (*at == 0);	
	return result;	
}


global_f token
get_token(tokenizer *_tokenizer);  

internal_f bool 
token_is_property_reflected(token _token)
{
	bool result = token_equals(_token, "MY_PROPERTY");
	return result;
}


internal_f bool
token_is_reflected(token _token, tokenizer *_tokenizer)
{
	bool result = token_equals(_token, "MY_CLASS")
		|| token_equals(_token, "MY_STRUCT")
		|| token_equals(_token, "MY_ENUM");
	
	return result;
}

internal_f bool
require_token(tokenizer *_tokenizer, enum_token_type _type)
{
	token this_token = get_token(_tokenizer);
	bool result = this_token.type == _type;
	
	return result;
}


/** The text of a token, on its own: the token points into the file's text, that goes. */
internal_f char*
copy_token_text(token _token)
{
	char *text = (char*)malloc(_token.text_len + 1);
	memcpy(text, _token.text, _token.text_len);
	text[_token.text_len] = 0;
	return text;
}

/** "=(Begin, Update)", after the word Callbacks or Import: up to max words. False if it is not that. */
internal_f bool
parse_words(tokenizer *_tokenizer, char **words, u32 max, u32 *count)
{
	if((get_token(_tokenizer).type != Token_Equals) || (get_token(_tokenizer).type != Token_OpenParen))
	{
		return false;
	}
	for(;;)
	{
		token word_token = get_token(_tokenizer);
		if((word_token.type != Token_Identifier) || (*count == max))
		{
			return false;
		}
		words[(*count)++] = copy_token_text(word_token);
		token after_token = get_token(_tokenizer);
		if(after_token.type == Token_CloseParen)
		{
			return true;
		}
		if(after_token.type != Token_Coma)
		{
			return false;
		}
	}
}

/** What goes with a parameter the tool does not know, "=Something" or "=(a, b)": said already with its name, once is enough. */
internal_f void
skip_unknown_value(tokenizer *_tokenizer)
{
	tokenizer peek = *_tokenizer;
	if(get_token(&peek).type != Token_Equals)
	{
		return;
	}
	token value_token = get_token(&peek);
	if(value_token.type == Token_CloseParen)
	{
		return; // "=)": the end of the mark, not of a list
	}
	bool b_list = (value_token.type == Token_OpenParen);
	while(b_list && *peek.at)
	{
		b_list = (get_token(&peek).type != Token_CloseParen);
	}
	*_tokenizer = peek;
}

/** The words that say what a struct is, MY_STRUCT(Component=Unit), and whose an event is, MY_FUNCTION(Event, Component=Unit): enum_declared_kind. */
internal_f u32
declared_kind_of_word(token _token)
{
	return token_equals(_token, "Component") ? DeclaredKind_Component :
	       token_equals(_token, "DataAsset") ? DeclaredKind_DataAsset :
	       token_equals(_token, "GameMode") ? DeclaredKind_GameMode : DeclaredKind_None;
}

/** The same the other way round, for the errors. */
internal_f char*
declared_kind_word(u32 kind)
{
	return (char*)((kind == DeclaredKind_Component) ? "Component" : (kind == DeclaredKind_DataAsset) ? "DataAsset" : "GameMode");
}

/** What MY_STRUCT( ... ) says, up to its ')', separated by commas: "CustomPrinter" (a flag); "Component=<Name>", "DataAsset=<Name>" or
 * "GameMode=<Name>" (the type it declares); "Callbacks=(<Word>, ...)" (its functions that the engine calls);
 * "Import=(<extension>, <folder>)" (the texts it can be made from). And MY_ENUM( ... ):
 * "Subsystems", "Given=<Name>". The struct's name is not read yet: the errors say the parameter. */
internal_f void
parse_reflection_params(tokenizer *_tokenizer, reflection_params *params)
{
	*params = {};
	params->place = tokenizer_place(_tokenizer);
	for(;;)
	{
		// The end of the parameters; the commas between them say nothing.
		token this_token = get_token(_tokenizer);
		if((this_token.type == Token_CloseParen)
		   || (this_token.type == Token_EndOfStream))
		{
			break;
		}
		if(this_token.type != Token_Identifier)
		{
			continue;
		}

		// Each parameter by its name; one the tool does not know is an error, not something silently ignored.
		u32 kind = declared_kind_of_word(this_token);
		bool b_given = token_equals(this_token, "Given");
		if(token_equals(this_token, "CustomPrinter"))
		{
			params->flags |= TypeFlag_HasCustomPrinter;
		}
		else if(token_equals(this_token, "GameState"))
		{
			if(params->declared_kind != DeclaredKind_None)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_STRUCT(...) declares two types (%s and GameState): one per struct", params->declared_name);
			}
			params->declared_kind = DeclaredKind_GameState;
			params->declared_name = (char*)"GameState";
		}
		else if(token_equals(this_token, "Default"))
		{
			params->b_default = true;
		}
		else if(token_equals(this_token, "Subsystems"))
		{
			params->b_subsystems = true;
		}
		else if(token_equals(this_token, "Callbacks"))
		{
			if(!parse_words(_tokenizer, params->callbacks, CALLBACKS_MAX, &params->callback_count))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"Callbacks= is a list: Callbacks=(Begin, Update)");
				return;
			}
		}
		else if(token_equals(this_token, "Import"))
		{
			if(!parse_words(_tokenizer, params->import_words, IMPORT_WORDS, &params->import_word_count) ||
			   (params->import_word_count != IMPORT_WORDS))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"Import= is the extension of the texts and their folder in data/: Import=(txt, dialogs)");
				return;
			}
		}
		else if((kind != DeclaredKind_None) || b_given)
		{
			// "=<Name>": the word in the files, copied. One type per struct. Only looked at until it is right: a missing name does not eat
			// the ')' and the struct after it.
			tokenizer peek = *_tokenizer;
			token equals_token = get_token(&peek);
			token name_token = get_token(&peek);
			if((equals_token.type != Token_Equals) || (name_token.type != Token_Identifier))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_STRUCT(%.*s=...) needs the name of the type after the '='", this_token.text_len, this_token.text);
				continue;
			}
			*_tokenizer = peek;
			if(b_given)
			{
				params->given = copy_token_text(name_token);
				continue;
			}
			if(params->declared_kind != DeclaredKind_None)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_STRUCT(...) declares two types (%s and %.*s): one per struct", params->declared_name,
				        name_token.text_len, name_token.text);
				continue;
			}
			params->declared_kind = kind;
			params->declared_name = copy_token_text(name_token);
		}
		else
		{
			report_error(tokenizer_place(_tokenizer), (char*)"unknown MY_STRUCT parameter \"%.*s\" (Component=, DataAsset=, GameMode=, GameState, Default, Callbacks=(), Import=(), CustomPrinter)",
			             this_token.text_len, this_token.text);
			skip_unknown_value(_tokenizer);
		}
	}
}


internal_f void 
tokenizer_move_to(tokenizer *_tokenizer, enum_token_type target_token)
{
	bool moving = true;
	while((_tokenizer->at != 0) && (moving))
	{
		token this_token = get_token(_tokenizer);
		if(this_token.type == target_token)
		{
			moving = false;
			break;
		}
	}
	
	if(moving)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"tried to go to %d token type but failed", target_token);
	}	
}


/** What MY_PROPERTY( ... ) says about its member, up to its ')': "enum" (a flag), "ConfigSize" (its array's size is in the file of
 * sizes), "Required" (a flag: zero is a mistake), "Input" (a flag: who creates an object of it can say another value), "Asset=<Class>" (the only
 * class its soft_asset_t can be: check_member_assets), separated by commas. */
internal_f void
parse_member_params(tokenizer *_tokenizer, char *struct_name, u32 *member_flags, bool *b_config_size, char **asset_name)
{
	*b_config_size = false;
	*asset_name = 0;
	for(;;)
	{
		token this_token = get_token(_tokenizer);

		// The end of the parameters.
		if((this_token.type == Token_CloseParen)
		   || (this_token.type == Token_EndOfStream))
		{
			break;
		}

		// The '(' and the commas between parameters say nothing.
		if(this_token.type != Token_Identifier)
		{
			continue;
		}

		// Each parameter by its name; one the tool does not know is an error, not something silently ignored.
		if(token_equals(this_token, "enum"))
		{
			(*member_flags) |= MemberFlag_IsEnum;
		}
		else if(token_equals(this_token, "Required"))
		{
			(*member_flags) |= MemberFlag_IsRequired;
		}
		else if(token_equals(this_token, "Input"))
		{
			(*member_flags) |= MemberFlag_IsInput;
		}
		else if(token_equals(this_token, "ConfigSize"))
		{
			*b_config_size = true;
		}
		else if(token_equals(this_token, "Asset"))
		{
			tokenizer peek = *_tokenizer; // only looked at until it is right: a missing name does not eat the ')'
			token equals_token = get_token(&peek);
			token class_token = get_token(&peek);
			if((equals_token.type != Token_Equals) || (class_token.type != Token_Identifier))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"%s: MY_PROPERTY(Asset=...) needs a class of asset after the '=': Asset=Sound", struct_name);
				continue;
			}
			*_tokenizer = peek;
			*asset_name = copy_token_text(class_token);
		}
		else
		{
			report_error(tokenizer_place(_tokenizer), (char*)"%s: unknown MY_PROPERTY parameter \"%.*s\" (Required, Input, Asset=, ConfigSize, enum)", struct_name, this_token.text_len, this_token.text);
			skip_unknown_value(_tokenizer);
		}
	}
}


internal_f void 
skip_member(tokenizer *_tokenizer)
{
	tokenizer_move_to(_tokenizer, Token_Semicolon);
}

internal_f void
get_member_flags_string(u32 flags, char *buffer)
{
	buffer[0] = 0;
	char *at = buffer;
	
	for(int i = 0;
		i < ArrayCount(MemberFlagNames);
		++i)
	{
		if(flags & MemberFlagNames[i].flag)
		{
			// Something written already: a bitwise or before the next one.
			if(buffer[0] != 0)
			{
				strcat(at, " | ");
			}
			
			strcat(at, MemberFlagNames[i].name);
		}
	}
}

internal_f void
get_type_flags_string(u32 flags, char* buffer)
{
	buffer[0] = 0;
	char *at = buffer;
	
	for(int i = 0;
		i < ArrayCount(TypeFlagNames);
		++i)
	{
		if(flags & TypeFlagNames[i].flag)
		{
			// Something written already: a bitwise or before the next one.
			if(buffer[0] != 0)
			{
				strcat(at, " | ");
			}
			
			strcat(at, TypeFlagNames[i].name);
		}
	}	
}

internal_f bool
member_has_flag(member_node *node, member_flag flag)
{
	return node->flags & flag;
}


// TODO: Change this to Parsing or somethig
/** After a member's name: "[<size>]" if it is a fixed array. Its size as written (a number or a name), copied; 0 if it is not an array.
 * Read as text up to the ']': the tokenizer has no numbers. Errors: "[]", an array of arrays. */
internal_f char*
parse_member_array_size(tokenizer *_tokenizer, char *struct_name, char *member_name)
{
	tokenizer peek = *_tokenizer;
	if(get_token(&peek).type != Token_OpenBracket)
	{
		return 0;
	}

	// What is between the brackets, without its spaces.
	char *at = peek.at;
	while(*at && (*at != ']'))
	{
		++at;
	}
	char *begin = peek.at;
	char *end = at;
	while((begin < end) && ((*begin == ' ') || (*begin == '\t')))
	{
		++begin;
	}
	while((end > begin) && ((end[-1] == ' ') || (end[-1] == '\t')))
	{
		--end;
	}
	if(*at != ']')
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s::%s: its '[' has no ']'", struct_name, member_name);
		return 0;
	}
	_tokenizer->at = at + 1;
	if(begin == end)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s::%s[]: an array needs its size between the brackets", struct_name, member_name);
		return 0;
	}

	// One dimension: an array of arrays is a struct with an array inside.
	tokenizer after = *_tokenizer;
	if(get_token(&after).type == Token_OpenBracket)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s::%s: an array of arrays cannot be reflected (an array of a struct with an array inside can)",
		        struct_name, member_name);
	}

	u32 length = (u32)(end - begin);
	char *array_size = (char*)malloc(length + 1);
	snprintf(array_size, length + 1, "%.*s", length, begin);
	return array_size;
}

/** What a reflected array may be: of values (not of pointers), not a list, and ConfigSize only with a name between its brackets. */
internal_f void
check_member_array(char *struct_name, member_node *member)
{
	if(member->b_config_size && !member->array_size)
	{
		report_error(member->place, (char*)"%s::%s: ConfigSize is for an array", struct_name, member->name);
	}
	if(!member->array_size)
	{
		return;
	}
	if(member->flags & MemberFlag_IsPointer)
	{
		report_error(member->place, (char*)"%s::%s: an array of pointers cannot be reflected (a pointer is not saved)", struct_name, member->name);
	}
	char first = member->array_size[0];
	bool b_name = ((first >= 'a') && (first <= 'z')) || ((first >= 'A') && (first <= 'Z')) || (first == '_');
	if(member->b_config_size && !b_name)
	{
		report_error(member->place, (char*)"%s::%s[%s]: ConfigSize needs the name of a size, not a number", struct_name, member->name,
		        member->array_size);
	}
}

internal_f void
generate_member_definition(tokenizer *_tokenizer, token _struct_type_token, meta_node *_struct_meta)
{	
	for(;;)
	{
		token this_token = get_token(_tokenizer);
		if(this_token.type == Token_CloseBraces)
		{
			break;
		}
		else
		{
			// Checking if the field is reflected MY_PROPERTY 
			if(token_is_property_reflected(this_token))
			{
				// getting the token type token in here.
				u32 member_flags = 0;
				bool b_config_size = false;
				char *struct_name = _struct_meta ? _struct_meta->name : (char*)"?";
				char *asset_name = 0;
				parse_member_params(_tokenizer, struct_name, &member_flags, &b_config_size, &asset_name);
				
				token member_type_token = get_token(_tokenizer);
				
				bool parsing = true;
				while(parsing)
				{
					token this_token = get_token(_tokenizer);
					
					if((token_equals(this_token, "static")) ||
					   (token_equals(this_token, "const")) || 
					   (token_equals(this_token, "constexpr")))
					{
						// baiscally if we encounter one of this identifers, we just return sice we are not parsing: "static", "consts" or "constexpr"
						parsing = false;
						skip_member(_tokenizer);
						break;
					}
					
					switch(this_token.type)
					{			
						case Token_Asterisk:
						{
							member_flags |= MemberFlag_IsPointer;
							
						}break;
						
						
						// MEMBER NODE ORDER IN MEMORY: member3->member2->member1
						case Token_Identifier:
						{
														
							// name cpy
							member_node *this_member = (member_node*)malloc(sizeof(member_node));
							*this_member = {};
							this_member->place = tokenizer_place(_tokenizer);
							this_member->next = 0;
							this_member->name = (char*)malloc(this_token.text_len + 1);
							snprintf(this_member->name, this_token.text_len + 1, "%s", this_token.text);
							
							
							// type cpy
							this_member->type = (char*)malloc(member_type_token.text_len + 1);
							snprintf(this_member->type, member_type_token.text_len + 1, "%s", member_type_token.text);
							
							this_member->flags = member_flags;
							this_member->b_config_size = b_config_size;
							this_member->asset_name = asset_name;

							// A fixed array: "[<size>]" after its name.
							this_member->array_size = parse_member_array_size(_tokenizer, struct_name, this_member->name);
							if(this_member->array_size)
							{
								this_member->flags |= MemberFlag_IsArray;
							}
							check_member_array(struct_name, this_member);
							
							if(_struct_meta)
							{
								member_node *current_membe_node = _struct_meta->member;
								
								if(current_membe_node)
								{
									this_member->next = current_membe_node;
								}
								
								_struct_meta->member = this_member;								
							}
							
							
						}break;
						
						case Token_Semicolon:
						case Token_EndOfStream:
						{
							parsing = false;
							
						}break;
						
					}
				}													
			}
		}
	}	
	
}


// TODO: Change this to Parsing or somethig
internal_f void
generate_enum_type_definition(tokenizer *_tokenizer, token enum_type_token, meta_node *_meta_node)
{	
	// we can support the :u32.. enums or not, for now we are flexible	
	
	bool b_default_enum_size = false;
	char default_enum_type_size [3] = "u8";
	if(!require_token(_tokenizer, Token_Colon))
	{
		// Its first value would be lost, and its size is not ours to guess.
		report_error(tokenizer_place(_tokenizer), (char*)"the enum %.*s needs its type: enum %.*s : u32", enum_type_token.text_len, enum_type_token.text,
		        enum_type_token.text_len, enum_type_token.text);
		b_default_enum_size = true;
		
		
		u8 string_size = sizeof(default_enum_type_size);
		_meta_node->size_string = (char*)malloc(string_size + 1);		
		_meta_node->size_string_len = string_size;
		bytes_copy(_meta_node->size_string, default_enum_type_size, string_size + 1);
		
		
		_meta_node->size_string[string_size] = 0;
	}
	
	
	// mabye for later sizeof(token_type)
	token enum_size_token = get_token(_tokenizer);
	
	if(!b_default_enum_size)
	{
		// Own copy: the token points into the file buffer, which is scratch memory freed after this file.
		_meta_node->size_string = (char*)malloc(enum_size_token.text_len + 1);
		memcpy(_meta_node->size_string, enum_size_token.text, enum_size_token.text_len);
		_meta_node->size_string[enum_size_token.text_len] = 0;
		_meta_node->size_string_len = enum_size_token.text_len;
	}
	
	
	
	bool parsing = true;
	while(parsing)
	{
		token this_token = get_token(_tokenizer);
		if(this_token.type == Token_CloseBraces)
		{
			parsing = false;
			break;
		}
		else
		{			
			// Checking if the token we are about to parse is reflected, if it is, then we parse it
			
			// getting the token type token in here.
			u32 member_flags = 0;
			
			// TODO: add member metadata.
			//	parse_member_params(_tokenizer, &member_flags);								
			switch(this_token.type)
			{															
				// MEMBER NODE ORDER IN MEMORY: member3->member2->member1
				case Token_Identifier:
				{
					
					member_flags |= MemberFlag_IsEnumField;
					// name cpy
					member_node *this_member = (member_node*)malloc(sizeof(member_node));
							*this_member = {};
							this_member->place = tokenizer_place(_tokenizer);
					this_member->next = 0;
					this_member->array_size = 0;
					this_member->b_config_size = false;
					this_member->name = (char*)malloc(this_token.text_len + 1);
					snprintf(this_member->name, this_token.text_len + 1, "%s", this_token.text);
					
					
					// this is the type of the current member of the enum, we will treat it as the same size as the enum size
					this_member->type = (char*)malloc(b_default_enum_size ? sizeof(default_enum_type_size) : enum_type_token.text_len + 1);
					
					snprintf(this_member->type, 
							 b_default_enum_size ? sizeof(default_enum_type_size) : enum_size_token.text_len + 1,
							 "%s", 
							 b_default_enum_size ? default_enum_type_size : enum_size_token.text);
					
					this_member->flags = member_flags;							
					
					if(_meta_node)
					{
						member_node *current_membe_node = _meta_node->member;
						
						if(current_membe_node)
						{
							this_member->next = current_membe_node;
						}
						
						_meta_node->member = this_member;
					}
					
					
				}break;
				
				case Token_EndOfStream:
				{
					parsing = false;
					
				}break;				
			}																			
		}
	}	
	
}


internal_f void
parse_enum(tokenizer *this_tokenizer)
{
	token enum_type_token = get_token(this_tokenizer);
	
	meta_node* new_meta_node = new meta_node();
	new_meta_node->place = tokenizer_place(this_tokenizer);
	new_meta_node->flags = 0;
	new_meta_node->size_string = 0;
	new_meta_node->next = 0;
	new_meta_node->prev = current_meta_node;
	new_meta_node->name = (char*)malloc(enum_type_token.text_len + 1);
	new_meta_node->name[0] = 0;
	memcpy(new_meta_node->name, enum_type_token.text, enum_type_token.text_len);
	new_meta_node->name[enum_type_token.text_len] = 0;
	
	new_meta_node->flags |= TypeFlag_IsEnum;
	
	if(!current_meta_node)
	{
		current_meta_node = new_meta_node;
	}
	else
	{
		current_meta_node->next = new_meta_node;
		current_meta_node = new_meta_node;
	}	
	
	generate_enum_type_definition(this_tokenizer, enum_type_token, current_meta_node);				
}




/** In the order they are parsed. A game mode's word is only its own. */
internal_f void
add_callbacks_node(char *struct_name, reflection_params *params)
{
	callbacks_node *node = (callbacks_node*)malloc(sizeof(callbacks_node));
	*node = {};
	node->place = params->place;
	node->struct_name = struct_name;
	node->declared_kind = params->declared_kind;
	node->declared_name = params->declared_name;
	node->callback_count = params->callback_count;
	node->b_default = params->b_default;
	for(u32 idx = 0;
		idx < params->callback_count;
		++idx)
	{
		node->callbacks[idx] = params->callbacks[idx];
	}
	for(callbacks_node *other = first_callbacks_node;
		other;
		other = other->next)
	{
		if((node->declared_kind == DeclaredKind_GameMode) && (other->declared_kind == DeclaredKind_GameMode) &&
		   (strcmp(other->declared_name, node->declared_name) == 0))
		{
			report_error(params->place, (char*)"%s and %s both declare the game mode %s", other->struct_name, struct_name, node->declared_name);
		}
	}
	if(last_callbacks_node)
	{
		last_callbacks_node->next = node;
	}
	else
	{
		first_callbacks_node = node;
	}
	last_callbacks_node = node;
}

// TODO: in the future we will set this to be serializable only the MY_PROPERTY() fields
internal_f void
parse_struct(tokenizer *_tokenizer, reflection_params *params)
{
	token struct_type_token = get_token(_tokenizer);
	u32 declared_kind = params->declared_kind;
	char *declared_name = params->declared_name;

	// Only what has a file of its own is made from a text.
	if((params->import_word_count > 0) && (declared_kind != DeclaredKind_DataAsset))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%.*s has Import=, and it is not a Data Asset: only MY_STRUCT(DataAsset=...) is made from a text",
		        struct_type_token.text_len, struct_type_token.text);
	}

	if(params->b_default && (declared_kind != DeclaredKind_GameMode))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%.*s is Default, and it is not a game mode: only MY_STRUCT(GameMode=...) is", struct_type_token.text_len,
		             struct_type_token.text);
	}

	// The state of the game: only its name is used, by the functions that ask for it.
	if(declared_kind == DeclaredKind_GameState)
	{
		if(params->callback_count > 0)
		{
			report_error(tokenizer_place(_tokenizer), (char*)"MY_STRUCT(GameState) has no callbacks: the game's are its exports");
		}
		char *struct_name = copy_token_text(struct_type_token);
		if(g_game_state_struct)
		{
			report_error(tokenizer_place(_tokenizer), (char*)"%s and %s are both MY_STRUCT(GameState): there is only one", g_game_state_struct, struct_name);
		}
		g_game_state_struct = struct_name;
		g_game_state_place = params->place;
		return;
	}

	// Whose functions the engine calls.
	if((params->callback_count > 0) || (declared_kind == DeclaredKind_GameMode))
	{
		add_callbacks_node(copy_token_text(struct_type_token), params);
	}
	if(declared_kind == DeclaredKind_GameMode)
	{
		return; // not reflected: only its name and its size are used
	}
	
	
	// Meta type enum generation
	meta_node* new_meta_node = new meta_node();
	new_meta_node->place = tokenizer_place(_tokenizer);
	new_meta_node->flags = params->flags;
	new_meta_node->size_string = 0;
	new_meta_node->next = 0;
	new_meta_node->prev = current_meta_node;
	new_meta_node->name = (char*)malloc(struct_type_token.text_len + 1);
	new_meta_node->name[0] = 0;
	memcpy(new_meta_node->name, struct_type_token.text, struct_type_token.text_len);
	new_meta_node->name[struct_type_token.text_len] = 0;
	
	new_meta_node->flags |= TypeFlag_IsStruct;
	new_meta_node->declared_kind = declared_kind;
	new_meta_node->declared_name = declared_name;
	new_meta_node->import_extension = params->import_words[0];
	new_meta_node->import_folder = params->import_words[1];

	// The type it declares: a word no other struct took.
	for(meta_node *other = current_meta_node;
		declared_name && other;
		other = other->prev)
	{
		if(other->declared_name && (strcmp(other->declared_name, declared_name) == 0))
		{
			report_error(tokenizer_place(_tokenizer), (char*)"%s and %s both declare the type %s", other->name, new_meta_node->name, declared_name);
		}
	}
	
	if(!current_meta_node)
	{
		current_meta_node = new_meta_node;
	}
	else
	{
		current_meta_node->next = new_meta_node;
		current_meta_node = new_meta_node;
	}
	
	if(require_token(_tokenizer, Token_OpenBraces))
	{
		// generating the member definitio and the type definition for this struct
		generate_member_definition(_tokenizer, struct_type_token, current_meta_node);
	}
}


/**
 * This is the reflection params and reflection identifier part.
*/
global_f void
parse_reflected(tokenizer *_tokenizer)

{
	// The next token is only looked at, not consumed: consuming it ate the ')' of MY_ENUM() and the first
	// parameter of MY_STRUCT(CustomPrinter). A '.' means this is the macro definition MY_STRUCT(...) itself.
	tokenizer peek = *_tokenizer;
	bool b_open_paren = (get_token(&peek).type == Token_OpenParen);
	bool b_macro_definition = (get_token(&peek).type == Token_Point);
	
	if(b_open_paren && !b_macro_definition)
	{
		get_token(_tokenizer); // the '('

		reflection_params params = {};
		parse_reflection_params(_tokenizer, &params);
		
		token type_token = get_token(_tokenizer);
		
		if(token_equals(type_token, "struct"))
		{
			if(params.b_subsystems || params.given)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"Subsystems and Given= are an enum's: MY_ENUM(Subsystems)");
			}
			parse_struct(_tokenizer, &params);
			
		}
		else if(token_equals(type_token, "enum"))
		{
			if(params.declared_kind != DeclaredKind_None)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"an enum cannot declare a type (%s): only a struct", params.declared_name);
			}
			if(params.callback_count > 0)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"an enum has no callbacks: only a struct");
			}
			parse_enum(_tokenizer);
			if(params.b_subsystems)
			{
				g_subsystems_node = current_meta_node;
				g_subsystem_given = params.given;
			}
		}
		else
		{			
			report_error(tokenizer_place(_tokenizer), (char*)"Reflection is only supported for struct and enum.");
		}
		
	}

}

inline bool
is_end_of_line(char c)
{
	bool result = ((c == '\n') ||
				   (c == '\r'));
	
	return result;
}

inline bool
is_alpha(char c)
{
	bool result = ((c <= 'z') && (c >= 'a')) || ((c <= 'Z') && (c >= 'A'));
	return result;
}

inline bool
is_numeric(char c)
{
	bool result = (c >= '0') && (c <= '9');	
	return result;
}


internal_f void
parse_c_style_comment(tokenizer *_tokenizer)
{
	_tokenizer->at += 2;
	while(_tokenizer->at[0] && !is_end_of_line(_tokenizer->at[0]))
	{
		_tokenizer->at++;
	}
}

internal_f void
parse_cpp_style_comment(tokenizer *_tokenizer)
{
	_tokenizer->at += 2;
	while((_tokenizer->at[0] && !((_tokenizer->at[0] == '*') && (_tokenizer->at[1] == '/'))))
	{
		_tokenizer->at++;
	}
	// if we don't have any comment in between the open and close part like: '/**/', we would not have enetered the while loop, so we skilp
	// that part manually
	if(_tokenizer->at[0] == '*')
	{
		_tokenizer->at += 2;
	}
}

internal_f void
eat_whitespaces(tokenizer *_tokenizer)
{
	for(;;)
	{		
		if(is_white_space(_tokenizer->at[0]))
		{
			++_tokenizer->at;
		}
		else if((_tokenizer->at[0] == '/') && (_tokenizer->at[1] == '/'))
		{		
			parse_c_style_comment(_tokenizer);
		}
		else if((_tokenizer->at[0] == '/') && (_tokenizer->at[1] == '*'))
		{
			parse_cpp_style_comment(_tokenizer);
		}
		else
		{
			
			break;
		}
		
	}		
}

internal_f void
parse_identifier(tokenizer *_tokenizer)
{
	while(is_alpha(_tokenizer->at[0]) ||
		  is_numeric(_tokenizer->at[0]) ||
		  _tokenizer->at[0] == '_')
	{
		_tokenizer->at++;
	}
}


global_f token
get_token(tokenizer *_tokenizer)
{
	eat_whitespaces(_tokenizer);
	
	token result;
	result.text_len = 1;
	result.text = _tokenizer->at;
	
	char C = _tokenizer->at[0];
	++_tokenizer->at;
	
	switch(C)
	{
		case '\0':{ result.type = Token_EndOfStream; }break;
		case '(':{ result.type = Token_OpenParen; }break;
		case ')':{ result.type = Token_CloseParen; }break;
		case '{':{ result.type = Token_OpenBraces; }break;
		case '}':{ result.type = Token_CloseBraces; }break;
		case '[':{ result.type = Token_OpenBracket; }break;
		case ']':{ result.type = Token_CloseBracket; }break;
		case '*':{ result.type = Token_Asterisk; }break;
		case ':':{ result.type = Token_Colon; }break;
		case ';':{ result.type = Token_Semicolon; }break;
		case ',':{ result.type = Token_Coma; }break;
		case '.':{ result.type = Token_Point; }break;
		case '=':{ result.type = Token_Equals; }break;
		
		
		case '"':
		{
			result.text = _tokenizer->at;
			while(_tokenizer->at[0] && _tokenizer->at[0] != '"')
			{
				if((_tokenizer->at[0] == '\\' && _tokenizer->at[1]))
				{
					++_tokenizer->at;
				}
				++_tokenizer->at;
			}
			
			result.type = Token_String;
			result.text_len = _tokenizer->at - result.text;
			
			if(_tokenizer->at[0] == '"')
			{
				_tokenizer->at++;
			}
			
		}break;
		
		
		default:
		{
			if(is_alpha(C))
			{
				parse_identifier(_tokenizer);
				result.type = Token_Identifier;
				result.text_len = _tokenizer->at - result.text;
			}
#if 0
			else if(is_numeric(C))
			{
				parse_number();
			}
#endif
			else
			{
				result.type = Token_Unknown;
			}
			break;
		}
		
	}
	
	return result;
}

internal_f void
generate_type_definition_for(char *name, int idx)
{
	printf("const type_definition definition_of_%s = \n", name);
	printf("{ \n");
	printf("\"%s\", \n", name);
	printf("sizeof(%s), \n", name);
	//	printf("%d, \n", idx);
	printf("0, \n");
	printf("0, \n");
	printf("TypeFlag_IsPrimitive, \n");
	printf("printer_%s \n", name);
	printf("};\n");
	printf("\n");
}

internal_f void
generate_basic_types_definition()
{	
	// Type definition struct
	for(int idx = 0;
		idx < ArrayCount(basic_meta_types);
		++idx)
	{
		char* type = basic_meta_types[idx];
		generate_type_definition_for(type, idx + 1 /* we add up 1 as the 0 is MetaType_None */);
	}
}

internal_f void
generate_meta_enum_for(char *name)
{
	printf("MetaType_%s, \n", name);
}

internal_f void
generate_basic_types_meta()
{
	
	// MetaType enum definition.
	for(int idx = 0;
		idx < ArrayCount(basic_meta_types);
		++idx)
	{
		char* type = basic_meta_types[idx];
		generate_meta_enum_for(type);
	}
}

internal_f void
generate_basic_types_meta_type()
{
	for(int idx = 0;
		idx < ArrayCount(basic_meta_types);
		++idx)
	{
		char* type = basic_meta_types[idx];
		generate_meta_enum_for(type);
	}
}

meta_node* first_meta_node = 0;

global_f void
generate_meta_enum_for_reflected()
{
	if(!current_meta_node)
	{
		return;
	}
	
	printf("\n");
	printf("enum meta_type : u32 \n");
	printf("{\n");
	printf("MetaType_none, \n");	
	
	generate_basic_types_meta();
	
	// going back in he list to the first element to recreate the enum in the correct order
	meta_node* first_node = 0;
	
	for(meta_node* node_idx = current_meta_node; 
		node_idx;
		node_idx = node_idx->prev)
	{
		first_node = node_idx;
	}
	
	// first meta_node caching
	first_meta_node = first_node;
	
	printf("\n");
	
	for(meta_node* node_idx = first_node;
		node_idx; 
		node_idx = node_idx->next)
	{
		printf("MetaType_%s, \n", node_idx->name);
	}
	
	printf("\n");
	printf("MetaType_num \n");
	printf("}; \n");
	printf("\n");
}

internal_f meta_node*
find_declared_struct(char *name, bool b_by_word);

/** The number of a class of asset, by its name (0 = any, 0): one that is declared here has this side's; the rest are the engine's (is_asset_class). */
internal_f void
print_asset_type(char *asset_name, u32 side)
{
	if(!asset_name)
	{
		printf("0");
		return;
	}
	meta_node *declared = find_declared_struct(asset_name, true);
	bool b_game = declared && (declared->declared_kind == DeclaredKind_DataAsset) && (side == DeclaredSide_Game);
	printf("%s%s", b_game ? "GameType_" : "AssetType_", asset_name);
}

/// side: enum_declared_side, whose numbers the classes of asset have
internal_f void
generate_member_definition_for_reflected(u32 side)
{
	if(!first_meta_node)
	{
		return;
	}
	
	
	for(meta_node *node_idx = first_meta_node;
		node_idx;
		node_idx = node_idx->next)
	{
		
		// ordering the nodes by member as in memory
		member_node* first_node = 0;
		member_node* prev_member = 0;
		
		for(member_node* node = node_idx->member;
			node; 
			node = prev_member)
		{
			prev_member = node->next;
			node->next = first_node;
			first_node = node;						
		}				
		node_idx->member = first_node;
		
		// A type with no reflected members gets no table: an empty array does not compile in C++.
		// Its type definition then uses 0 members (see generate_type_definition_for_reflected).
		if(!first_node)
		{
			continue;
		}
		
		printf("const member_definition members_of_%s[] = \n", node_idx->name);
		printf("{\n");
		
		u32 member_node_idx = 0;
		for(member_node *member_idx = first_node;
			member_idx;
			member_idx = member_idx->next, ++member_node_idx)
		{
			char member_flags_string [256];
			member_flags_string[0] = 0;			
			get_member_flags_string(member_idx->flags, member_flags_string);
			
			
			if(member_has_flag(member_idx, MemberFlag_IsEnumField))
			{
				// An enum's field: its value goes where a member's offset would.
				printf("{\"%s\", MetaType_%s, %i, %s, 0, 0}, \n",
					   member_idx->name,
					   member_idx->type,
					   member_node_idx,
					   member_flags_string[0] != 0 ? member_flags_string : "0");
			}
			else if(member_has_flag(member_idx, MemberFlag_IsArray))
			{
				// A fixed array: how many fit, by the compiler (whatever its brackets say: a number, a constant, a size of the file).
				printf("{\"%s\", MetaType_%s, OFFSET_OF(%s, %s), %s, (u32)(sizeof(((%s*)0)->%s) / sizeof(((%s*)0)->%s[0])), ",
					   member_idx->name,
					   member_idx->type,
					   node_idx->name,
					   member_idx->name,
					   member_flags_string,
					   node_idx->name,
					   member_idx->name,
					   node_idx->name,
					   member_idx->name);
				print_asset_type(member_idx->asset_name, side);
				printf("}, \n");
			}
			else
			{
				printf("{\"%s\", MetaType_%s, OFFSET_OF(%s, %s), %s, 0, ",
					   member_idx->name,
					   member_idx->type,
					   node_idx->name,
					   member_idx->name,
					   member_flags_string[0] != 0 ? member_flags_string : "0");
				print_asset_type(member_idx->asset_name, side);
				printf("}, \n");
			}
			
		}
		
		printf("};\n");
		printf("\n");	
	}
	
	
}

internal_f void
generate_type_definition_for_reflected()
{
	if(!first_meta_node)
	{
		return;
	}
	
	for(meta_node *idx = first_meta_node;
		idx;
		idx = idx->next)
	{
		printf("const type_definition definition_of_%s \n", idx->name);
		printf("{ \n");			
		printf(" \"%s\",\n", idx->name);
		// the meta_type with the idx 0 is the MetaType_none, so we start at 1.
		u32 current_meta_idx = (++meta_idx_counter + ArrayCount(basic_meta_types));
		//		printf("%d, \n", current_meta_idx);
		
		if(idx->flags & TypeFlag_IsEnum)
		{
			// Set for enums
			printf("sizeof(%.*s), \n", idx->size_string_len, idx->size_string);
		}
		else
		{
			// set for struct or classes
			printf("sizeof(%s), \n", idx->name);
		}
		
		// TODO: Flags for determine if the calss is a struct, class, or enum.
		// Flags...
		
		if(idx->member)
		{
			printf("members_of_%s, \n", idx->name);
			printf("ArrayCount(members_of_%s), \n", idx->name);
		}
		else
		{
			printf("0, \n");
			printf("0, \n");
		}
		
		char flags_string[256];
		get_type_flags_string(idx->flags, flags_string);
		printf("%s, \n" ,flags_string);
		
		if(idx->flags & TypeFlag_HasCustomPrinter)
		{
			printf("printer_%s \n", idx->name);			
		}
		else
		{
			printf("0 \n");
		}
		
		printf("}; \n");
		printf("\n");
	}
}


//  we will have a table that for getting a certain type and access its members, we will have to check against the enum MetaType_xxx assigned to it.
internal_f void
generate_type_definition_table()
{
	printf("\n");
	
	printf("const type_definition* all_type_definitions[] = \n");
	printf("{\n");
	
	printf("0, \n");
	// Filll the array with the basic types
	for(u32 idx = 0; 
		idx < ArrayCount(basic_meta_types);
		++idx)
	{
		const char* basic_type = basic_meta_types[idx];
		printf("&definition_of_%s, \n", basic_type);
	}
	
	printf("\n");
	
	// Custom struct types
	for(meta_node *idx = first_meta_node;
		idx;
		idx = idx->next)
	{
		printf("&definition_of_%s, \n", idx->name);
	}
	
	printf("};\n");
}

/** The comment that ends right above `at` (the lines of // or the block), in one line and ready to go between quotes; "" if there is none. */
internal_f char*
copy_comment_above(char *file_begin, char *at)
{
	// Where the comment ends: only spaces between it and the macro.
	char *end = at;
	while((end > file_begin) && is_white_space(end[-1]))
	{
		--end;
	}

	// Where it begins: its opening, or the first of the lines in a row that begin with //.
	char *begin = end;
	if((end - file_begin >= 4) && (end[-1] == '/') && (end[-2] == '*'))
	{
		end -= 2;
		begin = end;
		while((begin > file_begin) && !((begin[0] == '/') && (begin[1] == '*')))
		{
			--begin;
		}
	}
	else
	{
		for(;;)
		{
			char *line = begin;
			while((line > file_begin) && (line[-1] != '\n'))
			{
				--line;
			}
			char *text = line;
			while((*text == ' ') || (*text == '\t'))
			{
				++text;
			}
			if((text[0] != '/') || (text[1] != '/') || (text >= end))
			{
				break;
			}
			begin = line;
			if(line == file_begin)
			{
				break;
			}
			--begin; // the end of the line before
		}
	}

	// Its words, one space between them, without what draws the comment (/, * at the start of a line).
	char *help = (char*)malloc((end - begin) * 2 + 1);
	u32 length = 0;
	bool b_line_start = true;
	bool b_space = false;
	for(char *c = begin;
		c < end;
		++c)
	{
		if(is_white_space(*c))
		{
			b_line_start = b_line_start || (*c == '\n');
			b_space = true;
			continue;
		}
		if(b_line_start && ((*c == '*') || (*c == '/')))
		{
			continue;
		}
		b_line_start = false;
		if(b_space && (length > 0))
		{
			help[length++] = ' ';
		}
		b_space = false;
		if((*c == '"') || (*c == '\\'))
		{
			help[length++] = '\\';
		}
		help[length++] = *c;
	}
	help[length] = 0;
	return help;
}

/** A new reflected struct at the end of the list, without members. */
internal_f meta_node*
add_generated_struct(char *name)
{
	meta_node *node = new meta_node();
	node->name = name;
	node->flags = TypeFlag_IsStruct;
	node->prev = current_meta_node;
	if(current_meta_node)
	{
		current_meta_node->next = node;
	}
	current_meta_node = node;
	return node;
}

/** What is between the parentheses of a marked function: first the pointers, that whoever calls it puts (who gives each one, when everything
 * is parsed), and then its parameters, by value. False (said) if it is not that. */
internal_f bool
parse_function_parameters(tokenizer *_tokenizer, function_node *function)
{
	// None at all.
	tokenizer peek = *_tokenizer;
	if(get_token(&peek).type == Token_CloseParen)
	{
		*_tokenizer = peek;
		return true;
	}

	given_node *last_given = 0;
	for(u32 idx = 0;;
		++idx)
	{
		// "<type> [*] <name>" and what comes after it.
		token type_token = get_token(_tokenizer);
		token name_token = get_token(_tokenizer);
		bool b_pointer = (name_token.type == Token_Asterisk);
		if(b_pointer)
		{
			name_token = get_token(_tokenizer);
		}
		token after_token = get_token(_tokenizer);
		bool b_last = (after_token.type == Token_CloseParen);
		if((type_token.type != Token_Identifier) || (name_token.type != Token_Identifier) || (!b_last && (after_token.type != Token_Coma)))
		{
			report_error(tokenizer_place(_tokenizer), (char*)"%s: its parameter %u is not a type and a name (no arrays, no const, no defaults)", function->name, idx + 1);
			return false;
		}

		if(b_pointer)
		{
			if(function->parameters)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"%s: %.*s is a pointer after a value: the pointers go first", function->name, name_token.text_len,
				        name_token.text);
			}
			given_node *given = (given_node*)malloc(sizeof(given_node));
			*given = {};
			given->type = copy_token_text(type_token);
			given->name = copy_token_text(name_token);
			if(last_given)
			{
				last_given->next = given;
			}
			else
			{
				function->given = given;
			}
			last_given = given;
		}
		else
		{
			// A member of its struct.
			if(!function->parameters)
			{
				u32 size = (u32)strlen(function->name) + 16;
				char *struct_name = (char*)malloc(size);
				snprintf(struct_name, size, "function_%s_t", function->name);
				function->parameters = add_generated_struct(struct_name);
			}
			member_node *member = (member_node*)malloc(sizeof(member_node));
			*member = {};
			member->type = copy_token_text(type_token);
			member->name = copy_token_text(name_token);
			member->next = function->parameters->member; // backwards, as every struct (generate_member_definition_for_reflected)
			function->parameters->member = member;
		}
		if(b_last)
		{
			return true;
		}
	}
}

/** "=(dialog=Dialog, quest=Quest)", from after Assets: what each one can only be. False if it is not that: nothing is eaten. */
internal_f bool
parse_function_assets(tokenizer *_tokenizer, function_node *function)
{
	tokenizer peek = *_tokenizer;
	if((get_token(&peek).type != Token_Equals) || (get_token(&peek).type != Token_OpenParen))
	{
		return false;
	}
	for(;;)
	{
		token parameter_token = get_token(&peek);
		token equals_token = get_token(&peek);
		token class_token = get_token(&peek);
		token after_token = get_token(&peek);
		bool b_last = (after_token.type == Token_CloseParen);
		if((parameter_token.type != Token_Identifier) || (equals_token.type != Token_Equals) || (class_token.type != Token_Identifier) ||
		   (!b_last && (after_token.type != Token_Coma)))
		{
			return false;
		}
		function_asset_node *asset = (function_asset_node*)malloc(sizeof(function_asset_node));
		asset->parameter = copy_token_text(parameter_token);
		asset->class_name = copy_token_text(class_token);
		asset->next = function->assets;
		function->assets = asset;
		if(b_last)
		{
			*_tokenizer = peek;
			return true;
		}
	}
}

/** "=(amount, times)", from after Required: the ones that cannot be zero. False if it is not that: nothing is eaten. */
internal_f bool
parse_function_required(tokenizer *_tokenizer, function_node *function)
{
	tokenizer peek = *_tokenizer;
	if((get_token(&peek).type != Token_Equals) || (get_token(&peek).type != Token_OpenParen))
	{
		return false;
	}
	for(;;)
	{
		token parameter_token = get_token(&peek);
		token after_token = get_token(&peek);
		bool b_last = (after_token.type == Token_CloseParen);
		if((parameter_token.type != Token_Identifier) || (!b_last && (after_token.type != Token_Coma)))
		{
			return false;
		}
		function_required_node *required = (function_required_node*)malloc(sizeof(function_required_node));
		required->parameter = copy_token_text(parameter_token);
		required->next = function->required;
		function->required = required;
		if(b_last)
		{
			*_tokenizer = peek;
			return true;
		}
	}
}

/** From after the MY_FUNCTION token (at `macro_at` in the file): its parameters, and the prototype it marks. */
internal_f void
parse_function(tokenizer *_tokenizer, char *file_begin, char *macro_at)
{
	function_node *function = (function_node*)malloc(sizeof(function_node));
	*function = {};
	function->place = tokenizer_place(_tokenizer);
	function->help = copy_comment_above(file_begin, macro_at);

	// MY_FUNCTION(), MY_FUNCTION(Latent, Assets=(dialog=Dialog)) or MY_FUNCTION(Event, Component=Unit, Implementation); a parameter the tool does not
	// know is an error.
	require_token(_tokenizer, Token_OpenParen);
	for(;;)
	{
		token this_token = get_token(_tokenizer);
		if((this_token.type == Token_CloseParen) || (this_token.type == Token_EndOfStream))
		{
			break;
		}
		if(token_equals(this_token, "Latent"))
		{
			function->b_latent = true;
		}
		else if(token_equals(this_token, "Pure"))
		{
			function->b_pure = true;
		}
		else if(token_equals(this_token, "Action"))
		{
			report_error(tokenizer_place(_tokenizer), (char*)"MY_FUNCTION(Action) is not said: every function does something, but the ones marked MY_FUNCTION(Pure)");
		}
		else if(token_equals(this_token, "Event"))
		{
			function->b_event = true;
		}
		else if(token_equals(this_token, "Implementation"))
		{
			function->b_implementation = true;
		}
		else if(token_equals(this_token, "Assets"))
		{
			if(!parse_function_assets(_tokenizer, function))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"Assets= is a list of parameters and their class of asset: Assets=(dialog=Dialog)");
				return;
			}
		}
		else if(token_equals(this_token, "Required"))
		{
			if(!parse_function_required(_tokenizer, function))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"Required= is a list of parameters: Required=(amount)");
				return;
			}
		}
		else if(token_equals(this_token, "Title"))
		{
			// As it is written: it goes to a string of the generated file, with its escapes.
			tokenizer peek = *_tokenizer;
			token equals_token = get_token(&peek);
			token title_token = get_token(&peek);
			if((equals_token.type != Token_Equals) || (title_token.type != Token_String) || (title_token.text_len == 0))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_FUNCTION(Title=...) needs a text after the '=': Title=\"Say a dialog\"");
				continue;
			}
			*_tokenizer = peek;
			function->title = copy_token_text(title_token);
		}
		else if(token_equals(this_token, "Category"))
		{
			tokenizer peek = *_tokenizer; // only looked at until it is right: a missing name does not eat the ')'
			token equals_token = get_token(&peek);
			token category_token = get_token(&peek);
			if((equals_token.type != Token_Equals) || (category_token.type != Token_Identifier))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_FUNCTION(Category=...) needs a name after the '=': Category=Credits");
				continue;
			}
			*_tokenizer = peek;
			function->category = copy_token_text(category_token);
		}
		else if(declared_kind_of_word(this_token) != DeclaredKind_None)
		{
			// Whose event it is, with the word its struct says it is one. GameMode alone: of any of them.
			u32 kind = declared_kind_of_word(this_token);
			tokenizer peek = *_tokenizer; // only looked at until it is right: a missing name does not eat the ')'
			bool b_named = (get_token(&peek).type == Token_Equals);
			token name_token = b_named ? get_token(&peek) : token{};
			if((b_named && (name_token.type != Token_Identifier)) || (!b_named && (kind != DeclaredKind_GameMode)))
			{
				report_error(tokenizer_place(_tokenizer), (char*)"MY_FUNCTION(%.*s=...) needs a name after the '='", this_token.text_len, this_token.text);
				continue;
			}
			if(function->of_kind != DeclaredKind_None)
			{
				report_error(tokenizer_place(_tokenizer), (char*)"an event is of one component, one Data Asset or one game mode, not of two");
			}
			function->of_kind = kind;
			if(b_named)
			{
				function->of_name = copy_token_text(name_token);
				*_tokenizer = peek;
			}
		}
		else if(this_token.type != Token_Coma)
		{
			report_error(tokenizer_place(_tokenizer), (char*)"unknown MY_FUNCTION parameter \"%.*s\" (Title=, Category=, Required=(), Assets=(), Pure, Latent, Event, "
			             "and of an event Component=, DataAsset=, GameMode=, Implementation)",
			             this_token.text_len, this_token.text);
			skip_unknown_value(_tokenizer);
		}
	}

	// What it returns and its name: the last two words before the '(' (before them, internal_f or global_f).
	token return_token = {};
	token name_token = {};
	token this_token = get_token(_tokenizer);
	while((this_token.type == Token_Identifier) || (this_token.type == Token_Asterisk))
	{
		return_token = name_token;
		name_token = this_token;
		this_token = get_token(_tokenizer);
	}
	if((this_token.type != Token_OpenParen) || (name_token.type != Token_Identifier) || !return_token.text)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"MY_FUNCTION() is not before a function");
		return;
	}
	function->name = copy_token_text(name_token);

	// void: it does something. b32: it is a question or, with Latent, whether it is over. An event: u32, how many blueprints heard it. Any other
	// type: what it gives, for the parameters of the others (that it is reflected, when everything is parsed).
	function->b_question = token_equals(return_token, "b32");
	if(function->b_event && !token_equals(return_token, "u32"))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Event) returns u32, how many blueprints heard it", function->name);
	}
	else if(return_token.type == Token_Asterisk)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION returns void, b32 or a reflected type by value, not a pointer", function->name);
	}
	else if(!function->b_event && !function->b_question && !token_equals(return_token, "void"))
	{
		function->result_type = copy_token_text(return_token);
	}
	if(function->b_latent && !function->b_question)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Latent) returns b32, whether it is over", function->name);
	}
	if(function->b_pure && (!function->result_type || function->b_latent))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Pure) only gives a value: it returns a reflected type (a yes or no, a bool), and it is not an event nor waits",
		             function->name);
	}
	if(!parse_function_parameters(_tokenizer, function))
	{
		return;
	}

	// Whoever says an event gives it the shared data, that only the body written here uses: it is put here, first, and nobody writes it.
	if(function->b_event && function->given && (strcmp(function->given->type, "engine_shared_data_t") == 0))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Event) does not say engine_shared_data_t *%s: the reflection tool adds it, first", function->name,
		             function->given->name);
	}
	else if(function->b_event)
	{
		given_node *shared_data = (given_node*)malloc(sizeof(given_node));
		*shared_data = {};
		shared_data->type = (char*)"engine_shared_data_t";
		shared_data->name = (char*)"shared_data";
		shared_data->next = function->given;
		function->given = shared_data;
	}

	// An event is said by the code and heard by the blueprints: its body only passes it on, and is written here (generate_function_events).
	if(function->b_event && function->b_latent)
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Event) does not wait", function->name);
	}
	if(!function->b_event && ((function->of_kind != DeclaredKind_None) || function->b_implementation))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: Component=, DataAsset=, GameMode= and Implementation are only for a MY_FUNCTION(Event); the rest ask for the pointer they use",
		        function->name);
	}
	if(function->b_event && (get_token(_tokenizer).type != Token_Semicolon))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"%s: a MY_FUNCTION(Event) has no body, the reflection tool writes it", function->name);
	}

	// In the order they are written; a name is its word in the files, so there is only one.
	for(function_node *other = first_function_node;
		other;
		other = other->next)
	{
		if(strcmp(other->name, function->name) == 0)
		{
			report_error(tokenizer_place(_tokenizer), (char*)"there are two MY_FUNCTION called %s", function->name);
		}
	}
	if(last_function_node)
	{
		last_function_node->next = function;
	}
	else
	{
		first_function_node = function;
	}
	last_function_node = function;
}

/** From after the MY_GAME_API token: "()" and the prototype it marks, kept by name. */
internal_f void
parse_api_function(tokenizer *_tokenizer)
{
	// The macro's own definition is not a mark.
	tokenizer peek = *_tokenizer;
	if((get_token(&peek).type != Token_OpenParen) || (get_token(&peek).type != Token_CloseParen))
	{
		return;
	}
	*_tokenizer = peek;

	// "global_f actor_t* ActorManagerFindActor(": the name is the last word, what it returns the rest (but global_f).
	char return_type[256] = {};
	u32 return_length = 0;
	token name_token = {};
	token this_token = get_token(_tokenizer);
	while((this_token.type == Token_Identifier) || (this_token.type == Token_Asterisk))
	{
		if(name_token.text && !token_equals(name_token, "global_f") && (return_length + name_token.text_len + 2 < sizeof(return_type)))
		{
			return_length += snprintf(return_type + return_length, sizeof(return_type) - return_length, "%s%.*s",
			                          (return_length && (name_token.type == Token_Identifier)) ? " " : "", name_token.text_len, name_token.text);
		}
		name_token = this_token;
		this_token = get_token(_tokenizer);
	}
	if((this_token.type != Token_OpenParen) || (name_token.type != Token_Identifier) || (return_length == 0))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"MY_GAME_API() is not before a function");
		return;
	}

	// Its parameters as they are written, with a space where there is any.
	char *begin = this_token.text;
	u32 depth = 1;
	while((depth > 0) && (this_token.type != Token_EndOfStream))
	{
		this_token = get_token(_tokenizer);
		depth += (this_token.type == Token_OpenParen) ? 1 : 0;
		depth -= (this_token.type == Token_CloseParen) ? 1 : 0;
	}
	u32 length = (u32)(this_token.text + 1 - begin);
	char *parameters = (char*)malloc(length + 1);
	u32 written = 0;
	for(u32 idx = 0;
		idx < length;
		++idx)
	{
		if(!is_white_space(begin[idx]))
		{
			parameters[written++] = begin[idx];
		}
		else if(parameters[written - 1] != ' ')
		{
			parameters[written++] = ' ';
		}
	}
	parameters[written] = 0;

	// By name.
	api_function_node *node = (api_function_node*)malloc(sizeof(api_function_node));
	*node = {};
	node->return_type = (char*)malloc(return_length + 1);
	memcpy(node->return_type, return_type, return_length + 1);
	node->name = copy_token_text(name_token);
	node->parameters = parameters;
	api_function_node **link = &first_api_function_node;
	while(*link && (strcmp((*link)->name, node->name) < 0))
	{
		link = &(*link)->next;
	}
	if(*link && (strcmp((*link)->name, node->name) == 0))
	{
		report_error(tokenizer_place(_tokenizer), (char*)"there are two MY_GAME_API called %s", node->name);
	}
	node->next = *link;
	*link = node;
}

internal_f u32 
gather_metadata_for_reflected(char *file)
{
	// In this step we get the relevant data from the code, so we can create a node list to later on create the generated data to a file for reflection.
	
	SCRATCH();
	
	buffer_t file_buffer = read_file_and_add_null_at_end(temp_arena, file);
	tokenizer this_tokenizer = {};
	this_tokenizer.at = (char*)file_buffer.data;
	this_tokenizer.begin = this_tokenizer.at;
	this_tokenizer.file = file;
	
	if(file_buffer.size == 0)
	{
		fprintf(stderr, "Failed to load the file %s\n", file);
		return 1;
	}
	
	bool parsing = true;
	while(parsing)
	{
		token this_token = get_token(&this_tokenizer);
		switch(this_token.type)
		{
			case Token_EndOfStream:
			{
				parsing = false;
				
			}break;
			
			case Token_Unknown:
			{
				// not printing for now.
			}break;
			
			case Token_Identifier:
			{
				if(token_is_reflected(this_token, &this_tokenizer) )
				{
					parse_reflected(&this_tokenizer);
				}
				else if(token_equals(this_token, "MY_FUNCTION"))
				{
					parse_function(&this_tokenizer, (char*)file_buffer.data, this_token.text);
				}
				else if(token_equals(this_token, "MY_GAME_API"))
				{
					parse_api_function(&this_tokenizer);
				}
			}break;
			
			default:
			{
				//				printf("%d: %.*s\n", this_token.type, this_token.text_len, this_token.text);
				
			}break;
		}	
	}
	
	
	return 0;
}


/////////////
/// The declared types (MY_STRUCT(Component=Health), MY_STRUCT(DataAsset=Dialog)): the header of types (-t) and their rows

/** The first node parsed: the list is built backwards. */
internal_f meta_node*
first_parsed_meta_node()
{
	meta_node *first = current_meta_node;
	while(first && first->prev)
	{
		first = first->prev;
	}
	return first;
}

/** What the side allows: no -t declares nothing, and the texts a Data Asset is made from are read by a game. */
internal_f void
check_declared_types(u32 side)
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind == DeclaredKind_None)
		{
			continue;
		}
		if(side == DeclaredSide_None)
		{
			report_error(node->place, (char*)"%s declares the type %s, but the tool was not asked for a header of types (-t)", node->name,
			        node->declared_name);
		}
		else if((side == DeclaredSide_Engine) && node->import_extension)
		{
			report_error(node->place, (char*)"%s: only a game has Data Assets made from a text (Import=)", node->name);
		}
	}
}

/** A type that has its own row in the reflection: a basic one, or a struct or an enum that was parsed. */
internal_f bool
is_reflected_type(char *type)
{
	for(u32 idx = 0;
		idx < ArrayCount(basic_meta_types);
		++idx)
	{
		if(strcmp(basic_meta_types[idx], type) == 0)
		{
			return true;
		}
	}
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(strcmp(node->name, type) == 0)
		{
			return true;
		}
	}
	return false;
}

/** The struct that declares a type (MY_STRUCT(Component=Health)), by its own name or, with b_by_word, by the one in the files. 0 = none. */
internal_f meta_node*
find_declared_struct(char *name, bool b_by_word)
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if((node->declared_kind != DeclaredKind_None) && (strcmp(b_by_word ? node->declared_name : node->name, name) == 0))
		{
			return node;
		}
	}
	return 0;
}

/** Who gives this pointer (enum_given_kind): the engine's types it knows by name, and the marked ones. What it finds stays in the function. */
internal_f u32
find_given_kind(function_node *function, char *type)
{
	if(strcmp(type, "blueprint_call_t") == 0)
	{
		return GivenKind_Call;
	}
	if(strcmp(type, "engine_shared_data_t") == 0)
	{
		return GivenKind_SharedData;
	}
	if(strcmp(type, "blueprint_memory_t") == 0)
	{
		return GivenKind_Memory;
	}
	if(strcmp(type, "actor_t") == 0)
	{
		function->b_actor = true;
		return GivenKind_Actor;
	}
	if(strcmp(type, "widget_t") == 0)
	{
		function->b_widget = true;
		return GivenKind_Widget;
	}
	if(g_game_state_struct && (strcmp(type, g_game_state_struct) == 0))
	{
		return GivenKind_GameState;
	}
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if((node->declared_kind == DeclaredKind_GameMode) && (strcmp(node->struct_name, type) == 0))
		{
			function->game_mode = node;
			return GivenKind_GameMode;
		}
	}
	meta_node *node = find_declared_struct(type, false);
	if(!node)
	{
		return GivenKind_Unknown;
	}
	return (node->declared_kind == DeclaredKind_Component) ? GivenKind_Component : GivenKind_DataAsset;
}

/** How many parameters it has, by value (and the Data Assets that are picked, once they are added). */
internal_f u32
count_function_parameters(function_node *function)
{
	u32 count = 0;
	for(member_node *member = function->parameters ? function->parameters->member : 0;
		member;
		member = member->next)
	{
		++count;
	}
	return count;
}

/** Whether whoever asks for this Data Asset can say other values for it: it has a MY_PROPERTY(Input), or the ones of its blueprint. */
internal_f bool
has_inputs(meta_node *asset_class)
{
	for(member_node *member = asset_class->member;
		member;
		member = member->next)
	{
		if((member->flags & MemberFlag_IsInput) || (strcmp(member->type, "object_input_t") == 0))
		{
			return true;
		}
	}
	return false;
}

/** A pointer to a Data Asset, in a function that is called by a blueprint: whoever makes the blueprint picks it, so it is a soft_asset_t in its
 * struct too. They are its first members, in order. Of an event, that says one that is there: its object_handle_t. */
internal_f void
add_loaded_parameter(function_node *function, given_node *given, meta_node *asset_class)
{
	if(!function->parameters)
	{
		u32 size = (u32)strlen(function->name) + 16;
		char *struct_name = (char*)malloc(size);
		snprintf(struct_name, size, "function_%s_t", function->name);
		function->parameters = add_generated_struct(struct_name);
	}
	member_node *member = (member_node*)malloc(sizeof(member_node));
	*member = {};
	member->type = function->b_event ? (char*)"object_handle_t" : (char*)"soft_asset_t";
	member->name = given->name;
	member->asset_name = asset_class->declared_name;

	// The members are still backwards: after the values, before the ones like it that were added already.
	member_node **link = &function->parameters->member;
	u32 value_count = count_function_parameters(function) - function->loaded_count;
	for(u32 idx = 0;
		idx < value_count;
		++idx)
	{
		link = &(*link)->next;
	}
	member->next = *link;
	*link = member;
	++function->loaded_count;
}

/** Whether there is a class of asset called like this: a MY_STRUCT(DataAsset=...), or one of the engine's (the names of enum_asset_type, that both
 * passes read). */
internal_f bool
is_asset_class(char *name)
{
	meta_node *declared = find_declared_struct(name, true);
	if(declared && (declared->declared_kind == DeclaredKind_DataAsset))
	{
		return true;
	}
	char number[128];
	snprintf(number, sizeof(number), "AssetType_%s", name);
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		for(member_node *member = (strcmp(node->name, "enum_asset_type") == 0) ? node->member : 0;
			member;
			member = member->next)
		{
			if((strcmp(member->name, number) == 0) && (strcmp(name, "None") != 0) && (strcmp(name, "Num") != 0))
			{
				return true;
			}
		}
	}
	return false;
}

/** What Asset= says of the members of the structs: of a soft_asset_t, and a class there is. Before the functions, that add structs of their own. */
internal_f void
check_member_assets()
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		for(member_node *member = node->member;
			member;
			member = member->next)
		{
			if(!member->asset_name)
			{
				continue;
			}
			if((strcmp(member->type, "soft_asset_t") != 0) || (member->flags & MemberFlag_IsPointer))
			{
				report_error(member->place, (char*)"%s::%s: Asset= is for a soft_asset_t", node->name, member->name);
			}
			else if(!is_asset_class(member->asset_name))
			{
				report_error(member->place, (char*)"%s::%s: there is no class of asset called %s", node->name, member->name, member->asset_name);
			}
		}
	}
}

/** What Assets= says, put in its parameters. */
internal_f void
check_function_assets(function_node *function)
{
	for(function_asset_node *asset = function->assets;
		asset;
		asset = asset->next)
	{
		member_node *member = function->parameters ? function->parameters->member : 0;
		while(member && (strcmp(member->name, asset->parameter) != 0))
		{
			member = member->next;
		}
		if(!member || (strcmp(member->type, "soft_asset_t") != 0) || member->asset_name)
		{
			report_error(function->place, (char*)"%s: Assets= says %s, and it has no soft_asset_t called that", function->name, asset->parameter);
		}
		else if(!is_asset_class(asset->class_name))
		{
			report_error(function->place, (char*)"%s: there is no class of asset called %s", function->name, asset->class_name);
		}
		else
		{
			member->asset_name = asset->class_name;
		}
	}
}

/** What Required= says, put in its parameters. */
internal_f void
check_function_required(function_node *function)
{
	for(function_required_node *required = function->required;
		required;
		required = required->next)
	{
		member_node *member = function->parameters ? function->parameters->member : 0;
		while(member && (strcmp(member->name, required->parameter) != 0))
		{
			member = member->next;
		}
		if(!member || function->b_event)
		{
			report_error(function->place, (char*)"%s: Required= says %s, and %s", function->name, required->parameter,
			        function->b_event ? "an event asks for nothing" : "it has no parameter by value called that");
			continue;
		}
		member->flags |= MemberFlag_IsRequired;
	}
}

/** The pointers of a function that is called by a blueprint. */
internal_f void
check_function_given(function_node *function)
{
	for(given_node *given = function->given;
		given;
		given = given->next)
	{
		// A Data Asset is picked in its box: there may be more than one.
		given->kind = find_given_kind(function, given->type);
		if(given->kind == GivenKind_DataAsset)
		{
			add_loaded_parameter(function, given, find_declared_struct(given->type, false));
			continue;
		}

		// The rest, once each: of two components or two modes, the box could only have one.
		for(given_node *other = function->given;
			other != given;
			other = other->next)
		{
			if(other->kind == given->kind)
			{
				report_error(function->place, (char*)"%s: %s and %s are the same kind of pointer: only one", function->name, other->name, given->name);
			}
		}
		if(given->kind == GivenKind_Unknown)
		{
			report_error(function->place, (char*)"%s: nobody can give it %s, a %s: only engine_shared_data_t, actor_t, a component, a Data Asset, the "
			        "state of a game mode or the one marked MY_STRUCT(GameState)", function->name, given->name, given->type);
		}
		if((given->kind == GivenKind_Call) && !function->b_latent)
		{
			report_error(function->place, (char*)"%s: blueprint_call_t is only for a MY_FUNCTION(Latent): ask for what it uses (engine_shared_data_t, actor_t...)",
			        function->name);
		}
		if(given->kind == GivenKind_Component)
		{
			function->of_class = find_declared_struct(given->type, false);
		}
	}
}

/** Whose an event is (of_kind, of_name): its struct or its game mode, put in the function. False (said) if nothing of that kind is called so. */
internal_f bool
find_event_owner(function_node *function, u32 side)
{
	// Any game mode: only the engine says those.
	if((function->of_kind == DeclaredKind_GameMode) && !function->of_name)
	{
		if(side == DeclaredSide_Engine)
		{
			return true;
		}
		report_error(function->place, (char*)"%s: an event of any game mode is the engine's: say which one, GameMode=Battle", function->name);
		return false;
	}

	// By its name, whatever it is; and then, that it is what the event says.
	u32 found = DeclaredKind_None;
	meta_node *node = find_declared_struct(function->of_name, true);
	if(node)
	{
		found = node->declared_kind;
		function->of_class = node;
	}
	for(callbacks_node *mode = first_callbacks_node;
		mode;
		mode = mode->next)
	{
		if((mode->declared_kind == DeclaredKind_GameMode) && (strcmp(mode->declared_name, function->of_name) == 0) && (found != function->of_kind))
		{
			found = DeclaredKind_GameMode;
			function->game_mode = mode;
		}
	}
	if(found == function->of_kind)
	{
		return true;
	}
	if(found == DeclaredKind_None)
	{
		report_error(function->place, (char*)"%s: no struct is MY_STRUCT(%s=%s)", function->name, declared_kind_word(function->of_kind), function->of_name);
	}
	else
	{
		report_error(function->place, (char*)"%s: %s is not a %s: %s=%s", function->name, function->of_name, declared_kind_word(function->of_kind),
		        declared_kind_word(found), function->of_name);
	}
	return false;
}

/** The pointers of an event, that whoever says it puts: the shared data (added by parse_function), the actor and, if it is of a Data Asset, that one (its member
 * blueprint is who hears it). One of a game mode has no actor: the shared data and the state of that mode. One of a widget neither: the shared data
 * and its widget_t, that is all it has to say. */
internal_f void
check_event_given(function_node *function, u32 side)
{
	if((function->of_kind != DeclaredKind_None) && !find_event_owner(function, side))
	{
		return;
	}
	bool b_data_asset = function->of_class && (function->of_class->declared_kind == DeclaredKind_DataAsset);
	char *wanted[3] = { (char*)"engine_shared_data_t", (char*)"actor_t", b_data_asset ? function->of_class->name : 0 };
	if(function->of_kind == DeclaredKind_GameMode)
	{
		wanted[1] = function->game_mode ? function->game_mode->struct_name : 0;
	}
	given_node *given = function->given;
	if((function->of_kind == DeclaredKind_None) && given && given->next && (strcmp(given->next->type, "widget_t") == 0))
	{
		wanted[1] = given->next->type;
	}
	for(u32 idx = 0;
		(idx < ArrayCount(wanted)) && wanted[idx];
		++idx)
	{
		if(!given || (strcmp(given->type, wanted[idx]) != 0))
		{
			report_error(function->place, (char*)"%s: the first parameters of this MY_FUNCTION(Event) are %s%s%s%s%s", function->name,
			        wanted[1] ? wanted[1] : "", wanted[1] ? " *" : "",
			        wanted[2] ? ", " : "", wanted[2] ? wanted[2] : "", wanted[2] ? " *" : "");
			return;
		}
		given->kind = find_given_kind(function, given->type);
		if((given->kind == GivenKind_DataAsset) && has_inputs(function->of_class))
		{
			add_loaded_parameter(function, given, function->of_class);
		}
		given = given->next;
	}
	if(given)
	{
		report_error(function->place, (char*)"%s: %s cannot be a pointer: what an event says goes by value", function->name, given->name);
	}

	// Who hears it.
	bool b_blueprint = !b_data_asset;
	for(member_node *member = b_data_asset ? function->of_class->member : 0;
		member;
		member = member->next)
	{
		b_blueprint = b_blueprint || ((strcmp(member->name, "blueprint") == 0) && (strcmp(member->type, "soft_asset_t") == 0));
	}
	if(!b_blueprint)
	{
		report_error(function->place, (char*)"%s: %s has no member \"soft_asset_t blueprint\", who would hear it", function->name, function->of_class->name);
	}
}

/** With everything parsed: the type of every MY_PROPERTY is reflected. Without this, what does not compile is the generated file. */
internal_f void
check_member_types()
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		for(member_node *member = node->member;
			member && (node->flags & TypeFlag_IsStruct);
			member = member->next)
		{
			if(member->place.file && !is_reflected_type(member->type))
			{
				report_error(member->place, (char*)"%s::%s: its type, %s, is not reflected%s", node->name, member->name, member->type,
				             (strcmp(member->type, "b32") == 0) ? " (a bool is)" : ": its struct or enum needs a MY_STRUCT() or a MY_ENUM()");
			}
		}
	}
}

/** The marked functions, with everything parsed: who gives each of their pointers, and that their parameters and what they return are
 * reflected types. */
internal_f void
check_functions(u32 side)
{
	if(g_game_state_struct && (side != DeclaredSide_Game))
	{
		report_error(g_game_state_place, (char*)"%s: only a game has a MY_STRUCT(GameState)", g_game_state_struct);
	}
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		if(function->b_event)
		{
			check_event_given(function, side);
		}
		else
		{
			check_function_given(function);
		}
		if(function->b_widget && (side != DeclaredSide_Engine))
		{
			report_error(function->place, (char*)"%s: only the engine's functions can ask for a widget_t: a game has its handle (widget_handle_t)", function->name);
		}
		check_function_assets(function);
		check_function_required(function);
		for(member_node *member = function->parameters ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			if(!is_reflected_type(member->type))
			{
				report_error(function->place, (char*)"%s: the type of %s, %s, is not reflected%s", function->name, member->name, member->type,
				        (strcmp(member->type, "b32") == 0) ? " (a bool is)" : "");
			}
		}
		if(function->result_type && !is_reflected_type(function->result_type))
		{
			report_error(function->place, (char*)"%s: it returns %s, that is not reflected (void: it does something; b32: a question; a reflected type: what it gives)",
			        function->name, function->result_type);
		}
	}
}

/** The structs of the functions' parameters, to stdout: after the types they use, before the reflection that describes them. */
internal_f void
generate_function_structs()
{
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		if(!function->parameters)
		{
			continue;
		}

		// The members are still backwards here: written from the last to the first.
		u32 member_count = 0;
		for(member_node *member = function->parameters->member;
			member;
			member = member->next)
		{
			++member_count;
		}
		printf("struct %s\n{\n", function->parameters->name);
		for(u32 left = member_count;
			left > 0;
			--left)
		{
			member_node *member = function->parameters->member;
			for(u32 idx = 1;
				idx < left;
				++idx)
			{
				member = member->next;
			}
			printf("\t%s %s;\n", member->type, member->name);
		}
		printf("};\n\n");
	}
}

/** Its first parameter by value: after the ones of its Data Assets. The lists of members go forwards by then. */
internal_f member_node*
first_value_member(function_node *function)
{
	member_node *member = function->parameters ? function->parameters->member : 0;
	for(u32 idx = 0;
		idx < function->loaded_count;
		++idx)
	{
		member = member->next;
	}
	return member;
}

/** The parameters of an event as they are written, "engine_shared_data_t *shared_data, actor_t *actor, s32 damage". After the pointers, the
 * component it is of, if component is not 0: what its implementation gets. To stdout. */
internal_f void
generate_event_signature(function_node *function, meta_node *component)
{
	for(given_node *given = function->given;
		given;
		given = given->next)
	{
		printf("%s%s *%s", (given == function->given) ? "" : ", ", given->type, given->name);
	}
	if(component)
	{
		printf(", %s *component", component->name);
	}
	for(member_node *member = first_value_member(function);
		member;
		member = member->next)
	{
		printf(", %s %s", member->type, member->name);
	}
}

/** The body of each event: its component found, its implementation called and, then, its parameters into their struct and to the blueprints.
 * To stdout, after the reflection (the lists of members go forwards by then). */
internal_f void
generate_function_events(u32 side)
{
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		// More parameters than a box keeps in its file does not compile.
		printf("\nstatic_assert(%u <= BLUEPRINT_PARAMETERS_MAX, \"%s has more parameters than a box (BLUEPRINT_PARAMETERS_MAX)\");\n",
		       count_function_parameters(function), function->name);
		if(function->parameters)
		{
			printf("static_assert(sizeof(%s) <= BLUEPRINT_PARAMETERS_SIZE_MAX, \"The parameters of %s are too big (BLUEPRINT_PARAMETERS_SIZE_MAX)\");\n",
			       function->parameters->name, function->name);
		}
		if(function->result_type && !function->b_pure)
		{
			printf("static_assert(sizeof(%s) <= BLUEPRINT_MADE_SIZE_MAX, \"What %s gives is too big to be kept (BLUEPRINT_MADE_SIZE_MAX)\");\n",
			       function->result_type, function->name);
		}
		if(!function->b_event)
		{
			continue;
		}
		meta_node *component = (function->of_class && (function->of_class->declared_kind == DeclaredKind_Component)) ? function->of_class : 0;
		char *shared_data = function->given->name;
		char *widget = function->b_widget ? function->given->next->name : 0;
		char *actor = (widget || (function->of_kind == DeclaredKind_GameMode)) ? 0 : function->given->next->name;
		char *asset = (function->of_class && !component) ? function->given->next->next->name : 0;

		// What somebody writes.
		if(function->b_implementation)
		{
			printf("static void\n%s_Implementation(", function->name);
			generate_event_signature(function, component);
			printf(");\n\n");
		}

		// The header it is declared in, without its folders: this file is the same in every computer.
		char *header = function->place.file;
		for(char *at = header;
			*at;
			++at)
		{
			header = ((*at == '/') || (*at == '\\')) ? at + 1 : header;
		}
		printf("// MY_FUNCTION(Event) of %s\nstatic u32\n%s(", header, function->name);
		generate_event_signature(function, 0);
		printf(")\n{\n");

		// Its handle first: the implementation may destroy it.
		if(actor)
		{
			printf("\tactor_handle_t blueprint_actor = %s ? %s->handle : ACTOR_HANDLE_NONE;\n", actor, actor);
		}
		if(widget)
		{
			printf("\twidget_handle_t blueprint_widget = WidgetManagerHandleOf(SUBSYSTEM(%s, WidgetManager), %s);\n", shared_data, widget);
		}
		if(component)
		{
			printf("\t%s *component = %s ? (%s*)ActorFindComponent(%s, (u8)%s%s) : 0;\n\tif(!component)\n\t{\n\t\treturn 0;\n\t}\n", component->name, actor,
			       component->name, actor, (side == DeclaredSide_Engine) ? "ComponentType_" : "GameType_", component->declared_name);
		}
		if(function->b_implementation)
		{
			printf("\t%s_Implementation(", function->name);
			for(given_node *given = function->given;
				given;
				given = given->next)
			{
				printf("%s%s", (given == function->given) ? "" : ", ", given->name);
			}
			printf(component ? ", component" : "");
			for(member_node *member = first_value_member(function);
				member;
				member = member->next)
			{
				printf(", %s", member->name);
			}
			printf(");\n");
		}

		// Of a Data Asset: its blueprint, and nobody else's.
		if(asset)
		{
			printf("\tif(!%s || NameIsNone(%s->blueprint.path))\n\t{\n\t\treturn 0;\n\t}\n", asset, asset);
		}

		// Of a game mode: the one of the GameMode asset in use, if it has those rules.
		if(function->of_kind == DeclaredKind_GameMode)
		{
			printf("\tsoft_asset_t mode_blueprint = GameModeManagerActiveBlueprint(SUBSYSTEM(%s, GameModeManager), %s%s);\n", shared_data,
			       function->game_mode ? "GameModeType_" : "0", function->game_mode ? function->game_mode->declared_name : "");
			printf("\tif(NameIsNone(mode_blueprint.path))\n\t{\n\t\treturn 0;\n\t}\n");
		}
		if(function->parameters)
		{
			printf("\t%s parameters = {};\n", function->parameters->name);
			if(function->loaded_count > 0)
			{
				printf("\tparameters.%s = ObjectManagerHandleOf(SUBSYSTEM(%s, ObjectManager), %s);\n", asset, shared_data, asset);
			}
			for(member_node *member = first_value_member(function);
				member;
				member = member->next)
			{
				printf("\tparameters.%s = %s;\n", member->name, member->name);
			}
		}
		if(widget)
		{
			printf("\treturn BlueprintManagerSendWidgetEvent(SUBSYSTEM(%s, BlueprintManager), blueprint_widget, (char*)\"%s\", %s);\n}\n", shared_data,
			       function->name, function->parameters ? "&parameters" : "0");
			continue;
		}
		printf("\treturn BlueprintManagerSendEvent(SUBSYSTEM(%s, BlueprintManager), %s, %s%s, (char*)\"%s\", %s);\n}\n", shared_data,
		       actor ? "blueprint_actor" : "ACTOR_HANDLE_NONE", (function->of_kind == DeclaredKind_GameMode) ? "mode_blueprint" : asset ? asset : "SOFT_ASSET_NONE", asset ? "->blueprint" : "", function->name, function->parameters ? "&parameters" : "0");
	}
}

/** What a bridge passes for a pointer: from what it was given. asset_idx: which one it is of the Data Assets. To stdout. */
internal_f void
generate_given_argument(given_node *given, u32 asset_idx)
{
	switch(given->kind)
	{
		case GivenKind_Call:
		{
			printf("call");
		} break;
		case GivenKind_SharedData:
		{
			printf("call->shared_data");
		} break;
		case GivenKind_Actor:
		{
			printf("given->actor");
		} break;
		case GivenKind_Component:
		{
			printf("(%s*)given->component", given->type);
		} break;
		case GivenKind_DataAsset:
		{
			printf("(%s*)given->assets[%u]", given->type, asset_idx);
		} break;
		case GivenKind_GameMode:
		{
			printf("(%s*)given->mode_state", given->type);
		} break;
		case GivenKind_GameState:
		{
			printf("(%s*)call->context", given->type);
		} break;
		case GivenKind_Memory:
		{
			printf("(%s*)given->memory", given->type);
		} break;
		case GivenKind_Widget:
		{
			printf("(%s*)given->widget", given->type);
		} break;
	}
}

/** The rows of a side: the engine's have their code in them; a game's have not, the engine keeps a copy of them that does not point into the
 * game (its code is in a table apart, k_game_function_code, that the game registers while it runs). */
internal_f char*
functions_table_name(u32 side)
{
	return (side == DeclaredSide_Engine) ? (char*)"k_blueprint_functions_reflected" : (char*)"k_game_functions";
}

/** Whether a blueprint can call something: the events are only heard. */
internal_f bool
has_called_functions()
{
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		if(!function->b_event)
		{
			return true;
		}
	}
	return false;
}

/** For each function, its bridge (it takes the parameters out of their struct and calls it: a function only known by its types while running
 * cannot be called in C++). To stdout, after the events. Nothing if there are none. */
internal_f void
generate_function_bridges(u32 side)
{
	if(!first_function_node)
	{
		return;
	}
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		if(function->b_event)
		{
			continue;
		}
		printf("\nstatic b32\nblueprint_bridge_%s(blueprint_call_t *call, blueprint_given_t *given, void *parameters, void *result)\n{\n\t", function->name);
		if(function->result_type)
		{
			printf("*(%s*)result = ", function->result_type);
		}
		printf("%s%s(", function->b_question ? "return " : "", function->name);
		u32 asset_idx = 0;
		for(given_node *given = function->given;
			given;
			given = given->next)
		{
			printf((given == function->given) ? "" : ", ");
			generate_given_argument(given, asset_idx);
			asset_idx += (given->kind == GivenKind_DataAsset) ? 1 : 0;
		}

		// Its values: its first members are the Data Assets it has already.
		bool b_first = (function->given == 0);
		for(member_node *member = first_value_member(function);
			member;
			member = member->next)
		{
			printf("%s((%s*)parameters)->%s", b_first ? "" : ", ", function->parameters->name, member->name);
			b_first = false;
		}
		printf(function->b_question ? ");\n}\n" : ");\n\treturn true;\n}\n");
	}

	if((side != DeclaredSide_Engine) && has_called_functions())
	{
		printf("\nstatic const blueprint_function_code_t k_game_function_code[] =\n{\n");
		for(function_node *function = first_function_node;
			function;
			function = function->next)
		{
			if(!function->b_event)
			{
				printf("\t{ \"%s\", blueprint_bridge_%s },\n", function->name, function->name);
			}
		}
		printf("};\n");
	}
}

/** Their table (blueprint_function_desc_t, blueprint_types.h). To stdout, after the reflection. Nothing if there are none. */
internal_f void
generate_functions_table(u32 side)
{
	if(!first_function_node)
	{
		return;
	}
	printf("\nstatic const blueprint_function_desc_t %s[] =\n{\n", functions_table_name(side));
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		char *kind = function->b_event ? (char*)"BlueprintFunction_Event" :
		             function->b_latent ? (char*)"BlueprintFunction_Latent" :
		             function->b_question ? (char*)"BlueprintFunction_Question" :
		             function->b_pure ? (char*)"BlueprintFunction_Value" : (char*)"BlueprintFunction_Action";
		printf("\t{ %s, \"%s\", \"%s\", ", kind, function->name, function->help);
		if(function->of_class && (function->of_class->declared_kind == DeclaredKind_Component))
		{
			printf("%s%s, ", (side == DeclaredSide_Engine) ? "ComponentType_" : "GameType_", function->of_class->declared_name);
		}
		else
		{
			printf("0, ");
		}
		if(function->of_class && (function->of_class->declared_kind == DeclaredKind_DataAsset))
		{
			printf("%s%s, ", (side == DeclaredSide_Engine) ? "AssetType_" : "GameType_", function->of_class->declared_name);
		}
		else if((function->of_kind == DeclaredKind_GameMode) && !function->game_mode)
		{
			printf("AssetType_GameMode, "); // of one of the game's, the engine puts it: a game does not know its classes
		}
		else if(function->b_widget)
		{
			printf("AssetType_Widget, ");
		}
		else
		{
			printf("0, ");
		}
		printf(function->b_actor && !function->b_event ? "true, " : "false, "); // whoever says an event has its actor already
		printf(function->game_mode ? "GameModeType_%s, " : "0, ", function->game_mode ? function->game_mode->declared_name : "");
		printf("MetaType_%s, ", function->parameters ? function->parameters->name : "none");
		printf("MetaType_%s, ", function->result_type ? function->result_type : "none");

		// The class of each of its assets, in the order of its parameters.
		bool b_classes = false;
		for(member_node *member = function->parameters ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			b_classes = b_classes || member->asset_name;
		}
		printf("{");
		for(member_node *member = b_classes ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			printf(" ");
			print_asset_type(member->asset_name, side);
			printf(member->next ? "," : " ");
		}
		printf("}, %u, ", function->loaded_count);
		if(function->b_event || (side != DeclaredSide_Engine))
		{
			printf("0"); // nobody calls an event from a blueprint; a game's code is apart
		}
		else
		{
			printf("blueprint_bridge_%s", function->name);
		}
		if(function->title)
		{
			printf(", \"%s\"", function->title);
		}
		else if(function->category)
		{
			printf(", 0"); // the category goes after it
		}
		if(function->category)
		{
			printf(", \"%s\"", function->category);
		}
		printf(" },\n");
	}
	printf("};\n");
}

/** The header of types, to stdout: only what does not need the structs (their numbers, their names for the macros), so it can be
 * included before them. */
internal_f void
generate_declared_types_header(u32 side)
{
	printf("/* GENERATED by mayorana-reflection (-t). Do not edit: it is rebuilt on every build. */\n\n");

	// Their numbers, in the order they were parsed.
	b32 b_engine = (side == DeclaredSide_Engine);
	printf(b_engine ? "enum enum_component_type\n{\n\tComponentType_None,\n" : "enum enum_game_type\n{\n");
	b32 b_first = true;
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		// The engine's Data Assets are numbered with its other assets, by hand (enum_asset_type).
		if((node->declared_kind == DeclaredKind_None) || (b_engine && (node->declared_kind != DeclaredKind_Component)))
		{
			continue;
		}
		if(b_engine)
		{
			printf("\tComponentType_%s,\n", node->declared_name);
		}
		else
		{
			printf(b_first ? "\tGameType_%s = GAME_TYPE_FIRST,\n" : "\tGameType_%s,\n", node->declared_name);
		}
		b_first = false;
	}
	if(b_engine)
	{
		printf("\n\tComponentType_Num\n};\n");
		printf("static_assert(ComponentType_Num <= GAME_TYPE_FIRST, \"The engine's components reach the game's numbers\");\n\n");
	}
	else
	{
		printf("\n\tGameType_End\n};\n");
		printf("static_assert(GameType_End - GAME_TYPE_FIRST <= GAME_TYPES_MAX, \"Too many game types\");\n\n");
	}

	// The game's modes, by number.
	bool b_modes = false;
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(node->declared_kind == DeclaredKind_GameMode)
		{
			printf(b_modes ? "" : "enum enum_game_mode_type\n{\n\tGameModeType_None,\n");
			printf("\tGameModeType_%s,\n", node->declared_name);
			b_modes = true;
		}
	}
	printf(b_modes ? "\n\tGameModeType_Num\n};\n\n" : "");

	// Each struct by the name of its type: what the macros that find a component or get an asset cast to.
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind == DeclaredKind_None)
		{
			continue;
		}
		char *prefix = (node->declared_kind == DeclaredKind_DataAsset) ? (char*)"asset_" :
		               b_engine ? (char*)"component_" : (char*)"game_component_";
		printf("struct %s;\ntypedef %s %s%s_t;\n", node->name, node->name, prefix, node->declared_name);
	}
}

/** Whether some struct declares a type: a component or a Data Asset. */
internal_f bool
has_declared_types()
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind != DeclaredKind_None)
		{
			return true;
		}
	}
	return false;
}

/** Their rows, to stdout, at the end of the reflection (after the MetaType_ and the structs). */
internal_f void
generate_declared_types_table(u32 side)
{
	printf("\n");
	if(side == DeclaredSide_Engine)
	{
		// The engine's components: number, word, struct, size; what reflection does not know (their callbacks) the engine adds.
		printf("static const component_type_desc_t k_component_types_reflected[] =\n{\n");
		printf("\t{ ComponentType_None, \"None\", MetaType_none, 0 },\n");
		for(meta_node *node = first_parsed_meta_node();
			node;
			node = node->next)
		{
			if(node->declared_kind == DeclaredKind_Component)
			{
				printf("\t{ ComponentType_%s, \"%s\", MetaType_%s, sizeof(%s) },\n", node->declared_name, node->declared_name, node->name,
				       node->name);
			}
		}
		printf("};\n");
		printf("static_assert((ArrayCount(k_component_types_reflected)) == ComponentType_Num, \"One row per component type\");\n");
		for(meta_node *node = first_parsed_meta_node();
			node;
			node = node->next)
		{
			if(node->declared_kind == DeclaredKind_Component)
			{
				printf("static_assert(sizeof(%s) <= MAX_COMPONENT_SIZE, \"%s does not fit in a component slot\");\n", node->name, node->name);
			}
		}
		return;
	}

	// A game without any has no table.
	if(!has_declared_types())
	{
		return;
	}

	// A game's types: kind, number, word, struct, and the texts it is made from if there are (class_desc_t, class_desc.h).
	printf("static const class_desc_t k_game_types[] =\n{\n");
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind != DeclaredKind_None)
		{
			char *kind = (node->declared_kind == DeclaredKind_Component) ? (char*)"ClassKind_Component" : (char*)"ClassKind_DataAsset";
			printf("\t{ %s, GameType_%s, \"%s\", MetaType_%s", kind, node->declared_name, node->declared_name, node->name);
			if(node->import_extension)
			{
				printf(", \".%s\", \"%s\"", node->import_extension, node->import_folder);
			}
			printf(" },\n");
		}
	}
	printf("};\n");
	printf("static_assert((ArrayCount(k_game_types)) == GameType_End - GAME_TYPE_FIRST, \"One row per game type\");\n");
}


/////////////
/// The callbacks (-c): what the engine calls of a component or of a game mode, asked for with Callbacks=(...)

/* The words of each kind of struct, in the order of its table's columns, and what the functions get before their own struct. */
struct callbacks_kind
{
	u32 side;          // enum_declared_side
	u32 declared_kind; // enum_declared_kind
	char *what;        // for the errors
	char *words[CALLBACKS_MAX];
	char *context_parameters; // of their prototype and their bridge, "" = none
	char *context_arguments;
	char *first_has_none;     // this word's function gets only its struct; 0 = all get the context
	char *suffix;             // between the word of the struct and On: "BattleModeOnBegin"
};

global const callbacks_kind k_callbacks_kinds[] =
{
	{ DeclaredSide_Engine, DeclaredKind_Component, "a component of the engine", { "Init", "Attached", "Transform", "Changed", "Destroy" },
	  "engine_shared_data_t *shared_data, actor_t *actor, ", "shared_data, actor, ", "Init", "" },
	{ DeclaredSide_Game, DeclaredKind_Component, "a component of a game", { "Begin", "Update", "End" },
	  "engine_context_t *context, ", "context, ", 0, "" },
	{ DeclaredSide_Game, DeclaredKind_GameMode, "a game mode", { "Begin", "Update", "End" },
	  "game_mode_frame_t *frame, ", "frame, ", 0, "Mode" },
};

internal_f callbacks_kind*
find_callbacks_kind(u32 side, u32 declared_kind)
{
	for(u32 idx = 0;
		idx < ArrayCount(k_callbacks_kinds);
		++idx)
	{
		if((k_callbacks_kinds[idx].side == side) && (k_callbacks_kinds[idx].declared_kind == declared_kind))
		{
			return (callbacks_kind*)&k_callbacks_kinds[idx];
		}
	}
	return 0;
}

internal_f bool
has_callback(callbacks_node *node, char *word)
{
	for(u32 idx = 0;
		idx < node->callback_count;
		++idx)
	{
		if(strcmp(node->callbacks[idx], word) == 0)
		{
			return true;
		}
	}
	return false;
}

/** With everything parsed: each word is one of its kind's, once, and there is a file for them. */
internal_f void
check_callbacks(u32 side, bool b_has_file)
{
	for(meta_node *node = first_parsed_meta_node();
		node && !b_has_file;
		node = node->next)
	{
		if(node->import_extension)
		{
			report_error(node->place, (char*)"%s is made from a text, but the tool was not asked for the file of who reads it (-c)", node->name);
		}
	}
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(!b_has_file)
		{
			report_error(node->place, (char*)"%s has callbacks, but the tool was not asked for their file (-c)", node->struct_name);
			continue;
		}
		callbacks_kind *kind = find_callbacks_kind(side, node->declared_kind);
		if(!kind)
		{
			report_error(node->place, (char*)"%s: only a component, or a game mode of a game, has callbacks", node->struct_name);
			continue;
		}
		for(u32 idx = 0;
			idx < node->callback_count;
			++idx)
		{
			bool b_known = false;
			for(u32 word = 0;
				(word < CALLBACKS_MAX) && kind->words[word];
				++word)
			{
				b_known = b_known || (strcmp(kind->words[word], node->callbacks[idx]) == 0);
			}
			for(u32 other = 0;
				other < idx;
				++other)
			{
				if(strcmp(node->callbacks[other], node->callbacks[idx]) == 0)
				{
					report_error(node->place, (char*)"%s asks for %s twice", node->struct_name, node->callbacks[idx]);
				}
			}
			if(!b_known)
			{
				// With the ones there are.
				char words[256] = {};
				for(u32 word = 0;
					(word < CALLBACKS_MAX) && kind->words[word];
					++word)
				{
					u32 used = (u32)strlen(words);
					snprintf(words + used, sizeof(words) - used, " %s", kind->words[word]);
				}
				report_error(node->place, (char*)"%s: %s is not a callback of %s:%s", node->struct_name, node->callbacks[idx], kind->what, words);
			}
		}
	}
}

/** The rows of a kind: its number, what `extra` says, and a bridge or 0 per word. */
internal_f void
generate_callbacks_rows(u32 side, callbacks_kind *kind, char *number_prefix, bool b_size)
{
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(node->declared_kind != kind->declared_kind)
		{
			continue;
		}
		printf("\t{ %s%s", number_prefix, node->declared_name);
		if(b_size)
		{
			printf(", sizeof(%s)", node->struct_name);
		}
		for(u32 word = 0;
			(word < CALLBACKS_MAX) && kind->words[word];
			++word)
		{
			if(has_callback(node, kind->words[word]))
			{
				printf(", %s%sOn%s_Generated", node->declared_name, kind->suffix, kind->words[word]);
			}
			else
			{
				printf(", 0");
			}
		}
		printf(" },\n");
	}
}

internal_f bool
has_callbacks_of(u32 declared_kind)
{
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(node->declared_kind == declared_kind)
		{
			return true;
		}
	}
	return false;
}

/** Who reads the texts of each class with Import=(...): the prototype somebody writes, and the one the game's export calls, by the class. */
internal_f void
generate_text_imports()
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->import_extension)
		{
			printf("\nstatic b32 %sImportText(engine_shared_data_t *shared_data, text_import_t *import);\n", node->declared_name);
		}
	}
	printf("\nstatic b32\nGameImportText_Generated(engine_shared_data_t *shared_data, text_import_t *import)\n{\n");
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->import_extension)
		{
			printf("\tif(import->asset_type == GameType_%s)\n\t{\n\t\treturn %sImportText(shared_data, import);\n\t}\n", node->declared_name,
			       node->declared_name);
		}
	}
	printf("\treturn false;\n}\n");
}

/** The file of callbacks, to stdout: for each one, the prototype of the function somebody writes, and the one the engine calls, that gives
 * it its struct with its type; then the tables. A table without rows is not written. */
internal_f void
generate_callbacks(u32 side)
{
	printf("/* GENERATED by mayorana-reflection (-c). Do not edit: it is rebuilt on every build.\n"
	       " * A function that is not written, or not with these parameters, does not build: it says which one. */\n");
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		callbacks_kind *kind = find_callbacks_kind(side, node->declared_kind);
		for(u32 word = 0;
			(word < CALLBACKS_MAX) && kind->words[word];
			++word)
		{
			if(!has_callback(node, kind->words[word]))
			{
				continue;
			}
			bool b_context = !kind->first_has_none || (strcmp(kind->first_has_none, kind->words[word]) != 0);
			char *parameters = b_context ? kind->context_parameters : (char*)"";
			char *arguments = b_context ? kind->context_arguments : (char*)"";
			printf("\nstatic void %s%sOn%s(%s%s *data);\n", node->declared_name, kind->suffix, kind->words[word], parameters, node->struct_name);
			printf("static void\n%s%sOn%s_Generated(%svoid *data)\n{\n\t%s%sOn%s(%s(%s*)data);\n}\n", node->declared_name, kind->suffix,
			       kind->words[word], parameters, node->declared_name, kind->suffix, kind->words[word], arguments, node->struct_name);
		}
	}

	callbacks_kind *components = find_callbacks_kind(side, DeclaredKind_Component);
	if(has_callbacks_of(DeclaredKind_Component))
	{
		bool b_engine = (side == DeclaredSide_Engine);
		printf("\nstatic const %s[] =\n{\n", b_engine ? "component_type_callbacks_t k_component_type_callbacks" :
		                                               "component_play_callbacks_t k_game_component_callbacks");
		generate_callbacks_rows(side, components, (char*)(b_engine ? "ComponentType_" : "GameType_"), false);
		printf("};\n");
	}
	if(has_callbacks_of(DeclaredKind_GameMode))
	{
		printf("\nstatic const game_mode_type_desc_t k_game_mode_types[] =\n{\n");
		for(callbacks_node *node = first_callbacks_node;
			node;
			node = node->next)
		{
			if(node->declared_kind == DeclaredKind_GameMode)
			{
				printf("\t{ GameModeType_%s, \"%s\" },\n", node->declared_name, node->declared_name);
			}
		}
		printf("};\n\nstatic const game_mode_callbacks_desc_t k_game_mode_callbacks[] =\n{\n");
		generate_callbacks_rows(side, find_callbacks_kind(side, DeclaredKind_GameMode), (char*)"GameModeType_", true);
		printf("};\n");
	}
	if(side == DeclaredSide_Game)
	{
		generate_text_imports();
	}
}

/////////////
/// The module (-p): what every game writes the same, with the project's name

/** The mark of what this project's library gives to the engine: PROJECTPHOENIX_API of projectphoenix. */
internal_f void
make_project_mark(char *project, char *mark, u32 mark_size)
{
	u32 length = 0;
	for(char *at = project;
		*at && (length + 5 < mark_size);
		++at)
	{
		char c = *at;
		bool b_letter = ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')) || ((c >= '0') && (c <= '9'));
		mark[length++] = ((c >= 'a') && (c <= 'z')) ? (char)(c - 'a' + 'A') : b_letter ? c : '_';
	}
	mark[length] = 0;
	strcat(mark, "_API");
}

/** The mode of a level that says none: the one marked Default, or the only one. 0 = no modes, or not said. */
internal_f callbacks_node*
find_default_game_mode()
{
	callbacks_node *only = 0;
	u32 mode_count = 0;
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(node->declared_kind == DeclaredKind_GameMode)
		{
			if(node->b_default)
			{
				return node;
			}
			only = node;
			++mode_count;
		}
	}
	return (mode_count == 1) ? only : 0;
}

/** Of several game modes, exactly one is Default; and the project's name can be the one of a macro. */
internal_f void
check_module(char *project)
{
	if(!project[0] || ((project[0] >= '0') && (project[0] <= '9')))
	{
		fprintf(stderr, "ERROR: the project \"%s\" has to start with a letter: its code is called like it\n", project);
		g_reflection_error_count++;
	}
	callbacks_node *chosen = find_default_game_mode();
	for(callbacks_node *node = first_callbacks_node;
		node;
		node = node->next)
	{
		if(node->declared_kind != DeclaredKind_GameMode)
		{
			continue;
		}
		if(!chosen)
		{
			report_error(node->place, (char*)"there are several game modes and none is the one of a level that says none: MY_STRUCT(GameMode=%s, Default)",
			             node->declared_name);
			return;
		}
		if((node != chosen) && node->b_default)
		{
			report_error(node->place, (char*)"%s and %s are both the Default game mode: there is only one", chosen->declared_name, node->declared_name);
		}
	}
}

/** The header: the project's mark. To stdout. */
internal_f void
generate_module_header(char *project)
{
	char mark[256];
	make_project_mark(project, mark, sizeof(mark));
	printf("/* GENERATED by mayorana-reflection (-p). Do not edit: it is rebuilt on every build.\n"
	       " * What this project's library gives to the engine is marked %s: it is GAME_EXPORT (game_api.h), that knows how each compiler does it.\n"
	       " * The names of the functions are the engine's (GameInit, GameUpdate...): it looks for the same ones in every project. */\n", mark);
	printf("#undef %s // a project called \"My game\" would find the engine's own mark, MY_GAME_API()\n", mark);
	printf("#define %s GAME_EXPORT\n", mark);
}

/** The code: what it says to the engine when it is loaded, with the tables it has, and what GameInit calls to register its code. To stdout. */
internal_f void
generate_module(char *project)
{
	char mark[256];
	make_project_mark(project, mark, sizeof(mark));
	bool b_modes = has_callbacks_of(DeclaredKind_GameMode);
	bool b_components = has_callbacks_of(DeclaredKind_Component);
	bool b_functions = first_function_node != 0;
	bool b_imports = false;
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		b_imports = b_imports || node->import_extension;
	}

	printf("/* GENERATED by mayorana-reflection (-p). Do not edit: it is rebuilt on every build.\n"
	       " * What every game writes the same: only the tables this one has. */\n");
	printf("\n%s GAME_API_INFO(GameApiInfo)\n{\n\t*info = GameApiInfoOfThisBuild();\n}\n", mark);

	// What it adds to the engine: only data.
	printf("\n%s GAME_MODULE_DATA(GameModuleData)\n{\n", mark);
	if(has_declared_types())
	{
		printf("\ttypes->types = (class_desc_t*)k_game_types;\n\ttypes->type_count = ArrayCount(k_game_types);\n");
	}
	printf("\ttypes->reflection = (type_definition**)all_type_definitions;\n\ttypes->reflection_count = ArrayCount(all_type_definitions);\n");
	if(b_modes)
	{
		printf("\ttypes->game_modes = (game_mode_type_desc_t*)k_game_mode_types;\n\ttypes->game_mode_count = ArrayCount(k_game_mode_types);\n");
		printf("\ttypes->game_mode_default = GameModeType_%s;\n", find_default_game_mode()->declared_name);
	}
	if(b_functions)
	{
		printf("\ttypes->functions = (blueprint_function_desc_t*)k_game_functions;\n\ttypes->function_count = ArrayCount(k_game_functions);\n");
	}
	printf("}\n");
	if(b_imports)
	{
		printf("\n%s GAME_IMPORT_TEXT(GameImportText)\n{\n\tGAME_ENTRY(api);\n\treturn GameImportText_Generated(shared_data, import);\n}\n", mark);
	}

	// The modes' states share one block, one mode at a time: as big as the biggest.
	if(b_modes)
	{
		printf("\nunion game_mode_states_t\n{\n\tu64 align;\n");
		for(callbacks_node *node = first_callbacks_node;
			node;
			node = node->next)
		{
			if(node->declared_kind == DeclaredKind_GameMode)
			{
				printf("\tu8 %s[sizeof(%s)];\n", node->declared_name, node->struct_name);
			}
		}
		printf("};\n");
	}

	// Its code, from GameInit.
	printf("\n/** Its game modes, its components' callbacks and what its blueprints call. state = the game's, what its functions get. */\n");
	printf("static void\nGameModuleRegister(game_memory_t *memory, engine_shared_data_t *shared_data, void *state)\n{\n");
	if(b_modes)
	{
		printf("\tvoid *mode_memory = push_size(&memory->permanent, sizeof(game_mode_states_t));\n");
		printf("\tGameModeManagerRegister(SUBSYSTEM(shared_data, GameModeManager), (game_mode_callbacks_desc_t*)k_game_mode_callbacks,\n"
		       "\t                        ArrayCount(k_game_mode_callbacks), mode_memory, sizeof(game_mode_states_t), memory);\n");
	}
	if(b_components)
	{
		printf("\tComponentManagerRegister(SUBSYSTEM(shared_data, ComponentManager), (component_play_callbacks_t*)k_game_component_callbacks,\n"
		       "\t                         ArrayCount(k_game_component_callbacks), memory);\n");
	}
	if(has_called_functions())
	{
		printf("\tBlueprintManagerRegister(SUBSYSTEM(shared_data, BlueprintManager), (blueprint_function_code_t*)k_game_function_code,\n"
		       "\t                         ArrayCount(k_game_function_code), state);\n");
	}
	printf("}\n");
}


/////////////
/// The functions the game may call (-a): MY_GAME_API()

/** Their list, to stdout: a line each, and a number that is another one if any name or signature changes. */
internal_f void
generate_api_functions()
{
	printf("/* GENERATED by mayorana-reflection (-a). Do not edit: it is rebuilt on every build. */\n\n");
	u32 fingerprint = 2166136261u; // FNV-1a
	for(api_function_node *node = first_api_function_node;
		node;
		node = node->next)
	{
		char *texts[] = { node->return_type, node->name, node->parameters };
		for(u32 idx = 0;
			idx < ArrayCount(texts);
			++idx)
		{
			for(char *at = texts[idx];
				*at;
				++at)
			{
				fingerprint = (fingerprint ^ (u8)*at) * 16777619u;
			}
		}
		printf("ENGINE_API(%s, %s, %s)\n", node->return_type, node->name, node->parameters);
	}
	printf("\n#define ENGINE_API_FINGERPRINT 0x%08xu\n", fingerprint);
}

/** Their names in the game, to stdout. */
internal_f void
generate_api_names()
{
	printf("/* GENERATED by mayorana-reflection (-a). Do not edit: it is rebuilt on every build. */\n\n");
	for(api_function_node *node = first_api_function_node;
		node;
		node = node->next)
	{
		printf("#define %s g_engine_api->%s\n", node->name, node->name);
	}
}


/////////////
/// The subsystems (-u): MY_ENUM(Subsystems)

/** "AssetRegistry" -> "asset_registry", or with spaces, for people. */
internal_f void
subsystem_snake_name(char *name, char separator, char *out)
{
	for(char *at = name;
		*at;
		++at)
	{
		bool b_upper = (*at >= 'A') && (*at <= 'Z');
		if(b_upper && (at != name))
		{
			*out++ = separator;
		}
		*out++ = b_upper ? (char)(*at - 'A' + 'a') : *at;
	}
	*out = 0;
}

/** Each value of the enum but its _Num, without its prefix: into the types (their structs and typedefs) or their table. To stdout. */
internal_f void
generate_subsystems(bool b_table)
{
	printf("/* GENERATED by mayorana-reflection (-u). Do not edit: it is rebuilt on every build. */\n\n");
	printf(b_table ? "// The inits have their own type first: the cast to subsystem_init_t is here.\nstatic const subsystem_desc_t k_subsystems[] =\n{\n" : "");
	for(member_node *member = g_subsystems_node->member;
		member;
		member = member->next)
	{
		char *underscore = strchr(member->name, '_');
		char *name = underscore ? underscore + 1 : member->name;
		if(strcmp(name, "Num") == 0)
		{
			continue;
		}
		char snake[256];
		char spaced[256];
		subsystem_snake_name(name, '_', snake);
		subsystem_snake_name(name, ' ', spaced);
		bool b_given = g_subsystem_given && (strcmp(g_subsystem_given, name) == 0);
		if(!b_table)
		{
			printf("struct %s_t;\ntypedef %s_t subsystem_%s_t;\n", snake, snake, name);
		}
		else if(b_given)
		{
			printf("\t{ %s, \"%s\", sizeof(%s_t), enum_memory_sandbox_num, 0 },\n", member->name, spaced, snake);
		}
		else
		{
			printf("\t{ %s, \"%s\", sizeof(%s_t), enum_memory_sandbox_%s, (subsystem_init_t*)%sInit },\n", member->name, spaced, snake, snake,
			       name);
		}
	}
	printf(b_table ? "};\n" : "");
}


/////////////
/// The file of sizes (-s): what MY_PROPERTY(ConfigSize) arrays take between their brackets ("sizes { UNIT_CARDS_MAX 8 }")

struct config_size_t
{
	char *name;
	u32 value;
};

#define CONFIG_SIZES_MAX 256
config_size_t g_config_sizes[CONFIG_SIZES_MAX];
u32 g_config_size_count = 0;

/** Its "sizes { NAME number ... }" block into g_config_sizes. */
internal_f void
read_config_sizes(char *path)
{
	SCRATCH();
	buffer_t file_buffer = read_file_and_add_null_at_end(temp_arena, path);
	if(file_buffer.size == 0)
	{
		report_error(source_place{}, (char*)"could not read the file of sizes %s", path);
		return;
	}
	tokenizer this_tokenizer = {};
	this_tokenizer.at = (char*)file_buffer.data;
	this_tokenizer.begin = this_tokenizer.at;
	this_tokenizer.file = path;

	// "sizes {"
	token sizes_token = get_token(&this_tokenizer);
	if(!token_equals(sizes_token, "sizes") || (get_token(&this_tokenizer).type != Token_OpenBraces))
	{
		report_error(tokenizer_place(&this_tokenizer), (char*)"it has to be sizes { NAME number ... }");
		return;
	}

	// Each name and its number, up to the '}'. The number is read as text: the tokenizer has no numbers.
	for(;;)
	{
		token name_token = get_token(&this_tokenizer);
		if(name_token.type == Token_CloseBraces)
		{
			return;
		}
		if((name_token.type != Token_Identifier) || (g_config_size_count == CONFIG_SIZES_MAX))
		{
			report_error(tokenizer_place(&this_tokenizer), (char*)"expected a name or '}' (at most %u sizes)", CONFIG_SIZES_MAX);
			return;
		}
		eat_whitespaces(&this_tokenizer);
		u32 value = 0;
		char *digits = this_tokenizer.at;
		while(is_numeric(this_tokenizer.at[0]))
		{
			value = value * 10 + (u32)(this_tokenizer.at[0] - '0');
			++this_tokenizer.at;
		}
		if((this_tokenizer.at == digits) || (value == 0))
		{
			report_error(tokenizer_place(&this_tokenizer), (char*)"%.*s needs a number bigger than 0", name_token.text_len, name_token.text);
			return;
		}
		config_size_t *config_size = &g_config_sizes[g_config_size_count++];
		config_size->name = (char*)malloc(name_token.text_len + 1);
		snprintf(config_size->name, name_token.text_len + 1, "%.*s", name_token.text_len, name_token.text);
		config_size->value = value;
	}
}

/** Every MY_PROPERTY(ConfigSize) array names a size of the file (-s given: b_sizes). */
internal_f void
check_config_sizes(bool b_sizes, char *sizes_path)
{
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		for(member_node *member = node->member;
			member;
			member = member->next)
		{
			// Only the ConfigSize arrays with a name (a number is said by check_member_array).
			char first = member->array_size ? member->array_size[0] : 0;
			bool b_name = ((first >= 'a') && (first <= 'z')) || ((first >= 'A') && (first <= 'Z')) || (first == '_');
			if(!member->b_config_size || !b_name)
			{
				continue;
			}
			if(!b_sizes)
			{
				report_error(member->place, (char*)"%s::%s[%s] is ConfigSize, but the tool was not given a file of sizes (-s)", node->name,
				        member->name, member->array_size);
				continue;
			}
			bool b_found = false;
			for(u32 idx = 0;
				idx < g_config_size_count;
				++idx)
			{
				b_found = b_found || (strcmp(g_config_sizes[idx].name, member->array_size) == 0);
			}
			if(!b_found)
			{
				report_error(member->place, (char*)"%s::%s: %s is not in %s", node->name, member->name, member->array_size, sizes_path);
			}
		}
	}
}

/** The header of sizes, to stdout: one #define per size of the file, included before the structs that use them. */
internal_f void
generate_config_sizes_header(char *sizes_path)
{
	printf("/* GENERATED by mayorana-reflection (-s %s). Do not edit: change the file of sizes and build again. */\n\n", sizes_path);
	for(u32 idx = 0;
		idx < g_config_size_count;
		++idx)
	{
		printf("#define %s %u\n", g_config_sizes[idx].name, g_config_sizes[idx].value);
	}
}
