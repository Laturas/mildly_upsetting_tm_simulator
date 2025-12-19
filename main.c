#define DEBUG
#include <stdio.h>
#include <assert.h>

/* 2^24 = 16777216*/
#define HASHMAP_SIZE 167772160

typedef char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef short i16;
typedef int i32;
typedef long long i64;
typedef char bool;
#define true 1
#define false 0

#include "arena.c"

struct string {
	char* str;
	i32 length;
};

struct tm_string {
	struct string raw_string;
	struct tm_string* odd_next;
	struct tm_string* even_next;
};

typedef struct hash_map {
	u64 capacity;
	u64 added_elements;
	struct string** array;
} Hashmap;

/**
* Some simple hash function I threw together
* TODO: Replace with a better hash function.
*/
u64 hash_function(struct string string_to_hash) {
	u64 hash = 0;
	for (i32 i = 0; i < string_to_hash.length; i++) {
		hash += string_to_hash.str[i];
		u64 rhalf = hash & (u64)0xFFFF;
		rhalf *= (u64)7901 * 7907 * 7919;
		hash ^= rhalf;
	}
	return hash;
}

/**
* Returns whether two strings are the same string. (same length and bytes)
*/
bool safe_streq(struct string str_1, struct string str_2) {
	if (str_1.length != str_2.length) return false;
	for (i32 i = 0; i < str_1.length; i++) {
		if (str_1.str[i] != str_2.str[i]) {
			return false;
		}
	}
	return true;
}

#ifdef DEBUG
int collisions;
#endif

/**
* Assumes the value has not been added already.
*/
int hashmap_push(Hashmap* map, struct string key, struct string* value) {
	if (map->added_elements >= map->capacity + 1) return 0;
	if (map->array == NULL) {
		map->array = calloc(HASHMAP_SIZE, sizeof(*(&value)) /* This gets compiler warnings to shut up */);
		if (!map->array) return 0;
		map->capacity = HASHMAP_SIZE;
	}
	u64 hash = hash_function(key);
	hash %= map->capacity;
	while (map->array[hash] != 0) {
		#ifdef DEBUG
		assert("Value already in hashmap" && map->array[hash] != value);
		collisions++;
		#endif
		hash = (hash + 1) % map->capacity;
	}
	map->array[hash] = value;
	map->added_elements++;
	return 1;
}

struct string* hashmap_get(Hashmap* map, struct string key) {
	if (map == NULL || map->array == NULL) return NULL;
	u64 hash = hash_function(key);
	hash %= map->capacity;
	while (map->array[hash] != 0 && !safe_streq(key, *map->array[hash])) {
		hash = (hash + 1) % map->capacity;
	}
	return (map->array[hash]) ? map->array[hash] : NULL;
}

enum simcase {
	ODD,
	EVEN,
};

enum tm_simulation_exit_code {
	TMSIM_EXITED_BLOCK_B,
	TMSIM_EXITED_BLOCK_C,
	TMSIM_EXITED_BLOCK_D,
	TMSIM_EXITED_BLOCK_E,
	TMSIM_HALTED,
	TMSIM_OOM,
	TMSIM_ILLEGAL,
};

/**
* Simulates the machine on the tape (modifying it) and
* returns as soon as one of the conditions in the return enum are hit
*/
enum tm_simulation_exit_code simulate_tm(struct string* tape, i32 start_position, i32 exit_position, char start_state) {
	const char HALT_STATE = 127;
	enum direction {
		LEFT,
		RIGHT,
	};

	typedef struct instruction {
		u8 write;
		enum direction dir;
		char next_state;
	} Instruction;

	/* 1RB0LA_0RC0RB_1LD1LA_1LC1RE_1RF0RD_1LC--- */
	const struct instruction machine[12] = {
		(Instruction){.write = 1, .dir = RIGHT, .next_state = 'B'}, (Instruction){.write = 0, .dir = LEFT, .next_state = 'A'}, // state A
		(Instruction){.write = 0, .dir = RIGHT, .next_state = 'C'}, (Instruction){.write = 0, .dir = RIGHT, .next_state = 'B'}, // state B
		(Instruction){.write = 1, .dir = LEFT, .next_state = 'D'}, (Instruction){.write = 1, .dir = LEFT, .next_state = 'A'}, // state C
		(Instruction){.write = 1, .dir = LEFT, .next_state = 'C'}, (Instruction){.write = 1, .dir = RIGHT, .next_state = 'E'}, // state D
		(Instruction){.write = 1, .dir = RIGHT, .next_state = 'F'}, (Instruction){.write = 0, .dir = RIGHT, .next_state = 'D'}, // state E
		(Instruction){.write = 1, .dir = LEFT, .next_state = 'C'}, (Instruction){.write = 1, .dir = RIGHT, .next_state = HALT_STATE}, // state F
	};

