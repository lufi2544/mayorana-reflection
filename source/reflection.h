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

struct member_node
{
	char* type;
	char* name;
	u32 name_len;
	u32 flags;
	char* array_size; // a fixed array (cards[UNIT_CARDS_MAX]): what is between its brackets; 0 if it is not one
	bool b_config_size; // MY_PROPERTY(ConfigSize): array_size is a name of the file of sizes (-s), which the tool defines
	
	member_node *next;
};

/* What MY_STRUCT(Component=Health) / MY_STRUCT(DataAsset=Dialog) declares: a type of the engine or of a game, numbered and named in the
 * header of types (-t) and its row in the reflection. */
enum enum_declared_kind
{
	DeclaredKind_None,
	DeclaredKind_Component, // data in an actor
	DeclaredKind_DataAsset, // data in its own file (a game's only)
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
	char* name;
	member_node *member;
	u32 declared_kind;   // enum_declared_kind
	char *declared_name; // its word in the files ("Health"); 0 if it declares nothing
	
	meta_node* next;
	meta_node* prev;
	
	// Used to determine if this is  a class, struct or enum.
	u32 flags;
	
	// Special for Enums
	char* size_string;
	u32 size_string_len;
};


/* A function marked MY_FUNCTION(): a box of the blueprints. Its parameters are a reflected struct like any other, function_<name>_t, that
 * the tool writes (its meta_node goes in the list with the rest). */
struct function_node
{
	char *name;
	char *help;             // the comment above it, in one line; "" = none
	char *component_struct; // the component it is of (health_component_t: the pointer after the call); 0 = none
	meta_node *component;   // that struct, found when everything is parsed (check_functions)
	meta_node *parameters;  // its struct; 0 = it has none
	bool b_question;        // it returns b32
	char *result_type;      // it returns this, a value for the parameters of others; 0 = void, b32, or an event
	bool b_wait;            // MY_FUNCTION(Wait)
	bool b_event;           // MY_FUNCTION(Event): the tool writes its body

	function_node *next;
};

function_node *first_function_node = 0;
function_node *last_function_node = 0;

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
};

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


/** What MY_STRUCT( ... ) says, up to its ')': "CustomPrinter" (a flag), "Component=<Name>" or "DataAsset=<Name>" (the type it declares),
 * separated by commas. The struct's name is not read yet: the errors say the parameter. */
internal_f void
parse_reflection_params(tokenizer *_tokenizer, u32 *flags, u32 *declared_kind, char **declared_name)
{
	*declared_kind = DeclaredKind_None;
	*declared_name = 0;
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
		u32 kind = token_equals(this_token, "Component") ? DeclaredKind_Component :
		           token_equals(this_token, "DataAsset") ? DeclaredKind_DataAsset : DeclaredKind_None;
		if(token_equals(this_token, "CustomPrinter"))
		{
			(*flags) |= TypeFlag_HasCustomPrinter;
		}
		else if(kind != DeclaredKind_None)
		{
			// "=<Name>": the word in the files, copied (the token points into the file's text). One type per struct. Only looked at
			// until it is right: a missing name does not eat the ')' and the struct after it.
			tokenizer peek = *_tokenizer;
			token equals_token = get_token(&peek);
			token name_token = get_token(&peek);
			if((equals_token.type != Token_Equals) || (name_token.type != Token_Identifier))
			{
				fprintf(stderr, "ERROR: MY_STRUCT(%.*s=...) needs the name of the type after the '='\n", this_token.text_len, this_token.text);
				g_reflection_error_count++;
				continue;
			}
			*_tokenizer = peek;
			if(*declared_kind != DeclaredKind_None)
			{
				fprintf(stderr, "ERROR: MY_STRUCT(...) declares two types (%s and %.*s): one per struct\n", *declared_name,
				        name_token.text_len, name_token.text);
				g_reflection_error_count++;
				continue;
			}
			*declared_kind = kind;
			*declared_name = (char*)malloc(name_token.text_len + 1);
			snprintf(*declared_name, name_token.text_len + 1, "%.*s", name_token.text_len, name_token.text);
		}
		else
		{
			fprintf(stderr, "ERROR: unknown MY_STRUCT parameter \"%.*s\"\n", this_token.text_len, this_token.text);
			g_reflection_error_count++;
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
		fprintf(stderr, "ERROR: tried to go to %d token type but failed\n", target_token);
		g_reflection_error_count++;
	}	
}


