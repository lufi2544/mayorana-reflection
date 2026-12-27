/* date = January 11th 2026 3:56 pm */


////////////////////
// Reflection System macros for generating metadata on fields
///

#define MY_CLASS(...)

/* Before a struct: its MY_PROPERTY members are saved, read and edited. MY_STRUCT(), or with what it is, separated by commas:
 *     Component=Unit           data in an actor. The name is its word in the files and in the editor
 *     DataAsset=Quest          data in a file of its own
 *     GameMode=Battle          the state of a game mode: only its name is used, its members are not reflected
 *     Default                  of a game mode: the one of a level that says none. With several modes, one has to say it
 *     GameState                the state of the whole game: the same. Only one
 *     Callbacks=(Begin, Update, End)   of a component or a game mode: the engine calls UnitOnUpdate (BattleModeOnUpdate). Without the word nobody calls it
 *     Import=(txt, dialogs)    of a Data Asset: it can be made from the .txt of data/dialogs/, that DialogImportText reads
 *     CustomPrinter            it is printed by its own function */
#define MY_STRUCT(...)

/* Before an enum, that has to say its type: enum enum_card : u32. Its values are saved by their names.
 *     Subsystems, Given=Config the engine's enum of subsystems only */
#define MY_ENUM(...)

/* Before a member of a MY_STRUCT. Its type has to be reflected too; a list is a fixed array.
 *     Required                 zero (or empty) is a mistake: the editor says it in red
 *     Input                    of a Data Asset with a blueprint: the box that asks for one shows it, and its value there goes over the asset's
 *     ConfigSize               the size of the array is a name of the file of sizes (data/game_sizes.config)
 *     enum                     the member holds an enum */
#define MY_PROPERTY(...)

/* Before the prototype of a function: a box of the blueprints. Its comment is the help of the box. What it can be: void, it does something; b32, a question
 * with Yes and No; any other reflected type, a value. Its pointers go first and are put by the engine (blueprint_types.h).
 *     Title="Heal the unit"    how people read it; without it, its name
 *     Category=Credits         the group of the editor's menu it is found in; without it, its class: its component, or whose event it is
 *     Required=(amount)        these parameters at zero are a mistake: the box is in red
 *     Assets=(dialog=Dialog)   this soft_asset_t parameter can only be a Dialog
 *     Latent                   it takes a while (a pause, a dialog): returns b32, whether it is over. It is called every frame until it is, and only
 *                              then comes the next box. The other blueprints and the other events of this one go on
 *     Event                    the other way round, the code calls it and the blueprints begin with it. Only the prototype is written: its body is generated.
 *                              Who hears it, one of these:
 *         Component=Unit       the blueprint of that actor, if it has a Unit
 *         DataAsset=Quest      the blueprint of that Quest (its member blueprint). If it has an Input, its boxes can read the object too
 *         GameMode=Battle      the blueprint of the GameMode in use, if its rules are Battle's. GameMode alone: whichever they are (the engine's only)
 *         (none of them)       the blueprint of that actor, whatever it has
 *         Implementation       code of its own first: somebody writes <name>_Implementation */
#define MY_FUNCTION(...)

/* Before the prototype of a function of the engine: the game may call it. */
#define MY_GAME_API(...)


struct member_definition
{
	char* name;
	u32 meta_type;    // a pointer's is the type it points to
	u32 offset;
	u32 flags;        // member_flag
	u32 array_count;  // only with MemberFlag_IsArray: how many elements fit (cards[8]: 8), each of meta_type, one after another
	u32 asset_type;   // the only class of asset its soft_asset_t can be, MY_PROPERTY(Asset=Sound); 0 = any
};

typedef void (*printer_fn)(char*, void*);

struct type_definition
{
	char* name;
	u32 size;
	
	const member_definition *members;
	u32 member_count;
	
	u32 flags;	
	printer_fn printer;
};