	i32 current_position = start_position;
	u8 current_state = start_state;
	while (true) {
		if (current_state == HALT_STATE) return TMSIM_HALTED;
		if (current_position < 0) return TMSIM_OOM;
		if (current_position >= tape->length) return (current_state == 1) ? TMSIM_EXITED_BLOCK_B : (current_state == 2) ? TMSIM_EXITED_BLOCK_C : (current_state == 3) ? TMSIM_EXITED_BLOCK_D : TMSIM_EXITED_BLOCK_E;
		if (current_position == exit_position) return (current_state == 1) ? TMSIM_EXITED_BLOCK_B : (current_state == 2) ? TMSIM_EXITED_BLOCK_C : (current_state == 3) ? TMSIM_EXITED_BLOCK_D : TMSIM_EXITED_BLOCK_E;

		Instruction current_inst = machine[(2 * current_state) + tape->str[current_position]];
		tape->str[current_position] = current_inst.write;
		current_position += (current_inst.dir == LEFT) ? -1 : 1;
		current_state = (current_inst.next_state != HALT_STATE) ? current_inst.next_state - 'A' : HALT_STATE;
	}
}

void string_zero(struct string* string_to_zero) {
	for (i64 i = 0; i < string_to_zero->length; i++) {
		string_to_zero->str[i] = '\0';
	}
}

void string_copy_into(struct string copy_into, struct string copy_from) {
	i64 bound = (copy_from.length < copy_into.length) ? copy_from.length : copy_into.length; // min
	for (i64 i = 0; i < bound; i++) {
		copy_into.str[i] = copy_from.str[i];
	}
}

struct string parse_string_from_tape(struct string tape, char exit_state) {
	struct string s = (struct string){.str = tape.str, .length = tape.length};
	while (s.str[0] != 1) {
		s.str++;
		s.length--;
		if (s.length == 0) return s;
	}
	const char STATE_E = 4;
	if (exit_state == STATE_E) {
		s.length--;
	}
	/* remove all 10's from the end of the string. */
	while (s.str[s.length - 1] == 0 && s.str[s.length - 2] == 1) {
		s.length -= 2;
	}
	return s;
}

void print_tape_string(struct string string_to_print) {
	printf("\"");
	for (i64 i = 0; i < string_to_print.length; i++) {
		printf("%c", string_to_print.str[i] + '0');
	}
	printf("\"");
}

/**
* Simulates the machine starting from the string S
*
* From dyuan01:
* From S, simulate S <A and S <A 01, representing the different parities, until the head leaves on the right
*
* If it leaves as B>, remove that, and any 00's on the right, then insert <C from the right. Then simulate and repeat.
* 
* If it leaves as C>, replace it with <A and continue simulating.
*
* If it leaves as 0D> or E>, remove that, and any 01's on the right. This is your new S.
* 
* If it leaves as F>, then halt.
*/
struct string* simulate_string(Arena* string_arena, struct string s, enum simcase odd_or_even) {
	const i32 tape_length = 1024;
	Arena scratch = {0};
	struct string* tape = arena_push(&scratch, sizeof(struct string));
	if (tape == NULL) return NULL;
	tape->str = arena_push(&scratch, sizeof(char) * tape_length);
	tape->length = tape_length;
	string_zero(tape);
	if (odd_or_even == ODD) {
		/* S 10111 <C */
		tape->str[tape_length - 5] = 1;
		tape->str[tape_length - 4] = 0;
		tape->str[tape_length - 3] = 1;
		tape->str[tape_length - 2] = 1;
		tape->str[tape_length - 1] = 1;

		struct string copy_to = (struct string){
			.str = tape->str + ((tape_length) - 5 - s.length),
			.length = s.length
		};
		string_copy_into(copy_to, s);
	} else {
		/* S 111 <C */
		tape->str[tape_length - 3] = 1;
		tape->str[tape_length - 2] = 1;
		tape->str[tape_length - 1] = 1;

		struct string copy_to = (struct string){
			.str = tape->str + ((tape_length) - 3 - s.length),
			.length = s.length
		};
		string_copy_into(copy_to, s);
		// if (safe_streq(s, (struct string){.str = (char[4]){1, 1, 1, 1}, .length = 4})) {
		// 	copy_to.length += 3;
		// 	print_tape_string(copy_to);
		// }
	}
	enum tm_simulation_exit_code code;
	do {
		// Current failure case: "1011": {"11010101", "1100"} even.
		code = simulate_tm(tape, tape->length - 1, tape->length, 2);
	} while (code == TMSIM_EXITED_BLOCK_B);
	assert(code != TMSIM_EXITED_BLOCK_C);
	