/** What MY_PROPERTY( ... ) says about its member, up to its ')': "enum" (a flag), "ConfigSize" (its array's size is in the file of
 * sizes), separated by commas. */
internal_f void
parse_member_params(tokenizer *_tokenizer, char *struct_name, u32 *member_flags, bool *b_config_size)
{
	*b_config_size = false;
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
		else if(token_equals(this_token, "ConfigSize"))
		{
			*b_config_size = true;
		}
		else
		{
			fprintf(stderr, "ERROR: %s: unknown MY_PROPERTY parameter \"%.*s\"\n", struct_name, this_token.text_len, this_token.text);
			g_reflection_error_count++;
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
		fprintf(stderr, "ERROR: %s::%s: its '[' has no ']'\n", struct_name, member_name);
		g_reflection_error_count++;
		return 0;
	}
	_tokenizer->at = at + 1;
	if(begin == end)
	{
		fprintf(stderr, "ERROR: %s::%s[]: an array needs its size between the brackets\n", struct_name, member_name);
		g_reflection_error_count++;
		return 0;
	}

	// One dimension: an array of arrays is a struct with an array inside.
	tokenizer after = *_tokenizer;
	if(get_token(&after).type == Token_OpenBracket)
	{
		fprintf(stderr, "ERROR: %s::%s: an array of arrays cannot be reflected (an array of a struct with an array inside can)\n",
		        struct_name, member_name);
		g_reflection_error_count++;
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
		fprintf(stderr, "ERROR: %s::%s: ConfigSize is for an array\n", struct_name, member->name);
		g_reflection_error_count++;
	}
	if(!member->array_size)
	{
		return;
	}
	if(member->flags & MemberFlag_IsPointer)
	{
		fprintf(stderr, "ERROR: %s::%s: an array of pointers cannot be reflected (a pointer is not saved)\n", struct_name, member->name);
		g_reflection_error_count++;
	}
	char first = member->array_size[0];
	bool b_name = ((first >= 'a') && (first <= 'z')) || ((first >= 'A') && (first <= 'Z')) || (first == '_');
	if(member->b_config_size && !b_name)
	{
		fprintf(stderr, "ERROR: %s::%s[%s]: ConfigSize needs the name of a size, not a number\n", struct_name, member->name,
		        member->array_size);
		g_reflection_error_count++;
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
				parse_member_params(_tokenizer, struct_name, &member_flags, &b_config_size);
				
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
							this_member->next = 0;
							this_member->name = (char*)malloc(this_token.text_len + 1);
							snprintf(this_member->name, this_token.text_len + 1, "%s", this_token.text);
							
							
							// type cpy
							this_member->type = (char*)malloc(member_type_token.text_len + 1);
							snprintf(this_member->type, member_type_token.text_len + 1, "%s", member_type_token.text);
							
							this_member->flags = member_flags;
							this_member->b_config_size = b_config_size;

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
		// stderr: stdout is the generated code.
		fprintf(stderr, "Found the ENUM: \"%.*s\" without the type definition, adding u8 as default; \n", enum_type_token.text_len, enum_type_token.text);		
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




// TODO: in the future we will set this to be serializable only the MY_PROPERTY() fields
internal_f void
parse_struct(tokenizer *_tokenizer, u32 type_flags, u32 declared_kind, char *declared_name)
{
	token struct_type_token = get_token(_tokenizer);
	
	
	// Meta type enum generation
	meta_node* new_meta_node = new meta_node();
	new_meta_node->flags = type_flags;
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

	// The type it declares: a word no other struct took.
	for(meta_node *other = current_meta_node;
		declared_name && other;
		other = other->prev)
	{
		if(other->declared_name && (strcmp(other->declared_name, declared_name) == 0))
		{
			fprintf(stderr, "ERROR: %s and %s both declare the type %s\n", other->name, new_meta_node->name, declared_name);
			g_reflection_error_count++;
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

		u32 flags = 0;
		u32 declared_kind = DeclaredKind_None;
		char *declared_name = 0;
		parse_reflection_params(_tokenizer, &flags, &declared_kind, &declared_name);
		
		token type_token = get_token(_tokenizer);
		
		if(token_equals(type_token, "struct"))
		{
			parse_struct(_tokenizer, flags, declared_kind, declared_name);
			
		}
		else if(token_equals(type_token, "enum"))
		{
			if(declared_kind != DeclaredKind_None)
			{
				fprintf(stderr, "ERROR: an enum cannot declare a type (%s): only a struct\n", declared_name);
				g_reflection_error_count++;
			}
			parse_enum(_tokenizer);
		}
		else
		{			
			fprintf(stderr, "ERROR: Reflection is only supported for struct and enum.\n");
			g_reflection_error_count++;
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

internal_f void
generate_member_definition_for_reflected()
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
				printf("{\"%s\", MetaType_%s, %i, %s, 0}, \n",
					   member_idx->name,
					   member_idx->type,
					   member_node_idx,
					   member_flags_string[0] != 0 ? member_flags_string : "0");
			}
			else if(member_has_flag(member_idx, MemberFlag_IsArray))
			{
				// A fixed array: how many fit, by the compiler (whatever its brackets say: a number, a constant, a size of the file).
				printf("{\"%s\", MetaType_%s, OFFSET_OF(%s, %s), %s, (u32)(sizeof(((%s*)0)->%s) / sizeof(((%s*)0)->%s[0]))}, \n",
					   member_idx->name,
					   member_idx->type,
					   node_idx->name,
					   member_idx->name,
					   member_flags_string,
					   node_idx->name,
					   member_idx->name,
					   node_idx->name,
					   member_idx->name);
			}
			else
			{
				printf("{\"%s\", MetaType_%s, OFFSET_OF(%s, %s), %s, 0}, \n",
					   member_idx->name,
					   member_idx->type,
					   node_idx->name,
					   member_idx->name,
					   member_flags_string[0] != 0 ? member_flags_string : "0");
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


/////////////
/// MY_FUNCTION(): the functions the blueprints can call

/** A copy of a token's text, with its 0. */
internal_f char*
copy_token_text(token _token)
{
	char *text = (char*)malloc(_token.text_len + 1);
	memcpy(text, _token.text, _token.text_len);
	text[_token.text_len] = 0;
	return text;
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

/** What is between the parentheses of a marked function: "blueprint_call_t *call", then a pointer to its component if it is of one, then
 * its parameters, by value. False (said) if it is not that. */
internal_f bool
parse_function_parameters(tokenizer *_tokenizer, function_node *function)
{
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

		if(idx == 0)
		{
			if(!token_equals(type_token, "blueprint_call_t") || !b_pointer || (name_token.type != Token_Identifier) ||
			   (!b_last && (after_token.type != Token_Coma)))
			{
				fprintf(stderr, "ERROR: %s: the first parameter of a MY_FUNCTION is a blueprint_call_t *call\n", function->name);
				g_reflection_error_count++;
				return false;
			}
		}
		else if((type_token.type != Token_Identifier) || (name_token.type != Token_Identifier) || (!b_last && (after_token.type != Token_Coma)))
		{
			fprintf(stderr, "ERROR: %s: its parameter %u is not a type and a name (no arrays, no const, no defaults)\n", function->name, idx);
			g_reflection_error_count++;
			return false;
		}
		else if(b_pointer && (idx == 1))
		{
			function->component_struct = copy_token_text(type_token); // that it is a component, when everything is parsed
		}
		else if(b_pointer)
		{
			fprintf(stderr, "ERROR: %s: %.*s is a pointer: only its component can be one, right after the call\n", function->name,
			        name_token.text_len, name_token.text);
			g_reflection_error_count++;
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

/** From after the MY_FUNCTION token (at `macro_at` in the file): its parameters, and the prototype it marks. */
internal_f void
parse_function(tokenizer *_tokenizer, char *file_begin, char *macro_at)
{
	function_node *function = (function_node*)malloc(sizeof(function_node));
	*function = {};
	function->help = copy_comment_above(file_begin, macro_at);

	// MY_FUNCTION(), MY_FUNCTION(Wait) or MY_FUNCTION(Event); a parameter the tool does not know is an error.
	require_token(_tokenizer, Token_OpenParen);
	for(;;)
	{
		token this_token = get_token(_tokenizer);
		if((this_token.type == Token_CloseParen) || (this_token.type == Token_EndOfStream))
		{
			break;
		}
		if(token_equals(this_token, "Wait"))
		{
			function->b_wait = true;
		}
		else if(token_equals(this_token, "Event"))
		{
			function->b_event = true;
		}
		else if(this_token.type != Token_Coma)
		{
			fprintf(stderr, "ERROR: unknown MY_FUNCTION parameter \"%.*s\"\n", this_token.text_len, this_token.text);
			g_reflection_error_count++;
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
		fprintf(stderr, "ERROR: MY_FUNCTION() is not before a function\n");
		g_reflection_error_count++;
		return;
	}
	function->name = copy_token_text(name_token);

	// void: it does something. b32: it is a question or, with Wait, whether it is over. An event: u32, how many blueprints heard it. Any other
	// type: a value, for the parameters of the others (that it is reflected, when everything is parsed).
	function->b_question = token_equals(return_token, "b32");
	if(function->b_event && !token_equals(return_token, "u32"))
	{
		fprintf(stderr, "ERROR: %s: a MY_FUNCTION(Event) returns u32, how many blueprints heard it\n", function->name);
		g_reflection_error_count++;
	}
	else if(return_token.type == Token_Asterisk)
	{
		fprintf(stderr, "ERROR: %s: a MY_FUNCTION returns void, b32 or a reflected type by value, not a pointer\n", function->name);
		g_reflection_error_count++;
	}
	else if(!function->b_event && !function->b_question && !token_equals(return_token, "void"))
	{
		function->result_type = copy_token_text(return_token);
	}
	if(function->b_wait && !function->b_question)
	{
		fprintf(stderr, "ERROR: %s: a MY_FUNCTION(Wait) returns b32, whether it is over\n", function->name);
		g_reflection_error_count++;
	}
	if(!parse_function_parameters(_tokenizer, function))
	{
		return;
	}

	// An event is said by the code and heard by the blueprints: its body only passes it on, and is written here (generate_function_events).
	if(function->b_event && (function->b_wait || function->component_struct))
	{
		fprintf(stderr, "ERROR: %s: a MY_FUNCTION(Event) does not wait and is of no component\n", function->name);
		g_reflection_error_count++;
	}
	if(function->b_event && (get_token(_tokenizer).type != Token_Semicolon))
	{
		fprintf(stderr, "ERROR: %s: a MY_FUNCTION(Event) has no body, the reflection tool writes it\n", function->name);
		g_reflection_error_count++;
	}

	// In the order they are written; a name is its word in the files, so there is only one.
	for(function_node *other = first_function_node;
		other;
		other = other->next)
	{
		if(strcmp(other->name, function->name) == 0)
		{
			fprintf(stderr, "ERROR: there are two MY_FUNCTION called %s\n", function->name);
			g_reflection_error_count++;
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

internal_f u32 
gather_metadata_for_reflected(char *file)
{
	// In this step we get the relevant data from the code, so we can create a node list to later on create the generated data to a file for reflection.
	
	SCRATCH();
	
	buffer_t file_buffer = read_file_and_add_null_at_end(temp_arena, file);
	tokenizer this_tokenizer = {};
	this_tokenizer.at = (char*)file_buffer.data;
	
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

/** What the side allows: no -t declares nothing, an engine declares only components. Errors to stderr; the count of them. */
internal_f u32
check_declared_types(u32 side)
{
	u32 error_count = 0;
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
			fprintf(stderr, "ERROR: %s declares the type %s, but the tool was not asked for a header of types (-t)\n", node->name,
			        node->declared_name);
			++error_count;
		}
		else if((side == DeclaredSide_Engine) && (node->declared_kind != DeclaredKind_Component))
		{
			fprintf(stderr, "ERROR: %s declares the Data Asset %s: only a game declares Data Assets\n", node->name, node->declared_name);
			++error_count;
		}
	}
	return error_count;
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

/** The marked functions, with everything parsed: finds the component of each one, and that its parameters and what it returns are reflected
 * types. Errors to stderr; the count of them. */
internal_f u32
check_functions()
{
	u32 error_count = 0;
	for(function_node *function = first_function_node;
		function;
		function = function->next)
	{
		for(meta_node *node = first_parsed_meta_node();
			function->component_struct && node;
			node = node->next)
		{
			if((node->declared_kind == DeclaredKind_Component) && (strcmp(node->name, function->component_struct) == 0))
			{
				function->component = node;
			}
		}
		if(function->component_struct && !function->component)
		{
			fprintf(stderr, "ERROR: %s: %s is not a component (MY_STRUCT(Component=...)): only one can be a pointer\n", function->name,
			        function->component_struct);
			++error_count;
		}

		for(member_node *member = function->parameters ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			if(!is_reflected_type(member->type))
			{
				fprintf(stderr, "ERROR: %s: the type of %s, %s, is not reflected%s\n", function->name, member->name, member->type,
				        (strcmp(member->type, "b32") == 0) ? " (a bool is)" : "");
				++error_count;
			}
		}
		if(function->result_type && !is_reflected_type(function->result_type))
		{
			fprintf(stderr, "ERROR: %s: it returns %s, that is not reflected (void: it does something; b32: a question; a reflected type: a value)\n",
			        function->name, function->result_type);
			++error_count;
		}
	}
	return error_count;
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

/** The parameters of a function, forwards: idx 0 is the first one written, whichever way the list goes now. 0 after the last one. */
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

/** The body of each event: its parameters into their struct, and to the blueprints. To stdout, after the reflection (the lists of members
 * go forwards by then). */
internal_f void
generate_function_events()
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
		if(!function->b_event)
		{
			continue;
		}
		printf("static u32\n%s(blueprint_call_t *call", function->name);
		for(member_node *member = function->parameters ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			printf(", %s %s", member->type, member->name);
		}
		printf(")\n{\n");
		if(function->parameters)
		{
			printf("\t%s parameters = {};\n", function->parameters->name);
			for(member_node *member = function->parameters->member;
				member;
				member = member->next)
			{
				printf("\tparameters.%s = %s;\n", member->name, member->name);
			}
		}
		printf("\treturn BlueprintManagerSendEvent(SUBSYSTEM(call->shared_data, BlueprintManager), call, (char*)\"%s\", %s);\n}\n", function->name,
		       function->parameters ? "&parameters" : "0");
	}
}

/** The rows of a side: the engine's have their code in them; a game's have not, the engine keeps a copy of them that does not point into the
 * game (its code is in a table apart, k_game_function_code, that the game registers while it runs). */
internal_f char*
functions_table_name(u32 side)
{
	return (side == DeclaredSide_Engine) ? (char*)"k_blueprint_functions_reflected" : (char*)"k_game_functions";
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
		printf("\nstatic b32\nblueprint_bridge_%s(blueprint_call_t *call, void *component, void *parameters, void *result)\n{\n\t", function->name);
		if(function->result_type)
		{
			printf("*(%s*)result = ", function->result_type);
		}
		printf("%s%s(call", function->b_question ? "return " : "", function->name);
		if(function->component)
		{
			printf(", (%s*)component", function->component->name);
		}
		for(member_node *member = function->parameters ? function->parameters->member : 0;
			member;
			member = member->next)
		{
			printf(", ((%s*)parameters)->%s", function->parameters->name, member->name);
		}
		printf(function->b_question ? ");\n}\n" : ");\n\treturn true;\n}\n");
	}

	if(side != DeclaredSide_Engine)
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
		             function->b_wait ? (char*)"BlueprintFunction_Wait" :
		             function->b_question ? (char*)"BlueprintFunction_Question" :
		             function->result_type ? (char*)"BlueprintFunction_Value" : (char*)"BlueprintFunction_Action";
		printf("\t{ %s, \"%s\", \"%s\", ", kind, function->name, function->help);
		if(function->component)
		{
			printf("%s%s, ", (side == DeclaredSide_Engine) ? "ComponentType_" : "GameType_", function->component->declared_name);
		}
		else
		{
			printf("0, ");
		}
		printf("MetaType_%s, ", function->parameters ? function->parameters->name : "none");
		printf("MetaType_%s, ", function->result_type ? function->result_type : "none");
		if(function->b_event || (side != DeclaredSide_Engine))
		{
			printf("0 },\n"); // nobody calls an event from a blueprint; a game's code is apart
		}
		else
		{
			printf("blueprint_bridge_%s },\n", function->name);
		}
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
		if(node->declared_kind == DeclaredKind_None)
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

	// Each struct by the name of its type: what the macros that find a component or get an asset cast to.
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind == DeclaredKind_None)
		{
			continue;
		}
		char *prefix = b_engine ? (char*)"component_" :
		               (node->declared_kind == DeclaredKind_Component) ? (char*)"game_component_" : (char*)"asset_";
		printf("struct %s;\ntypedef %s %s%s_t;\n", node->name, node->name, prefix, node->declared_name);
	}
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
			if(node->declared_kind != DeclaredKind_None)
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
			if(node->declared_kind != DeclaredKind_None)
			{
				printf("static_assert(sizeof(%s) <= MAX_COMPONENT_SIZE, \"%s does not fit in a component slot\");\n", node->name, node->name);
			}
		}
		return;
	}

	// A game's types: kind, number, word, struct (class_desc_t, class_desc.h).
	printf("static const class_desc_t k_game_types[] =\n{\n");
	for(meta_node *node = first_parsed_meta_node();
		node;
		node = node->next)
	{
		if(node->declared_kind != DeclaredKind_None)
		{
			char *kind = (node->declared_kind == DeclaredKind_Component) ? (char*)"ClassKind_Component" : (char*)"ClassKind_DataAsset";
			printf("\t{ %s, GameType_%s, \"%s\", MetaType_%s },\n", kind, node->declared_name, node->declared_name, node->name);
		}
	}
	printf("};\n");
	printf("static_assert((ArrayCount(k_game_types)) == GameType_End - GAME_TYPE_FIRST, \"One row per game type\");\n");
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

/** Its "sizes { NAME number ... }" block into g_config_sizes. Errors to stderr (with the file): the count of them. */
internal_f u32
read_config_sizes(char *path)
{
	SCRATCH();
	buffer_t file_buffer = read_file_and_add_null_at_end(temp_arena, path);
	if(file_buffer.size == 0)
	{
		fprintf(stderr, "ERROR: could not read the file of sizes %s\n", path);
		return 1;
	}
	tokenizer this_tokenizer = {};
	this_tokenizer.at = (char*)file_buffer.data;

	// "sizes {"
	token sizes_token = get_token(&this_tokenizer);
	if(!token_equals(sizes_token, "sizes") || (get_token(&this_tokenizer).type != Token_OpenBraces))
	{
		fprintf(stderr, "ERROR: %s: it has to be sizes { NAME number ... }\n", path);
		return 1;
	}

	// Each name and its number, up to the '}'. The number is read as text: the tokenizer has no numbers.
	for(;;)
	{
		token name_token = get_token(&this_tokenizer);
		if(name_token.type == Token_CloseBraces)
		{
			return 0;
		}
		if((name_token.type != Token_Identifier) || (g_config_size_count == CONFIG_SIZES_MAX))
		{
			fprintf(stderr, "ERROR: %s: expected a name or '}' (at most %u sizes)\n", path, CONFIG_SIZES_MAX);
			return 1;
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
			fprintf(stderr, "ERROR: %s: %.*s needs a number bigger than 0\n", path, name_token.text_len, name_token.text);
			return 1;
		}
		config_size_t *config_size = &g_config_sizes[g_config_size_count++];
		config_size->name = (char*)malloc(name_token.text_len + 1);
		snprintf(config_size->name, name_token.text_len + 1, "%.*s", name_token.text_len, name_token.text);
		config_size->value = value;
	}
}

/** Every MY_PROPERTY(ConfigSize) array names a size of the file (-s given: b_sizes). Errors to stderr: the count of them. */
internal_f u32
check_config_sizes(bool b_sizes, char *sizes_path)
{
	u32 error_count = 0;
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
				fprintf(stderr, "ERROR: %s::%s[%s] is ConfigSize, but the tool was not given a file of sizes (-s)\n", node->name,
				        member->name, member->array_size);
				++error_count;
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
				fprintf(stderr, "ERROR: %s::%s: %s is not in %s\n", node->name, member->name, member->array_size, sizes_path);
				++error_count;
			}
		}
	}
	return error_count;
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