enum member_flag : u32
{		
	MemberFlag_None = 0,
	MemberFlag_IsPointer = 1 << 0,
	MemberFlag_IsEnum = 1 << 1,
	MemberFlag_IsEnumField = 1 << 2,
	MemberFlag_IsArray = 1 << 3,  // a fixed array inside the struct (cards[8]): array_count elements of meta_type
	MemberFlag_IsRequired = 1 << 4, // zero is a mistake (an array: with nothing in it): MY_PROPERTY(Required), MY_FUNCTION(Required=(amount))
	MemberFlag_IsInput = 1 << 5,    // whoever creates an object of this struct can say another value: MY_PROPERTY(Input)
		
	MemberFlag_Num,
};

enum type_flag : u32
{	
	TypeFlag_IsPrimitive = 1 << 0,
	TypeFlag_IsStruct = 1 << 1,
	TypeFlag_IsClass = 1 << 2,
	TypeFlag_IsEnum = 1 << 3,
	TypeFlag_HasCustomPrinter = 1 << 4,
};


// TODO: should we pass the size for the table here?
global_f const type_definition*
get_type_definition(const type_definition** types_definition_table, u32 table_size, u32 _meta_type)
{
	if((!types_definition_table) || 
	   (table_size <= (_meta_type)))
	{
		return 0;
	}
	const type_definition* result = types_definition_table[_meta_type];	
	return result;
} 


global_f void
print_enum_value(char *member_name, u32 member_value, const type_definition *enum_definition)
{	
	if(member_value >= enum_definition->member_count)
	{
		return;
	}
	
	
	const member_definition *this_member_definition = enum_definition->members + member_value;
	printf("%s : %s", member_name, this_member_definition->name);			
	
	printf("} \n");
}


global_f char*
get_enum_value_string(u32 enum_value, const type_definition *enum_definition)
{	
	if(enum_value > enum_definition->member_count)
	{
		return 0;
	}
	
	for(u32 member_idx = 0;
		member_idx < enum_definition->member_count;
		++member_idx)		
	{
		if(member_idx == enum_value)
		{						
			const member_definition *this_member_definition = enum_definition->members + member_idx;
			return this_member_definition->name;
		}				
	}				
	
	return 0;
}


global_f void
print_struct(char *struct_name, const type_definition **type_table, u32 type_table_size, const type_definition *struct_definition, void *struct_ptr)
{			
	if(struct_name)
	{
		printf(" %s::%s\n", struct_definition->name, struct_name);		
		printf("{ \n");
	}
	else
	{
		printf("{ \n");
	}
	
	for(u32 member_idx = 0;
		member_idx <  struct_definition->member_count;
		++member_idx)		
	{				
		const member_definition *this_member_definition = struct_definition->members + member_idx;
		const type_definition *this_member_type = get_type_definition(type_table, type_table_size, this_member_definition->meta_type);
		
		
		u8* struct_address = (u8*)struct_ptr;
		u8* member_ptr = struct_address + this_member_definition->offset;
		
		if(this_member_type->flags & TypeFlag_IsEnum)
		{
			// TODO: Maybe encoding the size somewhere so we can cast to the proper size here.
			u32* enum_field_value = (u32*)member_ptr;
			print_enum_value(this_member_definition->name, *enum_field_value, this_member_type);
			continue;
		}
		
		
		// Dereferencing a ptr in this case, so we treat the ptr passed to this function as a ** .
		if(this_member_definition->flags & MemberFlag_IsPointer)
		{
			u8** member_ptr_ptr = (u8**)member_ptr;
			u8* real_ptr = *member_ptr_ptr;
			member_ptr = real_ptr;
		}
		
		// All the primitive functions must have the printers, if we dont have a printer for this struct, we will print its members in stead.
		if(this_member_type->printer)
		{
			this_member_type->printer(this_member_definition->name, member_ptr);
		}
		else
		{
			print_struct(0, type_table, type_table_size, this_member_type, member_ptr);
		}
	}				
	
	printf("} \n");
	
}

/** Print a generic struct with the mayorana reflection system. */
#define MY_PRINT_STRUCT(debug_name, struct_name, ptr) \
print_struct(debug_name, all_type_definitions, ArrayCount(all_type_definitions), &GLUE(definition_of_, struct_name), ptr);

#define MY_ENUM_VALUE(enum_name, value) \
get_enum_value_string(value, &GLUE(definition_of_, enum_name));