	struct string* new_s = NULL;

	if (code != TMSIM_HALTED) {
		char exit_state = (code == TMSIM_EXITED_BLOCK_C) ? 2 : (code == TMSIM_EXITED_BLOCK_D) ? 3 : (code == TMSIM_EXITED_BLOCK_E) ? 4 : 0;
		struct string parsed_s = parse_string_from_tape(*tape, exit_state);
		new_s = arena_push(string_arena, sizeof(struct string));
		new_s->str = arena_push(string_arena, sizeof(char) * parsed_s.length);
		new_s->length = parsed_s.length;
		string_copy_into(*new_s, parsed_s);
		// print_tape_string(*new_s);
		// printf("\n");
	}


	// printf("Left as %c\n", (code == TMSIM_EXITED_BLOCK_B) ? 'B' : (code == TMSIM_EXITED_BLOCK_C) ? 'C' : (code == TMSIM_EXITED_BLOCK_D) ? 'D' : 'Z');
	// for (int i = 1000; i < tape->length; i++) {
	// 	printf("%c", tape->str[i] + '0');
	// }
	// printf("\n");

	arena_destroy(&scratch);
	return new_s;
}

struct string_mapping {
	struct string* map_from;
	struct string* even;
	struct string* odd;
};

void print_string_mapping(struct string_mapping* mapping) {
	print_tape_string(*mapping->map_from);
	printf(": {");
	if (mapping->even == NULL) {
		printf("HALT");
	} else {
		print_tape_string(*mapping->even);
	}
	printf(", ");
	if (mapping->odd == NULL) {
		printf("HALT");
	} else {
		print_tape_string(*mapping->odd);
	}
	printf("}\n");
}

int main(int argc, char* argv[]) {
	Arena string_arena = {0};
	Arena mappings_arena = {0};
	Hashmap map = {0};
	struct string* empty_string = arena_push(&string_arena, sizeof(struct string));
	empty_string->length = 0;
	empty_string->str = NULL;

	hashmap_push(&map, *empty_string, empty_string);
	struct string* new_s = simulate_string(&string_arena, *empty_string, ODD);
	hashmap_push(&map, *new_s, new_s);
	struct string* removal_test = simulate_string(&string_arena, (struct string){"", 0}, EVEN);
	struct string_mapping* empty_string_mapping = arena_push(&mappings_arena, sizeof(struct string_mapping));
	empty_string_mapping->map_from = empty_string;
	empty_string_mapping->even = empty_string;
	empty_string_mapping->odd = new_s;
	print_string_mapping(empty_string_mapping);
	if (hashmap_get(&map, *empty_string)) {
		arena_deallocate(&string_arena, sizeof(struct string) + removal_test->length);
	}

	struct string* current_string = new_s;
	
	for (int i = 0; i < 10000000; i++) {
		struct string_mapping* current_mapping = arena_push(&mappings_arena, sizeof(struct string_mapping));
		current_mapping->map_from = current_string;

		/* EVEN */

		if (safe_streq(*current_string, (struct string){.str = (char[4]){1, 1, 1, 1}, .length = 4})) {
			current_string->length += 0;
		}

		struct string* result_s = simulate_string(&string_arena, *current_string, EVEN);
		current_mapping->even = result_s;

		struct string* found_string = NULL;
		if (result_s != NULL) {
			if ((found_string = hashmap_get(&map, *result_s)) != NULL) {
				arena_deallocate(&string_arena, sizeof(struct string) + result_s->length);
				current_mapping->even = found_string;
			} else {
				hashmap_push(&map, *result_s, result_s);
			}
		}

		/* ODD */

		result_s = simulate_string(&string_arena, *current_string, ODD);
		current_mapping->odd = result_s;

		found_string = NULL;
		if (result_s != NULL) {
			if ((found_string = hashmap_get(&map, *result_s)) != NULL) {
				arena_deallocate(&string_arena, sizeof(struct string) + result_s->length);
				current_mapping->odd = found_string;
			} else {
				hashmap_push(&map, *result_s, result_s);
			}
		}
		print_string_mapping(current_mapping);
		current_string = (void*)current_string + sizeof(struct string) + current_string->length;
		if ((void*)current_string > string_arena.bytes + string_arena.first_unallocated_byte) {
			printf("Closed\n");
			break;
		}
	}


	// char test[6] = {1,0,0,1,0,1};
	// struct string s = (struct string){test, sizeof(test)};
	// printf("ODD:\n");
	// simulate_string(&string_arena, s, ODD);
	// printf("EVEN:\n");
	// simulate_string(&string_arena, s, EVEN);
}
