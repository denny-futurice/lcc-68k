#include <stdio.h>
int recurse(int val) {
	if (val == 5) {

		return val;
	} else {
		val++;
		recurse(val);
	}
}

int main() {
	int val = 0;
	return recurse(val);
}
